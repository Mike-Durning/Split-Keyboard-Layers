"""Run both hand orientations and compare otherwise identical direct profiles."""
from pad_fixture import *
from pathlib import Path
import math,statistics,csv,sys

folder=Path(sys.argv[1])
def mapping(left):
    m=Fixture(folder,left)
    print('UF2',m.digest,'USB', 'left' if left else 'right')
    for changed in [False,True]:
        if changed:
            for i,(r,c) in enumerate(SWITCHES):
                m.set_key(r,c,4+(i+7)%26)
                m.set_key(r,c,0x4001,layer=1) # a layer-tap on the alternative layer
            m.set_key(*LEFT,29)
            m.set_key(*RIGHT,25)
        m.mode(20)
        for key in SWITCHES:
            m.expect([key],BINDINGS.get(key,pad()))
            m.expect([],pad())
        m.expect([LEFT,MOD_Y],pad(-43))
        m.expect([LEFT,MOD_Y,ATTACK],pad(-43,b=1))
        m.put("layer_state",b'\2')
        m.expect([LEFT,MOD_Y,ATTACK,RIGHT],pad(43,b=1))
        m.expect([LEFT,MOD_Y,ATTACK],pad(-43,b=1))
        m.expect([LEFT,ATTACK,MOD_X],pad(-84,b=1))
        m.expect([LEFT,MOD_X,MOD_Y,ATTACK],pad(-64,b=1))
        m.expect([ATTACK],pad(b=1))
        m.expect([],pad())
        m.expect([(5,5),(7,3),(7,1)],pad(y=-127,cy=-127,cx=127))
        m.expect([(1,3),(5,5),(7,3),(7,1),LEFT],pad(-127,cy=-127,cx=127))
        m.expect([(1,3),(5,5),(7,3),(7,1),LEFT,RIGHT],pad(127,cy=-127,cx=127))
        m.expect([(1,3),(7,3),(7,1),(6,0),(7,0),LEFT,RIGHT],pad(127,127))
        m.expect([(1,3),LEFT,RIGHT],pad(127,127))
        m.expect([],pad())
        m.expect([(4,4),(4,5)],pad(r=47))
        m.expect([(4,4),(4,5),(4,2)],pad(r=127,b=64))
        m.expect([(4,4)],pad(r=24))
        m.expect([],pad())
        # Spare + one hold on each half across exit. Reject non-typing changes.
        m.expect([LEFT,(0,1)],pad(-127))
        m.expect([LEFT,(0,1),ATTACK],pad(-127,b=1))
        m.mode(16,False)
        m.mode(0)
        m.put('layer_state',b'\0')
        assert not m.update([LEFT,(0,1)]) and not m.calls['action_exec']
        assert not m.update([]) and not m.calls['action_exec']
        if changed:
            assert m.update([LEFT])==[bytes([0,0,29,0,0,0,0,0])]
            m.mode(20,False)
            assert m.update([])==[bytes(8)]
            assert m.update([RIGHT])==[bytes([0,0,25,0,0,0,0,0])]
            assert m.update([])==[bytes(8)]
    m.mode(20)
    m.expect([LEFT],pad(-127))
    m.expect([LEFT,ATTACK],pad(-127,b=1))
    m.call('gaming_suspend')
    m.last=pad(-127,b=1)
    m.expect([LEFT,ATTACK],pad())
    m.expect([LEFT],pad())
    m.expect([],pad())
    # Drop the peer with one action held on each half, then reconcile.
    m.expect([LEFT],pad(-127))
    m.expect([LEFT,ATTACK],pad(-127,b=1))
    m.call('release_peer',m.sym['in'],m.ms*1000)
    m.state[int(left)]=0
    m.expect([LEFT] if left else [ATTACK],pad(-127) if left else pad(b=1))
    m.expect([LEFT,ATTACK],pad(-127,b=1))
    m.expect([LEFT],pad(-127))
    m.expect([],pad())
    m.mode(0)
    print('50 positions x stock and remapped typing, layer changes, both Space positions, holds, resume, peer release and restored typing passed')

def benchmark(enabled,detail):
    m=Fixture(folder)
    m.mode(16+4*enabled+detail)
    tag=m.call('options_tag')
    rows=[]
    def step(case,keys,want):
        n=m.expect(keys,want)
        rows.append(dict(detail=int(detail),priority=int(enabled),step=len(rows)+1,case=case,
            reports=len(m.reports),to_send=n,task=m.ins,report=m.last.hex() if n else ''))
    for k in range(8):
        for first,other,sign in [(LEFT,RIGHT,-1),(RIGHT,LEFT,1)]:
            x=127*sign
            step('press',[first],pad(x))
            step('hold',[first],pad(x))
            step('release',[],pad())
            step('tie',[first,other],pad())
            step('tie-break',[first],pad(x))
            step('action',[first,ATTACK],pad(x,b=1))
            for j in range(8):
                step('reverse',[first,other,ATTACK],pad(-x if enabled else 0,b=1))
                step('restore',[first,ATTACK],pad(x,b=1))
            step('action-up',[first],pad(x))
            step('opposite',[first,other],pad(-x if enabled else 0))
            step('suppressed-up',[other],pad(-x))
            step('both-up',[],pad())
            step('simultaneous',[first,(1,5)],pad(x,l=127,b=32))
            step('swap-shield',[other,(1,5)],pad(-x,l=127,b=32))
            step('release-chord',[],pad())
    return tag,rows

def stats(sample):
    s=sorted(sample)
    return [len(s),round(statistics.mean(s),2),*[s[math.ceil(len(s)*q)-1] for q in (.95,.99,.999)],max(s)]

for left in [True,False]:mapping(left)
traces=[]
for detail in (False,True):
    off,a=benchmark(False,detail)
    on,b=benchmark(True,detail)
    assert off+1==on and len(a)==len(b)
    print('Detail',detail,'matched batches per mode',len(a),'off/on reports',sum(r['reports'] for r in a),sum(r['reports'] for r in b))
    for x,y in zip(a,b):
        assert x['case']==y['case']
        if x['case']=='suppressed-up':assert x['reports']==1 and y['reports']==0
        else:assert x['reports']==y['reports']
    for mode,rows in [('off',a),('on',b)]:
        traces.extend(rows)
        for cases in [('press','release'),('reverse','restore'),('simultaneous','swap-shield','release-chord')]:
            print(mode,'+'.join(cases),'to send [n mean p95 p99 p99.9 peak] instructions',
                  stats(r['to_send'] for r in rows if r['case'] in cases))
        print(mode,'full tasks including no-output steps',stats(r['task'] for r in rows))
with (folder/'synthetic-instructions.csv').open('w',newline='') as f:
    writer=csv.DictWriter(f,fieldnames=list(traces[0]))
    writer.writeheader()
    writer.writerows(traces)
print('Order and counts checked to the controller queue adapter. Simulated instructions only. No wall-clock or hardware USB timing.')
