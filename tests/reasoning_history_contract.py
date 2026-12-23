"""Offline synthetic multi-turn API contract; never executes model tool calls or saves reasoning."""
import argparse
import json
import subprocess
import tempfile
import urllib.request
from pathlib import Path
from advanced_inference_validation import Experiment, sha256, atomic_write_evidence

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('server', type=Path)
p.add_argument('gguf', type=Path)
p.add_argument('output', type=Path)
p.add_argument('--baseline', action='store_true')
p.add_argument('--backend', default='cuda', choices=['cpu', 'cuda'])
p.add_argument('--sse', action='store_true', help='Assemble real SSE reasoning and tool deltas before replaying history')
p.add_argument('--reasoning-effort', help='Explicit model-native effort for the entire multi-turn cycle')
p.add_argument('--history-alias',choices=['canonical','alias','both'],default='canonical',help='Replay native assistant reasoning through an explicit carrier contract')
p.add_argument('--require-reasoning-history',action='store_true',help='Require a nonempty native reasoning carrier before replaying history')
a = p.parse_args()
if a.output.exists():
    raise FileExistsError(a.output)
a.server, a.gguf = a.server.resolve(strict=True), a.gguf.resolve(strict=True)
a.profile, a.gpu_layers, a.flash_attn = 'auto', -1 if a.backend == 'cuda' else 0, -1
a.batch, a.ubatch, a.threads, a.threads_batch = 512, 256, 0, 0
a.timeout, a.max_tokens, a.thinking = 300, 1024, 'on'
a.cache_k = a.cache_v = 'f16'
report = dict(binary=sha256(a.server), weights=sha256(a.gguf), model=a.gguf.name,
              harness_source_head=subprocess.check_output(['git', 'rev-parse', 'HEAD'], text=True).strip(),
              harness_sha256=sha256(Path(__file__)),
              transport_harness_sha256=sha256(Path(__file__).with_name('advanced_inference_validation.py')),
              streaming=a.sse,require_reasoning_history=a.require_reasoning_history,status='RUNNING',cases={})
