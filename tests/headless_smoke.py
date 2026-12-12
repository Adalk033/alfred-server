"""Standalone empty registry smoke; no weights, Desktop, CLI, DNS or CUDA required."""
import hashlib, json, socket, subprocess, sys, tempfile, time, urllib.request, urllib.error
from pathlib import Path
exe=Path(sys.argv[1]).resolve();root=Path(tempfile.mkdtemp(prefix='alfred-headless-'))
token=json.loads(subprocess.check_output([str(exe),'keys','bootstrap','--data-dir',str(root)],text=True))['key']
with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
with open(root/'process.log','w',encoding='utf8') as log:
    child=subprocess.Popen([str(exe),'serve','--data-dir',str(root),'--backend','cpu','--offline','--port',str(port)],stdout=log,stderr=log,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
    try:
        base=f'http://127.0.0.1:{port}'
        for _ in range(100):
            try:
                with urllib.request.urlopen(base+'/health',timeout=1):break
            except OSError:time.sleep(.05)
        def get(path,body=None):
            request=urllib.request.Request(base+path,data=None if body is None else json.dumps(body).encode(),headers={'Authorization':'Bearer '+token,'Content-Type':'application/json'})
            with urllib.request.urlopen(request,timeout=5) as response:return json.load(response)
        assert get('/v1/models')=={'object':'list','data':[]}
        status = get('/api/v1/system/status')
        assert status['backend']=='cpu'
        if sys.platform in ('win32', 'linux'):
            assert status['binary_sha256'].lower() == hashlib.sha256(exe.read_bytes()).hexdigest()
        assert get('/api/v1/usage')['summary']['requests']==0
        assert get('/api/v1/system/status')['offline'] is True
        get('/api/v1/system/stop',{});assert child.wait(timeout=10)==0
    finally:
        if child.poll() is None:child.terminate();child.wait(timeout=10)
print('PASS: independent CPU Server starts offline, authenticates, lists empty models, reports usage and stops cleanly')
