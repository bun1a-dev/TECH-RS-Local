#!/usr/bin/env python3
# Aktualizacja ST-5060 przez siec. Uzycie: ota.py [adres] [--info] [--test-zly-klucz] [--test-zepsuta]
import socket,sys,os,struct,hmac,hashlib,time
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from obraz import crc
H=next((a for a in sys.argv[1:] if a[0]!='-'),os.environ.get('TECH_HOST')) or sys.exit('Podaj adres modulu, np. ota.py 192.0.2.10, albo ustaw TECH_HOST'); G=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..'); O=os.path.join(G,'build','out','')
def rd(s,n):
    b=b''
    while len(b)<n:
        x=s.recv(n-len(b))
        if not x: raise EOFError('modul zamknal polaczenie')
        b+=x
    return b
s=socket.create_connection((H,5060),8); s.settimeout(40); h=rd(s,48); assert h[:4]==b'S560','to nie ST-5060'
print(f"modul: wersja {h[24:].split(bytes(1))[0].decode()}, slot {'AB'[h[5]]}, {'probna' if h[6] else 'pewna'}")
if '--info' in sys.argv: sys.exit()
k=open(os.path.join(G,'ota.key'),'rb').read()
for a in sys.argv:
    if a.startswith('--mac='):
        n=struct.pack('<II',8,0)+bytes.fromhex(a[6:].replace(':','')).ljust(32,bytes(1)); s.sendall(n+hmac.new(k,h[8:24]+bytes([1-h[5]])+n,'sha256').digest()); sys.exit('MAC zapisany' if rd(s,1)==b'K' else 'NIE zapisano (byl juz ustawiony?)')
for o,z in(('--log',1),('--restart',2),('--rs',3),('--linia',4),('--rs-cisza',5),('--rs-nadawaj',6),('--strefy',7)):
    if o in sys.argv:
        n=struct.pack('<II',z,0)+bytes(32); s.sendall(n+hmac.new(k,h[8:24]+bytes([1-h[5]])+n,'sha256').digest()); r=rd(s,1)
        if r==b'E': sys.exit('odrzucone')
        if z==1:
            hd=rd(s,4096); m,hh=struct.unpack_from('<II',hd); b=hd[8:]; hh%=len(b); print((b[hh:]+b[:hh]).replace(bytes(1),b'').decode('ascii','replace').strip())
        if z==7:
            w=struct.unpack('<8I',rd(s,32)); print('ramek %d, zlych %d, odpowiedzi %d, pominietych %d, najdluzsza zwloka %d us, nadaje %d, praca %d s'%w[:7])
            for _ in range(8):
                q=rd(s,96).split(bytes(1))[0].decode()
                if q: i,nz,t,zd,st,tr,wy,k=q.split(';'); print(f'  {i} {nz or "?":20} {int(t)/10:6.1f}  zadana {int(zd)/10:5.1f}  stan {st} tryb {tr}{" WYL" if wy=="1" else ""}  {w[6]-int(k)} s temu')
            d=rd(s,8192); g=w[7]; d=d[:g] if g<=8192 else d[g%8192:]+d[:g%8192]
            if '-v' in sys.argv: print(d.decode('utf8','replace'))
        if z==4:
            w=struct.unpack('<8I',rd(s,32)); print(f'probek {w[0]}, nisko {100*w[1]/w[0]:.3f}%, zmian {w[2]}, A={w[3]:04x} B={w[4]:04x} C={w[5]:04x} SR={w[6]:x} CR1={w[7]:x}')
        if z==3:
            d=rd(s,16+2048); by,ok,zl,os_=struct.unpack_from('<4I',d); b=d[16:]; b=b[:by] if by<=2048 else b[by%2048:]+b[:by%2048]
            print(f'bajtow {by}, ramek dobrych {ok}, zlych {zl}, ostatnia w {os_}. s pracy'); print(b[-int(os.environ.get('ILE','256')):].hex(' ').replace('02 26 ff f4','\n02 26 ff f4'))
        sys.exit()
cel=1-h[5]; d=bytearray(open(O+'ab'[cel]+'.bin','rb').read())
if '--test-zepsuta' in sys.argv:
    e=(struct.unpack_from('<I',d,4)[0]&~1)-(0x8080000 if cel else 0x8010000); d[e:e+2]=b'\xfe\xe7'; print('UWAGA: celowo zepsuty obraz (petla na starcie)')
if '--test-zly-klucz' in sys.argv: k=bytes(32)
n=struct.pack('<II',len(d),crc(d))+hashlib.sha256(d).digest(); s.sendall(n+hmac.new(k,h[8:24]+bytes([cel])+n,'sha256').digest())
if rd(s,1)!=b'K': sys.exit('modul ODRZUCIL aktualizacje')
print('podpis ok, kasuje slot','AB'[cel]); assert rd(s,1)==b'W','blad kasowania'; t=time.time()
for i in range(0,len(d),1024): s.sendall(d[i:i+1024])
r=rd(s,1); print('wgrane %.0f KB w %.0f s:'%(len(d)/1024,time.time()-t),'OK, restart' if r==b'D' else 'BLAD'); sys.exit(r!=b'D')
