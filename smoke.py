import json,sys,subprocess,tempfile,time,urllib.request as u,urllib.error
from pathlib import Path
folder=Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as d:
    path=Path(d)/'a.db'
    def cli(s):
        return subprocess.check_output([folder/'minidb',path],text=True,input=s)
    cli('create table t(id integer primary key)\ninsert into t values(4)')
    assert json.loads(cli('select * from t'))['rows']==[[4]]
url='http://127.0.0.1:50920'
p=subprocess.Popen(['bash','start.sh'],cwd=folder)
try:
    for i in range(100):
        if p.poll() is not None:raise RuntimeError('launch failed')
        if (folder/'studio.pid').exists():break
        time.sleep(.1)
    assert int((folder/'studio.pid').read_text())==p.pid
    assert b'MiniDB' in u.urlopen(url).read()
    def post(origin,host='127.0.0.1:50920',body=b'{"op":"demo"}'):
        return json.load(u.urlopen(u.Request(url+'/api',body,{'Host':host,'Origin':origin,'Content-Type':'application/json'})))
    r=post(url)['result']
    assert r['returned']==8 and r['scan']>r['pages']
    for args in [('http://evil.invalid',),(url,'evil.invalid'),(url,'127.0.0.1:50920',b'x'*16385)]:
        try:post(*args)
        except urllib.error.HTTPError as e:assert e.code in (403,413)
        else:raise AssertionError('API guard')
    subprocess.check_call(['bash','stop.sh'],cwd=folder)
    p.wait(timeout=5)
finally:
    if p.poll() is None:p.terminate();p.wait()
