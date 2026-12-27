"""Use only a build with -DCRASH_TEST=ON and disposable files."""
import tempfile, os, subprocess, sys, json, pathlib
with tempfile.TemporaryDirectory() as d:
 for point in ['prepared','committed','first_write','data_synced','checkpoint','corrupt']:
  path=pathlib.Path(d)/point
  def run(sql='',stop='',code=0):
   p=subprocess.run([sys.argv[1],path],input=sql,text=True,capture_output=True,env=dict(os.environ,MINIDB_CRASH=stop))
   assert p.returncode==code,(point,p.stdout,p.stderr)
   return [json.loads(x) for x in p.stdout.splitlines()]
  run("create table t(id integer primary key)\nbegin\ninsert into t values(99)")
  run("begin\ninsert into t values(1)\ncreate table u(id integer primary key)\ncommit",point if point!='corrupt' else 'committed',86)
  if point=='corrupt':
   wal=pathlib.Path(str(path)+'.wal')
   wal.write_bytes(wal.read_bytes()[:-1])
   assert not run(code=1)
   continue
  if point=='committed':run(stop='first_write',code=86)
  for _ in range(2):
   t,u=run("select * from t\nselect * from u")
   assert t['rows']==([] if point=='prepared' else [[1]])
   assert ('error' in u)==(point=='prepared')
  print(point,t['rows'])
  path.write_bytes(b'X'+path.read_bytes()[1:])
  run(code=1)
