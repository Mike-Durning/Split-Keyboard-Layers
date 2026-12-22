# Adding a game to the shared controller

Run these commands from `firmware/kyria-i`. The firmware and Windows tools use the same resolved definitions. Keyboard is always the startup mode. Only Melee is installed in this release. Use the mouse to switch. No physical shortcut, typing layout edit or extra Vial layer is involved.

## Ownership

- `profiles/master.json` sets the schema, default ID, named roles, switches, output actions, behavior and per-switch lockout exceptions. The board and controller implementation stay in C.
- `profiles/games/melee.json` provides a stable ID, a display name, labels and one override for horizontal reactivation. All positions, outputs, stick sizes and lockouts currently follow the master.
- `tests/example.json` demonstrates a second controller with a swapped pair of buttons, a fixed position, a disabled action, a zero axis component, different lockouts and neutral opposites. Tests compile it together with Melee. It is excluded from the release.

## Authoring a controller

Create a JSON file under `profiles/games`. A minimal example follows.

~~~json
{
  "schema": 1,
  "id": 2,
  "name": "Training",
  "outputs": {"primary": 3, "jump_alt": 0},
  "behavior": {"reactivate": false}
}
~~~

This game keeps the master's physical positions. A later move of primary also moves Training's button 3. Adding `"positions": {"primary": [2, 6]}` pins just that switch. Avoid conflicts with other active roles. Swap the displaced output or disable it explicitly.

| Group | Rules |
|---|---|
| Identity | Unique numeric ID from 1 to 65535. Use a distinct short ASCII name, up to 19 characters. Keep IDs stable. |
| positions | Map role IDs to a valid zero-based [row, column] on the 50-switch matrix. Null disables a role. |
| outputs | Use button numbers 0–11 or the axis and trigger names from the master. The combined triggers also own buttons 5 and 6. Null disables an output. Zero is button 0. |
| labels | Optional game names for the resolved map. Labels never control routing. |
| behavior | Each component inherits independently. Stick components are 0–127. Partial shields must satisfy 0 ≤ light < mid < 127. The full trigger clicks at 127. The reactivation field accepts true or false. Press and release lockouts are 1–20 ms. |
| exceptions | Up to eight entries such as `"1,4": 7` set both lockouts at a physical position. Null suppresses that master's exception. Removing the field restores inheritance. |

## Preview, reset and build

Use Python 3.12. Preview prints the resolved positions, outputs and pinned fields for each game. A missing field always inherits. For a before/after comparison, keep the prior profiles directory separately and pass its path.

~~~powershell
python -B profiles/generate.py
python -B profiles/generate.py --compare ../previous/profiles
python -B profiles/generate.py --reset training.json outputs primary
~~~

The reset example above would be rejected while the swapped jump button still occupies button 0. Remove both related overrides together in the JSON. To preview a valid single reset, try the following with the example Training file installed.

~~~powershell
python -B profiles/generate.py --reset training.json behavior reactivate
python -B profiles/generate.py --reset training.json behavior reactivate --write
python -B profiles/generate.py --write
python -B profiles/generate.py --check
~~~

A reset without `--write` is a preview. Conflicts fail before the game file is rewritten. The generator writes `gaming/catalog.c`, `gaming/catalog.h`, `recorder/Installed.cs` and `Resolved.md`. The generated report lists pinned fields and fully resolved values. Keep the historical Melee oracle and reference diagram separate from any intentional new layouts.

Rebuild the firmware and matching Windows programs using BUILD.md. Keep board-specific tests, add a game-specific reference fixture and update shipping assertions for the intended installed set. The template, diagram and timing prompts in this kit describe the original Melee mapping. Review them after changing that mapping.

Updating the master or engine requires rebuilding once and installing the same new firmware on both halves. Selecting a game already installed needs no reflash. The software switch presents Keyboard and the default game. The matched recorder accepts `--profile 2` for the example if compiled. `--defaults` returns to Keyboard. The joystick identity remains the same, so the emulator may need its own controller mapping. Live editing and persistent game storage are outside this release.
