# Kyria I setup

Download the [interactive physical map](https://github.com/Mike-Durning/Split-Keyboard-Layers/raw/refs/heads/main/firmware/kyria-i/Controls.html) and open it locally to see each switch and its joystick output.

**The right resting thumb is A. The left thumb at [3,5] is Mod Y.** Both switches can keep Space on your typing layer. This controller reads each physical position before QMK translates it. All eight Vial layers remain available in typing mode. The 26 unused switches have no gameplay or keyboard output in Gaming Mode. The USB half displays Melee and the other half keeps its logo. Encoders keep their existing assignments.

## Enter and leave

1. Use the [matched Kyria I firmware](README.md#downloads) on both halves. Connect USB on the left for local movement. Either hand can host.
2. Close Vial, release the keys, and open [Kyria-I-Mode.exe](https://github.com/Mike-Durning/Split-Keyboard-Layers/raw/refs/heads/main/firmware/kyria-i/downloads/Kyria-I-Mode.exe) on Windows. **Gaming Controller · Melee** selects the controller with horizontal reactivation. Wait for confirmation from both halves. You can then close the window.
3. To leave, use the mouse to choose **Keyboard**. The controller sends neutral first. Held switches that were already delivered stay silent until released. The primary can accept this command during split loss. Release everything before continuing.
4. **Check mode** reads the status. If the application is unavailable, unplug USB, release all switches and reconnect USB. Leave the TRS cable alone. Boot starts in typing mode. No mode is stored in Vial or EEPROM.

The extra USB joystick collection is present in both modes. The firmware submits controller actions only in the selected mode. Use a separate mouse to control the app. A second keyboard is optional.

## Dolphin and Slippi

In the Dolphin instance used for play, choose **Controllers → GameCube Port 1 → Standard Controller → Configure**. Save your current profile first. Select the Kyria joystick from the device list. See [Dolphin's controller guide](https://dolphin-emu.org/docs/guides/configuring-controllers/).

The optional [DInput template](Kyria-I.ini) assumes `DInput/0/Kyria rev3`. To find your installation's profile folder, save a new uniquely named controller profile and locate that file in the emulator's user directory. Put the template alongside it under a new name if needed. Reopen the controller settings, load the profile and select the actual Kyria device again. Leave your existing profile intact. The template is untested on this PC. Some Slippi builds or backends use different device and axis names. The physical table below is the fallback.

Use the live controller indicators to check direction signs and neutral. Assign the digital trigger clicks and analog inputs separately. A full trigger moves both, so use the input selector to distinguish them. Map the **positive half** of Z and Z rotation for the analog inputs. The shield modifiers use that same R axis. Start with zero added dead zone for the triggers. Leave Dolphin stick modifier bindings empty. Save this as its own profile. See [Dolphin's DirectInput naming](https://github.com/dolphin-emu/dolphin/blob/master/Source/Core/InputCommon/ControllerInterface/DInput/DInputJoystick.cpp) and [Slippi's GameCube input groups](https://github.com/project-slippi/Ishiiruka/blob/master/Source/Core/Core/HW/GCPadEmu.cpp).

## Physical controls

Matrix coordinates are zero-based. The button numbers below start at zero. If a tester starts at one, add one to the button number. Xr, Yr and Zr are the three rotation axes. GameCube labels identify controller actions.

| Row, column | Action | Joystick output |
|---|---|---|
| [1,4] | Main Left | X− |
| [1,3] | Main Down | Y+ |
| [1,2] | Main Right | X+ |
| [5,5] | Main Up | Y− |
| [1,5] | L shield | Button 5 and Zr+ |
| [3,1] | Mod X | Adjust main stick components |
| [3,5] | Mod Y | Adjust main stick components |
| [4,2] | R trigger | Button 6 and Z+ |
| [4,3] | Y jump | Button 3 |
| [4,4] | Light shield | Z+ at 24/127 |
| [4,5] | Mid shield | Z+ at 47/127 |
| [5,2] | B special | Button 1 |
| [5,3] | X jump | Button 2 |
| [5,4] | Z grab | Button 4 |
| **[7,5]** | **A attack** | **Button 0** |
| [6,0] | C-left | Xr− |
| [7,3] | C-up | Yr− |
| **[7,1]** | **C-right** | **Xr+** |
| [7,0] | C-down | Yr+ |
| [0,6] | Start | Button 7 |
| [0,5] | D-pad left | Button 8 |
| [0,4] | D-pad down | Button 9 |
| [0,3] | D-pad up | Button 10 |
| [0,2] | D-pad right | Button 11 |

## Stick and shield choices

These values give the magnitude of each stick component while a direction is held. The signed scale runs from −127 to +127. Unpressed components stay at zero.

| Held modifier | Main X | Main Y |
|---|---:|---:|
| None | 127 | 127 |
| Mod X | 84 | 43 |
| Mod Y | 43 | 84 |
| Both | 64 | 64 |

The C-stick uses full components. Up and Down cancel each other and each C-stick axis cancels independently. Neither participates in horizontal priority. A full R overrides mid, which overrides light. Releasing a stronger input restores any weaker hold. Partial shields never set the digital click. Full L is independent. Calibration, dead zones, gate shape and emulator scaling can change the final in-game values. Verify the intended movements and shield strengths before relying on them. The [master profile](profiles/master.json) defines the defaults.

## Check reactivation

Hold Left, tap Right, release Right and keep holding Left. The three main X states should be −127, +127 and −127. Repeat mirrored. Lifting the suppressed direction leaves the winner active. Pressing both in one accepted scan ties at zero until one is released. Other actions stay held. Each change produces at most one combined joystick report per delivered half-state. Two different halves can deliver separate batches. There is no timed sequence or forced neutral delay.

Both edges use independent eager 5 ms lockouts. A release after the press lockout qualifies on detection. Inside a lockout, qualification waits for expiry and uses the current switch state. That protects against chatter but can filter very short repetitions. See the [stock comparison and measured latency](COMPARISON.md). Check frame timing, physical switch reliability and emulator compatibility on your setup.
