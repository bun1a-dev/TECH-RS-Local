#!/bin/bash
# Pierwsze wgranie po drutach: pierwsze-wgranie.sh pi@ADRES_RASPBERRY. Modul musi byc juz odblokowany (docs/instalacja.md).
set -e; PI=${1:?podaj np. pi@raspberrypi.local}; R=$(cd "$(dirname "$0")/.." && pwd); cd $R/build/out
PYTHONPATH=$R/tools python3 -c "
import struct; from obraz import crc
d=open('a.bin','rb').read(); open('meta.bin','wb').write(struct.pack('<8I',0x5AFE5060,0,len(d),crc(d),*[0xFFFFFFFF]*3,0))"
cat > wgraj.tcl <<'T'
init
reset halt
foreach {f a} {boot.bin 0x08000000 meta.bin 0x08008000 a.bin 0x08010000} { flash write_image erase $f $a bin; verify_image $f $a bin; echo "OK $f" }
reset run
shutdown
T
scp -q boot.bin meta.bin a.bin wgraj.tcl $R/tools/openocd-rpi4.cfg $PI:
ssh $PI 'sudo timeout -k 1 120 openocd -f openocd-rpi4.cfg -f wgraj.tcl 2>&1 | grep -E "^OK|rror"; rm -f boot.bin meta.bin a.bin'
