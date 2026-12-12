"""Offline, serial diagnostic of llama-common's MTP path, separate from HTTP."""
import argparse
import re
import subprocess
import time
from pathlib import Path

from advanced_inference_validation import atomic_write_evidence, sha256


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("binary", "gguf", "output"):
        parser.add_argument("--" + key, required=True, type=Path)
    parser.add_argument("--layers", type=int, default=12)
    parser.add_argument("--tokens", type=int, default=96)
    parser.add_argument("--depth", nargs="+", type=int, choices=range(1, 5), default=[1, 2, 3, 4])
    args = parser.parse_args()
    if args.output.exists() or not args.gguf.is_file() or not 1 <= args.tokens <= 1024 or args.layers < 0:
        parser.error("Use an existing GGUF, a new report path and valid limits")
    prompt = "Continúa la secuencia sin explicaciones hasta 200: 1, 2, 3, 4, 5,"
    flags = ["-ngl", str(args.layers), "--fit", "off", "-c", "4096", "-b", "512", "-ub", "256",
             "-n", str(args.tokens), "--temp", "0", "--seed", "1234", "--spec-type", "draft-mtp"]
    report = dict(binary_sha256=sha256(args.binary), first_file_sha256=sha256(args.gguf),
                  model=args.gguf.name, flags=flags, prompt=prompt, runs=[])
    for depth in args.depth:
        row = dict(depth=depth, status="incomplete")
        report["runs"].append(row)
        atomic_write_evidence(args.output, report)
        start = time.monotonic()
        cmd = [str(args.binary.resolve()), "-m", str(args.gguf.resolve()), "-p", prompt, *flags,
               "--spec-draft-n-max", str(depth)]
        try:
            run = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=300)
        except subprocess.TimeoutExpired:
            row["status"] = "timeout"
        else:
            log = run.stdout.decode("utf8", errors="replace")
            args.output.with_suffix(f".depth{depth}.log").write_text(log, encoding="utf8")
            row.update(exit_code=run.returncode, status="failed")
            for field in ("n_predict", "n_drafted", "n_accept"):
                match = re.search(rf"\b{field}\s*=\s*(\d+)", log)
                if match:
                    row[field] = int(match[1])
            speed = re.search(r"decoded\s+\d+ tokens in\s+[\d.]+ seconds, speed:\s+([\d.]+) t/s", log)
            if (not run.returncode and speed and row.get("n_predict", 0) > 0 and
                    0 <= row.get("n_accept", -1) <= row.get("n_drafted", 0) and row.get("n_drafted", 0)):
                row.update(status="measured", decode_tps=float(speed[1]),
                           rejected=row["n_drafted"] - row["n_accept"],
                           acceptance=row["n_accept"] / row["n_drafted"])
        row["wall_seconds"] = time.monotonic() - start
        atomic_write_evidence(args.output, report)
        if row["status"] != "measured":
            return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
