"""Real isolated objective selection, private joint search, application and restart. Existing GGUF only."""
import argparse
import json
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.request
from pathlib import Path
from types import SimpleNamespace
from advanced_inference_validation import Experiment, atomic_write_evidence, fixture, sha256

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'scripts'))
from calibrate_resources import search


def measured_execution_matches(record, plan):
    """Timing evidence applies only to the observed execution and placement."""
    def footprint(value):
        return sorted((row.get('kind'),row.get('name'),row.get('model_bytes'),
                       row.get('context_bytes'),row.get('compute_bytes'))
                      for row in value['allocated_memory'])
    measured=record['allocation']
    if measured.get('allocation_verified') is not True or plan.get('allocation_verified') is not True:
        return False
    return (measured['effective']==plan['effective'] and footprint(measured)==footprint(plan) and
            measured.get('tensor_placement_overrides',[])==plan.get('tensor_placement_overrides',[]) and
            measured.get('tensor_split')==plan.get('tensor_split') and
            measured.get('checkpoint_budget_bytes')==plan.get('checkpoint_budget_bytes'))


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--server',type=Path,required=True)
    p.add_argument('--gguf',type=Path,required=True)
    p.add_argument('--output',type=Path,required=True)
    p.add_argument('--backend',choices=('cpu','cuda'),default='cuda')
    p.add_argument('--workload',default='long_document_retrieval')
    p.add_argument('--candidates',type=int,default=6)
    p.add_argument('--seconds',type=int,default=900)
    a=p.parse_args()
    if a.output.exists() or not 1<=a.candidates<=8:p.error('New output and bounded candidates required')
    settings=SimpleNamespace(server=a.server.resolve(strict=True),gguf=a.gguf.resolve(strict=True),backend=a.backend,
        profile='auto',gpu_layers=0 if a.backend=='cpu' else -1,batch=512,ubatch=64,threads=8,threads_batch=8,
        flash_attn=-1,cache_k='f16',cache_v='f16',context_limit=131072,timeout=240,max_tokens=512,thinking='on',reasoning_effort='low')
    report=dict(status='RUNNING',binary_sha256=sha256(settings.server),gguf_sha256=sha256(settings.gguf),
        harness_sha256=sha256(Path(__file__)),search_harness_sha256=sha256(Path(__file__).resolve().parents[1]/'scripts/calibrate_resources.py'),
        profile='temporary',usual_preferences_modified=False,workload=a.workload,cases=[])
    def save():atomic_write_evidence(a.output,report)
    def check(label,condition):
        report['cases'].append(dict(case=label,status='PASS' if condition else 'FAIL'));save()
        if not condition:raise AssertionError(label)
    with tempfile.TemporaryDirectory(prefix='alfred-joint119-') as folder:
        s=Experiment(settings,Path(folder)/'server','joint-objectives')
        def api(path,body=None,method=None,timeout=240):
            request=urllib.request.Request(s.base+path,None if body is None else json.dumps(body).encode(),
                {'Authorization':'Bearer '+s.admin,'Content-Type':'application/json'},method=method)
            with urllib.request.urlopen(request,timeout=timeout) as response:return json.load(response)
        def patch(body):return api(s.route+'/settings',body,method='PATCH')
        def restart():
            s.stop();s.log=(s.state/'server.log').open('a',encoding='utf8')
            s.process=subprocess.Popen([str(settings.server),'serve','--data-dir',str(s.state)],env=s.env,stdout=s.log,stderr=s.log,
                creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
            deadline=time.monotonic()+120
            while True:
                try:api('/health',timeout=1);return
                except OSError:
                    if time.monotonic()>deadline:raise TimeoutError('Restart readiness')
                    time.sleep(.1)
        try:
            s.start(8192,plan_only=True)
            s.native_options={}
            report['runtime_identity']=api('/api/v1/system/status')
            check('objective capability negotiated',report['runtime_identity'].get('calibration_selection_api')==1)
            original=api(s.route)
            try:patch(dict(optimization_objective='not_an_objective'))
            except urllib.error.HTTPError as error:check('invalid objective rejected without mutation',error.code==400 and api(s.route)['resources']==original['resources'])
            else:check('invalid objective rejected without mutation',False)
            fields=['n_ubatch','n_threads','n_threads_batch']
            report['search']=search(api,s.route,fields,a.workload,512,a.candidates,a.seconds,
                activate=False,save=lambda evidence:(report.update(search=evidence),save()),objective='prompt_throughput')
            unchanged=api(s.route)
            check('private search preserves preferences and revision',all(unchanged[k]==original[k] for k in ('resources','revision','defaults')))
            verified=[row['record'] for row in report['search']['candidates'] if row.get('status')=='verified']
            check('several independently verified candidates',len(verified)>=2 and not report['search'].get('stopped'))
            check('each candidate five cold plus independent held-out',all(r['verified_repetitions']==5 and r['validation_status']=='held_out_pass' and r['validation_repetitions']==1 for r in verified))
            activation=dict(automatic_parameters=fields,calibration_workload=a.workload,calibration_budget=512,
                            optimization_objective='prompt_throughput',if_revision=unchanged['revision'])
            patch(activation)
            selected=api(s.route+'/calibration');report['prompt_selection']=selected
            check('prompt objective selects best measured compatible prefill',selected['state']=='valid' and
                  selected['record']['prefill_tps_median']==max(r['prefill_tps_median'] for r in verified))
            check('activation preserves fixed context batch and KV',all(api(s.route)['resources'].get(k)==original['resources'].get(k)
                for k in ('n_ctx','n_gpu_layers','n_batch','cache_type_k','cache_type_v')))
            count=len(selected['records'])
            api(s.route+'/load',{});applied=api(s.route+'/plan');report['applied_plan']=applied
            s.plan=applied;s.context=applied['allocated_context_length']
            check('load applies measured joint fields',applied['allocation_verified'] and applied['allocated_context_length']==8192 and
                all(applied['calibration_evidence']['selected_resources'][k]==selected['record']['resource_inputs'][k] and
                    applied['configuration'][k]['selection_source']=='measured_calibration' for k in fields))
            check('applied execution and placement match measured allocation',measured_execution_matches(selected['record'],applied))
            prompt,expected=fixture(24)
            observation=s.generate(prompt,expected,s.count(prompt))
            report['post_selection_quality']=dict(quality=observation['quality'],protocol=observation['protocol_status'])
            check('independent ordinary inference after applying selection',observation['quality']['status']==observation['protocol_status']=='PASS')
            check('ordinary inference never starts calibration',len(api(s.route+'/calibration')['records'])==count)
            api(s.route+'/unload',{})
            patch(dict(optimization_objective='low_memory'))
            memory=api(s.route+'/calibration');report['memory_selection']=memory
            check('objective change reuses same compatible records',memory['state']=='valid' and len(memory['records'])==count)
            patch(dict(n_ubatch=96))
            check('individual Manual removes automatic opt-in', 'n_ubatch' not in api(s.route)['resources']['automatic_parameters'])
            api(s.route+'/load',{});manual=api(s.route+'/plan')
            check('Manual microbatch preserved in Auto profile',manual['configuration']['n_ubatch']['configured']==96 and manual['allocated_context_length']==8192)
            api(s.route+'/unload',{})
            patch(dict(automatic_parameters=fields,optimization_objective='prompt_throughput'))
            api(s.route+'/load',{});before_restart=api(s.route+'/plan');api(s.route+'/unload',{})
            restart()
            after=api(s.route+'/calibration')
            check('calibration selected after process restart',after['state']=='valid' and len(after['records'])==count and
                  after['record']['resource_inputs']==selected['record']['resource_inputs'])
            api(s.route+'/load',{});after_restart=api(s.route+'/plan');report['restarted_plan']=after_restart
            check('restarted load preserves measured selection',after_restart['calibration_evidence']['selected_resources']==before_restart['calibration_evidence']['selected_resources'])
            check('restarted execution and placement match measured allocation',measured_execution_matches(after['record'],after_restart))
            report['planning']=dict(before_restart_ms=before_restart['planning_time_ms'],after_restart_ms=after_restart['planning_time_ms'],
                before=before_restart.get('placement_cache'),after=after_restart.get('placement_cache'))
            api(s.route+'/unload',{})
            report['status']='PASS'
        except Exception as error:
            report.update(status='FAIL',error_type=type(error).__name__,error=s.redact(str(error))[:300]);raise
        finally:save();s.stop()
    print(report['status'])


if __name__=='__main__':main()
