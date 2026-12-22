"""Standalone artifact audit, using only Python's standard library."""
from pathlib import Path
import json, lzma, re, struct, sys, hashlib, io, zipfile
out=Path(sys.argv[1])
ref=Path(sys.argv[2])
stock_hash='c3636655a564e50ab711679af52137bd4f96e5f7967f5f36b609c8689b1f9a63'
def digest(b):return hashlib.sha256(b).hexdigest()
def u32(b,n):return struct.unpack_from('<I',b,n)[0]
def decode(p):
    uf=p.read_bytes()
    data=bytearray()
    assert len(uf)%512==0
    for i in range(len(uf)//512):
        b=uf[512*i:512*i+512]
        info=(0xa324655,0x9e5d5157,0x2000,0x10000000+len(data),256,i,len(uf)//512,0xe48bff56)
        assert struct.unpack_from('<8I',b)==info and u32(b,508)==0xab16f30
        data+=b[32:288]
    assert 0x20000000<=u32(data,256)<=0x20042000
    assert 0x10000000<u32(data,260)<0x10000000+len(data) and u32(data,260)&1
    assert len(data)<0x1fe000
    layout=json.loads(lzma.LZMADecompressor().decompress(data[data.index(b'\xfd7zXZ\x00'):]))
    assert bytes.fromhex("0ff9136c1dbf7da6") in data
    print(p.name,len(uf)//512,'UF2 blocks, SHA256',digest(uf))
    return data,layout

def symbols(name):
    entries=(out/(name+'.sym')).read_text().splitlines()
    return {f[-1]:(int(f[0],16),int(f[1],16) if len(f)==4 else 0)
            for f in map(str.split,entries) if len(f)>=3}
def chunk(d,sym,name):
    addr,size=sym[name]
    assert size and addr>=0x10000000
    return d[addr-0x10000000:addr-0x10000000+size]
def ld(name):
    return json.loads((out/name).read_text())

stock=ref/'Kyria-rev3-ElitePi-Stock.uf2'
assert digest(stock.read_bytes())==stock_hash
s,layout=decode(stock)
r,stock_layout=decode(out/'reference.uf2')
c,custom=decode(out/'candidate.uf2')
assert layout==stock_layout
assert (out/'reference.uf2').read_bytes()==stock.read_bytes()
print('Stock reproduction is byte-identical')
rs,cs=map(symbols,('reference','candidate'))
assert c[:256]==s[:256] and u32(c,256)==u32(s,256)
assert layout.pop('lighting')=='vialrgb' and custom.pop('lighting')=='none'
assert layout==custom and custom['matrix']=={'rows':8,'cols':7}
for name in ['DeviceDescriptor','RawReport','KeyboardReport','encoder_map']:
    assert chunk(r,rs,name)==chunk(s,rs,name)==chunk(c,cs,name),name
conf=chunk(c,cs,'ConfigurationDescriptor')
base=chunk(s,rs,'ConfigurationDescriptor')
shared=chunk(c,cs,'SharedReport')
old_shared=chunk(s,rs,'SharedReport')
# Only the shared HID descriptor length changes in the configuration.
size=struct.pack('<H',len(old_shared))
assert base.count(b'\x22'+size)==1
assert conf==base.replace(b'\x22'+size,b'\x22'+struct.pack('<H',len(shared)))
# Require exactly QMK's six signed axes, twelve button bits and four pad bits.
collection=bytes.fromhex('05 01 09 04 a1 01 85 07 a1 00 05 01 09 30 09 31 09 32 09 33 09 34 09 35 '
    '15 81 25 7f 95 06 75 08 81 02 05 09 19 01 29 0c 15 00 25 01 95 0c 75 01 81 02 95 04 75 01 81 01 c0 c0')
assert shared.count(collection)==1,shared.hex()
shared=shared.replace(collection,b'')
extra=len(shared)-len(old_shared)
assert 45<=extra<=100
offset=next(i for i in range(len(old_shared)+1) if shared[:i]+shared[i+extra:]==old_shared)
assert bytes.fromhex('85 06') in shared[offset:offset+extra]
assert bytes.fromhex('95 f0') in shared[offset:offset+extra]
assert bytes.fromhex('07 05 81 03 08 00 01') in conf
assert bytes.fromhex('1d 8d 44 cf') in chunk(c,cs,'DeviceDescriptor')
assert bytes.fromhex('06 60 ff 09 61') in chunk(c,cs,'RawReport')
print('Boot stage, VID/PID, descriptors, 1 ms keyboard endpoint, raw HID and Vial UID/layout match stock except disabled lighting and shared NKRO and joystick additions')
old,new=chunk(s,rs,'keymaps'),chunk(c,cs,'keymaps')
assert len(old)==len(new)==784 and old==chunk(r,rs,'keymaps')
diff=[(i,a,b) for i,((a,),(b,)) in enumerate(zip(struct.iter_unpack('<H',old),struct.iter_unpack('<H',new))) if a!=b]
assert len(diff)==9 and all(i>=6*56 and 0x7820<=a<=0x784c and b==0 for i,a,b in diff),diff
storage=ld('candidate-schema.json')
assert storage==ld('reference-schema.json')
assert storage['WEAR_LEVELING_RP2040_FLASH_BASE']==0x1fe000
assert storage['DYNAMIC_KEYMAP_LAYER_COUNT']==8 and storage['DYNAMIC_KEYMAP_MACRO_COUNT']==16
assert storage['VIAL_QMK_SETTINGS_SIZE']==40 and storage['VIAL_COMBO_SIZE']==320
assert storage['NUM_ENCODERS']==2 and storage['VIAL_ENCODERS_SIZE']==64
config=(out/'config.h').read_text()
assert 'VIAL_UNLOCK_COMBO_ROWS { 0, 4 }' in config and 'VIAL_UNLOCK_COMBO_COLS { 1, 1 }' in config
print(len(storage),'storage and ABI parameters identical; nine lighting defaults cleared, all other defaults and encoder maps unchanged')
required='''vial_handle_cmd vial_unlocked vial_unlock_counter raw_hid_receive_kb combo_task dynamic_keymap_macro_send
dynamic_keymap_get_encoder keycode_at_encodermap_location tap_dance_task action_exec qmk_settings_set
encoder_task encoder_queue_event is_keyboard_left_impl is_keyboard_master_impl oled_task_kb oled_task_user
oled_driver_init oled_send_cmd oled_send_data Vector5C scan_run core1_entry scan_enable usb_endpoint_in_send
gaming_batch gaming_overlay gaming_skip k_usb_post k_usb_complete k_usb_prepare k_usb_reset
send_nkro_report options_apply policy_read trace_drain trace_value'''
assert not (set(required.split()) - set(cs)),set(required.split()) - set(cs)
assert not any(re.search('rgb_matrix|vialrgb|rgblight|ws2812|serial_transport|i2c_transmit|^debounce',k,re.I) for k in cs)
assert not re.search(r'/(?:matrix_common|matrix|serial_vendor|serial_protocol|ws2812_vendor|vialrgb|transactions)\.c\b',(out/'candidate.log').read_text())
for n in ('scan_run','mode_get','scan_current','scan_commit','sample_rows','qualify','post_transition',
          'scan_checkpoint','flash_range_erase','pico_program_bulk'):
    assert 0x20000000<=cs[n][0]<cs['__data_end__'][0],n
assert cs['__ram0_free__'][0]<0x20040000
assert cs['__c1_process_stack_end__'][0]==0x20041c00
assert struct.pack('<6I',0,0,1,0x10000100,0x20041c00,cs['core1_entry'][0]|1) in c
assert u32(c,256+4*(16+7))==cs['Vector5C'][0]+1
print('Verified Core 1 ROM command vector, separate stack, PIO IRQ, SRAM placement, Vial features and RGB/old drivers absent')
asm=(out/'candidate.asm').read_text()
def body(name):return asm.split('<'+name+'>:\n',1)[1].split('\n\n',1)[0]
def calls(name,*targets):
    lines=[line for line in body(name).splitlines() if re.search(r'\bbl\s+',line)]
    for t in targets:assert any('<'+t+'>' in x or '<__'+t+'_veneer>' in x for x in lines),(name,t,lines)
calls('main','keyboard_init','protocol_keyboard_task','raw_hid_task')
calls('keyboard_init','split_pre_init','matrix_init','keyboard_post_init_quantum')
calls('matrix_init','scanner_start')
calls('keyboard_post_init_quantum','keyboard_post_init_kb')
calls('keyboard_post_init_kb','keyboard_post_init_user')
calls('keyboard_post_init_user','link_init','scan_enable')
calls('core1_entry','scan_run')
calls('scan_run','sample_rows','qualify','post_transition','scan_checkpoint')
calls('keyboard_task','matrix_scan','action_exec','encoder_task','screen_service')
calls('suspend_power_down','k_suspend_tick')
calls('k_suspend_tick','link_step','screen_suspend')
calls('matrix_scan','link_step','deliver','metrics_tick')
calls('deliver','next_transition','link_get','k_begin')
calls('keyboard_task','game_active','game_pass')
calls('game_pass','game_accept','metrics_tick','link_step','controller_ready')
calls('game_accept','deliver','controller_batch')
calls('metrics_tick','history_commit','history_ready')
calls('send_keyboard','send_report','k_report','k_usb_prepare')
assert 'joystick_task' not in cs
post=next(n for n in cs if n.startswith('game_post.'))
calls('controller_usb',post,'k_report','k_usb_prepare')
calls(post,'obqGetEmptyBufferTimeoutS','obqPostFullBufferS','port_lock','port_unlock')
assert all(0x20000000<=cs[n][0]<cs['__data_end__'][0] for n in ('controller_usb',post,'controller_batch'))
assert 'memcpy' not in body(post)
assert 'send_report' not in body('controller_usb') and 'obqReset' not in body(post)
calls('obnotify','k_usb_launch')
calls('usb_endpoint_in_tx_complete_cb','k_usb_launch')
calls('controller_batch','controller_usb')
calls('send_nkro','send_report','k_report','k_usb_prepare')
calls('keyboard_task','gaming_batch','gaming_skip','gaming_resume')
calls('send_6kro_report','gaming_overlay')
calls('send_nkro_report','gaming_overlay')
calls('usb_endpoint_in_tx_complete_cb','k_usb_complete')
calls('obnotify','k_usb_post')
assert cs['__ram0_free__'][0] < 0x20040000 - 24576
print('USB submission and completion callbacks, dual report overlays, shared NKRO and RAM headroom checked')
calls('keycode_at_keymap_location','k_obsolete')
calls('raw_hid_receive','raw_hid_receive_kb','vial_handle_cmd')
for n,op in [('backing_store_erase','flash_range_erase'),('backing_store_write_bulk','pico_program_bulk')]:
    calls(n,'scanner_park',op,'scanner_resume')
    assert body(n).index('scanner_park')<body(n).index(op)<body(n).index('scanner_resume')
for n in ('mcu_reset','bootloader_jump'):calls(n,'scanner_stop')
assert 'cpsid' in body('core1_entry') and 'cpsid' in body('scanner_start')
for name in ('scan_run','qualify','policy_read','raw_sample','add_sample','limits'):
    assert 0x20000000<=cs[name][0]<cs['__data_end__'][0],name
for name in ('qualify','policy_read','raw_sample','add_sample','sample_rows','post_transition'):
    assert not re.search(r'\bbl\s+[^\n]+_veneer>',body(name)),name
assert 'ctzsi' not in body('scan_run')
gate=body('scan_checkpoint')
assert 'dmb' in gate and 'dsb' in gate and 'isb' in gate and not re.search(r'\bblx?\s+',gate)
assert all(x in body('via_eeprom_is_valid') for x in ['#14','#187','#182'])
print('ELF call paths validated from startup through processing, report hooks, flash exclusion, SRAM-only wait, bootloader and 0xB6BB0E marker')

# Optional direct comparison to the original measured D artifacts.
if len(sys.argv)>3:
    previous=Path(sys.argv[3])
    assert digest((previous/'candidate.uf2').read_bytes())=='dfb0eaca930bf2d31251f71c19d7b6bf5165fdfac1b086f0927b20d3f965aa8c'
    d,original_layout=decode(previous/'candidate.uf2')
    assert original_layout.pop('lighting')=='none' and original_layout==custom
    assert json.loads((previous/'candidate-schema.json').read_text())==storage
    ds=symbols(str(previous.resolve()/'candidate'))
    for name in ('DeviceDescriptor','RawReport','KeyboardReport','encoder_map','keymaps'):
        assert chunk(d,ds,name)==chunk(c,cs,name),name
    assert chunk(d,ds,'SharedReport')==shared
    print('D 921600 preserved. Only shared joystick collection and descriptor length added to USB. Vial and storage match.')

# Match the actual single-table catalog and software entry to the linked image.
table=chunk(c,cs,"installed")
assert len(table)==118 and int.from_bytes(table[:2],"little")==1 and table[2:8]==b"Melee\0"
assert table[-22:]==bytes([20,5,5])+bytes(19) and table[22:86].count(255)==40
assert b"Example\0" not in c
calls("raw_hid_receive_kb","selection_request")
calls("selection_request","link_prepare_offer","controller_select","controller_leave","options_apply")
assert not any(s in body("controller_batch") for s in ["__ctzsi2","selection_request","link_prepare_offer"])
print("One 118-byte controller table, 24 assignments, matched gate, no test game or CTZ helper in game batch")
