"""Progressive Muse text capacity: fixed-input performance plus independent high-occupancy quality."""
import argparse
import json
import statistics
import subprocess
import sys
import time
from pathlib import Path
from advanced_inference_validation import atomic_write_evidence, sha256
from openmp_ab_validation import cpu_busy, cpu_times


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--server',type=Path,required=True)
    p.add_argument('--gguf',type=Path,required=True)
    p.add_argument('--tuning-summary',type=Path,required=True)
    p.add_argument('--output',type=Path,required=True,help='New directory')
    p.add_argument('--contexts',type=int,nargs='+',default=[32768,65536,98304,131072])
    a=p.parse_args()
    if a.output.exists() or a.contexts!=sorted(set(a.contexts)) or any(c not in (32768,65536,98304,131072) for c in a.contexts):
        p.error('New output and increasing supported windows required')
    a.server=a.server.resolve(strict=True);a.gguf=a.gguf.resolve(strict=True)
    tuning=json.loads(a.tuning_summary.read_text(encoding='utf8'))
    if tuning['status']!='COMPLETE_NOT_PROMOTED':p.error('Completed quality-gated tuning required')
    for baseline in ('baseline','baseline-recheck'):
        if not any(r['name']==baseline and r['status']=='ACCEPTED' for r in tuning['candidates']):
            p.error('Passing baseline and baseline recheck required')
    chosen=next(r for r in tuning['candidates'] if r['name']==tuning['lowest_measured_http_latency'])
    if chosen['status']!='ACCEPTED' or chosen['resources']['cache_k']!='f16' or chosen['resources']['cache_v']!='f16':
        p.error('This progression retains validated F16 inputs')
    if sha256(a.server)!=tuning['binary_sha256'] or sha256(a.gguf)!=tuning['gguf_sha256']:
        p.error('Tuning binary/model identity changed')
    a.output=a.output.resolve();a.output.mkdir()
    report=dict(status='RUNNING',binary_sha256=tuning['binary_sha256'],gguf_sha256=tuning['gguf_sha256'],
        harness_sha256=sha256(Path(__file__)),bank_sha256=sha256(Path(__file__).with_name('long_context_consolidation.py')),
        tuning_evidence=str(a.tuning_summary),tuning_evidence_sha256=sha256(a.tuning_summary),
        resource_inputs=chosen['resources'],criteria=dict(contexts=a.contexts,fixed_input_tokens=16384,
            cold_samples=5,held_out=True,high_occupancy_held_out=.5,reasoning_effort='low',
            json_schema=True,seed=1234,temperature=0,budget=512,kv='f16',promotion=False,
            progression='stop on any failed quality/protocol/capacity gate'),windows=[])
    def save():atomic_write_evidence(a.output/'summary.json',report)
    save();reference_prompt=None
    telemetry=(a.output/'gpu.csv').open('w',encoding='utf8')
    monitor=subprocess.Popen(['nvidia-smi','--query-gpu=timestamp,temperature.gpu,clocks.current.sm,clocks.current.memory,utilization.gpu,power.draw',
        '--format=csv','-lms','200'],stdout=telemetry,stderr=subprocess.DEVNULL,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
    try:
        for context in a.contexts:
            window=dict(context=context,status='RUNNING',stages=[]);report['windows'].append(window);save()
            for name,fill,held_only in [('fixed-input',16384/context,False)]+([('high-occupancy',.5,True)] if context>32768 else []):
                for _ in range(180):
                    first=cpu_times();time.sleep(1);busy=cpu_busy(first,cpu_times())
                    snapshot=subprocess.check_output(['nvidia-smi','--query-gpu=temperature.gpu,utilization.gpu','--format=csv,noheader,nounits'],text=True)
                    temperature,utilization=map(float,snapshot.strip().split(','))
                    if busy<=20 and temperature<=55 and utilization<=10:break
                else:raise RuntimeError('CPU/GPU not idle; refusing uncontrolled progression')
                output=a.output/(str(context)+'-'+name+'.json')
                stage=dict(name=name,status='RUNNING',evidence=str(output),
                    precondition=dict(cpu_busy_percent=busy,gpu_temperature_c=temperature,gpu_utilization_percent=utilization))
                window['stages'].append(stage);save()
                command=[sys.executable,str(Path(__file__).with_name('long_context_consolidation.py')),
                    str(a.server),str(a.gguf),str(output),'--context',str(context),'--fill',str(fill),
                    '--samples','5','--held-out','--json-schema','--reasoning-effort','low','--thinking','on',
                    '--budget','512','--seconds','3600','--profile','auto']
                if held_only:command+=['--only-held-out']
                for key,value in chosen['resources'].items():command+=['--'+key.replace('_','-'),str(value)]
                with output.with_suffix('.log').open('w',encoding='utf8') as log:
                    child=subprocess.Popen(command,stdout=log,stderr=log,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
                    try:exit_code=child.wait(timeout=3780)
                    except BaseException:
                        if child.poll() is None:
                            subprocess.run(['taskkill','/PID',str(child.pid),'/T','/F'],stdout=log,stderr=log,check=True,timeout=15,
                                creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0));child.wait(timeout=15)
                        raise
                result=json.loads(output.read_text(encoding='utf8')) if output.is_file() else {}
                stage.update(exit_code=exit_code,bank_status=result.get('status'))
                if exit_code!=0 or result.get('status')!='PASS':
                    stage['status']='FAILED';window['status']='FAILED';report['status']='STOPPED_AT_FAILED_GATE';save();return
                if result['plan']['allocated_context_length']!=context:raise AssertionError('Explicit window changed')
                stage.update(status='PASS',effective=result['plan']['effective'],allocated_memory=result['plan']['allocated_memory'])
                if not held_only:
                    rows=[r for c in result['cases'] for r in c['runs'] if r['stage']=='measurement']
                    if len(rows)!=5 or any(r['native_preflight']['prompt_tokens']!=16384 for r in rows):
                        raise AssertionError('Fixed native input/repetition gate failed')
                    prompts={r['prompt_sha256'] for r in rows}
                    if len(prompts)!=1:raise AssertionError('Fixed input prompts differ')
                    if reference_prompt is None:reference_prompt=next(iter(prompts))
                    if prompts!={reference_prompt}:raise AssertionError('Input changed across windows')
                    stage.update(prompt_sha256=reference_prompt,
                        completion_tokens=sorted({r['timings']['predicted_n'] for r in rows}),
                        medians={key:statistics.median(r['timings'][key] for r in rows)
                            for key in ('prompt_per_second','predicted_per_second','first_token_ms')})
                save();print(context,name,'PASS',flush=True)
            window['status']='PASS';save()
        report['status']='COMPLETE_NOT_PROMOTED'
        report['limitations']=['Fixed-input comparison uses 16384 prompt tokens, not the full allocated window.',
            'High-occupancy quality has one held-out request per larger window; no general full-window certification.',
            'Auto placement may change with context memory; effective allocations are retained.',
            'Global device telemetry is not decode-only. No user preferences or Registry records changed.']
    except BaseException as error:
        report.update(status='INTERRUPTED' if isinstance(error,KeyboardInterrupt) else 'ERROR',error_type=type(error).__name__);raise
    finally:monitor.terminate();monitor.wait(timeout=10);telemetry.close();save()


if __name__=='__main__':main()
