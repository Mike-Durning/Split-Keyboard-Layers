"""Compare matched direct and REACTIVATE runs. This script never approves a setting."""
from pathlib import Path
from collections import defaultdict
import csv, sys, statistics as st
from compare import read

def match(folder):
    pairs=defaultdict(dict)
    for f in sorted(folder.glob('Kyria-I-*.csv')):
        result=list(read(f))
        summary=[r for k,r in result if k=='summary' and r['Role']=='USB'][0]
        flags=int(summary['OptionsFlags'])
        if flags not in (17,21):continue
        mode='ssbm' if flags&4 else 'pair'
        label=summary['Run']
        if not label.startswith(mode+'-'):continue
        name=label[len(mode)+1:]
        key=(name,summary['Side'],summary['Mode'],flags&~4,int(summary['OptionsTag'])>>1)
        if mode in pairs[key]:raise ValueError('Give each repeat a unique number '+label)
        peer=next(r for k,r in result if k=='summary' and r['Role']=='Remote')
        if peer['Hz']!=8000 or peer['Peak_ScanMax_us']>=250 or peer['Peak_Depth']>1 or peer['Peak_LinkDepth']>1:
            summary['Review']='Review remote scan or queue'
        pairs[key][mode]=summary,{r['Stage']:r for k,r in result if k=='latency' and r['Role']=='USB'}
    return pairs

def compare(folder):
    for key,pair in match(folder).items():
        if set(pair)!=set(('ssbm','pair')):
            print('Unmatched run',key,file=sys.stderr)
            continue
        a,baseline=pair['pair']
        b,ssbm=pair['ssbm']
        issues=[]
        if any(r['Review']!='No counter faults' for r in (a,b)):issues.append('Fault')
        if any(not r['RemoteRx'] or not r['Consumed'] for r in (a,b)):issues.append('MissingHand')
        if any(not r['Reports'] or not r['RemoteReports'] for r in (a,b)):issues.append('MissingReports')
        if any(r['Hz']!=8000 or r['Peak_ScanMax_us']>=250 for r in (a,b)):issues.append('Scan')
        if not b['Reversals']:issues.append('NoReversals')
        if any(r['Peak_Depth']>1 for r in (a,b)):issues.append('CheckQueue')
        for stage in ('LocalPutDown','LocalPutUp','LocalDoneDown','LocalDoneUp',
                      'RxPutDown','RxPutUp','RxDoneDown','RxDoneUp','DirectionWork','QueueToDone'):
            left,right=baseline.get(stage),ssbm.get(stage)
            if not left and not right:continue
            if not left or not right:
                print('Missing stage',stage,key,file=sys.stderr)
                continue
            flags=issues.copy()
            if min(left['N'],right['N'])<1000:flags.append('SparseP999')
            r=dict(Trial=key[0],Side=key[1],Baud=a['Baud'],Stage=stage,OffN=left['N'],OnN=right['N'],
                   OffFile=a['Source'],OnFile=b['Source'],Reversals=b['Reversals'])
            for k in ('Mean_us','P95Upper_us','P99Upper_us','P999Upper_us','Max_us'):
                r['Off'+k]=left[k];r['On'+k]=right[k]
                if isinstance(left[k],str) or isinstance(right[k],str):
                    flags.append('Unbounded');continue
                d=round(right[k]-left[k],3)
                r['Delta'+k]=d
                if d>({'Mean_us':25,'Max_us':125}.get(k,0)):flags.append(k)
            r['Review']=' '.join(flags) or 'Inspect HID traces and repeats'
            yield r

def main(folder):
    rows=list(compare(folder))
    if not rows:raise SystemExit('No matched detailed pair- and ssbm- captures.')
    keys=list(dict.fromkeys(k for r in rows for k in r))
    with (folder/'paired.csv').open('w',encoding='utf-8',newline='') as f:
        w=csv.DictWriter(f,keys);w.writeheader();w.writerows(rows)
    print('Paired metrics',len(rows),'Positive deltas indicate more time with SOCD enabled.')
    for stage in sorted(set(r['Stage'] for r in rows)):
        values=[r['DeltaMean_us'] for r in rows if r['Stage']==stage]
        print(stage,len(values),'pairs, median mean difference',round(st.median(values),3),'us')
    print('No automatic recommendation. Verify direction traces, workloads, sample sizes and report timing.')

if __name__=='__main__':main(Path(sys.argv[1]))
