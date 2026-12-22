"""Measure the stock ARM ABI. Require byte-for-byte address equality at compile time."""
from pathlib import Path
import struct, json, subprocess, sys

schemas = {
    'quantum/nvm/eeprom/nvm_dynamic_keymap.c': """
    TOTAL_EEPROM_BYTE_COUNT EECONFIG_SIZE VIA_EEPROM_MAGIC_ADDR
    VIA_EEPROM_LAYOUT_OPTIONS_ADDR VIA_EEPROM_LAYOUT_OPTIONS_SIZE VIA_EEPROM_CUSTOM_CONFIG_ADDR
    VIA_EEPROM_CUSTOM_CONFIG_SIZE DYNAMIC_KEYMAP_EEPROM_ADDR DYNAMIC_KEYMAP_LAYER_COUNT
    MATRIX_ROWS MATRIX_COLS NUM_ENCODERS VIAL_ENCODERS_EEPROM_ADDR VIAL_ENCODERS_SIZE
    VIAL_QMK_SETTINGS_EEPROM_ADDR VIAL_QMK_SETTINGS_SIZE VIAL_TAP_DANCE_EEPROM_ADDR
    VIAL_TAP_DANCE_SIZE VIAL_COMBO_EEPROM_ADDR VIAL_COMBO_SIZE VIAL_KEY_OVERRIDE_EEPROM_ADDR
    VIAL_KEY_OVERRIDE_SIZE VIAL_ALT_REPEAT_KEY_EEPROM_ADDR VIAL_ALT_REPEAT_KEY_SIZE
    DYNAMIC_KEYMAP_MACRO_EEPROM_ADDR DYNAMIC_KEYMAP_MACRO_EEPROM_SIZE DYNAMIC_KEYMAP_MACRO_COUNT
    DYNAMIC_KEYMAP_EEPROM_MAX_ADDR VIAL_PROTOCOL_VERSION
    """,
    'platforms/chibios/drivers/wear_leveling/wear_leveling_rp2040_flash.c': """
    WEAR_LEVELING_RP2040_FLASH_SIZE WEAR_LEVELING_RP2040_FLASH_BASE WEAR_LEVELING_BACKING_SIZE
    WEAR_LEVELING_LOGICAL_SIZE BACKING_STORE_WRITE_SIZE
    """
}
def add_probes():
    for name, spec in schemas.items():
        fields = ', '.join(spec.split())
        with open(name,'a') as f:
            f.write('\n__attribute__((used,section(".kyria_schema"))) const uint32_t schema_' +
                    Path(name).stem + '[] = {' + fields + '};\n')

def read_schema(target):
    values = {}
    for name, spec in schemas.items():
        obj, = Path('.build').rglob(Path(name).stem+'.o')
        raw = Path('/tmp/'+obj.stem+'.bin')
        subprocess.run(['arm-none-eabi-objcopy','-O','binary','--only-section=.kyria_schema',obj,raw],check=True)
        fields = spec.split()
        values.update(zip(fields,struct.unpack('<%dI'%len(fields),raw.read_bytes())))
    Path('/out/'+target+'-schema.json').write_text(json.dumps(values,indent=2)+'\n')
    return values

def enforce():
    baseline = json.loads(Path('/out/reference-schema.json').read_text())
    for name, spec in schemas.items():
        with open(name,'a') as f:
            for k in spec.split():
                f.write(f'_Static_assert(({k}) == {baseline[k]}u, "Storage compatibility: {k}");\n')

if __name__=='__main__':
    if sys.argv[1]=='probe': add_probes()
    else: read_schema(sys.argv[1])
