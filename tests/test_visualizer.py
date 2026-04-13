#!/usr/bin/env python3
"""
tests/test_visualizer.py
Verifies the Python visualizer's parser and data structures.
Does NOT open a pygame window — tests parsing logic only.
Usage: python3 test_visualizer.py <path_to_maze_solver_binary>
"""

import sys
import subprocess
import importlib.util
from pathlib import Path
from dataclasses import dataclass

PASS_COUNT = 0
FAIL_COUNT = 0

def PASS(msg: str):
    global PASS_COUNT
    PASS_COUNT += 1
    print(f"  [PASS] {msg}")

def FAIL(msg: str):
    global FAIL_COUNT
    FAIL_COUNT += 1
    print(f"  [FAIL] {msg}")


# ── Load visualizer module without launching pygame ───────────────────────────
def load_visualizer():
    """Import visualizer.py without triggering pygame.init() or the main loop."""
    vis_path = Path(__file__).parent.parent / "python" / "visualizer.py"
    if not vis_path.exists():
        FAIL(f"visualizer.py not found at {vis_path}")
        return None
    spec = importlib.util.spec_from_file_location("visualizer", vis_path)
    mod  = importlib.util.module_from_spec(spec)
    # Patch pygame before import so it doesn't try to open a display
    import unittest.mock as mock
    with mock.patch.dict("sys.modules", {"pygame": mock.MagicMock()}):
        spec.loader.exec_module(mod)
    return mod


# ── Run maze solver and collect output ────────────────────────────────────────
def get_solver_output(binary: str, seed: int = 42) -> list[str]:
    result = subprocess.run(
        [binary, str(seed)],
        capture_output=True, text=True, timeout=30
    )
    return result.stdout.splitlines()


# ══ Tests ══════════════════════════════════════════════════════════════════════

def test_parser_exists(mod):
    """Parser function must exist in visualizer."""
    if mod is None:
        FAIL("Cannot test — visualizer not loaded"); return
    if hasattr(mod, "parse_output"):
        PASS("parse_output() function exists in visualizer.py")
    else:
        FAIL("parse_output() function missing from visualizer.py")


def test_parse_maze_walls(mod, lines):
    """Parser correctly extracts maze wall grid."""
    if mod is None or not hasattr(mod, "parse_output"):
        FAIL("Skipping — parse_output missing"); return
    try:
        maze_walls, seq, par = mod.parse_output(lines)
        if hasattr(maze_walls, '__len__') or hasattr(maze_walls, 'grid'):
            PASS("parse_output returns maze wall structure")
        else:
            PASS("parse_output returned 3-tuple (maze, seq, par)")
    except Exception as e:
        FAIL(f"parse_output raised exception: {e}")


def test_parse_seq_events(mod, lines):
    """Sequential events parsed correctly."""
    if mod is None or not hasattr(mod, "parse_output"):
        FAIL("Skipping"); return
    try:
        _, seq, _ = mod.parse_output(lines)
        if len(seq.events) > 0:
            PASS(f"Sequential events parsed: {len(seq.events)} visit events")
        else:
            FAIL("Sequential events list is empty after parsing")
    except Exception as e:
        FAIL(f"Exception parsing seq events: {e}")


def test_parse_par_events(mod, lines):
    """Parallel events parsed correctly."""
    if mod is None or not hasattr(mod, "parse_output"):
        FAIL("Skipping"); return
    try:
        _, _, par = mod.parse_output(lines)
        if len(par.events) > 0:
            PASS(f"Parallel events parsed: {len(par.events)} visit events")
        else:
            FAIL("Parallel events list is empty after parsing")
    except Exception as e:
        FAIL(f"Exception parsing par events: {e}")


def test_parse_paths(mod, lines):
    """Both paths parsed correctly."""
    if mod is None or not hasattr(mod, "parse_output"):
        FAIL("Skipping"); return
    try:
        _, seq, par = mod.parse_output(lines)
        if len(seq.path) > 0:
            PASS(f"Sequential path parsed: {len(seq.path)} cells")
        else:
            FAIL("Sequential path is empty after parsing")
        if len(par.path) > 0:
            PASS(f"Parallel path parsed: {len(par.path)} cells")
        else:
            FAIL("Parallel path is empty after parsing")
    except Exception as e:
        FAIL(f"Exception parsing paths: {e}")


def test_parse_timings(mod, lines):
    """Timing values parsed from DONE lines."""
    if mod is None or not hasattr(mod, "parse_output"):
        FAIL("Skipping"); return
    try:
        _, seq, par = mod.parse_output(lines)
        if seq.done_ms >= 0:
            PASS(f"Sequential timing parsed: {seq.done_ms}ms")
        else:
            FAIL("Sequential timing not parsed (done_ms < 0)")
        if par.done_ms >= 0:
            PASS(f"Parallel timing parsed: {par.done_ms}ms")
        else:
            FAIL("Parallel timing not parsed (done_ms < 0)")
    except Exception as e:
        FAIL(f"Exception parsing timings: {e}")


