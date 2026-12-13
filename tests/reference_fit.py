"""Isolated conventional llama-server comparison. No Studio process or downloads."""
import json, secrets, socket, subprocess, sys, time, urllib.request
from pathlib import Path
from advanced_inference_validation import fixture, evaluate_quality, sha256
from tempfile import TemporaryDirectory

exe, models, output = map(Path, sys.argv[1:])
rows = []
binary = sha256(exe)
if output.exists():
    raise FileExistsError(output)
for pattern in ('Qwen4*00001', 'gpt-oss', 'Inkling', 'Qwen3.5', 'Llama', 'gemma', 'Mistral'):
    model, = models.rglob(pattern + '*.gguf')
    with TemporaryDirectory() as root:
        with socket.socket() as sock:
            sock.bind(('127.0.0.1', 0))
            port = sock.getsockname()[1]
        token = secrets.token_hex(32)
        key = Path(root)/'key'
        key.write_text(token)
        args = ['--verbosity','4','--fit','on','--fit-ctx','8192','--fit-target','512','-np','1','-ctk','f16','-ctv','f16','-b','512','-ub','256']
        row = dict(model=model.name, args=args, binary_sha256=binary)
        rows.append(row)
        def call(path, payload=None):
            req = urllib.request.Request(f'http://127.0.0.1:{port}/'+path,
                json.dumps(payload).encode() if payload else None,
                {'Authorization':'Bearer '+token,'Content-Type':'application/json'})
            with urllib.request.urlopen(req, timeout=90) as res:
                return json.load(res)
        log = Path(root)/'run.log'
        with log.open('wb') as stream:
            proc = subprocess.Popen([exe,'-m',model,'--host','127.0.0.1','--port',str(port),'--api-key-file',key,*args],
                                    stdout=stream,stderr=stream)
            try:
                for _ in range(600):
                    if proc.poll() is not None:
                        raise RuntimeError('exit')
                    try:
                        call('health')
                        break
                    except OSError:
                        time.sleep(.25)
                row['context'] = call('props')['default_generation_settings']['n_ctx']
                prompt, expected = fixture(50, 'retrieval')
                start = time.monotonic()
                result = call('v1/chat/completions', dict(model='local',messages=[dict(role='user',content=prompt)],
                    seed=1234,temperature=0,max_tokens=192,chat_template_kwargs=dict(enable_thinking=False)))
                row.update(seconds=time.monotonic()-start,timings=result.get('timings'),usage=result.get('usage'),
                           exact=evaluate_quality(result,expected)['status'])
            except Exception as exc:
                row['error'] = type(exc).__name__
            finally:
                proc.terminate()
                proc.wait(20)
        lines = log.read_text(errors='replace').splitlines()
        row['allocation'] = [line.replace(token,'[redacted]') for line in lines
            if any(s in line for s in ('buffer size','offloaded ', 'n_ctx_train','n_ctx_per_seq','available memory','error:')) and 'key' not in line.lower()][-22:]
        output.write_text(json.dumps(rows,indent=2))
        print(pattern,row.get('context'),row.get('error'),flush=True)
