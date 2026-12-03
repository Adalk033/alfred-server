"""Opt-in real CLI agent fixtures against Server v1. All workspaces and keys are temporary."""
import argparse, json, os, socket, subprocess, tempfile, time, urllib.request
from pathlib import Path
parser=argparse.ArgumentParser();parser.add_argument('--server',required=True,type=Path);parser.add_argument('--cli',required=True,type=Path)
parser.add_argument('--output',required=True,type=Path);parser.add_argument('--repetitions',type=int,default=3)
parser.add_argument('--context',type=int,default=8192);parser.add_argument('--max-tokens',type=int,default=1536)
parser.add_argument('--fixtures',choices=['all','nexus','programming','recovery'],default='all')
parser.add_argument('--turns',type=int,default=8);parser.add_argument('--resume-report',type=Path)
args=parser.parse_args();exe=args.server.resolve();cli=args.cli.resolve();output=args.output.resolve()
root=Path(tempfile.mkdtemp(prefix='alfred-agent-v1-'));env=dict(os.environ)
env['PATH']='C:/Program Files/NVIDIA GPU Computing Toolkit/CUDA/v13.5/bin/x64;'+env['PATH']
subprocess.run([str(exe),'config','init','--data-dir',str(root/'server'),'--backend','cuda','--offline'],env=env,check=True,capture_output=True)
config_path=root/'server/server.json'
if not config_path.exists():config_path=root/'server/config.json'
config=json.loads(config_path.read_text());config['resources']['n_ctx']=args.context;config['sampling']['max_completion_tokens']=args.max_tokens
config['limits']['request_timeout_seconds']=180;config_path.write_text(json.dumps(config))
admin=json.loads(subprocess.check_output([str(exe),'keys','bootstrap','--data-dir',str(root/'server')],env=env,text=True))
with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
base=f'http://127.0.0.1:{port}';models={'local/inkling-agent':'Inkling-2-Mini-UD-IQ1_S.gguf','local/qwen-agent':'Qwen3.5-9B-Q5_K_M.gguf'}
def api(route,key,body=None):
    request=urllib.request.Request(base+route,data=None if body is None else json.dumps(body).encode(),headers={'Authorization':'Bearer '+key,'Content-Type':'application/json'})
    with urllib.request.urlopen(request,timeout=240) as response:return json.load(response)
