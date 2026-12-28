/* Wi-Fi z ponawianiem, czas z internetu, aktualizacja przez siec */
#include <nuttx/config.h>
#include <nuttx/net/icmp.h>
#include <sys/socket.h>
#include <sys/boardctl.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <net/if.h>
#include <netdb.h>
#include <pthread.h>
#include <string.h>
#include <errno.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <syslog.h>
#include "netutils/netlib.h"
#include "wireless/wapi.h"
#include "hw.h"
#define IF "wlan0"
#define CFG ((const struct cfg_s *)CFG_ADDR)
#define BKP REG(0x4000289C)            /* rejestr RTC, przezywa restart */
volatile int g_siec=SIEC_START,g_ota=-1,g_proby; volatile uint32_t g_ip,g_siec_zyje,g_online_od,g_api_byl;
uint32_t teraz_s(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec;}
static void znak(void){g_siec_zyje=teraz_s();}
static void spij(int s){while(s-->0){sleep(1);znak();}}
static bool jest(void){uint8_t f=0;return netlib_getifstatus(IF,&f)>=0&&(f&IFF_UP)&&(f&IFF_RUNNING);}
/* Uklad radia ma dwie sciezki antenowe, a druga bywa niepodlaczona (ok. 20 dB gorzej).
 * Mierzymy obie po polaczeniu i zostajemy na lepszej; wybor przezywa restart w bitach 8..9 rejestru BKP. */
