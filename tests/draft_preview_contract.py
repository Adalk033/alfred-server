"""Real no_alloc preview, revision, authorization and non-mutation contract."""
import argparse
import json
import tempfile
from pathlib import Path
from advanced_inference_validation import Experiment, sha256

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('server', type=Path)
p.add_argument('gguf', type=Path)
p.add_argument('output', type=Path)
p.add_argument('--backend', choices=['cpu', 'cuda'], default='cpu')
a = p.parse_args()
if a.output.exists():
    p.error('Output must be new')
a.server = a.server.resolve(strict=True)
a.gguf = a.gguf.resolve(strict=True)
a.profile, a.gpu_layers = 'auto', 0 if a.backend == 'cpu' else -1
a.batch, a.ubatch, a.threads, a.threads_batch, a.flash_attn = 512, 64, 0, 0, -1
a.cache_k = a.cache_v = 'f16'
a.context_limit, a.timeout, a.max_tokens, a.skip_initial_plan = 131072, 240, 96, True
r = dict(binary_sha256=sha256(a.server), backend=a.backend, cases=[])

def check(name, condition):
    assert condition, name
    r['cases'].append(dict(name=name, status='PASS'))
    a.output.write_text(json.dumps(r, indent=2)+'\n', encoding='utf8')

with tempfile.TemporaryDirectory(prefix='alfred-draft-') as root:
    s = Experiment(a, Path(root)/'server', 'draft')
    try:
        s.start(4096, plan_only=True)
        before = s.api(s.route)
        catalog = s.api('/v1/models')
        calibration = s.api(s.route+'/calibration')
        config = s.api(s.route+'/configuration')
        check('preview capability advertised', config['draft_preview_api'] == 1)
        patch = dict(if_revision=before['revision'], preserve_resource_overrides=True,
                     load_profile='auto', n_ctx=8192, n_batch=256, n_ubatch=128)
        for edits in (patch, dict(patch, n_batch=None, op_offload=False),
                      dict(patch, automatic_parameters=['n_threads'])):
            result = s.api(s.route+'/configuration/preview', edits)
            check('draft estimated without allocation '+str(len(r['cases'])),
                  result['scope']=='draft' and not result['preferences_persisted'] and
                  result['requested_context_length']==8192 and not result['allocation_verified'])
            check('draft bypasses in-memory and persistent Plan Cache '+str(len(r['cases'])),
                  not result['placement_cache']['eligible'] and not result['placement_cache']['hit'] and
                  not result['placement_cache']['persistent'])
            check('preview leaves persisted model unchanged '+str(len(r['cases'])), s.api(s.route)==before)
        check('catalog unchanged', s.api('/v1/models') == catalog)
        check('registry unchanged', s.api(s.route+'/calibration') == calibration)
        check('engine remains unloaded', s.api('/api/v1/system/status')['state'] != 'loaded')
        for edits, code in ((dict(patch, if_revision=before['revision']+1),409),
                            (dict(patch, n_batch=0),400),
                            (dict(patch, unknown=1),400),
                            (dict(patch, cache_type_k='invalid'),400)):
            s.api(s.route+'/configuration/preview', edits, expected=code)
            check('invalid preview is atomic '+str(len(r['cases'])), s.api(s.route)==before)
        reader = s.key('draft reader')['key']
        s.api(s.route+'/configuration/preview',patch,key=reader,expected=403)
        check('inference-only key denied planning', s.api(s.route)==before)
        s.api(s.route+'/load',{})
        s.api(s.route+'/configuration/preview',patch,expected=409)
        check('preview never unloads active model', s.api('/api/v1/system/status')['state']=='loaded')
        s.api(s.route+'/unload',{})
    finally:
        s.stop()
