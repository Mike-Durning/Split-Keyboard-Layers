"""Execute a local UF2 image in an isolated Cortex-M test machine. No host HID."""
from pathlib import Path
from collections import Counter
from hashlib import sha256
import re,struct
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_THUMB,UC_MODE_MCLASS,UC_HOOK_CODE
from unicorn.arm_const import (UC_ARM_REG_LR,UC_ARM_REG_PC,UC_ARM_REG_SP,
    UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_CPU_ARM_CORTEX_M0)

REG=[UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3]
STACK=0x20041000
SCRATCH=0x2003f000
FLASH=0x10000000
RAM=0x20000000
END=FLASH+0x1ff000

class Machine:
    def __init__(self,folder,left=True,*,stock=False):
        folder=Path(folder)
        image='reference' if stock else 'candidate'
        raw=(folder/(image+'.uf2')).read_bytes()
        self.digest=sha256(raw).hexdigest()
        rom=b''.join(raw[i+32:i+288] for i in range(0,len(raw),512))
        sym=(folder/(image+'.sym')).read_text()
        self.sym={v[-1]:int(v[0],16) for v in map(str.split,sym.splitlines()) if len(v)>=3}
        self.names={int(v[0],16):v[-1] for v in map(str.split,sym.splitlines())
                    if len(v)>=3 and v[-2].lower() in ('t','w')}
        src=self.sym['__textdata_base__']
        if not stock:
            linkmap=(folder/'candidate.map').read_text()
            assert src==int(re.search(r'^\.data\s+0x20000000\s+\S+ load address (\S+)',linkmap,re.M)[1],16)
        assert 0 <= src-FLASH <= len(rom)-(self.sym['__data_end__']-RAM)
        cpu=self.u=Uc(UC_ARCH_ARM,UC_MODE_THUMB|UC_MODE_MCLASS)
        cpu.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_M0)
        cpu.mem_map(FLASH,0x200000)
        cpu.mem_map(RAM,0x42000)
        cpu.mem_map(0x40054000,0x1000)
        cpu.mem_write(FLASH,rom)
        cpu.mem_write(RAM,rom[src-FLASH:src-FLASH+self.sym['__data_end__']-RAM])
        assert self.sym['__ram0_free__'] < SCRATCH
        self.ms=100
        self.reset_counts()
        # The linked-image tests stop at the split boundary. pair.py drives
        # the real staged settings exchange for both orientations.
        self.stubs={'link_prepare_offer','link_quarantine_on_return','line_init','link_step','encoder_task','led_task','mousekey_task','screen_service',
                    'timer_read','timer_read32','send_report','wear_leveling_write','chThdSleep',
                    '__wrap___aeabi_idivmod','__wrap___aeabi_uidivmod','__wrap___aeabi_idiv','__wrap___aeabi_uidiv'}
        if stock:
            # The stock comparison supplies qualified rows at the matrix boundary.
            self.stubs.update(('matrix_scan','oled_task','rgb_matrix_task'))
        self.stubs.update(n for n in self.sym if n.startswith('game_post.'))
        self.block_posts=False
        for key in sorted(self.stubs):
            if key in self.sym:self.names[self.sym[key]]=key
        cpu.hook_add(UC_HOOK_CODE,self.step)
        self.put('split_config',bytes([1,int(left)]))
        self.put('default_layer_state',b'\1')
        cpu.mem_write(self.sym['usb_device_state']+2,b'\1')
        # Initialize the stock layout inside emulated SRAM, including Vial's RAM structures.
        for fn in ['dynamic_keymap_reset','vial_init','keyboard_post_init_user']:
            self.call(fn)
        self.put('driver',struct.pack('<I',self.sym['chibios_driver']))
        if not stock:
            self.call('mode_apply',64)
            self.boot_tag=self.call('options_tag')
        self.reset_counts()

    def reset_counts(self):
        self.ins=self.xip=self.before=0
        self.calls=Counter()
        self.reports=[]

    def put(self,sym,buf):
        self.u.mem_write(self.sym[sym],buf)

    def step(self,cpu,pc,size,_):
        self.ins+=1
        self.xip+=pc<RAM
        name=self.names.get(pc)
        if not name:return
        self.calls[name]+=1
        if name=='k_begin': self.before=self.ins
        if name not in self.stubs:return
        a,b,c=(cpu.reg_read(i) for i in REG[:3])
        val=0
        if name=='link_prepare_offer':val=2
        elif name.startswith('timer_read'):val=self.ms
        elif name.startswith('game_post.'):
            if not self.block_posts:
                self.reports.append((self.ins,self.xip,bytes([7])+bytes(cpu.mem_read(a,8))))
                val=1
        elif name=='send_report':
            assert c in (8,9,32),(a,c)
            self.reports.append((self.ins,self.xip,bytes(cpu.mem_read(b,c))))
            val=1
        elif name=='wear_leveling_write':
            assert a+c<=4096
            cpu.mem_write(self.sym['wear_leveling']+a,bytes(cpu.mem_read(b,c)))
            val=1
        elif name.startswith('__wrap___aeabi_'):
            val=a//b
            cpu.reg_write(REG[1],a%b)
        elif name=='chThdSleep':self.ms+=a
        cpu.reg_write(REG[0],val)
        cpu.reg_write(UC_ARM_REG_PC,cpu.reg_read(UC_ARM_REG_LR))

    def call(self,fn,*args):
        self.u.reg_write(UC_ARM_REG_SP,STACK)
        self.u.reg_write(UC_ARM_REG_LR,END|1)
        for reg,x in zip(REG,args):self.u.reg_write(reg,x)
        try:
            self.u.emu_start(self.sym[fn]|1,END,count=1000000)
            assert self.u.reg_read(UC_ARM_REG_PC)==END
        except Exception:
            print(fn,'failure at',hex(self.u.reg_read(UC_ARM_REG_PC)))
            raise
        return self.u.reg_read(REG[0])

    def configure(self,*profile):
        self.u.mem_write(SCRATCH,bytes(profile).ljust(22,b'\0'))
        assert len(profile)<=22 and self.call('options_valid',SCRATCH)
        self.call('options_apply',SCRATCH)

    def set_key(self,row,col,usage,layer=0):
        self.call('dynamic_keymap_set_keycode',layer,row,col,usage)
        assert self.call('dynamic_keymap_get_keycode',layer,row,col)==usage

    def change(self,bits,elapsed=12):
        self.ms+=elapsed
        self.u.mem_write(0x40054028,struct.pack('<I',self.ms*1000))
        assert self.call('post_transition',self.sym['keys'],bits,self.ms*1000,SCRATCH+64)
        self.reset_counts()
        self.call('keyboard_task')
        return [r[2] for r in self.reports]
