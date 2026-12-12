"""Verify the supplied private TLS gateway on loopback with a process-local test CA."""
import argparse
import json
import os
from pathlib import Path
import socket
import ssl
import subprocess
import tempfile
import time
import urllib.error
import urllib.request


def port():
    with socket.socket() as listener:
        listener.bind(("127.0.0.1", 0))
        return listener.getsockname()[1]


def run(args):
    cases = []
    def check(name, ok):
        cases.append({"case": name, "passed": bool(ok)})
        args.output.write_text(json.dumps(cases, indent=2), encoding="utf8")
        if not ok:
            raise AssertionError(name)

    with tempfile.TemporaryDirectory(prefix="alfred-tls-") as directory:
        root = Path(directory)
        data = root / "server"
        upstream, tls = port(), port()
        while upstream == tls:
            tls = port()
        local = f"http://127.0.0.1:{upstream}"
        base = f"https://localhost:{tls}"
        env = {k:v for k,v in os.environ.items() if not k.startswith("ALFRED_")}
        env.update(ALFRED_TLS_CERT=str(root/"server.pem"), ALFRED_TLS_KEY=str(root/"server.key"),
                   ALFRED_TLS_HOST="localhost", ALFRED_TLS_BIND="127.0.0.1", ALFRED_TLS_PORT=str(tls),
                   ALFRED_LOOPBACK_PORT=str(upstream), ALFRED_TLS_CLIENT="127.0.0.1",
                   APPDATA=str(root/"caddy-appdata"), LOCALAPPDATA=str(root/"caddy-local"))
        def openssl(*words):
            subprocess.run([args.openssl,*words], cwd=root, check=True, capture_output=True, timeout=30)
        openssl("req","-x509","-newkey","rsa:2048","-nodes","-days","1","-subj","/CN=Alfred QA CA",
                "-keyout","ca.key","-out","ca.pem","-addext","basicConstraints=critical,CA:TRUE")
        openssl("req","-new","-newkey","rsa:2048","-nodes","-subj","/CN=localhost",
                "-keyout","server.key","-out","server.csr")
        (root/"leaf.ext").write_text("subjectAltName=DNS:localhost\nextendedKeyUsage=serverAuth\n")
        openssl("x509","-req","-in","server.csr","-CA","ca.pem","-CAkey","ca.key","-CAcreateserial",
                "-days","1","-extfile","leaf.ext","-out","server.pem")
        trust = ssl.create_default_context(cafile=str(root/"ca.pem"))
        def request(url, key=None, body=None, context=trust):
            req = urllib.request.Request(url,data=json.dumps(body).encode() if body is not None else None,
                headers={"Content-Type":"application/json", **({"Authorization":"Bearer "+key} if key else {})})
            return urllib.request.urlopen(req,context=context,timeout=120)
        def status(url, key=None):
            try:
                with request(url, key) as response: return response.status
            except urllib.error.HTTPError as error: return error.code
        def cmd(*words):
            return json.loads(subprocess.check_output([args.server,*words,"--data-dir",str(data)], env=env, timeout=60))
        cmd("config","init","--offline","--backend","cpu","--port",str(upstream))
        admin = cmd("keys","bootstrap")["key"]
        if args.gguf:
            cfgpath = data/"server.json"
            cfg = json.loads(cfgpath.read_text())
            cfg["models"]=[{"id":"local/qa","path":str(args.gguf.resolve(strict=True))}]
            cfg["resources"].update(n_ctx=1024,n_gpu_layers=0,n_threads=2)
            cfgpath.write_text(json.dumps(cfg))
        caddy_args = [args.caddy,"run","--config",args.caddyfile,"--adapter","caddyfile"]
        validate = [args.caddy,"validate","--config",args.caddyfile,"--adapter","caddyfile"]
        subprocess.run(validate,env=env,check=True,capture_output=True,timeout=10)
        with (root/"services.log").open("w") as log:
            server = subprocess.Popen([args.server,"serve","--data-dir",str(data)],env=env,stdout=log,stderr=log)
            gateway = None
            try:
                for allowed in (True, False):
                    env["ALFRED_TLS_CLIENT"] = "127.0.0.1" if allowed else "192.0.2.1"
                    gateway = subprocess.Popen(caddy_args,env=env,stdout=log,stderr=log)
                    for _ in range(240):
                        if server.poll() is not None or gateway.poll() is not None:
                            raise RuntimeError("isolated listener exited")
                        try:
                            if status(base+"/health") == (200 if allowed else 403): break
                        except OSError: pass
                        time.sleep(.25)
                    else: raise TimeoutError("private gateway startup")
                    if allowed:
                        check("trusted-leaf-and-host", status(base+"/health")==200)
                        for name,url,ctx in (("untrusted-ca",base,ssl.create_default_context()),
                                              ("wrong-san",base.replace("localhost","127.0.0.1"),trust)):
                            try:
                                with request(url+"/health",context=ctx): pass
                            except urllib.error.URLError as error:
                                if name == "wrong-san":
                                    # A server may reject the SNI before sending its certificate.
                                    verified = subprocess.run([args.openssl, "verify", "-CAfile", "ca.pem",
                                        "-verify_ip", "127.0.0.1", "server.pem"], cwd=root, capture_output=True)
                                    check(name, isinstance(error.reason, ssl.SSLError) and verified.returncode != 0
                                          and b"IP address mismatch" in verified.stderr)
                                else:
                                    check(name,isinstance(error.reason,ssl.SSLCertVerificationError))
                            else: check(name,False)
                        check("unauthenticated",status(base+"/v1/models")==401)
                        with request(local+"/api/v1/keys",admin,{"name":"tls-reader","scopes":["models:read","inference:execute"]}) as response:
                            reader=json.load(response)["key"]
                        check("bearer-models",status(base+"/v1/models",reader)==200)
                        check("admin-scope-enforced",status(base+"/api/v1/system/status",reader)==403)
                        if args.gguf:
                            body={"model":"local/qa","messages":[{"role":"user","content":"Reply OK."}],
                                  "stream":True,"max_completion_tokens":12,"temperature":0}
                            with request(base+"/v1/chat/completions",reader,body) as response:
                                events=response.read()
                                check("stream",response.headers.get_content_type()=="text/event-stream" and b"[DONE]" in events and b'"delta"' in events)
                    else:
                        check("unapproved-peer",status(base+"/v1/models",admin)==403)
                    gateway.terminate()
                    gateway.wait(timeout=10)
                    gateway=None
            finally:
                if gateway is not None and gateway.poll() is None:
                    gateway.terminate()
                    gateway.wait(timeout=10)
                if server.poll() is None:
                    try:
                        with request(local+"/api/v1/system/stop",admin,{}): pass
                        server.wait(timeout=15)
                    finally:
                        if server.poll() is None:
                            server.kill()
                            server.wait(timeout=10)


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ("server","caddy","openssl","output"):
        parser.add_argument("--"+name,type=Path,required=True)
    parser.add_argument("--caddyfile",type=Path,default=Path(__file__).resolve().parents[1]/"docs/private-network/Caddyfile")
    parser.add_argument("--gguf",type=Path)
    options=parser.parse_args()
    for name in ("server","caddy","openssl","caddyfile"):
        setattr(options,name,getattr(options,name).resolve(strict=True))
    run(options)
