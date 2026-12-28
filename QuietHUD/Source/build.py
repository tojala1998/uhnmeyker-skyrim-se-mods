# HUD: health, magicka and stamina fade as soon as they are full again, with a quicker fade. Nothing else changes.
import struct as S,zlib,sys
SRC,DST=sys.argv[1:3]; b=open(SRC,'rb').read(); r=b[:8]+(zlib.decompress(b[8:]) if b[:1]==b'C' else b[8:]); n=r[8]>>3; i=8+(5+4*n+7)//8+4; out=bytearray(r[:i])
P=lambda d:b'\x96'+S.pack('<H',len(d))+d; s=lambda t:b'\0'+t.encode()+b'\0'; I=lambda v:b'\7'+S.pack('<i',v)
D=lambda v:b'\6'+S.pack('<d',v)[4:]+S.pack('<d',v)[:4]
GM,GV,CM,SM,NOT,POP,ADD,SUB,LESS,DEL=b'\x4e',b'\x1c',b'\x52',b'\x4f',b'\x12',b'\x17',b'\x47',b'\x0b',b'\x48',b'\x3a'
IF=lambda k:b'\x9d'+S.pack('<Hh',2,k); JMP=lambda k:b'\x99'+S.pack('<Hh',2,k)
this=P(s('this'))+GV; get=lambda *a:this+b''.join(P(s(x))+GM for x in a)
STEP=3
back=P(I(1))+this+P(s('_currentframe'))+GM+P(I(STEP))+SUB        # args are pushed last to first, so the count goes in between below
frame=this+P(s('_currentframe'))+GM
go=lambda val:val+P(I(1))+this+P(s('gotoAndStop'))+CM+POP
stop=this+P(s('onEnterFrame'))+DEL+POP+go(P(I(1)))
step=go(frame+P(I(STEP))+SUB)
body=P(I(STEP+1))+frame+LESS+NOT+IF(len(step)+5)+step+JMP(len(stop))+stop        # STEP+1 < frame: step back, otherwise finish on frame 1
fn=b'\x8e'+S.pack('<H',2+0+0)  # unused
func=b'\x9b'+S.pack('<H',5)+b'\0'+S.pack('<HH',0,len(body))+body                 # function () { body }
def act(m,last,pen):
    full=P(D(99.5))+get('_parent',last)+get('_parent',pen)+ADD+b'\x48'            # 99.5 < last + penalty
    shown=get('_parent',m,'TargetPercent')+get('_parent',m,'CurrentPercent')+SUB  # still filling on screen: target - current
    start=this+P(s('onEnterFrame'))+func+SM+go(P(I(40)))
    c2=shown+P(D(0.5))+LESS+NOT+IF(len(start))+start
    return full+NOT+IF(len(c2))+c2+b'\0'
KIND={b'HealthMeter_mc':act('HealthMeterLeft','lastHealthMeterPercent','HealthPenaltyPercent'),b'MagickaMeter_mc':act('MagickaMeter','lastMagickaMeterPercent','MagickaPenaltyPercent'),b'StaminaMeter_mc':act('StaminaMeter','lastStaminaMeterPercent','StaminaPenaltyPercent')}
def tag(c,x,big=False): return S.pack('<HI',c<<6|63,len(x))+x if big or len(x)>=63 else S.pack('<H',c<<6|len(x))+x
def rd(b,i):
    h=S.unpack_from('<H',b,i)[0]; i+=2; c,l=h>>6,h&63; big=l==63
    if big: l=S.unpack_from('<I',b,i)[0]; i+=4
    return c,b[i:i+l],i+l,big
done=[]
if __name__=='__main__':
    while i<len(r):
        c,x,i,big=rd(r,i)
        kd=next((q for q in KIND if c==39 and S.unpack_from('<H',x,2)[0]==200 and q+b'\0' in x),None)
        if kd:
            sid=kd; k=4; y=bytearray(x[:4]); f=1; put=0
            while k<len(x):
                c2,z,k,b2=rd(x,k)
                if c2==1:
                    if 41<=f<=199: y+=tag(12,KIND[sid]); put+=1
                    f+=1
                y+=tag(c2,z,b2)
            x=bytes(y); done.append((sid,put,f-1))
        out+=tag(c,x,big)
    assert sorted(done)==[(k,159,200) for k in sorted(KIND)],done
    S.pack_into('<I',out,4,len(out)); open(DST,'wb').write((b'CWS'+bytes(out[3:8])+zlib.compress(bytes(out[8:]),9)) if b[:1]==b'C' else bytes(out)); print('built',done,len(r),'->',len(out))
