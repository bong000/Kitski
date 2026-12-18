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
    'Windows x64, 12 logical processors. Oryn is a native tray app with separate, on-demand workers. Times are measured here, not guarantees for other hardware or files. MiB are binary megabytes.',
    f'**Running tray:** {med(live,"ws"):.1f} MiB resident, {med(live,"private"):.1f} MiB private commit. CPU used {cpu:.1f} ms over {duration/1000:.1f} s, or {cpu*100/duration/12:.3f}% of total CPU capacity ({cpu*100/duration:.2f}% of one core). No other Oryn process was running at the end of this sample. At 88.7 seconds the same instance had Music open and used 41.7 MiB resident, 13.8 MiB private commit and 341 handles.',
    'Resident memory includes shared Windows pages. Private commit is allocated private memory, not necessarily resident and not an extra amount to add. Figures below are process totals unless explicitly described as changes. GPU memory is not measured.')
put('## How quickly the ring appears',
    'Each material ran in its own isolated instance at 96 DPI, with empty clipboard history. The table uses ten warm opens after one initial open per material. “Visible” measures from dispatch until Windows has completed a compositor synchronization, not physical key-to-photon latency. “Finished” includes the intentional animation. RAM is sampled with the ring open; it is not added to the live tray number.')
rows=[]
for i,style in enumerate(['Smoke','Liquid','Frost','Acrylic','Solid']):
    data=read(base/f'material-{i}.csv')[1:]
    rows.append([style,num(med(data,'submit_ms')),num(med(data,'flush_ms')),num(max(vals(data,'flush_ms'))),num(med(data,'settled_ms')),num(med(data,'open_ws')/2**20)])
table(['Material','Submitted ms','Visible ms','Slowest visible ms','Finished ms','Resident MiB'],rows)
put('## Interaction and rendering',
    '“First” and “open” run from opening the panel through its first synchronized frame and the completed transition respectively. Other paint times are rendering work, not the time to launch the tool. Notes used 12 synthetic tabs with 500 characters each and a separate encrypted test store. Clipboard insertion tests use an isolated memory mapping, not the system clipboard.',
    f'Customizer first frame: {med(initial["Customizer first"],"ms"):.1f} ms before optimizing backdrop generation, {med(tray["Customizer first"],"ms"):.1f} ms after. Closing uses cached pixels and a reversible transition. There were {tray["Customizer close"][0]["handles"]} process handles after the first close and {tray["Customizer close"][-1]["handles"]} after the sixth. This short run is not evidence of zero long-term growth.')
def timed(rows):
    table(['Test','Median ms','Fastest ms','Slowest ms','Runs'],[[name,num(med(r,'ms')),num(min(vals(r,'ms'))),num(max(vals(r,'ms'))),len(r)] for name,r in rows.items() if name not in ('Baseline','Image Compress')])
timed(tray)
put('Music: the separate player test rose from 30.3 to 43.5 MiB resident (+13.2 MiB) and from 11.2 to 18.6 MiB private commit. That includes render tests and the Windows session connection, not a fixed price for the minimized player. The spectrum test uses generated samples. The live output stream was not recorded.')
put('## Capture, recording and annotation',
    'Five seconds each at 1920 × 1080. Generated moving graphics use the actual encoder, pixel pipe and pacing logic but not the cost of copying a desktop or capturing microphone/system audio. CPU includes the streaming test helper and FFmpeg across all cores. Memory is the largest simultaneous working set sampled while streaming, excluding the tray. The two queue settings were tested once each, so small differences are not conclusive.')
data=[]
for name,path in [('Original','streams-default.log'),('Tuned','streams.log')]:
    for line in (base/path).read_text().splitlines()[:2]:
        fps,fresh,sent,sec,cpu,combined,app,ffmpeg,prep=map(float,re.findall(r'\d+(?:\.\d+)?',line))
        data.append([name+' '+str(int(fps))+' fps',f'{fresh:.0f} / {sent:.0f}',f'{prep:.0f}',f'{cpu:.2f}%',f'{app:.1f}',f'{ffmpeg:.1f}',f'{combined:.1f}'])
