"""Offline catalog synchronization and credential-boundary regressions."""
import copy,sys,unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'scripts'))
from opencode_models import overlay,read_jsonc

def catalog():
 return {'data':[{'id':'local/public-fixture','owned_by':'local','context_length':98304,'max_output_tokens':8192,
  'alfred':{'context':{'recommended_output':512},'capabilities':{'reasoning':'effort','tool_calls':True,'controls':{
   'enable_thinking':{'supported':True},'reasoning_effort':{'supported':True,'values':['none','minimal','low','medium','high','xhigh','max']}}}}}]}

class Overlay(unittest.TestCase):
 def test_v1_temperature_requires_current_sampling_observation(self):
  row=catalog()
  self.assertNotIn('temperature',overlay(row,'alfred','v1')['provider']['alfred']['models']['local/public-fixture'])
  row['data'][0]['alfred']['capabilities']['sampling_defaults']={'temp':'1.000000'}
  model=overlay(row,'alfred','v1')['provider']['alfred']['models']['local/public-fixture']
  self.assertIs(model['temperature'],True)
  self.assertNotIn('options',model) # Capability does not impose a numeric preference.
 def test_invalid_sampling_defaults_do_not_invent_temperature_support(self):
  for value in (None,True,'nan','infinity','invalid',-1,3):
   with self.subTest(value=value):
    row=catalog();row['data'][0]['alfred']['capabilities']['sampling_defaults']={'temp':value}
    self.assertNotIn('temperature',overlay(row,'alfred','v1')['provider']['alfred']['models']['local/public-fixture'])
 def test_fresh_template_variants_survive_unloaded_native_snapshot(self):
  row=catalog();meta=row['data'][0]['alfred'];native=copy.deepcopy(meta['capabilities']['controls'])
  meta['capabilities']=None
  for control in native.values():control.update(supported=False,native=True,detected=True,validation='template_render_verified')
  meta['metadata']={'inspection_current':True,'discovered_controls':native}
  result=overlay(row,'alfred');self.assertEqual({v['id'] for v in result['providers']['alfred']['models']['local/public-fixture']['variants']},
    {'off','on','none','minimal','low','medium','high','xhigh','max'})
  v1=overlay(row,'alfred','v1')['provider']['alfred']['models']['local/public-fixture']
  self.assertTrue(v1['reasoning']);self.assertTrue(v1['variants']['xhigh']['disabled'])
 def test_unknown_or_stale_template_inspection_cannot_advertise_variants(self):
  for current in (False,None):
   row=catalog();meta=row['data'][0]['alfred'];meta['capabilities']=None
   meta['metadata']={'inspection_current':current,'discovered_controls':{'enable_thinking':{'native':True,'detected':True,'validation':'template_render_verified'}}}
   self.assertNotIn('variants',overlay(row,'alfred')['providers']['alfred']['models']['local/public-fixture'])
 def test_v2_native_controls_and_default_compatibility(self):
  result=overlay(catalog(),'alfred');model=result['providers']['alfred']['models']['local/public-fixture']
  variants={v['id']:v['body'] for v in model['variants']}
  self.assertEqual(variants['off'],{'enable_thinking':False})
  self.assertEqual(variants['xhigh'],{'reasoning_effort':'xhigh','enable_thinking':True})
  self.assertEqual(model['limit'],{'context':98304,'output':8192})
 def test_v1_only_wire_verified_levels_and_boolean_controls(self):
  result=overlay(catalog(),'alfred','v1');model=result['provider']['alfred']['models']['local/public-fixture']
  self.assertEqual(model['variants']['high'],{'reasoning_effort':'high','enable_thinking':True})
  self.assertEqual(model['variants']['on'],{'enable_thinking':True})
  self.assertTrue(model['variants']['xhigh']['disabled'])
  self.assertEqual(model['interleaved'],{'field':'reasoning_content'})
 def test_jsonc_comments_trailing_commas_and_literal_punctuation(self):
  self.assertEqual(read_jsonc('''{/*public*/"url":"https://example.invalid/a//b", // comment
   "literal":",}","items":[1,],}'''),{'url':'https://example.invalid/a//b','literal':',}','items':[1]})
 def test_prune_preserves_foreign_provider_and_user_settings(self):
  base={'providers':{'other':{'settings':{'apiKey':'{env:OTHER_KEY}'},'models':{'foreign':{'limit':{'context':4096}}}},
   'alfred':{'settings':{'baseURL':'http://127.0.0.1:8080/v1','apiKey':'{env:ALFRED_KEY}'},'models':{
    'local/deleted':{},'local/public-fixture':{'settings':{'temperature':0.4},'variants':[{'id':'custom','body':{'temperature':0.2}}]}}}}}
  before=copy.deepcopy(base);result=overlay(catalog(),'alfred',base=base,prune=True)
  self.assertEqual(base,before);self.assertEqual(result['providers']['other'],base['providers']['other'])
  target=result['providers']['alfred'];self.assertEqual(target['settings'],base['providers']['alfred']['settings'])
  self.assertNotIn('local/deleted',target['models'])
  self.assertEqual(target['models']['local/public-fixture']['settings'],{'temperature':0.4})
  self.assertEqual(overlay(catalog(),'alfred',base=result,prune=True),result)
 def test_lost_capabilities_remove_generated_variants(self):
  initial=overlay(catalog(),'alfred');changed=catalog();changed['data'][0]['alfred']['capabilities']={'reasoning':'unavailable','tool_calls':False,'controls':{}}
  result=overlay(changed,'alfred',base=initial,prune=True)
  self.assertNotIn('variants',result['providers']['alfred']['models']['local/public-fixture'])
  self.assertNotIn('compatibility',result['providers']['alfred']['models']['local/public-fixture'])
 def test_removing_last_model_can_prune_without_touching_others(self):
  base=overlay(catalog(),'alfred');base['providers']['other']={'models':{'foreign':{}}}
  result=overlay({'data':[]},'alfred',base=base,prune=True)
  self.assertEqual(result['providers']['alfred']['models'],{})
  self.assertEqual(result['providers']['other'],base['providers']['other'])
 def test_literal_keys_or_auth_headers_are_never_exported(self):
  for field,value in [('apiKey','private-fixture-value'),('headers',{'Authorization':'Bearer private-fixture-value'}),('headers',{'X-Auth':'private-fixture-value'})]:
   with self.assertRaisesRegex(ValueError,'literal credentials'):
    overlay(catalog(),'alfred',base={'providers':{'other':{'settings':{field:value}}}})
 def test_unknown_major_format_and_variant_injection_rejected(self):
  with self.assertRaises(ValueError):overlay(catalog(),'alfred','v1',base={'providers':{}})
  bad=catalog();bad['data'][0]['id']='local/name#private'
  with self.assertRaises(ValueError):overlay(bad,'alfred')
 def test_url_credentials_never_exported(self):
  for url in ['https://public:private@example.invalid/v1','https://example.invalid/v1?api_key=private','https://example.invalid/v1#private']:
   with self.assertRaisesRegex(ValueError,'URL credentials'):
    overlay(catalog(),'alfred',base={'providers':{'other':{'settings':{'baseURL':url}}}})

if __name__=='__main__':unittest.main()
