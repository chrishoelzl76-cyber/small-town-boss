import re,csv,sys
exec(open('count.py').read().split('tot=')[0])
from build import fnv
# Wort für Wort: Aussprachehilfe nur für die Aufnahme, die Untertitel bleiben
W={'nicht':'ned','nichts':'nix','ist':'is','ich':'i','das':'des','ein':'a','eine':'a','einen':'an','einem':'an','einer':'ana','auch':'a','noch':'no','nur':'nur','du':'du','dir':'dir','dich':'di','mir':'mir','mich':'mi','wir':'mir','und':'und','habe':'hob','hab':'hob','habt':'hobts','haben':'hom','hat':'hot','war':'woa','waren':'woan','bin':'bin','sind':'san','seid':'seids','mal':'amoi','einmal':'amoi','nochmal':'nomoi','schon':'scho','jetzt':'jetzt','heute':'heit','Heute':'Heit','etwas':'wos','was':'wos','kann':'kau','kannst':'kaunnst','gehen':'gehn','stehen':'stehn','sehen':'sehgn','auf':'auf','aus':'aus','zu':'zu','keine':'ka','kein':'ka','keinen':'kan','gar':'goa','da':'do','dann':'daun','wenn':'waunn','wann':'waunn','wie':'wia','mit':'mit','bei':'bei','beim':'beim','weg':'weg','immer':'oiwei','alle':'olle','alles':'ois','alt':'oid','alte':'oide','alten':'oidn','kalt':'koit','bald':'boid','halt':'hoit','Geld':'Göd','viel':'vü','will':'wü','weil':'weil','zahlen':'zoin','Zahlen':'Zoin','zahle':'zoi','mal?':'amoi?','gewesen':'gwesen','gesagt':'gsogt','gehört':'ghört','gehabt':'ghobt','gemacht':'gmocht','gemein':'gmein','geschaut':'gschaut','machen':'mochn','mach':'moch','macht':'mocht','sag':'sog','sagen':'sogn','sagt':'sogt','frag':'frog','fragen':'frogn','Frag':'Frog','fahren':'foan','fahr':'foa','Fahr':'Foa','fährt':'foat','Fahrer':'Foahrer','Nein':'Na','nein':'na','Frau':'Frau','Haus':'Haus','klein':'kla','kleines':'klans','Kleines':'Klans','zwei':'zwa','daheim':'daham','Daheim':'Daham','Ja':'Jo','ja':'jo','bisserl':'bissl','ein bisserl':'a bissl','Kinder':'Kinda','aber':'oba','Aber':'Oba','oder':'oda','Oder':'Oda','wieder':'wieda','unter':'unta','über':'üba','Über':'Üba','selber':'söba','Selber':'Söba','schnell':'schnöö','Stell':'Stöö','Wirt':'Wirt'}
def dia(s):
    def f(m):
        w=m.group(0)
        if w in W: return W[w]
        lw=w[0].lower()+w[1:]
        if w[0].isupper() and lw in W:
            r=W[lw]; return r[0].upper()+r[1:]
        return w
    return re.sub(r'[A-Za-zÄÖÜäöüß]+',f,s)
rows=[('v%d_%08x'%(v,fnv(s)),v,s if v==91 else dia(s)) for v,s in sorted(J)]
with open('st/Stimmen/saetze.csv','w',encoding='utf-8-sig',newline='') as f:
    w=csv.writer(f,delimiter=';',lineterminator='\r\n'); w.writerow(['datei','rolle','text']); w.writerows(rows)
import os
miss=[r for r in rows if not os.path.exists('/mnt/project-files/smalltownboss/SmallTownBoss/Audio/%s.wav'%r[0])]
print(len(rows),sum(len(r[2]) for r in rows),len(miss))
import random; random.seed(2)
for r in random.sample(rows,14): print(r[2])
