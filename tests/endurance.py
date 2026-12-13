"""Bounded offline endurance run against a temporary server, with periodic evidence."""
import argparse
import json
from pathlib import Path
import tempfile
import subprocess
import time

from advanced_inference_validation import Experiment, atomic_write_evidence, sha256


def run(args):
    if args.output.exists() or args.seconds <= 0 or args.interval <= 0:
        raise ValueError("Require a new output path and positive durations")
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.gguf = args.gguf.resolve(strict=True)
    args.server = args.server.resolve(strict=True)
    args.gpu_layers = 0 if args.backend == "cpu" else -1
    report = {"status": "in_progress", "target_seconds": args.seconds, "samples": [],
              "binary_sha256": sha256(args.server), "first_file_sha256": sha256(args.gguf)}
    with tempfile.TemporaryDirectory(prefix="alfred-soak-") as root:
        server = Experiment(args, Path(root) / "server", "soak")
        try:
            server.start(2048)
            report.update(backend=args.backend, model=args.gguf.name,
                          server_commit=subprocess.check_output(["git","rev-parse","HEAD"],text=True).strip(),
                          workload="alternating-credentials-json", seed=1234, temperature=0, warmups=0,
                          effective=server.plan["effective"], interval_seconds=args.interval,
                          hardware=server.api("/api/v1/system/resources"))
            readers = [server.key("synthetic reader " + str(n)) for n in range(2)]
            started = time.monotonic()
            while True:
                index = len(report["samples"])
                key = readers[index % 2]["key"]
                expected = {"ticket": f"ALFA-{index}"}
                prompt = "Return only this JSON object, without explanation or markdown: " + json.dumps(expected)
                row = server.generate(prompt, expected, server.count(prompt), key)
                runtime = server.api("/api/v1/system/status")
                if runtime["process_id"] != server.process.pid:
                    raise RuntimeError("Listener PID changed")
                metrics = row.get("engine_metrics", {})
                resources = server.api("/api/v1/system/resources")["gpu"]
                sample = {"elapsed_seconds": time.monotonic() - started,
                          "protocol": row["protocol_status"], "quality": row["quality"]["status"],
                          "cached_tokens": metrics.get("cached_prompt_tokens"),
                          "prompt_tokens": metrics.get("prompt_tokens"),
                          "completion_tokens": metrics.get("completion_tokens"),
                          "prefill_ms": metrics.get("prefill_ms"),
                          "ttft_ms": metrics.get("engine_ttft_ms"),
                          "decode_tps": metrics.get("decode_tokens_per_second"),
                          "rss_bytes": resources.get("process_working_set_bytes"),
                          "private_bytes": resources.get("process_private_bytes"),
                          "http_ms": row["client_http_ms"]}
                report["samples"].append(sample)
                atomic_write_evidence(args.output, report)
                if sample["protocol"] != "PASS" or sample["cached_tokens"] != 0:
                    raise RuntimeError("Request failed or cached tokens crossed keys")
                remaining = args.seconds - sample["elapsed_seconds"]
                if remaining <= 0:
                    break
                time.sleep(min(args.interval, remaining))
            report["elapsed_seconds"] = time.monotonic() - started
            report["status"] = "PASS" if all(s["quality"] == "PASS" for s in report["samples"]) else "PARTIAL"
        except Exception as error:
            report.update(status="FAIL", error=server.redact(str(error)))
            raise
        finally:
            server.stop()
            report["exit_code"] = server.process.returncode if server.process else None
            if report["exit_code"] != 0:
                report["status"] = "FAIL"
            atomic_write_evidence(args.output, report)
    return int(report["status"] != "PASS")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("server", "gguf", "output"):
        parser.add_argument("--" + name, type=Path, required=True)
    parser.add_argument("--seconds", type=int, required=True)
    parser.add_argument("--interval", type=int, default=10)
    parser.add_argument("--backend", choices=("cpu", "cuda"), default="cpu")
    parser.set_defaults(timeout=180, cache_k="f16", cache_v="f16", profile="auto", batch=256,
                        ubatch=128, threads=4, threads_batch=4, flash_attn=-1, thinking="off",
                        reasoning_effort="low", max_tokens=96)
    raise SystemExit(run(parser.parse_args()))
