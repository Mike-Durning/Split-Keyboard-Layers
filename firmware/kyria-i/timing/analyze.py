"""Kyria I. Offline controller timing analysis. No keyboard or ETW access."""
from collections import Counter
from pathlib import Path
from statistics import mean,stdev
from math import ceil
import csv,sys

FAULTS="""Missed Saturated Overflow Lost Retries Errors Timeouts Recoveries Disconnects Replays
LinkLost OledErrors OledTimeouts OledRetries FlashN FlashGaps FlashMissed SkippedWindows
UsbFailed Duplicates Repairs ConfigChanges CompletionLost TraceOverflow NoSync
LocalMixed RemoteMixed Reversals TieBatches""".split()

def check(ok,message):
    if not ok: raise ValueError(message)

def read(path):
    with path.open(encoding='utf-8-sig',newline='') as f:return list(csv.DictReader(f))

def save(path,rows):
    with path.open('w',encoding='utf-8',newline='') as f:
        w=csv.DictWriter(f,fieldnames=list(rows[0]))
        w.writeheader()
        w.writerows(rows)

def health(rows,events,usb="Left"):
    peer="Left" if usb=="Right" else "Right"
    check(len({r['OptionsTag'] for r in rows})==1,'Changed options')
    for role,side in [('USB',usb),('Remote',peer)]:
        g=[r for r in rows if r['Role']==role]
        check(g,'Missing firmware half')
        for i,r in enumerate(g):
            check(r['Side']==side and r['Linked']=='1' and r['OptionsFlags']=='21' and
                  r['Mode']=='64' and r['Baud']=='921600' and r['Settle_us']=='20' and
                  r['PressPolicy']==r['ReleasePolicy']=='5' and r['OverrideN']=='0' and
                  r['OLED']=='normal','Unexpected profile or cabling')
            for k in FAULTS:check(int(r[k])==0,side+' '+k)
            check(max(int(r[k]) for k in ['Depth','LinkDepth'])<=1,'Queue buildup')
            check(int(r['ScanN'])==8000 and int(r['ScanMax_us'])==125 and
                  int(r['ScanSpan_us'])==1000000,'Unstable scan schedule')
            if i:
                for k,mod,step in [('WindowID',65536,1),('ScanStart_us',2**32,1000000)]:
                    check((int(r[k])-int(g[i-1][k]))%mod==step,'Nonconsecutive firmware history')
        def total(k):return sum(int(r[k]) for r in g)
        for edge in ('Down','Up'):
            n=sum(x['Side']==side and x['Edge']==edge for x in events)
            check(total('Raw'+edge+'N')==n==total('Local'+edge),'Unmatched input count')
            check(total('Raw'+edge+'Sum_us')==0,'Extra debounce delay. Inspect the raw trace separately.')
            if role=='USB':
                for hand,prefix in [(usb,'Local'),(peer,'Rx')]:
                    part=[x for x in events if x['Side']==hand and x['Edge']==edge]
                    for stage,col in [('Take','Take_us'),('Done','Done_us')]:
                        key=prefix+stage+edge
                        check(total(key+'N')==len(part) and
                              total(key+'Sum_us')==sum(x[col] for x in part),'Event mismatch for '+key)

def join(device,host,usb="Left"):
    peer="Left" if usb=="Right" else "Right"
    ticks=[int(r['RelativeTicks']) for r in host if r['Stage']=='HostUSB']
    actions=[r for r in host if r['Stage']!='HostUSB']
    check(len(actions)==2*len(device)==2*len(ticks)>0,'USB and host counts disagree')
    freq={int(r['Frequency']) for r in host}
    check(len(freq)==1 and min(freq)>0,'Host clock changed')
    scale=1000/min(freq)
    prev=0
    result=[]
    for i,row in enumerate(device):
        d={k:int(v) for k,v in row.items()}
        if i:check((d['Sequence']-result[-1]['Sequence'])%2**32==1,'Event sequence gap')
        flag=d['Flags']
        check(flag in (0,1,4,5),'Invalid, unanchored or mixed edge')
        side=peer if flag&4 else usb
        edge='Up' if flag&1 else 'Down'
        check(i%2==(flag&1) and (not i%2 or side==result[-1]['Side']),'Expected isolated taps')
        check(0<=d['Transit_us']<=32071 and (side==peer or d['Transit_us']==0),'Bad split duration')
        check(0<=d['Take_us']<=d['Prepare_us']<=d['Post_us']<=d['Launch_us']<=d['Done_us']<=65535,
              'Invalid device stage order')
        a,b=actions[2*i:2*i+2]
        check((a['Stage'],b['Stage'])==('Raw'+side+edge,'Action'+side+edge),'HID order mismatch')
        raw,acted=int(a['RelativeTicks']),int(b['RelativeTicks'])
        check(prev<ticks[i]<=raw<=acted,'Host order mismatch')
        prev=acted
        start=(d['Done_us']+d['Transit_us'])/1000
        delivery=(raw-ticks[i])*scale
        handling=(acted-raw)*scale
        result.append(dict(Side=side,Edge=edge,First=int(i==0),**d,
            PostToArm_us=d['Launch_us']-d['Post_us'],ArmToDone_us=d['Done_us']-d['Launch_us'],
            HostToRaw_ms=round(delivery,7),RawToAction_ms=round(handling,7),
            EstimatedRaw_ms=round(start+delivery,7),EstimatedAction_ms=round(start+delivery+handling,7)))
    check(len(result)%2==0,'Incomplete tap')
    return result

