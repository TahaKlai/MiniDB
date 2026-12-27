import csv,json,subprocess,sys,tempfile,time,sqlite3,pathlib,statistics
from orders import populate

class DB:
    def __init__(self,path,ref):
        self.ref=ref
        if ref:self.p=sqlite3.connect(path,isolation_level=None)
        else:self.p=subprocess.Popen([sys.argv[1],path],text=True,stdin=-1,stdout=-1)
    def run(self,s):
        if self.ref:return dict(rows=[list(x) for x in self.p.execute(s)])
        print(s,file=self.p.stdin,flush=True)
        r=json.loads(self.p.stdout.readline())
        assert 'error' not in r,r
        return r
    def close(self):
        if self.ref:self.p.close()
        else:
            self.p.stdin.close()
            assert self.p.wait()==0

with open('raw.csv','w',newline='') as f,tempfile.TemporaryDirectory() as tmp:
    writer=csv.writer(f,lineterminator='\n')
    writer.writerow('size,keys,method,cache,rep,pages,core_us,client_us'.split(','))
    for n in [1000,10000,100000]:
        print(n,flush=True)
        for ref in [True,False]:
            db=DB(f'{tmp}/{n}-{ref}',ref)
            populate(db.run,n)
            db.close()
        for length in [1,n//100,n//10]:
            lo=n//2
            pred=f'id={lo}' if length==1 else f'id>={lo} and id<{lo+length}'
            query=f'select * from orders where {pred} order by id'
            for method in ['sqlite','scan','index']:
                ref=method=='sqlite'
                path=f'{tmp}/{n}-{ref}'
                s=('scan ' if method=='scan' else '')+query
                for mode in ['warm','fresh']:
                    if mode=='warm':
                        db=DB(path,ref)
                        for _ in range(2):db.run(s)
                    for i in range(11):
                        if mode=='fresh':
                            db=DB(path,ref)
                            db.run('begin')
                        start=time.perf_counter_ns()
                        r=db.run(s)
                        duration=(time.perf_counter_ns()-start)//1000
                        if ref:expected=r['rows']
                        assert len(r['rows'])==length and r['rows']==expected
                        writer.writerow([n,length,method,mode,i,r.get('pages',''),r.get('core_us',''),duration])
                        if mode=='fresh':db.close()
                    if mode=='warm':db.close()
                    f.flush()
exec(pathlib.Path('chart.py').read_text())
