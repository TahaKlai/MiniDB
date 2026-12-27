import json,os,subprocess,tempfile,signal,sys,threading
from pathlib import Path
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
from orders import populate

root=Path(__file__).resolve().parent
binary=root/('minidb' if (root/'minidb').exists() else 'build-release/minidb')
hosts={'127.0.0.1:50920','localhost:50920'}
example='SELECT * FROM orders WHERE id >= 5020 AND id < 5028 ORDER BY id'
lock=threading.Lock()
proc=None
tmp=None

def sql(s):
    print(s,file=proc.stdin,flush=True)
    line=proc.stdout.readline()
    if not line:raise RuntimeError('Engine stopped. Restart Studio.')
    r=json.loads(line)
    if 'error' in r:raise ValueError(r['error'])
    return r

def close():
    if proc:
        proc.stdin.close()
        proc.wait()
    if tmp:tmp.cleanup()

def reset():
    global proc,tmp
    close()
    tmp=tempfile.TemporaryDirectory(prefix='minidb-')
    proc=subprocess.Popen([binary,tmp.name+'/demo.db'],stdin=-1,stdout=-1,text=True)
    populate(sql,10000)

def handle(req):
    op=req.get('op')
    result={}
    if op=='reset':reset()
    elif op=='query':
        s=req['sql'].replace('\n',' ').replace('\r',' ')
        if s.strip().startswith('.') or len(s)>4096:raise ValueError('Enter one SQL statement (4096 characters max)')
        result=sql(s)
    elif op=='demo':
        if sql('.state')['active']:raise ValueError('Finish your transaction first')
        scan=sql('SCAN '+example)
        result=sql(example)
        if scan['rows']!=result['rows'] or len(result['rows'])!=8:raise ValueError('Reset the sample orders first')
        sql('BEGIN')
        try:
            sql('DELETE FROM orders WHERE id=5020')
            if sql('SELECT * FROM orders WHERE id=5020')['rows']:raise ValueError('Delete failed')
        finally:sql('ROLLBACK')
        if sql(example)['rows']!=result['rows']:raise ValueError('Rollback mismatch')
        result.update(scan=scan['pages'],example=example)
    elif op!='state':raise ValueError('Unknown operation')
    return dict(result=result,state=sql('.state'))

class Handler(BaseHTTPRequestHandler):
    def setup(self):
        super().setup()
        self.connection.settimeout(10)
    def respond(self,code,data,kind='application/json'):
        if not isinstance(data,bytes):data=json.dumps(data).encode()
        self.send_response(code)
        self.send_header('Content-Type',kind+'; charset=utf-8')
        self.send_header('Content-Length',str(len(data)))
        self.send_header('Content-Security-Policy',"default-src 'self'; frame-ancestors 'none'; base-uri 'none'")
        self.send_header('X-Content-Type-Options','nosniff')
        self.send_header('Cache-Control','no-store')
        self.end_headers()
        self.wfile.write(data)
    def valid(self):
        host=self.headers.get('Host')
        origin=self.headers.get('Origin')
        return host in hosts and (origin=='http://'+host or (self.command=='GET' and origin is None))
    def do_GET(self):
        files={'/':('index.html','text/html'),'/app.js':('app.js','text/javascript'),'/style.css':('style.css','text/css')}
        if not self.valid() or self.path not in files:return self.respond(403,{})
        name,kind=files[self.path]
        self.respond(200,(root/'web'/name).read_bytes(),kind)
    def do_POST(self):
        if self.path!='/api' or not self.valid() or self.headers.get('Content-Type')!='application/json':return self.respond(403,{})
        try:
            n=int(self.headers.get('Content-Length',0))
            if not 0<n<=16384:return self.respond(413,{})
            req=json.loads(self.rfile.read(n))
            with lock:response=handle(req)
            self.respond(200,response)
        except (ValueError,RuntimeError) as err:self.respond(400,dict(error=str(err)))
        except Exception:self.respond(400,dict(error='Invalid request or unavailable engine'))

if __name__=='__main__':
    try:server=ThreadingHTTPServer(('127.0.0.1',50920),Handler)
    except OSError:sys.exit('Cannot bind loopback port 50920. Check ss -ltnp.')
    pid=root/'studio.pid'
    signal.signal(signal.SIGTERM,lambda *_:sys.exit())
    try:
        reset()
        pid.write_text(str(os.getpid()))
        print('Open http://127.0.0.1:50920',flush=True)
        server.serve_forever()
    finally:
        server.server_close()
        pid.unlink(missing_ok=True)
        close()
