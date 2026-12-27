import tempfile,sqlite3,random,subprocess,sys,json
rng=random.Random(410)
with tempfile.TemporaryDirectory() as d:
    p=subprocess.Popen([sys.argv[1],d+'/db'],stdin=-1,stdout=-1,text=True)
    ref=sqlite3.connect(':memory:',isolation_level=None)
    def run(s):
        print(s,file=p.stdin,flush=True)
        return json.loads(p.stdout.readline())
    def same(s):
        rows=[list(t) for t in ref.execute(s)]
        r=run(s)
        assert 'error' not in r and rows==r.get('rows',[]),(s,r)
    same("create table t(id integer primary key, x integer, label text(20))")
    same("begin")
    for i in range(500):
        same(f"insert into t values({i},{rng.randrange(100)},'item {i}')")
    same("commit")
    for i in range(200):
        k=rng.randrange(500)
        if i%5==0:same(f"update t set label='雪', x=-1 where id={k}")
        if i%7==0:same(f"delete from t where id={k}")
        same(f"select label,x,id from t where id>={k} and x<{rng.randrange(100)} order by id desc limit 15")
    for i in range(500):
        s='select * from t where id='+''.join(rng.choices(" -123abc'(),<=>",k=30))+' ?'
        assert 'error' in run(s)
    same('select * from t order by id')
    p.stdin.close()
    assert p.wait()==0