extern int bcmf_antena(int a),bcmf_sygnal(void);
static int sygnal(int a)
{
  int s=0,n=0;bcmf_antena(a);spij(1);for(int i=0;i<5;i++){int v=bcmf_sygnal();if(v<0&&v>-110){s+=v;n++;}usleep(300000);}
  znak();return n?s/n:-110;
}
static int antena(void){return (BKP>>8&3)==2;}
static void wybierz_antene(void)
{
  int t=antena(),a=sygnal(t),b=sygnal(!t);if(b>a+3)t=!t;bcmf_antena(t);BKP=(BKP&0xFF)|(uint32_t)(t+1)<<8;
  syslog(LOG_INFO,"antena %d: %d dBm, druga %d dBm\n",t,b>a+3?b:a,b>a+3?a:b);
}
static bool polacz(void)
{
  struct wpa_wconfig_s c;memset(&c,0,sizeof c);
  c.ifname=IF;c.sta_mode=WAPI_MODE_MANAGED;c.auth_wpa=IW_AUTH_WPA_VERSION_WPA2;c.cipher_mode=IW_AUTH_CIPHER_CCMP;c.alg=WPA_ALG_CCMP;
  c.ssid=CFG->ssid;c.passphrase=CFG->pass;c.ssidlen=strlen(c.ssid);c.phraselen=strlen(c.passphrase);
  g_siec=SIEC_LACZE;g_ip=0;znak();
  int ant=antena();bcmf_antena(ant);
  if(netlib_ifup(IF)<0){syslog(LOG_ERR,"ifup\n");return false;}
  int r=-1;for(int p=0;p<(wersja_nowa()?80:6);p++){bcmf_antena(p&1?!ant:ant);r=wpa_driver_wext_associate(&c);znak();if(r>=0)break;syslog(LOG_ERR,"proba %d: %d\n",p,r);if(r==-ETIMEDOUT)break;spij(2);}
  for(int i=0;r>=0&&i<8&&!jest();i++)spij(1);
  if(!jest()){syslog(LOG_ERR,"brak polaczenia, assoc=%d\n",r);return false;}
  wybierz_antene();if(!jest()){syslog(LOG_ERR,"zerwane przy pomiarze anten\n");return false;}
  g_siec=SIEC_DHCP;for(int p=0;p<4;p++){r=netlib_obtain_ipv4addr(IF);znak();if(r>=0||!jest())break;syslog(LOG_ERR,"dhcp proba %d: %d\n",p,r);}
  if(r<0){syslog(LOG_ERR,"dhcp %d\n",r);return false;}
  struct in_addr a;netlib_get_ipv4addr(IF,&a);g_ip=a.s_addr;memcpy(g_siec_adr[0],&a,4);if(netlib_get_dripv4addr(IF,&a)>=0){memcpy(g_siec_adr[2],&a,4);memcpy(g_siec_adr[3],&a,4);}
  if(netlib_get_ipv4netmask(IF,&a)>=0)memcpy(g_siec_adr[1],&a,4);netlib_getmacaddr(IF,g_mac);g_online_od=teraz_s();g_siec=SIEC_OK;syslog(LOG_INFO,"siec ok po %u s, proba %d\n",(unsigned)teraz_s(),g_proby);return true;
}
static bool ping_brama(void)
{
  static uint16_t seq;struct in_addr gw;struct sockaddr_in to;struct timeval tv={2,0};uint8_t b[64];bool ok=false;
  if(netlib_get_dripv4addr(IF,&gw)<0||!gw.s_addr)return true;
  int s=socket(AF_INET,SOCK_DGRAM,IPPROTO_ICMP);if(s<0)return true;
  setsockopt(s,SOL_SOCKET,SO_RCVTIMEO,&tv,sizeof tv);
  struct icmp_hdr_s h;memset(&h,0,sizeof h);h.type=ICMP_ECHO_REQUEST;h.id=htons(0x5060);h.seqno=htons(++seq);
  memset(b,0,sizeof b);memcpy(b,&h,sizeof h);memset(&to,0,sizeof to);to.sin_family=AF_INET;to.sin_addr=gw;
  if(sendto(s,b,32,0,(struct sockaddr *)&to,sizeof to)>0)ok=recv(s,b,sizeof b,0)>0;
  close(s);return ok;
}
static bool sntp(void)
{
  uint8_t b[48]={0x1B};struct timeval tv={4,0};bool ok=false;struct hostent *h=gethostbyname("pool.ntp.org");znak();if(!h)return false;
  struct sockaddr_in to;memset(&to,0,sizeof to);to.sin_family=AF_INET;to.sin_port=htons(123);memcpy(&to.sin_addr,h->h_addr,4);
  int s=socket(AF_INET,SOCK_DGRAM,0);if(s<0)return false;setsockopt(s,SOL_SOCKET,SO_RCVTIMEO,&tv,sizeof tv);
  if(connect(s,(struct sockaddr *)&to,sizeof to)==0&&send(s,b,48,0)==48&&recv(s,b,48,0)==48&&(b[0]&7)==4&&b[1]>0&&b[1]<16)
    {uint32_t t=(uint32_t)b[40]<<24|b[41]<<16|b[42]<<8|b[43];struct timespec ts={(time_t)(t-2208988800u),(long)(((uint64_t)b[44]<<24|b[45]<<16|b[46]<<8|b[47])*1000000000ull>>32)};
     if(ts.tv_sec>1700000000){clock_settime(CLOCK_REALTIME,&ts);ok=true;}}
  close(s);znak();return ok;
}
extern uint8_t g_sysbuffer[];
static void restart_czysty(void){netlib_ifdown(IF);usleep(300000);boardctl(BOARDIOC_RESET,0);}
static void *siec_watek(void *x)
{
  (void)x;syslog(LOG_INFO,"=== start %s slot %c csr %08x\n",WERSJA,slot_teraz()?66:65,(unsigned)REG(0x40023874));REG(0x40023874)|=1u<<24;while(CFG->magic!=CFG_MAGIC)spij(5);
  for(;;)
    {
      if(!polacz())
        {
          /* Radio nie wstaje po ifdown/ifup, wiec po nieudanej serii pelny restart, z czasem coraz rzadziej */
          g_siec=SIEC_LACZE;g_proby++;uint32_t n=BKP&0xFF;spij(n<4?2:n<10?20:60);
          if(g_ota<0){BKP=(BKP&~0xFFu)|(n<200?n+1:n);restart_czysty();}
          continue;
        }
      g_proby=0;BKP&=~0xFFu;int zle=0;uint32_t dhcp=teraz_s(),ntp=0;bool mamczas=false;
      while(zle<4)
        {
          uint32_t t=teraz_s();
          if(g_ota<0)
            {
              if(!jest())break;
              if(g_api_byl&&t>g_api_byl+900){syslog(LOG_ERR,"api: 15 min bez klienta\n");break;}  /* ping dziala, a TCP moglo sie zatkac */
              zle=ping_brama()?0:zle+1;znak();
              if(!ntp||t-ntp>(mamczas?3600u:60u)){mamczas=sntp()||mamczas;ntp=teraz_s();}
              if(t-dhcp>3*3600){if(netlib_obtain_ipv4addr(IF)<0)break;dhcp=t;znak();}
            }
          spij(zle?3:20);
        }
      syslog(LOG_ERR,"siec padla\n");if(g_ota<0)restart_czysty();spij(2);
    }
  return NULL;
}
/* ---- aktualizacja: port 5060, tylko z podpisem HMAC-SHA256 na jednorazowy numer ---- */
static int bierz(int s,void *d,int n){uint8_t *p=d;while(n>0){int r=recv(s,p,n,0);if(r<=0)return -1;p+=r;n-=r;}return 0;}
static bool rowne(const uint8_t *a,const uint8_t *b,int n){uint8_t x=0;while(n--)x|=*a++^*b++;return x==0;}
struct __attribute__((packed)) powitanie_s{char m[4];uint8_t wer,slot,nowa,wolne;uint8_t nonce[16];char w[24];};
struct __attribute__((packed)) nagl_s{uint32_t size,crc;uint8_t sha[32],mac[32];};
static bool ota_sesja(int s)
{
  static uint8_t buf[1024];struct powitanie_s h;struct nagl_s n;uint8_t m[57],o[32];struct sha_s c;int cel=!slot_teraz();uint32_t a=slot_addr(cel);
  memset(&h,0,sizeof h);memcpy(h.m,"S560",4);h.wer=1;h.slot=slot_teraz();h.nowa=wersja_nowa();rng_get(h.nonce,16);strcpy(h.w,WERSJA);
  if(send(s,&h,sizeof h,0)!=sizeof h||bierz(s,&n,sizeof n))return false;
  memcpy(m,h.nonce,16);m[16]=cel;memcpy(m+17,&n,40);hmac256(CFG->key,m,57,o);
  if(CFG->magic!=CFG_MAGIC||!rowne(o,n.mac,32)){send(s,"E",1,0);return false;}
  if(n.size==1){send(s,"L",1,0);for(int k=0;k<4096;k+=512)if(send(s,g_sysbuffer+k,512,0)<=0)break;return false;}   /* log */
  if(n.size==3){send(s,"S",1,0);const uint8_t *p=(const uint8_t *)&g_rs;for(uint32_t k=0;k<16+RS_BUF;k+=512){int z=16+RS_BUF-k>512?512:16+RS_BUF-k;if(send(s,p+k,z,0)<=0)break;}return false;}
  if(n.size==4)   /* linia odbiorcza PA10 przez 7 s: ile razy zmienila stan i jak dlugo byla nisko */
    {send(s,"P",1,0);uint32_t w[8]={0},p=REG(0x40020010)>>10&1,t0=teraz_s();while(teraz_s()-t0<7){for(int i=0;i<20000;i++){uint32_t v=REG(0x40020010)>>10&1;w[0]++;w[1]+=!v;w[2]+=v!=p;p=v;}znak();}
     w[3]=REG(0x40020010);w[4]=REG(0x40020410);w[5]=REG(0x40020810);w[6]=REG(0x40011000);w[7]=REG(0x4001100C);send(s,w,sizeof w,0);return false;}
  if(n.size==8)                                          /* jednorazowy zapis MAC-a w sektorze ustawien (sha[0..5]) */
    {uint8_t w[8]={0};memcpy(w,n.sha,6);uint32_t v;memcpy(&v,CFG->mac,4);send(s,v==EMPTY&&!fl_write((uint32_t)CFG->mac,w,8)?"K":"E",1,0);return false;}
  if(n.size==5||n.size==6){rs_nadawaj(n.size==6);send(s,"K",1,0);return false;}
  if(n.size==7)
    {send(s,"Z",1,0);uint32_t w[8]={g_rs.ramki,g_rs.zle,g_rs.odp,g_rs.zajete,g_rs.max_us,g_rs.nadaje,teraz_s(),g_rs.wiad_n};send(s,w,sizeof w,0);
     static char b[96];for(int i=0;i<STREF;i++){struct strefa_s *z=&g_strefy[i];memset(b,0,sizeof b);if(z->id)snprintf(b,sizeof b,"%d;%s;%d;%d;%d;%d;%d;%u",z->id,z->nazwa,z->temp,z->zad,z->stan,z->tryb,z->wyl,(unsigned)z->kiedy);send(s,b,sizeof b,0);}
     for(int k=0;k<RS_WIAD;k+=512)if(send(s,g_rs.wiad+k,512,0)<=0)break;return false;}
  if(n.size==2){send(s,"R",1,0);usleep(200000);restart_czysty();}
  if(n.size<4096||n.size>SLOT_MAX||(n.size&3)||wersja_nowa()){send(s,"E",1,0);return false;}
  g_ota=0;send(s,"K",1,0);
  for(int i=cel?8:4;i<=(cel?11:7);i++){if(fl_erase(i))goto zle;usleep(150000);}
  send(s,"W",1,0);
  for(uint32_t k=0;k<n.size;){int z=n.size-k>sizeof buf?(int)sizeof buf:(int)(n.size-k);if(bierz(s,buf,z)||fl_write(a+k,buf,z))goto zle;k+=z;g_ota=k*100/n.size;}
  sha_init(&c);sha_add(&c,(const void *)a,n.size);sha_end(&c,o);
  if(!rowne(o,n.sha,32)||hw_crc(a,n.size)!=n.crc||REG(a+4)<a||REG(a+4)>a+n.size||meta_dodaj(cel,n.size,n.crc))goto zle;
  send(s,"D",1,0);return true;
zle:send(s,"E",1,0);g_ota=-1;return false;
}
static void *ota_watek(void *x)
{
  (void)x;struct sockaddr_in a;struct timeval tv={15,0};
  for(;;)
    {
      int l=socket(AF_INET,SOCK_STREAM,0),j=1;memset(&a,0,sizeof a);a.sin_family=AF_INET;a.sin_port=htons(5060);a.sin_addr.s_addr=INADDR_ANY;
      if(l<0){sleep(5);continue;}
      setsockopt(l,SOL_SOCKET,SO_REUSEADDR,&j,sizeof j);
      if(bind(l,(struct sockaddr *)&a,sizeof a)==0&&listen(l,1)==0)
        for(;;){int s=accept(l,NULL,NULL);if(s<0)break;setsockopt(s,SOL_SOCKET,SO_RCVTIMEO,&tv,sizeof tv);setsockopt(s,SOL_SOCKET,SO_SNDTIMEO,&tv,sizeof tv);bool r=ota_sesja(s);close(s);if(r){g_ota=101;sleep(2);restart_czysty();}}
      close(l);sleep(3);
    }
  return NULL;
}
int siec_start(void)
{
  pthread_t t;pthread_attr_t a;pthread_attr_init(&a);znak();pthread_attr_setstacksize(&a,4096);
  if(pthread_create(&t,&a,siec_watek,NULL))return -1;return pthread_create(&t,&a,ota_watek,NULL);
}
