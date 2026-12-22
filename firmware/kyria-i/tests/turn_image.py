"""Run the linked driver's initialization and delayed IRQ against fake RP2040 registers."""
import struct, sys
from arm_harness import Machine, SCRATCH, REG, UC_ARM_REG_PC, UC_ARM_REG_LR
from unicorn import UC_HOOK_MEM_READ, UC_HOOK_MEM_WRITE
from pio import tx,rx,gate

PIO, DMA, PAD, TIMER=0x50200000,0x50000000,0x4001c008,0x40054028

class WireMachine(Machine):
    def setup(self, available=3, legacy=False):
        self.length=9 if legacy else 10
        self.u.mem_map(0xd0000000,0x1000)
        self.u.mem_map(PIO,0x4000)
        self.u.mem_map(DMA,0x4000)
        self.u.mem_map(0x4000c000,0x14000)
        self.write(0x4000c008,0xffffffff)
        self.stubs.update(['nvicDisableVector','nvicEnableVector','__port_irq_epilogue','dmaChannelFree'])
        self.stubs.discard('line_init')
        self.channels=[3,7,11][:available]
        self.sm=iter([0,1,2])
        self.progs=[]
        self.stalled=False
        self.incoming=[]
        self.outgoing=[]
        self.u.hook_add(UC_HOOK_MEM_READ,self.on_read)
        self.u.hook_add(UC_HOOK_MEM_WRITE,self.on_write)
        self.call('line_init')
        if not legacy:assert self.call('line_automatic')==(available==3)
        self.configure(21,5,5)

    def read(self,at):
        return int.from_bytes(self.u.mem_read(at,4),'little')
    def write(self,at,n):
        self.u.mem_write(at,struct.pack('<I',n&0xffffffff))

    def step(self,cpu,pc,size,unused):
        name=self.names.get(pc)
        if name=='pio_claim_unused_sm':answer=next(self.sm)
        elif name=='clock_get_hz':answer=125000000
        elif name=='pio_add_program':
            desc=cpu.reg_read(REG[1])
            n=self.u.mem_read(desc+4,1)[0]
            assert n==self.length
            self.progs.append(list(struct.unpack('<%dH'%n,self.u.mem_read(self.read(desc),n*2))))
            answer=32-n*len(self.progs)
        elif name=='dmaChannelAlloc':
            answer=self.sym['__rp_dma_channels']+16*self.channels.pop(0) if self.channels else 0
        else:return super().step(cpu,pc,size,unused)
        cpu.reg_write(REG[0],answer)
        cpu.reg_write(UC_ARM_REG_PC,cpu.reg_read(UC_ARM_REG_LR))

    def on_read(self,cpu,kind,p,size,value,_):
        if p==PIO+4:self.write(p,0 if self.incoming else 2<<8)
        if p==PIO+0x24:self.write(p,self.incoming.pop(0)<<24)
        if p==DMA+0x444 and not self.stalled:self.write(p,0)  # immediate simulated abort completion

    def on_write(self,cpu,kind,p,size,value,_):
        if p==PIO+0x10:self.outgoing.append(value)

    def check_configuration(self):
        assert self.progs==[tx,rx,gate]
        # CLKDIV, EXECCTRL, SHIFTCTRL, ADDR, INSTR, PINCTRL
        config=[struct.unpack('<6I',self.u.mem_read(PIO+0xc8+24*i,24)) for i in range(3)]
        for i,(clk,ctrl,shift,_,ins,pins) in enumerate(config):
            assert ((ctrl>>7)&31,(ctrl>>12)&31)==[(22,31),(13,21),(2,11)][i]
            if i!=1:assert (pins>>5)&31==1 and (pins>>26)&7==1
            if i==0:assert shift>>30==1 and (ctrl>>29)&3==3
            if i==1:assert shift>>30==2 and (pins>>15)&31==1 and ins==13
            if i==2:assert clk==65536 and not shift&1<<18
        assert self.read(self.sym['ready_bit'])==32
        for i,src,dst,treq,chain in [(3,PIO+0x28,PAD+0x3000,6,7),
                                   (7,TIMER,self.sym['boundary'],63,11),
                                   (11,self.sym['ready_bit'],PIO+0x34,63,11)]:
            a,b,n,_,ctrl=struct.unpack('<5I',self.u.mem_read(DMA+i*64,20))
            assert (a,b,n,ctrl)==(src,dst,1,0x20000b|(treq<<15)|(chain<<11))
        assert self.read(self.sym['channel_mask'])==0x888

    def launch(self):
        self.u.mem_write(SCRATCH,bytes(34))
        self.call('seal',SCRATCH,1,19,0)
        packet=bytes(self.u.mem_read(SCRATCH,6))
        self.outgoing=[]
        self.call('line_send',SCRATCH)
        assert self.outgoing==list(packet[:5])+[packet[-1]|256]
        assert self.read(PIO+0xd8)==22 and self.read(PIO+0xd8+24)==12
        assert self.read(DMA+0x430)==8 and not self.call('line_idle')

    def delayed(self,lag,count):
        self.launch()
        self.write(self.sym['boundary'],0xfffffff0)
        self.write(TIMER,0xfffffff0+lag)
        self.write(PIO+0x30,2)
        marker=[167,4,14,0,188,197,8,90][:count]
        self.incoming=marker.copy()
        self.call('Vector5C')
        assert not self.incoming and self.call('line_idle')
        assert self.call('line_tx_end')==0xfffffff0
        for b in marker:
            assert self.call('line_read',SCRATCH,SCRATCH+4)==1 and self.u.mem_read(SCRATCH,1)[0]==b
        assert not self.call('line_read',SCRATCH,SCRATCH+4)

def main(folder):
    for left in (0,1):
        m=WireMachine(folder,left)
        m.setup()
        m.check_configuration()
        for speed in (0,1,2):
            m.call('line_speed',speed)
            for lag,n in [(3,0),(32,0),(52,1),(64,2),(100,6),(118,8)]:
                m.delayed(lag,n)
        m.launch()
        m.call('line_abort')
        assert m.call('line_idle')
        m.check_configuration()
        m.delayed(72,3)
        m.call('line_snapshot',SCRATCH)
        assert struct.unpack('<6I',m.u.mem_read(SCRATCH,24))==(19,16,10,13,118,1)
        m.launch()
        m.stalled=True
        m.call('line_abort')
        assert m.call('line_idle') and not m.call('line_automatic')
        m.outgoing=[]
        m.call('line_send',SCRATCH)
        assert not m.outgoing
        m.stalled=False
        m.delayed(42,1)
        assert m.call('line_automatic')
        print('Linked I driver, left USB',bool(left),'all speeds, nonconsecutive DMA allocation, GP1 mask, PIO configuration, delayed IRQ, FIFO, wrap and abort passed')
    for avail in range(3):
        m=WireMachine(folder)
        m.setup(avail)
        assert m.calls['dmaChannelFree']==avail and m.read(PIO+0x48+28*4)==0xc001
        m.u.mem_write(SCRATCH,bytes([218,75,6,5,0,0,0,1]).ljust(32,b'\0'))
        m.call('raw_hid_receive_kb',SCRATCH,32)
        assert not m.u.mem_read(SCRATCH+3,1)[0]
    print('Partial allocation cleanup and degraded capability rejection passed. Simulated MMIO only.')

if __name__=='__main__':main(sys.argv[1])