def summary(rows):
    for side in ('Left','Right'):
        for edge in ('Down','Up'):
            group=[r for r in rows if r['Side']==side and r['Edge']==edge]
            if not group:continue
            samples=[('All',group)]
            if any(r['First'] for r in group): samples.append(('AfterFirst',[r for r in group if not r['First']]))
            for name,part in samples:
                if not part:continue
                times=sorted(r['EstimatedAction_ms'] for r in part)
                n=len(times)
                def q(p):return times[ceil(p*n)-1]
                yield dict(Side=side,Edge=edge,Group=name,N=n,Mean_ms=round(mean(times),7),
                    SD_ms=round(stdev(times),7) if n>1 else '',P50_ms=q(.5),P95_ms=q(.95),
                    P99_ms=q(.99),P999_ms=q(.999),Peak_ms=max(times),
                    MeanRaw_ms=round(mean(r['EstimatedRaw_ms'] for r in part),7),
                    AtLeast1p5ms=sum(x>=1.5 for x in times),MultipleFrameIntervals=sum(r['USBFrames']>1 for r in part),
                    MeanBelow1ms=int(mean(times)<1),PeakBelow1p5ms=int(max(times)<1.5))

def handoffs(root):
    rows=read(root/'handoffs.csv')
    check([r['Stage'] for r in rows]==['Before','After','Interval'],'Incomplete H turnaround status')
    first,last,span=({k:int(v) for k,v in r.items() if k!='Stage'} for r in rows)
    for k,n in span.items():
        expected=last[k] if k=='BootPeak_us' else (last[k]-first[k])%2**32
        check(n==expected,'Inconsistent turnaround delta '+k)
    check(0<span['Completed']<1000000 and 0<=span['AtLeast64_us']<=span['AtLeast32_us']<=span['Completed']
          and span['BufferedReplies']<=span['Completed'] and last['BootPeak_us']>=first['BootPeak_us'],
          'Invalid hardware turnaround counters')
    check(span['TxAborts']==0,'Split transmit aborted')
    return span

def analyze(root):
    check((root/'progress.txt').read_text().splitlines()[-2:]==
          ['Verified restored typing on both halves','Complete'],'Incomplete run or restoration')
    notes=(root/'conditions.txt').read_text().splitlines()
    check(all(s in notes for s in ['Invalid=0','FocusLost=False','Other=0','Batched=0']) and
          'losses 0, candidate devices 1, controller pipes 1, marker 40/40' in notes[-1],
          'USB trace integrity or focus error')
    windows=read(root/'firmware.csv')
    primaries={r['Side'] for r in windows if r['Role']=='USB'}
    check(len(primaries)==1 and primaries<={'Left','Right'},'Changed USB side')
    usb=primaries.pop()
    records=join(read(root/'device-events.csv'),read(root/'host.csv'),usb)
    counts=Counter(r['Side'] for r in records if r['Edge']=='Down')
    for side in ('Left','Right'):
        check(str(side)+'='+str(counts[side]) in notes,'Hand counts disagree')
    health(windows,records,usb)
    turn=handoffs(root)
    print('Primary hardware handoffs',turn['Completed'],'IRQ lag >=32 us',turn['AtLeast32_us'],
          '>=64 us',turn['AtLeast64_us'],'already receiving',turn['BufferedReplies'])
    groups=list(summary(records))
    save(root/'latency-events.csv',records)
    save(root/'latency-summary.csv',groups)
    for r in groups:
        print('{Side} {Edge} {Group}   n={N}   mean {Mean_ms:.3f} ms   p95 {P95_ms:.3f} ms   peak {Peak_ms:.3f} ms'.format(**r))
    print(usb,'USB. Estimated scan end to handler. The peer includes a split timing estimate. No physical or game timing.')

if __name__=='__main__':
    if len(sys.argv)!=2:raise SystemExit('Usage: python analyze.py SESSION_DIRECTORY')
    try:analyze(Path(sys.argv[1]))
    except (OSError,ValueError,KeyError,IndexError) as e:raise SystemExit('Rejected. '+str(e))
