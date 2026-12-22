"""Pinned QMK gamepad hooks. No change to normal keyboard dispatch."""
from pathlib import Path

def wire_pad(patch,usb):
    descriptor='tmk_core/protocol/usb_descriptor.c'
    patch(descriptor,'#ifdef JOYSTICK_ENABLE\n#    ifndef JOYSTICK_SHARED_EP',
          '#if defined(JOYSTICK_SHARED_EP)\n#    ifndef JOYSTICK_SHARED_EP')
    k='quantum/keyboard.c'
    patch(k,'static bool matrix_task(void) {',
          '''static matrix_row_t matrix_previous[MATRIX_ROWS];
static bool matrix_task(void) {''')
    patch(k,'    static matrix_row_t matrix_previous[MATRIX_ROWS];\n    gaming_resume();',
          '''    gaming_resume();
    if (game_active()) {
        bool changed = game_pass(matrix_previous, true);
        if (!changed) generate_tick_event();
        return changed;
    }''')
    # Between existing service blocks, never instead of them. Housekeeping
    # and Raw HID must run even during a continuous stream of changes.
    patch(k,'    trace_finish(TimerWork, timers);','''    trace_finish(TimerWork, timers);
    if (game_active() && game_pass(matrix_previous, false)) {
        last_matrix_activity_trigger();
        activity_has_occurred = true;
    }''')
    patch(k,'    screen_service(activity_has_occurred);','''    if (game_active() && game_pass(matrix_previous, false)) {
        last_matrix_activity_trigger();
        activity_has_occurred = true;
    }
    screen_service(activity_has_occurred);''')
    driver='tmk_core/protocol/chibios/usb_driver.c'
    for ep in ['endpoint->config.ep','ep']:
        call='usbStartTransmitI('+('endpoint->config.usbp' if ep!='ep' else 'usbp')+', '+ep+', buffer, n);'
        patch(driver,call,call+'\n            k_usb_launch('+ep+');')
    with Path(usb).open('a') as out:
        out.write("""
#include "gaming/controller.h"
#include "gaming/post.h"
_Static_assert(REPORT_ID_JOYSTICK==7 && sizeof(report_joystick_t)==9,"gamepad wire layout");
_Static_assert(SHARED_EPSIZE>=sizeof(report_joystick_t),"shared endpoint capacity");
uint16_t game_frame_number(void) {
    return usbGetFrameNumberX(usb_endpoints_in[USB_ENDPOINT_IN_SHARED].config.usbp) & 1023;
}
RAM_FN bool controller_usb(const pad_state_t *state) {
    usb_endpoint_in_t *endpoint=&usb_endpoints_in[USB_ENDPOINT_IN_SHARED];
    k_usb_prepare(endpoint->config.ep);
    bool ok=game_post(endpoint,state);
    k_report(ok);
    return ok;
}
""")
