"""Opt-in real curl OpenAI contract; isolated offline loopback, existing GGUFs.

Bearer secrets reach curl only through --config - stdin, never argv or files.
Only public fixtures are recorded. No network downloads or user profile changes.
"""
from client_placement import auto_placement
import argparse
import hashlib
import json
import os
from pathlib import Path
import platform
import shutil
import socket
import subprocess
import time
import urllib.request

from advanced_inference_validation import MODELS, atomic_write_evidence


def digest(path):
    value = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(8 * 1024 * 1024), b""):
            value.update(block)
    return value.hexdigest()


def config_quote(value):
    return '"' + value.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n").replace("\r", "\\r") + '"'


def require(condition, message):
    if not condition:
        raise AssertionError(message)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--server", type=Path, required=True)
    parser.add_argument("--model-dir", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    exe, directory, output = args.server.resolve(), args.model_dir.resolve(), args.output.resolve()
    curl = shutil.which("curl.exe") or shutil.which("curl")
    if not curl or not exe.is_file() or output.exists():
        parser.error("Require real curl, existing server and a new output path")
    output.parent.mkdir(parents=True, exist_ok=True)
    state = output.parent / (output.stem + "-state-" + str(time.time_ns()))
    state.mkdir()
    env = dict(os.environ)
    cuda = Path("C:/Program Files/NVIDIA GPU Computing Toolkit/CUDA/v13.5/bin/x64")
    if cuda.is_dir(): env["PATH"] = str(cuda) + os.pathsep + env["PATH"]
    secrets, child = [], None
    report = {"schema_version": 1, "started_utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
        "binary": str(exe), "binary_sha256": digest(exe), "curl": curl,
        "curl_version": subprocess.check_output([curl, "--disable", "--version"], text=True).strip(),
        "server_version": subprocess.check_output([str(exe), "version"], env=env, text=True).strip(),
        "python_version": platform.python_version(), "models": {}, "cases": [], "requests": [], "state": str(state),
        "criteria": {"protocol": "Actual curl HTTP/JSON/SSE; native usage/timings; authenticated model ACL",
                     "quality": "Visible content and finish_reason=stop only; semantic correctness not evaluated"},
        "limitations": ["Loopback only, not cross-host or HTTPS validation", "No SSE fragment counts are token counts"]}

    def redact(value):
        encoded = json.dumps(value, ensure_ascii=False)
        for secret in secrets: encoded = encoded.replace(secret, "[redacted]")
        return json.loads(encoded)

    def save(): atomic_write_evidence(output, redact(report))

    def admin_api(route, body=None):
        report["requests"].append({"client": "stdlib_setup", "method": "GET" if body is None else "POST", "route": route})
        request = urllib.request.Request(base + route, data=None if body is None else json.dumps(body).encode(),
            headers={"Authorization": "Bearer " + admin, "Content-Type": "application/json"})
        opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
        with opener.open(request, timeout=300) as response: return json.load(response)

    def request(route, key=None, body=None, expected=200):
        lines = ["url = " + config_quote(base + route), "silent", "show-error", 'noproxy = "*"', "max-time = 300", "connect-timeout = 10",
                 'write-out = "\\n__ALFRED_CURL_HTTP__%{http_code}"']
        if key: lines.append("header = " + config_quote("Authorization: Bearer " + key))
        if body is not None:
            lines += ['request = "POST"', 'header = "Content-Type: application/json"',
                      "data = " + config_quote(json.dumps(body))]
        began = time.perf_counter()
        completed = subprocess.run([curl, "--disable", "--config", "-"], input="\n".join(lines) + "\n", text=True,
                                   encoding="utf8", capture_output=True, timeout=315, env=env)
        payload, marker, status = completed.stdout.rpartition("\n__ALFRED_CURL_HTTP__")
        report["requests"].append({"client": "curl", "method": "GET" if body is None else "POST", "route": route,
            "exit_code": completed.returncode, "http_status": status, "client_http_ms": (time.perf_counter() - began) * 1000})
        require(completed.returncode == 0, "curl transport failed: " + completed.stderr)
        require(marker and int(status) == expected, "Unexpected HTTP response: " + status + " " + payload)
        return payload if body and body.get("stream") else json.loads(payload)

    def record(name, work):
        row = {"case": name}
        try:
            row.update({"status": "PASS", "detail": work()})
            if row["detail"].get("quality_status") == "FAIL": row["status"] = "PARTIAL"
        except Exception as error: row.update({"status": "FAIL", "error": redact(str(error))})
        report["cases"].append(row)
        save()
        print(name, row["status"], flush=True)

    try:
        report["checkout_commit"] = subprocess.check_output(["git", "rev-parse", "HEAD"], text=True).strip()
        for model, filename in MODELS.items():
            path = directory / filename
            report["models"]["local/" + model + "-curl"] = {"path": str(path), "size_bytes": path.stat().st_size, "sha256": digest(path)}
        save()
        admin = json.loads(subprocess.check_output([str(exe), "keys", "bootstrap", "--data-dir", str(state)], env=env, text=True))["key"]
        secrets.append(admin)
        with socket.socket() as listener:
            listener.bind(("127.0.0.1", 0)); port = listener.getsockname()[1]
        base = f"http://127.0.0.1:{port}"
        config = json.loads(subprocess.check_output([str(exe), "config", "show", "--data-dir", str(state)], env=env, text=True))
        config.update({"backend": "cuda", "port": port, "models": [{"id": model, "path": row["path"]} for model, row in report["models"].items()]})
        config["network"]["offline"] = True
        config["resources"].update({"n_ctx": 4096, "n_gpu_layers": 99, "n_batch": 512, "n_ubatch": 256,
                                    "cache_type_k": "f16", "cache_type_v": "f16", "flash_attn": -1})
        if auto_placement():
            config["resources"].update(load_profile="auto", n_gpu_layers=-1)
        config["limits"]["request_timeout_seconds"] = 300
        (state / "server.json").write_text(json.dumps(config, indent=2), encoding="utf8")
        report["requested_configuration"] = config
        with (state / "server.log").open("w", encoding="utf8") as log:
            child = subprocess.Popen([str(exe), "serve", "--data-dir", str(state)], env=env, stdout=log, stderr=log,
                                     creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
            for _ in range(1200):
                require(child.poll() is None, "Isolated server exited")
                try: admin_api("/v1/models"); break
                except OSError: time.sleep(.1)
            else: raise TimeoutError("Startup timeout")
            report["hardware_and_engine"] = admin_api("/api/v1/system/resources")
            record("curl-missing-bearer", lambda: request("/v1/models", expected=401))
            record("curl-invalid-bearer", lambda: request("/v1/models", "public-invalid-token", expected=401))
            records = admin_api("/api/v1/models")["data"]
            for model in report["models"]:
                credential = admin_api("/api/v1/keys", {"name": "public curl fixture", "scopes": ["models:read", "inference:execute"], "allowed_models": [model], "rpm": 600})
                key = credential["key"]; secrets.append(key)
                route = "/api/v1/models/" + next(row["admin_id"] for row in records if row["id"] == model)
                admin_api(route + "/load", {})
                def catalog():
                    value = request("/v1/models", key)
                    require([row["id"] for row in value["data"]] == [model], "Model catalog ACL mismatch")
                    return value
                record(model + "/curl-catalog-acl", catalog)
                record(model + "/curl-denied-administration", lambda: request("/api/v1/keys", key, expected=403))
                caps = request("/v1/models/" + model, key)["alfred"]["capabilities"]["controls"]
                native = {"enable_thinking": False} if caps.get("enable_thinking", {}).get("supported") else {"reasoning_effort": "none"}
                body = {"model": model, "messages": [{"role": "user", "content": "Reply with exactly the word ready."}], "seed": 0, "temperature": 0, "max_tokens": 512, **native}
                other = next(value for value in report["models"] if value != model)
                record(model + "/curl-denied-other-model", lambda: request("/v1/chat/completions", key, {**body, "model": other}, expected=403))
                def completion(stream=False):
                    payload = request("/v1/chat/completions", key, {**body, **({"stream": True, "stream_options": {"include_usage": True}} if stream else {})})
                    if stream:
                        require(payload.rstrip().endswith("data: [DONE]"), "SSE terminal marker missing")
                        frames = [json.loads(line[6:]) for line in payload.splitlines() if line.startswith("data: ") and line != "data: [DONE]"]
                        require(not any("error" in frame for frame in frames), "SSE error frame")
                        finals = [frame for frame in frames if frame.get("choices") and frame["choices"][0].get("finish_reason")]
                        require(len(finals) == 1, "SSE finish reason missing or duplicated")
                        final = finals[0]; usage = next(frame["usage"] for frame in frames if frame.get("usage"))
                        visible = "".join((frame["choices"][0]["delta"].get("content") or "") for frame in frames if frame.get("choices"))
                    else:
                        require(payload["object"] == "chat.completion" and payload["model"] == model, "Completion identity mismatch")
                        final, usage, visible = payload, payload["usage"], payload["choices"][0]["message"].get("content") or ""
                    require(usage["prompt_tokens"] > 0 and usage["completion_tokens"] > 0, "Native token counts missing")
                    require(final["timings"]["predicted_n"] == usage["completion_tokens"], "Timings/usage mismatch")
                    require(final.get("alfred", {}).get("configuration") and "telemetry" in final["alfred"], "Alfred extensions missing")
                    finish = final["choices"][0]["finish_reason"]
                    return {"protocol_status": "PASS", "quality_status": "PASS" if visible.strip() and finish == "stop" else "FAIL",
                            "quality_scope": "visible content and termination only", "finish_reason": finish, "visible_content": visible,
                            "usage": usage, "timings": final["timings"], "alfred": final["alfred"], "raw_response": payload}
                record(model + "/curl-json", completion)
                record(model + "/curl-sse", lambda: completion(True))
            report["runtime"] = admin_api("/api/v1/system/status")
            admin_api("/api/v1/system/stop", {}); child.wait(timeout=20)
    except Exception as error:
        report["fatal_error"] = redact(str(error))
    finally:
        if child is not None and child.poll() is None: child.terminate(); child.wait(timeout=20)
        for row in report["models"].values():
            row["sha256_after"] = digest(Path(row["path"]))
            row["unchanged"] = row["sha256_after"] == row["sha256"]
        report["request_counts"] = {client: sum(row["client"] == client for row in report["requests"]) for client in ("curl", "stdlib_setup")}
        report["completed_utc"] = time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime())
        save()
    failed = "fatal_error" in report or any(row["status"] != "PASS" for row in report["cases"]) or any(not row["unchanged"] for row in report["models"].values())
    print(json.dumps({"passed": sum(row["status"] == "PASS" for row in report["cases"]), "failed": sum(row["status"] != "PASS" for row in report["cases"])}))
    return int(failed)


if __name__ == "__main__":
    raise SystemExit(main())
