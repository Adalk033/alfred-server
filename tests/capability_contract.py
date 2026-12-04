"""Independent local HTTP/SDK checks with the two existing GGUF files.

Run only when other GPU benchmarks have stopped. This creates an isolated
loopback server and keeps its state/logs next to the report. It never downloads,
copies or changes model weights. Requires the already installed OpenAI SDK.
"""
import argparse
import hashlib
import json
import math
import os
from pathlib import Path
import socket
import subprocess
import time
import urllib.error
import urllib.request


MODELS = {
    "local/inkling-capabilities": "Inkling-2-Mini-UD-IQ1_S.gguf",
    "local/qwen-capabilities": "Qwen3.5-9B-Q5_K_M.gguf",
}


def require(condition, message):
    if not condition:
        raise AssertionError(message)


def sha256(path):
    result = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(8 * 1024 * 1024), b""):
            result.update(block)
    return result.hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--server", type=Path, required=True)
    parser.add_argument("--model-dir", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--reasoning-max-tokens", type=int, default=512,
                        help="Output budget for native reasoning controls; smaller budgets may produce only reasoning")
    args = parser.parse_args()
    require(1 <= args.reasoning_max_tokens <= 8192, "Reasoning output budget is outside the server limit")
    from openai import OpenAI

    exe, model_dir, output = args.server.resolve(), args.model_dir.resolve(), args.output.resolve()
    require(exe.is_file(), "Server executable does not exist")
    originals = {}
    for model, filename in MODELS.items():
        path = model_dir / filename
        require(path.is_file(), "Existing GGUF missing: " + str(path))
        originals[model] = {"path": str(path), "size_bytes": path.stat().st_size,
                            "mtime_ns": path.stat().st_mtime_ns}
    output.parent.mkdir(parents=True, exist_ok=True)
    state = output.parent / (output.stem + "-state-" + str(time.time_ns()))
    state.mkdir()
    env = dict(os.environ)
    env["PATH"] = "C:/Program Files/NVIDIA GPU Computing Toolkit/CUDA/v13.5/bin/x64;" + env["PATH"]
    bootstrap = json.loads(subprocess.check_output(
        [str(exe), "keys", "bootstrap", "--data-dir", str(state)], env=env, text=True))
    admin = bootstrap["key"]
    with socket.socket() as listener:
        listener.bind(("127.0.0.1", 0))
        port = listener.getsockname()[1]
    base = "http://127.0.0.1:" + str(port)
    config = json.loads(subprocess.check_output(
        [str(exe), "config", "show", "--data-dir", str(state)], env=env, text=True))
    config.update({"backend": "cuda", "port": port, "import_roots": [str(model_dir)], "models": []})
    config["network"]["offline"] = True
    config["resources"].update({"n_ctx": 4096, "n_gpu_layers": 99, "n_batch": 512,
                                 "n_ubatch": 256, "flash_attn": -1,
                                 "cache_type_k": "f16", "cache_type_v": "f16"})
    config["limits"]["request_timeout_seconds"] = 240
    (state / "server.json").write_text(json.dumps(config, indent=2), encoding="utf8")
    report = {"schema_version": 1, "started_utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
              "binary": str(exe), "binary_sha256": sha256(exe), "isolated_state": str(state),
              "requested_configuration": config, "models": originals, "cases": [], "generations": [],
              "limits": ["Localhost only; no cross-host evidence", "Quality is reported separately from protocol",
                         "Reasoning/visible token counts remain unknown when the engine cannot identify them"]}
    records = {}
    child = None

    def save():
        output.write_text(json.dumps(report, indent=2, ensure_ascii=False), encoding="utf8")

    def api(route, body=None, method=None, expected=200, key=None):
        request = urllib.request.Request(base + route,
            data=None if body is None else json.dumps(body).encode(),
            headers={"Authorization": "Bearer " + (key or admin), "Content-Type": "application/json"}, method=method)
        try:
            with urllib.request.urlopen(request, timeout=260) as response:
                status, data = response.status, json.load(response)
        except urllib.error.HTTPError as error:
            status, data = error.code, json.loads(error.read())
        require(status == expected, str((route, status, expected, data)))
        return data

    def record(name, work):
        began = time.perf_counter()
        row = {"case": name}
        try:
            row.update({"status": "PASS", "detail": work()})
        except Exception as error:
            row.update({"status": "FAIL", "error": str(error).replace(admin, "[redacted]")})
        row["duration_ms"] = (time.perf_counter() - began) * 1000
        report["cases"].append(row)
        save()
        print(name, row["status"], flush=True)

    def body(model, **extra):
        return {"model": model, "messages": [{"role": "user", "content": "Reply with exactly the word ready."}],
                "max_tokens": 128, "seed": 1234, **extra}

    def timings_valid(timings, usage):
        require(isinstance(timings, dict), "Missing timings extension")
        require(timings["predicted_n"] == usage["completion_tokens"], "Generated tokens disagree with usage")
        require(0 <= timings["prompt_n"] <= usage["prompt_tokens"], "Invalid evaluated prompt count")
        for key in ("prompt_ms", "predicted_ms", "tokenize_ms", "first_token_ms", "first_visible_ms"):
            value = timings.get(key)
            require(value is None or (isinstance(value, (int, float)) and math.isfinite(value) and value >= 0),
                    "Invalid measured duration: " + key)
        for count, duration, rate in (("prompt_n", "prompt_ms", "prompt_per_second"),
                                      ("predicted_n", "predicted_ms", "predicted_per_second")):
            if timings.get(duration) and timings.get(rate) is not None:
                expected = timings[count] * 1000 / timings[duration]
                require(math.isclose(timings[rate], expected, rel_tol=1e-5, abs_tol=.001), "Wrong tps denominator: " + rate)
        require(timings.get("reasoning_tokens") is None and timings.get("visible_tokens") is None,
                "Unverified separated token counts announced")

    def generation(model, options, label):
        row = {"model": model, "case": label, "request": options}
        began = time.perf_counter()
        try:
            result = api("/v1/chat/completions", options)
            row["http_ms"] = (time.perf_counter() - began) * 1000
            row["response"] = result
            require(result["choices"][0]["finish_reason"] in ("stop", "length", "tool_calls"), "Invalid finish reason")
            require(result["usage"]["completion_tokens"] > 0, "No engine generation count")
            timings_valid(result.get("timings"), result["usage"])
            configuration_valid(result["alfred"]["configuration"], allocated=True)
            telemetry_valid(result["alfred"]["telemetry"], result["timings"])
            row["protocol_status"] = "PASS"
            visible = result["choices"][0]["message"].get("content") or ""
            row["quality"] = {"visible_content": bool(visible.strip()), "contains_ready": "ready" in visible.lower(),
                               "finish_reason": result["choices"][0]["finish_reason"],
                               "status": "VISIBLE" if visible.strip() else "NO_VISIBLE_CONTENT",
                               "semantic_quality": "NOT_EVALUATED"}
            metrics = api("/api/v1/usage?limit=1000")["data"]
            row["engine_metrics"] = next(item["metrics"] for item in metrics if item["request_id"] == result["id"])
            return result
        except Exception as error:
            row["protocol_status"] = "FAIL"
            row["error"] = str(error).replace(admin, "[redacted]")
            raise
        finally:
            row.setdefault("http_ms", (time.perf_counter() - began) * 1000)
            report["generations"].append(row)
            save()

    def trace(result, key, value, source=None):
        item = result["alfred"]["configuration"][key]
        if isinstance(value, float):
            require(math.isclose(item["effective"], value, rel_tol=1e-5, abs_tol=1e-6), "Effective value mismatch: " + key)
        else:
            require(item["effective"] == value, "Effective value mismatch: " + key)
        if source:
            require(item["source"] == source, "Wrong source: " + key)
        return item

    def configuration_valid(configuration, allocated):
        required = {"requested", "recommended", "effective", "source", "administrative_constraint",
                    "reason", "modification_reason", "runtime_supported", "verification",
                    "reload_required", "context_recreation_required"}
        for name in ("n_ctx", "n_gpu_layers", "n_batch", "n_ubatch", "n_threads", "n_threads_batch",
                     "flash_attn", "cache_type_k", "cache_type_v", "parallel_slots", "use_mmap", "use_mlock"):
            item = configuration[name]
            require(required.issubset(item), "Incomplete load configuration trace: " + name)
            require("configured" in item and "planned" in item, "Missing configured/planned value: " + name)
            if not allocated:
                require(item["effective"] is None, "Estimate claimed an effective runtime value: " + name)
        require(configuration["flash_attn"]["effective"] is None,
                "Unobservable Flash Attention kernel mode presented as verified")
        require(configuration["parallel_slots"]["administrative_constraint"] == {"maximum": 1},
                "One-active-sequence restriction missing")
        if allocated:
            for name in ("n_ctx", "n_batch", "n_ubatch", "n_threads", "n_threads_batch", "parallel_slots"):
                require(configuration[name]["verification"] == "runtime_getter" and
                        configuration[name]["effective"] > 0, "Missing runtime getter result: " + name)

    def telemetry_valid(telemetry, timings):
        for name in ("queue_ms", "model_load_ms", "resource_planning_ms", "token_budget_ms",
                     "preparation_ms", "generation_ms", "server_latency_ms"):
            value = telemetry[name]
            require(isinstance(value, (int, float)) and math.isfinite(value) and value >= 0,
                    "Invalid server telemetry duration: " + name)
        require(telemetry["server_latency_ms"] >= telemetry["generation_ms"],
                "Server latency excludes generation")
        require(telemetry["preparation_ms"] >= telemetry["model_load_ms"],
                "Preparation duration excludes model loading")
        visible = telemetry["first_visible_from_admission_ms"]
        require((visible is None) == (timings["first_visible_ms"] is None),
                "Visible-content timing availability differs")
        if visible is not None:
            require(visible >= timings["first_visible_ms"] and visible <= telemetry["server_latency_ms"],
                    "Visible-content timing boundary is invalid")
        require(telemetry["resource_plan"]["allocation_verified"] is True,
                "Completion omitted its actual resource assignment")

    client = OpenAI(base_url=base + "/v1", api_key=admin, timeout=260, max_retries=0)
    log = (state / "server.log").open("w", encoding="utf8")
    try:
        save()
        child = subprocess.Popen([str(exe), "serve", "--data-dir", str(state)], env=env,
            stdout=log, stderr=log, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        for _ in range(1200):
            require(child.poll() is None, "Isolated server exited: " + str(child.returncode))
            try:
                api("/v1/models")
                break
            except OSError:
                time.sleep(.1)
        else:
            raise TimeoutError("Isolated server startup timed out")
        report["hardware"] = api("/api/v1/system/resources")

        def import_models():
            for model, metadata in originals.items():
                item = api("/api/v1/models/import", {"id": model, "path": metadata["path"]}, expected=201)
                require(item["managed"] is False, "Imported original treated as managed copy")
                records[model] = item
                metadata.update({"server_sha256": item["sha256"], "gguf_metadata": item["metadata"]})
            return {model: item["admin_id"] for model, item in records.items()}
        record("import-existing-weights-offline", import_models)

        def plan_permissions():
            require(bool(records), "No imported model for permission checks")
            route = "/api/v1/models/" + next(iter(records.values()))["admin_id"] + "/plan"
            for scopes in (["models:read", "inference:execute"], ["models:manage"], ["system:read"]):
                reader = api("/api/v1/keys", {"name": "restricted planner fixture", "scopes": scopes}, expected=201)
                api(route, expected=403, key=reader["key"])
            return {"all_three_partial_scope_sets_denied": True}
        record("resource-plan-administrative-permissions", plan_permissions)

        for model in MODELS:
            if model not in records:
                report["cases"].append({"case": model + "/all-dependent-checks", "status": "FAIL", "error": "Import failed"})
                save()
                continue
            route = "/api/v1/models/" + records[model]["admin_id"]

            def estimate():
                api(route + "/unload", {})
                plan = api(route + "/plan")
                require(plan["allocation_verified"] is False and plan["allocated_context_length"] is None,
                        "Estimate advertised as allocated")
                require(plan["requested_context_length"] == 4096 and plan["estimated_fit_context_length"] >= 4096,
                        "Manual requested context silently reduced")
                require(plan["status"] == "estimated_fit", "Reference configuration does not fit: " + json.dumps(plan))
                configuration_valid(plan["configuration"], allocated=False)
                return plan
            record(model + "/plan-before-load", estimate)

            def load_capabilities():
                api(route + "/load", {})
                public = api("/v1/models/" + model)
                detail = api(route)
                caps = public["alfred"]["capabilities"]
                require(caps["has_chat_template"], "GGUF template unavailable")
                require(public["alfred"]["metadata"]["native_context_length"] > 0,
                        "Public native context metadata unavailable")
                require(detail["capabilities"]["controls"] == caps["controls"], "Public/admin capability mismatch")
                if "inkling" in model:
                    require(caps["controls"]["enable_thinking"]["supported"] is False, "Inkling falsely advertises toggle")
                    effort = caps["controls"]["reasoning_effort"]
                    require(effort["supported"] and effort["numeric_supported"], "Missing Inkling effort control")
                    require(set(("none", "low", "high")).issubset(effort["values"]), "Missing native effort levels")
                else:
                    require(caps["controls"]["enable_thinking"]["supported"] is True, "Qwen missing toggle")
                    require(caps["controls"]["reasoning_effort"]["supported"] is False, "Qwen falsely advertises effort")
                plan = api(route + "/plan")
                require(plan["allocation_verified"] is True and plan["allocated_context_length"] >= 4096,
                        "Real allocation not distinguished from estimate")
                configuration_valid(plan["configuration"], allocated=True)
                return {"public": public, "admin": detail, "allocated_plan": plan}
            record(model + "/capabilities-and-real-allocation", load_capabilities)

            if "inkling" in model:
                for effort in ("none", "minimal", "low", "medium", "high", "xhigh", "max", .35):
                    def effort_case(effort=effort):
                        result = generation(model, body(model, reasoning_effort=effort, max_tokens=args.reasoning_max_tokens), "effort=" + str(effort))
                        return trace(result, "reasoning_effort", effort, "request")
                    record(model + "/effort=" + str(effort), effort_case)
                incompatible = [{"enable_thinking": False}, {"enable_thinking": True},
                                {"reasoning_effort": "invalid"}, {"reasoning_effort": 1.0}]
            else:
                for enabled in (False, True):
                    def thinking_case(enabled=enabled):
                        result = generation(model, body(model, chat_template_kwargs={"enable_thinking": enabled}, max_tokens=args.reasoning_max_tokens),
                                            "thinking=" + str(enabled))
                        trace(result, "enable_thinking", enabled, "request")
                        mode = "thinking" if enabled else "non_thinking"
                        require(result["alfred"]["configuration"]["reasoning_mode"] == mode, "Wrong sampling mode")
                        trace(result, "temperature", 1.0 if enabled else .7, "family_profile")
                        trace(result, "top_p", .95 if enabled else .8, "family_profile")
                        require("<think>" not in (result["choices"][0]["message"].get("content") or ""),
                                "Reasoning control markup leaked into visible content")
                        return result["alfred"]["configuration"]
                    record(model + "/thinking=" + str(enabled), thinking_case)
                incompatible = [{"reasoning_effort": "high"}, {"reasoning_effort": .35},
                                {"enable_thinking": True, "chat_template_kwargs": {"enable_thinking": False}}]
            incompatible += [{"chat_template_kwargs": {"unknown_control": True}}, {"reasoning_budget": 32}]
            for index, settings in enumerate(incompatible):
                def reject(settings=settings):
                    error = api("/v1/chat/completions", body(model, **settings), expected=400)
                    require(error["error"]["message"], "No descriptive error")
                    return {"settings": settings, "response": error}
                record(model + "/incompatible-control-" + str(index), reject)

            def sdk_normal():
                began = time.perf_counter()
                options = body(model, temperature=0, top_k=0, seed=0, max_tokens=32)
                result = client.chat.completions.create(**{k: v for k, v in options.items() if k != "top_k"},
                                                        extra_body={"top_k": 0}).model_dump()
                duration = (time.perf_counter() - began) * 1000
                timings_valid(result.get("timings"), result["usage"])
                configuration_valid(result["alfred"]["configuration"], allocated=True)
                telemetry_valid(result["alfred"]["telemetry"], result["timings"])
                for key in ("temperature", "top_k", "seed"):
                    trace(result, key, 0, "request")
                return {"response": result, "http_ms": duration}
            record(model + "/sdk-normal-explicit-zero", sdk_normal)

            def sdk_sse():
                options = body(model, temperature=0, seed=0, max_tokens=32)
                began = time.perf_counter()
                chunks = [chunk.model_dump() for chunk in client.chat.completions.create(
                    **options, stream=True, stream_options={"include_usage": True})]
                usage = next(chunk["usage"] for chunk in chunks if chunk.get("usage"))
                final = next(chunk for chunk in chunks if chunk.get("timings"))
                timings_valid(final["timings"], usage)
                configuration_valid(final["alfred"]["configuration"], allocated=True)
                telemetry_valid(final["alfred"]["telemetry"], final["timings"])
                require(any(choice.get("finish_reason") in ("length", "stop")
                    for chunk in chunks for choice in chunk.get("choices", [])), "No SSE finish chunk")
                trace(final, "seed", 0, "request")
                return {"chunks": chunks, "http_ms": (time.perf_counter() - began) * 1000}
            record(model + "/sdk-sse-timings-and-usage", sdk_sse)

            def seed_repeatability():
                options = body(model, temperature=.8, seed=0, max_tokens=48)
                first = generation(model, options, "seed0-first")
                second = generation(model, options, "seed0-second-hot")
                require(first["choices"][0]["message"] == second["choices"][0]["message"] and
                        all(first["usage"][key] == second["usage"][key]
                            for key in ("prompt_tokens", "completion_tokens", "total_tokens")),
                        "Seed 0 hot-model generation is not repeatable")
                return {"first_id": first["id"], "second_id": second["id"], "same_content_reasoning_usage": True}
            record(model + "/hot-model-seed-zero-repeatability", seed_repeatability)

            def preferences():
                original = api(route)["defaults"]
                api(route + "/settings", {"temperature": .43, "top_k": 0, "seed": 1235}, method="PATCH")
                implicit = generation(model, body(model, max_tokens=32, seed=None), "persistent-defaults")
                trace(implicit, "temperature", .43, "model_preferences")
                trace(implicit, "top_k", 0, "model_preferences")
                trace(implicit, "seed", 1235, "model_preferences")
                explicit = generation(model, body(model, temperature=0, top_k=5, seed=0, max_tokens=32), "request-over-defaults")
                trace(explicit, "temperature", 0, "request")
                trace(explicit, "top_k", 5, "request")
                trace(explicit, "seed", 0, "request")
                saved = api(route)["defaults"]
                require(saved["temperature"] == .43 and saved["top_k"] == 0 and saved["seed"] == 1235,
                        "Individual request mutated persistent model defaults")
                return {"before": original, "saved_after_request": saved}
            record(model + "/persistent-defaults-and-request-precedence", preferences)

            def stale_resources():
                api(route + "/settings", {"n_ctx": 8192}, method="PATCH")
                try:
                    budget = api("/api/v1/tokenize", body(model, max_tokens=32))
                    require(budget == {"available": False}, "Tokenizer budget used a stale context revision")
                    error = api(route + "/plan", expected=409)
                    require(error["error"]["code"] == "engine_busy", "Changed resources returned a stale plan")
                finally:
                    api(route + "/settings", {"n_ctx": 4096}, method="PATCH")
                api(route + "/load", {})
                plan = api(route + "/plan")
                require(plan["allocation_verified"] and plan["allocated_context_length"] == 4096,
                        "Reload did not refresh the actual resource plan")
                return {"stale_budget": budget, "stale_plan": error, "reloaded_context": 4096}
            record(model + "/settings-invalidate-plan-and-token-budget", stale_resources)

            def reasoning_preferences():
                name, preferred, override = ("reasoning_effort", "high", "low") if "inkling" in model else ("enable_thinking", True, False)
                original_default = api("/v1/models/" + model)["alfred"]["capabilities"]["controls"][name]["default"]
                try:
                    saved = api(route + "/settings", {name: preferred}, method="PATCH")
                    require(saved["defaults"][name] == preferred, "Reasoning preference not persisted")
                    public = api("/v1/models/" + model)["alfred"]["capabilities"]["controls"][name]
                    require(public["default"] == preferred and public["default_source"] == "model_preferences",
                            "Published reasoning default does not match preference")
                    implicit = generation(model, body(model, max_tokens=512), "persistent-reasoning-default")
                    item = trace(implicit, name, preferred, "model_preferences")
                    require(item["requested"] is None, "Persistent value mislabeled as an explicit request")
                    explicit = generation(model, body(model, max_tokens=512, **{name: override}), "reasoning-request-override")
                    trace(explicit, name, override, "request")
                    require(api(route)["defaults"][name] == preferred, "Request modified persistent reasoning")
                    # Exercise the administrative capability cache while the
                    # preferred value is active before clearing it.
                    api(route + "/load", {})
                finally:
                    cleared = api(route + "/settings", {name: None}, method="PATCH")
                require(name not in cleared["defaults"] and name not in cleared["explicit_default_keys"],
                        "Null did not clear the preference and provenance")
                reset = api("/v1/models/" + model)["alfred"]["capabilities"]["controls"][name]
                require(reset["default"] == original_default and reset["default_source"] == "server_default",
                        "Cleared preference left a stale public default")
                incompatible = {"enable_thinking": False} if "inkling" in model else {"reasoning_effort": "high"}
                api(route + "/settings", incompatible, method="PATCH", expected=400)
                return {"control": name, "preferred": preferred, "request_override": override,
                        "cleared_default": reset["default"], "incompatible_preference_rejected": True}
            record(model + "/persistent-reasoning-and-request-override", reasoning_preferences)

            def overflow_recovery():
                options = body(model, max_tokens=1)
                options["messages"][0]["content"] = " hello" * 6000
                error = api("/v1/chat/completions", options, expected=400)
                require(error["error"]["code"] == "context_length_exceeded", "Wrong overflow error")
                result = generation(model, body(model, max_tokens=32), "valid-after-context-overflow")
                return {"overflow": error, "next_request_id": result["id"]}
            record(model + "/overflow-and-next-valid-request", overflow_recovery)

            def unloaded_plan():
                api(route + "/unload", {})
                status = api("/api/v1/system/status")
                plan = api(route + "/plan")
                require(plan["allocation_verified"] is False and plan["allocated_context_length"] is None,
                        "Unloaded context remains advertised allocated")
                require(plan["effective_context_per_slot"] is None, "Estimated slot context advertised allocated")
                return {"status_after_unload": status, "fresh_estimate": plan}
            record(model + "/unload-and-estimate-again", unloaded_plan)

            def memory_rejection_recovery():
                api(route + "/settings", {"fit_margin_bytes": 1099511627776}, method="PATCH")
                try:
                    plan = api(route + "/plan")
                    require(plan["status"] == "does_not_fit" and plan["allocation_verified"] is False,
                            "Impossible memory reserve accepted")
                    rejected = api(route + "/load", {}, expected=503)
                    status = api("/api/v1/system/status")
                    require(status["state"] == "idle" and status["loaded_model"] is None,
                            "Failed allocation left model marked loaded")
                finally:
                    api(route + "/settings", {"fit_margin_bytes": 1073741824}, method="PATCH")
                result = generation(model, body(model, max_tokens=32), "valid-after-memory-rejection")
                api(route + "/unload", {})
                return {"rejection": rejected, "failed_plan": plan, "next_request_id": result["id"]}
            record(model + "/memory-rejection-and-recovery", memory_rejection_recovery)

        def unchanged_models():
            for metadata in originals.values():
                current = Path(metadata["path"]).stat()
                require(current.st_size == metadata["size_bytes"] and current.st_mtime_ns == metadata["mtime_ns"],
                        "Original GGUF changed")
            return {"originals_unchanged": True, "models_not_copied": True}
        record("original-model-files-unchanged", unchanged_models)
    except Exception as error:
        report["fatal_error"] = str(error).replace(admin, "[redacted]")
    finally:
        client.close()
        if child is not None:
            try:
                api("/api/v1/system/stop", {})
                child.wait(timeout=20)
            except Exception:
                if child.poll() is None:
                    child.terminate()
                    child.wait(timeout=20)
        log.close()
        report["finished_utc"] = time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime())
        report["summary"] = {"passed": sum(case["status"] == "PASS" for case in report["cases"]),
            "failed": sum(case["status"] == "FAIL" for case in report["cases"]),
            "visible_generations": sum(row.get("quality", {}).get("visible_content", False) for row in report["generations"]),
            "generations_without_visible_content": sum(row.get("quality", {}).get("status") == "NO_VISIBLE_CONTENT" for row in report["generations"]),
            "length_finishes": sum(row.get("quality", {}).get("finish_reason") == "length" for row in report["generations"])}
        save()
    print(json.dumps(report["summary"]), flush=True)
    return int(bool(report.get("fatal_error")) or report["summary"]["failed"] > 0)


if __name__ == "__main__":
    raise SystemExit(main())
