/* Warstwa lacza portu RS TECH L-7 od strony modulu internetowego.
 * Na podstawie https://github.com/mdrobniu/tech-l7-rs-protocol (MIT, (c) 2026 mdrobniu). Nie wysyla zadnych komend zmieniajacych ustawienia. */
#ifndef L7LINK_H
#define L7LINK_H
#include <stdint.h>
#include <stdbool.h>
#define L7_RX 8192
#define L7_Q 8
struct l7msg { uint8_t typ, n, d[220]; };
struct l7link {
  struct l7msg q[L7_Q], tx; int qn; int st; int sent;
  uint8_t rxtyp; uint32_t rxlen, rxn; uint8_t rx[L7_RX + 1];
  bool start; uint32_t now, id_t, ack_t; int acks;
  uint8_t mac[6], ip[4], maska[4], gw[4], dns[4], id[4]; bool dhcp;
  uint32_t ramki, zle, wiad, powitania, prosby_czas, prosby_opis, prosby_rej;
  void (*tekst)(const char *s, uint32_t n); void (*bin)(const uint8_t *d, uint32_t n);
};
uint16_t l7_crc(const uint8_t *d, int n);
int l7_ramka(struct l7link *l, const uint8_t *f, int n, uint32_t now_ms, uint8_t *out); /* f bez 02 18 CRC; zwraca dlugosc odpowiedzi, 0 = nie odpowiadac */
bool l7_dodaj(struct l7link *l, uint8_t typ, const void *d, int n);
void l7_przerwij(struct l7link *l);
bool l7_sonda(const uint8_t *f, int n);
#endif
