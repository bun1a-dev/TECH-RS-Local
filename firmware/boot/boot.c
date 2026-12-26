/* Bootloader ST-5060: wybiera slot, nowej wersji daje 3 proby, potem wraca do sprawdzonej */
#include "../app/flash_map.h"
#define M ((const struct meta_s *)META_ADDR)
static void prog(uint32_t a, uint32_t v)
{
  REG(0x40023C04) = 0x45670123; REG(0x40023C04) = 0xCDEF89AB;
  while (REG(0x40023C0C) & (1u << 16));
  REG(0x40023C0C) = 0xF2; REG(0x40023C10) = (2u << 8) | 1; REG(a) = v; __asm volatile("dsb");
  while (REG(0x40023C0C) & (1u << 16));
  REG(0x40023C10) = 1u << 31;
}
static int ok(const struct meta_s *m)
{
  if (m->magic != META_MAGIC || m->slot > 1 || m->size < 1024 || m->size > SLOT_MAX || (m->size & 3)) return 0;
  return hw_crc(slot_addr(m->slot), m->size) == m->crc;
}
static void __attribute__((noreturn)) run(uint32_t a)
{
  REG(0x40023800 + 0x30) &= ~(1u << 12);
  REG(0x40003000) = 0x5555; REG(0x40003004) = 6; REG(0x40003008) = 4095; REG(0x40003000) = 0xAAAA; REG(0x40003000) = 0xCCCC; /* watchdog ok. 32 s */
  REG(0xE000ED08) = a;
  __asm volatile("msr msp, %0\n bx %1" :: "r"(REG(a)), "r"(REG(a + 4)));
  __builtin_unreachable();
}
static int vec(uint32_t a) { uint32_t p = REG(a + 4); return p > a && p < a + SLOT_MAX && (REG(a) >> 20) == 0x200; }
void main(void)
{
  int last = -1;
  for (int i = 0; i < META_COUNT; i++) if (M[i].magic == META_MAGIC) last = i;
  if (last >= 0 && M[last].confirmed != 0 && ok(&M[last]))
    for (int t = 0; t < 3; t++) if (M[last].tries[t] == EMPTY) { prog((uint32_t)&M[last].tries[t], 0); run(slot_addr(M[last].slot)); }
  for (int i = last; i >= 0; i--) if (M[i].confirmed == 0 && ok(&M[i])) run(slot_addr(M[i].slot));
  if (vec(SLOT_A)) run(SLOT_A);
  if (vec(SLOT_B)) run(SLOT_B);
  for (;;);
}
__attribute__((section(".v"), used)) void *const v[16] = { (void *)0x20018000, main };
