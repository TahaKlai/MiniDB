import csv,statistics
from pathlib import Path
from collections import defaultdict
groups=defaultdict(list)
with open('raw.csv') as source:
    for r in csv.DictReader(source):
        groups[r['size'],r['keys'],r['method'],r['cache']].append(r)
lines=['# Query samples in microseconds','','Rows | Keys | Path | State | Visits | Core median / p95 | Client median / p95','---:|---:|---|---|---:|---:|---:']
svg=['<svg xmlns="http://www.w3.org/2000/svg" width="720" height="425" font-family="monospace" font-size="14"><rect width="100%" height="100%" fill="#171d44"/><g fill="white"><text x="24" y="32">Logical page visits · log₂(1 + visits) · scan / index</text>']
y=67
for k,rows in groups.items():
    def stats(field):
        values=sorted(int(x[field]) for x in rows if x[field])
        return f'{statistics.median(values)} / {values[-1]}' if values else '—'
    assert len(rows)==11
    lines.append(' | '.join([*k,rows[0]['pages'] or '—',stats('core_us'),stats('client_us')]))
    n,q,m,c=k
    if c=='warm' and m=='scan':
        import math
        svg.append(f'<text x="24" y="{y}">{n} × {q} keys</text>')
        for path,color in [('scan','#ffc04a'),('index','#939aff')]:
            v=int(groups[n,q,path,c][0]['pages'])
            width=36*math.log2(1+v)
            svg.append(f'<rect x="200" y="{y-10}" height="9" width="{width:.2f}" fill="{color}"/><text x="{210+width:.2f}" y="{y}">{v}</text>')
            y+=15
        y+=9
Path('chart.svg').write_text('\n'.join(svg+['</g></svg>'])+'\n')
Path('RESULTS.md').write_text('\n'.join(lines)+'\n')
