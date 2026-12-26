/* Uklad pamieci ST-5060: wspolny dla bootloadera i programu */
#ifndef FLASH_MAP_H
#define FLASH_MAP_H
#include <stdint.h>
#define CFG_ADDR   0x08004000u  /* sektor 1: siec, haslo, klucz aktualizacji */
#define META_ADDR  0x08008000u  /* sektor 2: dziennik wersji */
#define META_COUNT 512
#define SET_ADDR   0x0800C000u  /* sektor 3: ustawienia uzytkownika */
#define SLOT_A     0x08010000u  /* sektory 4..7, 448 KB */
#define SLOT_B     0x08080000u  /* sektory 8..11, 512 KB */
#define SLOT_MAX   (448u*1024u)
#define META_MAGIC 0x5AFE5060u
#define CFG_MAGIC  0x31474643u
#define EMPTY      0xFFFFFFFFu
struct meta_s { uint32_t magic, slot, size, crc, tries[3], confirmed; }; /* confirmed: 0 = sprawdzona */
struct cfg_s { uint32_t magic; char ssid[36]; char pass[68]; uint8_t key[32]; uint8_t mac[8]; };   /* mac: 6 B z naklejki modulu + 00 00, FF.. = brak */
static inline uint32_t slot_addr(uint32_t s) { return s ? SLOT_B : SLOT_A; }
#define REG(a) (*(volatile uint32_t *)(a))
static inline uint32_t hw_crc(uint32_t addr, uint32_t size)   /* CRC STM32, slowami */
{
  REG(0x40023830) |= 1u << 12; (void)REG(0x40023830);
  REG(0x40023008) = 1;
  for (uint32_t i = 0; i < size; i += 4) REG(0x40023000) = REG(addr + i);
  return REG(0x40023000);
}
#endif
