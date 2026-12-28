#include <string.h>
#include "rslink.h"
#define BIN 0x50
#define TEKST 0x49
#define FRAG 134
enum { WOLNE, ZAPOW, DANE };
uint16_t rsl_crc(const uint8_t *d,int n){uint16_t c=0xFFFF;while(n--){c^=*d++;for(int i=0;i<8;i++)c=(c&1)?(c>>1)^0x8408:c>>1;}return c;}
static int koniec(uint8_t *f,int n){uint16_t c=rsl_crc(f,n);f[n++]=2;f[n++]=0x18;f[n++]=c>>8;f[n++]=c;return n;}
bool rsl_dodaj(struct rslink *l,uint8_t typ,const void *d,int n){if(l->qn>=RSL_Q||n>(int)sizeof l->q[0].d)return false;struct rslmsg *m=&l->q[l->qn++];m->typ=typ;m->n=n;memcpy(m->d,d,n);return true;}
static void zdejmij(struct rslink *l){l->tx=l->q[0];l->qn--;memmove(l->q,l->q+1,l->qn*sizeof l->q[0]);}
void rsl_przerwij(struct rslink *l){if(l->st!=WOLNE){if(l->qn<RSL_Q){memmove(l->q+1,l->q,l->qn*sizeof l->q[0]);l->q[0]=l->tx;l->qn++;}l->st=WOLNE;}}
static int pole(uint8_t *o,uint8_t tag,const uint8_t *v,int n){o[0]=n+2;o[1]=tag;o[2]=0;memcpy(o+3,v,n);return n+3;}
static int opis(struct rslink *l,uint8_t *o,bool powitanie)
{
  static const uint8_t wer[]={3,0x40},w28[]={6,0,0,0},w2a[]={0xf9,1,0,0},je[]={1},zera[8]={0};uint8_t m[8]={0},dh[1]={powitanie?0:l->dhcp};int n=0;memcpy(m,l->mac,6);
  n+=pole(o+n,0x15,wer,2);n+=pole(o+n,0x14,m,8);n+=pole(o+n,0x28,w28,4);if(powitanie)n+=pole(o+n,0x16,zera,8);
  n+=pole(o+n,0x2a,w2a,4);n+=pole(o+n,0x1e,je,1);if(powitanie)n+=pole(o+n,0x2b,l->id,4);n+=pole(o+n,0x01,dh,1);
  n+=pole(o+n,2,l->ip,4);n+=pole(o+n,3,l->maska,4);n+=pole(o+n,4,l->gw,4);n+=pole(o+n,5,l->dns,4);n+=pole(o+n,0x0a,je,1);return n;
}
static void trojka(struct rslink *l,bool z){static const uint8_t Z[4]={0};uint8_t o[32];int n=pole(o,2,z?Z:l->ip,4);n+=pole(o+n,3,z?Z:l->maska,4);n+=pole(o+n,4,z?Z:l->gw,4);rsl_dodaj(l,BIN,o,n);}
static void potwierdz(struct rslink *l){static const uint8_t a[]={3,0x1e,0,1};if(l->acks>0&&l->now-l->ack_t>=4500&&rsl_dodaj(l,BIN,a,4)){l->acks--;l->ack_t=l->now;}}
static void od_sterownika(struct rslink *l,const uint8_t *d,uint32_t n)
{
  bool pyta=false;
  for(uint32_t i=0;i+3<=n;){uint32_t len=d[i];uint8_t tag=d[i+1];if(len<2||i+1+len>n)break;const uint8_t *v=d+i+3;uint32_t k=len-2;
    if(!k&&(tag==0x15||tag==0x14||tag==2))pyta=true;
    if(tag==1&&k){l->dhcp=v[0]!=0;if(l->dhcp)trojka(l,true);trojka(l,false);}
    else if(tag==0x16&&k>=8&&v[0]==0xff&&v[7]==0x7f)l->prosby_czas++;
    else if(tag==0x0b)l->prosby_rej++;                               /* rejestracja w chmurze: swiadomie bez odpowiedzi */
    i+=1+len;}
  if(pyta){uint8_t o[96];l->prosby_opis++;rsl_dodaj(l,BIN,o,opis(l,o,false));}
}
static void odebrana(struct rslink *l)
{
  uint32_t n=l->rxn<RSL_RX?l->rxn:RSL_RX;l->wiad++;
  if(l->rxtyp==TEKST){l->acks++;potwierdz(l);l->rx[n]=0;if(l->tekst)l->tekst((const char *)l->rx,n);}
  else if(l->rxtyp==BIN){od_sterownika(l,l->rx,n);if(l->bin)l->bin(l->rx,n);}
}
static const uint8_t SONDA[]={2,0x26,0xff,0xf4,4,0,0,6,0x17,0x88,0,2,3,2,0,0},SZUKA[]={2,0x26,0xff,0xf4,0x17,0x88,0,0};
/* Bez lacznosci sterownik co 3 s powtarza ostatnia ramke z naglowkiem obcietym do 1 bajtu, zaraz po nim jest adres `17 88`.
 * Zwykle to `06 17 88 .. 03 02` (sonda), ale po zerwaniu w trakcie wiadomosci zaobserwowano tez `06 17 88 .. 03 01` i `04 17 88 .. 03 02`.
 * `00 17 88` to co innego: zapowiedz po zimnym starcie sterownika. Odpowiedz jest ta sama: powitanie od nowa. */
