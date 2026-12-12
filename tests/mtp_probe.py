"""Offline serial llama-common probe for MTP or a verified Qwen4 DFlash2 auxiliary."""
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
    parser.add_argument("--dflash2", type=Path)
    parser.add_argument("--tokens", type=int, default=96)
    parser.add_argument("--depth", nargs="+", type=int, choices=range(1, 5), default=[1, 2, 3, 4])
    args = parser.parse_args()
    if args.output.exists() or not args.gguf.is_file() or not 1 <= args.tokens <= 1024 or args.layers < 0:
        parser.error("Use an existing GGUF, a new report path and valid limits")
    prompt = "Continúa la secuencia sin explicaciones hasta 200: 1, 2, 3, 4, 5,"
    flags = ["-ngl", str(args.layers), "--fit", "off", "-c", "4096", "-b", "512", "-ub", "256",
             "-n", str(args.tokens), "--temp", "0", "--seed", "1234", "--spec-type", "draft-mtp"]
    auxiliary = None
    if args.dflash2:
        digests = {
            "6105d5449d575c797247cd624b72fe8c36f5507d371285ce1036a902edb8b4ca": (240357440, "Q4_K_M"),
            "641fb7844ce537112ac48b6a73d24dc5069eddb206e8a4f9e2fe21511640546c": (431124544, "Q8_0"),
        }
        digest = sha256(args.dflash2)
        if digest not in digests or args.dflash2.stat().st_size != digests[digest][0]:
            parser.error("Unknown or corrupt DFlash2 artifact")
        auxiliary = dict(sha256=digest, quantization=digests[digest][1], bytes=digests[digest][0],
                         revision="3260a77d6f04ad2a5b227b1915b6a1d148140fad")
        flags[-1] = "draft-dflash2"
        flags += ["--spec-draft-ngl", "99"]
    report = dict(binary_sha256=sha256(args.binary), first_file_sha256=sha256(args.gguf),
                  auxiliary=auxiliary,
                  model=args.gguf.name, flags=flags, prompt=prompt, runs=[])
    if auxiliary and report["first_file_sha256"] != "a3279790ac5ed52479275f9d7877f473f98261620541184d51a46d4414e2cc3b":
        parser.error("Unexpected Qwen4 target")
    for depth in args.depth:
        row = dict(depth=depth, status="incomplete")
        report["runs"].append(row)
        atomic_write_evidence(args.output, report)
        start = time.monotonic()
        cmd = [str(args.binary.resolve()), "-m", str(args.gguf.resolve()), "-p", prompt, *flags,
               "--spec-draft-n-max", str(depth)]
        if auxiliary:
            cmd += ["--spec-draft-model", str(args.dflash2.resolve())]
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
                           within_output_budget=row["n_predict"] <= args.tokens,
                           rejected=row["n_drafted"] - row["n_accept"],
                           acceptance=row["n_accept"] / row["n_drafted"])
        row["wall_seconds"] = time.monotonic() - start
        atomic_write_evidence(args.output, report)
        if row["status"] != "measured":
            return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
