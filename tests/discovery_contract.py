"""Exercise real plugin discovery on an offline seven-model catalog."""
import urllib.error
import hashlib, json, os, socket, subprocess, sys, tarfile, tempfile, time, urllib.request
from pathlib import Path

limited = '--ceiling-16k' in sys.argv
if limited:
    sys.argv.remove('--ceiling-16k')
cycle = '--cycle' in sys.argv
if cycle:
    sys.argv.remove('--cycle')
cpu = sys.argv[-1] == "--cpu"
if cpu:
    sys.argv.pop()
server, models, plugin, output = [Path(p).resolve() for p in sys.argv[1:]]
if output.exists():
    raise FileExistsError(output)
digest = hashlib.sha256(plugin.read_bytes()).hexdigest()
if digest != '2564790ff16dba32c9905914ac0ef840d329d7cbd0d5d3a8f3eb70f3820af4d7':
    raise ValueError('Expected opencode-dynamic-custom-providers-v2 1.0.0')
with tempfile.TemporaryDirectory() as scratch:
    root = Path(scratch)
    state = root / 'server'
    state.mkdir()
    env = {k:v for k,v in os.environ.items() if not k.startswith('ALFRED_')}
    env['PATH'] = 'C:/Program Files/NVIDIA GPU Computing Toolkit/CUDA/v13.5/bin/x64;' + env['PATH']
    with tarfile.open(plugin) as archive:
        for name in ['secure.js','discover.js','model.js']:
            (root/name).write_bytes(archive.extractfile('package/dist/v2/'+name).read())
    (root/'package.json').write_text('{"type":"module"}')
    (root/'check.js').write_text("""
import {discoverAndEnrich} from './discover.js'
import {toNativeModel} from './model.js'
const probe = toNativeModel('test', {reasoning:true,variants:[{id:'high'}]})
if (probe.capabilities.reasoning || probe.variants) throw Error('plugin conversion changed')
const network = globalThis.fetch
globalThis.fetch = (url, options) => {
    if (String(url) === 'https://models.dev/api.json') return new Response('{}')
    if (String(url) !== process.env.URL + '/models') throw Error('unexpected destination')
    return network(url, options)
}
console.log(JSON.stringify(await discoverAndEnrich(process.env.URL,{apiKey:process.env.KEY})))
""")
    def command(*parts):
        return json.loads(subprocess.check_output([server,*parts,'--data-dir',state],env=env))
    key = command('keys','bootstrap')['key']
    config = command('config','show')
    with socket.socket() as sock:
        sock.bind(('127.0.0.1',0))
        port = sock.getsockname()[1]
    base = f'http://127.0.0.1:{port}'
    config.update(port=port,backend='cpu' if cpu else 'cuda')
    config['limits']['request_timeout_seconds']=600
    if cpu or limited:
        config['resources']['context_limit'] = 16384
    config['network']['offline'] = True
    for pattern in ['Llama','Mistral','Inkling','Qwen3.5','Qwen4*00001','gpt-oss','gemma']:
        model, = models.rglob(pattern+'*.gguf')
        config['models'].append(dict(id='local/'+pattern.split('*')[0].lower(),path=str(model)))
    (state/'server.json').write_text(json.dumps(config))
    def api(path, patch=None, post=False):
        req = urllib.request.Request(base+path, data=json.dumps(patch).encode() if patch else None,
            method='POST' if post else 'PATCH' if patch else 'GET', headers={'Authorization':'Bearer '+key,'Content-Type':'application/json'})
        with urllib.request.urlopen(req,timeout=620) as res:
            if not (patch and patch.get('stream')):
                return json.load(res)
            events = [line[6:].strip() for line in res if line.startswith(b'data: ')]
            assert events.pop()==b'[DONE]'
            chunks = [json.loads(e) for e in events]
            assert not chunks[-1]['choices']
            choices = [event['choices'][0] for event in chunks[:-1]]
            message = {k:''.join(c['delta'].get(k) or '' for c in choices)
                       for k in ('content','reasoning_content')}
            return dict(usage=chunks[-1]['usage'],alfred=chunks[-2]['alfred'],
                        choices=[dict(message=message,finish_reason=choices[-1]['finish_reason'])])
    report = dict(initial_ceiling=config['resources']['context_limit'],plugin_sha256=digest, binary_sha256=hashlib.sha256(server.read_bytes()).hexdigest(), states=[])
    def snapshot(label):
        start = time.perf_counter()
        rows = api('/v1/models')['data']
        ms = (time.perf_counter()-start)*1000
        admin = {r['id']:r['context'] for r in api('/api/v1/models')['data']}
        contexts = {r['alfred']['internal_id']:r['alfred']['context'] for r in rows}
        assert len(contexts)==7 and contexts==admin
        for r in rows:
            ctx = r['alfred']['context']
            assert r['context_length']==ctx['advertised']
            assert r['max_output_tokens']==ctx['max_output']
            assert ctx['input_with_recommended_output'] + ctx['recommended_output']==ctx['advertised']
            assert ctx['input_with_recommended_output'] >= ctx['advertised']//2
        report.setdefault('timeline',[]).append(dict(label=label,ms=round(ms,3),contexts=contexts))
        output.write_text(json.dumps(report,indent=2))
        return contexts

    def audit(name):
        catalog = api('/v1/models')
        row = next(r for r in catalog['data'] if r['alfred']['internal_id']==name)
        overlay = json.loads(subprocess.check_output(
            [sys.executable, Path(__file__).resolve().parents[1]/'scripts/opencode_models.py','fixture'],
            input=json.dumps(catalog).encode()))['providers']['fixture']['models'][row['id']]
        report.setdefault('overlays',{})[name]=overlay
        probes = [{}] + [dict(v['body'],max_tokens=256,stream=True,stream_options=dict(include_usage=True)) for v in overlay.get('variants',[])]
        if 'qwen4' in name:
            probes.extend(dict(max_tokens=n) for n in (512,4096,8192,8193,16384))
        for fields in probes:
            body = dict(model=row['id'],messages=[dict(role='user',content='Return only the number 43.')],
                        temperature=0,seed=42,**fields)
            result = dict(model=name,requested=fields)
            try:
                reply = api('/v1/chat/completions',body,post=True)
                trace = reply['alfred']['configuration']
                choice = reply['choices'][0]
                result.update(status=200,finish=choice['finish_reason'],tokens=reply['usage']['completion_tokens'],
                              visible_answer=(choice['message'].get('content') or '').strip()=='43',
                              separate_reasoning=bool(choice['message'].get('reasoning_content')),
                              parameters={k:{f:trace[k].get(f) for f in ['effective','source']}
                                          for k in ['max_completion_tokens','temperature','enable_thinking',
                                                    'reasoning_effort'] if isinstance(trace.get(k),dict)})
            except urllib.error.HTTPError as exc:
                result.update(status=exc.code,code=json.load(exc)['error']['code'])
            report.setdefault('synthetic',[]).append(result)

    for iteration in range(4 if cycle else 2):
        if iteration==3:
            config['resources']['context_limit']=8192
            (state/'server.json').write_text(json.dumps(config))
        proc = subprocess.Popen([server,'serve','--data-dir',state],env=env,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
        try:
            for _ in range(1800):
                if proc.poll() is not None:
                    raise RuntimeError('Isolated server exited')
                try:
                    api('/health')
                    break
                except OSError:
                    time.sleep(.2)
            rows = api('/api/v1/models')['data']
            route = '/api/v1/models/'+next(row['admin_id'] for row in rows if row['id']=='local/llama')+'/settings'
            routes = {row['id']:'/api/v1/models/'+row['admin_id'] for row in rows}
            if cycle and iteration==0:
                assert all(c['source']=='auto_floor' for c in snapshot('cold').values())
            if iteration==2:
                restored=snapshot('restart')
                for name,c in restored.items():
                    if name not in observed:
                        assert c['source']=='auto_floor'
                        continue
                    assert c['source']=='persisted_allocation' and c['effective'] is None
                    assert c['advertised']==observed[name] and c['validated_max'] is None
                continue
            if iteration==3:
                assert all(c['source']=='auto_floor' for c in snapshot('lower_limit').values())
                for path in routes.values():
                    api(path+'/settings',dict(n_batch=256))
                assert all(c['previously_allocated'] is None for c in snapshot('preferences').values())
                for path in routes.values():
                    api(path+'/settings',dict(load_profile='manual',n_ctx=8192,n_gpu_layers=0))
                assert all(c['source']=='configured' for c in snapshot('manual').values())
                for path in routes.values():
                    api(path+'/settings',dict(load_profile='auto'))
                assert all(c['source']=='auto_floor' for c in snapshot('reset').values())
                continue
            for mode in (['default','manual'] if not iteration else ['restart','auto']):
                if mode=='manual':
                    api(route,dict(load_profile='manual',n_ctx=16384,n_gpu_layers=0 if cpu else 999))
                if mode=='auto':
                    api(route,dict(load_profile='auto'))
                data = api('/v1/models')['data']
                enriched = json.loads(subprocess.check_output(['node',root/'check.js'],cwd=root,
                    env=dict(PATH=env['PATH'],SystemRoot=env['SYSTEMROOT'],KEY=key,URL=base+'/v1',XDG_CACHE_HOME=scratch),timeout=30))
                assert len(enriched)==len(data)==7
                admin = {r['id']:r['context'] for r in api('/api/v1/models')['data']}
                windows = {}
                for row in data:
                    limits = enriched[row['id']]['limit']
                    assert limits['context']==row['context_length']==row['meta']['n_ctx']
                    assert limits['output']==row['max_output_tokens']
                    assert row['alfred']['context']['effective'] is None
                    ctx = row['alfred']['context']
                    assert admin[row['alfred']['internal_id']] == ctx
                    assert ctx['advertised'] == limits['context']
                    assert ctx['max_output'] == limits['output']
                    assert ctx['input_with_default_output'] + ctx['default_output'] == ctx['advertised']
                    resources = row['alfred']['configured_resources']
                    manual = row['id']=='local/llama' and mode in ('restart','manual')
                    assert resources['load_profile']==('manual' if manual else 'auto')
                    assert resources['n_ctx']==(16384 if manual else 0)
                    assert resources['n_gpu_layers']==(0 if cpu else 999 if manual else -1)
                    windows[row['id']]=limits
                report['states'].append(dict(mode=mode,models=windows))
            if cycle and iteration:
                observed = {}
                for index,name in enumerate(list(routes)*2):
                    print('loading',name,flush=True)
                    try:
                        api(routes[name]+'/load',post=True)
                    except urllib.error.HTTPError as exc:
                        code=json.load(exc)['error']['code']
                        report.setdefault('load_errors',[]).append(dict(model=name,status=exc.code,code=code))
                        print('load error',name,code,flush=True)
                        continue
                    active=snapshot('load '+name)
                    assert sum(c['effective'] is not None for c in active.values())==1
                    assert active[name]['source']=='allocated'
                    assert 0 < active[name]['effective'] <= config['resources']['context_limit']
                    observed[name]=active[name]['effective']
                    if index<len(routes):
                        audit(name)
                        api(routes[name]+'/unload',post=True)
                        h=snapshot('unload '+name)[name]
                        assert h['source']=='previous_allocation' and h['advertised']==observed[name]
            elif cpu and iteration:
                base_route = route.removesuffix('/settings')
                api(base_route+'/load', post=True)
                def llama_context():
                    return next(r for r in api('/v1/models')['data'] if r['id']=='local/llama')['alfred']['context']
                active = llama_context()
                api(base_route+'/unload', post=True)
                history = llama_context()
                assert active['source'] == 'allocated' and active['effective'] > 4096
                assert history['source'] == 'previous_allocation' and history['effective'] is None
                assert history['advertised'] == active['effective'] == history['previously_allocated']
                assert history['validated_max'] is None
                report['cycle'] = dict(active=active, history=history)
        finally:
            if proc.poll() is None:
                proc.terminate()
            proc.wait(timeout=15)
    output.write_text(json.dumps(report,indent=2)+'\n')
    if cycle:
        assert not report.get('load_errors'), report.get('load_errors')
        assert all(r['status']==200 if r['requested'].get('max_tokens',0)<=8192 else
                   r['status']==400 and r['code']=='output_limit_exceeded' for r in report['synthetic'])
    print('PASS: four catalog states, seven models, plugin 1.0.0')
