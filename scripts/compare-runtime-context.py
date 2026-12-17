"""Compare quality-gated long_context_consolidation artifacts without causal attribution."""
import argparse
import json
import statistics
from pathlib import Path

p=argparse.ArgumentParser(description=__doc__)
p.add_argument('before',type=Path)
p.add_argument('after',type=Path)
p.add_argument('--output',required=True,type=Path)
a=p.parse_args()
if a.output.exists():p.error('Use a new output')
old,new=(json.loads(path.read_text(encoding='utf-8-sig')) for path in (a.before,a.after))
r=dict(before_sha256=old['binary_sha256'],after_sha256=new['binary_sha256'],comparisons=[],
       limitations=['End-to-end Server versions differ; no causal attribution to one kernel or Alfred change.',
                    'Small samples; medians and ranges, no universal improvement or significance claim.',
                    'Runtime buffer allocation is distinct from process RSS and global device VRAM.',
                    'Available memory, clocks, thermal state and background load may vary.'])
for left,right in zip(old['cases'],new['cases']):
    reasons=[]
    if old.get('status')!='PASS' or new.get('status')!='PASS':reasons.append('incomplete or failed quality bank')
    if len(old['cases'])!=len(new['cases']):reasons.append('different number of occupancy cases')
    for field in ('model','context','parameters','seed','temperature','generation_budget','workload','structured','requested_reasoning','requested_thinking'):
        values=[report.get(field) for report in (old,new)]
        if field=='parameters':
            values=[dict(value or {},profile=(value or {}).get('profile','auto'),
                         gpu_layers=(value or {}).get('gpu_layers',0 if report.get('runtime_identity',{}).get('backend')=='cpu' else -1))
                    for value,report in zip(values,(old,new))]
        if values[0]!=values[1]:reasons.append('different '+field)
    if old.get('model_identity')!=new.get('model_identity'):reasons.append('different model identity')
    before=[v for v in left['runs'] if v['stage']=='measurement']
    after=[v for v in right['runs'] if v['stage']=='measurement']
    if not before or len(before)!=len(after):reasons.append('missing or unequal measurements')
    for x,y in zip(before,after):
        if x.get('quality')!='PASS' or y.get('quality')!='PASS':reasons.append('quality failure')
        if x.get('protocol')!='PASS' or y.get('protocol')!='PASS':reasons.append('protocol failure')
        if x['prompt_sha256']!=y['prompt_sha256']:reasons.append('different native-counted prompt')
        for field in ('prompt_tokens','completion_tokens','cached_prompt_tokens'):
            if x['server_metrics'].get(field)!=y['server_metrics'].get(field):reasons.append('different '+field)
    row=dict(target_occupancy=left['target_occupancy'],comparable=not reasons,reasons=sorted(set(reasons)))
    def placement(report):
        plan=report.get('plan',{})
        memory=[{k:v.get(k) for k in ('name','kind','model_bytes','context_bytes','compute_bytes')}
                for v in plan.get('allocated_memory',[])]
        return dict(memory=memory,overrides=plan.get('tensor_placement_overrides'),
                    layers=plan.get('effective',{}).get('n_gpu_layers'))
    row['allocated_placement_equal']=placement(old)==placement(new)
    row['weight_placement_equal']=[(v.get('name'),v.get('model_bytes')) for v in old.get('plan',{}).get('allocated_memory',[])]==[(v.get('name'),v.get('model_bytes')) for v in new.get('plan',{}).get('allocated_memory',[])]
    row['scope']='end-to-end versions, equal native buffers' if row['allocated_placement_equal'] else 'complete configurations with different allocation; no single-optimization attribution'
    for field in ('prefill_tokens_per_second','decode_tokens_per_second','engine_ttft_ms','server_latency_ms','resource_planning_ms'):
        values=[[v['server_metrics'].get(field) for v in rows] for rows in (before,after)]
        if all(v and all(isinstance(x,(int,float)) for x in v) for v in values):
            medians=list(map(statistics.median,values))
            row[field]=dict(before_median=medians[0],after_median=medians[1],
                            before_range=[min(values[0]),max(values[0])],after_range=[min(values[1]),max(values[1])],
                            change_percent=(medians[1]/medians[0]-1)*100 if medians[0] else None)
    r['comparisons'].append(row)
a.output.write_text(json.dumps(r,indent=2)+'\n',encoding='utf8')
print(json.dumps(r['comparisons'],indent=2))
raise SystemExit(0 if r['comparisons'] and all(v['comparable'] for v in r['comparisons']) else 1)
