"""Opt-in integration: official OpenAI SDK against a loopback Alfred Server."""
from client_placement import configure_fixture
from model_paths import existing_models_dir
import json
import os
import secrets
import socket
import subprocess
import sys
import time
import tempfile
import urllib.error
import urllib.request
from pathlib import Path
from openai import OpenAI, APIStatusError
import openai

backend = Path(sys.argv[1]).resolve()
models_dir = existing_models_dir()
evidence = Path(sys.argv[2]).resolve()
data_dir = tempfile.mkdtemp(prefix='alfred-sdk-contract-')
env = dict(os.environ)
env['PATH'] = 'C:/Program Files/NVIDIA GPU Computing Toolkit/CUDA/v13.5/bin/x64;' + env['PATH']
token = json.loads(subprocess.check_output([str(backend), 'keys', 'bootstrap', '--data-dir', data_dir], text=True, env=env))['key']
with socket.socket() as listener:
    listener.bind(('127.0.0.1', 0))
    port = listener.getsockname()[1]
base = f'http://127.0.0.1:{port}'
names = {'local/inkling-2-mini-ud-iq1-s': 'Inkling-2-Mini-UD-IQ1_S.gguf',
         'local/qwen3.5-9b-q5-k-m': 'Qwen3.5-9B-Q5_K_M.gguf'}
args = [str(backend), 'serve', '--data-dir', data_dir, '--port', str(port), '--backend', 'cuda']
for model_id, name in names.items():
    args.extend(['--model', model_id + '=' + str(models_dir / name)])
report = {'sdk_version': openai.__version__, 'cases': [], 'started_utc': time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime())}
configure_fixture(backend, data_dir, env, report)
evidence.parent.mkdir(parents=True, exist_ok=True)
log = open(str(evidence) + '.server.log', 'w', encoding='utf8')
child = subprocess.Popen(args, env=env, stdout=log, stderr=log, creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))

def record(name, work):
    started = time.perf_counter()
    try:
        detail = work()
        report['cases'].append({'case': name, 'status': 'PASS', 'detail': detail, 'elapsed_ms': (time.perf_counter()-started)*1000})
    except Exception as error:
        report['cases'].append({'case': name, 'status': 'FAIL', 'error': str(error), 'elapsed_ms': (time.perf_counter()-started)*1000})
    evidence.write_text(json.dumps(report, indent=2, ensure_ascii=False), encoding='utf8')

def expect_http(call, status):
    try:
        call()
    except APIStatusError as error:
        assert error.status_code == status, (error.status_code, error.message)
        assert isinstance(error.body, dict)
        return {'status': status, 'code': error.code}
    raise AssertionError(f'Expected HTTP {status}')