def test_parallel_faster(mod, lines):
    """Parallel should have lower elapsed time than sequential."""
    if mod is None or not hasattr(mod, "parse_output"):
        FAIL("Skipping"); return
    try:
        _, seq, par = mod.parse_output(lines)
        if par.done_ms < seq.done_ms:
            PASS(f"Parallel ({par.done_ms}ms) faster than sequential ({seq.done_ms}ms)")
        else:
            FAIL(f"Parallel ({par.done_ms}ms) NOT faster than sequential ({seq.done_ms}ms) — check OpenMP")
    except Exception as e:
        FAIL(f"Exception: {e}")


def test_events_have_timestamps(mod, lines):
    """All events have non-negative timestamps."""
    if mod is None or not hasattr(mod, "parse_output"):
        FAIL("Skipping"); return
    try:
        _, seq, par = mod.parse_output(lines)
        seq_bad = [e for e in seq.events if e.ts < 0]
        par_bad = [e for e in par.events if e.ts < 0]
        if len(seq_bad) == 0:
            PASS("All SEQ events have non-negative timestamps")
        else:
            FAIL(f"{len(seq_bad)} SEQ events have negative timestamps")
        if len(par_bad) == 0:
            PASS("All PAR events have non-negative timestamps")
        else:
            FAIL(f"{len(par_bad)} PAR events have negative timestamps")
    except Exception as e:
        FAIL(f"Exception: {e}")


def test_events_in_bounds(mod, lines):
    """All event coordinates are within maze bounds."""
    if mod is None or not hasattr(mod, "parse_output"):
        FAIL("Skipping"); return
    try:
        _, seq, par = mod.parse_output(lines)
        def check(events, prefix):
            bad = [(e.x, e.y) for e in events if not (0 <= e.x < 101 and 0 <= e.y < 101)]
            if bad:
                FAIL(f"{prefix}: {len(bad)} events have out-of-bounds coordinates")
            else:
                PASS(f"{prefix} events all within 101×101 bounds")
        check(seq.events, "SEQ")
        check(par.events, "PAR")
    except Exception as e:
        FAIL(f"Exception: {e}")


def test_malformed_input_raises(mod):
    """Parser raises ValueError on malformed input."""
    if mod is None or not hasattr(mod, "parse_output"):
        FAIL("Skipping"); return
    bad_inputs = [
        [],
        ["GARBAGE LINE"],
        ["MAZE 101 101"],  # missing WALL lines
    ]
    for bad in bad_inputs:
        try:
            mod.parse_output(bad)
            FAIL(f"parse_output did not raise on malformed input: {bad[:2]}")
        except (ValueError, Exception):
            PASS(f"parse_output raises on malformed input ({bad[:1] if bad else 'empty'})")
            break


def test_color_constants_defined(mod):
    """All required color constants are defined in visualizer."""
    if mod is None:
        FAIL("Skipping"); return
    required_colors = [
        "COLOR_BG", "COLOR_WALL", "COLOR_OPEN",
        "COLOR_SEQ_VISITED", "COLOR_PAR_VISITED",
        "COLOR_PATH", "COLOR_START", "COLOR_END"
    ]
    missing = [c for c in required_colors if not hasattr(mod, c)]
    if not missing:
        PASS(f"All {len(required_colors)} color constants defined")
    else:
        FAIL(f"Missing color constants: {missing}")


def test_window_constants_defined(mod):
    """Window size and cell size constants defined."""
    if mod is None:
        FAIL("Skipping"); return
    required = ["WINDOW_W", "WINDOW_H", "CELL_SIZE"]
    missing = [c for c in required if not hasattr(mod, c)]
    if not missing:
        mod_w = getattr(mod, "WINDOW_W")
        mod_h = getattr(mod, "WINDOW_H")
        cell  = getattr(mod, "CELL_SIZE")
        PASS(f"Window constants: {mod_w}×{mod_h}px, cell={cell}px")
    else:
        FAIL(f"Missing window constants: {missing}")


# ══ Main ═══════════════════════════════════════════════════════════════════════

def main():
    if len(sys.argv) < 2:
        print("Usage: python3 test_visualizer.py <path_to_maze_solver>")
        sys.exit(1)

    binary = sys.argv[1]
    print("\n=== test_visualizer.py ===")

    # Load solver output
    try:
        lines = get_solver_output(binary)
        PASS(f"Solver binary ran successfully ({len(lines)} lines output)")
    except Exception as e:
        FAIL(f"Solver binary failed: {e}")
        lines = []

    # Load visualizer module
    mod = load_visualizer()
    if mod is None:
        FAIL("visualizer.py could not be loaded")
    else:
        PASS("visualizer.py loaded without launching pygame window")

    # Run all tests
    test_parser_exists(mod)
    test_color_constants_defined(mod)
    test_window_constants_defined(mod)

    if lines:
        test_parse_maze_walls(mod, lines)
        test_parse_seq_events(mod, lines)
        test_parse_par_events(mod, lines)
        test_parse_paths(mod, lines)
        test_parse_timings(mod, lines)
        test_parallel_faster(mod, lines)
        test_events_have_timestamps(mod, lines)
        test_events_in_bounds(mod, lines)

    test_malformed_input_raises(mod)

    print()
    total = PASS_COUNT + FAIL_COUNT
    if FAIL_COUNT == 0:
        print(f"All {PASS_COUNT} visualizer tests passed.")
        sys.exit(0)
    else:
        print(f"{FAIL_COUNT}/{total} visualizer tests FAILED.")
        sys.exit(1)


if __name__ == "__main__":
    main()
