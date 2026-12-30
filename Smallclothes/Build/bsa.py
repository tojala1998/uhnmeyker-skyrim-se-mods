# Reads Special Edition archives (.bsa)
import struct

def lz4(b):
    h=b[4]; i=6+(8 if h&8 else 0)+1; out=bytearray()   # frame header
    while True:
        n=struct.unpack_from('<I',b,i)[0]; i+=4
        if not n: break
        raw=n>>31; n&=0x7fffffff; e=i+n
        if raw: out+=b[i:e]; i=e
        else:
            while i<e:
                t=b[i]; i+=1; l=t>>4
                if l==15:
                    while True:
                        x=b[i]; i+=1; l+=x
                        if x!=255: break
                out+=b[i:i+l]; i+=l
                if i>=e: break
                o=b[i]|b[i+1]<<8; i+=2; l=(t&15)
                if l==15:
                    while True:
                        x=b[i]; i+=1; l+=x
                        if x!=255: break
                l+=4; p=len(out)-o
                for k in range(l): out.append(out[p+k])
        if h&16: i+=4
    return bytes(out)
def entries(f):
    b=open(f,'rb').read(); _,v,off,fl,nd,nf,ldn,lfn,_=struct.unpack_from('<4sIIIIIIII',b); assert v==105
    p=off; D=[]
    for i in range(nd): _,c,_,o=struct.unpack_from('<QIIQ',b,p); p+=24; D.append(c)
    F=[]
    for c in D:
        l=b[p]; d=b[p+1:p+l].decode('latin1'); p+=1+l
        for i in range(c): _,s,o=struct.unpack_from('<QII',b,p); p+=16; F.append([d,s,o])
    N=b[p:p+lfn].split(b'\0')
    for (d,s,o),n in zip(F,N): yield b,fl,d+'\\'+n.decode('latin1'),s,o
def read(b,fl,s,o):
    c=bool(fl&4)^bool(s&0x40000000); n=s&0x3fffffff
    if fl&0x100: l=b[o]; o+=1+l; n-=1+l
    return lz4(b[o+4:o+n]) if c else b[o:o+n]