with tempfile.TemporaryDirectory() as root:
    s = Experiment(a, Path(root)/'server', 'history')
    def chat(body):
        if a.history_alias!='canonical':
            body=dict(body,messages=[dict(m) for m in body['messages']])
            for message in body['messages']:
                if message.get('role')=='assistant' and 'reasoning_content' in message:
                    message['reasoning']=message['reasoning_content']
                    if a.history_alias=='alias':message.pop('reasoning_content')
        if not a.sse:
            return s.api('/v1/chat/completions', body)
        body = dict(body, stream=True, stream_options=dict(include_usage=True))
        req = urllib.request.Request(s.base+'/v1/chat/completions', json.dumps(body).encode(),
            {'Authorization':'Bearer '+s.admin,'Content-Type':'application/json'})
        message, calls, finish, usage, done = dict(role='assistant', content=''), {}, None, None, False
        metadata = {}
        with urllib.request.urlopen(req, timeout=a.timeout) as response:
            for line in response:
                if not line.startswith(b'data: '):
                    continue
                payload = line[6:].strip()
                if payload == b'[DONE]':
                    done = True
                    continue
                event = json.loads(payload)
                assert 'error' not in event, 'SSE error'
                if 'alfred' in event:
                    metadata = event['alfred']
                if event.get('usage'):
                    usage = event['usage']
                for choice in event.get('choices', []):
                    finish = choice.get('finish_reason') or finish
                    delta = choice.get('delta', {})
                    for key in ('content','reasoning_content'):
                        if delta.get(key):
                            message[key] = message.get(key, '') + delta[key]
                    for fragment in delta.get('tool_calls', []):
                        call = calls.setdefault(fragment['index'], dict(id='',type='function',function=dict(name='',arguments='')))
                        call['id'] += fragment.get('id') or ''
                        for key in ('name','arguments'):
                            call['function'][key] += fragment.get('function',{}).get(key) or ''
        assert done and finish and usage, 'Incomplete SSE response'
        if calls:
            message['tool_calls'] = [calls[i] for i in sorted(calls)]
            if not message['content']:
                message['content'] = None
        return dict(choices=[dict(message=message,finish_reason=finish)],usage=usage,alfred=metadata)
    try:
        if a.baseline:
            s.start(4096, plan_only=True)
            s.native_options = {}
            body = s.body('Add ten', messages=[dict(role='assistant', content='43', reasoning_content='25+18=43'),
                                              dict(role='user', content='Add ten')])
            result = s.api('/v1/chat/completions', body, expected=400)
            assert result['error']['param'] == 'messages.reasoning_content'
            report['cases']['reproduction'] = result
        else:
            info = s.start(8192)
            if a.reasoning_effort is not None:
                s.native_options['reasoning_effort'] = a.reasoning_effort
            report['requested_controls'] = s.native_options
            report['history_carrier']=a.history_alias
            report['server_identity'] = s.api('/api/v1/system/status')
            report['capabilities'] = info['capabilities']
            report['plan'] = s.plan
            report['hardware_after_load'] = info['hardware']
            messages = [dict(role='user', content='What is 25 + 18? Reply only with the number.')]
            first = chat(s.body('', messages=messages))
            report['configuration'] = first.get('alfred',{}).get('configuration')
            if a.reasoning_effort is not None:
                control=(report['configuration'] or {}).get('reasoning_effort',{})
                assert control.get('effective')==a.reasoning_effort and control.get('runtime_supported') is True and control.get('verification')=='template_render_verified', 'Native effort was not verified in request configuration'
            msg = first['choices'][0]['message']
            report['cases']['initial_arithmetic']=dict(exact=(msg.get('content') or '').strip()=='43',
                finish=first['choices'][0]['finish_reason'],reasoning_present=bool(msg.get('reasoning_content')))
            if a.require_reasoning_history:
                assert msg.get('reasoning_content'), 'Native reasoning history not produced by the fixture'
            messages += [msg, dict(role='user', content='Add ten to that result. Reply only with the number.')]
            second = chat(s.body('', messages=messages))
            report['cases']['reasoning_followup'] = dict(reasoning_present=bool(msg.get('reasoning_content')),
                finish=second['choices'][0]['finish_reason'], exact=(second['choices'][0]['message'].get('content') or '').strip() == '53',
                usage=second['usage'], timings=second.get('timings'))
            for reasoning in (None, '', 'Synthetic prior reasoning'):
                history = [dict(role='assistant', content='43', reasoning_content=reasoning),
                           dict(role='user', content='Reply only 53.')]
                counted = s.api('/api/v1/tokenize', s.body('', messages=history))
                report['cases']['count_'+str(type(reasoning).__name__)+'_'+str(len(reasoning or ''))] = counted
            canonical=[dict(role='assistant',content='43',reasoning_content='Public reasoning'),dict(role='user',content='Reply only 53.')]
            alias=[dict(m) for m in canonical];alias[0]['reasoning']=alias[0].pop('reasoning_content')
            both=[dict(m) for m in canonical];both[0]['reasoning']=both[0]['reasoning_content']
            counts=[s.api('/api/v1/tokenize',s.body('',messages=history))['prompt_tokens'] for history in [canonical,alias,both]]
            assert len(set(counts))==1,'Alias duplicated or dropped native history'
            both[0]['reasoning']='Different public reasoning'
            conflict=s.api('/v1/chat/completions',s.body('',messages=both),expected=400)
            assert conflict['error']['param']=='messages.reasoning'
            unknown=s.api('/v1/chat/completions',s.body('',messages=[dict(role='assistant',content='43',reasoning_details=[])]),expected=400)
            assert unknown['error']['param']=='messages.reasoning_details'
            report['cases']['alias_normalization']=dict(equal_native_counts=counts,conflict_rejected=True,unknown_rejected=True)
            if info['capabilities'].get('tool_calls'):
                definition = dict(type='function', function=dict(name='synthetic_clock', description='Return a synthetic time',
                    parameters=dict(type='object', properties={}, additionalProperties=False)))
                messages = [dict(role='user', content='Call synthetic_clock once, then report the time returned.')]
                response = chat(s.body('', messages=messages, tools=[definition], tool_choice='required'))
                choice = response['choices'][0]
                message = choice['message']
                calls = message.get('tool_calls', [])
                assert choice['finish_reason'] == 'tool_calls' and calls
                assert len(calls)==1, 'Fixture requires exactly one synthetic tool call'
                assert len({c['id'] for c in calls}) == len(calls)
                for c in calls:
                    assert c['function']['name'] == 'synthetic_clock' and json.loads(c['function']['arguments']) == {}
                messages.append(message)
                messages += [dict(role='tool', tool_call_id=c['id'], content='14:00') for c in calls]
                final = chat(s.body('', messages=messages, tools=[definition], tool_choice='none'))
                msg = final['choices'][0]['message']
                report['cases']['tool_followup'] = dict(calls=len(calls), reasoning_present=bool(message.get('reasoning_content')),
                    finish=final['choices'][0]['finish_reason'], time_present='14:00' in (msg.get('content') or ''), usage=final['usage'])
                messages += [msg, dict(role='user', content='Repeat only the time you just received.')]
                third = chat(s.body('', messages=messages, tools=[definition], tool_choice='none'))
                report['cases']['third_turn'] = dict(finish=third['choices'][0]['finish_reason'],
                    time_present='14:00' in (third['choices'][0]['message'].get('content') or ''),
                    exact=(third['choices'][0]['message'].get('content') or '').strip()=='14:00',usage=third['usage'])
            schema=dict(type='object',properties=dict(answer=dict(type='integer')),required=['answer'],additionalProperties=False)
            # Strict structured output is a non-streaming Server contract. The
            # history/tool cycle above still exercises SSE when requested.
            structured=s.api('/v1/chat/completions',s.body('What is 25 + 18? Return JSON with answer as an integer.',
                response_format=dict(type='json_schema',json_schema=dict(name='public_arithmetic',strict=True,schema=schema))))
            report['cases']['json_schema']=dict(streaming=False,exact=json.loads(structured['choices'][0]['message'].get('content') or '')==dict(answer=43),
                finish=structured['choices'][0]['finish_reason'],usage=structured['usage'])
            bad = s.api('/v1/chat/completions', s.body('', messages=[dict(role='user', content='PRIVATE_SENTINEL',
                reasoning_content='PRIVATE_SENTINEL')]), expected=400)
            assert bad['error']['param'] == 'messages.reasoning_content'
            s.api('/v1/chat/completions', s.body('PRIVATE_SENTINEL', PRIVATE_FIELD_SENTINEL=True), expected=400)
            s.log.flush()
            logs = (s.state/'server.log').read_text(errors='replace')
            assert 'PRIVATE_SENTINEL' not in logs and 'PRIVATE_FIELD_SENTINEL' not in logs
            assert all(secret not in logs for secret in s.secrets)
            report['diagnostic'] = [json.loads(line[line.index('{'):]) for line in logs.splitlines()
                                    if '"event":"request_rejected"' in line]
            assert report['diagnostic']
            s.api(s.route+'/unload', {})
            after = s.api('/api/v1/system/resources')
            loaded_gpu = info['hardware'].get('gpu',{})
            unloaded_gpu = after.get('gpu',{})
            report['memory_refresh'] = dict(loaded_free_mib=loaded_gpu.get('vram_free_mb'),
                unloaded_free_mib=unloaded_gpu.get('vram_free_mb'), backend=a.backend)
            if a.backend == 'cuda' and loaded_gpu.get('vram_known') and unloaded_gpu.get('vram_known'):
                assert unloaded_gpu['vram_free_mb'] > loaded_gpu['vram_free_mb'] + 128, 'VRAM snapshot did not refresh after unload'
    except Exception as exc:
        report['error'] = s.redact(str(exc))[:500]
        report['error_type']=type(exc).__name__
    finally:
        s.stop()
        atomic_write_evidence(a.output,report)
failed = 'error' in report or any(case.get('exact') is False or case.get('time_present') is False
                                        for case in report['cases'].values())
if not a.baseline:
    required=['initial_arithmetic','reasoning_followup','json_schema']
    if report.get('capabilities',{}).get('tool_calls'):required+=['tool_followup','third_turn']
    failed |= any(report['cases'].get(name,{}).get('finish')!='stop' for name in required)
report['status']='FAIL' if failed else 'PASS'
atomic_write_evidence(a.output,report)
print(json.dumps(dict(output=str(a.output), status='FAIL' if failed else 'PASS', error=report.get('error'))))
if failed:
    raise SystemExit(1)
