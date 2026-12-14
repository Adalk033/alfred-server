"""Offline context estimates only. Never load weights for generation."""
import argparse
import json
import tempfile
import subprocess
import urllib.request
import os
from pathlib import Path

from advanced_inference_validation import Experiment, sha256


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("server", type=Path)
    parser.add_argument("model_dir", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument('--pattern', help='Existing model filename glob, without .gguf')
    parser.add_argument('--contexts', type=int, nargs='+')
    parser.add_argument('--ubatches', type=int, nargs='+', default=[256])
    parser.add_argument('--cache', choices=['f16','q8_0','q4_0'], default='f16')
    parser.add_argument('--flash', type=int, choices=[-1,0,1], default=-1)
    parser.add_argument('--reuse-process', action='store_true', help='Replan isolated registration after explicit settings changes')
    parser.add_argument('--planner', type=Path, help='Native test_resource_planner for fixed driver-snapshot estimates')
    parser.add_argument('--free-bytes', type=int, help='Replay a driver snapshot, not physical memory pressure')
    args = parser.parse_args()
    if args.output.exists():
        parser.error("Use a new output file")
    if bool(args.planner) != (args.free_bytes is not None) or (args.free_bytes is not None and args.free_bytes < 1):
        parser.error('Use --planner with positive --free-bytes')
    args.server = args.server.resolve(strict=True)
    args.backend, args.profile = "cuda", "auto"
    args.gpu_layers, args.flash_attn = -1, args.flash
    args.batch, args.ubatch = 512, 256
    args.threads = args.threads_batch = 0
    args.timeout = 180
    report = {"binary_sha256": sha256(args.server), "commit": subprocess.check_output(
        ['git','rev-parse','HEAD'], text=True).strip(), "estimates": [],
        'runtime_environment': {k:os.environ.get(k) for k in ('GGML_OP_OFFLOAD_MIN_BATCH','GGML_CUDA_CUBLAS_COMPUTE_TYPE')}}
    if args.planner:
        args.planner = args.planner.resolve(strict=True)
        report.update(planner_sha256=sha256(args.planner), replayed_driver_free_bytes=args.free_bytes,
                      method='no_alloc graph with replayed driver snapshot; not physical pressure')
    for pattern in ([args.pattern] if args.pattern else ("Qwen3.5*", "Inkling*", "Llama*", "Mistral*", "gemma*", "gpt-oss*", "Qwen4*00001*")):
        files = list(args.model_dir.rglob(pattern + ".gguf"))
        if len(files) != 1:
            raise ValueError((pattern, len(files)))
        args.gguf = files[0].resolve()
        probes = [(0, "f16")]
        if pattern.startswith("Inkling"):
            probes += [(16384, "q8_0"), (32768, "q4_0")]
        if pattern.startswith("Qwen3.5"):
            probes += [(49152, "f16"), (128000, "f16")]
        if args.contexts:
            probes = [(context,args.cache) for context in args.contexts]
        with tempfile.TemporaryDirectory() as shared_root:
            shared = None
            try:
                if args.reuse_process and not args.planner:
                    args.cache_k = args.cache_v = args.cache
                    shared = Experiment(args, Path(shared_root)/'server', 'audit')
                    shared.start(4096, plan_only=True)
                for context, kv, ubatch in [(c,k,u) for c,k in probes for u in args.ubatches]:
                    args.ubatch = ubatch
                    args.cache_k = args.cache_v = kv
                    row = {"model": args.gguf.name, "context": context, "kv": kv, "ubatch": ubatch, 'flash': args.flash}
                    with tempfile.TemporaryDirectory() as root:
                        server = shared or Experiment(args, Path(root)/'server', 'audit')
                        try:
                            if args.planner:
                                env = dict(os.environ)
                                env['PATH'] = 'C:/Program Files/NVIDIA GPU Computing Toolkit/CUDA/v13.5/bin/x64;' + env['PATH']
                                result = subprocess.run([str(args.planner),str(args.gguf),'cuda','0','-1',
                                    str(args.free_bytes)+'B',str(context),kv,str(ubatch),str(args.flash),'1'],
                                    env=env,capture_output=True,text=True,timeout=args.timeout)
                                row['returncode'] = result.returncode
                                row['plan'] = next(json.loads(line) for line in reversed(result.stdout.splitlines()) if line.startswith('{'))
                            elif shared:
                                request = urllib.request.Request(shared.base+shared.route+'/settings',
                                    json.dumps(dict(load_profile='auto',n_ctx=context,n_gpu_layers=-1,n_batch=512,
                                        n_ubatch=ubatch,cache_type_k=kv,cache_type_v=kv,flash_attn=args.flash)).encode(),
                                    {'Authorization':'Bearer '+shared.admin,'Content-Type':'application/json'},method='PATCH')
                                with urllib.request.urlopen(request, timeout=args.timeout) as response:
                                    json.load(response)
                                row['plan'] = shared.api(shared.route+'/plan')
                            else:
                                row["plan"] = server.start(context, plan_only=True)
                        except Exception as exc:
                            row["error"] = server.redact(str(exc))
                        finally:
                            if not shared:
                                server.stop()
                    report["estimates"].append(row)
                    args.output.write_text(json.dumps(report, indent=2), encoding="utf8")
                    print(row["model"], context, ubatch, row.get("plan", {}).get("estimated_fit_context_length"), row.get("error"), flush=True)
            finally:
                if shared:
                    shared.stop()


if __name__ == "__main__":
    main()
