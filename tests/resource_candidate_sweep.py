"""Bounded CUDA resource experiments, existing weights, five cold requests and held-out quality."""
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
    p.add_argument('--output',type=Path,required=True,help='New directory')
    p.add_argument('--sweep',choices=('microbatch','threads','kv','placement'),default='microbatch')
    p.add_argument('--context',type=int,default=8192)
    p.add_argument('--occupancy',type=float,default=.5)
    p.add_argument('--batch',type=int,default=512)
    p.add_argument('--ubatch',type=int,default=64)
    p.add_argument('--threads',type=int,default=8)
    p.add_argument('--threads-batch',type=int,default=8)
    p.add_argument('--profile',choices=('auto','manual'),default='auto')
    p.add_argument('--gpu-layers',type=int,default=-1)
    p.add_argument('--seconds',type=int,default=1800,help='Wall budget for each candidate')
    a=p.parse_args()
    if a.output.exists() or not 4096<=a.context<=131072 or not 0<a.occupancy<1 or a.seconds<60:
        p.error('New output and bounded valid context/occupancy/time required')
    if a.profile=='manual' and a.gpu_layers<0:p.error('Manual requires explicit layers')
    if a.sweep=='placement' and a.profile!='manual':p.error('Placement sweep requires Manual and explicit layers')
    a.server=a.server.resolve(strict=True);a.gguf=a.gguf.resolve(strict=True)
    a.output=a.output.resolve();a.output.mkdir()
    base=dict(batch=a.batch,ubatch=a.ubatch,threads=a.threads,threads_batch=a.threads_batch,
        cache_k='f16',cache_v='f16',gpu_layers=a.gpu_layers)
    variants={
        'microbatch':[('u128',dict(ubatch=128)),('u256',dict(ubatch=256)),('b1024-u256',dict(batch=1024,ubatch=256))],
        'threads':[('threads4',dict(threads=4)),('threads6',dict(threads=6)),('threads12',dict(threads=12))],
        'kv':[('k-q8',dict(cache_k='q8_0')),('kv-q8',dict(cache_k='q8_0',cache_v='q8_0')),
              ('kv-q4',dict(cache_k='q4_0',cache_v='q4_0'))],
        'placement':[('layers-minus4',dict(gpu_layers=max(0,a.gpu_layers-4))),
                     ('layers-plus4',dict(gpu_layers=a.gpu_layers+4))]}[a.sweep]
    cases=[('baseline',base)]+[(name,dict(base,**patch)) for name,patch in variants]+[('baseline-recheck',base)]
    report=dict(status='RUNNING',scope='isolated resource candidates; no user preferences or Registry promotion',
        binary_sha256=sha256(a.server),gguf_sha256=sha256(a.gguf),harness_sha256=sha256(Path(__file__)),
        bank_sha256=sha256(Path(__file__).with_name('long_context_consolidation.py')),
        criteria=dict(context=a.context,occupancy=a.occupancy,seed=1234,temperature=0,
            reasoning_effort='low',json_schema=True,generation_budget=512,cold_samples=5,held_out=True,
            order=[name for name,_ in cases],baseline_recheck=True,
            promotion=False,continue_other_candidates_after_rejection=True),candidates=[])
    def save():atomic_write_evidence(a.output/'summary.json',report)
    save()
    telemetry=(a.output/'gpu.csv').open('w',encoding='utf8')
    monitor=subprocess.Popen(['nvidia-smi','--query-gpu=timestamp,temperature.gpu,clocks.current.sm,clocks.current.memory,utilization.gpu,power.draw',
        '--format=csv','-lms','200'],stdout=telemetry,stderr=subprocess.DEVNULL,
        creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
    try:
        for name,resources in cases:
            for _ in range(180):
                first=cpu_times();time.sleep(1);busy=cpu_busy(first,cpu_times())
                snapshot=subprocess.check_output(['nvidia-smi','--query-gpu=temperature.gpu,utilization.gpu','--format=csv,noheader,nounits'],text=True)
                temperature,utilization=map(float,snapshot.strip().split(','))
                if busy<=20 and temperature<=55 and utilization<=10:break
            else:
                report['failed_precondition']=dict(candidate=name,cpu_busy_percent=busy,gpu_temperature_c=temperature,gpu_utilization_percent=utilization)
                raise RuntimeError('CPU/GPU not cool and idle; refusing uncontrolled measurement')
            record=dict(name=name,resources=resources,status='RUNNING',
                precondition=dict(cpu_busy_percent=busy,gpu_temperature_c=temperature,gpu_utilization_percent=utilization))
            report['candidates'].append(record);save()
            output=a.output/(name+'.json')
            command=[sys.executable,str(Path(__file__).with_name('long_context_consolidation.py')),
                str(a.server),str(a.gguf),str(output),'--backend','cuda','--profile',a.profile,
                '--context',str(a.context),'--fill',str(a.occupancy),'--samples','5','--held-out',
                '--json-schema','--reasoning-effort','low','--thinking','on','--budget','512','--seconds',str(a.seconds)]
            for field,value in resources.items():command+=['--'+field.replace('_','-'),str(value)]
            with (a.output/(name+'.log')).open('w',encoding='utf8') as log:
                child=subprocess.Popen(command,stdout=log,stderr=log,
                    creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
                try:exit_code=child.wait(timeout=a.seconds+180)
                except BaseException:
                    # Kill only this known live child and its temporary Server,
                    # rather than orphaning CUDA allocations by killing Python alone.
                    if child.poll() is None:
                        subprocess.run(['taskkill','/PID',str(child.pid),'/T','/F'],stdout=log,stderr=log,
                            check=True,timeout=15,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
                        child.wait(timeout=15)
                    raise
            result=json.loads(output.read_text(encoding='utf8')) if output.is_file() else {}
            record.update(exit_code=exit_code,status='ACCEPTED' if exit_code==0 and result.get('status')=='PASS' else 'REJECTED',
                evidence=str(output),bank_status=result.get('status'),error_type=result.get('error_type'))
            if record['status']=='ACCEPTED':
                rows=[r for c in result['cases'] for r in c['runs'] if r['stage']=='measurement']
                if len(rows)!=5:raise AssertionError('Unexpected measured repetition count')
                record.update(effective=result['plan']['effective'],allocated_memory=result['plan']['allocated_memory'],
                    prompt_sha256=sorted({r['prompt_sha256'] for r in rows}),
                    prompt_tokens=sorted({r['native_preflight']['prompt_tokens'] for r in rows}),
                    completion_tokens=sorted({r['timings']['predicted_n'] for r in rows}),
                    medians={key:statistics.median(r['timings'][key] for r in rows)
                        for key in ('prompt_per_second','predicted_per_second','first_token_ms')},
                    http_ms_median=statistics.median(r['http_ms'] for r in rows))
            save();print(name,record['status'],flush=True)
            if name=='baseline' and record['status']!='ACCEPTED':
                report['status']='BASELINE_FAILED';return
        accepted=[r for r in report['candidates'] if r['status']=='ACCEPTED']
        if len({tuple(r['prompt_sha256']) for r in accepted})!=1:raise AssertionError('Candidate input prompts differ')
        report['status']='COMPLETE_NOT_PROMOTED'
        report['fastest_measured_prefill']=max(accepted,key=lambda r:r['medians']['prompt_per_second'])['name']
        report['lowest_measured_http_latency']=min(accepted,key=lambda r:r['http_ms_median'])['name']
        report['limitations']=['Auto fitting can change placement when compute/KV memory changes; inspect effective allocations.',
            'Exact synthetic quality does not certify general quality, whole-window coverage or quantized KV equivalence.',
            'Different completion lengths are retained; latency differences are not attributed solely to resource speed.',
            'Device telemetry covers the whole experiment, not exclusively decode.']
    except BaseException as error:
        report.update(status='INTERRUPTED' if isinstance(error,KeyboardInterrupt) else 'ERROR',error_type=type(error).__name__);raise
    finally:
        monitor.terminate();monitor.wait(timeout=10);telemetry.close();save()


if __name__=='__main__':main()