table(['Settings','Fresh / encoded frames','Encoder prep ms','CPU','Helper MiB','FFmpeg MiB','Combined MiB'],data)
put('At 60 fps two output frames were repeats in each run. The reduced queue cut peak combined memory by 32%. At 30 fps it fell by 41%. The 60 fps result still requires substantial memory. Another synthetic test verified pause, resume, window capture-exclusion flags, two audio inputs mixed to AAC, H.264 output, trimming and GIF export. Live microphone, interactive games, protected video and long recordings were not measured.',
    '1080p selection drag averaged '+(ui/'motion.log').read_text().split('ms/update: ')[1].splitlines()[0]+' ms per update across 110 synthetic moves. Color sampling from a frozen bitmap averaged 0.30 microseconds. One Live Ink regression run failed without a diagnostic, followed by three consecutive passes. No cause was established.')
put('## Local AI workers',
    'Three new processes for each translation direction and for transcription. One short sentence per translation, and 5.35 s of synthesized English for Whisper base Q5_1. Worker times include launching, model loading, processing and exit. OS file caches were not flushed. Peak resident and private allocation are sampled maxima, not permanent tray memory.')
table(['Worker','Median ms','Peak resident MiB','Peak private commit MiB'],[[k.replace('-',' to '),num(med(v,'wall_ms')),num(max(vals(v,'peak_WS_MiB'))),num(max(vals(v,'max_private_MiB')))] for k,v in workers.items()])
for line in (ui/'tools.log').read_text(encoding='utf-8',errors='replace').splitlines()[:2]:
    m=re.search(r'peak KiB (\d+) time ms (\d+)',line)
    if m:put(('English' if line.startswith('Paddle') else 'Arabic')+f' OCR: {m[2]} ms, {int(m[1])/1024:.1f} MiB peak worker memory, one generated sample.')
put('The voice test transcribed the synthetic sentence exactly and appended it to an isolated Notes tab. This is not an accuracy evaluation. Background removal is timed below as Image Cutout.')
put('## File tools and everyday actions',
    'Generated 1080 × 640 artwork, a two-page PDF, a three-second 640 × 480 test clip with tone audio and small temporary text files. Includes starting codecs where needed. Timings cover processing, not human input, file pickers, or reviewing and saving copies. Smart paste here means duplicate-line and color parsing; PDF Sign applies a synthetic signature. Clipboard shrink targets half the source PNG size.',
    'Separate smart compression test: a 1920 × 1080 image of 418,738 bytes was reduced to 149,464 bytes in a median 282 ms (three runs, 150,000-byte target). The small image test was excluded because the source might already fit.')
timed(ops)
put('## Scope and limitations',
    'The checks exercise the major code paths. They do not measure every combination of tool, codec, monitor or third-party app. Not independently timed: real microphone input/playback, WASAPI loopback, individual drawing gestures, live Explorer/Office interactions, actual clipboard contents, real drag-and-drop, shell or network transfers, startup at sign-in, and model downloads. Synthetic rendering and short tests are not battery, sustained thermals or long-term leak tests.',
    'Raw measurements include a regression suite CSV. Its whole-test times include fixture setup, intentional waits and cleanup. They are not per-action latencies. Memory snapshots in operations.csv and tray.csv include previous work and may retain caches. Do not sum those columns.')
Path('Oryn-Performance.md').write_text('\n'.join(lines),encoding='utf8')
with zipfile.ZipFile('Oryn-Measurements.zip','w',compression=zipfile.ZIP_DEFLATED) as z:
    for p in [Path('Oryn-Performance.md'),*base.glob('material-?.csv'),base/'live.csv',base/'tray.csv',base/'tray-initial.csv',base/'workers.csv',base/'regress.csv',base/'streams.log',base/'streams-default.log',ui/'operations.csv',ui/'motion.log',ui/'record-stats.txt']:
        z.write(p,p.name)
print(len(tray)+len(ops)+len(workers),rows)

