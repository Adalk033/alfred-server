"""Serial, fixed-output HTTP fixture. Only complete exact responses qualify."""
import argparse
import json
import statistics
import tempfile
from pathlib import Path

from advanced_inference_validation import Experiment, atomic_write_evidence, sha256


def verify_drafts(metrics, depth, completion_tokens):
    if not depth:
        return metrics is None
    if not isinstance(metrics, dict):
        return False
    proposed, accepted, unused, iterations = (metrics.get(name) for name in (
        "draft_tokens_generated", "draft_tokens_accepted", "draft_tokens_unused", "draft_iterations"))
    if not all(type(value) is int and value >= 0 for value in (proposed, accepted, unused, iterations)):
        return False
    return (0 < proposed <= iterations * depth and accepted + unused == proposed and
            accepted <= completion_tokens and metrics.get("draft_acceptance_rate") == accepted / proposed)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("server", "gguf", "output"):
        parser.add_argument("--" + name, type=Path, required=True)
    parser.add_argument("--backend", choices=("cpu", "cuda"), default="cuda")
    parser.add_argument("--repetitions", type=int, default=3)
    parser.add_argument("--layers", type=int, default=-1)
    parser.add_argument("--mtp-draft-tokens", type=int, choices=range(5), default=0)
    parser.add_argument("--cache", choices=("f16", "q8_0", "q4_0"), default="f16")
    parser.set_defaults(profile="auto", batch=512, ubatch=256, threads=0, threads_batch=0,
                        flash_attn=-1, thinking="off", reasoning_effort=None, max_tokens=768, timeout=600)
    args = parser.parse_args()
    if args.output.exists() or args.repetitions < 1:
        parser.error("Use a new evidence path and a positive number of repetitions")
    args.gguf = args.gguf.resolve(strict=True)
    args.server = args.server.resolve(strict=True)
    args.cache_k = args.cache_v = args.cache
    args.gpu_layers = 0 if args.backend == "cpu" else args.layers
    if args.layers >= 0:
        args.profile = "manual"
    expected = {"sequence": list(range(1, 97))}
    prompt = "Copy this JSON exactly without Markdown or other text: " + json.dumps(expected)
    report = dict(binary_sha256=sha256(args.server), first_file_sha256=sha256(args.gguf),
                  model=args.gguf.name, backend=args.backend, cache=args.cache, runs=[])
    rates = []
    with tempfile.TemporaryDirectory(prefix="alfred-sustained-") as root:
        server = Experiment(args, Path(root) / "server", "sustained")
        try:
            server.start(4096)
            report["effective"] = server.plan["effective"]
            report["allocated_memory"] = server.plan.get("allocated_memory")
            report["draft_memory"] = server.plan.get("draft_memory")
            report["requested_depth"] = args.mtp_draft_tokens
            report["mode"] = server.plan.get("speculative_mode_effective")
            report["fallback"] = server.plan.get("speculative_fallback_reason")
            atomic_write_evidence(args.output, report)
            if args.mtp_draft_tokens and report["mode"] != "mtp":
                return 1
            report["controls"] = server.native_options
            for n in range(args.repetitions + 1):
                key = server.key(f"sustained-{n}")["key"]
                row = server.generate(prompt, expected, server.count(prompt), key)
                response = row.get("response", {})
                timings = response.get("timings", {})
                metrics = row.get("engine_metrics", {}).get("resource_plan", {}).get("speculative_metrics")
                draft_ok = verify_drafts(metrics, args.mtp_draft_tokens, response.get("usage", {}).get("completion_tokens", 0))
                valid = (row["protocol_status"] == row["quality"]["status"] == "PASS" and
                         draft_ok and timings.get("cached_n") == 0 and
                         timings.get("predicted_n", 0) >= 128 and (timings.get("predicted_per_second") or 0) > 0)
                report["runs"].append(dict(warmup=n == 0, protocol=row["protocol_status"],
                    speculative=metrics, draft_counters_valid=draft_ok,
                    quality=row["quality"]["status"], timings=timings, usage=response.get("usage"),
                    latency_ms=row["client_http_ms"], error=row.get("error")))
                if n and valid:
                    rates.append(timings["predicted_per_second"])
                report["median_decode_tps"] = statistics.median(rates) if len(rates) == args.repetitions else None
                atomic_write_evidence(args.output, report)
                if not valid:
                    return 1
        finally:
            server.stop()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
