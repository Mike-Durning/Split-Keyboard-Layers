"""Two separately loaded copies of real C code, only the peripherals are fakes."""
from ctypes import CDLL,c_ubyte
from pathlib import Path
import sys
Byte=(c_ubyte*33)
left=int(sys.argv[1])
a,b=[CDLL('/tmp/'+i+'.so') for i in ('primary','remote')]
now=2**32-3500
a.initialize(left,1,now)
b.initialize(1-left,0,now)
cuts, corrupt, down=0,0,False
buf=Byte()

def cycle(n=1):
    global now,cuts,corrupt
    for _ in range(n):
        now=(now+25)&0xffffffff
        for source,target in [(a,b),(b,a)]:
            source.step(now)
            size=source.transfer(buf)
            if not size or down or source.baud()!=target.baud():continue
            if source==b and cuts:
                cuts-=1
                continue
            if source==b and corrupt:
                corrupt-=1
                buf[size-1]^=1
            target.receive(buf,size,now)

def row(remote=False):
    return a.matrix_get_row(4 if left==remote else 0)

def query(op=0,page=0,id=0,extra=()):
    data=Byte(218,75,6,op,id&255,id>>8,page,23,*extra)
    a.hid(data)
    return bytes(data[:32])
def enter(speed, profile):
    for _ in range(50):
        reply=query(4,speed,0x4b43,profile)
        if reply[3]!=64: return reply
        cycle(25)
    raise AssertionError("unacknowledged profile")

def remote_page(p,id):
    for _ in range(100):
        m=query(1,p,id)
        if m[3]!=64:return m
        cycle(5)
    raise AssertionError("remote query timeout")

down=True
a.inject(2)
cycle(700)
assert row()==2 and not a.link_connected()
a.inject(0); cycle()
assert row()==0
assert a.baud()==b.baud()==0 and a.mode_get()==b.mode_get()==0
down=False
for _ in range(500):
    cycle()
    if a.link_connected():break
assert a.link_connected() and b.link_connected()
assert a.baud()==b.baud()==0 and a.mode_get()==64
if len(sys.argv)>2:
    # Lose the speed selection acknowledgement. Only the peer switches.
    cuts=1
    cycle(200)
    assert a.baud()==0 and b.baud()==2
    cycle(6000)
    assert a.link_connected() and b.link_connected()
    assert a.baud()==b.baud()==a.mode_get()==b.mode_get()==0
    cycle(10000)
    assert a.baud()==b.baud()==0
    assert query(4,64,0x4b43)[3]&128
    cycle(500)
    assert a.baud()==b.baud()==2
    print('Boot acknowledgement loss, sticky 230400 recovery and explicit 921600 reselection passed. Left USB:',left)
    sys.exit(0)
cycle(500)
assert a.baud()==b.baud()==2 and a.mode_get()==b.mode_get()==64
assert a.tag()==b.tag()==0
print('230400 discovery followed by 921600 default with normal profile. Left USB:',left)
for _ in range(100):
    marker=query(5,2)
    if marker[3]!=64:break
    cycle(5)
assert marker[3]==129-left and marker[8:12]==query(5,0)[8:12] and marker[11]==ord('I')
assert query(5,0)[8:12]==marker[8:12] and query(5,3)[8]==42 and query(5,3,1)[3]==0 and query(5,4)[12:14]==bytes(2) and query(5,5)[3]==0
print('Matched device capability and read-only peer timing protocol passed')
# Emulate 17 ms suspend loops with a 1 ms service cadence. USB wake must
# still see a held remote key and the peer must receive the OLED-off state.
a.illuminate(False)  # suspend_power_down_quantum calls oled_off before the wait
for i in range(40*68):
    now=(now+25)&0xffffffff
    if i==40*36:b.inject(2)
    if i%40==0:
        a.sleep_tick(now)
        size=a.transfer(buf)
        if size:b.receive(buf,size,now)
    if i%(40*17)==40*17-1:
        a.step(now)
        size=a.transfer(buf)
        if size:b.receive(buf,size,now)
    b.step(now)
    size=b.transfer(buf)
    if size:a.receive(buf,size,now)
slept=(row(True),a.sleep_count(),b.link_lit(),a.link_connected())
assert slept==(2,68,0,1),slept
a.illuminate(True); b.inject(0);cycle(150)
assert not row(True) and b.link_lit()
print("Simulated suspend passed: remote held key, OLED power sync and resume")
a.inject(6); cycle(80)
assert row()==6 and b.link_mirror()==6
a.illuminate(False); cycle(80); assert not b.link_lit()
a.illuminate(True); cycle(80); assert b.link_lit()
b.inject(8); b.inject(0); b.inject(16)
seen=[]
for i in range(160):
    cycle()
    if not seen or row(True)!=seen[-1]:seen.append(row(True))
