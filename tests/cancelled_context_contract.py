"""Opt-in HTTP regression for retained-context telemetry after cancellation.

Uses an isolated offline loopback server and existing weights. The long public
fixture is tokenized then cancelled, never certified as long-context quality.
"""
import argparse
import json
from pathlib import Path
import time

from advanced_inference_validation import (EvidenceWriteError, Experiment, MODELS, atomic_write_evidence,
                                           build_counted_fixture, fixture, sha256)


def require(condition, message):
    if not condition:
        raise AssertionError(message)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--server", type=Path, required=True)
    parser.add_argument("--model-dir", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--model", choices=MODELS, default="qwen")
    parser.add_argument("--context", type=int, default=128000)
    parser.add_argument("--cache", choices=["f16", "q8_0"], default="f16")
    parser.add_argument("--timeout", type=int, default=180)
    args = parser.parse_args()
    args.server, args.model_dir, args.output = args.server.resolve(), args.model_dir.resolve(), args.output.resolve()
    if not args.server.is_file() or args.output.exists() or not 512 <= args.context <= 131072 or not 1 <= args.timeout <= 3600:
        parser.error("Require an existing executable, a new output, context 512..131072 and timeout 1..3600")
    model_path = args.model_dir / MODELS[args.model]
    if not model_path.is_file():
        parser.error("Existing model is missing: " + str(model_path))
    args.backend, args.profile, args.gpu_layers = "cuda", "manual", 99
    args.batch, args.ubatch, args.threads, args.threads_batch = 512, 256, 0, 0
    args.flash_attn, args.cache_k, args.cache_v = -1, args.cache, args.cache
    args.thinking, args.reasoning_effort = "off", "none"
    args.max_tokens = args.recovery_max_tokens = 512
    args.output.parent.mkdir(parents=True, exist_ok=True)
    state = args.output.parent / (args.output.stem + "-state-" + str(time.time_ns()))
    experiment = Experiment(args, state, args.model)
    report = {"schema_version": 1, "started_utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
        "binary": str(args.server), "binary_sha256": sha256(args.server),
        "harness_sha256": sha256(Path(__file__).resolve()),
        "advanced_harness_sha256": sha256(Path(__file__).resolve().with_name("advanced_inference_validation.py")),
        "model": args.model, "model_path": str(model_path), "model_sha256": sha256(model_path),
        "requested_context": args.context, "cache_k": args.cache_k, "cache_v": args.cache_v,
        "state": str(state), "cases": [],
        "criteria": "After accounted cancellation that clears state: used_context_tokens=0 and available_context_tokens=allocated slot capacity; independent recovery must pass exact JSON fixture",
        "limitations": ["Long fixture is counted and cancelled, not a quality validation at its length",
                        "HTTP disconnect phase remains unknown", "Evaluated tokens and retained tokens are different quantities"]}

    def save():
        atomic_write_evidence(args.output, experiment.redact(report))

    def case(name, work):
        row = {"case": name}
        try:
            work()
            row["status"] = "PASS"
        except Exception as error:
            row.update({"status": "FAIL", "error": experiment.redact(str(error))})
        report["cases"].append(row)
        save()
        print(name, row["status"], flush=True)
        return row["status"] == "PASS"

    def quality(row):
        require(row["protocol_status"] == "PASS" and row["quality"]["status"] == "PASS",
                "Independent public JSON fixture did not finish correctly")

    save()
    try:
        report["configuration"] = experiment.start(args.context)
        small, expected = fixture(3)
        report["seed"] = experiment.recover(small, expected)
        def seed_nonempty_context():
            quality(report["seed"])
            before = experiment.api("/api/v1/system/status")["resource_plan"]
            report["retained_before_cancel"] = before
            require(before["used_context_tokens"] > 0, "Seed did not leave a nonempty retained context")
        require(case("seed-nonempty-context", seed_nonempty_context), "Seed request failed")
        prompt, _, budget, recipe = build_counted_fixture(experiment.count, experiment.context, .925, 512, "retrieval")
        report["long_fixture"] = {"recipe": recipe, "native_preflight": budget}
        report["cancellation"] = experiment.cancel(prompt)
        detail = report["cancellation"]
        case("cancel-accounted", lambda: require(detail["status"] == "PASS", "Cancellation was not confirmed by server accounting"))
        metrics = detail["settled_usage"]["metrics"]
        report["evaluated_prompt_tokens"] = metrics.get("processed_prompt_tokens")
        report["prompt_evaluation_method"] = metrics.get("timings", {}).get("prompt_n_method")
        # Accounting settles before the HTTP provider releases its execution
        # lease. Wait for that release rather than mistaking a transient busy
        # snapshot (which omits resource_plan) for broken context telemetry.
        idle_deadline = time.monotonic() + min(args.timeout, 30)
        while True:
            runtime = experiment.api("/api/v1/system/status", timeout=5)
            if runtime.get("state") != "processing":
                report["runtime_after_cancel"] = runtime
                break
            require(time.monotonic() < idle_deadline, "Execution lease remained busy after cancellation settled")
            time.sleep(.05)

        def empty_retained_state():
            require(detail["status"] == "PASS", "No confirmed cancellation to validate")
            for plan in (metrics["resource_plan"], report["runtime_after_cancel"]["resource_plan"]):
                capacity = plan.get("effective_context_per_slot") or plan["allocated_context_length"]
                require(plan.get("allocation_verified") and capacity == experiment.context,
                        "Context was unloaded or its allocated slot capacity changed")
                require(plan["used_context_tokens"] == 0 and plan["available_context_tokens"] == capacity,
                        "Cleared context exposes retained usage from a previous request")
            evaluated = metrics.get("processed_prompt_tokens")
            require(evaluated is None or type(evaluated) is int and 0 <= evaluated <= metrics["prompt_tokens"],
                    "Invalid known/unknown evaluated-token counter")

        case("cleared-context-snapshot", empty_retained_state)
        report["recovery"] = experiment.recover(small, expected)
        case("independent-recovery", lambda: quality(report["recovery"]))
        report["resources_after"] = experiment.api("/api/v1/system/resources")
    except EvidenceWriteError:
        raise
    except Exception as error:
        report.update({"fatal_error": experiment.redact(str(error)), "startup_observations": experiment.observations})
    finally:
        try:
            experiment.stop()
        except Exception as error:
            report["cleanup_error"] = experiment.redact(str(error))
        report.update({"binary_sha256_after": sha256(args.server), "model_sha256_after": sha256(model_path),
                       "harness_sha256_after": sha256(Path(__file__).resolve()),
                       "advanced_harness_sha256_after": sha256(Path(__file__).resolve().with_name("advanced_inference_validation.py")),
                       "completed_utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime())})
        report["artifacts_unchanged"] = (report["binary_sha256"] == report["binary_sha256_after"] and
            report["model_sha256"] == report["model_sha256_after"] and
            report["harness_sha256"] == report["harness_sha256_after"] and
            report["advanced_harness_sha256"] == report["advanced_harness_sha256_after"])
        report["status"] = "PASS" if len(report["cases"]) == 4 and all(row["status"] == "PASS" for row in report["cases"]) and report["artifacts_unchanged"] and not any(key in report for key in ("fatal_error", "cleanup_error")) else "FAIL"
        save()
    print(json.dumps({"status": report["status"], "cases": report["cases"]}))
    return int(report["status"] != "PASS")


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except EvidenceWriteError as error:
        print("EVIDENCE_WRITE_FAILED:", error, flush=True)
        raise SystemExit(2)
