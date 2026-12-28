#!/bin/bash
# Pobiera NuttX 13.1.1, naklada poprawki i ustawia konfiguracje. Wymaga: git, python3 (venv), arm-none-eabi-gcc + newlib, make, gperf, kbd, font Liberation Sans.
set -e; R=$(cd "$(dirname "$0")" && pwd); B=$R/build; mkdir -p $B/out; cd $B
[ -d nuttx ] || git clone -q --depth 1 -b nuttx-13.1.1 https://github.com/apache/nuttx nuttx 2>/dev/null
[ -d apps ] || git clone -q --depth 1 -b nuttx-13.1.1 https://github.com/apache/nuttx-apps apps 2>/dev/null
[ -d venv ] || { python3 -m venv venv; venv/bin/pip -q install kconfiglib pillow aioesphomeapi; }
install -m 755 $R/nuttx/kconfig-tweak venv/bin/kconfig-tweak; export PATH=$B/venv/bin:$PATH
grep -q noinit nuttx/boards/arm/stm32f2/emw3162/scripts/ld.script || git -C nuttx apply $R/nuttx/nuttx-13.1.1.patch
# NuttX daje plytce EMW3162 tabele radia (NVRAM) od Particle Photon, z odwrotnym przelacznikiem antenowym: ok. 20 dB straty w obie strony.
# Wartosci dla EMW3162 wg MXCHIP: github.com/MXCHIP-EMW/WICED-for-EMW, patches/EMW3162/wifi_nvram_image.h
for z in boardtype=0x05a0 boardrev=0x1301 maxp2ga0=68 ofdm2gpo=0x44444444 mcs2gpo0=0x3333 mcs2gpo1=0x6333 pa0b0=0x133E pa0b1=0xFDBA pa0b2=0xFF53 swctrlmap_2g=0x050c050c,0x030a030a,0x030a030a,0x0,0x1ff; do
  sed -i -E "s/\"${z%%=*}=[^\"]*\"/\"$z\"/" nuttx/boards/arm/stm32f2/photon/src/stm32_wlan_firmware.c
done
[ -L apps/panel ] || ln -s $R/firmware/app apps/panel
python3 $R/tools/fonts.py; cd nuttx; ./tools/configure.sh -E -l emw3162:wlan >$B/out/konfiguracja.log 2>&1
d(){ for k; do kconfig-tweak --disable $k; done; }; e(){ for k; do kconfig-tweak --enable $k; done; }; v(){ kconfig-tweak --set-val $1 $2; }
d SYSTEM_NSH NSH_LIBRARY NSH_READLINE NSH_BUILTIN_APPS NETUTILS_TELNETD SYSTEM_TELNETD SYSTEM_PING USART1_SERIAL_CONSOLE SYSLOG_CHAR SYSLOG_CONSOLE DEV_CONSOLE WIRELESS_WAPI_CMDTOOL ARCH_LEDS BUILTIN NETUTILS_NETINIT FS_PROCFS INTELHEX_BINARY
e STM32_USART1 APP_PANEL BOARD_LATE_INITIALIZE RAMLOG RAMLOG_SYSLOG WIRELESS_WAPI NETUTILS_NETLIB NETUTILS_DHCPC BOARDCTL BOARDCTL_RESET NET_ICMP_SOCKET NET_SOCKOPTS NET_TCPBACKLOG CLOCK_MONOTONIC NO_SERIAL_CONSOLE LIBC_NETDB
e DEBUG_FEATURES DEBUG_ERROR DEBUG_WIRELESS DEBUG_WIRELESS_ERROR DEBUG_SYMBOLS STACK_COLORATION
v USEC_PER_TICK 1000; v BOARD_RESET_ON_ASSERT 2; v USART1_BAUD 9600; v USART1_RXBUFSIZE 1024; v RAMLOG_BUFSIZE 4096; v INIT_STACKSIZE 3072; v PTHREAD_STACK_DEFAULT 4096; v NET_TCP_PREALLOC_CONNS 8; v NET_TCP_MAXRTX 5; v NET_TCP_WAIT_TIMEOUT 10; v BOARD_INITTHREAD_STACKSIZE 4096
kconfig-tweak --set-str RAMLOG_BUFFER_SECTION .noinit
kconfig-tweak --set-str INIT_ENTRYPOINT panel_main
make olddefconfig >>$B/out/konfiguracja.log 2>&1
echo "Gotowe. Teraz: ./buduj.sh"
