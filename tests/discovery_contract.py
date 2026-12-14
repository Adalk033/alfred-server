"""Exercise real plugin discovery on an offline seven-model catalog."""
import hashlib, json, os, socket, subprocess, sys, tarfile, tempfile, time, urllib.request
from pathlib import Path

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
        for name in ['secure.js','discover.js']:
            (root/name).write_bytes(archive.extractfile('package/dist/v2/'+name).read())
    (root/'package.json').write_text('{"type":"module"}')
    (root/'check.js').write_text("""
import {discoverAndEnrich} from './discover.js'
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
    if cpu:
        config['resources']['context_limit'] = 16384
    config['network']['offline'] = True
    for pattern in ['Llama','Mistral','Inkling','Qwen3.5','Qwen4*00001','gpt-oss','gemma']:
        model, = models.rglob(pattern+'*.gguf')
        config['models'].append(dict(id='local/'+pattern.split('*')[0].lower(),path=str(model)))
    (state/'server.json').write_text(json.dumps(config))
    def api(path, patch=None, post=False):
        req = urllib.request.Request(base+path, data=json.dumps(patch).encode() if patch else None,
            method='POST' if post else 'PATCH' if patch else 'GET', headers={'Authorization':'Bearer '+key,'Content-Type':'application/json'})
        with urllib.request.urlopen(req,timeout=90) as res:
            return json.load(res)
    report = dict(plugin_sha256=digest, binary_sha256=hashlib.sha256(server.read_bytes()).hexdigest(), states=[])
    for iteration in range(2):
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
            if cpu and iteration:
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
    print('PASS: four catalog states, seven models, plugin 1.0.0')
