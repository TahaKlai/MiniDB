import subprocess,json,sys
import tempfile,random
tmp=tempfile.TemporaryDirectory()
path=tmp.name+"/test.db"
def start():return subprocess.Popen([sys.argv[1],path],stdin=-1,stdout=-1,text=True)
p=start()
def sql(s,bad=False):
 print(s,file=p.stdin,flush=True)
 r=json.loads(p.stdout.readline())
 assert ('error' in r)==bad,(s,r)
 return r.get('rows',r)
sql('create table t(id integer primary key,x text(5))')
sql("insert into t values(1,'雪'),(2,'a''b')")
for s in ["insert into t values(3,'x'),(1,'')","select xx from t","delete from t where id=9223372036854775808","update t set x='abcdef'","select * from t where x='","delete from t junk"]:
 sql(s,True)
assert sql("select * from t order by id desc")==[[2,"a'b"],[1,'雪']]
assert not sql("select * from t where id>2")
sql("update t set x='ok' where id=1")
sql("delete from t where id=2")
assert sql("select x from t limit 1")==[['ok']]
p.stdin.close()
assert not p.wait()
p=start()
assert sql('select * from t')==[[1,'ok']]
sql('create table m(id integer primary key,x text(500))')
rng=random.Random(27)
keys=list(range(-1500,1500))
rng.shuffle(keys)
model={k:'a'*400 for k in keys}
for i in range(0,len(keys),200):
 sql('insert into m values '+','.join(str((k,model[k])) for k in keys[i:i+200]))
for k in keys[:50]:
 sql(f'delete from m where id={k}')
 del model[k]
p.stdin.close()
assert not p.wait()
p=start()
assert sql('.state')['tables'][0]['nodes']
assert sql('select * from m')==[list(x) for x in sorted(model.items())]
for k in keys[:150]:
 assert sql(f'select id from m where id>={k} and id<{k+12}')==[[i] for i in range(k,k+12) if i in model]
p.stdin.close()
assert not p.wait()
