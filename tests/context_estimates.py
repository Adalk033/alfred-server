"""Offline context estimates only. Never load weights for generation."""
import argparse
import json
import tempfile
from pathlib import Path

from advanced_inference_validation import Experiment, sha256


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("server", type=Path)
    parser.add_argument("model_dir", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    if args.output.exists():
        parser.error("Use a new output file")
    args.server = args.server.resolve(strict=True)
    args.backend, args.profile = "cuda", "auto"
    args.gpu_layers, args.flash_attn = -1, -1
    args.batch, args.ubatch = 512, 256
    args.threads = args.threads_batch = 0
    args.timeout = 180
    report = {"binary_sha256": sha256(args.server), "estimates": []}
    for pattern in ("Qwen3.5*", "Inkling*", "Llama*", "Mistral*", "gemma*", "gpt-oss*", "Qwen4*00001*"):
        files = list(args.model_dir.rglob(pattern + ".gguf"))
        if len(files) != 1:
            raise ValueError((pattern, len(files)))
        args.gguf = files[0].resolve()
        probes = [(0, "f16")]
        if pattern.startswith("Inkling"):
            probes += [(16384, "q8_0"), (32768, "q4_0")]
        if pattern.startswith("Qwen3.5"):
            probes += [(49152, "f16"), (128000, "f16")]
        for context, kv in probes:
            args.cache_k = args.cache_v = kv
            row = {"model": args.gguf.name, "context": context, "kv": kv}
            with tempfile.TemporaryDirectory() as root:
                server = Experiment(args, Path(root) / "server", "audit")
                try:
                    row["plan"] = server.start(context, plan_only=True)
                except Exception as exc:
                    row["error"] = server.redact(str(exc))
                finally:
                    server.stop()
            report["estimates"].append(row)
            args.output.write_text(json.dumps(report, indent=2), encoding="utf8")
            print(row["model"], context, row.get("plan", {}).get("estimated_fit_context_length"), row.get("error"))


if __name__ == "__main__":
    main()
