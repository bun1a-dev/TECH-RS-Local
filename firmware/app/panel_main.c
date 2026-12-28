/* ST-5060: ekran, menu, sciemnianie, nadzor */
#include <nuttx/config.h>
#include <sys/boardctl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "netutils/netlib.h"
#include "hw.h"
#include "font.h"
#define SCIEMN_PO 60
static int kod(const char **s){uint8_t c=*(*s)++;uint32_t u=c;if(c>=0xC0){u=(c&31)<<6|(*(*s)++&63);}if(u<127&&u>=32)return u-32;for(unsigned i=0;i<sizeof font_pl/2;i++)if(font_pl[i]==u)return 95+i;return '?'-32;}
static int dlug(const char *s){int n=0;while(*s){kod(&s);n++;}return n;}
static void txt(int x,int p,const char *s,bool neg){while(*s){int k=kod(&s);for(int i=0;i<8;i++,x++)if(x>=0&&x<128)g_fb[p][x]=font8[k][i]^(neg?255:0);}}
static void srodek(int p,const char *s,bool neg){if(neg)memset(g_fb[p],255,128);txt((128-8*dlug(s))/2,p,s,neg);}
static void wiersz(int p,const char *s,bool neg){memset(g_fb[p],neg?255:0,128);txt(4,p,s,neg);}
static void czysc(void){memset(g_fb,0,sizeof g_fb);}
/* czas w Polsce: ostatnia niedziela marca i pazdziernika, 01:00 UTC */
static time_t zmiana(int rok,int mies){struct tm t;memset(&t,0,sizeof t);t.tm_year=rok;t.tm_mon=mies;t.tm_mday=31;t.tm_hour=1;time_t x=timegm(&t);gmtime_r(&x,&t);return x-t.tm_wday*86400;}
static bool lokalny(struct tm *o){time_t t=time(NULL);if(t<1700000000)return false;gmtime_r(&t,o);bool lato=t>=zmiana(o->tm_year,2)&&t<zmiana(o->tm_year,9);t+=lato?7200:3600;gmtime_r(&t,o);return true;}
bool czas_lokalny(time_t *o){struct tm t;if(!lokalny(&t))return false;*o=timegm(&t);return true;}
static void zegar(int h,int m,bool kropki,bool jest)
{
  int d[4]={h/10,h%10,m/10,m%10},x=(128-4*BIG_W-COL_W)/2;
  for(int i=0;i<5;i++){if(i==2){if(kropki)for(int p=0;p<BIG_P;p++)memcpy(&g_fb[1+p][x],&bigc[p*COL_W],COL_W);x+=COL_W;continue;}
    int k=d[i>2?i-1:i];if(!jest)memset(&g_fb[3][x+5],0x3C,BIG_W-10);else if(i||k)for(int p=0;p<BIG_P;p++)memcpy(&g_fb[1+p][x],&bigd[k][p*BIG_W],BIG_W);x+=BIG_W;}
}
static void glowny(void)
{
  static const char *dn[]={"nd.","pn.","wt.","śr.","czw.","pt.","sob."},*ms[]={"stycznia","lutego","marca","kwietnia","maja","czerwca","lipca","sierpnia","września","paźdz.","listopada","grudnia"};
  struct tm t;char b[40];bool j=lokalny(&t);czysc();
  txt(0,0,g_siec==SIEC_OK?"Wi-Fi OK":g_siec==SIEC_DHCP?"Wi-Fi: adres...":CFG_MAGIC!=REG(CFG_ADDR)?"Brak ustawień":"Wi-Fi: łączę...",false);
  zegar(j?t.tm_hour:0,j?t.tm_min:0,!j||!(t.tm_sec&1),j);
  if(j){snprintf(b,sizeof b,"%s %d %s",dn[t.tm_wday],t.tm_mday,ms[t.tm_mon]);srodek(7,b,false);}else srodek(7,"czekam na czas",false);
}
/* strony ze strefami: 5 na strone, wlaczane gora/dol na ekranie glownym */
static int ile_stref(void){int k=0;for(int i=0;i<STREF;i++)k+=g_strefy[i].id!=0;return k;}
static int kolejnosc(int *lp){int k=0;for(int i=0;i<STREF;i++)if(g_strefy[i].id){int j=k++;while(j&&g_strefy[lp[j-1]].id>g_strefy[i].id){lp[j]=lp[j-1];j--;}lp[j]=i;}return k;}
static struct strefa_s *ktora(int n){int lp[STREF],k=kolejnosc(lp);return n>=0&&n<k?&g_strefy[lp[n]]:NULL;}
static void strefy(int str,int kursor)
{
  int lp[STREF],k=kolejnosc(lp);char b[40];
  czysc();snprintf(b,sizeof b,"Strefy %d/%d",str,(k+4)/5);srodek(0,b,true);
  for(int i=0;i<5&&(str-1)*5+i<k;i++)
    {
      struct strefa_s *z=&g_strefy[lp[(str-1)*5+i]];const char *p=z->nazwa;if(*p)snprintf(b,sizeof b,"%s",z->nazwa);else snprintf(b,sizeof b,"Strefa %d",(str-1)*5+i+1);
      p=b;for(int c=0;c<10&&*p;c++)kod(&p);b[p-b]=0;txt(0,2+i,b,false);
      if(z->wyl)strcpy(b,"wył.");else if(z->temp<=-1000)strcpy(b,"--.-");else snprintf(b,sizeof b,"%d.%d",z->temp/10,abs(z->temp%10));
      txt(120-8*dlug(b),2+i,b,false);if(z->stan&1)txt(120,2+i,"*",false);if((str-1)*5+i==kursor)for(int x=0;x<128;x++)g_fb[2+i][x]^=255;
    }
  srodek(7,!rs_zywy()?"Listwa milczy":kursor>=0?"MENU = wybierz":"MENU = zmień",false);
}
static const char *const poz[]={"Informacje","Kontrast","Ściemnianie","Dźwięk","Restart"};
#define NP 5
enum{GLOWNY,MENU,INFO,KONTR,SCIEM,DZW,REST,WYBOR,SMENU,STEMP,SWYN};
static int g_str;                                     /* strefa wybrana na ekranie, kolejno od 0 */
static void rysuj(int e,int w,int v)
{
  char b[40];if(e==GLOWNY){if(w)strefy(w,-1);else glowny();return;}
  if(e==WYBOR){strefy(g_str/5+1,g_str);return;}
  if(e>=SMENU)
    {
      struct strefa_s *z=ktora(g_str);czysc();if(!z)return;snprintf(b,sizeof b,"%.23s",z->nazwa);const char *p=b;for(int c=0;c<15&&*p;c++)kod(&p);b[p-b]=0;srodek(0,b,true);
      if(e==SMENU){wiersz(2,"Temperatura",w==0);wiersz(3,"Harmonogram",w==1);wiersz(4,z->wyl?"Włącz strefę":"Wyłącz strefę",w==2);snprintf(b,sizeof b,"%s %d.%d",z->wyl?"wył.":z->tryb==3?"stała":z->tryb==4?"czasowa":"harm.",z->zad/10,z->zad%10);srodek(7,b,0);}
      else if(e==STEMP){snprintf(b,sizeof b,"< %d.%d° >",v/10,v%10);srodek(3,b,0);srodek(5,"góra / dół",0);srodek(7,"MENU = zapisz",0);}
      else{int r=strefa_wynik(z->id);srodek(3,r==WYN_TRWA?"Wysyłam...":r==WYN_OK?"Zapisane":"Nie wyszło",0);if(r==WYN_BLAD)srodek(5,"Listwa milczy",0);}
      return;
    }
  czysc();srodek(0,e==MENU?"MENU":poz[e-INFO],true);
  switch(e){
    case MENU:for(int i=0;i<NP;i++)wiersz(2+i,poz[i],i==w);break;
    case INFO:{uint8_t *a=(uint8_t *)&g_ip;uint32_t u=teraz_s();
      snprintf(b,sizeof b,"Wersja %s%s",WERSJA,slot_teraz()?" B":" A");txt(0,2,b,0);
      if(g_siec==SIEC_OK)snprintf(b,sizeof b,"%d.%d.%d.%d",a[0],a[1],a[2],a[3]);else snprintf(b,sizeof b,"Brak sieci %d",g_proby);txt(0,3,b,0);
      snprintf(b,sizeof b,"Działa %ud %u:%02u",(unsigned)(u/86400),(unsigned)(u/3600%24),(unsigned)(u/60%60));txt(0,4,b,0);
      txt(0,5,wersja_nowa()?"Wersja próbna":"Wersja pewna",0);snprintf(b,sizeof b,"RS: %s  %d st.",rs_zywy()?"ok":"cisza",ile_stref());txt(0,6,b,0);break;}
    case KONTR:snprintf(b,sizeof b,"< %d >",v);srodek(3,b,0);srodek(5,"góra / dół",0);srodek(7,"MENU = zapisz",0);break;
    case SCIEM:if(v)snprintf(b,sizeof b,"%d%% po minucie",v);else strcpy(b,"gaśnie zupełnie");srodek(3,b,0);srodek(5,"góra / dół",0);srodek(7,"MENU = zapisz",0);break;
    case DZW:srodek(3,v?"Włączony":"Wyłączony",0);srodek(5,"góra / dół",0);srodek(7,"MENU = zapisz",0);break;
    case REST:srodek(3,"Na pewno?",0);srodek(5,"MENU = tak",0);srodek(6,"EXIT = nie",0);break;}
}
int main(int argc,char *argv[])
{
  (void)argc;(void)argv;int e=GLOWNY,w=0,v=0,stare=0,ile=0,jasn=0;uint32_t dotyk,ostat=0;bool odsw=true,ciemno=false,polk=false;
  hw_init();srodek(3,"TECH-RS-Local",false);srodek(5,WERSJA,false);lcd_flush();siec_start();rs_start();api_start();
  for(int i=0;i<=1000;i+=50){swiatlo(i);usleep(20000);}jasn=1000;usleep(600000);dotyk=teraz_s();
  for(;;)
    {
      usleep(20000);uint32_t t=teraz_s();
      static int ota_p=-2;static uint32_t ota_t;if(g_ota!=ota_p){ota_p=g_ota;ota_t=t;}
      if(g_ota>=0?t-ota_t<60:t-g_siec_zyje<90)iwdg();                       /* watek sieci zawisl: watchdog zrestartuje */
      if(wersja_nowa()&&((g_siec==SIEC_OK&&g_online_od&&t-g_online_od>=45&&t>=45)))wersja_potwierdz();
      if(wersja_nowa()&&t>420)boardctl(BOARDIOC_RESET,0);            /* proba nieudana */
      if(g_ota>=0){char b[24];czysc();srodek(1,"Aktualizacja",true);snprintf(b,sizeof b,g_ota>100?"Restart...":"%d%%",g_ota);srodek(4,b,false);memset(&g_fb[6][14],0,100);memset(&g_fb[6][14],0x3C,g_ota>100?100:g_ota);srodek(7,"nie wyłączaj",false);lcd_flush();swiatlo(1000);jasn=1000;dotyk=t;odsw=true;continue;}
      /* przyciski: 2 zgodne odczyty, gora/dol powtarzaja sie przy trzymaniu */
      int k=klawisze(),n=0;static int pop;if(k==pop){if(k!=stare){n=k&~stare;stare=k;ile=0;}else if((k&6)&&++ile>25&&!(ile%5))n=k&6;}pop=k;
      if(n){dotyk=t;if(ciemno){ciemno=false;n=0;buzz(8);ile=-1000;}else if(ile==0)buzz(8);}
      if(!ciemno&&t-dotyk>=SCIEMN_PO){ciemno=true;if(e==KONTR)lcd_kontrast(g_set.kontrast);e=GLOWNY;w=0;odsw=true;}
      int cel=ciemno?g_set.sciemn*10:1000,kr=ciemno?(jasn-cel)/25+4:120;if(jasn<cel){jasn+=kr;if(jasn>cel)jasn=cel;swiatlo(jasn);}else if(jasn>cel){jasn-=kr;if(jasn<cel)jasn=cel;swiatlo(jasn);}
      if(n)
        {
          odsw=true;
          if(e==GLOWNY){int st=(ile_stref()+4)/5+1;if((n&8)&&w){e=WYBOR;g_str=(w-1)*5;}else if(n&8){e=MENU;w=0;}else if(n&1)w=0;else if(n&2)w=(w+st-1)%st;else if(n&4)w=(w+1)%st;}
          else if(e==WYBOR){int il=ile_stref();if(n&1){e=GLOWNY;w=g_str/5+1;}else if(n&8){e=SMENU;w=0;}else if(il)g_str=(g_str+((n&2)?il-1:1))%il;}
          else if(e==SWYN){e=WYBOR;}
          else if(e==SMENU||e==STEMP)
            {
              struct strefa_s *z=ktora(g_str);int p=0;
              if(!z)e=GLOWNY,w=0;
              else if(e==SMENU){if(n&1)e=WYBOR;else if(n&2)w=(w+2)%3;else if(n&4)w=(w+1)%3;else if(w==0){e=STEMP;v=(z->zad+2)/5*5;if(v<TEMP_MIN)v=TEMP_MIN;if(v>TEMP_MAX)v=TEMP_MAX;}else p=w==1?POL_HARM:z->wyl?POL_WL:POL_WYL;}
              else{if(n&1)e=SMENU;else if(n&2)v+=v<TEMP_MAX?5:0;else if(n&4)v-=v>TEMP_MIN?5:0;else p=POL_TEMP;}
              if(p){strefa_polec(z->id,p,v);e=SWYN;}
            }
          else if(e==MENU){if(n&1){e=GLOWNY;w=0;}else if(n&2)w=(w+NP-1)%NP;else if(n&4)w=(w+1)%NP;else{e=INFO+w;v=e==KONTR?g_set.kontrast:e==SCIEM?g_set.sciemn:g_set.dzwiek;}}
          else if(n&1){if(e==KONTR)lcd_kontrast(g_set.kontrast);if(e==SCIEM)jasn=1000,swiatlo(1000);e=MENU;}
          else if(e==KONTR){if(n&2)v+=v<50;if(n&4)v-=v>10;lcd_kontrast(v);if(n&8){g_set.kontrast=v;set_save();e=MENU;}}
          else if(e==SCIEM){if(n&2)v+=v<30?(v<10?1:5):0;if(n&4)v-=v>0?(v<=10?1:5):0;if(n&8){g_set.sciemn=v;set_save();e=MENU;}}
          else if(e==DZW){if(n&6)v=!v;if(n&8){g_set.dzwiek=v;set_save();e=MENU;}}
          else if(e==REST){if(n&8){czysc();srodek(3,"Restart...",0);lcd_flush();netlib_ifdown("wlan0");usleep(300000);boardctl(BOARDIOC_RESET,0);}}
        }
      struct timespec r;clock_gettime(CLOCK_REALTIME,&r);bool h=r.tv_nsec>=500000000;if(r.tv_sec!=(time_t)ostat||h!=polk){ostat=r.tv_sec;polk=h;odsw=true;}
      if(odsw){rysuj(e,w,v);lcd_flush();odsw=false;}
    }
}
