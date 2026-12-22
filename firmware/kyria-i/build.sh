#!/bin/bash
set -euo pipefail
python3 -B /job/profiles/generate.py --check
cd /tmp
unset QMK_USERSPACE
tar xf /input.tar
cd firmware
chmod +x util/uf2conv.py
cp ../userspace/patches/math.py lib/python/qmk/math.py
km=keyboards/splitkb/kyria/rev3/keymaps/vial_full
cp -r ../userspace/$km "$km"
mkdir -p users
cp -r ../userspace/users/vial_full users/
export SKIP_GIT=yes PYTHONDONTWRITEBYTECODE=1
sed -i 's/random.randrange(0, 2 \*\* 24 - 1)/0xB6BB0E/' util/build_id.py
python3 util/build_id.py | grep 00B6BB0E
{ arm-none-eabi-gcc --version; qmk --version; } | tee /out/tools.txt
build() {
    local name="$1" base=".build/splitkb_kyria_rev3_vial_full_rp2040_ce"
    make -j6 splitkb/kyria/rev3:vial_full CONVERT_TO=rp2040_ce SKIP_GIT=yes COLOR=false \
        UF2CONV="python3 util/uf2conv.py" >"/out/$name.log" 2>&1 || { tail -70 "/out/$name.log"; exit 1; }
    cp "$base.uf2" "/out/$name.uf2"
    cp "$base.elf" "/out/$name.elf"
    arm-none-eabi-nm -S "$base.elf" >"/out/$name.sym"
    arm-none-eabi-size "$base.elf" | tee "/out/$name.size"
    if [[ "$name" == candidate ]]; then python3 /job/stage/schema.py candidate; fi
}
build reference
echo 'c3636655a564e50ab711679af52137bd4f96e5f7967f5f36b609c8689b1f9a63  /out/reference.uf2' | sha256sum --check
python3 /job/stage/schema.py probe
make -j6 splitkb/kyria/rev3:vial_full CONVERT_TO=rp2040_ce SKIP_GIT=yes COLOR=false \
    UF2CONV="python3 util/uf2conv.py" > /out/probes.log 2>&1 || { tail -30 /out/probes.log; exit 1; }
python3 /job/stage/schema.py reference
mv .build ../reference-build
python3 /job/stage/integrate.py
build candidate
arm-none-eabi-objdump -d /out/candidate.elf > /out/candidate.asm
cp .build/obj_splitkb_kyria_rev3_vial_full_rp2040_ce/src/info_config.h /out/
cp .build/obj_splitkb_kyria_rev3_vial_full_rp2040_ce/src/keymap.c /out/
sha256sum /out/{reference,candidate}.uf2
