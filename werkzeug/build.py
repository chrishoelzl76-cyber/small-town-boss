import sys,os,subprocess,wave,struct,math,random,io
sys.path.insert(0,'/home/user/gen2')
from lines import *
OUT='/mnt/project-files/smalltownboss/SmallTownBoss/'
def c(s): return '"'+s.replace('\\','\\\\').replace('"','\\"')+'"'
def T_(s): return 'TEXT(%s)'%c(s)
def header():
    o=['#pragma once','#include "CoreMinimal.h"','','// Alle Leute und ihre Sätze (aus dem Konzept, Tab "Dialoge"). Zu jedem Satz liegt eine Sprachdatei im Ordner Audio.','namespace STBLines','{',
     '\tstruct FFigure','\t{','\t\tconst TCHAR* Name;','\t\tbool bChild;','\t\tFLinearColor Coat;','\t\tFLinearColor Hair;','\t\tint32 HairStyle; // 0 kurz, 1 lang, 2 Knoten, 3 Zöpfe, 4 Glatze','\t\tint32 Hat;       // 0 keiner, 1 Kopftuch, 2 Bauernhut, 3 Dienstkappe','\t\tbool bGlasses;','\t\tbool bBeard;','\t\tconst TCHAR* Talk[4];','\t\tconst TCHAR* Angry[3];','\t\tconst TCHAR* Adult[2]; // derb, nur ohne Kinder','\t\tconst TCHAR* Happy[2];','\t};','',
     '\tenum { %s, FigureCount };'%', '.join(f['id'] for f in FIG),'\tconstexpr int32 PlayerVoice = 90;','\tconstexpr int32 RadioVoice = 91;','','\tstatic const FFigure Figures[] =','\t{']
    for f in FIG:
        o.append('\t\t{ %s, %s, FLinearColor(%sf, %sf, %sf), FLinearColor(%sf, %sf, %sf), %d, %d, %s, %s,'%((T_(f['name']),'true' if f['child'] else 'false')+tuple(float(x) for x in f['coat'])+tuple(float(x) for x in f['hair'])+(f['style'],f['hat'],'true' if f['glasses'] else 'false','true' if f['beard'] else 'false')))
        o.append('\t\t\t'+' '.join('{ %s },'%', '.join(T_(s) for s in f[k]) for k in ('talk','angry','adult','happy'))+' },')
    o+=['\t};','','\tstatic const TCHAR* const Rough[] = { %s };'%', '.join(T_(s) for s in ROUGH[:5]),'\tstatic const TCHAR* const News[] = { %s };'%', '.join(T_(s) for s in NEWS),
      '\tstatic const TCHAR* const NewsCaught = %s;'%T_(NEWS_CAUGHT),'\tstatic const TCHAR* const NewsEscaped = %s;'%T_(NEWS_ESCAPED),'\tstatic const TCHAR* const NewsGood = %s;'%T_(NEWS_GOOD),'\tstatic const TCHAR* const NewsBad = %s;'%T_(NEWS_BAD),'}','']
    open(OUT+'Source/SmallTownBoss/STBLines.h','w',encoding='utf-8-sig',newline='\r\n').write('\n'.join(o))
def fnv(s):
    h=2166136261
    for ch in s:
        h=((h^ord(ch))*16777619)&0xffffffff
    return h
def save(name,samples):
    w=wave.open(OUT+'Audio/'+name+'.wav','wb'); w.setnchannels(1); w.setsampwidth(2); w.setframerate(22050)
    w.writeframes(struct.pack('<%dh'%len(samples),*[max(-32767,min(32767,int(x*32767))) for x in samples])); w.close()
def convert(src,name,af='anull'):
    raw=subprocess.run(['ffmpeg','-v','error','-i',src,'-af',af,'-ac','1','-ar','22050','-f','s16le','-'],capture_output=True,check=True).stdout
    w=wave.open(OUT+'Audio/'+name+'.wav','wb'); w.setnchannels(1); w.setsampwidth(2); w.setframerate(22050); w.writeframes(raw); w.close()