assert seen==[0,8,0,16],seen
cuts=1
b.rotate(2); cycle(400)
assert a.rotations()==1 and a.counter(36)>0
corrupt=1
b.inject(32);cycle(400)
assert row(True)==32 and a.counter(35)>0
# Discard the next poll (including its ACK). A later poll repeats the ACK.
b.rotate(1)
for i in range(100):
    cycle()
    if a.rotations()==101:break
assert a.rotations()==101
timeouts=a.counter(36)
down=True;cycle(40);down=False;cycle(400)
assert a.rotations()==101 and a.counter(36)>timeouts
down=True;cycle(2400)
assert row(True)==0 and row()==6 and not a.link_connected()
b.inject(64); cycle(10); down=False; cycle(600)
assert row(True)==64 and a.link_connected()
assert a.baud()==b.baud()==0 and a.mode_get()==b.mode_get()==0
# Profile changes require all-up. Check rejected live changes and OPTIONS retries.
assert not query(4,0,0x4b43)[3]
a.inject(0); b.inject(0); cycle(500)
assert not query(4,0,0x4b43,[7,5,5,4,4])[3]
# Same profile ID as the software tool. No activation before the peer
# accepts. An abandoned offer restores the previous policy on the peer.
normal=[20,5,5]+[0]*19+[1,0]
assert not query(4,0,0x4b43,normal[:-2]+[42,0])[3]
assert not query(4,0,0x4b43,[16]+normal[1:])[3]
assert query(4,0,0x4b43,normal)[3]==64
cycle(100)
assert query(4,0,0x4b43,normal)[3]==64
cycle(100)
assert a.tag()==0 and b.tag()!=0
cycle(7100)
assert a.tag()==b.tag()==0
assert enter(0,normal)[3]&128
cycle(100)
assert query(5,4)[12:14]==bytes([1,0]) and a.tag()==b.tag()!=0
down=True;cycle(2450)
assert not a.link_connected()
assert query(4,64,0x4b43)[3]&128 and a.tag()==0
assert not query(4,64,0x4b43,normal)[3]
b.inject(16);cycle(40)
down=False;cycle(6000)
assert a.link_connected() and a.tag()==b.tag()==0 and row(True)==0
b.inject(0); cycle(80)
b.inject(16); cycle(80)
assert row(True)==16
b.inject(0);cycle(80)
print('Catalog check, peer acknowledgement, interrupted switch, expiry and independent Keyboard escape passed')
for speed in [0,32,64]:
    profile=[21,5,5,0,0,0,2,133]
    assert enter(speed,profile)[3]&128
    cycle(500)
    assert a.tag()==b.tag()!=0 and a.baud()==b.baud()==speed>>5
    serial=int.from_bytes(query(5)[12:16],'little')
    b.inject(2); b.inject(0); cycle(200)
    assert int.from_bytes(query(5)[12:16],'little')==serial+2
    for j in (1,2):
        event=query(5,1,serial+j)
        assert event[3]==130+left and event[30]==3+j,(event,j)
        assert 0<=int.from_bytes(event[16:20],'little')<1000
    assert row(True)==0 and a.link_connected()
    assert query(4,speed,0x4b43)[3]&128
    cycle(500)
    assert a.tag()==b.tag()==0
for mode in [32+8+2,64+16+4,1,0]:
    assert query(4,mode,0x4b43)[3]&128
    cycle(300)
    assert a.mode_get()==b.mode_get()==mode and a.baud()==b.baud()==(mode>>5)
assert not query(4,24,0x4b43)[3] and not query(4,22,0)[3]
query(4,64,0x4b43);cycle(200);down=True;cycle(2400)
assert a.baud()==b.baud()==0
down=False;cycle(600)
assert a.link_connected()
assert query(4,0,0x4b43,[1])[3]&128
cycle(200)
for i in range(70):
    a.window(i);b.window(i)
    cycle(10)
assert not query(0,0,6)[3] and query(0,0,7)[3]&128
assert not query(0,104,70)[3] and not remote_page(0,2)[3]
assert int.from_bytes(query(2)[4:6],'little')==70
payload=bytearray()
for p in range(104):
    x=query(0,p,70)
    y=remote_page(p,70)
    assert x[3]==130+left and y[3]==129-left and x[4:8]==y[4:8]
    payload+=b'\x00'+x
assert int.from_bytes(payload[9:13],'little')==8000
Path('/out/fixture'+str(left)+'.bin').write_bytes(payload)
print(('Left' if left else 'Right')+' USB simulated: standalone, mirror, tap order, encoder replay, CRC, timeout, reconnect, speeds, display sync, HID history passed')
