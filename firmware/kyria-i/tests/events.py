"""Synthetic end-to-end parsing cases. No live hardware or Windows access."""
import sys,tempfile,io,contextlib
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'timing'))
from analyze import analyze,join,read,save,FAULTS
from collections import defaultdict

def generate(folder):
    flags=[0,1,0,1,4,5,4,5]
    host=[];events=[]
    def emit(key,tick):
        host.append(dict(Stage=key,RelativeTicks=tick,Frequency=10000000))
    for i,flag in enumerate(flags):
        right=flag>=4
        tag=('Right' if right else 'Left')+('Up' if i%2 else 'Down')
        tick=(i+1)*100000
        emit('HostUSB',tick)
        emit('Raw'+tag,tick+2000)
        emit('Action'+tag,tick+(62000 if not i else 2100))
        events.append(dict(Sequence=(0xfffffffe+i)%2**32,Done_us=700,Transit_us=300 if right else 0,
            Take_us=30,Prepare_us=50,Post_us=60,Launch_us=67,USBFrames=1,Flags=flag))
    fields=[]
    for role,side in [('USB','Left'),('Remote','Right')]:
        f=dict.fromkeys(FAULTS,0)
        f.update(dict(Role=role,Side=side,Linked=1,OptionsFlags=21,OptionsTag=891,Mode=64,Baud=921600,
            Settle_us=20,PressPolicy=5,ReleasePolicy=5,OverrideN=0,OLED='normal',Depth=1,LinkDepth=1,
            ScanN=8000,ScanMax_us=125,ScanSpan_us=1000000))
        for edge in ('Up','Down'):
            f['Raw'+edge+'N']=f['Local'+edge]=2
            f['Raw'+edge+'Sum_us']=0
            for prefix in ['Local','Rx']:
                for name,v in [('Take',30),('Done',700)]:
                    f[prefix+name+edge+'N']=2
                    f[prefix+name+edge+'Sum_us']=v*2
        fields.append(f)
    save(folder/'firmware.csv',fields)
    save(folder/'host.csv',host)
    save(folder/'device-events.csv',events)
    (folder/'conditions.txt').write_text("""Invalid=0
FocusLost=False
Left=2
Right=2
Other=0
Batched=0
UCX completion metadata 500, losses 0, candidate devices 1, controller pipes 1, marker 40/40, IN events 9
""")
    (folder/'progress.txt').write_text('Verified restored typing on both halves\nComplete\n')
    (folder/'handoffs.csv').write_text("""Stage,Completed,AtLeast32_us,AtLeast64_us,BufferedReplies,BootPeak_us,TxAborts
Before,4294967295,0,0,0,55,1
After,4321,3,2,2,65,1
Interval,4322,3,2,2,65,0
""")
    return events,host,fields

def reject(fn):
    try:fn()
    except ValueError:return
    raise AssertionError('accepted corrupt timing')

with tempfile.TemporaryDirectory() as d:
    root=Path(d)
    events,host,fields=generate(root)
    with contextlib.redirect_stdout(io.StringIO()):analyze(root)
    out=read(root/'latency-events.csv')
    assert [float(r['EstimatedAction_ms']) for r in out]==[6.9]+[.91]*3+[1.21]*4
    groups=read(root/'latency-summary.csv')
    assert [r['MeanBelow1ms'] for r in groups]==['0','1','1','0','0']
    assert [r['PeakBelow1p5ms'] for r in groups]==['0','1','1','1','1']
    for key,value in [('Sequence',9),('Flags',8),('Launch_us',9),('Transit_us',555)]:
        reject(lambda:join([dict(events[0],**{key:value})]+events[1:],host))
    reject(lambda:join(events,host[:-1]))
    reject(lambda:join(events,host[:3]+host[6:9]+host[3:6]+host[9:]))
    hand=read(root/'handoffs.csv')
    for k in ('TxAborts','Completed','AtLeast64_us'):
        broken=[dict(r) for r in hand]
        broken[1][k]=str(int(hand[1][k])+5)
        if k!='Completed':broken[2][k]=str(int(hand[2][k])+5)
        save(root/'handoffs.csv',broken)
        reject(lambda:analyze(root))
    save(root/'handoffs.csv',hand)
    for key,value in [('Retries',1),('Timeouts',1),('Errors',5),('Missed',1),('OptionsFlags',17),('LocalDoneDownSum_us',900),('Depth',2)]:
        save(root/'firmware.csv',[dict(fields[0],**{key:value}),fields[1]])
        reject(lambda:analyze(root))
print('Synthetic windows, split transit inclusion, USB event order, stage timing, wrap, first press, targets and rejection paths passed')

with tempfile.TemporaryDirectory() as d:
    root=Path(d)
    events,host,fields=generate(root)
    def swap(text):
        return text.replace("Left","Temp").replace("Right","Left").replace("Temp","Right")
    mirrored=[dict(r,Stage=swap(r["Stage"])) for r in host]
    windows=[dict(r,Side=swap(r["Side"])) for r in fields]
    save(root/"host.csv",mirrored)
    reject(lambda:analyze(root))
    save(root/"firmware.csv",windows)
    with contextlib.redirect_stdout(io.StringIO()):analyze(root)
    result=read(root/"latency-events.csv")
    assert result[0]["Side"]=="Right" and result[4]["Side"]=="Left"
    assert float(result[4]["EstimatedAction_ms"])==1.21
    save(root/"host.csv",host)
    reject(lambda:analyze(root))
print("USB left and USB right and rejection of wrong hand labels passed")
