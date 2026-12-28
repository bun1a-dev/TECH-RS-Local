/* Sprzet ST-5060: ekran, przyciski, swiatlo, buzzer, flash */
#include <nuttx/config.h>
#include <nuttx/irq.h>
#include <nuttx/arch.h>
#include <nuttx/board.h>
#include <string.h>
#include <unistd.h>
#include "hw.h"
#define G(p) (0x40020000u+0x400u*(p))
enum {A,B,C};
struct set_s g_set={0x1A,4,1,0};
uint8_t g_fb[8][128]; static uint8_t kopia[8][128]; static bool pelny=true;
static void mode(int p,int n,int m,int pu){irqstate_t f=enter_critical_section();REG(G(p))=(REG(G(p))&~(3u<<2*n))|((uint32_t)m<<2*n);REG(G(p)+12)=(REG(G(p)+12)&~(3u<<2*n))|((uint32_t)pu<<2*n);leave_critical_section(f);}
static inline void set(int p,int n,int v){REG(G(p)+0x18)=v?1u<<n:1u<<(n+16);}
static void out(int p,int n,int v){set(p,n,v);mode(p,n,1,0);}
static void tx(int dane,const uint8_t *d,int n)
{
  set(A,0,dane);set(A,15,0);
  while(n--){uint8_t b=*d++;for(int i=7;i>=0;i--){REG(G(B)+0x18)=(1u<<19)|((b>>i&1)?1u<<5:1u<<21);__asm volatile("nop\nnop\nnop\nnop\nnop\nnop");REG(G(B)+0x18)=1u<<3;__asm volatile("nop\nnop\nnop\nnop");}}
  set(A,15,1);
}
void lcd_kontrast(uint8_t k){uint8_t c[2]={0x81,k&63};tx(0,c,2);}
static void lcd_init(void){uint8_t c[]={0x40,0xA1,0xC0,0xA6,0xA2,0x2F,0xF8,0,0x26,0x81,g_set.kontrast,0xAC,0,0xA4,0xAF};set(A,11,0);usleep(5000);set(A,11,1);usleep(5000);tx(0,c,sizeof c);pelny=true;}
void lcd_flush(void)
{
  for(int p=0;p<8;p++)if(pelny||memcmp(g_fb[p],kopia[p],128)){uint8_t c[3]={0xB0|p,0x10,0};tx(0,c,3);tx(1,g_fb[p],128);memcpy(kopia[p],g_fb[p],128);}
  pelny=false;
}
void swiatlo(int v){REG(0x40000040)=v>=1000?1001:v<0?0:v;}
void buzz(int ms){if(!g_set.dzwiek)return;set(B,8,1);usleep(ms*1000);set(B,8,0);}
int klawisze(void){uint32_t c=REG(G(C)+16),b=REG(G(B)+16);return (c&0x40?0:1)|(b&0x4000?0:2)|(c&4?0:4)|(c&0x80?0:8);}
int board_reset(int s){(void)s;up_systemreset();return 0;}
void iwdg(void){REG(0x40003000)=0xAAAA;}
void rng_get(uint8_t *b,int n)
{
  REG(0x40023834)|=1u<<6;REG(0x50060800)=4;
  while(n>0){int t=0;while(!(REG(0x50060804)&1)&&++t<100000);uint32_t v=REG(0x50060808)^REG(0xE000E018);for(int i=0;i<4&&n>0;i++,n--)*b++=v>>(8*i);}
}
/* ---- flash: procesor staje na czas kasowania, watchdog ma zapas ---- */
static int fl_czekaj(void){while(REG(0x40023C0C)&(1u<<16));uint32_t s=REG(0x40023C0C)&0xF0;REG(0x40023C0C)=0xF2;return s?-1:0;}
static void fl_open(void){if(REG(0x40023C10)>>31){REG(0x40023C04)=0x45670123;REG(0x40023C04)=0xCDEF89AB;}fl_czekaj();}
int fl_erase(int s){if(s<1||s>11)return -1;iwdg();fl_open();irqstate_t f=enter_critical_section();REG(0x40023C10)=(2u<<8)|2|((uint32_t)s<<3);REG(0x40023C10)|=1u<<16;__asm volatile("dsb");int r=fl_czekaj();leave_critical_section(f);REG(0x40023C10)=1u<<31;iwdg();return r;}
int fl_write(uint32_t a,const void *d,uint32_t n)
{
  const uint8_t *p=d;int r=0;if((a&3)||(n&3)||a<CFG_ADDR||a+n>0x08100000)return -1;
  fl_open();REG(0x40023C10)=(2u<<8)|1;
  for(;n&&!r;n-=4,a+=4,p+=4){uint32_t v;memcpy(&v,p,4);REG(a)=v;__asm volatile("dsb");r=fl_czekaj();if(REG(a)!=v)r=-1;}
  REG(0x40023C10)=1u<<31;return r;
}
/* ---- ustawienia: kolejne slowa w sektorze 3, wazne ostatnie ---- */
#define SN 4096
void set_load(void){int i=0;while(i<SN&&REG(SET_ADDR+4*i)!=EMPTY)i++;if(i){uint32_t v=REG(SET_ADDR+4*(i-1));struct set_s s;memcpy(&s,&v,4);if(s.wolne==0x5A&&s.kontrast<64&&s.sciemn<=30)g_set=s;}g_set.wolne=0x5A;}
void set_save(void){uint32_t v;int i=0;memcpy(&v,&g_set,4);while(i<SN&&REG(SET_ADDR+4*i)!=EMPTY)i++;if(i&&REG(SET_ADDR+4*(i-1))==v)return;if(i==SN){fl_erase(3);i=0;}fl_write(SET_ADDR+4*i,&v,4);}
/* ---- wersje ---- */
extern uint32_t _stext;
#define M ((const struct meta_s *)META_ADDR)
int slot_teraz(void){return (uint32_t)&_stext>=SLOT_B;}
static int ostatni(void){int l=-1;for(int i=0;i<META_COUNT;i++)if(M[i].magic==META_MAGIC)l=i;return l;}
static int moj(void){int l=ostatni();return l>=0&&(int)M[l].slot==slot_teraz()?l:-1;}
bool wersja_nowa(void){int l=moj();return l>=0&&M[l].confirmed!=0;}
void wersja_potwierdz(void){int l=moj();uint32_t z=0;if(l>=0&&M[l].confirmed!=0)fl_write((uint32_t)&M[l].confirmed,&z,4);}
int meta_dodaj(uint32_t slot,uint32_t size,uint32_t crc)
{
  int i=0;while(i<META_COUNT){const uint32_t *w=(const uint32_t *)&M[i];int k=0;while(k<8&&w[k]==EMPTY)k++;if(k==8)break;i++;}
  if(i==META_COUNT)return -1;
  uint32_t d[3]={slot,size,crc},m=META_MAGIC;if(fl_write((uint32_t)&M[i].slot,d,12))return -1;return fl_write((uint32_t)&M[i].magic,&m,4);
}
void rs_cisza(void){out(A,9,0);}   /* PA9 jako zwykle wyjscie = 0: nadajnik nie dotyka linii */
void hw_init(void)
{
  irqstate_t f=enter_critical_section();REG(0x40023830)|=7;REG(0x40023840)|=1;leave_critical_section(f);(void)REG(0x40023840);
  /* port RS w stanie, w jakim trzymal go oryginal, dopoki nie ma obslugi listwy */
  out(A,9,0);mode(A,10,0,0);out(A,12,0);out(B,11,1);
  out(B,8,0);out(A,0,1);out(A,15,1);out(A,11,1);out(B,3,1);out(B,5,1);
  mode(C,6,0,1);mode(B,14,0,1);mode(C,2,0,1);mode(C,7,0,1);
  REG(0x40000028)=59;REG(0x4000002C)=999;REG(0x40000040)=0;REG(0x4000001C)=(6u<<12)|(1u<<11);REG(0x40000020)=1u<<12;REG(0x40000014)=1;REG(0x40000000)=0x81;
  REG(G(A)+0x20)=(REG(G(A)+0x20)&~0xF000u)|0x1000;mode(A,3,2,0);
  set_load();lcd_init();
}