report={'schema_version':1,'context_tokens':args.context,'max_tokens':args.max_tokens,'fixtures':args.fixtures,'turns':args.turns,'runs':[],'workspace_root':str(root)}
source_report=json.loads(args.resume_report.read_text(encoding='utf-8')) if args.resume_report else None
if source_report:report['resumed_report']=str(args.resume_report.resolve())
node=subprocess.check_output(['node','-p','process.execPath'],text=True).strip()
checker="const a=require('node:assert/strict');import(require('node:url').pathToFileURL(require('node:path').resolve('solution.mjs')).href).then(m=>{let v=[3,1,3,2];a.deepEqual(m.uniqueSorted(v),[1,2,3]);a.deepEqual(v,[3,1,3,2]);a.deepEqual(m.uniqueSorted([]),[])})"
policy=root/'policy.json';policy.write_text(json.dumps({'allowEdits':True,'commands':{'check-solution':{'command':[node,'-e',checker],'verification':True,'timeoutSeconds':10}}}))
agent_config=root/'agent.json';agent_config.write_text(json.dumps({'turns':args.turns,'timeout':600,'inferenceTimeout':180,'recovery':2,'toolset':'compact','autoVerify':'required'}))
no_recovery=root/'no-recovery.json';no_recovery.write_text(json.dumps({'turns':2,'timeout':120,'inferenceTimeout':90,'recovery':0,'toolset':'compact'}))
evaluator=root/'evaluate.mjs';evaluator.write_text("""import{readFile}from'node:fs/promises';import{pathToFileURL}from'node:url';
const {inspectHtml}=await import(pathToFileURL(process.argv[2]));const {options}=await import(pathToFileURL(process.argv[3]));
const html=await readFile(process.argv[4],'utf8');const findings=inspectHtml(html,options);
if(!/how (?:it )?works/i.test(html))findings.push('Missing how-it-works explanation');
console.log(JSON.stringify({findings}));process.exitCode=findings.length?1:0;
""")
nexus='Create an index.html file for a modern landing page called "Nexus", a fictional productivity platform. Use semantic HTML5, English content, and embedded CSS. Include a minimalist navigation bar, a hero section with a bold headline and call-to-action button, three feature cards, a section explaining how it works, and a simple footer. Use a dark theme, modern typography, subtle gradients, rounded corners, generous spacing, smooth transitions, and hover effects. Make the layout fully responsive for desktop and mobile devices. Use only static content, HTML, and CSS. Do not use images, icons, JavaScript, external libraries, frameworks, or external resources. Keep everything inside a single index.html file and save it in the current directory. Use class feature-card on each of the three feature cards so the count is mechanically verifiable.'
programming='Create solution.mjs exporting a function uniqueSorted(values) that returns the unique numeric values sorted ascending without mutating the input array. Do not change other files. Run the authorized check-solution verification and report its result.'
def run_cli(workspace,model,key,objective=None,resume=None,tokens=None,cfg=None,seed=1234,state_dir=None):
    if tokens is None:tokens=args.max_tokens
    run_env={**env,'ALFRED_BASE_URL':base+'/v1','ALFRED_API_KEY':key,'ALFRED_MODEL':model,'ALFRED_MAX_TOKENS':str(tokens),'ALFRED_TEMPERATURE':'.2','ALFRED_SEED':str(seed),'ALFRED_CLI_STATE_DIR':str(state_dir or root/'cli-state')}
    command=['node',str(cli),'resume',resume] if resume else ['node',str(cli),'run']
    command+=['--json','--unattended','--policy',str(policy),'--config',str(cfg or agent_config)]
    if objective is not None:command+=['--',objective]
    result=subprocess.run(command,cwd=workspace,env=run_env,text=True,encoding='utf8',capture_output=True,timeout=650)
    try:value=json.loads(result.stdout)
    except Exception:value={'stdout':result.stdout[-3000:]}
    return {'exit_code':result.returncode,'report':value,'stderr':result.stderr[-5000:]}
def save():output.write_text(json.dumps(report,indent=2,ensure_ascii=False),encoding='utf8')
def evaluate(workspace,name):
    artifacts=[path.name for path in workspace.iterdir() if path.name!='.git']
    command=['node',str(evaluator),str(cli.parent/'verifiers/html.js'),str(cli.parents[1]/'test/fixtures/nexus.js'),str(workspace/'index.html')] if name=='nexus' else [node,'-e',checker]
    result=subprocess.run(command,cwd=workspace,env=env,capture_output=True,text=True,timeout=15)
    detail=json.loads(result.stdout) if name=='nexus' and result.stdout.strip() else {'exit_code':result.returncode,'stderr':result.stderr[-1500:]}
    return {'artifacts':artifacts,'evaluation':detail,'artifact_pass':result.returncode==0 and artifacts==(['index.html'] if name=='nexus' else ['solution.mjs'])}
