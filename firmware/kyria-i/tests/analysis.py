"""Check the report reader against synthetic rows, never a live keyboard."""
import sys, csv, tempfile
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'recorder'))
from compare import read, LIMITS
from paired import compare

out=Path(sys.argv[1])
for i in (0,1):
    path=out/('simulated-%s.csv'%i)
    results=list(read(path))
    assert any(k=='latency' and v['Stage']=='RoundTrip' and v['N'] for k,v in results)
with tempfile.TemporaryDirectory() as temp:
    root=Path(temp)
    with path.open() as f:rows=list(csv.DictReader(f))
    def save(name):
        p=root/('Kyria-I-'+name+'.csv')
        with p.open('w',newline='') as f:
            w=csv.DictWriter(f,list(rows[0]));w.writeheader();w.writerows(rows)
        return p
    for mode in ['pair','ssbm']:
        for r in rows:
            r['Capture']=mode+'-trace-1'
            r['OptionsFlags']=17 if mode=='pair' else 21
            r['OptionsTag']=88 if mode=='pair' else 89
            r['Reversals']=1
            r['LocalPutDownN']=2
            r['LocalPutDownSum_us']=130
            r['LocalPutDownMax_us']=100
            r['LocalPutDownBins4']=1
            r['LocalPutDownBins6']=1
        save(mode)
    pair=list(compare(root))
    assert any(r['Stage']=='LocalPutDown' and r['OffP99Upper_us']==128 and r['OffN']==60 for r in pair)
    regular=rows
    rows=regular[:16]
    for row in rows:row['Capture']='ssbm-short-test'
    assert len(list(read(save('test-short'))))>=2
    rows=regular
    for row in rows:row['Capture']='ssbm-trace-1'
    rows[0]['WindowID']=1000
    try:list(read(save('gap')))
    except ValueError:pass
    else:raise AssertionError('Accepted a missing window')
print('Histogram merging, matched profile comparison and discontinuous history rejection passed')
