"""Test wire-level field presence and redaction using only synthetic fixtures."""
from contextlib import redirect_stdout
from io import StringIO
import json
import subprocess
import threading
from client_capture import HTTPServer, Fixture, MODEL
from openai import OpenAI, __version__

out = StringIO()
with HTTPServer(('127.0.0.1',0),Fixture) as server, redirect_stdout(out):
    url = f'http://127.0.0.1:{server.server_port}/v1'
    worker = threading.Thread(target=server.serve_forever,daemon=True)
    worker.start()
    try:
        with OpenAI(base_url=url,api_key='private-fixture',max_retries=0,timeout=10) as sdk:
            assert sdk.models.list().data[0].id==MODEL
            list(sdk.chat.completions.create(model=MODEL,stream=True,
                 messages=[dict(role='user',content='private-fixture')],
                 max_completion_tokens=512,temperature=None,reasoning_effort='high',
                 extra_body=dict(chat_template_kwargs=dict(enable_thinking=True))))
        body = dict(model=MODEL,tools=[dict(name='private-fixture')],tool_choice='private-fixture',
                    messages=[],max_tokens=4096,response_format=dict(type='json_object'))
        subprocess.run(['curl','--noproxy','*','-fsS','--max-time','10',url+'/chat/completions',
                        '-H','Content-Type: application/json','--data-binary','@-'],
                       input=json.dumps(body).encode(),stdout=subprocess.PIPE,check=True)
    finally:
        server.shutdown()
        worker.join()
assert 'private-fixture' not in out.getvalue()
sdk_row,curl_row = map(json.loads,out.getvalue().splitlines())
assert sdk_row['max_tokens']=='omitted' and sdk_row['max_completion_tokens']==512
assert sdk_row['reasoning_effort']=='high' and sdk_row['chat_template_kwargs']['enable_thinking']
assert curl_row['tools']=={'count':1} and curl_row['tool_choice']=='redacted'
print(json.dumps(dict(sdk_version=__version__,sdk=sdk_row,curl=curl_row),indent=2))
