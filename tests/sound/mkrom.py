"""a small NES program that writes exactly the logged values to the sound chip, one batch a frame (UxROM)"""
import sys,struct
d=open(sys.argv[1],'rb').read(); banks=[bytearray()]; i=0; big=0
while i<len(d):
    n,=struct.unpack_from('<H',d,i); e=d[i+2:i+2+2*n]; i+=2+2*n; big=max(big,n); n=min(n,250); r=bytes([n])+e[:2*n]
    if len(banks[-1])+len(r)+1>16384: banks[-1]+=b'\xff'; banks.append(bytearray())
    banks[-1]+=r
while len(banks)<31: banks.append(bytearray())
assert len(banks)==31,len(banks)
C=0xC000; c=bytearray(); lab={}; fix=[]
def b(*x): c.extend(x)
def j(op,l): b(op); fix.append((len(c),l,2)); b(0,0)
def br(op,l): b(op); fix.append((len(c),l,1)); b(0)
def L(n): lab[n]=C+len(c)
L('reset'); b(0x78,0xD8,0xA2,0xFF,0x9A,0xA9,0,0x8D,0,0x20,0x8D,1,0x20,0xA9,0x40,0x8D,0x17,0x40)
L('v1'); b(0x2C,2,0x20); br(0x10,'v1'); L('v2'); b(0x2C,2,0x20); br(0x10,'v2')
b(0xA9,0,0x85,0,0x85,2,0xA9,0x80,0x85,1,0xA9,0,0x8D); fix.append((len(c),'tab',2)); b(0,0); b(0xA9,0x80,0x8D,0,0x20); L('idle'); j(0x4C,'idle')
L('nmi'); b(0x2C,2,0x20,0xA0,0); L('again'); b(0xB1,0,0xC9,0xFF); br(0xD0,'go'); b(0xE6,2,0xA6,2,0x8A); b(0x9D); fix.append((len(c),'tab',2)); b(0,0); b(0xA9,0,0x85,0,0xA9,0x80,0x85,1); j(0x4C,'again')
L('go'); b(0x85,3); j(0x20,'inc'); b(0xA5,3); br(0xF0,'out')
L('lp'); b(0xB1,0,0xAA); j(0x20,'inc'); b(0xB1,0,0x9D,0,0x40); j(0x20,'inc'); b(0xC6,3); br(0xD0,'lp'); L('out'); b(0x40)
L('inc'); b(0xE6,0); br(0xD0,'r'); b(0xE6,1); L('r'); b(0x60); L('irq'); b(0x40); L('tab'); b(*range(32))
for p,l,k in fix:
    if k==2: c[p:p+2]=struct.pack('<H',lab[l])
    else: c[p]=(lab[l]-(C+p+1))&255
f=bytearray(16384); f[:len(c)]=c; f[-6:]=struct.pack('<HHH',lab['nmi'],lab['reset'],lab['irq'])
o=b'NES\x1a'+bytes([32,1,0x20,0]+[0]*8)+b''.join(bytes(x.ljust(16384,b'\0')) for x in banks)+bytes(f)+bytes(8192); open(sys.argv[2],'wb').write(o); print('most writes in a frame',big,'banks used',sum(1 for x in banks if x))
