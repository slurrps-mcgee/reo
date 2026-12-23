#!/usr/bin/env python3
"""Frame rate, frame time, pacing, 1% lows, render and input latency from a recorded session.

Record with Developer > Record frame timing (REO_FRAME_PACING_FILE), play, close the game, then:
    python3 tools/play_timing/report.py <session folder>
The session folder holds frames.csv (presenter), updates.csv and input.csv
(runtime/diagnostics/play_timing.h). Writes play-timing.txt and play-timing.json there.

Definitions
- Game frame: one picture from the game. Its frame time is the time between two flips.
- 1% low / 0.1% low: frames per second over the slowest 1% / 0.1% of frames.
- Late frame: longer than 1.5x the median frame time. Switches: a short frame next to a long one
  (60/30 judder). Stalls (frames over 250 ms, mostly loading) are listed and left out of the rates.
- Render latency: from the start of an update's game logic to the present of the picture it
  drew. The game draws an update's picture while running the next one, so the picture flips at
  the end of the next update's frame wait. It is shown by the scanout of the vblank that ended
  that wait: the runtime takes it right after the game's VBLANK_START handlers flip the display
  buffer, before the game thread returns from the wait, so it comes just before the flip time
  (0.05 ms in a 60 fps run). The first scanout after the flip time is the next vblank's, one
  refresh later (reports before PR #33 used it, adding about 16.7 ms at 60 fps).
- Input latency: from the first poll that saw a pad change (window thread, once per presented
  frame) to the present of the first picture drawn after the game got it (pad feeder, then the
  next update's logic). Not included: up to one poll interval before the poll saw the change,
  the controller's own USB or Bluetooth delay, and the monitor.
"""
import bisect
import json
import os
import statistics
import sys

STALL_NS = 250_000_000
SAME_VBLANK_NS = 2_000_000  # a scanout this close before a flip belongs to the same vblank
MINUTE_NS = 60_000_000_000


def rows(path):
    out = []
    with open(path) as f:
        for line in f:
            if line[0].isdigit():
                out.append(line.rstrip("\n").split(","))
    return out


def pct(values, p):
    if not values:
        return 0.0
    ordered = sorted(values)
    return ordered[min(len(ordered) - 1, int(p / 100 * len(ordered)))]


def low_fps(frame_ms, share):
    """Frames per second over the slowest `share` of frames."""
    if not frame_ms:
        return 0.0
    worst = sorted(frame_ms, reverse=True)[:max(1, int(len(frame_ms) * share))]
    return 1000.0 / statistics.mean(worst)


def frame_stats(times_ns):
    """times_ns: when each picture changed. Returns stats over the gaps, stalls left out."""
    gaps = [(b - a, b) for a, b in zip(times_ns, times_ns[1:]) if b > a]
    stalls = [(g, t) for g, t in gaps if g >= STALL_NS]
    ms = [g / 1e6 for g, _ in gaps if g < STALL_NS]
    if not ms:
        return {"frames": 0}, stalls
    med = statistics.median(ms)
    late = [m > med * 1.5 for m in ms]
    switches = sum(1 for a, b in zip(late, late[1:]) if a != b)
    seconds = sum(ms) / 1000
    return {
        "frames": len(ms),
        "seconds": round(seconds, 1),
        "avg_fps": round(len(ms) / seconds, 1),
        "low_1pct_fps": round(low_fps(ms, 0.01), 1),
        "low_0_1pct_fps": round(low_fps(ms, 0.001), 1),
        "frame_ms_avg": round(statistics.mean(ms), 2),
        "frame_ms_p50": round(med, 2),
        "frame_ms_p95": round(pct(ms, 95), 2),
        "frame_ms_p99": round(pct(ms, 99), 2),
        "frame_ms_max": round(max(ms), 1),
        "frame_ms_stdev": round(statistics.pstdev(ms), 2),
        "late_pct": round(100 * sum(late) / len(ms), 1),
        "switches_per_s": round(switches / seconds, 2),
        "over_50ms": sum(1 for m in ms if m > 50),
        "over_100ms": sum(1 for m in ms if m > 100),
    }, stalls


