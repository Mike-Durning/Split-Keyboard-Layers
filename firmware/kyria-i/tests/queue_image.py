"""Exercise the linked ChibiOS queue, callbacks and history in emulated SRAM."""
from arm_harness import REG,UC_ARM_REG_PC,UC_ARM_REG_LR,SCRATCH
from pad_fixture import Fixture,pad,LEFT,RIGHT
from pathlib import Path
import struct,sys

class QueueMachine(Fixture):
    # Pinned RP2040 ChibiOS struct offsets. The actual code configures queues
    # and installs callbacks. Only the USB hardware, scheduler and time are fake.
    def get(self,at,n=4):return int.from_bytes(self.u.mem_read(at,n),'little')
    def store(self,at,v,n=4):self.u.mem_write(at,v.to_bytes(n,'little'))

    def attach(self):
        self.stubs={k for k in self.stubs if not k.startswith('game_post.') and k!='send_report'}
        self.stubs.update(('port_lock','port_unlock','stGetCounter','chThdDequeueNextI'))
        u=self.u
        for key in self.stubs|{'usbStartTransmitI'}:
            if key in self.sym:self.names[self.sym[key]]=key
        u.mem_map(0x50110000,0x1000)
        self.driver=self.sym['USBD1']
        self.q=self.sym['usb_endpoints_in']
        assert self.get(self.q+116)==self.driver
        self.ep=self.get(self.q+120,1)
        self.capacity=self.get(self.q+124)
        assert 1<=self.ep<=15 and 2<=self.capacity<=16
        self.call('usb_endpoint_in_init',self.q)
        self.call('usb_endpoint_in_start',self.q)
        self.call('usb_endpoint_in_wakeup_cb',self.q)
        assert self.get(self.q+12)==self.capacity
        self.store(self.driver,4,1)
        self.store(self.driver+12+4*self.ep,self.q+56)
        assert self.get(self.q+76)==self.q+84
        self.time=1000
        self.sent=[]
        self.starts=[]
        self.tick(0)

    def tick(self,n):
        self.time+=n
        self.store(0x40054028,self.time)
        self.store(0x50110048,self.time//1000)

    def step(self,cpu,pc,size,unused):
        if self.names.get(pc)!='usbStartTransmitI':
            return super().step(cpu,pc,size,unused)
        driver,ep,data,n=[cpu.reg_read(i) for i in REG]
        assert (driver,ep,n)==(self.driver,self.ep,9)
        assert self.get(driver+8,2)==0
        self.store(driver+8,1<<ep,2)
        self.store(self.q+84,n)
        self.sent.append(bytes(cpu.mem_read(data,n)))
        self.starts.append(self.ins)
        cpu.reg_write(UC_ARM_REG_PC,cpu.reg_read(UC_ARM_REG_LR))

    def finish(self):
        assert self.get(self.driver+8,2)==1<<self.ep
        self.store(self.driver+8,0,2)
        self.tick(1000)
        self.call('usb_endpoint_in_tx_complete_cb',self.driver,self.ep)
        self.call('trace_drain')

    def enqueue(self,bits):
        self.tick(125)
        assert self.call('post_transition',self.sym['keys'],bits,self.time,SCRATCH+64)
        self.reset_counts()
        self.call('keyboard_task')

    def event(self,i):
        self.u.mem_write(SCRATCH,bytes([218,75,6,5,i&255,i>>8,1,98]).ljust(32,b'\0'))
        self.call('raw_hid_receive_kb',SCRATCH,32)
        assert self.get(SCRATCH+3,1)==131
        return struct.unpack('<III6H',self.u.mem_read(SCRATCH+8,24))

def exercise(folder):
    m=QueueMachine(folder)
    m.attach()
    m.mode(21)
    keys=[16,20,16,0]
    want=[pad(-127),pad(127),pad(-127),pad()]
    for i in range(m.capacity+1):
        m.enqueue(keys[i%4]<<8)
    assert m.sent==want[:1] and not m.call('controller_ready')
    # When the blocked transition is replayed, the timing audit will flag
    # the submission failure. It must still be delivered exactly once.
    m.finish()
    m.call('keyboard_task')
    assert m.call('controller_ready')
    for i in range(m.capacity):m.finish()
    assert m.sent==[want[i%4] for i in range(m.capacity+1)]
    assert m.get(m.q+12)==m.capacity
    for i in range(m.capacity):
        seq,done,age,take,prep,post,launch,frames,flags=m.event(i+1)
        assert seq==i+1 and done>0 and age==0 and frames>=1
        assert flags==(i%4>=2) and take<=prep<=post<=launch<=done
        if i:assert launch>post
    print('Linked ChibiOS shared queue,',m.capacity,'slots, actual joystick bytes, ISR handoff, busy retry and detailed HID durations passed')

def equivalent(old,new,baseline="D Melee"):
    for flags in (20,21):
        stages=[]
        for folder in [old,new]:
            m=QueueMachine(folder)
            m.attach()
            m.mode(flags)
            for j in range(16):
                for bits in (16,20,16,0,4,20,4,0):
                    m.enqueue(bits<<8)
                    m.finish()
            counts=m.starts
            stages.append((m.sent,counts))
        assert stages[0][0]==stages[1][0] and len(stages[0][0])==128
        for i,name in [(0,'press'),(1,'reversal'),(2,'restore'),(3,'release')]:
            d,g=[values[i::4] for reports,values in stages]
            if baseline in ("G","H"):assert len(g)==len(d) and max(g)<=max(d)
            else:assert max(g)<min(d)
            print('Identical transfers, flags',flags,name,'n',len(g),
                  'instructions through transmit entry',baseline,'mean / peak',sum(d)/len(d),max(d),
                  'I mean / peak',sum(g)/len(g),max(g))
    print('Instruction counts include the real endpoint queue. Hardware and scheduler stubbed. No elapsed times.')
if __name__=='__main__':
    exercise(Path(sys.argv[1]))
    if len(sys.argv)>2:equivalent(Path(sys.argv[2]),Path(sys.argv[1]))
    if len(sys.argv)>3:equivalent(Path(sys.argv[3]),Path(sys.argv[1]),"G")
    if len(sys.argv)>4:equivalent(Path(sys.argv[4]),Path(sys.argv[1]),"H")
