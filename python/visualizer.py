import random
import subprocess
import sys
from dataclasses import dataclass
from pathlib import Path
from typing import Any, Iterable, Optional

try:
    import pygame
except ImportError:  # pragma: no cover - handled at runtime on machines without pygame
    pygame = None


WINDOW_W = 1400
WINDOW_H = 800
TITLE_H = 50
STATUS_H = 50
GRID_SECTION_H = 700
GRID_PANEL_SIZE = 650
CELL_SIZE = GRID_PANEL_SIZE // 101
GRID_DRAW_SIZE = CELL_SIZE * 101

LEFT_PANEL_X = (WINDOW_W // 2 - GRID_PANEL_SIZE) // 2
RIGHT_PANEL_X = WINDOW_W // 2 + LEFT_PANEL_X
GRID_PANEL_Y = TITLE_H + (GRID_SECTION_H - GRID_PANEL_SIZE) // 2

LEFT_GRID_X = LEFT_PANEL_X + (GRID_PANEL_SIZE - GRID_DRAW_SIZE) // 2
RIGHT_GRID_X = RIGHT_PANEL_X + (GRID_PANEL_SIZE - GRID_DRAW_SIZE) // 2
GRID_Y = GRID_PANEL_Y + (GRID_PANEL_SIZE - GRID_DRAW_SIZE) // 2

COLOR_BG = (26, 26, 46)
COLOR_WALL = (43, 43, 43)
COLOR_OPEN = (255, 255, 255)
COLOR_SEQ_VISITED = (180, 210, 255)
COLOR_SEQ_FRONT = (74, 158, 255)
COLOR_PAR_VISITED = (180, 255, 210)
COLOR_PAR_FRONT = (74, 255, 122)
COLOR_PATH = (255, 232, 74)
COLOR_START = (255, 74, 74)
COLOR_END = (255, 154, 74)
COLOR_TEXT = (220, 220, 220)


@dataclass(frozen=True)
class VisitEvent:
    x: int
    y: int
    ts: int


@dataclass(frozen=True)
class SolverResult:
    events: list[VisitEvent]
    path: list[tuple[int, int]]
    done_ms: int


@dataclass(frozen=True)
class MazeWalls:
    width: int
    height: int
    grid: list[list[bool]]


@dataclass(frozen=True)
class Button:
    label: str
    rect: tuple[int, int, int, int]


def parse_output(lines: list[str]) -> tuple[MazeWalls, SolverResult, SolverResult]:
    if not lines:
        raise ValueError("solver output is empty")

    idx = 0
    header = lines[idx].split()
    if len(header) != 3 or header[0] != "MAZE":
        raise ValueError("expected 'MAZE <width> <height>' header")

    try:
        width = int(header[1])
        height = int(header[2])
    except ValueError as exc:
        raise ValueError("maze dimensions must be integers") from exc

    idx += 1
    grid: list[list[bool]] = []
    for expected_row in range(height):
        if idx >= len(lines):
            raise ValueError("missing WALL rows in maze definition")

        parts = lines[idx].split()
        if len(parts) != 3 or parts[0] != "WALL":
            raise ValueError(f"expected WALL row at line {idx + 1}")

        try:
            row_index = int(parts[1])
        except ValueError as exc:
            raise ValueError(f"invalid WALL row index at line {idx + 1}") from exc

        wall_bits = parts[2]
        if row_index != expected_row:
            raise ValueError(f"unexpected WALL row index {row_index}, expected {expected_row}")
        if len(wall_bits) != width:
            raise ValueError(f"WALL row {row_index} has width {len(wall_bits)}, expected {width}")
        if any(bit not in {"0", "1"} for bit in wall_bits):
            raise ValueError(f"WALL row {row_index} contains non-binary characters")

        grid.append([bit == "1" for bit in wall_bits])
        idx += 1

    maze = MazeWalls(width=width, height=height, grid=grid)
    seq, idx = _parse_solver_block(lines, idx, "seq", "SEQ", width, height)
    par, idx = _parse_solver_block(lines, idx, "par", "PAR", width, height)

    if idx != len(lines):
        raise ValueError("unexpected extra output after PAR DONE")

    return maze, seq, par


def _parse_solver_block(
    lines: list[str],
    idx: int,
    expected_start: str,
    prefix: str,
    width: int,
    height: int,
) -> tuple[SolverResult, int]:
    if idx >= len(lines) or lines[idx] != f"START {expected_start}":
        raise ValueError(f"expected 'START {expected_start}' before {prefix} section")

    idx += 1
    events: list[VisitEvent] = []
    path: list[tuple[int, int]] = []
    done_ms = -1
    in_path = False

    while idx < len(lines):
        line = lines[idx]

        if line.startswith(f"{prefix} VISIT "):
            if in_path:
                raise ValueError(f"{prefix} VISIT appeared after {prefix} PATH")
            parts = line.split()
            if len(parts) != 5:
                raise ValueError(f"malformed {prefix} VISIT line: {line}")
            x, y, ts = _parse_ints(parts[2:], f"{prefix} VISIT")
            _check_bounds(x, y, width, height, prefix)
            if ts < 0:
                raise ValueError(f"{prefix} VISIT timestamp must be non-negative")
            events.append(VisitEvent(x=x, y=y, ts=ts))
            idx += 1
            continue

        if line.startswith(f"{prefix} PATH "):
            in_path = True
            parts = line.split()
            if len(parts) != 4:
                raise ValueError(f"malformed {prefix} PATH line: {line}")
            x, y = _parse_ints(parts[2:], f"{prefix} PATH")
            _check_bounds(x, y, width, height, prefix)
            path.append((x, y))
            idx += 1
            continue

        if line.startswith(f"{prefix} DONE "):
            parts = line.split()
            if len(parts) != 3:
                raise ValueError(f"malformed {prefix} DONE line: {line}")
            done_ms = _parse_ints(parts[2:], f"{prefix} DONE")[0]
            if done_ms < 0:
                raise ValueError(f"{prefix} DONE must be non-negative")
            idx += 1
            break

        raise ValueError(f"unexpected line in {prefix} section: {line}")

    if done_ms < 0:
        raise ValueError(f"missing {prefix} DONE line")

    return SolverResult(events=events, path=path, done_ms=done_ms), idx


def _parse_ints(values: Iterable[str], context: str) -> tuple[int, ...]:
    try:
        return tuple(int(value) for value in values)
    except ValueError as exc:
        raise ValueError(f"{context} contains a non-integer field") from exc


def _check_bounds(x: int, y: int, width: int, height: int, prefix: str) -> None:
    if not (0 <= x < width and 0 <= y < height):
        raise ValueError(f"{prefix} coordinate out of bounds: ({x}, {y})")


def build_wall_surface(maze: MazeWalls) -> Any:
    surface = pygame.Surface((GRID_DRAW_SIZE, GRID_DRAW_SIZE))
    surface.fill(COLOR_OPEN)

    for y, row in enumerate(maze.grid):
        for x, is_wall in enumerate(row):
            color = COLOR_WALL if is_wall else COLOR_OPEN
            pygame.draw.rect(
                surface,
                color,
                pygame.Rect(x * CELL_SIZE, y * CELL_SIZE, CELL_SIZE, CELL_SIZE),
            )

    return surface


def draw_loading(screen: Any, title_font: Any, body_font: Any) -> None:
    screen.fill(COLOR_BG)
    title = title_font.render("PARALLEL MAZE SOLVER", True, COLOR_TEXT)
    body = body_font.render("Loading maze...", True, COLOR_TEXT)
    screen.blit(title, title.get_rect(center=(WINDOW_W // 2, TITLE_H // 2)))
    screen.blit(body, body.get_rect(center=(WINDOW_W // 2, WINDOW_H // 2)))
    pygame.display.flip()


def draw_frame(
    screen: Any,
    wall_surface: Any,
    title_font: Any,
    label_font: Any,
    body_font: Any,
    seq: SolverResult,
    par: SolverResult,
    elapsed_ms: int,
    paused: bool,
    seed: int,
) -> dict[str, Button]:
    screen.fill(COLOR_BG)

    pygame.draw.rect(screen, (34, 34, 58), pygame.Rect(0, 0, WINDOW_W, TITLE_H))
    pygame.draw.rect(
        screen,
        (32, 32, 52),
        pygame.Rect(0, WINDOW_H - STATUS_H, WINDOW_W, STATUS_H),
    )

    title = title_font.render("PARALLEL MAZE SOLVER - Sequential vs OpenMP BFS", True, COLOR_TEXT)
    screen.blit(title, title.get_rect(center=(WINDOW_W // 2, TITLE_H // 2)))

    seq_label = label_font.render("SEQUENTIAL BFS", True, COLOR_TEXT)
    par_label = label_font.render("PARALLEL BFS (OpenMP)", True, COLOR_TEXT)
    screen.blit(seq_label, (LEFT_PANEL_X, GRID_PANEL_Y - 34))
    screen.blit(par_label, (RIGHT_PANEL_X, GRID_PANEL_Y - 34))

    _draw_solver_panel(
        screen,
        wall_surface,
        LEFT_PANEL_X,
        LEFT_GRID_X,
        GRID_Y,
        seq.events,
        seq.path,
        elapsed_ms,
        seq.done_ms,
        COLOR_SEQ_VISITED,
        COLOR_SEQ_FRONT,
    )
    _draw_solver_panel(
        screen,
        wall_surface,
        RIGHT_PANEL_X,
        RIGHT_GRID_X,
        GRID_Y,
        par.events,
        par.path,
        elapsed_ms,
        par.done_ms,
        COLOR_PAR_VISITED,
        COLOR_PAR_FRONT,
    )

    seq_text = body_font.render(f"Sequential: {seq.done_ms / 1000:.2f}s", True, COLOR_TEXT)
    par_text = body_font.render(f"Parallel: {par.done_ms / 1000:.2f}s", True, COLOR_TEXT)
    seed_text = body_font.render(f"Seed: {seed}", True, COLOR_TEXT)
    state_label = "Paused" if paused else "Replay"
    status_text = body_font.render(f"{state_label}: {elapsed_ms / 1000:.2f}s", True, COLOR_TEXT)

    screen.blit(seq_text, (60, WINDOW_H - STATUS_H + 14))
    screen.blit(seed_text, (320, WINDOW_H - STATUS_H + 14))
    screen.blit(status_text, status_text.get_rect(center=(WINDOW_W // 2, WINDOW_H - STATUS_H // 2)))
    screen.blit(par_text, (WINDOW_W - par_text.get_width() - 60, WINDOW_H - STATUS_H + 14))

    buttons = {
        "pause": Button(
            label="Resume" if paused else "Pause",
            rect=(WINDOW_W // 2 + 170, WINDOW_H - STATUS_H + 8, 90, 34),
        ),
        "replay": Button(
            label="Replay",
            rect=(WINDOW_W // 2 + 275, WINDOW_H - STATUS_H + 8, 90, 34),
        ),
        "new_maze": Button(
            label="New Maze",
            rect=(WINDOW_W // 2 + 380, WINDOW_H - STATUS_H + 8, 110, 34),
        ),
    }
    for button in buttons.values():
        _draw_button(screen, body_font, button)
    return buttons


def _draw_solver_panel(
    screen: Any,
    wall_surface: Any,
    panel_x: int,
    grid_x: int,
    grid_y: int,
    events: list[VisitEvent],
    path: list[tuple[int, int]],
    elapsed_ms: int,
    done_ms: int,
    visited_color: tuple[int, int, int],
    front_color: tuple[int, int, int],
) -> None:
    panel_rect = pygame.Rect(panel_x, GRID_PANEL_Y, GRID_PANEL_SIZE, GRID_PANEL_SIZE)
    pygame.draw.rect(screen, (235, 235, 235), panel_rect, border_radius=14)
    pygame.draw.rect(screen, (18, 18, 32), panel_rect.inflate(-8, -8), border_radius=12)

    surface = wall_surface.copy()
    visible_events = [event for event in events if event.ts <= elapsed_ms]

    for event in visible_events[:-1]:
        _draw_cell(surface, event.x, event.y, visited_color)
    if visible_events:
        front = visible_events[-1]
        _draw_cell(surface, front.x, front.y, front_color)

    if elapsed_ms >= done_ms:
        for x, y in path:
            _draw_cell(surface, x, y, COLOR_PATH)

    _draw_cell(surface, 1, 1, COLOR_START)
    _draw_cell(surface, 99, 99, COLOR_END)
    screen.blit(surface, (grid_x, grid_y))


def _draw_cell(surface: Any, x: int, y: int, color: tuple[int, int, int]) -> None:
    pygame.draw.rect(
        surface,
        color,
        pygame.Rect(x * CELL_SIZE, y * CELL_SIZE, CELL_SIZE, CELL_SIZE),
    )


def _draw_button(screen: Any, font: Any, button: Button) -> None:
    rect = pygame.Rect(*button.rect)
    pygame.draw.rect(screen, (54, 54, 82), rect, border_radius=10)
    pygame.draw.rect(screen, (130, 130, 176), rect, width=2, border_radius=10)
    text = font.render(button.label, True, COLOR_TEXT)
    screen.blit(text, text.get_rect(center=rect.center))


def run_visualizer(solver_binary: Path, seed: int) -> int:
    if pygame is None:
        raise RuntimeError("pygame is not installed. Install it with 'pip3 install pygame'.")

    pygame.init()
    pygame.display.set_caption("Parallel Maze Solver")
    screen = pygame.display.set_mode((WINDOW_W, WINDOW_H))
    clock = pygame.time.Clock()

    title_font = pygame.font.SysFont("Avenir Next", 28, bold=True)
    label_font = pygame.font.SysFont("Avenir Next", 22, bold=True)
    body_font = pygame.font.SysFont("Avenir Next", 20)

    draw_loading(screen, title_font, body_font)

    maze, seq, par, wall_surface = _load_replay_data(solver_binary, seed)

    anim_start = pygame.time.get_ticks()
    max_done = max(seq.done_ms, par.done_ms)
    linger_ms = 2500
    running = True
    paused = False
    paused_elapsed = 0

    while running:
        for event in pygame.event.get():
            if event.type == pygame.QUIT:
                running = False
            elif event.type == pygame.MOUSEBUTTONDOWN and event.button == 1:
                button_map = draw_frame(
                    screen,
                    wall_surface,
                    title_font,
                    label_font,
                    body_font,
                    seq,
                    par,
                    paused_elapsed if paused else pygame.time.get_ticks() - anim_start,
                    paused,
                    seed,
                )
                mouse_pos = event.pos
                if _point_in_button(mouse_pos, button_map["pause"]):
                    if paused:
                        anim_start = pygame.time.get_ticks() - paused_elapsed
                        paused = False
                    else:
                        paused_elapsed = pygame.time.get_ticks() - anim_start
                        paused = True
                elif _point_in_button(mouse_pos, button_map["replay"]):
                    anim_start = pygame.time.get_ticks()
                    paused_elapsed = 0
                    paused = False
                elif _point_in_button(mouse_pos, button_map["new_maze"]):
                    seed = random.randint(1, 2_147_483_647)
                    draw_loading(screen, title_font, body_font)
                    maze, seq, par, wall_surface = _load_replay_data(solver_binary, seed)
                    anim_start = pygame.time.get_ticks()
                    paused_elapsed = 0
                    paused = False
                    max_done = max(seq.done_ms, par.done_ms)

        elapsed_ms = paused_elapsed if paused else pygame.time.get_ticks() - anim_start
        button_map = draw_frame(
            screen,
            wall_surface,
            title_font,
            label_font,
            body_font,
            seq,
            par,
            elapsed_ms,
            paused,
            seed,
        )
        pygame.display.flip()
        clock.tick(60)

        if not paused and elapsed_ms > max_done + linger_ms:
            anim_start = pygame.time.get_ticks()
            paused_elapsed = 0

    pygame.quit()
    return 0


def _point_in_button(point: tuple[int, int], button: Button) -> bool:
    x, y = point
    bx, by, bw, bh = button.rect
    return bx <= x <= bx + bw and by <= y <= by + bh


def _run_solver(solver_binary: Path, seed: int) -> list[str]:
    if not solver_binary.exists():
        raise FileNotFoundError(f"maze solver binary not found: {solver_binary}")

    result = subprocess.run(
        [str(solver_binary), str(seed)],
        capture_output=True,
        text=True,
        timeout=120,
        check=False,
    )
    if result.returncode != 0:
        raise RuntimeError(result.stderr.strip() or f"solver exited with code {result.returncode}")
    return result.stdout.splitlines()


def _load_replay_data(solver_binary: Path, seed: int) -> tuple[MazeWalls, SolverResult, SolverResult, Any]:
    lines = _run_solver(solver_binary, seed)
    maze, seq, par = parse_output(lines)
    wall_surface = build_wall_surface(maze)
    return maze, seq, par, wall_surface


def _resolve_cli(argv: list[str]) -> tuple[Path, int]:
    script_dir = Path(__file__).resolve().parent
    solver_binary = script_dir.parent / "cpp" / "build" / "maze_solver"
    seed = 42

    args = argv[1:]
    if args:
        first = Path(args[0]).expanduser()
        if first.exists():
            solver_binary = first.resolve()
            args = args[1:]

    if args:
        try:
            seed = int(args[0])
        except ValueError as exc:
            raise ValueError("seed must be an integer") from exc

    return solver_binary, seed


def main(argv: Optional[list[str]] = None) -> int:
    argv = argv or sys.argv
    try:
        solver_binary, seed = _resolve_cli(argv)
        return run_visualizer(solver_binary, seed)
    except Exception as exc:  # pragma: no cover - user-facing fatal path
        print(str(exc), file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
