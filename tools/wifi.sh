#!/bin/bash
# Zapisuje w module siec Wi-Fi, klucz aktualizacji i MAC (przez druty): wifi.sh pi@ADRES_RASPBERRY. Haslo nie trafia do firmware.
set -e -o pipefail; umask 077; PI=${1:?podaj np. pi@raspberrypi.local}; R=$(cd "$(dirname "$0")/.." && pwd); K=$R/ota.key
[ -s $K ] || head -c 32 /dev/urandom >$K; chmod 600 $K; scp -q $R/tools/openocd-rpi4.cfg $PI:
read -rp "Nazwa sieci 2,4 GHz (WPA2): " S; read -rsp "Haslo (nie widac go przy pisaniu): " P; echo; read -rp "MAC z naklejki modulu Wi-Fi, 12 znakow: " M
S="$S" P="$P" M="$M" K="$K" python3 -c '
import os,sys,struct,re
s=os.environ["S"].encode(); p=os.environ["P"].encode(); k=open(os.environ["K"],"rb").read(); m=re.sub("[^0-9A-Fa-f]","",os.environ["M"])
if not (0<len(s)<=32 and 8<=len(p)<=63 and len(k)==32 and len(m)==12): sys.exit("Zla dlugosc nazwy, hasla albo MAC")
sys.stdout.buffer.write(struct.pack("<I36s68s32s6sxx",0x31474643,s,p,k,bytes.fromhex(m)))' | ssh $PI 'umask 077; cat >/dev/shm/cfg.bin; [ $(stat -c %s /dev/shm/cfg.bin) = 148 ] || { rm -f /dev/shm/cfg.bin; exit 1; }
ok=1; for i in $(seq 12); do
  if sudo timeout -k 1 20 openocd -f openocd-rpi4.cfg -c "init; reset halt; flash write_image erase /dev/shm/cfg.bin 0x08004000 bin; verify_image /dev/shm/cfg.bin 0x08004000 bin; echo ZAPISANE; reset run; shutdown" >/tmp/cfg.log 2>&1 && grep -q ^ZAPISANE /tmp/cfg.log; then ok=0; break; fi
  echo "proba $i: brak polaczenia z modulem, probuje dalej"; sleep 2; done
rm -f /dev/shm/cfg.bin; exit $ok' || { echo "NIE ZAPISANO. Sprawdz zasilanie i druty."; exit 1; }
unset P; echo "Zapisane i sprawdzone. Modul sie restartuje."
