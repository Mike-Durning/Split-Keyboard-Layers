"""Apply only to the disposable pinned tree, aborting on ambiguous hooks."""
from pathlib import Path
import json, shutil, re
from schema import enforce

km=Path('keyboards/splitkb/kyria/rev3/keymaps/vial_full')
board=km.parents[1]/'keyboard.json'
root=Path('kyria_custom')
folders=('board','scan','metrics','split','display','gaming')
for d in folders:
    shutil.copytree(Path('/job')/d,root/d)
sources=' '.join(p.as_posix() for p in sorted(root.rglob('*.c')))

def patch(path, old, new, times=1):
    f=Path(path)
    text=f.read_text()
    if text.count(old)!=times: raise ValueError((str(f),old,text.count(old)))
    f.write_text(text.replace(old,new))

def include(path):
    f=Path(path)
    f.write_text('#include "board/contract.h"\n'+f.read_text())

def save(p,obj): p.write_text(json.dumps(obj,indent=2)+'\n')

enforce()
data=json.loads(re.sub(r'//[^\n]*','',board.read_text()))
for key in ['rgblight','rgb_matrix','ws2812']: del data[key]
del data['features']['rgb_matrix']
save(board,data)
kmjson=json.loads((km/'keymap.json').read_text())
del kmjson['config']['rgb_matrix']
assert not kmjson.pop('config')
removed=[]
for l,layer in enumerate(kmjson['layers']):
    for i,k in enumerate(layer):
        if k.startswith('RGB_'):
            removed.append([l,i,k])
            layer[i]='KC_NO'
assert len(removed)==9 and all(l==6 for l,_,_ in removed)
save(Path('/out/removed.json'),removed)
save(km/'keymap.json',kmjson)
vial=json.loads((km/'vial.json').read_text())
assert vial.pop('lighting')=='vialrgb'
vial['lighting']='none'  # non-lighting marker used by rev3's Vial definition
save(km/'vial.json',vial)
for key in ('RGB_MATRIX_FRAMEBUFFER_EFFECTS','RGB_MATRIX_KEYPRESSES'):
    patch(km/'config.h','#define '+key,'')
with (km/'config.h').open('a') as f:
    f.write("""
#define OLED_BLOCK_TYPE uint32_t
#define OLED_UPDATE_PROCESS_LIMIT 1
#define OLED_UPDATE_INTERVAL 50
#define MAX_QUEUED_ENCODER_EVENTS 32
#define USB_POLLING_INTERVAL_MS 1
#define JOYSTICK_SHARED_EP
#define JOYSTICK_AXIS_COUNT 6
#define JOYSTICK_AXIS_RESOLUTION 8
#define JOYSTICK_MAX_VALUE 127
#define JOYSTICK_BUTTON_COUNT 12
""")
patch(km/'rules.mk','VIALRGB_ENABLE = yes','VIALRGB_ENABLE = no')
with (km/'rules.mk').open('a') as f:
    f.write("""
NKRO_ENABLE = yes
RGBLIGHT_ENABLE = no
RGB_MATRIX_ENABLE = no
CUSTOM_MATRIX = yes
DEBOUNCE_TYPE = custom
SPLIT_TRANSPORT = custom
EXTRAINCDIRS += kyria_custom
LDFLAGS += -Wl,-Map=/out/candidate.map,--cref
SRC += """+sources+'\n')

flash='platforms/chibios/drivers/wear_leveling/wear_leveling_rp2040_flash.c'
include(flash)
patch(flash,'    interrupts = save_and_disable_interrupts();',
      '    if (!scanner_park()) return false;\n    interrupts = save_and_disable_interrupts();',2)
patch(flash,'    restore_interrupts(interrupts);','    scanner_resume();\n    restore_interrupts(interrupts);',2)
boot='platforms/chibios/bootloaders/rp2040.c'
include(boot)
for call in ['mcu_reset','bootloader_jump']:
    patch(boot,call+'(void) {',call+'(void) {\n    scanner_stop();')

keyboard='quantum/keyboard.c'
include(keyboard)
patch(keyboard,'    quantum_task();','    k_end();\n    quantum_task();')
suspend='platforms/chibios/suspend.c'
include(suspend)
patch(suspend, '    wait_ms(17);', '''    for (unsigned i = 0; i < 17; ++i) {
        k_suspend_tick();
        wait_ms(1);
    }''')
patch(keyboard,'''    oled_task();
#    if OLED_TIMEOUT > 0
    // Wake up oled if user is using those fabulous keys or spinning those encoders!
    if (activity_has_occurred) oled_on();
#    endif''','    screen_service(activity_has_occurred);')
usb='tmk_core/protocol/chibios/usb_main.c'
include(usb)
for args in ['USB_ENDPOINT_IN_KEYBOARD, &report->mods, 8','USB_ENDPOINT_IN_KEYBOARD, report, KEYBOARD_REPORT_SIZE',
             'USB_ENDPOINT_IN_SHARED, report, sizeof(report_nkro_t)']:
    patch(usb,'send_report('+args+');','k_usb_prepare(usb_endpoints_in['+args.split(',')[0]+'].config.ep); k_report(send_report('+args+'));')

from hooks import wire_d
wire_d(patch,include)
from melee import wire_pad
wire_pad(patch,usb)

split='quantum/split_common/split_util.c'
include(split)
patch(split,'return connection_errors < SPLIT_MAX_CONNECTION_ERRORS;', 'return link_connected();')
dynamic='quantum/dynamic_keymap.c'
include(dynamic)
for args in ['keycode(layer_num, row, column)','encoder(layer_num, encoder_idx, clockwise)']:
    patch(dynamic,'return dynamic_keymap_get_'+args+';',
          'uint16_t code = dynamic_keymap_get_'+args+';\n        return k_obsolete(code) ? KC_NO : code;')
for name in ['config.h','keymap.json','vial.json','rules.mk']:
    shutil.copy(km/name,Path('/out')/name)
shutil.copy(board,'/out/keyboard.json')
