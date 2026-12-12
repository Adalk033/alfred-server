"""Exercise authenticated shutdown in an isolated, offline server directory."""
import argparse
import json
import os
from pathlib import Path
import socket
import subprocess
import tempfile
import time
import urllib.request


def exercise(binary, cycles, output, gguf=None, active=False):
    env = {k: v for k, v in os.environ.items() if not k.startswith("ALFRED_")}
    with tempfile.TemporaryDirectory(prefix="alfred-lifecycle-") as root:
        with socket.socket() as sock:
            sock.bind(("127.0.0.1", 0))
            port = sock.getsockname()[1]
        args = ["--data-dir", root]
        def command(*words):
            return subprocess.check_output([binary, *words, *args], env=env, timeout=30)
        command("config", "init", "--host", "127.0.0.1", "--port", str(port), "--offline", "--backend", "cpu")
        if gguf:
            config_path = Path(root) / "server.json"
            config = json.loads(config_path.read_text())
            config["models"] = [{"id": "local/cycle", "path": str(gguf.resolve(strict=True))}]
            config["resources"].update(n_ctx=2048, n_gpu_layers=0, n_threads=4)
            config_path.write_text(json.dumps(config))
        key = json.loads(command("keys", "bootstrap"))["key"]
        def api(path, body=None):
            req = urllib.request.Request(f"http://127.0.0.1:{port}"+path, data=body,
                headers={"Authorization": "Bearer "+key, "Content-Type": "application/json"})
            with urllib.request.urlopen(req, timeout=60) as response:
                return json.load(response)
        results = []
        for cycle in range(cycles):
            with output.with_suffix(".server.log").open("ab") as log:
                process = subprocess.Popen([binary, "serve", *args], env=env, stdout=log, stderr=log)
            row = {"cycle": cycle + 1, "scenario": "stream" if active else "loaded" if gguf else "idle"}
            stream = None
            try:
                deadline = time.monotonic() + (120 if gguf else 20)
                while process.poll() is None and time.monotonic() < deadline:
                    try:
                        status = api("/api/v1/system/status")
                        break
                    except OSError:
                        time.sleep(.05)
                else:
                    raise RuntimeError("startup failed")
                if status["process_id"] != process.pid:
                    raise RuntimeError("unexpected listener")
                if gguf:
                    model = api("/api/v1/models")["data"][0]
                    api("/api/v1/models/" + model["admin_id"] + "/load", b"{}")
                if active:
                    request = urllib.request.Request(f"http://127.0.0.1:{port}/v1/chat/completions",
                        headers={"Authorization": "Bearer " + key, "Content-Type": "application/json"},
                        data=json.dumps({"model": "local/cycle", "stream": True, "max_tokens": 512,
                            "messages": [{"role": "user", "content": "List 120 cities with their countries."}]}).encode())
                    stream = urllib.request.urlopen(request, timeout=60)
                    for line in stream:
                        if line.startswith(b"data:") and b'"content"' in line and b'"delta"' in line:
                            break
                    else:
                        raise RuntimeError("stream ended without a content delta")
                started = time.perf_counter()
                if not api("/api/v1/system/stop", b"{}")["stopping"]:
                    raise RuntimeError("shutdown rejected")
                row["exit_code"] = process.wait(timeout=15)
                row["shutdown_ms"] = round((time.perf_counter()-started)*1000, 2)
                if row["exit_code"]:
                    raise RuntimeError("unclean shutdown")
            except Exception as error:
                row["failure"] = str(error)
                raise
            finally:
                if stream:
                    stream.close()
                if process.poll() is None:
                    process.kill()
                    process.wait(timeout=10)
                row["exit_code"] = process.returncode
                results.append(row)
                output.write_text(json.dumps(results, indent=2), encoding="utf-8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--cycles", type=int, default=100)
    parser.add_argument("--gguf", type=Path, help="load this existing GGUF before each stop")
    parser.add_argument("--active-stream", action="store_true")
    options = parser.parse_args()
    if options.active_stream and not options.gguf:
        parser.error("--active-stream requires --gguf")
    exercise(str(options.binary.resolve()), options.cycles, options.output, options.gguf, options.active_stream)