def voices():
    from piper import PiperVoice, SynthesisConfig
    cache={}
    def model(m):
        if m not in cache: cache[m]=PiperVoice.load('/home/user/gen2/models/%s.onnx'%m)
        return cache[m]
    jobs={}
    idx={f['id']:i for i,f in enumerate(FIG)}
    for i,f in enumerate(FIG):
        for k in ('talk','angry','adult','happy'):
            for s in f[k]:
                if s: jobs[(i,s)]=(f['voice'],k in('angry','adult'))
        for s in ALL:
            if f['id']!='Franzi' or s: jobs[(i,s)]=(f['voice'],s.startswith(('Mir','Meine','Hoppla')))
    for k,v in EXTRA.items():
        for s in v: jobs[(idx[k],s)]=(FIG[idx[k]]['voice'],s.startswith('Mein'))
    for s in ROUGH: jobs[(90,s)]=(PLAYER_VOICE,True)
    for s in PLAYER: jobs[(90,s)]=(PLAYER_VOICE,False)
    for s in NEWS+[NEWS_CAUGHT,NEWS_ESCAPED,NEWS_GOOD,NEWS_BAD]: jobs[(91,s)]=(RADIO_VOICE,False)
    for (who,text),((m,spk,angry,pitch,tempo),is_angry) in jobs.items():
        v=model(m); sid=None
        if spk:
            sid=v.config.speaker_id_map[angry if is_angry else spk]
        cfg=SynthesisConfig(speaker_id=sid,length_scale=tempo*pitch)
        tmp='/home/user/gen2/tmp.wav'
        with wave.open(tmp,'wb') as w: v.synthesize_wav(text,w,syn_config=cfg)
        rate=v.config.sample_rate
        convert(tmp,'v%d_%08x'%(who,fnv(text)),'asetrate=%d,aresample=22050,loudnorm=I=%d:TP=-2'%(int(rate*pitch),-20 if who==91 else -17))
    print(len(jobs),'Sätze')
def effects():
    R=22050; rnd=random.Random(3)
    # Motor: tiefes Brummen, nahtlose Schleife von 2 Sekunden
    low=0; out=[]
    for n in range(R*2):
        t=n/R; low+=0.03*(rnd.uniform(-1,1)-low)
        pulse=0.6+0.4*abs(math.sin(math.pi*22*t))
        out.append((0.35*math.sin(2*math.pi*44*t)+0.2*math.sin(2*math.pi*88*t)+0.1*math.sin(2*math.pi*132*t)+1.2*low)*pulse*0.6)
    save('motor',out)
    out=[]
    for n in range(int(R*0.9)):
        t=n/R; env=min(1,t*40)*min(1,(0.9-t)*20)
        x=sum(math.sin(2*math.pi*f*k*t)/k for f in (311,370) for k in (1,2,3,4,5))
        out.append(x*0.16*env)
    save('hupe',out)
    out=[]; prev=0
    for n in range(int(R*0.7)):
        t=n/R; w=rnd.uniform(-1,1); hp=w-prev; prev=w
        out.append(hp*0.22*min(1,t*30)*math.exp(-t*4))
    save('tuer',out)
if __name__=='__main__':
    os.makedirs(OUT+'Audio',exist_ok=True)
    header(); effects()
    convert('/mnt/project-files/interaktiv/maeh.mp3','goass','loudnorm=I=-18:TP=-2')
    for src in ('29eb65d4-2894-4807-9fe0-352dd21b85c9','43ca5f20-21bd-4e62-ae71-32e3b444a0a0'):
        p='/mnt/project-files/uploads/hearth/'+src
        title=subprocess.run(['ffprobe','-v','error','-show_entries','format_tags=title','-of','csv=p=0',p],capture_output=True,text=True).stdout
        convert(p,'radio_radau' if 'Almlust' in title else 'welle_berg','loudnorm=I=-20:TP=-2')
    voices()
