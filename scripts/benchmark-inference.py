"""Offline, isolated and repeatable HTTP benchmarks; retains failures and warmups.

No model copying, network downloads or changes to the user's server profile.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import socket
import statistics
import subprocess
import time
import urllib.error
import urllib.request


def digest(path):
    value = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(8 * 1024 * 1024), b''):
            value.update(block)
    return value.hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--server', type=Path, required=True)
    parser.add_argument('--model-dir', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--contexts', default='4096')
    parser.add_argument('--cache', default='f16')
    parser.add_argument('--flash-attn', type=int, default=-1)
    parser.add_argument('--gpu-layers', type=int, default=99)
    parser.add_argument('--backend', choices=['cuda', 'cpu'], default='cuda')
    parser.add_argument('--profile', default='manual')
    parser.add_argument('--repetitions', type=int, default=3)
    parser.add_argument('--max-tokens', type=int, default=128)
    parser.add_argument('--extra-body', default='{}')
    parser.add_argument('--label', default='measurement')
    parser.add_argument('--batch', type=int, default=512)
    parser.add_argument('--ubatch', type=int, default=256)
    parser.add_argument('--prompt-file', type=Path)
    parser.add_argument('--model', choices=['all', 'inkling', 'qwen'], default='all')
    parser.add_argument('--gguf', type=Path, help='Existing single GGUF or first shard of a group')
    args = parser.parse_args()
    if args.gguf and args.model != 'all':
        parser.error('select either --gguf or --model')
    if args.repetitions < 1:
        parser.error('repetitions must be positive')
    exe, output = args.server.resolve(), args.output.resolve()
    output.parent.mkdir(parents=True, exist_ok=True)
    state = output.parent / (output.stem + '-state-' + str(time.time_ns()))
    state.mkdir()
    env = dict(os.environ)
    env['PATH'] = 'C:/Program Files/NVIDIA GPU Computing Toolkit/CUDA/v13.5/bin/x64;' + env['PATH']
    models = {'local/inkling-benchmark': 'Inkling-2-Mini-UD-IQ1_S.gguf',
              'local/qwen-benchmark': 'Qwen3.5-9B-Q5_K_M.gguf'}
    if args.model != 'all':
        models = {key: value for key, value in models.items() if args.model in key}
    if args.gguf:
        models = {'local/artifact-benchmark': str(args.gguf.resolve(strict=True))}
    report = {'schema_version': 1, 'label': args.label, 'started_utc': time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime()),
              'binary': str(exe), 'binary_sha256': digest(exe), 'models': {}, 'runs': [],
              'fixture': 'Explain how a hash table resolves collisions. Give a detailed technical explanation.',
              'measurement': 'HTTP monotonic duration; engine counters from administrative usage. Warmup excluded. OS file cache not flushed.'}
    if args.prompt_file:
        if args.prompt_file.stat().st_size > 1024 * 1024:
            parser.error('prompt fixture must be at most 1 MiB')
        report['fixture'] = args.prompt_file.read_text(encoding='utf8')
        report['fixture_sha256'] = digest(args.prompt_file)
    try:
        report['checkout_commit'] = subprocess.check_output(['git', 'rev-parse', 'HEAD'], text=True).strip()
        report['checkout_dirty'] = subprocess.check_output(['git', 'status', '--porcelain'], text=True).splitlines()
        report['gpu_before'] = subprocess.check_output(['nvidia-smi', '--query-gpu=name,driver_version,memory.total,memory.free', '--format=csv'], text=True).strip()
    except (OSError, subprocess.CalledProcessError) as error:
        report['environment_error'] = str(error)

    def save():
        output.write_text(json.dumps(report, indent=2, ensure_ascii=False), encoding='utf8')

    save()
    for model, name in models.items():
        path = (args.model_dir / name).resolve()
        report['models'][model] = {'path': str(path), 'size_bytes': path.stat().st_size, 'sha256': digest(path)}
    save()
    for context in map(int, args.contexts.split(',')):
        directory = state / str(context)
        directory.mkdir()
        admin = json.loads(subprocess.check_output([str(exe), 'keys', 'bootstrap', '--data-dir', str(directory)], env=env, text=True))['key']
        with socket.socket() as listener:
            listener.bind(('127.0.0.1', 0))
            port = listener.getsockname()[1]
        config = json.loads(subprocess.check_output([str(exe), 'config', 'show', '--data-dir', str(directory)], env=env, text=True))
        # config show is a raw configuration object in the server console contract.
        config.update({'backend': args.backend, 'port': port})
        config['network']['offline'] = True
        if context > 0:
            config['sampling']['max_completion_tokens'] = min(config['sampling']['max_completion_tokens'], context - 1)
        config['resources'].update({'n_ctx': context, 'n_gpu_layers': args.gpu_layers, 'cache_type_k': args.cache,
                                    'cache_type_v': args.cache, 'flash_attn': args.flash_attn,
                                    'n_batch': args.batch, 'n_ubatch': args.ubatch})
        if args.profile != 'manual':
            config['resources']['load_profile'] = args.profile
        config['limits']['request_timeout_seconds'] = 240
        config['models'] = [{'id': model, 'path': item['path']} for model, item in report['models'].items()]
        (directory / 'server.json').write_text(json.dumps(config), encoding='utf8')
        base = f'http://127.0.0.1:{port}'

        def api(route, body=None):
            req = urllib.request.Request(base + route, data=None if body is None else json.dumps(body).encode(),
                                         headers={'Authorization': 'Bearer ' + admin, 'Content-Type': 'application/json'})
            with urllib.request.urlopen(req, timeout=260) as response:
                return json.load(response)

        with (state / f'{context}.server.log').open('w', encoding='utf8') as log:
            child = subprocess.Popen([str(exe), 'serve', '--data-dir', str(directory)], env=env, stdout=log, stderr=log,
                                     creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
            try:
                for _ in range(1200):
                    if child.poll() is not None:
                        raise RuntimeError(f'Server startup failed: {child.returncode}')
                    try:
                        api('/v1/models')
                        break
                    except OSError:
                        time.sleep(.1)
                else:
                    raise TimeoutError('Server startup timeout')
                report.setdefault('hardware', {})[str(context)] = api('/api/v1/system/resources')
                report.setdefault('model_metadata', {})[str(context)] = api('/api/v1/models')
                for manifest in report['model_metadata'][str(context)]['data']:
                    artifact = report['models'].get(manifest['id'])
                    if artifact is not None:
                        artifact.update({'manifest_sha256': manifest['sha256'],
                                         'hash_kind': manifest['hash_kind'],
                                         'total_size_bytes': manifest['total_size_bytes'],
                                         'files': manifest['files']})
                for model in models:
                    for repetition in range(-1, args.repetitions):
                        body = {'model': model, 'messages': [{'role': 'user', 'content': report['fixture']}],
                                'seed': 1234, 'temperature': .2, 'top_p': .9, 'top_k': 40, 'min_p': .05,
                                'repeat_penalty': 1.1, 'max_tokens': args.max_tokens}
                        body.update(json.loads(args.extra_body))
                        row = {'model': model, 'context': context, 'warmup': repetition == -1, 'repetition': repetition,
                               'requested_resources': config['resources'], 'request': body}
                        began = time.perf_counter()
                        try:
                            result = api('/v1/chat/completions', body)
                            row['http_ms'] = (time.perf_counter() - began) * 1000
                            row.update({'status': 'PASS', 'response': result})
                            choice = result['choices'][0]
                            row['termination'] = choice['finish_reason']
                            row['visible_content'] = bool((choice['message'].get('content') or '').strip())
                            row['quality_status'] = 'NOT_EVALUATED'
                            row['engine_metrics'] = next(item['metrics'] for item in api('/api/v1/usage?limit=1000')['data'] if item['request_id'] == result['id'])
                            row['runtime'] = api('/api/v1/system/status')
                        except Exception as error:
                            row.update({'status': 'FAIL', 'error': str(error)})
                            if isinstance(error, urllib.error.HTTPError):
                                row['error_body'] = error.read().decode('utf8', errors='replace')
                            row['http_ms'] = (time.perf_counter() - began) * 1000
                            try:
                                row['runtime_after_failure'] = api('/api/v1/system/status')
                                manifest = next(item for item in report['model_metadata'][str(context)]['data']
                                                if item['id'] == model)
                                row['plan_after_failure'] = api('/api/v1/models/' + manifest['admin_id'] + '/plan')
                            except Exception as observation_error:
                                row['observation_error'] = str(observation_error)
                        row.setdefault('http_ms', (time.perf_counter() - began) * 1000)
                        report['runs'].append(row)
                        save()
                        print(model, context, repetition, row['status'], flush=True)
            except Exception as error:
                report.setdefault('failures', []).append({'context': context, 'error': str(error)})
                save()
            finally:
                try:
                    api('/api/v1/system/stop', {})
                    child.wait(timeout=20)
                except Exception:
                    child.terminate()
                    child.wait(timeout=20)
    report['summary'] = []
    for model in models:
        for context in map(int, args.contexts.split(',')):
            rows = [r for r in report['runs'] if r['model'] == model and r['context'] == context and not r['warmup']]
            rates = [r['engine_metrics']['decode_tokens_per_second'] for r in rows if r['status'] == 'PASS']
            report['summary'].append({'model': model, 'context': context, 'attempts': len(rows), 'successful': len(rates),
                                      'decode_tps_median': statistics.median(rates) if rates else None,
                                      'decode_tps_range': [min(rates), max(rates)] if rates else None})
    save()
    print(json.dumps(report['summary']))
    return int(bool(report.get('failures')) or any(r['status'] != 'PASS' for r in report['runs']))


if __name__ == '__main__':
    raise SystemExit(main())
