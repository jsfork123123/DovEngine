"""Measure runtime frame telemetry, process cost and optional NVIDIA device load.

Usage: python tests/Benchmark.py path/to/DovRuntime[.exe] --frames 180
Runs copies of the samples and does not change any original project.
"""
from pathlib import Path
import argparse
import json
import shutil
import statistics
import subprocess
import tempfile
import time

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("runtime", type=Path)
parser.add_argument("--frames", type=int, default=180)
parser.add_argument("--width", type=int, default=1024)
parser.add_argument("--height", type=int, default=640)
parser.add_argument("--scale", type=float, default=1.0)
parser.add_argument("--aa", type=int, choices=[0, 1, 2, 4, 8], default=0)
args = parser.parse_args()
try:
    import psutil
except ImportError:
    psutil = None
if args.frames < 4:
    parser.error("Use at least four frames")
examples = Path(__file__).resolve().parents[1] / "examples"
smi = shutil.which("nvidia-smi")
for name in ["CoreDemo", "SkyPilot", "BeaconIsland"]:
    with tempfile.TemporaryDirectory() as temp:
        assets = Path(temp) / "Assets"
        shutil.copytree(examples / name / "Assets", assets)
        config = dict(width=args.width, height=args.height, scale=args.scale,
                      fps=0, vsync=False, overrideScene=True, aa=args.aa)
        (assets / "Graphics.json").write_text(json.dumps(config))
        command = [str(args.runtime.resolve()), str(assets / "Scenes/Main.dovscene"),
                   "--vk", "--frames", str(args.frames)]
        cpu = peak = 0
        loads = []
        prev = 0
        with tempfile.TemporaryFile() as output:
            start = time.perf_counter()
            task = subprocess.Popen(command, stdout=output, stderr=subprocess.STDOUT)
            process = psutil.Process(task.pid) if psutil else None
            while task.poll() is None:
                if process:
                    try:
                        t = process.cpu_times()
                        cpu = max(cpu, t.user + t.system)
                        peak = max(peak, process.memory_info().rss)
                    except psutil.Error:
                        pass
                if smi and time.perf_counter() - prev > .5:
                    prev = time.perf_counter()
                    try:
                        sample = subprocess.check_output(
                            [smi, "--id=0", "--query-gpu=utilization.gpu",
                             "--format=csv,noheader,nounits"], timeout=2, text=True)
                        loads.append(float(sample.strip()))
                    except (ValueError, OSError, subprocess.SubprocessError):
                        smi = None
                time.sleep(.025)
            elapsed = time.perf_counter() - start
            output.seek(0)
            log = output.read().decode(errors="replace")
        if task.returncode or "Validation Error" in log or "VUID-" in log or "SYNC-HAZARD" in log:
            raise RuntimeError(log)
        print(name, next(line for line in log.splitlines() if line.startswith("frames=")))
        print("  Process CPU (100% per logical core)", round(cpu*100/elapsed, 1) if cpu else "unavailable",
              "  peak sampled RSS MiB", round(peak/1048576, 1) if peak else "unavailable",
              "  GPU 0 utilization (%)", round(statistics.mean(loads), 1) if loads else "unavailable")
