"""Repeated real GGUF QA through the neutral API. No remote provider, no model download."""
from model_paths import existing_models_dir
import argparse, ast, hashlib, json, os, socket, subprocess, tempfile, time, urllib.request
from pathlib import Path
from openai import OpenAI
parser=argparse.ArgumentParser();parser.add_argument('--server',required=True,type=Path);parser.add_argument('--output',required=True,type=Path)
parser.add_argument('--max-tokens',type=int,default=128)
args=parser.parse_args();exe=args.server.resolve();output=args.output.resolve();root=Path(tempfile.mkdtemp(prefix='alfred-final-inference-'))
env=dict(os.environ);env['PATH']='C:/Program Files/NVIDIA GPU Computing Toolkit/CUDA/v13.5/bin/x64;'+env['PATH']
admin=json.loads(subprocess.check_output([str(exe),'keys','bootstrap','--data-dir',str(root)],env=env,text=True))
with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
base=f'http://127.0.0.1:{port}';models={'local/inkling-final':'Inkling-2-Mini-UD-IQ1_S.gguf','local/qwen-final':'Qwen3.5-9B-Q5_K_M.gguf'}
report={'schema_version':1,'interface':'neutral /v1','backend_sha256':hashlib.sha256(exe.read_bytes()).hexdigest(),
    'config':{'n_ctx':4096,'n_gpu_layers':99,'n_batch':512,'n_ubatch':256,'seed':1234,'temperature':.2,'max_tokens':args.max_tokens},'runs':[]}
def api(path,key,body=None):
    request=urllib.request.Request(base+path,data=None if body is None else json.dumps(body).encode(),headers={'Authorization':'Bearer '+key,'Content-Type':'application/json'})
    with urllib.request.urlopen(request,timeout=240) as response:return json.load(response)
def gpu():
    try:
        result=subprocess.run(['nvidia-smi','--query-gpu=name,driver_version,memory.total,memory.used,utilization.gpu,temperature.gpu,clocks.current.graphics,power.draw','--format=csv,noheader,nounits'],capture_output=True,text=True,timeout=5)
        return {'utc':time.strftime('%Y-%m-%dT%H:%M:%SZ',time.gmtime()),'raw':result.stdout.strip(),'exit_code':result.returncode}
    except Exception:return None
