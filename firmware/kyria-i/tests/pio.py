"""Instruction-level check of the actual UART program, not electrical validation."""
from pathlib import Path
import re
root=Path(__file__).resolve().parents[1]
src=(root/'split/pio.c').read_text()+(root/'split/turn.c').read_text()
def program(name):
    a=src.split('uint16_t '+name+'[] = {')[1].split('};')[0]
    return [int(x,16) for x in re.findall(r'0x[\da-f]+',a)]
tx,rx,gate=map(program,('output','input','handoff'))
assert len(tx)==len(rx)==len(gate)==10 and len(tx+rx+gate)<=32

def encode(seq):
    fifo=list(reversed([x|(256 if i+1==len(seq) else 0) for i,x in enumerate(seq)]))
    wire=[]
    line=1
    pc=0
    for _ in range(30*len(seq)):
        inst=tx[pc]; pc+=1
        if inst&4096:line=(inst>>11)&1
        arg=inst&255
        op=inst>>13
        if op==4 and arg==160:osr=fifo.pop()
        elif op==7 and arg==39:x=7
        elif op==3 and arg in (65,129):
            if arg==129:line=osr&1
            else:y=osr&1
            osr>>=1
        elif op==0:
            if arg==66:
                if x:pc=2
                x-=1
            elif arg==104:
                if not y:pc=8
            elif arg==1:pc=1
            else:raise ValueError(inst)
        elif op==6 and arg==4:
            assert line and not fifo and tx[pc]==7
            return wire+[1]*20
        else:raise ValueError(inst)
        wire.extend([line]*(((inst>>8)&7)+1))
    raise ValueError('no completion')

def decode(wire):
    pc,t,isr=1,0,0
    got=[]
    while t<len(wire):
        inst=rx[pc]
        pc=pc+1 if pc<9 else 1
        if inst==0x2020:
            if wire[t]:pc=1
        elif inst==0xea27:x=7
        elif inst==0x4001:isr=(isr>>1)|(wire[t]<<7)
        elif inst==0x0643:
            if x:pc=3
            x-=1
        elif inst==0xc9:
            if wire[t]:pc=9
        elif inst==0x8020:got.append(isr);isr=0
        else:raise AssertionError('Framing error')
        t+=1+((inst>>8)&31)
    return got

def handoff(dma_ticks):
    # Control machine against abstract bus completion. Hold the CPU inactive.
    # IRQ 4 arrives after the stop bit release. IRQ 5 must wait for the
    # pad, clock and acknowledgement writes. RX waits for 6 before start.
    flags={4}
    step=0
    drive,direction,pin=12,1,0
    end=None
    for t in range(1600):
        if end is not None and t==end:
            drive=2
            flags.add(5)
        ins=gate[step]
        step+=1
        if ins&0xfff8==0x20c0:
            flag=ins&7
            if flag not in flags:
                assert direction and 6 not in flags
                step-=1
            else:flags.remove(flag)
        elif ins==0xe023:x=ins&31
        elif ins==0xa0c1:isr=x
        elif ins==0x4064:isr<<=ins&31
        elif ins==0x8020:
            assert end is None and isr==0x30
            end=t+dma_ticks
        elif ins==0xe001:
            assert direction and drive==2
            pin=1
        elif ins==0xe080:
            assert pin and drive==2
            direction=0
        elif ins==0xc006:
            assert not direction and pin and drive==2 and not flags
            flags.add(6)
        elif ins==0xc001:
            assert flags=={6} and rx[0]==0x20c6
            return t
        else:raise AssertionError(hex(ins))
    raise AssertionError('gate did not finish')

def run():
    for i in range(256):
        payload=[i,255-i,0,255,0x55,0xaa]
        assert payload==decode(encode(payload))
    for n in (6,9,11,28,33):
        msg=list(range(n))
        bits=encode(msg)
        assert len(bits)==8+81*(n-1)+79+20
        assert decode(bits)==msg
    for delay in [1,5,20,100,1200]:
        assert handoff(delay)==8+delay
    print("PIO instruction simulation passed all 256 serial values, 5 frame lengths, stop, gated RX, delayed DMA and bias ordering")

if __name__=='__main__':run()
