"""Classify two public numeric-fixture failures without retaining model text/reasoning."""
import argparse
import json
import re
import tempfile
from pathlib import Path
from advanced_inference_validation import Experiment, sha256

p=argparse.ArgumentParser(description=__doc__)
p.add_argument('server',type=Path)
p.add_argument('gguf',type=Path)
p.add_argument('output',type=Path)
a=p.parse_args()
if a.output.exists():p.error('Use a new output')
a.server,a.gguf=a.server.resolve(strict=True),a.gguf.resolve(strict=True)
a.backend,a.profile,a.gpu_layers='cuda','auto',-1
a.batch,a.ubatch,a.threads,a.threads_batch,a.flash_attn=512,64,0,0,-1
a.cache_k=a.cache_v='f16'
a.thinking='off'
a.context_limit,a.timeout,a.max_tokens=16384,240,256
report=dict(binary_sha256=sha256(a.server),model=a.gguf.name,
            scope='public numeric warmup and failed measured variant; diagnostics, not a calibration',cases=[])
with tempfile.TemporaryDirectory(prefix='alfred-quality-diagnostic-') as root:
 s=Experiment(a,Path(root)/'server','diagnostic')
 try:
  s.start(8192)
  fixtures=[('code_analysis',
   'Public Python fixture. def twice(x): return x * 2\n'
   'def pipeline(values): return sum(twice(x) for x in values if x % 2 == 0)\n'
   'values = [1, 2, 4, 5, 6]\nWhat integer does pipeline(values) return? Return only the decimal integer.','24'),
   ('code_analysis_measurement_4',
    'Public Python fixture. def twice(x): return x * 2\n'
    'def pipeline(values): return sum(twice(x) for x in values if x % 2 == 0)\n'
    'values = [1, 2, 4, 5, 14]\nWhat integer does pipeline(values) return? Return only the decimal integer.','40'),
   ('reasoning','Public inventory problem: 5 boxes each contain 7 components. Remove 4'
    ' components, then add 11. How many components remain? Return only the decimal integer.','42')]
  for task,prompt,expected in fixtures:
   key=s.key('public diagnostic '+task)['key']
   r=s.api('/v1/chat/completions',dict(model=s.model_id,seed=42,temperature=0,max_completion_tokens=256,
     messages=[dict(role='user',content=prompt)]),key=key)
   choice=r['choices'][0];visible=(choice['message'].get('content') or '').strip()
   exact=visible==expected;decimal=bool(re.fullmatch(r'-?[0-9]+',visible))
   contains=bool(re.search(r'(?<![0-9])'+re.escape(expected)+r'(?![0-9])',visible))
   classification=('pass' if exact and choice['finish_reason']=='stop' else
     'budget' if choice['finish_reason']=='length' else
     'wrong_numeric_value' if decimal else
     'extra_text_with_expected_value' if contains else
     'empty' if not visible else 'wrong_or_format_without_expected_value')
   report['cases'].append(dict(workload=task,generation_budget=256,exact_match=exact,
     decimal_only=decimal,expected_value_present=contains,classification=classification,
     finish_reason=choice['finish_reason'],usage=r['usage']))
 finally:s.stop()
a.output.write_text(json.dumps(report,indent=2)+'\n',encoding='utf8')
print('diagnostics complete; no model text retained')
