#!/bin/bash
O=${1:-.}; cd "$(dirname "$0")"; arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -Os -ffreestanding -nostdlib -Wall -Wextra -fno-tree-loop-distribute-patterns -Wl,-Ttext=0x08000040 -Wl,--section-start=.v=0x08000000 -Wl,-e,main -Wl,--no-warn-rwx-segments boot.c -o "$O/boot.elf" && arm-none-eabi-objcopy -O binary "$O/boot.elf" "$O/boot.bin" && echo "bootloader: $(stat -c %s "$O/boot.bin") B"
