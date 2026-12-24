"""Drive both turns in every vehicle with the packaged Mac Development game."""

import re
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
GAME = ROOT / "Artifacts/Development/Mac/Nightspan.app/Contents/MacOS/Nightspan"
QUAY_ROAD = 170
PASS_ROAD = 259

# Each driver starts far enough back to reach the corner at speed.
# Keyboard runs use the game's 120 Hz key events. Analog runs use 30 Hz samples.
# Quay Boulevard to Terminal Road: keyboard start (m), keys, frames, then
# analog start (m) and frames spent accelerating, braking and steering right.
QUAY = {
    "Kestrel": (79.94, "24.W.412,436.S.116,552.D.208,808.W.108", 230, 75.91, 103, 38, 54),
    "Alba": (88.67, "24.W.300,324.S.120,444.D.268,760.W.108", 218, 85.24, 75, 38, 55),
    "Vesper": (94.83, "24.W.244,268.S.104,372.D.200,620.W.108", 183, 90.78, 60, 37, 51),
    "Halcyon": (92.94, "24.W.256,280.S.112,392.D.236,676.W.108", 197, 89.86, 63, 37, 52),
    "Kite": (84.20, "24.W.356,380.S.136,516.D.188,752.W.108", 216, 76.48, 89, 42, 63),
    "Wraith": (79.09, "24.W.400,424.S.140,564.D.208,820.W.108", 233, 71.18, 100, 41, 71),
}

# Highbank Pass: same keyboard columns, then analog start (m), acceleration
# frames, coasting frames after braking, steering frames and stick deflection.
HIGHBANK = {
    "Kestrel": (2970.22, "24.W.348,372.S.32,484.D.48,592.W.180", 194, 2970.59, 86, 11, 32, 0.325),
    "Alba": (2977.05, "24.W.256,280.S.32,412.D.52,524.W.180", 177, 2977.05, 64, 12, 32, 0.325),
    "Vesper": (2979.81, "24.W.212,236.S.32,372.D.48,480.W.180", 166, 2979.93, 52, 11, 32, 0.325),
    "Halcyon": (2979.19, "24.W.220,244.S.32,360.D.48,468.W.180", 163, 2979.06, 55, 11, 32, 0.325),
    "Kite": (2973.51, "24.W.300,324.S.32,432.D.64,556.W.180", 185, 2973.74, 74, 11, 27, 0.625),
    "Wraith": (2971.24, "24.W.332,356.S.32,480.D.72,612.W.180", 199, 2971.24, 83, 7, 32, 0.575),
}


def analog(road, gas, delay, steer, stick=0.9):
    samples = [(0, 0, 0)] * 6 + [(0, 1, 0)] * gas
    if road == QUAY_ROAD:
        samples += [(0, 0, 0.6)] * delay + [(stick, 0.06, 0)] * steer
        return samples + [(0, 0.06, 0)] * 12 + [(0, 0.6, 0)] * 27
    samples += [(0, 0, 0.4)] * 15 + [(0, 0, 0)] * delay
    return samples + [(stick, 0.08, 0)] * steer + [(0, 0.08, 0)] * 15 + [(0, 0.45, 0)] * 45


def drive(road, car, start, frames, preset, *inputs):
    args = [
        GAME,
        "-unattended",
        "-NoWrite",
        "-NoSplash",
        "-NoScreenMessages",
        "-NoPause",
        "-windowed",
        "-ResX=1280",
        "-ResY=720",
        "-RenderOffscreen",
        "-nosound",
        "-stdout",
        "-FullStdOutLogOutput",
        "-NightDrive=road",
        "-NightFPS=30",
        "-NightWarmup=96",
        f"-NightRoad={road}",
        f"-NightVehicle={car}",
        f"-NightStation={start}",
        f"-NightLength={frames}",
        f"-Night{preset}",
        *inputs,
    ]
    run = subprocess.run(
        args,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        errors="replace",
        timeout=120,
        check=False,
    )
    log = run.stdout
    final = re.search(
        rf"NightDrive completed={frames}/{frames} .*?xyz=\(([^)]+)\)m speed=([.\d]+)", log
    )
    error = re.search(
        r"^.*(?:Fatal error|Error:|Ensure condition failed|Failed to load).*$", log, re.MULTILINE
    )
    if run.returncode or error or not final or "emergencyResets=0" not in log:
        raise RuntimeError(f"{road} {car} {preset} failed\n{error[0] if error else log[-1200:]}")

    # Check the exit lane and elevation, allowing different stopping distances
    # and exit speeds for each vehicle. The pass descends as it bends east.
    x, y, z = map(float, final[1].split(","))
    speed = float(final[2])
    if road == QUAY_ROAD:
        on_line = -1535 < x < -1512 and abs(y - 1018.45) < 1 and abs(z - 6) < 0.5
    else:
        on_line = (
            1175 < x < 1202 and abs(y + 2354.7 - 0.12 * (x - 1180)) < 1 and abs(z - 59.5) < 0.8
        )
    if not on_line or speed < (25 if road == QUAY_ROAD else 60):
        raise RuntimeError(f"{road} {car} {preset} missed the turn at {final[1]}, {speed} km/h")
    print(f"{road} {car:8} {preset}  {final[1]} m  {speed:.2f} km/h", flush=True)
    return log


def main():
    if not GAME.is_file():
        raise SystemExit("Build the Mac Development app first with Tools/Build/mac.sh Development")
    for road, cases in ((QUAY_ROAD, QUAY), (PASS_ROAD, HIGHBANK)):
        for car, (start, keys, frames, pad_start, *timing) in cases.items():
            log = drive(road, car, start, frames, "High", "-NightKeyHz=120", f"-NightKeys={keys}")
            # Ask the game where its sandbox lives. Only create a temporary
            # input file there, so the same commands work on a fresh install.
            directory = re.search(
                r"NightDrive road car=.*? dir=(.+)/Captures/road$", log, re.MULTILINE
            )
            if not directory:
                raise RuntimeError("Missing playback directory in NightDrive log")
            inputs = Path(directory[1]) / "Inputs"
            inputs.mkdir(parents=True, exist_ok=True)
            samples = analog(road, *timing)
            with tempfile.NamedTemporaryFile(mode="w", dir=inputs, suffix=".csv") as controls:
                for steer, gas, brake in samples:
                    controls.write(f"{steer},{gas},{brake}\n")
                controls.flush()
                drive(
                    road,
                    car,
                    pad_start,
                    len(samples),
                    "Core",
                    f"-NightInput={Path(controls.name).name}",
                )


if __name__ == "__main__":
    main()
