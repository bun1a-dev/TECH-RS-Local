#!/bin/bash
# Buduje bootloader i oba sloty: build/out/{boot,a,b}.bin. Obrazy zawieraja firmware radia Broadcom z NuttX, nie publikuj ich dalej.
R=$(cd "$(dirname "$0")" && pwd); B=$R/build; O=$B/out; export PATH=$B/venv/bin:$PATH
[ -f $B/nuttx/.config ] || { echo "Najpierw ./przygotuj.sh"; exit 1; }
$R/firmware/boot/build.sh $O || exit 1
cd $B/nuttx; L=boards/arm/stm32f2/emw3162/scripts/ld.script
for s in a:0x08010000 b:0x08080000; do
  sed -i -E "s/^  flash \(rx\).*/  flash (rx) : ORIGIN = ${s#*:}, LENGTH = 448K/" $L; rm -f nuttx nuttx.bin $L.tmp
  make -j$(nproc) >$O/build.log 2>&1 || { tr '\r' '\n' <$O/build.log | grep -aE "error|undefined ref" | head -20; exit 1; }
  python3 -c "d=open('nuttx.bin','rb').read(); d+=b'\xff'*(-len(d)%4); open('$O/${s%%:*}.bin','wb').write(d); print('slot ${s%%:*}:',len(d),'B')"; cp nuttx $O/${s%%:*}.elf
done
