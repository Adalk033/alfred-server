"""Search safety without models: bounded candidates, explicit constraints, restoration."""
import sys
import unittest
import urllib.error
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'scripts'))
from calibrate_resources import candidates, search, FIELDS


class SearchTests(unittest.TestCase):
    def test_pins_and_limit(self):
        baseline=dict(n_batch=512,n_ubatch=64,cache_type_k='f16',cache_type_v='f16')
        rows=candidates(baseline,['n_ubatch'],4)
        self.assertEqual(len(rows),3)
        self.assertTrue(all(row['n_batch']==512 and row['cache_type_k']=='f16' for row in rows))
        self.assertEqual(len(candidates(baseline,list(FIELDS),2)),2)
        self.assertTrue(all(row['n_ubatch']<=row['n_batch'] for row in candidates(baseline,list(FIELDS))))

    def test_thread_candidates_are_bounded_and_preserve_other_fields(self):
        base=dict(n_batch=512,n_ubatch=64,cache_type_k='f16',cache_type_v='f16',n_threads=0,n_threads_batch=0)
        rows=candidates(base,['n_threads','n_threads_batch'])
        self.assertEqual([(r['n_threads'],r['n_threads_batch']) for r in rows],[(0,0),(4,4),(8,8),(12,8)])
        self.assertTrue(all(r['n_batch']==512 and r['cache_type_k']=='f16' for r in rows))

    def test_never_mutates_preferences_on_failure(self):
        for status in (422,403):
            calls=[]
            original={'n_batch':1024,'automatic_parameters':['n_ubatch']}
            def api(route,body=None,method=None,timeout=None):
                calls.append((route,body,method))
                if route=='/api/v1/system/status':return {'calibration_api':3}
                if route.endswith('/configuration'):return {'draft_preview_api':1}
                if route.endswith('/configuration/preview'):
                    return dict(scope='draft',preferences_persisted=False,allocation_verified=False,status='estimated_fit',host_memory_verified=True,effective={k:body[k] for k in FIELDS})
                if route.endswith('/plan'):
                    return dict(configuration={name:dict(configured=value)
                        for name,value in dict(n_batch=1024,n_ubatch=64,cache_type_k='f16',cache_type_v='f16',n_threads=0,n_threads_batch=0).items()})
                if route.endswith('/calibration/run'):
                    self.assertEqual(body['expected_revision'],7)
                    self.assertEqual(body['resources']['n_batch'],1024)
                    raise urllib.error.HTTPError('local',status,'test',None,None)
                if route.endswith('/calibration'):return {'last_run':{'state':'failed'}}
                if method=='PATCH' or route.endswith('/unload'):self.fail('Search mutated production state')
                return {'resources':dict(original),'revision':7}
            if status==403:
                with self.assertRaises(urllib.error.HTTPError):search(api,'/model',['n_ubatch'],'short_chat',limit=1)
            else:
                result=search(api,'/model',['n_ubatch'],'short_chat',limit=1)
                self.assertEqual(result['candidates'][0]['status'],'quality_failed')
                self.assertFalse(result['preferences_modified'])
            self.assertTrue(all(not path.endswith('/settings') for path,_,_ in calls))

    def test_legacy_server_refused_before_changes(self):
        calls=[]
        def api(path,*args,**kwargs):
            calls.append(path);return {'calibration_api':1}
        with self.assertRaises(RuntimeError):search(api,'/model',['n_batch'],'short_chat')
        self.assertEqual(calls,['/api/v1/system/status'])

    def test_joint_candidates_include_coupled_dimensions_without_touching_fixed_fields(self):
        base=dict(n_batch=512,n_ubatch=64,cache_type_k='f16',cache_type_v='f16',n_threads=0,n_threads_batch=0)
        rows=candidates(base,['n_ubatch','n_threads'],8,16,'inkling2_loop')
        self.assertEqual(rows[1]['n_ubatch'],256)
        self.assertTrue(any(r['n_ubatch']==256 and r['n_threads']==12 for r in rows))
        self.assertTrue(all(r['n_batch']==512 and r['cache_type_k']=='f16' and r['n_threads_batch']==0 for r in rows))
        self.assertTrue(all(r['cache_type_k']=='f16' for r in candidates(base,list(FIELDS),8,16,objective='conservative_quality')))

    def test_preflight_rejects_infeasible_and_skips_equivalent_without_calibrating_them(self):
        calls=[];count=0
        base=dict(n_batch=512,n_ubatch=64,cache_type_k='f16',cache_type_v='f16',n_threads=0,n_threads_batch=0)
        def api(path,body=None,method=None,timeout=None):
            nonlocal count
            calls.append(path)
            if path=='/api/v1/system/status':return {'calibration_api':3}
            if path.endswith('/configuration'):return {'draft_preview_api':1}
            if path.endswith('/plan'):return {'configuration':{k:{'configured':v} for k,v in base.items()}}
            if path.endswith('/configuration/preview'):
                count+=1
                return dict(scope='draft',preferences_persisted=False,allocation_verified=False,
                    status='does_not_fit' if count==1 else 'estimated_fit',host_memory_verified=True,effective=base)
            if path.endswith('/calibration/run'):return {'record':dict(verified_repetitions=5,warmups=1,validation_status='held_out_pass',validation_repetitions=1,quality='exact_match',generation_budget=96,workload='short_chat',resource_inputs=body['resources'],samples=[dict(quality='exact_match',cached_prompt_tokens=0)]*5)}
            if path.endswith('/calibration'):return {}
            return {'resources':{},'revision':7}
        result=search(api,'/model',['n_ubatch'],'short_chat',limit=3)
        self.assertEqual([c['status'] for c in result['candidates']],['rejected_preflight','verified','equivalent_preflight'])
        self.assertEqual(calls.count('/model/calibration/run'),1)
        self.assertFalse(result['preferences_modified'])

    def test_unadvertised_objective_refused_before_accessing_model(self):
        calls=[]
        def api(path,*args,**kwargs):calls.append(path);return {'calibration_api':3}
        with self.assertRaises(RuntimeError):search(api,'/model',['n_ubatch'],'short_chat',objective='low_memory')
        self.assertEqual(calls,['/api/v1/system/status'])

    def test_conservative_search_can_start_from_quantized_fallback_without_changing_manual_kv(self):
        base=dict(n_batch=512,n_ubatch=64,cache_type_k='q8_0',cache_type_v='q8_0',n_threads=0,n_threads_batch=0)
        rows=candidates(base,['n_ubatch','cache_type_k'],8,16,objective='conservative_quality')
        self.assertTrue(rows)
        self.assertTrue(all(r['cache_type_k']=='f16' and r['cache_type_v']=='q8_0' for r in rows))
        self.assertEqual(base['cache_type_k'],'q8_0')


    def test_search_inherits_stored_objective_unless_explicitly_overridden(self):
        for requested,expected in [(None,'conservative_quality'),('low_memory','low_memory')]:
            with self.subTest(requested=requested):
                previews=[]
                base=dict(n_batch=512,n_ubatch=64,cache_type_k='q8_0',cache_type_v='q8_0',n_threads=0,n_threads_batch=0)
                def api(path,body=None,method=None,timeout=None):
                    if path=='/api/v1/system/status':return dict(calibration_api=3,calibration_selection_api=1,optimization_objectives=['low_memory','conservative_quality'])
                    if path.endswith('/configuration'):return dict(draft_preview_api=1)
                    if path.endswith('/plan'):return dict(configuration={k:dict(configured=v) for k,v in base.items()})
                    if path.endswith('/configuration/preview'):
                        previews.append(body)
                        return dict(scope='draft',preferences_persisted=False,allocation_verified=False,status='does_not_fit',host_memory_verified=True)
                    if path.endswith('/calibration'):return {}
                    if path=='/model':return dict(revision=7,resources=dict(optimization_objective='conservative_quality'))
                    self.fail('Unexpected mutation or calibration: '+path)
                result=search(api,'/model',['n_ubatch','cache_type_k'],'short_chat',limit=1,objective=requested)
                self.assertEqual(result['optimization_objective'],expected)
                self.assertEqual(previews[0]['cache_type_k'],'f16' if requested is None else 'q8_0')
                self.assertEqual(previews[0]['cache_type_v'],'q8_0')
                self.assertFalse(result['preferences_modified'])


if __name__=='__main__':unittest.main()
