"""Test actual template grammar application with an isolated inference server."""
import argparse, json, subprocess, tempfile
from pathlib import Path
from advanced_inference_validation import Experiment, sha256

p = argparse.ArgumentParser()
p.add_argument('server', type=Path)
p.add_argument('gguf', type=Path)
p.add_argument('output', type=Path)
p.add_argument('--backend',default='cuda')
p.add_argument('--desktop',type=Path)
p.add_argument('--cli',type=Path)
args = p.parse_args()
args.server, args.gguf = args.server.resolve(), args.gguf.resolve()
if args.output.exists():
    raise FileExistsError(args.output)
args.profile, args.thinking, args.reasoning_effort = 'auto','off',None
args.gpu_layers, args.flash_attn = -1,-1
args.batch, args.ubatch, args.threads, args.threads_batch = 512,256,0,0
args.timeout,args.max_tokens,args.cache_k,args.cache_v = 600,512,'f16','f16'
report = dict(binary=sha256(args.server),model=args.gguf.name,tests={})
with tempfile.TemporaryDirectory() as tmp:
    s = Experiment(args,Path(tmp)/'state','schema')
    try:
        from time import perf_counter
        first = s.start(0,plan_only=True)
        times = []
        for _ in range(3):
            t = perf_counter()
            result = s.api(s.route+'/plan')
            times.append(dict(ms=(perf_counter()-t)*1000,cache=result.get('estimate_cache')))
        report['timings'] = dict(initial=first.get('planning_metrics'),repeats=times)
        route = '/v1/chat/completions'
        shape = {'type':'object','properties':{'name':{'type':'string','enum':['Alfred']},
                 'values':{'type':'array','items':{'type':'integer'}}},
                 'required':['name','values'],'additionalProperties':False}
        strict = dict(type='json_schema',json_schema=dict(name='demo',strict=True,schema=shape))
        test = dict(model=s.model_id, messages=[dict(role='user',content='Return JSON only: {"name":"Alfred","values":[1,2]}')],
                    temperature=0, seed=1234, max_tokens=512)
        for name, spec in [('object',dict(type='json_object')),('strict',strict)]:
            try:
                response = s.api(route,dict(test,response_format=spec))
                choice = response['choices'][0]
                value = json.loads(choice['message']['content'])
                assert value=={'name':'Alfred','values':[1,2]} and choice['finish_reason']=='stop'
                report['tests'][name] = 'PASS'
            except Exception as exc:
                report['tests'][name] = s.redact(str(exc))[:260]
        for name,extra in [('stream',dict(stream=True)),('stop',dict(stop='x')),
                           ('reference',dict(response_format=dict(type='json_schema',json_schema=dict(
                               name='x',strict=True,schema={'type':'object','$ref':'https://example.invalid/test'}))))]:
            response = s.api(route,{**test,'response_format':strict,**extra},expected=400)
            assert response['error']['param'].startswith('response_format')
            report['tests'][name+'_rejected']='PASS'
        model = s.api('/v1/models')['data'][0]
        assert model['context_length']==model['alfred']['context']['effective']>0
        report['live_context'] = model['alfred']['context']
        # Pass the temporary credential via stdin, never argv.
        curl = subprocess.run(['curl.exe','-fsS','--noproxy','*','--header','@-','--header',
            'Content-Type: application/json','--data-binary',json.dumps(test),s.base+route],
            input=('Authorization: Bearer '+s.admin+'\n').encode(),capture_output=True,timeout=120,check=True)
        assert json.loads(curl.stdout)['choices'][0]['message']['content']
        report['tests']['curl']='PASS'
        from openai import OpenAI
        with OpenAI(base_url=s.base+'/v1',api_key=s.admin,max_retries=0) as sdk:
            response = sdk.chat.completions.create(**test,response_format=strict)
            assert json.loads(response.choices[0].message.content)=={'name':'Alfred','values':[1,2]}
            report['tests']['sdk']='PASS'
        if args.desktop or args.cli:
            limited = s.key('integration')['key']
            env = {k:v for k,v in s.env.items() if not k.startswith('ALFRED_')}
            env.update(ALFRED_TEST_URL=s.base+'/v1',ALFRED_TEST_MODEL=s.model_id,
                       ALFRED_TEST_DESKTOP_KEY=limited,ALFRED_DESKTOP_DATA_DIR=str(Path(tmp)/'desktop'),
                       ALFRED_CLI_STATE_DIR=str(Path(tmp)/'cli'), ALFRED_DATA_DIR=str(Path(tmp)/'data'),
                       ALFRED_BASE_URL=s.base+'/v1',ALFRED_MODEL=s.model_id,ALFRED_API_KEY=limited)
            if args.cli:
                result=subprocess.run(['node',args.cli.resolve(),'models'],env=env,cwd=tmp,
                    capture_output=True,timeout=45)
                assert result.returncode==0 and s.model_id.encode() in result.stdout
                report['tests']['cli_models']='PASS'
            if args.desktop:
                result=subprocess.run(['dotnet',args.desktop.resolve(),'live'],env=env,cwd=tmp,
                    capture_output=True,timeout=300)
                cases=json.loads(result.stdout)['cases']
                for case in cases:
                    report['tests']['desktop_'+case['test']]=case['status']
                assert result.returncode==0
    finally:
        s.stop()
        args.output.write_text(json.dumps(report,indent=2)+'\n')
print(report['tests'])
assert all(v=='PASS' for v in report['tests'].values())
