"""Synthetic race with the real linked ISR, parser, timeout and retry on both images."""
from turn_image import WireMachine, TIMER, PIO, SCRATCH
from pio import encode, decode, handoff, tx, rx
import sys, struct

# Model one common stop boundary, 42 us before the remote begins its
# lead-in. UART runs at 921600. Delay Core 0 past the start of a reply.
# This is an injected schedule, not a reconstruction of a physical trace.
GUARD=42

class Race(WireMachine):
    def start(self,legacy):
        self.legacy=legacy
        self.setup(legacy=legacy)
        if legacy:
            assert self.digest=='1df72a7626e5f40b1fdbfdd08d243d4f8135e2895ee58a294a4c16d0425bf9ae'
            assert self.progs[0]==tx[:5]+[0x0067,0xc021]+tx[8:]
            assert self.progs[1]==[0x2020,0xea27,0x4001,0x0642,0xc8,0xc020,0x20a0,0,0x8020]
        else:self.check_configuration()
        self.stubs.remove('link_step')

    def field(self,name):
        return self.u.mem_read(self.sym[name],1)[0]

    def service(self,t):
        self.write(TIMER,t)
        self.call('link_step',t,0,1)

    def isr(self,t,flags,packet):
        assert len(packet)<=8 and not self.incoming
        self.incoming=list(packet)
        self.write(TIMER,t)
        self.write(PIO+0x30,flags)
        self.call('Vector5C')
        assert not self.incoming

    def reply(self,t,op,lag=1,drop=False):
        assert self.field('waiting')
        self.put('split_config',bytes((1,0)))
        self.u.mem_write(SCRATCH,bytes(34))
        if op==5:self.write(SCRATCH+5,2<<8)
        self.call('seal',SCRATCH,op,self.field('ticket'),int(op==5))
        self.put('split_config',bytes((1,1)))
        n=self.u.mem_read(SCRATCH+33,1)[0]
        msg=list(self.u.mem_read(SCRATCH,n))[int(drop):]
        wave=encode(msg)
        if self.legacy:ready=lag
        else:
            self.write(self.sym['boundary'],t)
            ready=handoff(100)/125+1 # arbitrary bus delay and sampling allowance
        samples=decode(wave[max(0,int((ready-GUARD)*7.3728)):])
        queued=0 if self.legacy else max(0,min(n,int(((lag-GUARD)*7.3728-5)/81)))
        self.isr(t+lag,2,samples[:queued])
        for i,b in enumerate(samples[queued:],queued):
            self.isr(t+max(lag,GUARD+12+11*i),0,[b])
        self.service(t+max(lag, GUARD+12+11*(len(samples)-1))+3)
        return samples==msg

    def run(self,lag,drop=False,key=False):
        self.service(1000)
        assert self.field('request')==2 and self.reply(1200,6)
        self.service(1500)
        assert self.field('request')==0 and self.reply(1900,4)
        self.service(2200)
        assert self.field('request')==1
        complete=self.reply(2300,5 if key else 4,lag,drop)
        if self.field('waiting'):
            self.service(5600)
            assert self.field('waiting') # unchanged 3400 us budget
            self.service(5601)
            assert not self.field('waiting')
            self.service(5801)
            assert self.field('request')==2 and self.reply(6000,6)
        if key:
            assert complete and self.call('link_get',SCRATCH,SCRATCH+12,SCRATCH+16)
            assert self.read(SCRATCH)==2<<8
            assert not self.call('link_get',SCRATCH,SCRATCH+12,SCRATCH+16)
        base=self.read(self.sym['metrics_live'])
        retry,error,timeout,_,disconnect=struct.unpack('<5I',self.u.mem_read(base+34*4,20))
        assert self.field('online') and not self.field('waiting')
        return error,timeout,retry,disconnect

def result(path,legacy,lag,drop=False,key=False):
    m=Race(path)
    m.start(legacy)
    return m.run(lag,drop,key)

if __name__=='__main__':
    h,g=sys.argv[1:3]
    good,fault=(0,0,0,0),(5,1,1,0)
    for path,old in [(g,True),(h,False)]:
        clean=result(path,old,1)
        late=result(path,old,53)
        broken=result(path,old,1,True)
        print('G' if old else 'I','(errors, timeouts, retries, disconnects) clean',clean,
              'late CPU service',late,'first byte removed',broken)
        assert clean==good and late==(fault if old else good) and broken==fault
    for lag in [31,32,42,45,52,54,60,78,99,115,124]:
        for key in [False,True]:
            assert result(h,False,lag,key=key)==good
    print('I passed 22 additional injected IRQ delays with empty replies and exactly-once changed state.')
    print('This model does not establish the cause of the original cable faults or live latency.')
