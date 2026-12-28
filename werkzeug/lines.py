# Eine Quelle für alle gesprochenen Sätze: erzeugt STBLines.h und die Sprachdateien
# Name, Kind, Jacke, Haar, Frisur, Hut, Brille, Bart, Stimme(modell, sprecher, angry, tonhoehe, tempo)
K='de_DE-kerstin-medium'; T='de_DE-thorsten-medium'; E='de_DE-thorsten_emotional-medium'
def F(id,name,child,coat,hair,style,hat,glasses,beard,voice,talk,angry,adult,happy):
    return dict(id=id,name=name,child=child,coat=coat,hair=hair,style=style,hat=hat,glasses=glasses,beard=beard,voice=voice,talk=talk,angry=angry,adult=adult,happy=happy)
FIG=[
F('Resi','Oma Resi',0,(.25,.05,.2),(.6,.6,.62),2,1,1,0,(K,None,None,0.90,1.15),
 ["Fahr nicht so wild, ich hab ein Ei in der Tasche.","Stimmt so, behalt den Knopf.","Früher hat das drei Schilling gekostet.","Ein kleines Achterl, für den Kreislauf."],
 ["Schäm dich.","Das sag ich beim Kartenspielen.","So redet man nicht mit alten Leuten."],["Kruzifix noch einmal.","Der soll sich brausen gehen."],["Ganz der Opa.","Das hast du schön gemacht."]),
F('Monika','Mama Monika',0,(.05,.2,.25),(.16,.06,.02),1,0,0,0,(K,None,None,0.98,1.0),
 ["Fahr bitte langsam.","Bei mir zahlst du aber nicht drauf, oder?","Sauber ist es hier, fast.","Hast du was gegessen?"],
 ["Nicht in diesem Ton.","Ich bin nicht böse, ich bin enttäuscht.","Wie redest du mit den Leuten?"],["So ein Schmarrn, verdammter.","Heute brauch ich einen Schnaps."],["Ich bin stolz auf dich.","Das erzähl ich in der Praxis."]),
F('Josef','Papa Josef',0,(.06,.07,.09),(.08,.05,.03),0,0,0,1,(E,'neutral','angry',0.92,1.05),
 ["Fahr du, ich schau nur.","Da klappert was, hörst du das nicht?","Für das Geld krieg ich im Nachbarort zwei.","Passt schon."],
 ["So nicht.","Ich hab es dir gesagt.","Das diskutieren wir daheim."],["Himmelherrgott nochmal.","Die in der Firma sind lauter Trotteln."],["Nicht schlecht.","Das hat Hand und Fuß."]),
F('Sepp','Bauer Sepp',0,(.08,.2,.04),(.3,.25,.18),0,2,0,1,(T,None,None,0.88,1.08),
 ["Die Goaß fährt gratis.","Lass das Fenster zu, die Goaß zieht's.","Eier gegen Fahrt, ist das ein Angebot?","Früher war des besser."],
 ["Deinetwegen ist mir die Milch sauer.","Ich rede nicht mehr mit dir, bis morgen.","Die Goaß mag dich auch nicht."],["Saublöde Goaß.","Der Kranz ist ein Hund."],["Passt wie die Faust aufs Aug, im Guten.","Du bist kein Städtischer."]),
F('Gruber','Frau Gruber',0,(.45,.3,.35),(.35,.35,.38),2,0,1,0,(K,None,None,1.04,0.95),
 ["Ist dieser Sitz sauber?","Fenster zu. Nein, auf.","Ich zähle das Wechselgeld nach.","Ich warte nicht gern."],
 ["Unerhört.","Das hat Folgen.","Ich kenne jemanden bei der Gemeinde."],["Herrschaftszeiten, verdammt.","So eine Sauerei."],["Na gut. Ausnahmsweise war es ordentlich.","Vielleicht komme ich wieder."]),
F('Karl','Postler Karl',0,(.45,.35,.02),(.1,.1,.1),4,3,1,0,(T,None,None,1.03,1.05),
 ["Laut Aushang wäre die Abfahrt jetzt.","Ich habe das Geld passend.","Diese Kurve nahm man früher anders.","Darf ich den Beleg haben?"],
 ["Das widerspricht dem Fahrplan.","Ich reiche eine schriftliche Beschwerde ein.","Unordnung!"],["Verdammte Zustellbasis.","Kreuzteufel, falsch abgelegt."],["Auf die Minute.","Vorbildlich."]),
F('Kevin','Student Kevin',0,(.02,.3,.35),(.45,.25,.05),0,0,0,0,(T,None,None,1.14,0.95),
 ["Studententarif, ja? Bitte.","Hast du WLAN?","Ich geb dir fünf Sterne statt Trinkgeld.","Ich steig eine Station früher aus, wegen dem Preis."],
 ["Nicht cool.","Ich schreib eine Bewertung, mit Bildern.","Okay, Boss, wörtlich."],["Alter, what the fuck.","Scheiß Akku."],["Ehrenmensch.","Das ist wild gut."]),
F('Nicole','Friseurin Nicole',0,(.6,.05,.3),(.7,.5,.1),1,0,0,0,(K,None,None,1.08,0.92),
 ["Fahr mich schnell, der Kindergarten sperrt zu.","Darf der Kleine mitfahren?","Deine Vorhänge, da müssen wir reden.","Stimmt so, kauf dir eine Bürste."],
 ["So redet man nicht mit wem, der Scheren hat.","Unmöglich.","Selber schneiden kannst du."],["Scheiß Strom, der Föhn ist tot.","Leckt mich alle, ich hab Pause."],["Du siehst aus wie ein Chef.","Herzerl."]),
F('Mia','Mia',1,(.6,.1,.2),(.5,.22,.03),3,0,1,0,(K,None,None,1.32,0.95),
 ["Sind wir bald da?","Ich sitz ganz vorne.","Hup einmal!","Mein Taschengeld sind 2 Euro, reicht das?"],
 ["Das sag ich meiner Mama.","Du bist gemein.","Das ist unfair!"],["",""],["Du bist voll okay.","Bester Bus!"]),
F('Tobi','Schulbub Tobi',1,(.05,.15,.6),(.12,.05,.02),0,0,0,0,(K,None,None,1.22,0.9),
 ["Ich hab die Hausübung im Bus gemacht.","Darf ich lenken?","Mein Jausenbrot ist weg. Ah, da.","Wie schnell kann der Bus?"],
 ["Selber!","Bäääh!","Das sag ich meiner Lehrerin."],["",""],["Cool!","Bester Fahrer!"]),
F('Guest','Fahrgast',0,(.2,.2,.2),(.05,.03,.02),0,0,0,0,(E,'neutral','angry',1.02,1.0),
 ["Schönes Wetter heute.","Halten Sie beim Wirtshaus?","Der Bus war auch schon einmal pünktlicher.","Ich steig eh bald aus."],
 ["Selber Trottel!","Das meld ich der Gemeinde!","Dein Opa war höflicher!"],["Für das Geld auch noch frech, verdammt?","So ein Sauhaufen."],["Danke fürs Fahren.","Passt."]),
F('Thief','Ein Fremder',0,(.03,.03,.03),(.02,.02,.02),0,0,0,0,(E,'whisper','whisper',0.96,1.0),
 ["Ich bin nur auf der Durchreise.","Schaun Sie auf die Straße.","Volle Taschen hier, äh, voller Bus.","Ich kenn hier niemanden."],
 ["Vorsicht.","Das merk ich mir.","Schau woanders hin."],["Schleich dich.","Halt den Mund, Chauffeur."],["Danke.","Hm."]),
F('Franzi','Sänger Franzi',0,(.5,.02,.4),(.3,.12,.02),1,0,0,1,(E,'drunk','drunk',1.0,1.0),
 ["Zahlen? Ich zahle in Kunst.","Fahr mich dorthin, wo man mich noch nicht kennt.","Das Schnitzel verdient eine Strophe.","Mach das Radio lauter, nein, aus, ich sing."],
 ["Ein Künstler lässt sich nicht rauswerfen, er geht ab.","Das wird ein Spottlied.","Banausen."],["Scheiß auf die Tonart.","Sakrament, die Saite."],["Du kommst in mein nächstes Lied.","Fünf Sterne und ein Jodler."]),
]
# Weitere Sätze je Stimme (Figur-Kennung)
EXTRA={
 'Sepp':["Passt wie die Faust aufs Aug, im Guten."],
 'Mia':["Ja, ich darf ganz vorne sitzen!","Nein, bitte nicht!","Hihi, nochmal!"],
 'Tobi':["Ja, ich darf ganz vorne sitzen!","Nein, bitte nicht!","Ja, ja, schon gut."],
 'Franzi':["Trara, da bin ich!","Ein Lied geht noch.","Hä? Samma da?","Schnarch."],
 'Nicole':["Mein Kleiner! Kannst du nicht bremsen wie ein Mensch?","Danke, so steht er gut."],
 'Gruber':["Mein Koffer! Passen Sie doch auf!","Na endlich. Danke."],
}
# Sätze, die jeder Fahrgast sagen kann
ALL=["Mir reicht's, ich steig aus! Mach die Tür auf!","Meine Geldbörse ist weg! Der mit der schwarzen Haube war's!","Hoppla! Pass doch auf!","Hust! Im Bus ist Rauchverbot!","Ja, ja, schon gut.","Ha! Der war gut."]
# Sätze der eigenen Figur
PLAYER_VOICE=(E,'neutral','angry',1.0,0.95)
ROUGH=["Setz di nieder, du Dillo!","Du Vollkoffer!","Schleich di, du Gfrast!","Halt die Pappn, du Wappler!","Geh scheißen!","Halt die Pappn oder geh zu Fuß!"]
PLAYER=["Ruhe auf den billigen Plätzen!","Na servas, so ein Benehmen!","Jetzt reicht's aber!","Du du du!","Nein, nicht vor den Kindern.","Liebe Fahrgäste, bitte Ruhe bewahren. Wir sind gleich da.","Wir sind gleich da.","Ab in die erste Reihe!","Das sag ich deinen Eltern!","Aber gern, für Sie immer.","Beschwerden bitte in den Auspuff sprechen.","Wem's nicht passt, der geht zu Fuß."]
RADIO_VOICE=(T,None,None,1.0,0.95)
NEWS=["Radio Radau. Am Hauptplatz wird wieder gegraben, niemand weiß warum.",
 "Radio Radau. Beim Wirtshaus gibt es heute Sonntagsbraten, auch wenn nicht Sonntag ist.",
 "Radio Radau. Der Wetterbericht: Draußen ist Wetter.",
 "Radio Radau. Die Gemeinde überlegt, Linien zu streichen. Der Busfahrer schweigt."]
NEWS_CAUGHT="Radio Radau. Im Linienbus wurde ein Dieb erwischt. Der Fahrer will keinen Orden."
NEWS_ESCAPED="Radio Radau. Ein Dieb ist aus dem Linienbus entkommen. Halten Sie Ihre Börsen fest."
NEWS_GOOD="Radio Radau. Die Leute sagen, der neue Busfahrer ist gar nicht so übel."
NEWS_BAD="Radio Radau. Bei der Gemeinde stapeln sich die Beschwerden über einen gewissen Bus."
