def populate(sql,n):
    sql('begin')
    sql('create table orders(id integer primary key, region text(16), status text(16), cents integer)')
    for i in range(1,n+1,500):
        rows=[(k,['North','East','South','West'][k%4],['Packed','In transit','Delivered'][k%3],500+k*7919%25000) for k in range(i,min(i+500,n+1))]
        sql('insert into orders values '+','.join(map(str,rows)))
    sql('commit')
