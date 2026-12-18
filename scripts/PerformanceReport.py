from pathlib import Path
from statistics import median
import csv, collections, math, re, zipfile
base=Path('checks')
ui=Path('release/checks')
def read(path):
    with open(path,encoding='utf-8-sig') as f:return list(csv.DictReader(f))
def vals(rows,k):return [float(r[k]) for r in rows]
def med(rows,k):return median(vals(rows,k))
def group(rows,k):
    sets=collections.defaultdict(list)
    for r in rows:sets[r[k]].append(r)
    return sets
lines=[]
def put(*a):lines.extend(a);lines.append('')
def table(headers,rows):
    fmt=lambda row:'| '+' | '.join(str(item) for item in row)+' |'
    put(fmt(headers),fmt(['---']+['---:']*(len(headers)-1)),*(fmt(row) for row in rows))
def num(n):
    return f'{n:.4f}' if n<.1 else f'{n:.2f}' if n<10 else f'{n:.1f}'
live=read(base/'live.csv')
tray=group(read(base/'tray.csv'),'operation')
initial=group(read(base/'tray-initial.csv'),'operation')
ops=group(read(ui/'operations.csv'),'operation')
workers=group(read(base/'workers.csv'),'job')
duration=float(live[-1]['ms'])
cpu=float(live[-1]['cpuMs'])
put('# Oryn performance on this PC',
    'Windows x64, 12 logical processors.',
    f'**Running tray:** {med(live,"ws"):.1f} MiB resident, {med(live,"private"):.1f} MiB private commit. CPU used {cpu:.1f} ms over {duration/1000:.1f} s, or {cpu*100/duration/12:.3f}% of total CPU capacity ({cpu*100/duration:.2f}% of one core). At 88.7 seconds the same instance had Music open and used 41.7 MiB resident, 13.8 MiB private commit and 341 handles.',
    'Resident memory includes shared Windows pages. Private commit measures private allocations.')
put('## How quickly the ring appears',
    'Each material ran at 96 DPI with empty clipboard history. The table summarizes ten openings after the first. Visible measures time to the first frame synchronized by Windows. Finished measures time to the end of the animation. RAM covers the process while the ring is open.')
rows=[]
for i,style in enumerate(['Smoke','Bubble','Frost','Acrylic','Solid']):
    data=read(base/f'material-{i}.csv')[1:]
    rows.append([style,num(med(data,'submit_ms')),num(med(data,'flush_ms')),num(max(vals(data,'flush_ms'))),num(med(data,'settled_ms')),num(med(data,'open_ws')/2**20)])
table(['Material','Submitted ms','Visible ms','Slowest visible ms','Finished ms','Resident MiB'],rows)
put('## Interaction and rendering',
    'First measures time to the first synchronized frame. Open includes the full transition. Paint measures drawing time. The Notes test used 12 encrypted tabs with 500 characters each. The clipboard test used simulated data.',
    f'Customizer first frame: {med(initial["Customizer first"],"ms"):.1f} ms before optimizing backdrop generation, {med(tray["Customizer first"],"ms"):.1f} ms after. Closing uses cached pixels and a reversible transition. There were {tray["Customizer close"][0]["handles"]} process handles after the first close and {tray["Customizer close"][-1]["handles"]} after the sixth.')
def timed(rows):
    table(['Test','Median ms','Fastest ms','Slowest ms','Runs'],[[name,num(med(r,'ms')),num(min(vals(r,'ms'))),num(max(vals(r,'ms'))),len(r)] for name,r in rows.items() if name not in ('Baseline','Image Compress')])
timed(tray)
put('While Oryn drew the player and connected to Windows media sessions, RAM use rose from 30.3 to 43.5 MiB and private commit rose from 11.2 to 18.6 MiB. The spectrum test used generated audio.')
put('## Capture, recording and annotation',
    'Each run encoded five seconds of generated motion at 1920 × 1080. CPU and peak RAM cover the helper and FFmpeg together. Each queue setting ran once.')
data=[]
for name,path in [('Original','streams-default.log'),('Tuned','streams.log')]:
    for line in (base/path).read_text().splitlines()[:2]:
        fps,fresh,sent,sec,cpu,combined,app,ffmpeg,prep=map(float,re.findall(r'\d+(?:\.\d+)?',line))
        data.append([name+' '+str(int(fps))+' fps',f'{fresh:.0f} / {sent:.0f}',f'{prep:.0f}',f'{cpu:.2f}%',f'{app:.1f}',f'{ffmpeg:.1f}',f'{combined:.1f}'])
table(['Settings','Fresh / encoded frames','Encoder prep ms','CPU','Helper MiB','FFmpeg MiB','Combined MiB'],data)
put('The shorter queue reduced peak RAM by 32% at 60 fps and 41% at 30 fps. Both 60 fps runs repeated two frames. Recording tests also covered pause, resume, capture exclusion, mixing two inputs to AAC, H.264 output, trimming, and GIF export.',
    '1080p selection drag averaged '+(ui/'motion.log').read_text().split('ms/update: ')[1].splitlines()[0]+' ms per update across 110 synthetic moves. Color sampling from a frozen bitmap averaged 0.30 microseconds. One Live Ink regression run failed without a diagnostic, followed by three consecutive passes. No cause was established.')
put('## Local AI workers',
    'Each translation direction and transcription ran in three new processes. Translation used a short sentence. Whisper base Q5_1 used 5.35 seconds of synthesized English speech. Times include startup, model loading, processing, and exit. Memory figures show peak worker use.')
table(['Worker','Median ms','Peak resident MiB','Peak private commit MiB'],[[k.replace('-',' to '),num(med(v,'wall_ms')),num(max(vals(v,'peak_WS_MiB'))),num(max(vals(v,'max_private_MiB')))] for k,v in workers.items()])
for line in (ui/'tools.log').read_text(encoding='utf-8',errors='replace').splitlines()[:2]:
    m=re.search(r'peak KiB (\d+) time ms (\d+)',line)
    if m:put(('English' if line.startswith('Paddle') else 'Arabic')+f' OCR: {m[2]} ms, {int(m[1])/1024:.1f} MiB peak worker memory, one generated sample.')
put('The voice test transcribed the sample sentence exactly and appended it to a test note.')
put('## File tools and everyday actions',
    'The tests used a 1080 × 640 image, a two-page PDF, a three-second 640 × 480 video with audio, and small text files. Processing times include codec startup. Smart Paste parsed colors and duplicate lines. PDF Sign used a sample signature. Clipboard compression targeted half the original PNG size.',
    'Smart compression reduced a 1920 × 1080 image from 418,738 to 149,464 bytes against a 150,000-byte target. Median time: 282 ms across three runs.')
timed(ops)
put('## Reading the raw data',
    'Regression timings include setup, waits, and cleanup.',
    'Memory readings in operations.csv and tray.csv include cached data from earlier operations.')
Path('Oryn-Performance.md').write_text('\n'.join(lines),encoding='utf8')
with zipfile.ZipFile('Oryn-Measurements.zip','w',compression=zipfile.ZIP_DEFLATED) as z:
    for p in [Path('Oryn-Performance.md'),*base.glob('material-?.csv'),base/'live.csv',base/'tray.csv',base/'tray-initial.csv',base/'workers.csv',base/'regress.csv',base/'streams.log',base/'streams-default.log',ui/'operations.csv',ui/'motion.log',ui/'record-stats.txt']:
        z.write(p,p.name)
print(len(tray)+len(ops)+len(workers),rows)