log=open(str(output)+'.server.log','w',encoding='utf8');command=[str(exe),'serve','--data-dir',str(root/'server'),'--port',str(port)]
for model,name in models.items():command+=['--model',model+'='+str(Path(os.environ['APPDATA'])/'Alfred/models'/name)]
child=subprocess.Popen(command,env=env,stdout=log,stderr=log,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
try:
    for _ in range(600):
        try:api('/v1/models',admin['key']);break
        except OSError:time.sleep(.1)
    key=api('/api/v1/keys',admin['key'],{'name':'agent fixture','scopes':['inference:execute','models:read','usage:read'],'rpm':10000})['key']
    for model in models:
        if source_report:
            source_root=Path(source_report['workspace_root'])
            for prior in source_report['runs']:
                if prior['model']!=model or prior['fixture']!='nexus' or (prior.get('artifact_pass') and prior.get('exit_code')==0):continue
                repetition=prior['repetition'];workspace=source_root/(model.split('/')[1]+'-nexus-'+str(repetition))
                row={'model':model,'fixture':'nexus-resume','repetition':repetition,'prior_result':prior.get('report',{}).get('result')}
                started=time.perf_counter()
                try:
                    row.update(run_cli(workspace,model,key,resume=prior['report']['session'],seed=1234+repetition,state_dir=source_root/'cli-state'))
                    row.update(evaluate(workspace,'nexus'))
                except Exception as error:row.update({'error':str(error),'artifact_pass':False})
                row['elapsed_ms']=(time.perf_counter()-started)*1000;report['runs'].append(row);save();print(model,'nexus-resume',repetition,row.get('exit_code'),row['artifact_pass'],flush=True)
            continue
        for repetition in range(args.repetitions):
            for name,objective in [('nexus',nexus),('programming',programming)]:
                if args.fixtures!='all' and args.fixtures!=name:continue
                workspace=root/(model.split('/')[1]+'-'+name+'-'+str(repetition));workspace.mkdir();subprocess.run(['git','init','--quiet',str(workspace)],check=True)
                started=time.perf_counter();row={'model':model,'fixture':name,'repetition':repetition,'seed':1234+repetition}
                try:
                    row.update(run_cli(workspace,model,key,objective,seed=1234+repetition));row['artifacts']=[path.name for path in workspace.iterdir() if path.name!='.git']
                    if name=='nexus':
                        evaluated=subprocess.run(['node',str(evaluator),str(cli.parent/'verifiers/html.js'),str(cli.parents[1]/'test/fixtures/nexus.js'),str(workspace/'index.html')],capture_output=True,text=True,timeout=15)
                        row['evaluation']=json.loads(evaluated.stdout) if evaluated.stdout.strip() else {'error':evaluated.stderr[-1500:]};row['artifact_pass']=evaluated.returncode==0 and row['artifacts']==['index.html']
                    else:
                        evaluated=subprocess.run([node,'-e',checker],cwd=workspace,env=env,capture_output=True,text=True,timeout=15)
                        row['evaluation']={'exit_code':evaluated.returncode,'stderr':evaluated.stderr[-1500:]};row['artifact_pass']=evaluated.returncode==0 and row['artifacts']==['solution.mjs']
                except Exception as error:row['error']=str(error);row['artifact_pass']=False
                row['elapsed_ms']=(time.perf_counter()-started)*1000;report['runs'].append(row);save();print(model,name,repetition,row.get('exit_code'),row['artifact_pass'],flush=True)
        if args.fixtures not in ['all','recovery']:continue
        workspace=root/(model.split('/')[1]+'-resume');workspace.mkdir();subprocess.run(['git','init','--quiet',str(workspace)],check=True)
        row={'model':model,'fixture':'real-truncation-resume'}
        try:
            first=run_cli(workspace,model,key,'Create resume.txt containing exactly recovered once. Do not change other files.',tokens=1,cfg=no_recovery)
            row['first']=first;assert first['report'].get('result')=='truncation' and not (workspace/'resume.txt').exists()
            resumed=run_cli(workspace,model,key,resume=first['report']['session'],tokens=768);row['resumed']=resumed
            # A plain text task has no declared semantic verifier. Exit 4 is the
            # client's honest unverified result, not a transport/recovery failure.
            assert resumed['exit_code'] in [0,4] and (workspace/'resume.txt').read_text().strip()=='recovered once'
            if resumed['exit_code']==4:assert resumed['report']['result']=='unverified'
            journal=[json.loads(line) for line in Path(resumed['report']['journal']).read_text().splitlines()]
            row['confirmed_file_writes']=sum(item.get('event')=='edit-applied' for item in journal)
            assert row['confirmed_file_writes']==1,'Recovery repeated the file edit'
            assert [path.name for path in workspace.iterdir() if path.name!='.git']==['resume.txt'];row['artifact_pass']=True
        except Exception as error:row.update({'artifact_pass':False,'error':str(error)})
        report['runs'].append(row);save();print(model,'real-truncation-resume',row['artifact_pass'],flush=True)
    report['usage_summary']=api('/api/v1/usage',key)['summary'];save()
finally:
    try:api('/api/v1/system/stop',admin['key'],{});child.wait(timeout=25)
    except Exception:child.terminate();child.wait(timeout=15)
    save();log.close()
print(json.dumps({'runs':len(report['runs']),'artifact_pass':sum(row.get('artifact_pass',False) for row in report['runs'])}))
