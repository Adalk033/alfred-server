"""Reproduce the fourth public scheduler fixture serially with native reasoning settings."""
import argparse
import json
import tempfile
from pathlib import Path

from advanced_inference_validation import Experiment, atomic_write_evidence, sha256


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("server", "gguf", "output"):
        parser.add_argument("--" + name, type=Path, required=True)
    parser.set_defaults(backend="cuda", gpu_layers=-1, cache_k="f16", cache_v="f16", profile="auto",
                        batch=512, ubatch=256, threads=0, threads_batch=0, flash_attn=-1, thinking="off",
                        reasoning_effort="none", max_tokens=768, timeout=600)
    args = parser.parse_args()
    if args.output.exists():
        parser.error("Choose a new evidence path")
    args.gguf = args.gguf.resolve(strict=True)
    args.server = args.server.resolve(strict=True)
    report = {"binary_sha256": sha256(args.server), "gguf_sha256": sha256(args.gguf), "runs": []}
    with tempfile.TemporaryDirectory(prefix="alfred-serial-") as directory:
        server = Experiment(args, Path(directory) / "server", "artifact")
        try:
            server.start(8192)
            for effort in ("none", "low", "medium"):
                key = server.key("serial public fixture " + effort)["key"]
                for index in (3, 3, 0):
                    expected = {"client": "PUBLIC-CLIENT-" + str(index)}
                    prompt = "Reply with only this exact JSON object: " + json.dumps(expected)
                    budget = server.count(prompt, reasoning_effort=effort)
                    row = server.generate(prompt, expected, budget, key, reasoning_effort=effort)
                    metrics = row.get("engine_metrics", {})
                    report["runs"].append(dict(effort=effort, index=index, protocol=row["protocol_status"],
                        quality=row["quality"]["status"], cached_tokens=metrics.get("cached_prompt_tokens"),
                        error=row.get("error")))
                    atomic_write_evidence(args.output, report)
        finally:
            server.stop()
    return int(any(r["protocol"] != "PASS" or r["quality"] != "PASS" for r in report["runs"]))


if __name__ == "__main__":
    raise SystemExit(main())
