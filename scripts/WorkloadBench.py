"""Worker tests. Run from project root, with installed test packs and synthetic speech."""
import ctypes as c, subprocess as sp, csv,time,pathlib as pl,statistics
class Mem(c.Structure):
    _fields_=[('size',c.c_ulong),('faults',c.c_ulong)]+[(n,c.c_size_t) for n in 'peak ws q1 q2 q3 q4 page peakpage private'.split()]
k=c.windll.kernel32
def observe(cmd,stdin=None):
    t=time.perf_counter()
    p=sp.Popen(cmd,stdin=sp.PIPE,stdout=sp.PIPE,stderr=sp.PIPE,creationflags=sp.CREATE_NO_WINDOW)
    if stdin:p.stdin.write((stdin+'\n').encode())
    p.stdin.close();m=Mem();m.size=c.sizeof(m);peak=priv=0
    while p.poll() is None:
        if c.windll.psapi.GetProcessMemoryInfo(c.c_void_p(int(p._handle)),c.byref(m),m.size):
            peak=max(peak,m.peak);priv=max(priv,m.private)
        time.sleep(.015)
    elapsed=1000*(time.perf_counter()-t)
    err=p.stderr.read()
    if p.returncode:print(cmd,p.returncode,err[-190:]);return
    writer.writerow([label,round(elapsed,2),round(peak/2**20,2),round(priv/2**20,2)]);file.flush()
file=open('checks/workers.csv','w',newline='');writer=csv.writer(file);writer.writerow(['job','wall_ms','peak_WS_MiB','max_private_MiB'])
text={'en':'Please send me the file before the meeting.','ar':'\u0623\u0631\u0633\u0644 \u0644\u064a \u0627\u0644\u0645\u0644\u0641 \u0642\u0628\u0644 \u0627\u0644\u0627\u062c\u062a\u0645\u0627\u0639.','de':'Bitte senden Sie mir die Datei vor dem Treffen.','fr':'Envoyez-moi le fichier avant la r\u00e9union.','es':'Enviame el archivo antes de la reunion.'}
for label in ['en-ar','ar-en','en-es','es-en','en-fr','fr-en','en-de','de-en']:
    folder='release' if 'ar' in label else 'checks/translation-test'
    for i in range(3):observe([folder+'/Oryn.Translate.exe',label,'--bench'],text[label[:2]])
label='Whisper'
for i in range(3):observe(['speech/whisper-cli.exe','-ng','-t','4','-l','auto','-nt','-otxt','-of','checks/speech','-m','speech/base.bin','-f','checks/spoken.wav'])

