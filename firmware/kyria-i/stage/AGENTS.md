# Vendor integration

Inherits ../AGENTS.md. schema.py measures the original ARM ABI and adds static storage assertions before the customized link. integrate.py stages only the requested rev3 Full keymap and explicit hooks in /tmp/firmware. Never apply these edits in place to upstream or the handoff.

Fail on an unexpected hook count or changed stock image. Review the generated JSON, USB and EEPROM behavior whenever either revision changes. Keep the production build free of simulation headers.

hooks.py owns QMK interception, Vial cache bounds and USB lifecycle hooks. Generated firmware uses a temporary report copy. The NKRO descriptor augments only the shared interface. Inspect the compiled endpoint callbacks, normal bypass and EEPROM offsets before release.

melee.py enables just the pinned QMK joystick collection and serializes the completed gamepad snapshot to shared report ID 7. Keep the generic joystick task disabled. Check the exact descriptor, endpoint storage size, completion path and Vial compatibility with tests/verify.py.

melee.py installs three bounded checkpoints inside keyboard_task and the USB launch hooks for immediate and queued transfers. The normal matrix, timer, encoder, display and USB paths remain present. Regenerate the disposable tree and run tests/verify.py and tests/queue_image.py on each candidate.

melee.py retains its existing integration name. It emits the common controller_usb adapter for every table. Keep all game-specific bindings in profiles.
