# Reproducing Kyria I

The overlay in this directory targets splitkb/kyria/rev3:vial_full and CONVERT_TO=rp2040_ce. It uses the Splitkb userspace's vial_full keymap, power LED hook and math.py patch. The in-tree vial keymap differs. Only the disposable build tree is edited. Source additions are GPL-2.0-or-later. Upstream notices and licenses apply to the components.

## Inputs

| Component | Pin |
|---|---|
| [Vial-QMK](https://github.com/vial-kb/vial-qmk/tree/dd43959ae5c08d8a28d38a1acf7b04e86b14a344) | dd43959ae5c08d8a28d38a1acf7b04e86b14a344 |
| [Splitkb userspace, vial](https://github.com/splitkb/qmk_userspace/tree/363a2f5afb7ae6034d8ed99bc29e15b988c059ff) | 363a2f5afb7ae6034d8ed99bc29e15b988c059ff |
| ChibiOS | 8bd61b804303f1614d574546c2dd735eeabb09f5 |
| ChibiOS-Contrib | 3ac181e4ca5cafddaf8b472baa1d09c2b24c77b6 |
| Pico SDK | d0c5cac430cc955b65efa0e899748853d9a80928 |
| printf | c2e3b4e10d281e7f0f694d3ecbd9f320977288cc |
| LUFA | 549b97320d515bfca2f95c145a67bd13be968faa |
| Compiler | ARM GCC 15.2.0, QMK CLI 1.2.0 |

The build reads two unmodified source trees from `input.tar`. Run the following in a fresh directory with Bash and Git. Keep line endings as LF. The pinned Vial-QMK tree records the five submodule revisions above.

~~~bash
set -eu
git -c core.autocrlf=false clone https://github.com/vial-kb/vial-qmk.git firmware
git -C firmware -c core.autocrlf=false checkout dd43959ae5c08d8a28d38a1acf7b04e86b14a344
git -C firmware -c core.autocrlf=false submodule update --init lib/chibios lib/chibios-contrib lib/pico-sdk lib/printf lib/lufa
git -c core.autocrlf=false clone https://github.com/splitkb/qmk_userspace.git userspace
git -C userspace -c core.autocrlf=false checkout 363a2f5afb7ae6034d8ed99bc29e15b988c059ff
tar --exclude=.git -cf input.tar firmware userspace
~~~

## Build the images and replay the test

Place `input.tar` in this directory alongside `build.sh`. Archive timestamps can vary. The build checks the stock UF2 against a fixed SHA-256 before proceeding. Run the following from `firmware/kyria-i` in PowerShell with Docker in Linux container mode and Python 3.12. Use a fresh virtual environment and an empty output directory. The container uses the host's pinned image and runs offline after the pull.

~~~powershell
$ErrorActionPreference = 'Stop'
$src = (Resolve-Path '.').Path
$tar = (Resolve-Path 'input.tar').Path
$out = (New-Item -ItemType Directory 'artifacts').FullName
$img = 'ghcr.io/qmk/qmk_cli@sha256:b7d7fa8fb4432b569931de5ad59098cb788f440ed61a62c5126746b71aee0f4a'
$mounts = @('--rm','--network','none','--mount',"type=bind,source=$src,target=/job,readonly",'--mount',"type=bind,source=$tar,target=/input.tar,readonly",'--mount',"type=bind,source=$out,target=/out",'--entrypoint','/bin/bash')
docker pull $img
if ($LASTEXITCODE) { throw 'Image pull failed' }
docker run @mounts $img /job/build.sh
if ($LASTEXITCODE) { throw 'Firmware build failed' }
docker run @mounts $img /job/test.sh
if ($LASTEXITCODE) { throw 'Native simulation failed' }

python -m pip install unicorn==2.1.4
if ($LASTEXITCODE) { throw 'Emulator install failed' }
python -B tests/verify.py $out downloads
if ($LASTEXITCODE) { throw 'Binary audit failed' }
python -B tests/stock_comparison.py $out
if ($LASTEXITCODE) { throw 'Stock replay failed' }
Get-FileHash "$out/reference.uf2","$out/candidate.uf2"
~~~

Compare the two hashes to [SHA256SUMS.txt](SHA256SUMS.txt). `reference.uf2` matches the original Vial Full rollback and `candidate.uf2` matches the Kyria I image for both halves. The [replay](COMPARISON.md) checks both hashes and executes the filters and keyboard report paths without opening a USB device.

The stock Vial storage marker is specific to this layout. The build probes the stock storage addresses, asserts the candidate layout at compile time and checks it again in the binary audit. Review these constraints before changing targets or data layouts.

## Build the Windows switch and run the additional tests

Use the same PowerShell session after the build and native simulations. The Windows mode switch needs the .NET Framework 4 C# compiler and Windows Forms. The optional timing tools also use Visual Studio Build Tools with MSVC x64 and the Windows SDK.

~~~powershell
python -B recorder/build.py $out --simulate
if ($LASTEXITCODE) { throw 'Recorder simulation failed' }
foreach ($test in 'analysis','controller_contract','melee_trace','compatibility','queue_image','turn_image') {
    python -B "tests/$test.py" $out
    if ($LASTEXITCODE) { throw "$test failed" }
}
python -B tests/profiles.py
if ($LASTEXITCODE) { throw 'Profile tests failed' }
python -B tests/events.py
if ($LASTEXITCODE) { throw 'Timeline tests failed' }
python -B timing/build.py $out
if ($LASTEXITCODE) { throw 'Timing simulation failed' }
~~~

`recorder/build.py` creates `Kyria-I-Mode.exe` and two optional recorders in `artifacts`. The executable is unsigned. Rebuilt Windows files may differ in compiler timestamps and generated identifiers. The tests use simulated peripherals, temporary mappings and synthetic events. They do not flash a controller or start a trace.

Read [PROFILES.md](PROFILES.md) before changing game definitions. Regenerate the shared firmware and host catalog together with `python -B profiles/generate.py --write`. The linked-image comparison is pinned to the published UF2s. Keep its reference results separate from a changed build.