try:
    for _ in range(120):
        if child.poll() is not None:
            raise RuntimeError(f'Server exited: {child.returncode}')
        try:
            with urllib.request.urlopen(base + '/health', timeout=1) as response:
                assert response.status == 200
                break
        except (OSError, urllib.error.URLError):
            time.sleep(.25)
    else:
        raise RuntimeError('Readiness timeout')
    client = OpenAI(base_url=base+'/v1', api_key=token, timeout=180, max_retries=0)
    record('unauthorized', lambda: expect_http(lambda: OpenAI(base_url=base+'/v1', api_key='invalid', max_retries=0).models.list(), 401))
    def listing():
        found = [m.id for m in client.models.list()]
        assert set(found) == set(names)
        for model_id in found:
            assert client.models.retrieve(model_id).id == model_id
        return found
    record('models-with-slashes', listing)
    for model_id in names:
        def completion(model_id=model_id):
            result = client.chat.completions.create(model=model_id, messages=[{'role': 'user', 'content': 'Reply with one word: ready.'}], seed=0, temperature=0, max_completion_tokens=256)
            assert result.object == 'chat.completion' and result.model == model_id
            assert result.choices[0].finish_reason == 'stop'
            assert result.choices[0].message.role == 'assistant' and result.choices[0].message.content
            assert result.usage.prompt_tokens > 0 and result.usage.completion_tokens > 0
            return result.model_dump()
        record(model_id + '-json', completion)
        def streaming(model_id=model_id):
            chunks = list(client.chat.completions.create(model=model_id, messages=[{'role': 'system', 'content': 'Responde en español.'}, {'role': 'user', 'content': 'Saluda en una frase corta.'}], seed=0, temperature=0, max_completion_tokens=256, stream=True, stream_options={'include_usage': True}))
            assert chunks and chunks[0].choices[0].delta.role == 'assistant'
            assert chunks[-1].usage and chunks[-1].choices == []
            terminal = [c for c in chunks if c.choices and c.choices[0].finish_reason]
            assert len(terminal) == 1 and terminal[0].choices[0].finish_reason == 'stop'
            content = ''.join(c.choices[0].delta.content or '' for c in chunks if c.choices)
            assert content
            return {'content': content, 'usage': chunks[-1].usage.model_dump(), 'chunks': len(chunks)}
        record(model_id + '-sse-utf8', streaming)
        def tools(model_id=model_id):
            definitions = [{'type':'function','function':{'name':'local_clock','description':'Read the current time from the client.', 'parameters':{'type':'object','properties':{},'additionalProperties':False}}}]
            messages = [{'role':'user','content':'Call local_clock to read the current time.'}]
            chunks = list(client.chat.completions.create(model=model_id,messages=messages,tools=definitions,tool_choice='required',temperature=0,seed=0,max_completion_tokens=512,stream=True))
            calls = [call for c in chunks if c.choices for call in (c.choices[0].delta.tool_calls or [])]
            assert len(calls) == 1 and calls[0].index == 0 and calls[0].id
            assert calls[0].function.name == 'local_clock' and json.loads(calls[0].function.arguments) == {}
            assert chunks[-1].choices[0].finish_reason == 'tool_calls'
            messages.extend([{'role':'assistant','content':None,'tool_calls':[{'id':calls[0].id,'type':'function','function':{'name':'local_clock','arguments':'{}'}}]}, {'role':'tool','tool_call_id':calls[0].id,'content':'14:00'}])
            result=client.chat.completions.create(model=model_id,messages=messages,tools=definitions,tool_choice='none',temperature=0,seed=0,max_completion_tokens=512)
            assert result.choices[0].finish_reason=='stop' and not result.choices[0].message.tool_calls
            assert '14:00' in result.choices[0].message.content
            return {'call_name': calls[0].function.name, 'continuation':result.choices[0].message.content}
        record(model_id + '-tools-stream-continuation', tools)
    model_id = next(reversed(names))
    record('unknown-model', lambda: expect_http(lambda: client.chat.completions.create(model='local/missing', messages=[{'role':'user','content':'hello'}]), 404))
    record('unsupported-parameter', lambda: expect_http(lambda: client.chat.completions.create(model=model_id, messages=[{'role':'user','content':'hello'}], response_format={'type':'unsupported'}), 400))
    record('context-overflow', lambda: expect_http(lambda: client.chat.completions.create(model=model_id, messages=[{'role':'user','content':'word '*12000}], max_completion_tokens=256), 400))
    record('max-tokens-alias-conflict', lambda: expect_http(lambda: client.chat.completions.create(model=model_id, messages=[{'role':'user','content':'hello'}], max_completion_tokens=1, max_tokens=1), 400))
    def disconnect():
        stream=client.chat.completions.create(model=model_id,messages=[{'role':'user','content':'Write a very long story.'}],max_completion_tokens=1024,stream=True)
        next(iter(stream))
        stream.close()
        started=time.perf_counter()
        result=client.chat.completions.create(model=model_id,messages=[{'role':'user','content':'Say ready.'}],max_completion_tokens=32,temperature=0)
        assert result.choices[0].finish_reason in ('stop','length')
        assert time.perf_counter()-started<15
        return {'next_request_seconds':time.perf_counter()-started}
    record('disconnect-releases-engine',disconnect)
finally:
    child.terminate()
    child.wait(timeout=15)
    log.close()
    evidence.write_text(json.dumps(report, indent=2, ensure_ascii=False), encoding='utf8')
print(json.dumps({'pass': sum(c['status']=='PASS' for c in report['cases']), 'fail': sum(c['status']=='FAIL' for c in report['cases'])}))
sys.exit(1 if any(c['status']=='FAIL' for c in report['cases']) else 0)