def dist(values_ms):
    if not values_ms:
        return {"count": 0}
    return {"count": len(values_ms), "avg": round(statistics.mean(values_ms), 1),
            "p50": round(pct(values_ms, 50), 1), "p95": round(pct(values_ms, 95), 1),
            "p99": round(pct(values_ms, 99), 1), "max": round(max(values_ms), 1)}


def main(folder):
    frames = [list(map(int, r)) for r in rows(os.path.join(folder, "frames.csv"))]
    updates = [list(map(int, r)) for r in rows(os.path.join(folder, "updates.csv"))]
    inputs = [[int(r[0]), int(r[1]), int(r[2], 16), int(r[3], 16)]
              for r in rows(os.path.join(folder, "input.csv"))]
    report = {}

    # Presenter: every frame put on the monitor (repeats included).
    present = [f[3] for f in frames if f[3]]
    report["presenter"], _ = frame_stats(present)
    report["presenter"]["work_ms"] = dist([(f[3] - f[1]) / 1e6 for f in frames if f[3] and f[1]])

    # Game frames: one per flip.
    flip_times = [u[2] for u in updates if u[2]]
    report["game"], stalls = frame_stats(flip_times)
    report["game"]["held_30_pct"] = round(100 * sum(u[6] for u in updates) / max(1, len(updates)), 1)
    report["game"]["dma_wait_ms"] = dist([(u[1] - u[0]) / 1e6 for u in updates if u[1] and u[0]])
    starts = [t for t in (present[:1] + flip_times[:1])]
    t0 = min(starts) if starts else 0
    report["stalls"] = [{"at_min": round((t - g - t0) / MINUTE_NS, 2), "ms": round(g / 1e6)} for g, t in stalls]

    # When a flip reaches the screen: the scanout of the vblank that ended the frame wait, taken
    # just before the game thread returns from it (within SAME_VBLANK_NS before the flip time);
    # without one (the presenter skips an unchanged display), the first scanout after it.
    scanouts = sorted((f[2], f[3]) for f in frames if f[2] and f[3])
    scan_t = [s for s, _ in scanouts]

    def shown(flip_ns):
        i = bisect.bisect_right(scan_t, flip_ns)
        if i > 0 and flip_ns - scan_t[i - 1] <= SAME_VBLANK_NS:
            return scanouts[i - 1][1]
        return scanouts[i][1] if i < len(scanouts) else None

    # Render latency: logic start of update k -> picture flipped in update k+1 -> presented.
    logic = [u[3] for u in updates]
    render = []
    shown_after = []  # per update k: when the picture its logic drew was shown
    for k in range(len(updates) - 1):
        nxt = updates[k + 1]
        s = shown(nxt[2]) if nxt[2] else None
        shown_after.append(s)
        if s and logic[k] and s - logic[k] < STALL_NS:
            render.append((s - logic[k]) / 1e6)
    report["render_latency_ms"] = dist(render)

    # Input latency.
    poll = [(b - a) / 1e6 for a, b in zip(present, present[1:]) if b - a < STALL_NS]
    stages = {"to_feeder": [], "to_game": [], "to_screen": [], "total": []}
    total_press, total_release = [], []
    for seen, fed, before, after in inputs:
        if not fed:
            continue
        k = bisect.bisect_left(logic, fed)
        if k >= len(shown_after) or not shown_after[k]:
            continue
        s = shown_after[k]
        if s - seen >= STALL_NS:
            continue
        stages["to_feeder"].append((fed - seen) / 1e6)
        stages["to_game"].append((logic[k] - fed) / 1e6)
        stages["to_screen"].append((s - logic[k]) / 1e6)
        stages["total"].append((s - seen) / 1e6)
        (total_press if after & ~before else total_release).append((s - seen) / 1e6)
    report["input_latency_ms"] = {name: dist(v) for name, v in stages.items()}
    report["input_latency_ms"]["presses"] = dist(total_press)
    report["input_latency_ms"]["releases"] = dist(total_release)
    report["input_latency_ms"]["poll_interval_avg"] = round(statistics.mean(poll), 1) if poll else 0

    # Per minute, for matching with what was on screen.
    minutes = []
    end = flip_times[-1] if flip_times else t0
    for m in range(int((end - t0) // MINUTE_NS) + 1):
        a, b = t0 + m * MINUTE_NS, t0 + (m + 1) * MINUTE_NS
        g, _ = frame_stats([t for t in flip_times if a <= t < b])
        held = [u[6] for u in updates if a <= u[0] < b]
        changes = sum(1 for i in inputs if a <= i[0] < b)
        minutes.append({"minute": m, "fps": g.get("avg_fps", 0), "low_1pct": g.get("low_1pct_fps", 0),
                        "late_pct": g.get("late_pct", 0), "switches_per_s": g.get("switches_per_s", 0),
                        "held_30_pct": round(100 * sum(held) / max(1, len(held))), "inputs": changes})
    report["minutes"] = minutes

    with open(os.path.join(folder, "play-timing.json"), "w") as f:
        json.dump(report, f, indent=1)
    text = render_text(report)
    with open(os.path.join(folder, "play-timing.txt"), "w") as f:
        f.write(text)
    print(text)


def render_text(r):
    g, p, il = r["game"], r["presenter"], r["input_latency_ms"]
    lines = []
    if g.get("frames"):
        lines += [
            f"Game frames: {g['frames']} over {g['seconds']} s (stalls over 250 ms left out)",
            f"  Frame rate   avg {g['avg_fps']} fps   1% low {g['low_1pct_fps']}   0.1% low {g['low_0_1pct_fps']}",
            f"  Frame time   avg {g['frame_ms_avg']} ms   p50 {g['frame_ms_p50']}   p95 {g['frame_ms_p95']}   "
            f"p99 {g['frame_ms_p99']}   max {g['frame_ms_max']}   stdev {g['frame_ms_stdev']}",
            f"  Pacing       late {g['late_pct']}%   60/30 switches {g['switches_per_s']}/s   "
            f"held at 30: {g['held_30_pct']}% of updates   >50 ms: {g['over_50ms']}   >100 ms: {g['over_100ms']}",
        ]
    if p.get("frames"):
        lines.append(f"Presenter: avg {p['avg_fps']} fps   1% low {p['low_1pct_fps']}   "
                     f"p99 {p['frame_ms_p99']} ms   work per present p50 {p['work_ms'].get('p50')} ms")

    def d(x):
        if not x.get("count"):
            return "none"
        return f"avg {x['avg']}  p50 {x['p50']}  p95 {x['p95']}  p99 {x['p99']}  max {x['max']} ms"
    lines.append(f"Render latency (logic start to present): {d(r['render_latency_ms'])}")
    lines.append(f"Input latency, {il['total'].get('count', 0)} pad changes (poll to present): {d(il['total'])}")
    lines.append(f"  presses {d(il['presses'])}")
    lines.append(f"  poll -> feeder {d(il['to_feeder'])}")
    lines.append(f"  feeder -> game logic {d(il['to_game'])}")
    lines.append(f"  game logic -> present {d(il['to_screen'])}")
    lines.append(f"  not measured: up to one poll ({il['poll_interval_avg']} ms) before the poll, controller and monitor")
    if r["stalls"]:
        lines.append("Stalls over 250 ms (minute: ms): " +
                     ", ".join(f"{s['at_min']}: {s['ms']}" for s in r["stalls"][:40]))
    lines.append("Per minute: fps / 1% low / late% / switches per s / held% / pad changes")
    for m in r["minutes"]:
        lines.append(f"  {m['minute']:3d}  {m['fps']:5.1f} {m['low_1pct']:5.1f} {m['late_pct']:5.1f}% "
                     f"{m['switches_per_s']:5.2f} {m['held_30_pct']:3d}% {m['inputs']:4d}")
    return "\n".join(lines) + "\n"


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    main(sys.argv[1])
