"""Download one bounded, immutable GGUF through ModelManager and validate it on CPU.

Only the isolated out directory is changed. No GPU, existing model, real server
profile or external credentials are used. Failures and partial downloads remain
available for inspection. The default artifact is about 1.19 MB.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import socket
import struct
import subprocess
import time
import urllib.error
import urllib.parse
import urllib.request


DEFAULT_REVISION = "def3e2dd70df35ecbf6403ea347de4c5977220c1"
DEFAULT_SHA256 = "047bf46455a544931cff6fef14d7910154c56afbc23ab1c5e56a72e69912c04b"


def require(condition, message):
    if not condition:
        raise AssertionError(message)


def digest(path):
    value = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            value.update(block)
    return value.hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--server", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--repo", default="ggml-org/tiny-llamas")
    parser.add_argument("--revision", default=DEFAULT_REVISION)
    parser.add_argument("--filename", default="stories260K.gguf")
    parser.add_argument("--max-bytes", type=int, default=5 * 1024 * 1024)
    args = parser.parse_args()
    require(len(args.revision) == 40 and all(c in "0123456789abcdef" for c in args.revision),
            "An immutable commit SHA is required")
    require(24 <= args.max_bytes <= 5 * 1024 * 1024, "Download safety bound is at most 5 MiB")
    require(Path(args.filename).name == args.filename and args.filename.endswith(".gguf"), "Select one GGUF basename")
    exe, output = args.server.resolve(), args.output.resolve()
    require(exe.is_file(), "CPU server executable missing")
    output.parent.mkdir(parents=True, exist_ok=True)
    state_root = Path(__file__).resolve().parents[1] / "out"
    state_root.mkdir(exist_ok=True)
    workspace = state_root / (output.stem + "-state-" + str(time.time_ns()))
    workspace.mkdir()
    require(shutil.disk_usage(workspace).free >= 2 * args.max_bytes + 1024 * 1024, "Insufficient isolated disk space")
    env = dict(os.environ)
    admin = json.loads(subprocess.check_output([str(exe), "keys", "bootstrap", "--data-dir", str(workspace)],
                                              env=env, text=True))["key"]
    with socket.socket() as listener:
        listener.bind(("127.0.0.1", 0))
        port = listener.getsockname()[1]
    base = "http://127.0.0.1:" + str(port)
    config = json.loads(subprocess.check_output([str(exe), "config", "show", "--data-dir", str(workspace)],
                                               env=env, text=True))
    config.update({"backend": "cpu", "port": port, "models": [], "import_roots": []})
    config["resources"].update({"n_ctx": 512, "n_gpu_layers": 0, "n_batch": 128, "n_ubatch": 128,
                                "cache_type_k": "f16", "cache_type_v": "f16", "flash_attn": -1})
    config["sampling"]["max_completion_tokens"] = 64
    config["limits"]["max_output_tokens"] = 64
    config["network"].update({"offline": True, "huggingface_enabled": True})
    report = {"schema_version": 1, "started_utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
              "binary": str(exe), "binary_sha256": digest(exe), "backend": "cpu", "workspace": str(workspace),
              "source": {"repo": args.repo, "revision": args.revision, "filename": args.filename,
                         "max_bytes": args.max_bytes,
                         "primary_url": "https://huggingface.co/" + args.repo + "/blob/" + args.revision + "/" + args.filename},
              "cases": [], "job_transitions": [], "quality_evaluation": "NOT_APPLICABLE_TINY_TRANSPORT_FIXTURE"}
    child = None
    log = (workspace / "server.log").open("a", encoding="utf8")
    selected, job, installed = None, None, None
    model_id = "local/hf-tiny-contract"

    def save():
        output.write_text(json.dumps(report, indent=2, ensure_ascii=False), encoding="utf8")

    def api(route, body=None, expected=200):
        request = urllib.request.Request(base + route, data=None if body is None else json.dumps(body).encode(),
            headers={"Content-Type": "application/json", "Authorization": "Bearer " + admin})
        try:
            with urllib.request.urlopen(request, timeout=120) as response:
                status, data = response.status, json.load(response)
        except urllib.error.HTTPError as error:
            status, data = error.code, json.loads(error.read())
        require(status == expected, str((route, status, expected, data)))
        return data

    def stop():
        nonlocal child
        if child is not None:
            try:
                api("/api/v1/system/stop", {})
                child.wait(timeout=20)
            except Exception:
                if child.poll() is None:
                    child.terminate()
                    child.wait(timeout=20)
            child = None

    def start(offline):
        nonlocal child
        stop()
        config["network"]["offline"] = offline
        (workspace / "server.json").write_text(json.dumps(config, indent=2), encoding="utf8")
        child = subprocess.Popen([str(exe), "serve", "--data-dir", str(workspace)], env=env,
            stdout=log, stderr=log, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        for _ in range(600):
            require(child.poll() is None, "Server exited: " + str(child.returncode))
            try:
                api("/v1/models")
                return
            except OSError:
                time.sleep(.1)
        raise TimeoutError("Isolated server failed to start")

    def record(name, work):
        before = time.perf_counter()
        row = {"case": name}
        try:
            row.update({"status": "PASS", "detail": work()})
        except Exception as error:
            row.update({"status": "FAIL", "error": str(error).replace(admin, "[redacted]")})
        row["duration_ms"] = (time.perf_counter() - before) * 1000
        report["cases"].append(row)
        save()
        print(name, row["status"], flush=True)
        return row["status"] == "PASS"

    query = "/api/v1/catalog/files?" + urllib.parse.urlencode({"repo": args.repo, "revision": args.revision})
    download_body = {"id": model_id, "repo": args.repo, "revision": args.revision, "filename": args.filename}
    try:
        save()
        start(True)

        def offline_denied():
            catalog_error = api(query, expected=503)
            download_error = api("/api/v1/models/download", download_body, expected=503)
            require(catalog_error["error"]["code"] == "network_disabled" and
                    download_error["error"]["code"] == "network_disabled", "Offline policy did not block before transfer")
            require(api("/api/v1/downloads")["data"] == [], "Offline download created a job")
            require(not list((workspace / "models").rglob("*.gguf")), "Offline path wrote model bytes")
            return {"catalog": catalog_error, "download": download_error, "jobs_created": 0}
        record("offline-blocks-catalog-and-weights", offline_denied)
        start(False)

        def catalog_bound():
            nonlocal selected
            catalog = api(query)
            require(catalog["revision"] == args.revision, "Catalog changed requested immutable revision")
            matches = [entry for entry in catalog["data"] if entry["filename"] == args.filename]
            require(len(matches) == 1, "Requested tiny GGUF is absent or ambiguous")
            selected = matches[0]
            require(24 <= selected["size_bytes"] <= args.max_bytes, "Selected weights exceed download bound")
            require(isinstance(selected.get("sha256"), str) and len(selected["sha256"]) == 64,
                    "Primary catalog did not expose the upstream SHA-256")
            if args.repo == "ggml-org/tiny-llamas" and args.revision == DEFAULT_REVISION and args.filename == "stories260K.gguf":
                require(selected["sha256"].lower() == DEFAULT_SHA256, "Catalog hash differs from primary artifact page")
            report["catalog"] = catalog
            return selected
        catalog_ok = record("immutable-catalog-size-and-hash", catalog_bound)

        def download_real():
            nonlocal job
            require(selected is not None, "Cannot download without a bounded catalog entry")
            job = api("/api/v1/models/download", download_body, expected=202)
            require(job["total_bytes"] == selected["size_bytes"] and len(job["files"]) == 1,
                    "Download job is not the selected single bounded file")
            deadline = time.monotonic() + 180
            last = None
            while time.monotonic() < deadline:
                job = api("/api/v1/downloads/" + job["id"])
                identity = (job["state"], job["bytes_downloaded"])
                if identity != last:
                    report["job_transitions"].append({"observed_utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
                                                       "job": job})
                    save()
                    last = identity
                if job["state"] in ("completed", "failed", "cancelled", "paused"):
                    break
                time.sleep(.2)
            report["final_job"] = job
            require(job["state"] == "completed", "Real weights job did not complete: " + json.dumps(job))
            require(job["bytes_downloaded"] == selected["size_bytes"], "Final byte count mismatch")
            return job
        download_ok = record("real-single-file-model-manager-download", download_real) if catalog_ok else False

        def validate_weights():
            nonlocal installed
            require(job is not None and job["state"] == "completed", "No completed artifact to validate")
            target = (workspace / "models" / job["id"] / args.filename).resolve()
            require(target.is_relative_to(workspace.resolve()), "Artifact escaped the isolated state directory")
            require(target.stat().st_size == selected["size_bytes"], "Downloaded size mismatch")
            actual = digest(target)
            require(actual == selected["sha256"].lower(), "Actual SHA-256 differs from immutable upstream hash")
            with target.open("rb") as stream:
                header = stream.read(24)
            require(header[:4] == b"GGUF", "Downloaded bytes are not GGUF")
            version, tensors, metadata = struct.unpack("<IQQ", header[4:])
            require(version in (2, 3) and tensors > 0 and metadata > 0, "Invalid GGUF structure header")
            installed = api("/api/v1/models/" + job["admin_model_id"])
            require(installed["managed"] is True and installed["installed"] is True, "Downloaded GGUF was not imported")
            require(installed["sha256"].lower() == actual, "Registered artifact hash mismatch")
            require(installed["source"]["revision"] == args.revision, "Import lost immutable source revision")
            report["actual_artifact"] = {"path": str(target), "sha256": actual, "size_bytes": target.stat().st_size,
                                         "gguf_version": version, "tensor_count": tensors, "metadata_count": metadata}
            report["installed"] = installed
            return report["actual_artifact"]
        validated = record("downloaded-sha256-header-and-managed-import", validate_weights) if download_ok else False

        def cpu_inference():
            route = "/api/v1/models/" + installed["admin_id"]
            api(route + "/load", {})
            plan = api(route + "/plan")
            require(plan["allocation_verified"] is True, "CPU load did not verify a real context")
            before = time.perf_counter()
            result = api("/v1/chat/completions", {"model": model_id,
                "messages": [{"role": "user", "content": "Once upon a time"}], "max_tokens": 16,
                "temperature": 0, "seed": 0})
            elapsed = (time.perf_counter() - before) * 1000
            require(result["usage"]["prompt_tokens"] > 0 and result["usage"]["completion_tokens"] > 0,
                    "CPU request did not expose actual inference token counts")
            require(result["choices"][0]["finish_reason"] in ("stop", "length"), "CPU generation failed")
            api(route + "/unload", {})
            return {"allocation": plan, "response": result, "http_ms": elapsed,
                    "quality_evaluation": "NOT_APPLICABLE_TINY_TRANSPORT_FIXTURE"}
        if validated:
            record("downloaded-tiny-model-load-and-generation-on-cpu", cpu_inference)

            def one_artifact():
                artifacts = list((workspace / "models").rglob("*.gguf"))
                jobs = api("/api/v1/downloads")["data"]
                require(len(artifacts) == 1 and len(jobs) == 1, "Unexpected duplicate GGUF or download job")
                require({row["id"] for row in api("/v1/models")["data"]} == {model_id}, "Unexpected server model")
                return {"gguf_count": len(artifacts), "job_count": len(jobs), "only_isolated_profile_changed": True}
            record("one-bounded-artifact-and-isolated-profile", one_artifact)
    except Exception as error:
        report["fatal_error"] = str(error).replace(admin, "[redacted]")
    finally:
        stop()
        log.close()
        report["finished_utc"] = time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime())
        report["summary"] = {"passed": sum(row["status"] == "PASS" for row in report["cases"]),
                             "failed": sum(row["status"] == "FAIL" for row in report["cases"]),
                             "weights_downloaded": report.get("final_job", {}).get("state") == "completed",
                             "cpu_generation_verified": any(row["case"] == "downloaded-tiny-model-load-and-generation-on-cpu" and
                                 row["status"] == "PASS" for row in report["cases"])}
        save()
    print(json.dumps(report["summary"]), flush=True)
    return int(bool(report.get("fatal_error")) or report["summary"]["failed"] > 0 or not report["summary"]["weights_downloaded"])


if __name__ == "__main__":
    raise SystemExit(main())
