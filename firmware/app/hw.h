#ifndef HW_H
#define HW_H
#include <stdint.h>
#include <stdbool.h>
#include <time.h>
#include "flash_map.h"
#define WERSJA "0.5.12"
struct set_s { uint8_t kontrast, sciemn, dzwiek, wolne; };
extern struct set_s g_set;
extern uint8_t g_fb[8][128];
void hw_init(void); void lcd_flush(void); void lcd_kontrast(uint8_t k);
void swiatlo(int promile); void buzz(int ms);
int klawisze(void);              /* bity: 1 EXIT, 2 gora, 4 dol, 8 MENU */
void iwdg(void); void rng_get(uint8_t *b, int n);
int fl_erase(int sektor); int fl_write(uint32_t adr, const void *d, uint32_t n);
void set_load(void); void set_save(void);
int slot_teraz(void); bool wersja_nowa(void); void wersja_potwierdz(void); int meta_dodaj(uint32_t slot, uint32_t size, uint32_t crc);
/* sha256.c */
struct sha_s { uint32_t h[8]; uint64_t len; uint8_t b[64]; int n; };
void sha_init(struct sha_s *s); void sha_add(struct sha_s *s, const void *d, uint32_t n); void sha_end(struct sha_s *s, uint8_t o[32]);
void hmac256(const uint8_t k[32], const void *d, uint32_t n, uint8_t o[32]);
/* rs.c */
#define RS_BUF 2048
#define RS_WIAD 8192
#define STREF 8
struct rs_s { uint32_t bajty, ramki, zle, ostatnia; uint8_t buf[RS_BUF]; uint32_t odp, zajete, max_us, ost_ms, pow_ms, nadaje, wiad_n, nowa_strefa; char wiad[RS_WIAD]; };
struct strefa_s { int id, nr, temp, zad, stan, tryb; bool wyl; uint32_t kiedy; char nazwa[24]; int ht, hi; uint32_t k102, k101; };   /* ht/hi: ostatni harmonogram */
enum { POL_BRAK, POL_TEMP, POL_HARM, POL_WYL, POL_WL };      /* polecenia dla strefy */
enum { WYN_BRAK, WYN_TRWA, WYN_OK, WYN_BLAD };
#define TEMP_MIN 50
#define TEMP_MAX 300
bool strefa_polec(int id, int typ, int val); int strefa_wynik(int id); struct strefa_s strefa_podglad(int i);
extern struct strefa_s g_strefy[STREF]; extern uint8_t g_siec_adr[4][4], g_mac[6]; void rs_nadawaj(bool w); bool rs_zywy(void);
extern struct rs_s g_rs; int rs_start(void); void rs_cisza(void);
/* siec.c */
enum { SIEC_START, SIEC_LACZE, SIEC_DHCP, SIEC_OK };
extern volatile int g_siec, g_ota, g_proby; extern volatile uint32_t g_ip, g_siec_zyje, g_online_od, g_api_byl;
int siec_start(void); int api_start(void); bool api_gotowe(void); bool czas_lokalny(time_t *t); uint32_t teraz_s(void);
#endif
