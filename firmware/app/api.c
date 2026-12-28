/* Natywne API ESPHome (bez szyfrowania), port 6053: strefy jako termostaty dla Home Assistant. */
#include <nuttx/config.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <poll.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <syslog.h>
#include "hw.h"
#define NK 3
struct kli { int s; bool stany; int n; uint32_t zyje,ping; uint8_t b[320]; };
static struct kli k[NK];
static uint8_t o[256]; static int on;                    /* budowana wiadomosc */
static void vi(uint32_t v){while(v>127){o[on++]=v|128;v>>=7;}o[on++]=v;}
static void pu(int f,uint32_t v){if(v){vi(f<<3);vi(v);}}
static void ps(int f,const char *s){int n=strlen(s);if(n>80)n=80;if(n){vi(f<<3|2);vi(n);memcpy(o+on,s,n);on+=n;}}
static void p32(int f,uint32_t v){vi(f<<3|5);memcpy(o+on,&v,4);on+=4;}
static bool wyslij(struct kli *c,int typ)
{
  uint8_t h[264];int z=0,n=on;h[z++]=0;uint32_t v=n;while(v>127){h[z++]=v|128;v>>=7;}h[z++]=v;h[z++]=typ;memcpy(h+z,o,n);z+=n;on=0;   /* typ < 128 */
  for(int i=0;i<z;){int r=send(c->s,h+i,z-i,0);if(r<=0)return false;i+=r;}return true;
}
static bool swieze(void){return g_rs.ramki&&teraz_s()-g_rs.ostatnia<60;}
bool api_gotowe(void){int n=0;for(int i=0;i<STREF;i++)if(g_strefy[i].id){n++;if(!g_strefy[i].nazwa[0])return false;}return n&&teraz_s()-g_rs.nowa_strefa>=(n>=STREF?1:45);}
static bool stan(struct kli *c,int typ,uint32_t klucz,float f,bool b,bool brak)
{on=0;p32(1,klucz);if(brak)pu(3,1);else if(typ==25){uint32_t v;memcpy(&v,&f,4);p32(2,v);}else pu(2,b);return wyslij(c,typ);}
#define KLIM 0x100000
static void pf(int f,float x){uint32_t v;memcpy(&v,&x,4);p32(f,v);}
/* tryby HA: off = strefa wylaczona, heat = stala temperatura, auto = harmonogram */
static bool stany(struct kli *c,const struct strefa_s *z,bool ok)
{
  bool grz=z->stan&1,czuj=ok&&z->temp>-1000;
  if(!stan(c,25,z->id*4,z->temp/10.0f,0,!czuj)||!stan(c,21,z->id*4+2,0,grz,!ok))return false;
  on=0;p32(1,KLIM+z->id);pu(2,z->wyl?0:z->tryb==1||z->tryb==2?6:3);if(czuj)pf(3,z->temp/10.0f);else pf(3,__builtin_nanf(""));pf(4,z->zad/10.0f);pu(8,z->wyl?0:grz?3:4);if(!ok)pu(17,1);return wyslij(c,47);
}
static bool encja(struct kli *c,const struct strefa_s *z,int co)
{
  char n[48];on=0;
  if(co==1){static const uint8_t t[]={0,3,6};p32(2,KLIM+z->id);ps(3,z->nazwa);pu(5,1);vi(7<<3|2);vi(3);memcpy(o+on,t,3);on+=3;pf(8,TEMP_MIN/10.0f);pf(9,TEMP_MAX/10.0f);pf(10,0.5f);pu(12,1);pf(21,0.1f);return wyslij(c,46);}
  snprintf(n,sizeof n,"%s %s",z->nazwa,co?"grzeje":"temperatura");p32(2,z->id*4+co);ps(3,n);
  if(co){ps(8,"mdi:radiator");return wyslij(c,12);}           /* bez klasy "heat": HA pokazywalby "Normalny / Goraco" */
  ps(6,"°C");pu(7,1);ps(9,"temperature");pu(10,1);return wyslij(c,16);
}
static void polecenie(const uint8_t *d,int n)
{
  uint32_t klucz=0,tryb=0;bool mt=false,mz=false;float zad=0;
  for(int i=0;i<n;)
    {
      uint32_t t=0,v=0;int s=0;do{if(i>=n||s>28)return;t|=(uint32_t)(d[i]&127)<<s;s+=7;}while(d[i++]&128);
      if((t&7)==0){s=0;do{if(i>=n||s>28)return;v|=(uint32_t)(d[i]&127)<<s;s+=7;}while(d[i++]&128);}
      else if((t&7)==5){if(i+4>n)return;memcpy(&v,d+i,4);i+=4;}
      else if((t&7)==2){uint32_t l=0;s=0;do{if(i>=n||s>28)return;l|=(uint32_t)(d[i]&127)<<s;s+=7;}while(d[i++]&128);if(l>(uint32_t)(n-i))return;i+=l;}
      else return;
      switch(t>>3){case 1:klucz=v;break;case 2:mt=v;break;case 3:tryb=v;break;case 4:mz=v;break;case 5:memcpy(&zad,&v,4);break;}
    }
  if(klucz<=KLIM)return;int id=klucz-KLIM;const struct strefa_s *z=NULL;for(int i=0;i<STREF;i++)if(g_strefy[i].id==id)z=&g_strefy[i];if(!z)return;
  if(mz&&zad>=TEMP_MIN/10.0f&&zad<=TEMP_MAX/10.0f)strefa_polec(id,POL_TEMP,(int)(zad*10+0.5f));      /* sama temperatura nie wlacza wylaczonej strefy */
  else if(mt&&tryb==0)strefa_polec(id,POL_WYL,0);
  else if(mt&&z->wyl)strefa_polec(id,POL_WL,0);
  else if(mt&&tryb==6)strefa_polec(id,POL_HARM,0);
  else if(mt&&tryb==3&&z->tryb!=3)strefa_polec(id,POL_TEMP,z->zad);
}
static bool wiadomosc(struct kli *c,int typ,const uint8_t *d,int n)
{
  char m[20];on=0;
  switch(typ){
    case 1:pu(1,1);pu(2,10);ps(3,"TECH-RS-Local " WERSJA);ps(4,"tech-rs-local");return wyslij(c,2);
    case 3:return wyslij(c,4);
    case 5:wyslij(c,6);return false;
    case 7:return wyslij(c,8);
    case 9:snprintf(m,sizeof m,"%02X:%02X:%02X:%02X:%02X:%02X",g_mac[0],g_mac[1],g_mac[2],g_mac[3],g_mac[4],g_mac[5]);
      ps(2,"tech-rs-local");ps(3,m);ps(4,"2026.12.0");ps(6,"ST-5060");ps(8,"tech.rs-local");ps(9,WERSJA);ps(12,"TECH-RS-Local");ps(13,"TECH-RS-Local");return wyslij(c,10);
    case 11:for(int i=0;i<STREF;i++)if(g_strefy[i].id)for(int j=0;j<3;j++)if(!encja(c,&g_strefy[i],j))return false;
      on=0;p32(2,1);ps(3,"Połączenie z listwą");ps(5,"connectivity");pu(9,2);if(!wyslij(c,12))return false;return wyslij(c,19);
    case 20:c->stany=true;for(int i=0;i<STREF;i++)if(g_strefy[i].id){struct strefa_s z=strefa_podglad(i);if(!stany(c,&z,swieze()))return false;}return stan(c,21,1,0,swieze(),false);
    case 48:polecenie(d,n);return true;
    default:return true;}                                 /* reszta: ignorowana */
}
static void zamknij(struct kli *c){close(c->s);memset(c,0,sizeof *c);c->s=-1;}
static bool odbierz(struct kli *c)
{
  int g=recv(c->s,c->b+c->n,sizeof c->b-c->n,0);if(g<=0)return false;c->n+=g;c->zyje=teraz_s();
  for(;;)
    {
      if(!c->n)return true;if(c->b[0])return false;           /* 1 = szyfrowanie: nieobslugiwane */
      int p=1;uint32_t v[2]={0,0};
      for(int i=0;i<2;i++){int s=0;for(;;){if(p>=c->n)return true;uint8_t x=c->b[p++];if(s>21)return false;v[i]|=(uint32_t)(x&127)<<s;s+=7;if(!(x&128))break;}}
      if(v[0]>sizeof c->b-12)return false;if(p+(int)v[0]>c->n)return true;
      bool r=wiadomosc(c,v[1],c->b+p,v[0]);p+=v[0];memmove(c->b,c->b+p,c->n-p);c->n-=p;if(!r)return false;
    }
}
static void *api_watek(void *x)
{
  (void)x;static struct strefa_s stare[STREF];bool sw=false;int l=-1;for(int i=0;i<NK;i++)k[i].s=-1;
  for(;;)
    {
      if(l<0)
        {
          if(!api_gotowe()||g_siec!=SIEC_OK){sleep(1);continue;}
          struct sockaddr_in a;int j=1;memset(&a,0,sizeof a);a.sin_family=AF_INET;a.sin_port=htons(6053);
          if((l=socket(AF_INET,SOCK_STREAM,0))<0){sleep(5);continue;}
          setsockopt(l,SOL_SOCKET,SO_REUSEADDR,&j,sizeof j);if(bind(l,(struct sockaddr *)&a,sizeof a)||listen(l,2)){close(l);l=-1;sleep(5);continue;}
          syslog(LOG_INFO,"api: gotowe\n");
        }
      struct pollfd p[NK+1];p[0].fd=l;p[0].events=POLLIN;p[0].revents=0;for(int i=0;i<NK;i++){p[i+1].fd=k[i].s;p[i+1].events=POLLIN;p[i+1].revents=0;}
      poll(p,NK+1,500);
      if(p[0].revents&POLLIN)
        {
          int s=accept(l,NULL,NULL),i=0;while(i<NK&&k[i].s>=0)i++;
          if(s>=0){if(i==NK)close(s);else{struct timeval tv={5,0};setsockopt(s,SOL_SOCKET,SO_SNDTIMEO,&tv,sizeof tv);setsockopt(s,SOL_SOCKET,SO_RCVTIMEO,&tv,sizeof tv);k[i].s=s;k[i].n=0;k[i].stany=false;k[i].zyje=teraz_s();}}
        }
      for(int i=0;i<NK;i++)if(k[i].s>=0&&((p[i+1].fd==k[i].s&&p[i+1].revents&&!odbierz(&k[i]))||teraz_s()-k[i].zyje>150))zamknij(&k[i]);
      /* klient nie pinguje, gdy sam dostaje dane: po minucie ciszy pytamy my, po 150 s bez odpowiedzi koniec */
      for(int i=0;i<NK;i++)if(k[i].s>=0&&k[i].stany&&teraz_s()-k[i].zyje>60&&teraz_s()-k[i].ping>20){k[i].ping=teraz_s();on=0;if(!wyslij(&k[i],7))zamknij(&k[i]);}
      /* strefa zglosila sie po otwarciu API: rozlaczamy, zeby Home Assistant pobral liste encji od nowa */
      static uint32_t lista;if(!lista)lista=g_rs.nowa_strefa;
      if(g_rs.nowa_strefa!=lista&&api_gotowe()){lista=g_rs.nowa_strefa;syslog(LOG_INFO,"api: nowa strefa, odswiezam liste\n");for(int i=0;i<NK;i++)if(k[i].s>=0)zamknij(&k[i]);}
      for(int i=0;i<NK;i++)if(k[i].s>=0)g_api_byl=teraz_s();
      bool t=swieze();
      for(int i=0;i<STREF;i++)
        {
          struct strefa_s z=strefa_podglad(i);if(!z.id)continue;
          if(t==sw&&z.temp==stare[i].temp&&z.zad==stare[i].zad&&z.wyl==stare[i].wyl&&z.tryb==stare[i].tryb&&(z.stan&1)==(stare[i].stan&1))continue;
          for(int j=0;j<NK;j++)if(k[j].s>=0&&k[j].stany&&!stany(&k[j],&z,t))zamknij(&k[j]);stare[i]=z;
        }
      if(t!=sw)for(int j=0;j<NK;j++)if(k[j].s>=0&&k[j].stany&&!stan(&k[j],21,1,0,t,false))zamknij(&k[j]);
      sw=t;
    }
  return NULL;
}
int api_start(void){pthread_t t;pthread_attr_t a;pthread_attr_init(&a);pthread_attr_setstacksize(&a,3072);return pthread_create(&t,&a,api_watek,NULL);}
