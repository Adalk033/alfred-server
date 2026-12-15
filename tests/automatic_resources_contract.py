"""Isolated real Auto loads, process restarts, corrupt metadata and rollback."""
import argparse
import hashlib
import json
import sqlite3
import subprocess
import tempfile
import time
import urllib.request
from pathlib import Path
from advanced_inference_validation import Experiment, fixture, sha256

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('server', type=Path)
p.add_argument('gguf', type=Path)
p.add_argument('output', type=Path)
p.add_argument('--backend', choices=['cpu', 'cuda'], default='cuda')
p.add_argument('--rollback', type=Path)
p.add_argument('--extended', action='store_true')
p.add_argument('--other-model', type=Path)
p.add_argument('--samples',type=int,default=5)
args = p.parse_args()
if args.output.exists() or not 1<=args.samples<=10: p.error('Use a new output file and 1..10 samples')
args.server, args.gguf = args.server.resolve(strict=True), args.gguf.resolve(strict=True)
args.profile, args.gpu_layers = 'auto', 0 if args.backend == 'cpu' else -1
args.batch, args.ubatch, args.threads, args.threads_batch, args.flash_attn = 512, 64, 0, 0, -1
args.cache_k = args.cache_v = 'f16'
args.context_limit, args.timeout, args.max_tokens = 16384, 240, 512
args.skip_initial_plan = True
report = dict(binary_sha256=sha256(args.server), model=args.gguf.name,
              first_file_sha256=sha256(args.gguf), backend=args.backend, cases={})