log=open(str(output)+'.server.log','w',encoding='utf8');command=[str(exe),'serve','--data-dir',str(root),'--port',str(port),'--backend','cuda','--offline']
for model,name in models.items():command+=['--model',model+'='+str(existing_models_dir()/name)]
child=subprocess.Popen(command,env=env,stdout=log,stderr=log,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
def validate(name,text):
    if name=='json':return json.loads(text)=={'ready':True,'items':[1,2,3]}
    if name=='python':
        tree=ast.parse(text)
        assert len(tree.body)==1 and isinstance(tree.body[0],ast.FunctionDef)
        assert not any(isinstance(node,(ast.Call,ast.Import,ast.ImportFrom,ast.Attribute)) for node in ast.walk(tree))
        scope={'__builtins__':{}};exec(compile(tree,'fixture','exec'),scope);return scope['add'](2,3)==5 and scope['add'](-1,1)==0
    if name=='html':return '<h1>Ready</h1>' in text and '<html' in text.lower() and '```' not in text
    if name=='greeting-es':return 'hola' in text.lower()
    if name=='greeting-en':return 'hello' in text.lower() or 'hi' in text.lower()
    return bool(text.strip())
fixtures=[('greeting-en','Reply in English with one short sentence: hello.'),('greeting-es','Responde en español con una sola frase corta: hola.'),
    ('json','Return only valid JSON, without markdown: {"ready":true,"items":[1,2,3]}.'),
    ('python','Write only Python source, no Markdown: def add(a, b) that returns a + b.'),
    ('html','Return only a minimal complete HTML5 document, no Markdown. Include <h1>Ready</h1> and a title.'),
    ('long-context','Reference:\n'+'Hash tables resolve collisions by chaining or probing.\n'*40+'\nSummarize in one English sentence.')]
try:
    for _ in range(600):
        try:api('/v1/models',admin['key']);break
        except OSError:time.sleep(.1)
    client=OpenAI(base_url=base+'/v1',api_key=admin['key'],timeout=240,max_retries=0)
    report['gpu_before']=gpu()
    for model in models:
        for repetition in range(3):
            for name,prompt in fixtures:
                started=time.perf_counter();row={'model':model,'case':name,'repetition':repetition,'seed':1234}
                try:
                    result=client.chat.completions.create(model=model,messages=[{'role':'user','content':prompt}],seed=1234,temperature=.2,max_tokens=args.max_tokens)
                    row.update({'protocol_pass':True,'finish_reason':result.choices[0].finish_reason,'text':result.choices[0].message.content,'usage':result.usage.model_dump(),'request_id':result.id})
                    try:row['quality_pass']=validate(name,result.choices[0].message.content or '')
                    except Exception:row['quality_pass']=False
                    usage=api('/api/v1/usage?limit=1000',admin['key'])['data']
                    row['engine_metrics']=next(item['metrics'] for item in usage if item['request_id']==result.id)
                except Exception as error:row.update({'protocol_pass':False,'error':str(error)})
                row['http_duration_ms']=(time.perf_counter()-started)*1000;report['runs'].append(row)
                output.write_text(json.dumps(report,indent=2,ensure_ascii=False),encoding='utf8');print(model,name,repetition,row.get('finish_reason',row.get('error')),flush=True)
        directed=[]
        def record(name,work):
            try:detail=work();directed.append({'case':name,'status':'PASS','detail':detail})
            except Exception as error:directed.append({'case':name,'status':'FAIL','error':str(error)})
        def seed_zero():
            options={'model':model,'messages':[{'role':'user','content':'Invent a short name for a fictional blue bird.'}],'seed':0,'temperature':.8,'max_tokens':96}
            first=client.chat.completions.create(**options);second=client.chat.completions.create(**options)
            assert first.choices[0].message.content==second.choices[0].message.content and first.usage.completion_tokens==second.usage.completion_tokens
            return {'identical_outputs':True,'completion_tokens':first.usage.completion_tokens}
        record('seed-zero-repeatability',seed_zero)
        def truncation():
            result=client.chat.completions.create(model=model,messages=[{'role':'user','content':'Write a long explanation of hash tables.'}],max_tokens=1,seed=0)
            assert result.choices[0].finish_reason=='length' and result.usage.completion_tokens==1
            return {'finish_reason':'length','actual_completion_tokens':1}
        record('real-one-token-truncation',truncation)
        def stops():
            result=client.chat.completions.create(model=model,messages=[{'role':'user','content':'Reply with exactly the word ready.'}],max_tokens=128,temperature=0,stop=['ready','Ready'])
            assert 'ready' not in (result.choices[0].message.content or '').lower()
            return {'finish_reason':result.choices[0].finish_reason,'usage':result.usage.model_dump()}
        record('caller-stop-sequences',stops)
        report.setdefault('directed',{})[model]=directed;report.setdefault('gpu_after_model',{})[model]=gpu()
        output.write_text(json.dumps(report,indent=2,ensure_ascii=False),encoding='utf8')
finally:
    try:api('/api/v1/system/stop',admin['key'],{});child.wait(timeout=20)
    except Exception:child.terminate();child.wait(timeout=15)
    report['gpu_after']=gpu();output.write_text(json.dumps(report,indent=2,ensure_ascii=False),encoding='utf8');log.close()
print(json.dumps({'runs':len(report['runs']),'protocol_pass':sum(row.get('protocol_pass',False) for row in report['runs']),'quality_pass':sum(row.get('quality_pass',False) for row in report['runs'])}))
