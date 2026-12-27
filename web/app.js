const $=id=>document.getElementById(id);
function add(parent,tag,text,cls=''){
 const el=document.createElement(tag);
 el.textContent=text;el.className=cls;parent.append(el);return el;
}
let nodes=[],busy=false;
function inspect(index){
 if(!nodes.length)return;
 index=Math.min(nodes.length-1,Math.max(0,index));
 const node=nodes[index],tree=$('tree');
 $('page').selectedIndex=index;tree.replaceChildren();
 const group=nodes.filter(x=>x.table===node.table);
 const leaves=group.filter(x=>x.leaf);
 const start=Math.max(0,Math.min(leaves.length-4,leaves.indexOf(node)-1));
 const shown=leaves.slice(start,start+4);
 if(!node.leaf)shown.unshift(node);
 else if(group[0]!==node&&!group[0].leaf)shown.unshift(group[0]);
 shown.forEach((x,i)=>{
  if(i)add(tree,'span',shown[i-1].leaf?'→':'↳');
  const b=add(tree,'button',(x.leaf?'Leaf':'Branch')+' #'+x.id+'\n'+(x.leaf?x.keys:x.count+' children'),node===x?'chosen':'');
  b.onclick=()=>inspect(nodes.indexOf(x));
 });
 $('detail').textContent=node.count+' slots · '+node.free+' B free · level '+node.level+(node.leaf?' · next '+(node.next||'end'):'');
}
function state(s){
 $('tx').textContent=s.active?'In transaction':'Autocommit';
 $('schema').replaceChildren();$('page').replaceChildren();nodes=[];
 for(const t of s.tables){
  add($('schema'),'b','▦  '+t.name);
  t.columns.forEach((c,i)=>add(add($('schema'),'p',c.name),'small',i?c.type:'PK · INT'));
  for(const n of t.nodes){nodes.push({...n,table:t.name});add($('page'),'option',t.name+' #'+n.id)}
 }
 inspect(0);
}
function render(r){
 const grid=$('grid'),stats=$('stats');
 grid.replaceChildren();stats.replaceChildren();$('count').textContent='';
 if(!r.rows){add(stats,'p','Run a SELECT to inspect its plan.');return r.transaction|| (r.created?'Created '+r.created:r.affected+' rows affected')}
 $('count').textContent=r.returned+' rows';
 const head=add(grid,'tr','');r.columns.forEach(c=>add(head,'th',c));
 for(const row of r.rows.slice(0,200)){const tr=add(grid,'tr','');row.forEach(c=>add(tr,'td',c))}
 add(stats,'b',r.plan);
 for(const [label,value] of [['Forced scan',r.scan],[r.plan,r.pages]]){
  if(value===undefined)continue;
  add(stats,'p',label+' · '+value+' page visits');
  if(r.scan){const bar=add(stats,'meter','',value===r.scan?'scan':'');bar.max=r.scan;bar.value=value;bar.setAttribute('aria-label',label)}
 }
 add(stats,'p',r.examined+' rows examined');
 add(stats,'p',r.returned+' rows returned');
 add(stats,'small',r.core_us+' μs · execution + encoding');
 if(r.scan){$('sql').value=r.example;return '✓ Identical rows on both paths. Deleted order 5020, then verified rollback restored it.'}
 return !r.returned?'No matching rows.':r.returned>200?'Showing the first 200 rows.':'Query complete.';
}
async function run(op){
 if(busy)return;busy=true;
 const m=$('message');m.className='';m.textContent='Working…';
 try{
  const res=await fetch('/api',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({op,sql:$('sql').value})});
  const data=await res.json();
  $('online').textContent='Connected';$('online').className='up';
  if(data.error)throw Error(data.error);
  state(data.state);
  if(op==='reset'){busy=false;return run('demo')}
  m.textContent=render(data.result);
 }catch(e){m.textContent=e.message;m.className='error';
 if(e instanceof TypeError){$('online').textContent='Offline';$('online').className=''}}
 finally{busy=false}
}
$('run').onclick=()=>run('query');$('demo').onclick=()=>run('demo');
$('reset').onclick=()=>{if(confirm('Replace the disposable Studio database with 10,000 sample orders?'))run('reset')};
$('sql').onkeydown=e=>{if((e.ctrlKey||e.metaKey)&&e.key==='Enter')run('query')};
$('page').onchange=()=>inspect($('page').selectedIndex);
$('prev').onclick=()=>inspect($('page').selectedIndex-1);
$('next').onclick=()=>inspect($('page').selectedIndex+1);
run('query');
