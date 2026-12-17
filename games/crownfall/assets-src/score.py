"""Original score and collision cues, 32 kHz. Run from the game directory."""
import numpy as np,subprocess as sp
rng=np.random.default_rng(71)
S=32000
def write(name,a,level):
    x=np.clip(a*level/max(abs(a)), -1,1)
    sp.run(['ffmpeg','-loglevel','error','-y','-f','f32le','-ar',str(S),'-ac','1','-i','-','-c:a','libvorbis','-q:a','5','assets/'+name+'.ogg'],input=x.astype('<f4').tobytes(),check=True)
def voice(hz,seconds,k=2.5,slide=0):
    t=np.arange(int(seconds*S))/S
    p=2*np.pi*(hz*t+slide*(1-np.exp(-t*18)))
    return (np.sin(p)+.3*np.sin(2.002*p)+.13*np.sin(3*p))*np.minimum(1,t*110)*np.exp(-t*k)*np.minimum(1,(seconds-t)*12)
q=.5;score=np.zeros(64*S)
def note(beat,m,g,d=2,k=2):
    a=voice(440*2**((m-69)/12),d,k)
    score[(np.arange(len(a))+int(beat*q*S))%len(score)]+=g*a
ch=[(38,45,53,57,60),(34,46,53,57,62),(41,48,53,57,60),(36,43,52,55,60),
    (31,43,50,58,62),(38,45,53,57,62),(34,41,50,53,58),(33,45,52,57,61)]
for i in range(32):
    c=ch[(i if i<16 else i+4)%8]
    b=4*i
    note(b,c[0],.66,2.3,1)
    note(b,c[2],.24,2.4,.9)
    for j in range(8):
        if rng.random()<.28 or (i%8==7 and j>=3):continue
        note(b+.5*j,c[rng.choice([1,2,3,4])],rng.uniform(.16,.34),1.2,4)
    if i%8 in [1,2,3,5,6]:
        note(b,c[4],.28,1.7,1)
        note(b+2.5,c[3],.23,1.3,1)
    for j in ([0,1.5,3] if i%4==2 else [0,2]):
        t=np.arange(S)/S
        score[(np.arange(S)+int((b+j)*q*S))%len(score)]+=.7*np.sin(2*np.pi*(57*t+3*(1-np.exp(-36*t))))*np.exp(-8*t)
write('court',score+.17*np.roll(score,11960)+.08*np.roll(score,20200),.66)
for i,(f,s,k) in enumerate([(109,.32,16),(410,.28,15),(320,.4,9),(205,.36,12),(588,.52,6),(82,1.1,4),(294,1.6,2)]):
    y=voice(f,s,k,[1,2,-2,5,-5,4,0][i])
    if i in [0,5]:
        t=np.arange(len(y))/S
        y+=np.convolve(rng.normal(size=len(y)),np.ones(9)/5,mode='same')*np.exp(-t*k)
    if i in [2,4,6]:
        for j,r in enumerate([1.25,1.5,2]):
            lag=int(S*s*.14*(j+1))
            y[lag:]+=.65*voice(f*r,s,k)[:-lag]
    write('cue'+str(i),y,.72)
# Exhaust, impact and breaking glass.
t=np.arange(int(S*.83))/S
noise=np.random.default_rng(308).normal(size=len(t))
roar=np.convolve(noise,np.ones(16)/4,mode='same')
write('cue7',(roar+.3*np.sin(2*np.pi*(395*t-205*t*t)))*np.minimum(1,t*50)*np.exp(-4*t),.9)
write('cue8',(roar+1.15*np.sin(2*np.pi*(44*t+5*(1-np.exp(-32*t)))))*np.exp(-6*t),.94)
glass=sum(np.sin(t*2*np.pi*f)*np.exp(-t*(12+j*3)) for j,f in enumerate([1323,1724,2850,2180,3710]))
write('cue9',.31*glass+noise*np.exp(-27*t)+roar*np.exp(-5*t),.81)
