import subprocess,json,sys
p=subprocess.Popen([sys.argv[1]],stdin=-1,stdout=-1,text=True)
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
