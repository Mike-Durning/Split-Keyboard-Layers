"""D integration points in the disposable pinned QMK source."""
def wire_d(patch,include):
    keyboard='quantum/keyboard.c'
    patch(keyboard,'    static matrix_row_t matrix_previous[MATRIX_ROWS];',
          '    static matrix_row_t matrix_previous[MATRIX_ROWS];\n    gaming_resume();')
    patch(keyboard,'    const bool process_keypress = should_process_keypress();',
          '''    const bool process_keypress = should_process_keypress();
    if (process_keypress) gaming_batch(matrix_previous);''')
    patch(keyboard,'if (process_keypress) {','if (process_keypress && !gaming_skip(row,col)) {')
    patch(keyboard,'    k_end();\n    quantum_task();',
          '''    k_end();
    uint32_t timers = trace_start();
    quantum_task();
    trace_finish(TimerWork, timers);''')
    patch(keyboard,'#include "board/contract.h"','#include "metrics/metrics.h"')

    patch(keyboard,'                    action_exec(MAKE_KEYEVENT(row, col, key_pressed));',
        '''                    uint32_t action_start=trace_start();
                    action_exec(MAKE_KEYEVENT(row, col, key_pressed));
                    trace_finish(QmkWork,action_start);''')
    action='quantum/action_util.c'
    report='tmk_core/protocol/report.c'
    for f,n in [(action,1),(report,6)]:
        include(f)
        patch(f,'host_can_send_nkro() && keymap_config.nkro','host_can_send_nkro() && gaming_nkro()',n)
    patch(action,'uint8_t mods = real_mods | weak_mods;', 'uint8_t mods = real_mods | weak_mods | gaming_mods();')
    for kind,var,member,bits in [('6kro','keyboard','keys','false'),('nkro','nkro','bits','true')]:
        name=var+'_report'
        # Shadow only this function's outgoing report after copying the live QMK one.
        before='void send_'+kind+'_report(void) {\n    '+name+'->mods = get_mods_for_report();'
        patch(action,before,before+f'''
    report_{var}_t outgoing = *{name};
    gaming_overlay(outgoing.{member},sizeof outgoing.{member},{bits});
    {{ report_{var}_t *{name} = &outgoing;''')
    patch(action,'#endif\n}\n\n#ifdef NKRO_ENABLE\nvoid send_nkro_report','#endif\n    }\n}\n\n#ifdef NKRO_ENABLE\nvoid send_nkro_report')
    patch(action,'        host_nkro_send(nkro_report);\n    }','        host_nkro_send(nkro_report);\n    }\n    }')

    driver='tmk_core/protocol/chibios/usb_driver.c'
    include(driver)
    patch(driver,'usb_endpoint_in_t *endpoint = bqGetLinkX(bqp);',
          'usb_endpoint_in_t *endpoint = bqGetLinkX(bqp);\n    k_usb_post(endpoint->config.ep);')
    patch(driver,'obqReleaseEmptyBufferI(&endpoint->obqueue);',
          'k_usb_complete(ep);\n        obqReleaseEmptyBufferI(&endpoint->obqueue);')
    patch(driver,'obqResetI(&endpoint->obqueue);',
          'k_usb_reset(endpoint->config.ep); obqResetI(&endpoint->obqueue);',4)
    patch('quantum/via.c','case id_dynamic_keymap_reset: {\n            dynamic_keymap_reset();',
          'case id_dynamic_keymap_reset: {\n            dynamic_keymap_reset();\n            vial_init();')
    wire_vial(patch)
    instrument(patch)

def wire_vial(patch):
    # Refresh alongside Vial's own RAM reload. Preserve sparse combo indices.
    vial='quantum/vial.c'
    combo='quantum/process_keycode/process_combo.c'
    patch(vial,'static void reload_combo(void) {',
          'uint16_t kyria_combo_limit;\nstatic void reload_combo(void) {\n    kyria_combo_limit=0;')
    patch(vial,'key_combos[i].keycode = entry.output;',
          'key_combos[i].keycode = entry.output;\n            if(seq[0]) kyria_combo_limit=i+1;')
    patch(combo,'return VIAL_COMBO_ENTRIES;','extern uint16_t kyria_combo_limit; return kyria_combo_limit;')
    patch(combo,'#ifdef COMBO_ONLY_FROM_LAYER\n    /* Only check keycodes',
          '''    if (!combo_count() && !key_buffer_size && combo_buffer_read == combo_buffer_write) return true;
#ifdef COMBO_ONLY_FROM_LAYER
    /* Only check keycodes''')
    patch(combo,'        is_combo_key |= process_single_combo(',
          '        if (!combo->keys[0]) continue;\n        is_combo_key |= process_single_combo(')
    patch(vial,'''static void reload_key_override(void) {
    for (size_t i = 0; i < VIAL_KEY_OVERRIDE_ENTRIES; ++i)
        vial_get_key_override(i, &vial_key_overrides[i]);
}''','''static uint16_t kyria_override_limit;
static void reload_key_override(void) {
    kyria_override_limit=0;
    for (size_t i=0;i<VIAL_KEY_OVERRIDE_ENTRIES;++i)
        if(!vial_get_key_override(i,&vial_key_overrides[i]) && !vial_key_overrides[i].enabled)
            kyria_override_limit=i+1;
}''')
    patch(vial,'return VIAL_KEY_OVERRIDE_ENTRIES;', 'return kyria_override_limit;')

def instrument(patch):
    for file,name,stage,signature,args in [
        ('quantum/process_keycode/process_combo.c','process_combo','ComboWork',
         'uint16_t keycode, keyrecord_t *record','keycode,record'),
        ('quantum/process_keycode/process_key_override.c','process_key_override','OverrideWork',
         'const uint16_t keycode, const keyrecord_t *const record','keycode,record')]:
        patch(file,'bool '+name+'('+signature+') {',f'''#include "metrics/metrics.h"
static bool measured_{name}({signature});
bool {name}({signature}) {{
    uint32_t start=trace_start();
    bool ret=measured_{name}({args});
    trace_finish({stage},start);
    return ret;
}}
static bool measured_{name}({signature}) {{''')
