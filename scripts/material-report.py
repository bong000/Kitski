"""Summarize native benchmark runs, without mixing first opens into warm percentiles."""
import csv, statistics, math
from pathlib import Path
root=Path(__file__).resolve().parents[1]
rows=[]
for n in range(1,4):
    for style in range(5):
        with (root/f'release/checks/round-{n}-{style}.csv').open() as f:
            batch=list(csv.DictReader(f))
        assert [int(r['trial']) for r in batch]==list(range(11))
        assert all(int(r['style'])==style for r in batch)
        rows.extend(dict(round=n,**r) for r in batch)
with (root/'Orbit-materials-benchmark.csv').open('w',newline='') as f:
    writer=csv.DictWriter(f,fieldnames=rows[0].keys())
    writer.writeheader()
    writer.writerows(rows)
print('material | warm submit | flush | flush p95 | settled | idle WS | open WS | idle commit | open commit | peak WS | first flush')
for style,title in enumerate(['Smoked glass','Liquid glass','Frosted glass','Acrylic','Solid']):
    data=[r for r in rows if int(r['style'])==style]
    warm=[r for r in data if int(r['trial'])]
    first=[r for r in data if not int(r['trial'])]
    def median(k,s=warm):return statistics.median(float(r[k]) for r in s)
    p95=sorted(float(r['flush_ms']) for r in warm)[math.ceil(len(warm)*.95)-1]
    values=[median('submit_ms'),median('flush_ms'),p95,median('settled_ms')]
    values.extend(median(k)/2**20 for k in ('idle_ws','open_ws','idle_commit','open_commit'))
    values.extend([max(float(r['peak_ws']) for r in data)/2**20,median('flush_ms',first)])
    print(title,'|',' | '.join(f'{v:.2f}' for v in values))

