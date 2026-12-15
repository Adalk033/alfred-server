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
        self.assertEqual(len(rows),2)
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


if __name__=='__main__':unittest.main()
