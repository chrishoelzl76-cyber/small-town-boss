import re
# Small Talk aus dem Konzept (Tab "Dialoge")
NUM={'Resi':4,'Monika':1,'Josef':2,'Sepp':5,'Gruber':8,'Karl':9,'Kevin':10,'Nicole':24,'Mia':11,'Franzi':7}
CUSTOM={
 'Tobi':dict(greet=["Servus!","Hallo, Chauffeur!"],daily=["Ich hab heute einen Einser. Fast.","Mein Pausenbrot war mit Essiggurkerl.","Wir haben eine neue Lehrerin."],gossip=["Der Pfarrer hat beim Bäcker drei Krapfen gegessen.","Der Mario hat sein Auto gegen den Brunnen geschoben."],friend=["Ich will auch einmal Bus fahren.","Meine Schwester nervt, sag es ihr nicht."]),
 'Guest':dict(greet=["Grüß Gott.","Servus, Chef."],daily=["Ich muss zur Arbeit, leider.","Heute Abend gibt es Schnitzel.","Mein Auto ist schon wieder kaputt."],gossip=["Beim Wirt soll gestern wer unter dem Tisch gelegen sein.","Die Gemeinde hat kein Geld, aber einen neuen Springbrunnen.","Der Kranz kauft schon wieder ein Grundstück."],friend=["Ich wohne schon mein ganzes Leben hier.","Eigentlich wollte ich Kapitän werden."]),
 'Thief':dict(greet=["Hm."],daily=["Ich hab zu tun."],gossip=["Ich weiß von nichts."],friend=["Wir sind keine Freunde."]),
}
def concept():
    text=open('/home/user/dialoge.txt').read().split('\n')
    out={}
    for id,n in NUM.items():
        on=False; d=dict(greet=[],daily=[],gossip=[],friend=[])
        for l in text:
            if re.match(r'^\d+\. ',l): on=l.startswith('%d. '%n); continue
            if not on: continue
            for key,pre in (('greet','Begrüßung:'),('daily','Alltag:'),('gossip','Tratsch:'),('friend','Als Freund')):
                if l.startswith(pre): d[key]=[s.strip() for s in l.split(':',1)[1].split(' · ') if s.strip()]
        assert all(d.values()),(id,d)
        out[id]=d
    out.update(CUSTOM)
    return out
