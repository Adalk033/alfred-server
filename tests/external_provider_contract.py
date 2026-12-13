"""Opt-in loopback test with existing GGUFs and synthetic Desktop-style registrations."""
from client_placement import auto_placement
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

from advanced_inference_validation import Experiment, MODELS, sha256


def run(args, root, family):
    experiment = Experiment(args, root / family, family)
    # Exercise the same identifier shape as an existing Desktop registration.
    experiment.model_id = "local/desktop-" + ("1" if family == "inkling" else "2") * 24
    try:
        experiment.start(4096)
        key = experiment.key("external interoperability fixture")["key"]
        rows = experiment.api("/v1/models", key=key)["data"]
        assert len(rows) == 1
        row = rows[0]
        model = row["id"]
        body = {"model": model, "messages": [{"role": "user", "content": "Hola"}]}
        error = experiment.api("/v1/chat/completions", {**body, "stream": True, "max_tokens": 32768},
                               key=key, expected=400)["error"]
        assert error["param"] == "max_tokens"
        expected_code = "invalid_request" if args.baseline else "output_limit_exceeded"
        assert error["code"] == expected_code, error
        if not args.baseline:
            assert model != experiment.model_id and row["context_length"] == experiment.context
            assert row["meta"]["n_ctx"] == experiment.context
            assert row["alfred"]["metadata"]["native_context_length"] > experiment.context
            assert experiment.api("/v1/models/" + experiment.model_id, key=key)["id"] == model
            other_model = "local/missing"
            error_body = experiment.api("/v1/chat/completions", {**body, "model": other_model},
                                        key=key, expected=403)
            assert error_body["error"]["code"] == "model_not_allowed"
            context_error = experiment.api("/v1/chat/completions", {**body, "max_completion_tokens": experiment.context},
                                           key=key, expected=400)["error"]
            assert (context_error["code"], context_error["param"]) == ("context_length_exceeded", "max_completion_tokens")
        explicit = experiment.api("/v1/chat/completions", {**body, **experiment.native_options,
                                  "model": experiment.model_id, "max_tokens": 2048}, key=key)
        assert explicit["usage"]["completion_tokens"] > 0
        automatic = experiment.api("/v1/chat/completions", {**body, **experiment.native_options}, key=key)
        assert automatic["usage"]["completion_tokens"] > 0
        receipts = {item["request_id"]: item["model"] for item in experiment.usage(key)}
        assert receipts[explicit["id"]] == receipts[automatic["id"]] == experiment.model_id
        detail = {"status": "PASS", "public_id": model, "context": experiment.context, "error": error,
                  "explicit_usage": explicit["usage"], "automatic_usage": automatic["usage"]}
        env = {**os.environ, "ALFRED_API_KEY": key, "ALFRED_BASE_URL": experiment.base + "/v1",
               "ALFRED_MODEL": model, "ALFRED_CLI_STATE_DIR": str(root / (family + "-cli")),
               "ALFRED_MAX_TOKENS": "512"}
        if args.cli:
            result = subprocess.run(["node", str(args.cli), "run", "--json", "--mode", "read-only", "--", "Hola"],
                                    env=env, capture_output=True, text=True, encoding="utf8", timeout=240)
            assert result.returncode == 0 and json.loads(result.stdout)["answer"].strip(), "CLI reply missing"
            detail["cli"] = "PASS"
        if args.powershell:
            command = ('(Invoke-RestMethod -Uri ($env:ALFRED_BASE_URL + "/models") '
                       '-Headers @{Authorization=("Bearer " + $env:ALFRED_API_KEY)}).data.id')
            ids = subprocess.check_output(["pwsh", "-NoProfile", "-Command", command], env=env, text=True)
            assert ids.strip() == model
            detail["powershell_discovery"] = "PASS"
        if args.unsloth_backend:
            # Studio pools HTTP connections per process. Each model gets a fresh event loop and pool.
            transport = Path(__file__).resolve().parents[1] / "scripts" / "validate_unsloth_transport.py"
            style = "reasoning_effort" if family == "inkling" else "chat_template_kwargs.enable_thinking"
            transport_output = root / (family + "-transport.json")
            subprocess.run(
                [sys.executable, "-B", str(transport), "--url", env["ALFRED_BASE_URL"],
                 "--backend", str(args.unsloth_backend), "--model", model, "--style", style,
                 "--output", str(transport_output)],
                env=env, timeout=240, check=True,
            )
            detail["transport"] = json.loads(transport_output.read_text(encoding="utf8"))
        return detail
    finally:
        experiment.stop()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--server", type=Path, required=True)
    parser.add_argument("--model-dir", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--baseline", action="store_true")
    parser.add_argument("--cli", type=Path)
    parser.add_argument("--powershell", action="store_true")
    parser.add_argument("--unsloth-backend", type=Path)
    parser.set_defaults(gguf=None, mtp_draft_tokens=0, prefix_checkpoint_mib=0, max_tokens=512,
                        recovery_max_tokens=512, backend="cuda", gpu_layers=99, batch=512, ubatch=256, threads=0,
                        threads_batch=0, flash_attn=-1, cache_k="f16", cache_v="f16",
                        profile="manual", timeout=240, thinking="off", reasoning_effort="none")
    args = parser.parse_args()
    if auto_placement():
        args.profile, args.gpu_layers = 'auto', -1
    args.server = args.server.resolve()
    report = {"server_sha256": sha256(args.server), "models": {}}
    with TemporaryDirectory() as workspace:
        for family in MODELS:
            report["models"][family] = run(args, Path(workspace), family)
            args.output.write_text(json.dumps(report, indent=2) + "\n", encoding="utf8")