def save(): args.output.write_text(json.dumps(report, indent=2)+'\n', encoding='utf8')
with tempfile.TemporaryDirectory(prefix='alfred-auto-resources-') as root:
    s = Experiment(args, Path(root)/'server', 'automatic')
    def restart(binary=None):
        s.stop()
        s.log = (s.state/'server.log').open('a', encoding='utf8')
        s.process = subprocess.Popen([str(binary or args.server), 'serve', '--data-dir', str(s.state)],
            env=s.env, stdout=s.log, stderr=s.log, creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
        until = time.monotonic()+120
        while time.monotonic()<until:
            if s.process.poll() is not None: raise RuntimeError('Isolated server exited')
            try: s.api('/health', timeout=1); return
            except OSError: time.sleep(.1)
        raise TimeoutError('Restart readiness')
    def load_case(name, expected_hit=None, expected_source=None):
        began = time.perf_counter()
        s.api(s.route+'/load', {})
        wall = (time.perf_counter()-began)*1000
        plan = s.api(s.route+'/plan')
        assert plan['allocation_verified'] and plan['allocated_context_length']<=args.context_limit
        cache = plan['placement_cache']
        report['cases'][name] = dict(client_load_ms=wall, plan={k:v for k,v in plan.items() if k!='configuration'})
        save()
        if expected_hit is True and not cache['hit']:
            assert cache['reason'] in ('current_memory_rejected','resource_growth_reconsideration','periodic_reconsideration'),cache
            report['cases'][name]['legitimate_reconsideration']=True
        elif expected_hit is not None: assert cache['hit'] is expected_hit, cache
        if expected_source: assert cache['source']==expected_source, cache
        if cache['hit']:
            assert plan['planning_metrics']['fit_calls']==0 and plan['planning_metrics']['measure_calls']==1
        if name in ('first_real_load', 'after_restart'):
            s.context, s.native_options = plan['allocated_context_length'], {}
            caps=s.api('/v1/models/'+s.model_id)['alfred']['capabilities']['controls']
            if caps.get('enable_thinking',{}).get('supported'): s.native_options['enable_thinking']=False
            prompt, expected=fixture(50,'retrieval')
            result=s.generate(prompt,expected,s.count(prompt))
            report['cases'][name]['quality']=result['quality']
            assert result['protocol_status']=='PASS' and result['quality']['status']=='PASS'
        s.api(s.route+'/unload', {})
        report['cases'][name]['after_unload']=s.api('/api/v1/system/resources')['gpu']
        save()
        return plan
    def patch(settings):
        req=urllib.request.Request(s.base+s.route+'/settings',json.dumps(settings).encode(),
            {'Authorization':'Bearer '+s.admin,'Content-Type':'application/json'},method='PATCH')
        with urllib.request.urlopen(req,timeout=240) as response: json.load(response)
    def corrupt(expired=False):
        s.stop()
        databases=list(s.state.rglob('*.db'))+list(s.state.rglob('*.sqlite3'))+list(s.state.rglob('*.sqlite'))
        assert len(databases)==1, [f.name for f in databases]
        with sqlite3.connect(databases[0]) as db:
            kind='placement-candidates-v2'
            row=db.execute('SELECT id,value FROM documents WHERE kind=? AND id=?',
                (kind,s.route.rsplit('/',1)[-1])).fetchone()
            assert row
            value=json.loads(row[1])
            if expired:
                value['candidate']['created']=int(time.time())-901
                blob=json.dumps(value['candidate'],sort_keys=True,separators=(',',':'),ensure_ascii=False)
                value['checksum']=hashlib.sha256(blob.encode()).hexdigest()
            else: value['checksum']='0'*64
            db.execute('UPDATE documents SET value=? WHERE kind=? AND id=?',(json.dumps(value),kind,row[0]))
        db.close()  # sqlite's context manager commits; it does not close Windows handles.
    try:
        report['first_estimate']=s.start(0, plan_only=True)
        load_case('cold_real_load', False)
        assert report['cases']['cold_real_load']['plan']['requested_context_length']==0
        load_case('first_real_load', True)
        for n in range(args.samples): load_case(f'repeated_{n}', True, 'memory')
        if args.other_model:
            other=next(v for v in s.api('/api/v1/models')['data'] if v['id']=='local/secondary-cache-fixture')
            other_route='/api/v1/models/'+other['admin_id']
            s.api(other_route+'/load',{})
            report['switched_model_plan']=s.api(other_route+'/plan')
            s.api(other_route+'/unload',{})
            load_case('after_model_switch',True,'memory')
        restart()
        load_case('after_restart', True, 'persistent')
        assert any(v['plan']['placement_cache']['hit'] for v in report['cases'].values()),'No real allocation used a revalidated candidate'
        if args.extended:
            for name, settings in (
                ('changed_batch',dict(n_batch=256)), ('changed_ubatch',dict(n_ubatch=32)),
                ('changed_kv',dict(cache_type_k='q8_0',cache_type_v='q8_0')),
                ('changed_threads',dict(n_threads=4,n_threads_batch=4)),
                # Quantized V requires FA; test FA invalidation on a valid F16
                # configuration rather than coupling it to the earlier Q8 case.
                ('restore_kv_f16',dict(cache_type_k='f16',cache_type_v='f16')),
                ('changed_flash',dict(flash_attn=0)),
                ('changed_profile',dict(load_profile='long_context')),
                ('explicit_context',dict(n_ctx=4096)),
                ('restore_auto',dict(load_profile='auto',n_ctx=0,cache_type_k='f16',cache_type_v='f16'))):
                patch(settings); load_case(name, False)
            corrupt(); restart(); load_case('corrupt_checksum',False)
            corrupt(True); restart(); load_case('expired_candidate',False)
            s.stop()
            cfg=json.loads((s.state/'server.json').read_text())
            cfg['resources']['context_limit']=8192
            (s.state/'server.json').write_text(json.dumps(cfg))
            args.context_limit=8192
            restart();load_case('administrative_limit_changed',False)
        if args.rollback:
            restart(args.rollback.resolve(strict=True))
            plan=load_case('rollback')
            # 1.0.13 also persists candidates; capability is not evidence that
            # it reused a candidate produced by a different binary/identity.
            assert not plan['placement_cache']['hit']
            report['rollback_binary_sha256']=sha256(args.rollback)
            report['rollback_status']=s.api('/api/v1/system/status')
        report['status']='PASS'
    finally:
        save(); s.stop()
print(report.get('status','FAIL'),len(report['cases']))
