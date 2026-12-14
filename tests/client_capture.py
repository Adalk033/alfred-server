"""Synthetic loopback provider for testing client serialization. No upstream calls."""
import json
from http.server import BaseHTTPRequestHandler, HTTPServer

MODEL = 'local/qwen4'
FIELDS = ('model max_tokens max_completion_tokens enable_thinking reasoning_effort reasoning_budget '
          'chat_template_kwargs temperature top_p top_k min_p repeat_penalty frequency_penalty '
          'presence_penalty stream stream_options tools tool_choice response_format').split()
ENUMS = {'model': [MODEL], 'reasoning_effort': 'off none minimal low medium high xhigh max'.split(),
         'tool_choice': ['none','auto','required'], 'type': ['text','json_object','json_schema']}
NESTED = {'chat_template_kwargs': ['enable_thinking','reasoning_effort','reasoning_budget'],
          'stream_options': ['include_usage'], 'response_format': ['type']}


def describe(obj, key):
    if key not in obj:
        return 'omitted'
    v = obj[key]
    if v is None or type(v) in (int, float, bool):
        return v
    if isinstance(v, str) and v in ENUMS.get(key, []):
        return v
    if key in NESTED and isinstance(v, dict):
        return {k:describe(v,k) for k in NESTED[key]}
    if key=='tools' and isinstance(v,list):
        return {'count':len(v)}
    return 'redacted'


class Fixture(BaseHTTPRequestHandler):
    def log_message(self,*args):
        pass

    def reply(self, value, status=200):
        stream = isinstance(value,bytes)
        payload = value if stream else json.dumps(value).encode()
        self.send_response(status)
        self.send_header('Content-Type','text/event-stream' if stream else 'application/json')
        self.send_header('Content-Length',str(len(payload)))
        self.end_headers()
        self.wfile.write(payload)

    def do_GET(self):
        if self.path != '/v1/models':
            return self.reply({},404)
        self.reply(dict(object='list',data=[dict(id=MODEL,object='model',owned_by='local',
            context_length=32768,max_output_tokens=8192,alfred=dict(capabilities=dict(
                reasoning_effort_levels=['off','low','high','xhigh'])))]))

    def do_POST(self):
        if self.path != '/v1/chat/completions':
            return self.reply({},404)
        try:
            size = int(self.headers.get('Content-Length','0'))
            if not 0 < size <= 2**20:
                return self.reply({},413)
            body = json.loads(self.rfile.read(size))
            if not isinstance(body,dict):
                return self.reply({},400)
            print(json.dumps({k:describe(body,k) for k in FIELDS},allow_nan=False),flush=True)
        except (ValueError,RecursionError):
            return self.reply({},400)
        msg = dict(role='assistant',content='OK')
        response = dict(id='chatcmpl-fixture',created=1,model=MODEL,object='chat.completion',
                        choices=[dict(index=0,message=msg,finish_reason='stop')])
        if body.get('stream') is True:
            response['object'] += '.chunk'
            events = []
            for delta,finish in [(msg,None),({},'stop')]:
                response['choices']=[dict(index=0,delta=delta,finish_reason=finish)]
                events.append('data: '+json.dumps(response)+'\n\n')
            return self.reply((''.join(events)+'data: [DONE]\n\n').encode())
        self.reply(response)


if __name__=='__main__':
    with HTTPServer(('127.0.0.1',18791),Fixture) as server:
        server.serve_forever()
