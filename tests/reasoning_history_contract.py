"""Offline synthetic multi-turn API contract; never executes model tool calls or saves reasoning."""
import argparse
import json
import subprocess
import tempfile
from pathlib import Path
from advanced_inference_validation import Experiment, sha256

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('server', type=Path)
p.add_argument('gguf', type=Path)
p.add_argument('output', type=Path)
p.add_argument('--baseline', action='store_true')
p.add_argument('--backend', default='cuda', choices=['cpu', 'cuda'])
a = p.parse_args()
if a.output.exists():
    raise FileExistsError(a.output)
a.server, a.gguf = a.server.resolve(strict=True), a.gguf.resolve(strict=True)
a.profile, a.gpu_layers, a.flash_attn = 'auto', -1 if a.backend == 'cuda' else 0, -1
a.batch, a.ubatch, a.threads, a.threads_batch = 512, 256, 0, 0
a.timeout, a.max_tokens, a.thinking, a.reasoning_effort = 300, 1024, 'on', None
a.cache_k = a.cache_v = 'f16'
report = dict(binary=sha256(a.server), weights=sha256(a.gguf), model=a.gguf.name,
              commit=subprocess.check_output(['git', 'rev-parse', 'HEAD'], text=True).strip(), cases={})
with tempfile.TemporaryDirectory() as root:
    s = Experiment(a, Path(root)/'server', 'history')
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
            report['capabilities'] = info['capabilities']
            report['plan'] = s.plan
            messages = [dict(role='user', content='What is 25 + 18? Reply only with the number.')]
            first = s.api('/v1/chat/completions', s.body('', messages=messages))
            msg = first['choices'][0]['message']
            messages += [msg, dict(role='user', content='Add ten to that result. Reply only with the number.')]
            second = s.api('/v1/chat/completions', s.body('', messages=messages))
            report['cases']['reasoning_followup'] = dict(reasoning_present=bool(msg.get('reasoning_content')),
                finish=second['choices'][0]['finish_reason'], exact=(second['choices'][0]['message'].get('content') or '').strip() == '53',
                usage=second['usage'], timings=second.get('timings'))
            for reasoning in (None, '', 'Synthetic prior reasoning'):
                history = [dict(role='assistant', content='43', reasoning_content=reasoning),
                           dict(role='user', content='Reply only 53.')]
                counted = s.api('/api/v1/tokenize', s.body('', messages=history))
                report['cases']['count_'+str(type(reasoning).__name__)+'_'+str(len(reasoning or ''))] = counted
            if info['capabilities'].get('tool_calls'):
                definition = dict(type='function', function=dict(name='synthetic_clock', description='Return a synthetic time',
                    parameters=dict(type='object', properties={}, additionalProperties=False)))
                messages = [dict(role='user', content='Call synthetic_clock once, then report the time returned.')]
                response = s.api('/v1/chat/completions', s.body('', messages=messages, tools=[definition], tool_choice='required'))
                choice = response['choices'][0]
                message = choice['message']
                calls = message.get('tool_calls', [])
                assert choice['finish_reason'] == 'tool_calls' and calls
                assert len({c['id'] for c in calls}) == len(calls)
                for c in calls:
                    assert c['function']['name'] == 'synthetic_clock' and isinstance(json.loads(c['function']['arguments']), dict)
                messages.append(message)
                messages += [dict(role='tool', tool_call_id=c['id'], content='14:00') for c in calls]
                final = s.api('/v1/chat/completions', s.body('', messages=messages, tools=[definition], tool_choice='none'))
                msg = final['choices'][0]['message']
                report['cases']['tool_followup'] = dict(calls=len(calls), reasoning_present=bool(message.get('reasoning_content')),
                    finish=final['choices'][0]['finish_reason'], time_present='14:00' in (msg.get('content') or ''), usage=final['usage'])
                messages += [msg, dict(role='user', content='Repeat only the time you just received.')]
                third = s.api('/v1/chat/completions', s.body('', messages=messages, tools=[definition], tool_choice='none'))
                report['cases']['third_turn'] = dict(finish=third['choices'][0]['finish_reason'],
                    time_present='14:00' in (third['choices'][0]['message'].get('content') or ''), usage=third['usage'])
            bad = s.api('/v1/chat/completions', s.body('', messages=[dict(role='user', content='PRIVATE_SENTINEL',
                reasoning_content='PRIVATE_SENTINEL')]), expected=400)
            assert bad['error']['param'] == 'messages.reasoning_content'
            s.log.flush()
            logs = (s.state/'server.log').read_text(errors='replace')
            assert 'PRIVATE_SENTINEL' not in logs
            report['diagnostic'] = [json.loads(line[line.index('{'):]) for line in logs.splitlines()
                                    if '"event":"request_rejected"' in line]
            assert report['diagnostic']
    except Exception as exc:
        report['error'] = s.redact(str(exc))[:500]
    finally:
        s.stop()
        a.output.write_text(json.dumps(report, indent=2)+'\n')
print(json.dumps(dict(output=str(a.output), cases=report['cases'], error=report.get('error'))))
if report.get('error'):
    raise SystemExit(1)
