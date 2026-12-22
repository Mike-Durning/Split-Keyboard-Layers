"""Kyria I. Verify matching windows and aggregate histogram counts before taking quantiles."""
import csv, math, sys, statistics
from pathlib import Path
from collections import defaultdict

LIMITS=[0,1,2,4,8,12,16,24,32,48,64,96,128,160,200,250,320,400,500,625,750,875,1000,1250,1500,2000,3000,5000,10000]
FAULTS=('Missed Saturated Overflow Lost Retries Errors Timeouts Recoveries Disconnects Replays LinkLost '
        'OledErrors OledTimeouts OledRetries FlashN FlashGaps FlashMissed SkippedWindows UsbFailed '
        'Duplicates Repairs ConfigChanges CompletionLost TraceOverflow').split()
PROFILE='Side Role Settle_us Debounce OLED Baud Mode OptionsFlags OptionsTag OverrideN'.split()

def distribution(rows,t):
    count=sum(int(r[t+'N']) for r in rows)
    hist=[0]*30
    for r in rows:
        for i in range(15):
            word=int(r[t+'Bins'+str(i)])
            hist[i*2]+=word&65535
            hist[i*2+1]+=word>>16
    if sum(hist)!=count:raise ValueError('Bad histogram '+t)
    if not count:return
    def q(p):
        n=math.ceil(count*p/1000)
        for limit,f in zip(LIMITS,hist):
            n-=f
            if n<=0:return limit
        return '>10000'
    return dict(Stage=t,N=count,Mean_us=round(sum(int(r[t+'Sum_us']) for r in rows)/count,3),
                P50Upper_us=q(500),P95Upper_us=q(950),P99Upper_us=q(990),P999Upper_us=q(999),
                Max_us=max(int(r[t+'Max_us']) for r in rows),Above10ms=hist[-1])

def read(path):
    with path.open(encoding='utf-8-sig',newline='') as f: rows=list(csv.DictReader(f))
    count=8 if rows and rows[0]['Capture'].startswith(('pair-short-','ssbm-short-')) else 30
    if len(rows)!=2*count or len(rows[0])!=640:raise ValueError('Expected a complete H recording '+str(path))
    tags={tuple(r[k] for k in PROFILE[2:]+['Capture']) for r in rows}
    problems=[]
    if len(tags)!=1:problems.append('ProfileChanged')
    if Path(str(path)+'.rejected').exists():problems.append('RecorderRejected')
    if any(r['Linked']!='1' for r in rows):problems.append('Unlinked')
    problems.extend(k for k in FAULTS if any(int(r[k]) for r in rows))
    if len({r['Side'] for r in rows})!=2:raise ValueError('Need both sides')
    if rows[0]['Capture'].startswith('idle') and any(int(r['Consumed']) for r in rows):problems.append('Activity')
    if rows[0]['Capture'].startswith(('rapid','chords')) and any(not any(int(r['Consumed']) for r in rows if r['Role']==role) for role in ('USB','Remote')):
        problems.append('MissingHand')
    for role in ('USB','Remote'):
        g=[r for r in rows if r['Role']==role]
        if [int(r['Sample']) for r in g]!=list(range(1,count+1)) or len({r['Side'] for r in g})!=1:
            raise ValueError('Role or sample discontinuity')
        for a,b in zip(g,g[1:]):
            if (int(b['WindowID'])-int(a['WindowID']))%65536!=1 or (int(b['ScanStart_us'])-int(a['ScanStart_us']))%2**32!=int(a['ScanSpan_us']):
                raise ValueError('History gap '+path.name)
        base=dict(Source=path.name,Run=g[0]['Capture'],Review=' '.join(problems) or 'No counter faults')
        base.update({k:g[0][k] for k in PROFILE})
        def total(k):return sum(int(r[k]) for r in g)
        def peak(k):return max(int(r[k]) for r in g)
        def mean(k,n):return round(total(k)/total(n),3) if total(n) else ''
        info=base.copy()
        info.update(Hz=round(total('ScanN')*1e6/total('ScanSpan_us'),3),
                    HzSD=round(statistics.stdev(float(r['Hz']) for r in g),3),
                    Core0Mean_us=mean('LoopSpan_us','LoopN'),RttMean_us=mean('RttSum_us','RttN'),
                    LocalMean_us=mean('ReportSum_us','Reports'),RemoteMean_us=mean('RxReportSum_us','RemoteReports'))
        for k in 'ScanMax_us P99_us P999_us LoopMax_us ScanWorkMax_us OledMax_us RttMax_us Depth LinkDepth ReportMax_us RxReportMax_us'.split():
            info['Peak_'+k]=peak(k)
        for k in FAULTS+'Consumed RemoteRx Reports RemoteReports NoSync LinkTx Polls RttN OledCalls Transfers DirectionChanges Reversals TieBatches LocalDown LocalUp LocalMixed RemoteDown RemoteUp RemoteMixed'.split():
            info[k]=total(k)
        yield 'summary',info
        for name in g[0]:
            if name.endswith('Bins0'):
                d=distribution(g,name[:-5])
                if d:yield 'latency',dict(base,**d)

def main(folder):
    tables=defaultdict(list)
    for path in sorted(folder.glob('Kyria-I-*.csv')):
        for table,row in read(path):tables[table].append(row)
    if not tables:raise SystemExit('No Kyria-I-*.csv recordings in '+str(folder))
    repeats=defaultdict(list)
    for row in tables['summary']:
        if row['Role']=='USB':
            print(row['Run'],row['Baud'],row['Hz'],'Hz',row['RttMean_us'],'us RTT',row['Review'])
            if row['Review']=='No counter faults' and row['RttMean_us']!='':
                keys=tuple(row[k] for k in PROFILE)+(row['Run'].rsplit('-',1)[0],)
                repeats[keys].append(row['RttMean_us'])
    for keys,values in repeats.items():
        if len(values)>1:
            print(keys[-1],keys[5],len(values),'runs, mean %.2f us, between-run SD %.2f us'%(statistics.mean(values),statistics.stdev(values)))
    for name,rows in tables.items():
        if (folder/(name+'.csv')).exists():
            print('Refreshing generated',name+'.csv')
        with (folder/(name+'.csv')).open('w',newline='',encoding='utf-8') as out:
            w=csv.DictWriter(out,fieldnames=rows[0]);w.writeheader();w.writerows(rows)
if __name__=='__main__':main(Path(sys.argv[1]))
