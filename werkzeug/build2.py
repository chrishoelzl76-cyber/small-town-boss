import sys,os,wave,struct,random,math
sys.path.insert(0,'/home/user/gen2')
import build
from build import OUT,T_,fnv,convert
from lines import FIG,PLAYER_VOICE,K,E
from lines2 import *
TALK=concept()
def arr(name,items): return '\tstatic const TCHAR* const %s[] = { %s };'%(name,', '.join(T_(s) for s in items))
def header():
    p=OUT+'Source/SmallTownBoss/STBLines.h'
    t=open(p,encoding='utf-8-sig').read().replace('\r\n','\n')
    if '// Small Talk' in t: t=t[:t.index('\t// Small Talk')]+'}\n'
    o=['\t// Small Talk je Figur, Reihenfolge wie oben','\tstruct FList { const TCHAR* const* Lines; int32 Num; };']
    for key,N in (('greet','Greet'),('daily','Daily'),('gossip','Gossip'),('friend','Friend')):
        for f in FIG: o.append(arr('%s_%s'%(N,f['id']),TALK[f['id']][key]))
        o.append('\tstatic const FList %s[] = { %s };'%(N,', '.join('{ %s_%s, %d }'%(N,f['id'],len(TALK[f['id']][key])) for f in FIG)))
    o+=['\tstatic const int32 VoiceType[] = { %s }; // 80 Mann, 81 Frau, 82 Kind'%', '.join(str(TYPE[f['id']]) for f in FIG),
        '','\t// Gespräche untereinander: Art 0 Plausch, 1 Streit, 2 Gaudi','\tstruct FChat { int32 Kind; bool bAdult; int32 Num; const TCHAR* Lines[4]; };']
    for N,l in (('Chats',TALKS),('KidChats',KIDTALKS)):
        o.append('\tstatic const FChat %s[] =\n\t{'%N)
        for kind,adult,lines in l: o.append('\t\t{ %d, %s, %d, { %s } },'%(kind,'true' if adult else 'false',len(lines),', '.join(T_(s) for s in lines)))
        o.append('\t};')
    o+=[arr('Shouts',SHOUTS),arr('NoDeal',NODEAL),arr('PlayerTalk',PLAYER_TALK),arr('Mischief',BACK),'',
        '\tstruct FQuestion { const TCHAR* Ask; const TCHAR* Mine[3]; const TCHAR* Back[3]; };','\tstatic const FQuestion Questions[] =','\t{']
    for q,a in QUESTIONS: o.append('\t\t{ %s, { %s }, { %s } },'%(T_(q),', '.join(T_(x[0]) for x in a),', '.join(T_(x[1]) for x in a)))
    o+=['\t};','}','']
    assert t.rstrip().endswith('}')
    t=t.rstrip()[:-1]+'\n'.join(o)
    open(p,'w',encoding='utf-8-sig',newline='\r\n').write(t)
TYPEVOICE={80:(E,'neutral','angry',1.0,0.95),81:('de_DE-kerstin-medium',None,None,1.0,0.95),82:('de_DE-kerstin-medium',None,None,1.28,0.92)}
def voices():
    from piper import PiperVoice, SynthesisConfig
    cache={}
    jobs={}
    idx={f['id']:i for i,f in enumerate(FIG)}
    for id,d in TALK.items():
        for key in d:
            for s in d[key]: jobs[(idx[id],s)]=(FIG[idx[id]]['voice'],False)
    for kind,adult,lines in TALKS:
        for s in lines:
            for ty in (80,81): jobs[(ty,s)]=(TYPEVOICE[ty],kind==1)
    for kind,adult,lines in KIDTALKS:
        for s in lines: jobs[(82,s)]=(TYPEVOICE[82],False)
    for s in SHOUTS+NODEAL+BACK+[q for q,a in QUESTIONS]+[x[1] for q,a in QUESTIONS for x in a]:
        for ty in (80,81,82): jobs[(ty,s)]=(TYPEVOICE[ty],False)
    for s in PLAYER_TALK+[x[0] for q,a in QUESTIONS for x in a]: jobs[(90,s)]=(PLAYER_VOICE,False)
    made=0
    for (who,text),((m,spk,angry,pitch,tempo),is_angry) in jobs.items():
        name='v%d_%08x'%(who,fnv(text))
        if os.path.exists(OUT+'Audio/'+name+'.wav'): continue
        if m not in cache: cache[m]=PiperVoice.load('/home/user/gen2/models/%s.onnx'%m)
        v=cache[m]; sid=v.config.speaker_id_map[angry if is_angry else spk] if spk else None
        with wave.open('/home/user/gen2/tmp.wav','wb') as w: v.synthesize_wav(text,w,syn_config=SynthesisConfig(speaker_id=sid,length_scale=tempo*pitch))
        convert('/home/user/gen2/tmp.wav',name,'asetrate=%d,aresample=22050,loudnorm=I=-15:TP=-1.5'%int(v.config.sample_rate*pitch))
        made+=1
    print(made,'neue Sätze')
def crowd():
    # Stimmengewirr: viele leise Sätze übereinander, als Schleife von 20 Sekunden
    r=random.Random(7); R=22050; L=R*20; mix=[0.0]*L
    files=[]
    for who,key in [(f,k) for f in range(11) for k in ('daily','gossip')]:
        for s in TALK[FIG[who]['id']][key]:
            p=OUT+'Audio/v%d_%08x.wav'%(who,fnv(s))
            if os.path.exists(p): files.append(p)
    r.shuffle(files)
    for n,p in enumerate((files*3)[:70]):
        w=wave.open(p); d=struct.unpack('<%dh'%w.getnframes(),w.readframes(w.getnframes()))
        start=int((n/70*L + r.uniform(0,R))%L); g=r.uniform(0.3,0.7)
        for i,x in enumerate(d): mix[(start+i)%L]+=x*g
    peak=max(map(abs,mix))
    build.save('gewirr',[x/peak*0.8 for x in mix])
header(); voices(); crowd()
