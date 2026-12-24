"""Measure frame times and process memory on the Nightspan Mac driving routes."""

import argparse
import csv
import re
import subprocess
import tempfile
from datetime import datetime
from pathlib import Path

from playback import ROOT, play

DRIVES = (
    ("crown", "Kestrel"),
    ("lantern", "Wraith"),
    ("hero", "Vesper"),
    ("tunnel", "Halcyon"),
    ("highbank", "Kite"),
)
# Expected output size and percentages logged by the packaged game for each reference run.
VIEWPORTS = {
    "Core": ((1280, 720, 75, 100), (2560, 1664, 74, 47)),
    "High": ((1920, 1080, 85, 100), (3024, 1964, 64, 79)),
}


def measurements(log, memory, scene, car, preset, retina):
    fps = 60 if preset == "High" else 30
    warmup = fps * (6 if scene == "tour" else 4)
    start = re.search(rf"NightDrive {scene} car=\d+ .* fps={fps} warmup={warmup} dir=", log)
    if not start or f"-NightVehicle={car} " not in log or f"-Night{preset} " not in log:
        raise RuntimeError(f"Unexpected start for {scene} {car} {preset}")
    width, height, primary, output = VIEWPORTS[preset][retina]
    viewport = re.findall(r"Nightspan viewport=(\d+x\d+) render=(\d+)% output=(\d+)%", log)
    if not viewport or viewport[-1] != (f"{width}x{height}", str(primary), str(output)):
        raise RuntimeError(f"Unexpected viewport for {scene}: {viewport}")
    if "render mode: NonRealtime" not in log or "Nightspan audio skipped" in log:
        raise RuntimeError(f"Missing offline audio for {scene}")
    timing = re.search(
        r"NightDrive render frames=(\d+) fps=([\d.]+) median=([\d.]+)ms p95=([\d.]+)ms "
        r"p99=([\d.]+)ms max=([\d.]+)ms late=(\d+)",
        log,
    )
    end = re.search(r"NightDrive completed=(\d+)/\1 sim=[\d.]+s wall=([\d.]+)s", log)
    if not timing or not end or end[1] != timing[1]:
        raise RuntimeError(f"Missing final frame or timing for {scene}")
    if scene == "tour":
        gates = re.findall(r"NightDrive tour gate=(\d+)/111 ", log)
        if list(map(int, gates)) != list(range(1, 112)) or "tour complete at 111 gates" not in log:
            raise RuntimeError("Tour did not finish all 111 checkpoints in order")
    elif int(end[1]) != 15 * fps:
        raise RuntimeError(f"Expected 15 seconds of driving for {scene}")

    with memory.open(newline="") as handle:
        samples = list(csv.DictReader(handle))
    if not samples or any(not row.get("lifetime_peak_bytes") for row in samples):
        raise RuntimeError(f"Missing footprint for {scene}")
    first, last = (
        datetime.strptime(row["utc"], "%Y-%m-%dT%H:%M:%SZ") for row in (samples[0], samples[-1])
    )
    if (last - first).total_seconds() < float(end[2]) or len({r["pid"] for r in samples}) != 1:
        raise RuntimeError(f"Incomplete memory sampling for {scene}")
    peak = max(int(row["lifetime_peak_bytes"]) for row in samples)
    pressure = sorted({row["pressure"] or "unavailable" for row in samples})
    machine = re.search(r"LogInit: OS: (.+)", log)
    ram = re.search(r"LogInit: Memory total: Physical=([\d.]+)GB", log)
    build = re.search(r"LogInit: Engine Version: (.+)", log)
    return {
        "machine": machine[1] if machine else "",
        "ram_gb": ram[1] if ram else "",
        "engine": build[1] if build else "",
        "preset": preset,
        "scene": scene,
        "car": car,
        "viewport": viewport[-1][0],
        "render_percent": viewport[-1][1],
        "output_percent": viewport[-1][2],
        "frames": timing[1],
        "elapsed_s": end[2],
        "fps": timing[2],
        "budget_ms": round(1000 / fps, 3),
        "median_ms": timing[3],
        "p95_ms": timing[4],
        "p99_ms": timing[5],
        "max_ms": timing[6],
        "over_125pct": timing[7],
        "peak_bytes": peak,
        "pressure": " ".join(pressure),
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("preset", choices=["Core", "High"])
    parser.add_argument("--retina", action="store_true", help="Use the larger laptop viewport")
    parser.add_argument(
        "--tour", action="store_true", help="Run one 63 km tour instead of five drives"
    )
    args = parser.parse_args()
    high = args.preset == "High"
    fps = 60 if high else 30
    size = VIEWPORTS[args.preset][args.retina][:2]
    drives = [("tour", "Kestrel" if high else "Kite")] if args.tour else DRIVES

    parent = ROOT / "Saved/DriveLab"
    parent.mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix=args.preset + "-", dir=parent))
    print(f"Local results in {folder}", flush=True)
    with tempfile.TemporaryDirectory() as temp, (folder / "summary.csv").open("w", newline="") as f:
        sampler = Path(temp) / "footprint"
        subprocess.run(["swiftc", ROOT / "Tools/Build/footprint.swift", "-o", sampler], check=True)
        writer = None
        for scene, car in drives:
            print(f"{args.preset} {scene} {car}", end="  ", flush=True)
            flags = [
                f"-NightFPS={fps}",
                f"-NightWarmup={fps * (6 if args.tour else 4)}",
                f"-NightTake={folder.name}",
            ]
            if not args.tour:
                flags.append(f"-NightLength={fps * 15}")
            if scene == "hero":
                flags.append(f"-NightLeadIn={fps * 4}")
            if scene == "tunnel":
                flags.append("-NightCamera=cockpit")
            memory = folder / f"{scene}.csv"
            with memory.open("w") as output:
                log = play(
                    scene,
                    car,
                    args.preset,
                    "-NonRealtimeAudio",
                    *flags,
                    size=size,
                    sampler=(sampler, output),
                    record=folder / f"{scene}.log",
                    timeout=10800 if args.tour else 180,
                )
            stats = measurements(log, memory, scene, car, args.preset, args.retina)
            if writer is None:
                writer = csv.DictWriter(f, fieldnames=list(stats))
                writer.writeheader()
            writer.writerow(stats)
            f.flush()
            print(
                f"{stats['fps']} FPS  p95 {stats['p95_ms']} ms  budget {stats['budget_ms']} ms  "
                f"{stats['over_125pct']} over 125%  "
                f"{stats['peak_bytes'] / 1e9:.2f} GB  pressure {stats['pressure']}",
                flush=True,
            )


if __name__ == "__main__":
    main()