bool rsl_sonda(const uint8_t *f,int n){return (n>=(int)sizeof SONDA&&!memcmp(f,SONDA,7)&&f[7]&&f[8]==0x17&&f[9]==0x88)||(n==sizeof SZUKA&&!memcmp(f,SZUKA,n));}
static int fragment(struct rslink *l,uint8_t *o){int n=l->tx.n-l->sent;if(n>FRAG)n=FRAG;o[0]=3;o[1]=1;memcpy(o+2,l->tx.d+l->sent,n);l->sent+=n;return n+2;}
int rsl_ramka(struct rslink *l,const uint8_t *f,int n,uint32_t now,uint8_t *out)
{
  l->now=now;
  if(rsl_sonda(f,n))
    {
      l->start=true;l->id_t=now;l->ack_t=now-4500;l->acks=0;l->qn=0;l->rxn=0;l->sent=0;l->powitania++;
      if(f[4]==0x17){static const uint8_t o[]={2,0x26,0xff,0xf4,0x17,0x88,0,6};l->st=WOLNE;memcpy(out,o,8);return koniec(out,8);}
      static const uint8_t o[]={2,0x26,0xff,0xf4,4,0,0,8,1,1,0,0,0,1,0,1};uint8_t c[96];rsl_dodaj(l,BIN,c,opis(l,c,true));
      l->tx.typ=1;l->tx.n=1;l->tx.d[0]=0;l->st=ZAPOW;memcpy(out,o,16);return koniec(out,16);
    }
  if(!l->start){l->start=true;l->id_t=now;l->ack_t=now-4500;}
  if(now-l->id_t>=10000){uint8_t p[7]={6,0x2b,0};memcpy(p+3,l->id,4);rsl_dodaj(l,BIN,p,7);l->id_t+=10000;if(now-l->id_t>=10000)l->id_t=now;}
  potwierdz(l);
  if(n<16||memcmp(f,SONDA,7)){l->zle++;return 0;}
  const uint8_t *b=f+7;int left=n-7;bool zgoda=false,pot=false;int cnt=0;
  if(b[0]==6&&b[1]==4&&left>=9){if(b[4]){pot=true;cnt=b[2]<<8|b[3];}b+=9;left-=9;}
  else if(b[0]==4&&b[1]==2&&b[2]==1){zgoda=true;b+=5;left-=5;}
  else if(b[0]==0&&b[1]==0x17&&b[2]==0x88){b++;left--;}
  else{l->zle++;return 0;}
  if(left<4){l->zle++;return 0;}
  int pl=b[2]<<8|b[3];if(pl>left-4){l->zle++;return 0;}
  const uint8_t *p=b+4;l->ramki++;
  bool r_zg=false,r_pot=false;uint32_t r_cnt=0;uint8_t r_fl=0;
  if(pl==8&&p[0]==1&&p[1]==1){l->rxtyp=p[5];l->rxlen=p[6]<<8|p[7];l->rxn=0;r_zg=true;}
  else if(pl>2&&p[0]==3&&p[1]==1){for(int i=2;i<pl;i++){if(l->rxn<RSL_RX)l->rx[l->rxn]=p[i];l->rxn++;}r_pot=true;r_cnt=l->rxn;r_fl=l->rxn>=l->rxlen?3:1;}
  else if(pl==2&&p[0]==3&&p[1]==1&&l->rxn){odebrana(l);l->rxn=0;}
  uint8_t o[140]={3,2};int on=2;bool pusto=true;
  if(l->st==ZAPOW&&zgoda){l->sent=0;on=fragment(l,o);pusto=false;l->st=DANE;}
  else if(l->st==DANE&&pot&&cnt==l->sent){pusto=false;if(l->sent>=l->tx.n){o[0]=3;o[1]=1;on=2;l->st=WOLNE;}else on=fragment(l,o);}
  if(l->st==WOLNE&&pusto&&l->qn){zdejmij(l);uint8_t a[8]={1,1,0,0,0,l->tx.typ,0,l->tx.n};memcpy(o,a,8);on=8;l->st=ZAPOW;}
  static const uint8_t H[]={2,0x26,0xff,0xf4,0x17,0x88,0};int k=7;memcpy(out,H,7);
  if(r_zg){static const uint8_t h[]={4,2,1,0xff,0xff};memcpy(out+k,h,5);k+=5;}
  else{uint8_t h[]={6,4,r_pot?r_cnt>>8:0,r_pot?r_cnt:0,r_pot?r_fl:0,0xff,0xff,0,0};memcpy(out+k,h,9);k+=9;}
  out[k++]=4;out[k++]=0;out[k++]=on>>8;out[k++]=on;memcpy(out+k,o,on);k+=on;for(int i=on;i%4;i++)out[k++]=0;
  return koniec(out,k);
}
