"""Key-free firmware tests. Drive only an isolated image in emulated memory."""
from arm_harness import Machine, SCRATCH, struct

# Independent test oracle for all positions. X, Y, R, CX, CY, L, buttons, D-pad.
def pad(x=0,y=0,r=0,cx=0,cy=0,l=0,b=0,d=0):
    return struct.pack('<B6bBB',7,x,y,r,cx,cy,l,b,d)

SWITCHES=[(r,c) for r in range(8) for c in range(7) if (0x3f7f7e7e>>((r%4)*8+c))&1]
LEFT=(1,4)
RIGHT=(1,2)
MOD_X=(3,1)
MOD_Y=(3,5)
ATTACK=(7,5)
BINDINGS={
    LEFT:pad(-127),(1,3):pad(y=127),RIGHT:pad(127),(5,5):pad(y=-127),
    (1,5):pad(l=127,b=32),MOD_X:pad(),MOD_Y:pad(),
    (4,2):pad(r=127,b=64),(4,3):pad(b=8),(4,4):pad(r=24),(4,5):pad(r=47),
    (5,2):pad(b=2),(5,3):pad(b=4),(5,4):pad(b=16),
    ATTACK:pad(b=1),(6,0):pad(cx=-127),(7,3):pad(cy=-127),(7,1):pad(cx=127),(7,0):pad(cy=127),
    (0,6):pad(b=128),(0,5):pad(d=1),(0,4):pad(d=2),(0,3):pad(d=4),(0,2):pad(d=8)
}
assert len(SWITCHES)==50 and len(BINDINGS)==24 and set(BINDINGS)<=set(SWITCHES)

class Fixture(Machine):
    def __init__(self,folder,left=True):
        super().__init__(folder,left)
        self.left=left
        self.state=[0,0]
        self.last=pad()
        assert self.boot_tag==0
        for r,c in (MOD_Y,ATTACK):
            assert self.call('dynamic_keymap_get_keycode',0,r,c)==44

    def mode(self,flags,ok=True):
        self.reset_counts()
        lock=5 if flags else 0
        request=bytearray([218,75,6,4,67,75,64,23,flags,lock,lock]).ljust(32,b'\0')
        if 'selection_request' in self.sym and flags&4: request[30]=1
        self.u.mem_write(SCRATCH,bytes(request))
        self.call("raw_hid_receive_kb",SCRATCH,32)
        result=bytes(self.u.mem_read(SCRATCH,32))
        assert bool(result[3]&128)==ok,(result,flags)
        if ok: assert int.from_bytes(result[8:12],'little')==self.call('options_tag')
        if ok and not flags:
            assert [v[2] for v in self.reports]==[pad()]
            self.last=pad()

    def update(self,keys):
        bits=[0,0]
        for r,c in keys:bits[r//4]|=1<<((r%4)*8+c)
        changes=[i for i in (0,1) if bits[i]!=self.state[i]]
        assert len(changes)<=1,'each board delivers a separate qualified batch'
        self.state=bits
        if changes and changes[0]==int(not self.left):
            return self.change(bits[changes[0]])
        self.ms+=12
        self.u.mem_write(0x40054028,struct.pack('<I',self.ms*1000))
        if changes:
            # Inject at the validated split inbox boundary, before link_get.
            self.put('in',struct.pack('<III4B',bits[changes[0]],self.ms*1000,1,0,1,1,1))
        self.reset_counts()
        self.call('keyboard_task')
        return [v[2] for v in self.reports]

    def expect(self,keys,expected):
        previous=self.last
        actual=self.update(keys)
        assert actual==([expected] if previous!=expected else []),(keys,actual,expected,previous)
        assert not self.calls['keymap_key_to_keycode'] and not self.calls['layer_switch_get_layer']
        if self.calls['gaming_batch']:assert not self.calls['action_exec']
        self.last=expected
        return self.reports[0][0] if actual else 0
