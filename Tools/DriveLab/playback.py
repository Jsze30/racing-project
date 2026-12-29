"""Run one recorded drive in the packaged Mac Development game."""

import re
import subprocess
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
GAME = ROOT / "Artifacts/Development/Mac/The Racing Project.app/Contents/MacOS/Nightspan"


def stop(process):
    if process.poll() is None:
        process.terminate()
        try:
            process.wait(timeout=10)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait()


def measure(game, sampler, timeout):
    executable, output = sampler
    meter = subprocess.Popen([executable, str(game.pid), str(timeout + 1)], stdout=output)
    try:
        deadline = time.monotonic() + timeout
        while game.poll() is None:
            try:
                game.wait(timeout=1)
            except subprocess.TimeoutExpired:
                if time.monotonic() >= deadline:
                    raise subprocess.TimeoutExpired(game.args, timeout)
                if meter.poll() is not None and game.poll() is None:
                    raise RuntimeError("Memory sampler exited during the drive")
        if meter.wait(timeout=5):
            raise RuntimeError("Memory sampling failed")
    finally:
        stop(meter)


def play(scene, car, preset, *flags, size=(1280, 720), sampler=None, record=None, timeout=120):
    if not GAME.is_file():
        raise SystemExit("Build the Mac Development app first with Tools/Build/mac.sh Development")
    width, height = size
    args = [
        GAME,
        "-unattended",
        "-NoWrite",
        "-NoSplash",
        "-NoScreenMessages",
        "-NoPause",
        "-windowed",
        f"-ResX={width}",
        f"-ResY={height}",
        "-RenderOffscreen",
        "-DefaultViewportMouseCaptureMode=NoCapture",
        "-ini:Input:[/Script/Engine.InputSettings]:bCaptureMouseOnLaunch=False",
        "-stdout",
        "-FullStdOutLogOutput",
        f"-NightDrive={scene}",
        f"-NightVehicle={car}",
        f"-Night{preset}",
        *flags,
    ]
    # File output also preserves a failed drive and prevents the pipe filling on long tours.
    with (
        record.open("w+", errors="replace")
        if record
        else tempfile.TemporaryFile(mode="w+", errors="replace")
    ) as output:
        game = subprocess.Popen(args, stdout=output, stderr=subprocess.STDOUT)
        try:
            if sampler:
                measure(game, sampler, timeout)
            else:
                game.wait(timeout=timeout)
        finally:
            stop(game)
        output.seek(0)
        log = output.read()

    error = re.search(
        r"^.*(?:Fatal error|Error:|Ensure condition failed|Failed to load).*$", log, re.MULTILINE
    )
    if game.returncode or error or "emergencyResets=0" not in log:
        raise RuntimeError(f"{scene} {car} {preset} failed\n{error[0] if error else log[-1200:]}")
    return log