TYPE={'Resi':81,'Monika':81,'Josef':80,'Sepp':80,'Gruber':81,'Karl':80,'Kevin':80,'Nicole':81,'Mia':82,'Tobi':82,'Guest':80,'Thief':80,'Franzi':80}
# Gespräche der Gäste untereinander: (Art, derb, Sätze abwechselnd). Art 0 Plausch, 1 Streit, 2 Gaudi
TALKS=[
 (0,0,["Hast du schon gehört? Der Wirt braut jetzt selber.","Um Gottes willen. Und wer soll das trinken?","Na du, wie ich dich kenne."]),
 (0,0,["Wie geht's daheim?","Frag nicht. Die Waschmaschine tanzt durch die Küche.","Dann lass sie, endlich bewegt sich was."]),
 (0,0,["Warst du beim Kirtag?","Ja, aber ich weiß nichts mehr davon.","Dann war es schön."]),
 (0,0,["Der Bus riecht heute komisch.","Das ist die Goaß.","Ich dachte, das bist du."]),
 (0,0,["Glaubst du, der neue Fahrer hat einen Führerschein?","Einen Führerschein schon. Ob er ihm gehört, ist die Frage."]),
 (1,0,["Rutsch ein Stück, du sitzt auf meiner Jacke!","Deine Jacke sitzt unter mir, das ist ein Unterschied!","Gib sie her!","Hol sie dir!"]),
 (1,0,["Fenster zu!","Fenster auf! Ich ersticke!","Dann ersticken Sie leise!"]),
 (1,0,["Du schuldest mir noch zwanzig Euro!","Die habe ich dir in Bier bezahlt!","Das Bier war von mir!"]),
 (1,0,["Der schönste Garten in Bad Radau ist meiner.","Dein Garten? Das ist ein Komposthaufen mit Zaun!","Sag das noch einmal!","Komposthaufen!"]),
 (1,1,["Nimm deinen Ellbogen weg, du Trottel!","Selber Trottel, du sitzt wie ein Sack Erdäpfel!","Halt die Pappn!"]),
 (2,0,["Kennst du den? Geht ein Bürgermeister zur Arbeit.","Und?","Nichts und. Das war schon der Witz.","Hahaha! Der ist gut!"]),
 (2,0,["Schau, der Pfarrer rennt dem Hendl nach!","Hahaha! Er holt es nicht ein!","Lauf, Hochwürden, lauf!"]),
 (2,0,["Alle miteinander! Schifoan!","Schifoan!","Schifoan ist das Leiwandste!"]),
]
KIDTALKS=[
 (2,0,["Wer am längsten die Luft anhält!","Los! Eins, zwei, drei!","Du hast geschummelt!"]),
 (1,0,["Das ist mein Sitz!","Gar nicht wahr!","Doch!","Nein!"]),
 (2,0,["Ich sehe was, was du nicht siehst.","Eine Kuh!","Woher weißt du das? Hihi!"]),
]
SHOUTS=["He, Chauffeur! Geht's ein bisserl schneller?","Hallo! Die Heizung! Mir frieren die Zehen ab!","Fahrer! Mach Musik!","Sind wir bald da?","Zugabe! Noch eine Runde!","Aufpassen, da vorne ist eine Kurve!","Wer hat da hinten Leberkäs gegessen?","Halt! Ich glaub, ich hab den Herd angelassen!","Juhuu!","Hahaha!","Ja sag einmal, was ist denn da los?","Schneller, der Wirt sperrt zu!"]
# Frage an den Fahrer, je Antwort 1/2/3: (du, Reaktion)
QUESTIONS=[
 ("Chauffeur, wie lange dauert das noch?",[("Gleich sind wir da, versprochen.","Na, da bin ich gespannt."),("So lange, wie es dauert.","Frechheit! Aber lustig."),("Steig aus und schieb, dann geht es schneller.","Das merk ich mir!")]),
 ("Darf man im Bus eine Jause essen?",[("Freilich, aber nicht bröseln.","Du bist ein Guter."),("Nur wenn ich die Hälfte krieg.","Hahaha! Abgemacht."),("Das ist ein Bus, kein Wirtshaus!","Ist ja gut, ist ja gut.")]),
 ("Sag einmal, bist du überhaupt ausgeschlafen?",[("Wie ein Murmeltier.","Das beruhigt mich."),("Ich fahr immer mit einem Auge zu.","Jessas, ich steig hinten ein nächstes Mal!"),("Das geht dich nichts an.","Na bumm, gute Laune heute.")]),
 ("Kannst du kurz beim Würstelstand halten?",[("Am Rückweg vielleicht.","Ich nehm dich beim Wort."),("Nur wenn du mir eine Käsekrainer zahlst.","Du bist ja ein Halsabschneider! Hahaha!"),("Nein. Sitzen bleiben.","Du verstehst gar keinen Spaß.")]),
 ("Ist das nicht der Bus von deinem Opa?",[("Ja, und er läuft noch.","Dein Opa wäre stolz."),("Er läuft nicht, er hinkt.","Hahaha! Wie dein Opa."),("Schau aus dem Fenster und sei still.","So was von unhöflich!")]),
]
NODEAL=["Ach, dafür kennen wir uns noch zu wenig.","Frag mich das ein anderes Mal."]
PLAYER_TALK=["Servus, wie geht's?","Was gibt's Neues?","Erzähl mir was von dir."]
BACK=["Rutsch ein Stück!","Au! Wer war das?","He, das war ein Papierflieger!","Hahaha! Getroffen!"]
