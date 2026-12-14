"""Probe seven local GGUFs with the official SDK and a temporary offline server."""
import json
import os
import socket
import subprocess
import sys
import tempfile
import time
from pathlib import Path
from openai import OpenAI, APIStatusError, __version__
from advanced_inference_validation import sha256

import argparse

parser = argparse.ArgumentParser(description=__doc__)
for arg in ('binary', 'models', 'output'):
    parser.add_argument(arg, type=Path)
parser.add_argument('--llama-only', action='store_true')
args = parser.parse_args()
binary, models, output = args.binary.resolve(), args.models.resolve(), args.output.resolve()
if not __debug__:
    raise RuntimeError('Assertions must be enabled')
if output.exists():
    raise FileExistsError(output)
env = {k:v for k,v in os.environ.items() if not k.startswith('ALFRED_')}
env['PATH'] = 'C:/Program Files/NVIDIA GPU Computing Toolkit/CUDA/v13.5/bin/x64;' + env['PATH']
report = dict(binary=sha256(binary),sdk=__version__,cases={})
with tempfile.TemporaryDirectory() as temp:
    root = Path(temp)
    def run(*args):
        return json.loads(subprocess.check_output([binary,*args,'--data-dir',root],env=env,timeout=60))
    key = run('keys','bootstrap')['key']
    config = run('config','show')
    with socket.socket() as sock:
        sock.bind(('127.0.0.1',0))
        port = sock.getsockname()[1]
    config.update(port=port,backend='cuda')
    config['network']['offline']=True
    config['limits']['request_timeout_seconds']=600
    for prefix in ['Llama','Mistral','Inkling','Qwen3.5','Qwen4*00001','gpt-oss','gemma']:
        if args.llama_only and prefix != 'Llama':
            continue
        path, = models.rglob(prefix+'*.gguf')
        config['models'].append(dict(id='local/'+prefix.split('*')[0].lower(),path=str(path)))
    (root/'server.json').write_text(json.dumps(config))
    process = subprocess.Popen([binary,'serve','--data-dir',root],env=env,
        stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    try:
        with OpenAI(api_key=key,base_url=f'http://127.0.0.1:{port}/v1',max_retries=0,timeout=600) as client:
            for _ in range(1500):
                if process.poll() is not None:
                    raise RuntimeError('Server stopped')
                try:
                    catalog = list(client.models.list())
                    break
                except Exception:
                    time.sleep(.25)
            else:
                raise TimeoutError('Model inventory')
            assert len(catalog)==len(config["models"])
            for model in catalog:
                name = model.id
                cases = {}
                report['cases'][name]=cases
                def chat(messages,**kwargs):
                    return client.chat.completions.create(model=name,messages=messages,temperature=0,
                        seed=1234,max_completion_tokens=512,**kwargs)
                def probe(label,operation):
                    try:
                        cases[label] = operation()
                    except APIStatusError as e:
                        cases[label] = dict(status='REJECTED',http=e.status_code,code=e.code)
                    except AssertionError as e:
                        cases[label] = dict(status='FAIL',error='AssertionError',check=str(e) or label)
                    except Exception as e:
                        cases[label] = dict(status='FAIL',error=type(e).__name__)
                    print(name,label,cases[label]['status'],flush=True)
                    output.write_text(json.dumps(report,indent=2)+'\n')
                def stream():
                    pieces = list(chat([dict(role='user',content='Reply with the word ready.')],
                                       stream=True,stream_options=dict(include_usage=True)))
                    text=''.join(c.choices[0].delta.content or '' for c in pieces if c.choices)
                    assert 'ready' in text.lower() and pieces[-1].usage and not pieces[-1].choices
                    return dict(status='PASS',tokens=pieces[-1].usage.completion_tokens)
                probe('stream',stream)
                meta = client.models.retrieve(name).model_dump()['alfred']
                caps = meta.get('capabilities') or {}
                cases['reported']={k:caps.get(k) for k in ('architecture','prompt_format','tool_calls',
                    'reasoning','reasoning_effort_levels','default_reasoning_effort','eos_token','eot_token')}
                cases['context']=meta['context']
                def reasoning(options):
                    result=chat([dict(role='user',content='Compute 17 + 26. Reply with only the number.')],
                                extra_body=options)
                    choice=result.choices[0]
                    return dict(status='PASS' if choice.finish_reason=='stop' and
                                (choice.message.content or '').strip()=='43' else 'FAIL',
                                finish=choice.finish_reason,completion_tokens=result.usage.completion_tokens)
                controls=caps.get('controls',{})
                if controls.get('enable_thinking',{}).get('supported'):
                    for enabled in (False,True):
                        probe('thinking_'+str(enabled),lambda:reasoning(dict(enable_thinking=enabled)))
                levels = caps.get('reasoning_effort_levels') or []
                if controls.get('reasoning_effort',{}).get('supported'):
                    for level in levels:
                        if isinstance(level,str) and level not in ('none','off'):
                            probe('effort_'+level,lambda:reasoning(dict(reasoning_effort=level)))
                def formatted(strict):
                    spec=dict(type='json_object')
                    if strict:
                        spec=dict(type='json_schema', json_schema=dict(name='demo',strict=True,
                            schema=dict(type='object',properties=dict(value=dict(type='integer')),
                                        required=['value'],additionalProperties=False)))
                    result=chat([dict(role='user',content='Return only this JSON object: {"value": 43}')],response_format=spec)
                    choice=result.choices[0]
                    assert choice.finish_reason=='stop' and json.loads(choice.message.content)=={'value':43}
                    return dict(status='PASS',tokens=result.usage.completion_tokens)
                for mode in ('json_object','json_schema'):
                    probe(mode,lambda:formatted(mode=='json_schema'))
                def tool():
                    definition=dict(type='function',function=dict(name='local_clock',description='Read the client clock',
                        parameters=dict(type='object',properties={},additionalProperties=False)))
                    messages=[dict(role='user',content='Call local_clock and tell me the time in HH:MM.')]
                    first=chat(messages,tools=[definition],tool_choice='required').choices[0]
                    call, = first.message.tool_calls
                    assert first.finish_reason=='tool_calls' and call.id and call.function.name=='local_clock', 'call metadata'
                    assert json.loads(call.function.arguments)=={}, 'arguments'
                    messages.extend([dict(role='assistant',content=None,tool_calls=[call.model_dump()]),
                                     dict(role='tool',tool_call_id=call.id,content='14:00')])
                    final=chat(messages,tools=[definition],tool_choice='none').choices[0]
                    assert final.finish_reason=='stop' and '14:00' in (final.message.content or ''), 'follow-up'
                    return dict(status='PASS')
                probe('tool_and_followup',tool)
                def unicode_example():
                    shape = dict(type='object', properties=dict(label=dict(type='string'),
                        stats=dict(type='object',properties=dict(enabled=dict(type='boolean'),
                        count=dict(type='integer')),required=['count','enabled'],additionalProperties=False)),
                        required=['label','stats'],additionalProperties=False)
                    expected = dict(label='España "ñ"',stats=dict(enabled=True,count=2))
                    result = chat([dict(role='user',content='Return this JSON exactly: '+json.dumps(expected,ensure_ascii=False))],
                        response_format=dict(type='json_schema',json_schema=dict(name='item',strict=True,schema=shape)))
                    choice = result.choices[0]
                    assert choice.finish_reason=='stop', 'finish'
                    actual=json.loads(choice.message.content)
                    if actual != expected:
                        return dict(status='FAIL',label_matches=actual.get('label')==expected['label'],
                                    stats_match=actual.get('stats')==expected['stats'])
                    return dict(status='PASS')
                probe('nested_unicode',unicode_example)
    finally:
        if process.poll() is None:
            process.terminate()
        process.wait(timeout=30)
