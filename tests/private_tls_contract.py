"""Verify the supplied private TLS gateway on loopback with a process-local test CA."""
import argparse
import hashlib
from datetime import datetime, timedelta, timezone
import http.client
import statistics
import json
import os
from pathlib import Path
import socket
import shutil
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


def measure_health(upstream, tls, trust, output):
    result = {"endpoint":"/health", "host":"loopback", "client_tls":ssl.OPENSSL_VERSION}
    for secure in (False, True):
        connect, fresh, reused = [], [], []
        for n in range(21):
            conn = (http.client.HTTPSConnection("127.0.0.1", tls, context=trust, timeout=10)
                    if secure else http.client.HTTPConnection("127.0.0.1", upstream, timeout=10))
            try:
                start = time.perf_counter_ns()
                conn.connect()
                connected = time.perf_counter_ns()
                sock = conn.sock
                for samples in (fresh, reused):
                    began = time.perf_counter_ns()
                    conn.request("GET", "/health")
                    reply = conn.getresponse()
                    data = reply.read()
                    end = time.perf_counter_ns()
                    if conn.sock is not sock or reply.status != 200 or json.loads(data)["status"] != "healthy":
                        raise AssertionError("Invalid keep-alive measurement")
                    if n:
                        samples.append((end - (start if samples is fresh else began))/1e6)
                if n:
                    connect.append((connected-start)/1e6)
            finally:
                conn.close()
        result["https" if secure else "http"] = {
            name: {"n":len(values), "median_ms":statistics.median(values), "p95_ms":sorted(values)[18]}
            for name,values in (("connect_including_tcp",connect),("fresh_total",fresh),("reused",reused))}
    output.write_text(json.dumps(result,indent=2),encoding="utf8")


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
        base = f"https://127.0.0.1:{tls}" if args.native else f"https://localhost:{tls}"
        env = {k:v for k,v in os.environ.items() if not k.startswith("ALFRED_")}
        env.update(ALFRED_TLS_CERT=str(root/"server.pem"), ALFRED_TLS_KEY=str(root/"server.key"),
                   ALFRED_TLS_HOST="localhost", ALFRED_TLS_BIND="127.0.0.1", ALFRED_TLS_PORT=str(tls),
                   ALFRED_LOOPBACK_PORT=str(upstream), ALFRED_TLS_CLIENT="127.0.0.1",
                   APPDATA=str(root/"caddy-appdata"), LOCALAPPDATA=str(root/"caddy-local"))
        def openssl(*words):
            subprocess.run([args.openssl,*words], cwd=root, check=True, capture_output=True, timeout=30)
        openssl("req","-x509","-newkey","rsa:2048","-nodes","-days","1","-subj","/CN=Alfred QA CA",
                "-keyout","ca.key","-out","ca.pem","-addext","basicConstraints=critical,CA:TRUE")
        openssl("req","-new","-newkey","rsa:2048","-nodes","-subj","/CN=alfred-test.invalid",
                "-keyout","server.key","-out","server.csr")
        (root/"leaf.ext").write_text("subjectAltName="+("IP:127.0.0.1" if args.native else "DNS:localhost")+"\nextendedKeyUsage=serverAuth\n")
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
        cmd("config","init","--offline","--backend",args.backend,"--port",str(upstream))
        admin = cmd("keys","bootstrap")["key"]
        if args.native:
            folder = data/"tls"
            folder.mkdir(exist_ok=True)
            for src,dst in (("ca.pem","ca.crt"),("server.pem","server.crt"),("server.key","server.key")):
                shutil.copyfile(root/src,folder/dst)
            cfgpath = data/"server.json"
            cfg = json.loads(cfgpath.read_text())
            cfg["network"]["https"] = dict(enabled=True,host="127.0.0.1",port=tls,allowed_clients=["127.0.0.1"])
            cfgpath.write_text(json.dumps(cfg))
            def rejects_identity(name):
                result = subprocess.run([args.server,"serve","--data-dir",str(data)],env=env,
                                        capture_output=True,timeout=12)
                check(name,result.returncode != 0 and b"invalid_tls_identity" in result.stderr)
            (folder/"server.key").unlink()
            rejects_identity("missing-key")
            shutil.copyfile(root/"ca.key",folder/"server.key")
            rejects_identity("key-mismatch")
            shutil.copyfile(root/"server.key",folder/"server.key")
            (folder/"server.crt").unlink()
            rejects_identity("missing-cert")
            (root/"wrong.ext").write_text("subjectAltName=IP:127.0.0.2\nextendedKeyUsage=serverAuth\n")
            openssl("x509","-req","-in","server.csr","-CA","ca.pem","-CAkey","ca.key",
                    "-days","1","-extfile","wrong.ext","-out","wrong.pem")
            shutil.copyfile(root/"wrong.pem",folder/"server.crt")
            rejects_identity("server-rejects-wrong-san")
            # Sign the same CSR and SAN on both sides of the validity interval.
            (root/"index.txt").touch()
            (root/"serial").write_text("1000\n")
            (root/"qa.cnf").write_text(
                "[ca]\ndefault_ca=qa\n[qa]\ndatabase=index.txt\nserial=serial\nnew_certs_dir=.\n"
                "certificate=ca.pem\nprivate_key=ca.key\ndefault_md=sha256\npolicy=subject\n"
                "unique_subject=no\n[subject]\ncommonName=supplied\n")
            now = datetime.now(timezone.utc)
            for name, start, end in (("expired", -3, -1), ("not-yet-valid", 1, 3)):
                openssl("ca", "-batch", "-config", "qa.cnf", "-notext", "-in", "server.csr",
                        "-extfile", "leaf.ext", "-out", "dated.pem",
                        "-startdate", (now + timedelta(days=start)).strftime("%y%m%d%H%M%SZ"),
                        "-enddate", (now + timedelta(days=end)).strftime("%y%m%d%H%M%SZ"))
                shutil.copyfile(root/"dated.pem",folder/"server.crt")
                rejects_identity("server-rejects-" + name)
            shutil.copyfile(root/"server.pem",folder/"server.crt")
            openssl("req","-x509","-newkey","rsa:2048","-nodes","-days","1","-subj","/CN=Other QA CA",
                    "-keyout","other.key","-out","other.pem","-addext","basicConstraints=critical,CA:TRUE")
            shutil.copyfile(root/"other.pem",folder/"ca.crt")
            rejects_identity("server-rejects-untrusted-chain")
            shutil.copyfile(root/"ca.pem",folder/"ca.crt")
            with socket.socket() as blocked:
                blocked.bind(("127.0.0.1",tls))
                blocked.listen()
                result = subprocess.run([args.server,"serve","--data-dir",str(data)],env=env,
                                        capture_output=True,timeout=15)
                check("occupied-port",result.returncode != 0 and b"tls_bind_failed" in result.stderr)
        if args.gguf:
            cfgpath = data/"server.json"
            cfg = json.loads(cfgpath.read_text())
            cfg["models"]=[{"id":"local/qa","path":str(args.gguf.resolve(strict=True))}]
            cfg["resources"].update(n_ctx=1024,n_gpu_layers=0 if args.backend=="cpu" else 99,n_threads=2)
            cfgpath.write_text(json.dumps(cfg))
        caddy_args = [args.caddy,"run","--config",args.caddyfile,"--adapter","caddyfile"]
        validate = [args.caddy,"validate","--config",args.caddyfile,"--adapter","caddyfile"]
        if not args.native: subprocess.run(validate,env=env,check=True,capture_output=True,timeout=10)
        with (root/"services.log").open("w") as log:
            server = subprocess.Popen([args.server,"serve","--data-dir",str(data)],env=env,stdout=log,stderr=log)
            gateway = None
            try:
                for allowed in ((True,) if args.native else (True, False)):
                    env["ALFRED_TLS_CLIENT"] = "127.0.0.1" if allowed else "192.0.2.1"
                    if not args.native: gateway = subprocess.Popen(caddy_args,env=env,stdout=log,stderr=log)
                    for _ in range(240):
                        if server.poll() is not None or gateway and gateway.poll() is not None:
                            raise RuntimeError("isolated listener exited")
                        try:
                            if status(base+"/health") == (200 if allowed else 403): break
                        except OSError: pass
                        time.sleep(.25)
                    else: raise TimeoutError("private gateway startup")
                    if allowed:
                        check("trusted-leaf-and-host", status(base+"/health")==200)
                        if args.native:
                            if args.benchmark:
                                measure_health(upstream, tls, trust, args.benchmark)
                            def handshake(context, source="127.0.0.1"):
                                with socket.create_connection(("127.0.0.1",tls),5,(source,0)) as raw:
                                    with context.wrap_socket(raw,server_hostname="127.0.0.1") as channel:
                                        return channel.version()
                            check("tls13",handshake(trust)=="TLSv1.3")
                            for suffix,version in (("10",ssl.TLSVersion.TLSv1),
                                                   ("11",ssl.TLSVersion.TLSv1_1),
                                                   ("12",ssl.TLSVersion.TLSv1_2)):
                                legacy=ssl.create_default_context(cafile=str(root/"ca.pem"))
                                # Allow a real legacy ClientHello only in this disposable test client.
                                legacy.set_ciphers("DEFAULT:@SECLEVEL=0")
                                legacy.minimum_version=legacy.maximum_version=version
                                try: handshake(legacy)
                                except ssl.SSLError as error:
                                    check("reject-tls"+suffix,error.reason=="TLSV1_ALERT_PROTOCOL_VERSION")
                                else: check("reject-tls"+suffix,False)
                            try: handshake(trust,"127.0.0.2")
                            except (ssl.SSLError,ConnectionError): check("deny-peer",True)
                            else: check("deny-peer",False)
                            with socket.create_connection(("127.0.0.1",tls),5) as raw:
                                raw.sendall(b"GET /health HTTP/1.1\r\nHost: localhost\r\n\r\n")
                                try: reply=raw.recv(128)
                                except ConnectionError: reply=b""
                                check("no-plaintext",not reply.startswith(b"HTTP/"))
                        for name,url,ctx in (("untrusted-ca",base,ssl.create_default_context()),
                                              ("wrong-san",base.replace("127.0.0.1","localhost") if args.native else base.replace("localhost","127.0.0.1"),trust)):
                            try:
                                with request(url+"/health",context=ctx): pass
                            except urllib.error.URLError as error:
                                if name == "wrong-san" and not args.native:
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
                        if args.native:
                            # HTTPS with a temporary CA, authorization from a synthetic administrator only.
                            with request(base+"/api/v1/keys",admin,dict(name="qa-transport",
                                    scopes=["models:read","usage:read"],tokens_per_month=1000,
                                    allowed_models=[])) as reply:
                                issued=json.load(reply)
                            key_route=base+"/api/v1/keys/"+issued["id"]
                            check("tls-key-create",status(base+"/api/v1/session",issued["key"])==200)
                            check("tls-keys-denied",status(key_route,reader)==403)
                            def suspend(revision,value):
                                req=urllib.request.Request(key_route,method="PATCH",
                                    data=json.dumps(dict(revision=revision,suspended=value)).encode(),
                                    headers={"Authorization":"Bearer "+admin,"Content-Type":"application/json"})
                                with urllib.request.urlopen(req,context=trust,timeout=10) as reply:
                                    return json.load(reply)["suspended"]
                            check("tls-key-suspend",suspend(1,True) and status(base+"/api/v1/session",issued["key"])==401)
                            check("tls-key-resume",not suspend(2,False) and status(key_route+"/quota",issued["key"])==200)
                            with request(key_route+"/rotate",admin,{}) as reply:
                                renewed=json.load(reply)
                            check("tls-key-rotate",renewed["tokens_per_month"]==1000 and
                                  status(base+"/api/v1/session",issued["key"])==401 and
                                  status(base+"/api/v1/session",renewed["key"])==200)
                            with request(base+"/api/v1/keys/"+renewed["id"]+"/revoke",admin,{}) as reply:
                                check("tls-key-revoke",reply.status==200 and status(base+"/api/v1/session",renewed["key"])==401)
                            with request(key_route+"/audit",admin) as reply:
                                events=reply.read()
                                check("tls-key-audit",b"key.rotated" in events and
                                      all(item["key"].encode() not in events for item in (issued,renewed)))
                            with request(local+"/api/v1/system/status",admin) as reply:
                                cert = json.load(reply)["private_network"]["certificate"]
                            der = ssl.PEM_cert_to_DER_cert((root/"server.pem").read_text())
                            check("active-certificate", cert["sha256"] == hashlib.sha256(der).hexdigest()
                                  and cert["verified_ip_san"] == "127.0.0.1" and cert["state"] == "valid"
                                  and cert["not_before_unix"] <= time.time() < cert["not_after_unix"]
                                  and cert["renewal_due"] is True)
                            def stage(key):
                                req=urllib.request.Request(local+"/api/v1/system/private-network",
                                    data=b'{"enabled":false}',method="PATCH",
                                    headers={"Authorization":"Bearer "+key,"Content-Type":"application/json"})
                                try:
                                    with urllib.request.urlopen(req,timeout=10) as reply:
                                        return reply.status,json.load(reply)
                                except urllib.error.HTTPError as error:
                                    return error.code,{}
                            check("policy-scope",stage(reader)[0]==403)
                            check("disable-next-start",stage(admin)==(200,{"restart_required":True}))
                            check("pending-preserves-session",status(base+"/health")==200)
                        if args.gguf:
                            body={"model":"local/qa","messages":[{"role":"user","content":"Reply OK."}],
                                  "stream":True,"max_completion_tokens":12,"temperature":0}
                            with request(base+"/v1/chat/completions",reader,body) as response:
                                frames=[line.decode("utf8").strip() for line in response if line.startswith(b"data: ")]
                                check("stream",response.headers.get_content_type()=="text/event-stream" and
                                      len(frames)>2 and frames[-1]=="data: [DONE]" and
                                      any('"delta"' in frame for frame in frames[:-1]))
                    else:
                        check("unapproved-peer",status(base+"/v1/models",admin)==403)
                    if gateway:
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
            if args.native:
                check("graceful-stop",server.returncode==0)
                cfg=json.loads(cfgpath.read_text())
                check("disabled-on-disk",cfg["network"]["https"]=={"enabled":False})
                cfg["models"]=[]
                cfgpath.write_text(json.dumps(cfg))
                with subprocess.Popen([args.server,"serve","--data-dir",str(data)],env=env,
                                      stdout=log,stderr=log) as restarted:
                    try:
                        for _ in range(100):
                            if restarted.poll() is not None: raise RuntimeError("local restart failed")
                            try:
                                if status(local+"/health")==200: break
                            except OSError: pass
                            time.sleep(.1)
                        else: raise TimeoutError("local restart")
                        with socket.socket() as test:
                            test.settimeout(3)
                            check("local-only-after-restart",test.connect_ex(("127.0.0.1",tls))!=0)
                        with request(local+"/api/v1/system/stop",admin,{}): pass
                        check("restart-stop",restarted.wait(timeout=15)==0)
                    finally:
                        if restarted.poll() is None: restarted.kill()


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--native",action="store_true")
    parser.add_argument("--benchmark",type=Path)
    parser.add_argument("--backend",choices=["cpu","cuda"],default="cpu")
    parser.add_argument("--caddy",type=Path)
    for name in ("server","openssl","output"):
        parser.add_argument("--"+name,type=Path,required=True)
    parser.add_argument("--caddyfile",type=Path,default=Path(__file__).resolve().parents[1]/"docs/private-network/Caddyfile")
    parser.add_argument("--gguf",type=Path)
    options=parser.parse_args()
    if not options.native and not options.caddy: parser.error("Supply --caddy or --native")
    if options.caddy: options.caddy=options.caddy.resolve(strict=True)
    for name in ("server","openssl","caddyfile"):
        setattr(options,name,getattr(options,name).resolve(strict=True))
    run(options)
