"""Serial CUDA HTTP checks for real Auto allocations and Qwen4 MTP. Uses existing GGUFs only."""
import argparse
import hashlib
import json
import random
import statistics
import subprocess
import tempfile
from pathlib import Path

from advanced_inference_validation import Experiment, atomic_write_evidence, fixture, gpu_observation, sha256
from sustained_decode import exercise_generation, verify_drafts

MODELS = ("Llama*", "Mistral*", "gemma*", "Inkling*", "Qwen3.5*", "gpt-oss*", "Qwen4*00001*")
TASKS = {
    "es": "Explica en dos frases por qué se empañan los cristales en invierno.",
    "en": "In two sentences, explain how a library lends a book.",
    "code": "Write only Python code defining gcd(a, b) with a loop.",
    "edit": "Fix the off-by-one in def last(xs): return xs[len(xs)]. Output only the fixed Python.",
    "logic": "A box has 17 blue and 26 red balls. Give only the combined number.",
    "dialog": "What was the identifier? Reply only with the identifier.",
    "structured": "Extract the city and year from 'Lima in 1984'. Return only JSON with keys city and year.",
    "sample": "Write a short original poem about rain over a railway station.",
}


def selected(obj, keys):
    return {key: obj.get(key) for key in keys.split()}


def request(server, task, depth, repeat):
    prompt = TASKS[task]
    extra = {"temperature": .7, "seed": 730 + repeat} if task == "sample" else {}
    if task == "dialog":
        extra["messages"] = [{"role": "user", "content": "Remember ticket Álamo-732."},
                             {"role": "assistant", "content": "I will remember it."},
                             {"role": "user", "content": prompt}]
    # A fresh scope prevents a conventional cached prefill from biasing the comparison.
    key = server.key(f"qa-{task}-{repeat}")["key"]
    row = server.generate(prompt, {}, server.count(prompt, **extra), key, **extra)
    if row["protocol_status"] != "PASS":
        raise RuntimeError(row.get("error", "HTTP metrics contract"))
    choice = row["response"]["choices"][0]
    text = choice["message"].get("content") or ""
    metrics = row["engine_metrics"]
    spec = metrics["resource_plan"].get("speculative_metrics")
    valid = verify_drafts(spec, depth, metrics["completion_tokens"])
    if depth and metrics["completion_tokens"] <= 2 and spec and spec.get("draft_tokens_generated") == 0:
        valid = spec["draft_tokens_accepted"] == spec["draft_tokens_unused"] == 0
    quality = None
    if task == "logic":
        quality = text.strip() == "43"
    if task == "dialog":
        quality = text.strip() == "Álamo-732"
    if task == "structured":
        try:
            quality = json.loads(text) == {"city": "Lima", "year": 1984}
        except ValueError:
            quality = False
    return dict(task=task, repeat=repeat, sampling={"seed": 1234, "temperature": 0, **extra} if task == "sample"
                else {"seed": 1234, "temperature": 0}, http_ms=row["client_http_ms"],
                finish=choice["finish_reason"], exact=quality, text_sha256=hashlib.sha256(text.encode()).hexdigest(),
                visible=bool(text.strip()), counters_valid=valid, speculative=spec,
                timings=selected(metrics, "prompt_tokens processed_prompt_tokens cached_prompt_tokens completion_tokens "
                                 "engine_ttft_ms prefill_ms decode_tokens_per_second server_latency_ms"))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("server", type=Path)
    parser.add_argument("model_dir", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--suite", choices=("auto", "mtp", "kv"), required=True)
    parser.add_argument("--repeats", type=int, default=3)
    parser.add_argument("--layers", type=int, default=-1, help="Hold manual GPU placement fixed in MTP comparisons")
    parser.add_argument("--depths", type=int, nargs="+", choices=range(5), default=list(range(5)))
    args = parser.parse_args()
    if args.layers != -1 and (args.suite != "mtp" or not 1 <= args.layers <= 8192):
        parser.error("Fixed GPU layers apply only to the MTP suite")
    if args.output.exists() or args.repeats < 1:
        parser.error("Require new evidence path and positive repeats")
    args.server = args.server.resolve(strict=True)
    args.backend, args.profile = "cuda", "auto"
    args.gpu_layers, args.batch, args.ubatch = args.layers, 512, 256
    if args.layers > 0:
        args.profile = "manual"
    args.threads = args.threads_batch = 0
    args.flash_attn, args.thinking, args.reasoning_effort = -1, "off", None
    args.max_tokens, args.timeout = 160, 600
    report = dict(server=args.server.name, binary=sha256(args.server), suite=args.suite,
                  commit=subprocess.check_output(["git", "rev-parse", "HEAD"], text=True).strip(),
                  repeats=args.repeats, warmups=1, seed=1234, temperature=0,
                  layers=args.layers, profile=args.profile, models={}, candidates=[])
    candidates = [(p, 0, "f16", 0) for p in MODELS]
    if args.suite == "mtp":
        depths = args.depths.copy()
        random.Random(1212).shuffle(depths)
        candidates = [(MODELS[-1], d, "f16", 4096) for d in depths]
    elif args.suite == "kv":
        candidates = [(p, 0, kv, 0) for p in (MODELS[3], *MODELS[-2:]) for kv in ("q8_0", "q4_0")]
    for pattern, depth, kv, context in candidates:
        args.gguf, = args.model_dir.resolve().rglob(pattern + ".gguf")
        args.cache_k = args.cache_v = kv
        args.mtp_draft_tokens = depth
        if pattern not in report["models"]:
            files = sorted(args.gguf.parent.glob("Qwen4*.gguf")) if pattern == MODELS[-1] else [args.gguf]
            report["models"][pattern] = {f.name: sha256(f) for f in files}
        entry = dict(model=pattern, depth=depth, kv=kv, requested=context, before=gpu_observation(),
                     status="in_progress", runs=[])
        report["candidates"].append(entry)
        atomic_write_evidence(args.output, report)
        with tempfile.TemporaryDirectory(prefix="alfred-matrix-") as folder:
            server = Experiment(args, Path(folder) / "state", "matrix")
            try:
                info = server.start(context)
                entry["hardware"] = info["hardware"]
                entry["controls"] = server.native_options
                entry["estimated"] = info["estimated_plan"].get("estimated_fit_context_length")
                entry["allocation"] = selected(server.plan, "allocated_context_length native_context_length "
                    "effective allocated_memory draft_memory estimated_memory estimated_draft_increment "
                    "context_selection_reason speculative_mode_effective speculative_fallback_reason "
                    "observed_device_free_bytes device_budget_free_bytes placement_adjustment_bytes rejected_placements")
                if depth and server.plan.get("speculative_mode_effective") != "mtp":
                    raise RuntimeError("MTP fallback")
                prompt, expected = fixture(8, "code")
                for n in range(-1, 1 if args.suite == "mtp" else args.repeats):
                    budget = server.count(prompt)
                    row = server.generate(prompt, expected, budget, server.key(f"extract-{n}")["key"])
                    ok = row["protocol_status"] == row["quality"]["status"] == "PASS"
                    entry["runs"].append(dict(task="extract", repeat=n, exact=ok, http_ms=row["client_http_ms"],
                        context_advice=budget.get("context_advice"), timings=row.get("response", {}).get("timings"),
                        error=row.get("error")))
                    if not ok:
                        raise RuntimeError("distributed extraction failed")
                if args.suite == "mtp":
                    for n in range(args.repeats):
                        for task in TASKS:
                            entry["runs"].append(request(server, task, depth, n))
                        atomic_write_evidence(args.output, report)
                    entry["boundaries"] = exercise_generation(server)
                entry["quality_failures"] = [r["task"] for r in entry["runs"] if r["exact"] is False]
                entry["status"] = "completed"
            except Exception as exc:
                entry.update(status="failed", error=server.redact(str(exc))[:300])
                for stage in ("estimated_plan", "plan_after_failure"):
                    if stage in server.observations:
                        entry[stage] = selected(server.observations[stage],
                            "status reason estimated_memory estimated_host_memory_bytes ram_available_bytes "
                            "device_shortfall_bytes estimated_draft_increment observed_device_free_bytes "
                            "rejected_placements placement_error")
            finally:
                server.stop()
                entry["after"] = gpu_observation()
                atomic_write_evidence(args.output, report)
                print(pattern, depth, kv, entry["status"], flush=True)
    if args.suite == "mtp":
        baseline = {(r["task"],r["repeat"]):r for c in report["candidates"] if c["depth"] == 0
                    for r in c["runs"] if "text_sha256" in r}
        for c in report["candidates"]:
            for r in c["runs"]:
                ref = baseline.get((r["task"],r["repeat"]))
                if ref and r["task"] != "sample":
                    r["same_as_conventional"] = (ref["text_sha256"],ref["finish"]) == (r["text_sha256"],r["finish"])
    for c in report["candidates"]:
        c["http_ms"] = {}
        for task in sorted({r["task"] for r in c["runs"]}):
            values = [r["http_ms"] for r in c["runs"] if r["task"] == task and r["repeat"] >= 0]
            if values:
                c["http_ms"][task] = [min(values), statistics.median(values), max(values)]
    atomic_write_evidence(args.output, report)
    return int(any(c["status"] != "completed" or c.get("quality_failures") or
                   any(not r.get("counters_valid", True) for r in c["runs"])
                   for c in report["candidates"]))


if __name__ == "__main__":
    raise SystemExit(main())
