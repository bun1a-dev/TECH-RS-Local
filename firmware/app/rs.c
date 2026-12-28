/* Port RS listwy TECH: odbior ramek, odpowiedzi w ok. 3 ms i odczyt stref.
 * Zmienia tylko: nastawe strefy, powrot do harmonogramu i wlaczenie strefy, zawsze na wyrazne polecenie (HA albo przyciski). */
#include <nuttx/config.h>
#include <pthread.h>
#include <nuttx/irq.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <syslog.h>
#include <time.h>
#include "hw.h"
#include "rslink.h"
#define CYKL REG(0xE0001004)
#define MS_CYKLI 120000u
struct rs_s g_rs={.nadaje=1}; struct strefa_s g_strefy[STREF]; struct rslink g_lacze; uint8_t g_siec_adr[4][4]; uint8_t g_mac[6];
static uint8_t r[820]; static int n; static uint32_t koniec_t;
/* USART1 na DMA2: odbior strumien 2 (kolowo), nadawanie strumien 7. Zablokowane przerwania (Wi-Fi, flash) nie gubia bajtow. */
#define S2(x) REG(0x40026440+(x))
#define S7(x) REG(0x400264B8+(x))
#define RXD 1024
static volatile uint8_t rxd[RXD];static uint32_t rxo;static uint8_t txd[256];
static uint32_t rx_ile(void){return (RXD-S2(4)-rxo)&(RXD-1);}
static void port_start(void)
{
  irqstate_t f=enter_critical_section();REG(0x40023844)|=1u<<4;REG(0x40023830)|=1u<<22;(void)REG(0x40023830);
  REG(0x4001100C)=0;REG(0x40011008)=0x186A;REG(0x40011010)=0;REG(0x40011014)=(1u<<6)|(1u<<7);
  S2(0)=0;while(S2(0)&1);REG(0x40026408)=0x3Du<<16;S2(8)=0x40011004;S2(12)=(uint32_t)rxd;S2(4)=RXD;S2(20)=0;S2(0)=(4u<<25)|(2u<<16)|(1u<<10)|(1u<<8)|1;
  REG(0x40020024)=(REG(0x40020024)&~0xFF0u)|0x770;REG(0x4001100C)=(1u<<13)|(1u<<3)|(1u<<2);leave_critical_section(f);
}
static void tx_start(const uint8_t *d,int k)
{
  S7(0)=0;while(S7(0)&1);REG(0x4002640C)=0x3Du<<22;memcpy(txd,d,k);__asm volatile("dmb");
  S7(8)=0x40011004;S7(12)=(uint32_t)txd;S7(4)=k;S7(20)=0;REG(0x40011000)=~(1u<<6);S7(0)=(4u<<25)|(2u<<16)|(1u<<10)|(1u<<6)|1;
}
static uint32_t ms(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1000u+t.tv_nsec/1000000;}
static void zapisz(const char *s,uint32_t k){for(uint32_t i=0;i<=k;i++)g_rs.wiad[g_rs.wiad_n++%RS_WIAD]=i<k?s[i]:'\n';}
static char harm_g[5][136],harm_l[STREF][136];          /* harmonogramy w postaci gotowej do odeslania: "id,maska,..." */
/* ---- rekordy <LISTWY|...> ---- */
static struct strefa_s *strefa(int id){for(int i=0;i<STREF;i++)if(g_strefy[i].id==id)return &g_strefy[i];for(int i=0;i<STREF;i++)if(!g_strefy[i].id){g_strefy[i].id=id;g_rs.nowa_strefa=teraz_s();return &g_strefy[i];}return NULL;}
static void rekord(const char *s,const char *e)
{
  const char *f[8];int k=0;f[k++]=s;for(const char *p=s;p<e&&k<8;p++)if(*p==',')f[k++]=p+1;
  if(k<5)return;int typ=atoi(f[2]);struct strefa_s *z;
  if(typ==101&&k>=8&&(z=strefa(atoi(f[0])))){z->nr=atoi(f[3]);z->temp=atoi(f[4]);z->zad=atoi(f[5]);z->stan=atoi(f[6]);z->wyl=atoi(f[7])==-1;z->kiedy=teraz_s();z->k101++;}
  else if(typ==102&&k>=7&&(z=strefa(atoi(f[1])))){z->tryb=atoi(f[3]);if(atoi(f[5])>0)z->zad=atoi(f[5]);if(z->tryb==1||z->tryb==2){z->ht=z->tryb;z->hi=atoi(f[6]);}z->k102++;}
  else if(typ==103&&e-f[4]<120)
    {char *c=NULL;int p=atoi(f[1]),x=atoi(f[3]);if(p==99){if(x>=0&&x<5)c=harm_g[x];}else if((z=strefa(p)))c=harm_l[z-g_strefy];if(c)snprintf(c,136,"%d,%.*s",atoi(f[0]),(int)(e-f[4]),f[4]);}
  else if(typ==200&&(z=strefa(atoi(f[1])))){int o=0;for(const char *p=f[3];p+1<e&&*p!=','&&o<(int)sizeof z->nazwa-1;p+=2){char h[3]={p[0],p[1],0};z->nazwa[o++]=strtol(h,NULL,16);}while(o>0&&(z->nazwa[o-1]&0xC0)==0x80&&o==(int)sizeof z->nazwa-1)o--;z->nazwa[o]=0;}
}
static void tekst(const char *s,uint32_t k)
{
  zapisz(s,k);if(k<10)return;
  if(!strncmp(s,"<MI|",4))                                         /* wybor harmonogramu z menu, gdy strefa stoi na stalej temperaturze */
    {for(const char *p=s;(p=strchr(p,'|'))!=NULL;){p++;int id=atoi(p);if(id<1007||id>1007+84||(id-1007)%12)continue;const char *q=p;int c=0;while(*q&&*q!='|'&&c<7)c+=*q++==',';
      if(c==7)for(int i=0;i<STREF;i++)if(g_strefy[i].id&&g_strefy[i].nr==(id-1007)/12&&!g_strefy[i].ht){int x=atoi(q);g_strefy[i].ht=x<0?1:2;g_strefy[i].hi=x<0?0:x;}}return;}
  if(strncmp(s,"<LISTWY|",8))return;
  const char *e=s+k-1,*p=s+8;for(int i=0;i<2;i++){while(p<e&&*p!='|')p++;p++;}
  while(p<e){const char *q=p;while(q<e&&*q!='|')q++;rekord(p,q);p=q+1;}
}
static void bin(const uint8_t *d,uint32_t k){char b[100];int o=sprintf(b,"BIN");for(uint32_t i=0;i<k&&o<95;i++)o+=sprintf(b+o," %02x",d[i]);zapisz(b,o);}
static void czas(void)
{
  static uint32_t wyslano,pros,pow;uint32_t t=ms();time_t l;bool chce=g_lacze.prosby_czas!=pros||(g_lacze.powitania!=pow&&t-g_lacze.id_t<9000&&t-g_rs.pow_ms>4000)||(wyslano&&t-wyslano>3600000u);
  if(!chce||!g_lacze.start||!czas_lokalny(&l))return;
  uint8_t v[11]={0x0a,0x16,0,l,l>>8,l>>16,l>>24,0,0,0,0};if(rsl_dodaj(&g_lacze,0x50,v,11)){pros=g_lacze.prosby_czas;pow=g_lacze.powitania;wyslano=t;}
}
/* ---- polecenia: jedno naraz, sukces dopiero po potwierdzeniu ze sterownika ---- */
static struct {int typ,val,wyn,pt,pv;uint32_t c102,c101;} pol[STREF];static int wtoku=-1;static uint32_t wt_ms;
bool strefa_polec(int id,int typ,int val)
{
  if(typ==POL_TEMP&&(val<TEMP_MIN||val>TEMP_MAX))return false;
  for(int i=0;i<STREF;i++)if(id&&g_strefy[i].id==id){irqstate_t f=enter_critical_section();pol[i].typ=pol[i].pt=typ;pol[i].val=pol[i].pv=val;pol[i].wyn=WYN_TRWA;leave_critical_section(f);return true;}return false;
}
int strefa_wynik(int id){for(int i=0;i<STREF;i++)if(id&&g_strefy[i].id==id)return pol[i].typ?WYN_TRWA:pol[i].wyn;return WYN_BRAK;}
/* stan do pokazania: w trakcie polecenia od razu zadana wartosc, po odmowie znowu prawdziwa */
struct strefa_s strefa_podglad(int i)
{
  struct strefa_s z=g_strefy[i];if(z.id&&strefa_wynik(z.id)==WYN_TRWA)switch(pol[i].pt){case POL_TEMP:z.zad=pol[i].pv;z.tryb=3;break;case POL_HARM:if(z.ht)z.tryb=z.ht;break;case POL_WYL:z.wyl=true;break;case POL_WL:z.wyl=false;break;}
  return z;
}
static void polecenia(uint32_t t)
{
  static int typ,val;
  if(wtoku>=0)
    {
      struct strefa_s *z=&g_strefy[wtoku];bool n2=z->k102!=pol[wtoku].c102,n1=z->k101!=pol[wtoku].c101;
      bool ok=typ==POL_TEMP?n2&&z->tryb==3&&z->zad==val:typ==POL_HARM?n2&&(z->tryb==1||z->tryb==2):typ==POL_WYL?n1&&z->wyl:n1&&!z->wyl;
      if(!ok&&t-wt_ms<15000)return;
      pol[wtoku].wyn=ok?WYN_OK:WYN_BLAD;syslog(LOG_INFO,"rs: strefa %d polecenie %d/%d: %s\n",z->id,typ,val,ok?"potwierdzone":"BRAK POTWIERDZENIA");wtoku=-1;
    }
  if(g_lacze.qn)return;
  for(int i=0;i<STREF;i++)if(pol[i].typ)
    {
      struct strefa_s *z=&g_strefy[i];char b[200];int k=0;irqstate_t f=enter_critical_section();typ=pol[i].typ;val=pol[i].val;pol[i].typ=0;leave_critical_section(f);
      if(typ==POL_TEMP)k=snprintf(b,sizeof b,"<X|1.2.13|%d,3,0,%d,0>",z->id+2,val);
      else if(typ==POL_HARM){const char *h=z->ht==1?harm_l[i]:z->ht==2&&z->hi>=0&&z->hi<5?harm_g[z->hi]:"";if(*h)k=snprintf(b,sizeof b,"<X|1.2.13|%s|%d,%d,0,0,%d>",h,z->id+2,z->ht,z->ht==1?0:z->hi);}
      else k=snprintf(b,sizeof b,"<X|1.2.13|%d,%d>",z->id,typ==POL_WYL?-1:-2);
      if(k<=0||k>=(int)sizeof b||!rsl_dodaj(&g_lacze,0x49,b,k)){pol[i].wyn=WYN_BLAD;syslog(LOG_ERR,"rs: polecenie %d niewykonalne\n",typ);continue;}
      zapisz(b,k);pol[i].c102=z->k102;pol[i].c101=z->k101;wtoku=i;wt_ms=t;return;
    }
}
static void ramka(int k)
{
  static uint8_t o[256];static uint32_t zywe;uint32_t t=ms(),p0=g_lacze.powitania;
  if(g_rs.ramki&&t-g_rs.ost_ms>1500)rsl_przerwij(&g_lacze);
  g_rs.ramki++;g_rs.ost_ms=t;g_rs.ostatnia=teraz_s();
  memcpy(g_lacze.ip,g_siec_adr[0],4);memcpy(g_lacze.maska,g_siec_adr[1],4);memcpy(g_lacze.gw,g_siec_adr[2],4);memcpy(g_lacze.dns,g_siec_adr[3],4);memcpy(g_lacze.mac,g_mac,6);
  if(!g_rs.nadaje)return;
  if(rsl_sonda(r,k)){zywe=1000;g_rs.pow_ms=t;}else if(++zywe==45)rsl_dodaj(&g_lacze,0x49,"<PW>",4);   /* sterownik juz rozmawia, a my dopiero wstalismy: prosba o zrzut */
  czas();if(g_lacze.start&&!rsl_sonda(r,k))polecenia(t);int z=rsl_ramka(&g_lacze,r,k,t,o);if(g_lacze.powitania!=p0)syslog(LOG_INFO,"rs: powitanie %u\n",(unsigned)g_lacze.powitania);
  if(z<=0)return;
  while(CYKL-koniec_t<2*MS_CYKLI);if(rx_ile()){g_rs.zajete++;return;}
  uint32_t d=(CYKL-koniec_t)/120;if(d>g_rs.max_us)g_rs.max_us=d;tx_start(o,z);g_rs.odp++;
}
static void bajt(uint8_t b)
{
  static const uint8_t H[4]={0x02,0x26,0xFF,0xF4};
  g_rs.buf[g_rs.bajty++%RS_BUF]=b;
  r[n++]=b;
  if(n<=4){if(memcmp(r,H,n)){r[0]=b;n=b==H[0];}return;}
  if(n>=8&&!memcmp(r+n-4,H,4)){memcpy(r,H,4);n=4;g_rs.zle++;return;}
  if(n>=12&&!(n&3)&&r[n-4]==0x02&&r[n-3]==0x18&&rsl_crc(r,n-4)==(r[n-2]<<8|r[n-1])){int k=n-4;n=0;ramka(k);return;}
  if(n==sizeof r){n=0;g_rs.zle++;}
}
static void *rs_watek(void *x)
{
  (void)x;REG(0xE000EDFC)|=1u<<24;REG(0xE0001000)|=1;
  g_lacze.tekst=tekst;g_lacze.bin=bin;g_lacze.dhcp=true;memcpy(g_lacze.id,"0000",4);
  port_start();rs_nadawaj(g_rs.nadaje);
  for(;;){if(g_ota>=0){rxo=(RXD-S2(4))&(RXD-1);n=0;usleep(20000);continue;}while(rx_ile()){uint8_t b=rxd[rxo];rxo=(rxo+1)&(RXD-1);if(!rx_ile())koniec_t=CYKL;bajt(b);}usleep(1000);}
  return NULL;
}
void rs_nadawaj(bool w){g_rs.nadaje=w;irqstate_t f=enter_critical_section();REG(0x40020000)=(REG(0x40020000)&~(0xFu<<18))|((w?0xAu:0x9u)<<18);leave_critical_section(f);if(!w)rs_cisza();}
bool rs_zywy(void){return g_rs.ramki&&teraz_s()-g_rs.ostatnia<10;}
int rs_start(void)
{
  pthread_t t;pthread_attr_t a;struct sched_param s;pthread_attr_init(&a);pthread_attr_setstacksize(&a,3072);
  s.sched_priority=180;pthread_attr_setinheritsched(&a,PTHREAD_EXPLICIT_SCHED);pthread_attr_setschedpolicy(&a,SCHED_FIFO);pthread_attr_setschedparam(&a,&s);
  return pthread_create(&t,&a,rs_watek,NULL);
}
