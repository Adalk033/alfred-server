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

    def test_restore_on_failed_quality_or_permission(self):
        for status in (422,403):
            original={'n_batch':1024,'automatic_parameters':['n_ubatch']}
            prefs=dict(original)
            def api(route,body=None,method=None,timeout=None):
                if route.endswith('/plan'):
                    return dict(status='estimated_fit',configuration={name:dict(configured=value)
                        for name,value in dict(n_batch=1024,n_ubatch=64,cache_type_k='f16',cache_type_v='f16').items()})
                if route.endswith('/settings'):
                    for name,value in body.items():
                        if value is None:prefs.pop(name,None)
                        else:prefs[name]=value
                    return {}
                if route.endswith('/calibration/run'):
                    raise urllib.error.HTTPError('local',status,'test',None,None)
                if route.endswith('/calibration'):return {'last_run':{'state':'failed'}}
                if route.endswith('/unload'):return {}
                return {'resources':dict(prefs)}
            if status==403:
                with self.assertRaises(urllib.error.HTTPError):
                    search(api,'/model',['n_ubatch'],'short_chat',limit=1)
            else:
                result=search(api,'/model',['n_ubatch'],'short_chat',limit=1)
                self.assertEqual(result['candidates'][0]['status'],'quality_failed')
                self.assertTrue(result['restored'])
            self.assertEqual(prefs,original)


if __name__=='__main__':unittest.main()
