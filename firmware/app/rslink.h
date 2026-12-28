/* Warstwa lacza portu TECH RS od strony modulu internetowego.
 * Na podstawie https://github.com/mdrobniu/tech-l7-rs-protocol (MIT, (c) 2026 mdrobniu). Nie wysyla zadnych komend zmieniajacych ustawienia. */
#ifndef RSLINK_H
#define RSLINK_H
#include <stdint.h>
#include <stdbool.h>
#define RSL_RX 8192
#define RSL_Q 8
struct rslmsg { uint8_t typ, n, d[220]; };
struct rslink {
  struct rslmsg q[RSL_Q], tx; int qn; int st; int sent;
  uint8_t rxtyp; uint32_t rxlen, rxn; uint8_t rx[RSL_RX + 1];
  bool start; uint32_t now, id_t, ack_t; int acks;
  uint8_t mac[6], ip[4], maska[4], gw[4], dns[4], id[4]; bool dhcp;
  uint32_t ramki, zle, wiad, powitania, prosby_czas, prosby_opis, prosby_rej;
  void (*tekst)(const char *s, uint32_t n); void (*bin)(const uint8_t *d, uint32_t n);
};
uint16_t rsl_crc(const uint8_t *d, int n);
int rsl_ramka(struct rslink *l, const uint8_t *f, int n, uint32_t now_ms, uint8_t *out); /* f bez 02 18 CRC; zwraca dlugosc odpowiedzi, 0 = nie odpowiadac */
bool rsl_dodaj(struct rslink *l, uint8_t typ, const void *d, int n);
void rsl_przerwij(struct rslink *l);
bool rsl_sonda(const uint8_t *f, int n);
#endif
