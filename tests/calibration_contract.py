"""Exercise the calibration registry with an existing model and a temporary offline server."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import subprocess
import tempfile
import time
import urllib.error
import urllib.request

from private_tls_contract import port


def exercise(binary, gguf, output, context=1024, baseline=False, backend="cpu"):
    checks = {}
    def passed(name, detail=True):
        checks[name] = detail
        output.write_text(json.dumps(checks, indent=2), encoding="utf-8")

    with tempfile.TemporaryDirectory(prefix="alfred-calibration-") as directory:
        root = Path(directory)
        listen = port()
        def cli(*args):
            return json.loads(subprocess.check_output([binary, *args, "--data-dir", root], timeout=30))

        cli("config", "init", "--backend", backend, "--offline", "--port", str(listen))
        secret = cli("keys", "bootstrap")["key"]
        cfg_path = root / "server.json"
        cfg = json.loads(cfg_path.read_text())
        cfg["resources"].update(n_ctx=context, n_threads=4, n_gpu_layers=0 if backend=="cpu" else 999, fit_min_context=512, load_profile="auto")
        cfg["models"] = [{"id": "local/caltest", "path": str(gguf.resolve(strict=True))}]
        cfg_path.write_text(json.dumps(cfg))
        def api(route, body=None, key=secret, expected=200):
            req = urllib.request.Request(f"http://127.0.0.1:{listen}" + route,
                data=None if body is None else json.dumps(body).encode(),
                headers={"Authorization":"Bearer " + key, "Content-Type":"application/json"})
            try:
                with urllib.request.urlopen(req, timeout=200) as resp:
                    code, result = resp.status, json.load(resp)
            except urllib.error.HTTPError as exc:
                code, result = exc.code, json.load(exc)
            if code != expected:
                raise RuntimeError((route, code, result.get("error", {}).get("code")))
            return result

        for stage in ("measure", "persist", "auto", "explicit", "invalidate"):
            if stage in ("auto", "explicit"):
                cfg["resources"]["n_ctx"] = 0 if stage == "auto" else 2048
                cfg_path.write_text(json.dumps(cfg))
            if stage == "invalidate":
                cfg["resources"]["n_ctx"] = context
                cfg["resources"]["n_threads"] = 3
                cfg_path.write_text(json.dumps(cfg))
            with output.with_suffix(".server.log").open("a", encoding="utf8") as log:
                process = subprocess.Popen([binary, "serve", "--data-dir", root], stdout=log, stderr=log)
                try:
                    for _ in range(600):
                        if process.poll() is not None:
                            raise RuntimeError(("server exited", process.returncode))
                        try:
                            api("/health")
                            break
                        except OSError:
                            time.sleep(.1)
                    else:
                        raise TimeoutError("startup")
                    item = api("/api/v1/models")["data"][0]
                    route = "/api/v1/models/" + item["admin_id"] + "/calibration"
                    state = api(route)
                    if stage == "measure":
                        assert state["state"] == "uncalibrated"
                        reader = api("/api/v1/keys", {"name":"reader","scopes":["system:read","models:read"]}, expected=201)["key"]
                        api(route + "/run", {}, reader, 403)
                        passed("reader-cannot-calibrate")
                        record = api(route + "/run", {})["record"]
                        assert len(record["samples"]) == 5 and record["allocated_context"] == context
                        if not baseline:
                            assert record["candidate"]["allocated_context"] == context
                            assert record["verified_repetitions"] == 5 and record["warmups"] == 1
                            assert all(x["input_tokens"] > 0 and x["output_tokens"] > 0 for x in record["samples"])
                        passed("measured", {"context":context, "decode_tps_median":record["decode_tps_median"]})
                    elif stage == "persist":
                        assert state["state"] == "valid" and state["last_run"]["completed"] == 6
                        passed("persisted-across-restart")
                        with ThreadPoolExecutor(max_workers=1) as pool:
                            rerun = pool.submit(api, route + "/run", {}, secret, 409)
                            deadline = time.monotonic() + 30
                            while api(route)["last_run"]["state"] != "calibrating":
                                if rerun.done() or time.monotonic() >= deadline:
                                    raise RuntimeError("Could not observe active calibration")
                                time.sleep(.05)
                            busy = api(route + "/run", {}, expected=409)
                            assert busy["error"]["code"] == "calibration_busy"
                            assert api(route + "/cancel", {})["cancel_requested"]
                            rerun.result(timeout=60)
                        cancelled = api(route)
                        assert cancelled["last_run"]["state"] == "cancelled"
                        assert cancelled["record"] == state["record"]
                        passed("cancelled-rerun-keeps-last-verified-record")
                    elif stage == "auto":
                        assert state["state"] == "valid"
                        if not baseline:
                            ctx = api("/v1/models")["data"][0]["alfred"]["context"]
                            assert ctx["source"]=="calibration" and ctx["advertised"]==context, ctx
                            passed("catalog-selected-calibration",ctx)
                        assert "lowest median" in state["selection_criterion"]
                        record = state["record"]
                        assert record["latency_ms_median"] == sorted(s["latency_ms"] for s in record["samples"])[2]
                        assert record["draft_tokens"] == 0
                        plan = api(route.removesuffix("/calibration") + "/plan")
                        if baseline:
                            assert plan["estimated_fit_context_length"] == context
                            assert any(c["source"] == "calibration_registry" for c in plan["changes"])
                            passed("baseline-plan", plan)
                            return
                        assert plan["calibration_candidate"]["allocated_context_length"] == context, plan
                        assert plan["requested_context_length"] == 0
                        assert plan["recommended_context_length"] > context, plan
                        assert plan["context_selection_reason"] == "larger_current_fit"
                        assert plan["validated_max_context_length"] is None
                        passed("auto-plan", plan)
                        passed("automatic-planner-exceeds-short-calibration")
                    elif stage == "explicit":
                        assert state["state"] == "stale"
                        plan = api(route.removesuffix("/calibration") + "/plan")
                        assert plan["effective"]["n_ctx"] == 2048
                        passed("explicit-context-wins")
                        second = api(route + "/run", {})["record"]
                        assert second["allocated_context"] == 2048
                        saved = api(route)
                        assert saved["state"] == "valid"
                        assert saved["record"]["allocated_context"] == 2048
                        contexts = sorted(item["allocated_context"] for item in saved["records"])
                        assert contexts == sorted([context, 2048]), contexts
                        passed("distinct-contexts-retained", contexts)
                    else:
                        assert state["state"] == "stale" and state["record"] is None
                        passed("changed-cpu-thread-count-invalidates")
                finally:
                    if process.poll() is None:
                        try:
                            api("/api/v1/system/stop", {})
                            process.wait(timeout=20)
                        finally:
                            if process.poll() is None:
                                process.kill()
                                process.wait()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("binary", "gguf", "output"):
        parser.add_argument(name, type=Path)
    parser.add_argument("--context", type=int, choices=(1024, 16384), default=1024)
    parser.add_argument("--baseline", action="store_true", help="Verify pre-fix registry early return")
    parser.add_argument("--backend", choices=("cpu","cuda"), default="cpu")
    args = parser.parse_args()
    exercise(args.binary.resolve(), args.gguf, args.output, args.context, args.baseline, args.backend)

