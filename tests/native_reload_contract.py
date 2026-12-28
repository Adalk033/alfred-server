"""Bounded native reload/JSON cycles. Existing single GGUF, isolated profile, no calibration."""
import argparse
import ctypes
import json
import os
import re
import tempfile
from pathlib import Path
from types import SimpleNamespace
from advanced_inference_validation import Experiment, atomic_write_evidence, fixture, sha256


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('server', 'gguf', 'output'): parser.add_argument('--'+name, type=Path, required=True)
    parser.add_argument('--expected-file-sha256', required=True)
    parser.add_argument('--context', type=int, choices=(8192, 16384, 32768), default=32768)
    parser.add_argument('--cycles', type=int, choices=(3, 5), default=5)
    args = parser.parse_args()
    if args.output.exists(): parser.error('New output required')
    args.server, args.gguf = args.server.resolve(strict=True), args.gguf.resolve(strict=True)
    if re.search(r'-\d{5}-of-\d{5}\.gguf$', args.gguf.name, re.I): parser.error('Single-file fixture required')
    model_hash = sha256(args.gguf)
    if model_hash != args.expected_file_sha256.lower(): raise RuntimeError('Existing GGUF identity mismatch')
    settings = SimpleNamespace(server=args.server, gguf=args.gguf, backend='cuda', profile='auto', gpu_layers=-1,
        batch=512, ubatch=256, threads=0, threads_batch=0, flash_attn=-1, cache_k='f16', cache_v='f16',
        context_limit=args.context, timeout=240, max_tokens=512, thinking='on', reasoning_effort='low')
    report = dict(status='RUNNING', binary_sha256=sha256(args.server), model_sha256=model_hash,
        harness_sha256=sha256(Path(__file__)), context=args.context, cycles=[], usual_profiles_modified=False,
        scope='Short reload/JSON checks only; not occupied-window, Registry promotion or prolonged stability')
    if os.name == 'nt': report['windows_elevated'] = bool(ctypes.windll.shell32.IsUserAnAdmin())
    def save(): atomic_write_evidence(args.output, report)
    save()
    with tempfile.TemporaryDirectory(prefix='alfred-reload120-') as folder:
        server = Experiment(settings, Path(folder)/'server', 'reload-public-fixture')
        try:
            server.start(args.context, plan_only=True)
            identity = server.api('/api/v1/system/status')
            report['runtime_identity'] = {key: identity.get(key) for key in ('version', 'source_revision', 'binary_sha256', 'llama_commit')}
            assert server.api(server.route)['sha256'] == model_hash
            initial_preferences = server.api(server.route)['resources']
            assert not server.api(server.route+'/calibration')['records']
            prompt, expected = fixture(60, 'retrieval')
            schema = dict(type='object', properties={key:dict(type='string') for key in ('begin', 'middle', 'end')},
                          required=['begin', 'middle', 'end'], additionalProperties=False)
            extra = dict(response_format=dict(type='json_schema', json_schema=dict(name='public_reload', strict=True, schema=schema)))
            for cycle in range(args.cycles):
                row = dict(cycle=cycle+1, status='RUNNING')
                report['cycles'].append(row);save()
                row['before'] = server.api('/api/v1/system/resources')
                server.api(server.route+'/load', {})
                plan = server.api(server.route+'/plan');row['plan'] = plan;save()
                assert plan['allocation_verified'] and plan['effective']['n_ctx'] == args.context
                assert plan['effective']['cache_type_k'] == plan['effective']['cache_type_v'] == 'f16'
                assert plan['effective']['mtp_draft_tokens'] == 0 and plan['checkpoint_budget_bytes'] == 0
                loaded = server.api('/api/v1/system/resources');row['loaded'] = loaded
                server.context = args.context
                server.native_options = {'reasoning_effort':'low'}
                result = server.generate(prompt, expected, server.count(prompt, **extra),
                    key=server.key('public reload '+str(cycle+1))['key'], **extra)
                row['quality'], row['protocol'] = result['quality'], result['protocol_status']
                assert row['quality']['status'] == row['protocol'] == 'PASS'
                server.api(server.route+'/unload', {})
                after = server.api('/api/v1/system/resources');row['after_unload'] = after
                if loaded.get('gpu', {}).get('vram_known') and after.get('gpu', {}).get('vram_known'):
                    assert after['gpu']['vram_free_mb'] > loaded['gpu']['vram_free_mb'] + 128
                assert server.api(server.route)['resources'] == initial_preferences
                assert not server.api(server.route+'/calibration')['records']
                row['status'] = 'PASS';save();print('reload '+str(cycle+1)+' PASS', flush=True)
            report['status'] = 'PASS'
        except Exception as error:
            report.update(status='FAIL', error_type=type(error).__name__, error=server.redact(str(error))[:1000])
            raise
        finally:
            server.log.flush()
            lines = (server.state/'server.log').read_text(errors='replace').splitlines()
            report['resource_diagnostic'] = [server.redact(line)[:600] for line in lines
                if re.search('failed|error|allocat|buffer size|memory|offload|n_ctx', line, re.I)][-65:]
            server.stop();report['own_server_stopped'] = server.process is None or server.process.poll() is not None;save()
    print(report['status'], flush=True)


if __name__ == '__main__':
    main()
