#pragma once
#include "CoreMinimal.h"

// Alle Leute und ihre Sätze (aus dem Konzept, Tab "Dialoge"). Zu jedem Satz liegt eine Sprachdatei im Ordner Audio.
namespace STBLines
{
	struct FFigure
	{
		const TCHAR* Name;
		bool bChild;
		FLinearColor Coat;
		FLinearColor Hair;
		int32 HairStyle; // 0 kurz, 1 lang, 2 Knoten, 3 Zöpfe, 4 Glatze
		int32 Hat;       // 0 keiner, 1 Kopftuch, 2 Bauernhut, 3 Dienstkappe
		bool bGlasses;
		bool bBeard;
		const TCHAR* Talk[4];
		const TCHAR* Angry[3];
		const TCHAR* Adult[2]; // derb, nur ohne Kinder
		const TCHAR* Happy[2];
	};

	enum { Resi, Monika, Josef, Sepp, Gruber, Karl, Kevin, Nicole, Mia, Tobi, Guest, Thief, Franzi, Hanni, Leni, Toni, Kranz, Moser, Benedikt, FigureCount };
	constexpr int32 PlayerVoice = 90;
	constexpr int32 RadioVoice = 91;

	static const FFigure Figures[] =
	{
		{ TEXT("Oma Resi"), false, FLinearColor(0.25f, 0.05f, 0.2f), FLinearColor(0.6f, 0.6f, 0.62f), 2, 1, true, false,
			{ TEXT("Fahr nicht so wild, ich hab ein Ei in der Tasche."), TEXT("Stimmt so, behalt den Knopf."), TEXT("Früher hat das drei Schilling gekostet."), TEXT("Ein kleines Achterl, für den Kreislauf.") }, { TEXT("Schäm dich."), TEXT("Das sag ich beim Kartenspielen."), TEXT("So redet man nicht mit alten Leuten.") }, { TEXT("Kruzifix noch einmal."), TEXT("Der soll sich brausen gehen.") }, { TEXT("Ganz der Opa."), TEXT("Das hast du schön gemacht.") }, },
		{ TEXT("Mama Monika"), false, FLinearColor(0.05f, 0.2f, 0.25f), FLinearColor(0.16f, 0.06f, 0.02f), 1, 0, false, false,
			{ TEXT("Fahr bitte langsam."), TEXT("Bei mir zahlst du aber nicht drauf, oder?"), TEXT("Sauber ist es hier, fast."), TEXT("Hast du was gegessen?") }, { TEXT("Nicht in diesem Ton."), TEXT("Ich bin nicht böse, ich bin enttäuscht."), TEXT("Wie redest du mit den Leuten?") }, { TEXT("So ein Schmarrn, verdammter."), TEXT("Heute brauch ich einen Schnaps.") }, { TEXT("Ich bin stolz auf dich."), TEXT("Das erzähl ich in der Praxis.") }, },
		{ TEXT("Papa Josef"), false, FLinearColor(0.06f, 0.07f, 0.09f), FLinearColor(0.08f, 0.05f, 0.03f), 0, 0, false, true,
			{ TEXT("Fahr du, ich schau nur."), TEXT("Da klappert was, hörst du das nicht?"), TEXT("Für das Geld krieg ich im Nachbarort zwei."), TEXT("Passt schon.") }, { TEXT("So nicht."), TEXT("Ich hab es dir gesagt."), TEXT("Das diskutieren wir daheim.") }, { TEXT("Himmelherrgott nochmal."), TEXT("Die in der Firma sind lauter Trotteln.") }, { TEXT("Nicht schlecht."), TEXT("Das hat Hand und Fuß.") }, },
		{ TEXT("Bauer Sepp"), false, FLinearColor(0.08f, 0.2f, 0.04f), FLinearColor(0.3f, 0.25f, 0.18f), 0, 2, false, true,
			{ TEXT("Die Goaß fährt gratis."), TEXT("Lass das Fenster zu, die Goaß zieht's."), TEXT("Eier gegen Fahrt, ist das ein Angebot?"), TEXT("Früher war des besser.") }, { TEXT("Deinetwegen ist mir die Milch sauer."), TEXT("Ich rede nicht mehr mit dir, bis morgen."), TEXT("Die Goaß mag dich auch nicht.") }, { TEXT("Saublöde Goaß."), TEXT("Der Kranz ist ein Hund.") }, { TEXT("Passt wie die Faust aufs Aug, im Guten."), TEXT("Du bist kein Städtischer.") }, },
		{ TEXT("Frau Gruber"), false, FLinearColor(0.45f, 0.3f, 0.35f), FLinearColor(0.35f, 0.35f, 0.38f), 2, 0, true, false,
			{ TEXT("Ist dieser Sitz sauber?"), TEXT("Fenster zu. Nein, auf."), TEXT("Ich zähle das Wechselgeld nach."), TEXT("Ich warte nicht gern.") }, { TEXT("Unerhört."), TEXT("Das hat Folgen."), TEXT("Ich kenne jemanden bei der Gemeinde.") }, { TEXT("Herrschaftszeiten, verdammt."), TEXT("So eine Sauerei.") }, { TEXT("Na gut. Ausnahmsweise war es ordentlich."), TEXT("Vielleicht komme ich wieder.") }, },
		{ TEXT("Postler Karl"), false, FLinearColor(0.45f, 0.35f, 0.02f), FLinearColor(0.1f, 0.1f, 0.1f), 4, 3, true, false,
			{ TEXT("Laut Aushang wäre die Abfahrt jetzt."), TEXT("Ich habe das Geld passend."), TEXT("Diese Kurve nahm man früher anders."), TEXT("Darf ich den Beleg haben?") }, { TEXT("Das widerspricht dem Fahrplan."), TEXT("Ich reiche eine schriftliche Beschwerde ein."), TEXT("Unordnung!") }, { TEXT("Verdammte Zustellbasis."), TEXT("Kreuzteufel, falsch abgelegt.") }, { TEXT("Auf die Minute."), TEXT("Vorbildlich.") }, },
		{ TEXT("Student Kevin"), false, FLinearColor(0.02f, 0.3f, 0.35f), FLinearColor(0.45f, 0.25f, 0.05f), 0, 0, false, false,
			{ TEXT("Studententarif, ja? Bitte."), TEXT("Hast du WLAN?"), TEXT("Ich geb dir fünf Sterne statt Trinkgeld."), TEXT("Ich steig eine Station früher aus, wegen dem Preis.") }, { TEXT("Nicht cool."), TEXT("Ich schreib eine Bewertung, mit Bildern."), TEXT("Okay, Boss, wörtlich.") }, { TEXT("Alter, what the fuck."), TEXT("Scheiß Akku.") }, { TEXT("Ehrenmensch."), TEXT("Das ist wild gut.") }, },
		{ TEXT("Friseurin Nicole"), false, FLinearColor(0.6f, 0.05f, 0.3f), FLinearColor(0.7f, 0.5f, 0.1f), 1, 0, false, false,
			{ TEXT("Fahr mich schnell, der Kindergarten sperrt zu."), TEXT("Darf der Kleine mitfahren?"), TEXT("Deine Vorhänge, da müssen wir reden."), TEXT("Stimmt so, kauf dir eine Bürste.") }, { TEXT("So redet man nicht mit wem, der Scheren hat."), TEXT("Unmöglich."), TEXT("Selber schneiden kannst du.") }, { TEXT("Scheiß Strom, der Föhn ist tot."), TEXT("Leckt mich alle, ich hab Pause.") }, { TEXT("Du siehst aus wie ein Chef."), TEXT("Herzerl.") }, },
		{ TEXT("Mia"), true, FLinearColor(0.6f, 0.1f, 0.2f), FLinearColor(0.5f, 0.22f, 0.03f), 3, 0, true, false,
			{ TEXT("Sind wir bald da?"), TEXT("Ich sitz ganz vorne."), TEXT("Hup einmal!"), TEXT("Mein Taschengeld sind 2 Euro, reicht das?") }, { TEXT("Das sag ich meiner Mama."), TEXT("Du bist gemein."), TEXT("Das ist unfair!") }, { TEXT(""), TEXT("") }, { TEXT("Du bist voll okay."), TEXT("Bester Bus!") }, },
		{ TEXT("Schulbub Tobi"), true, FLinearColor(0.05f, 0.15f, 0.6f), FLinearColor(0.12f, 0.05f, 0.02f), 0, 0, false, false,
			{ TEXT("Ich hab die Hausübung im Bus gemacht."), TEXT("Darf ich lenken?"), TEXT("Mein Jausenbrot ist weg. Ah, da."), TEXT("Wie schnell kann der Bus?") }, { TEXT("Selber!"), TEXT("Bäääh!"), TEXT("Das sag ich meiner Lehrerin.") }, { TEXT(""), TEXT("") }, { TEXT("Cool!"), TEXT("Bester Fahrer!") }, },
		{ TEXT("Fahrgast"), false, FLinearColor(0.2f, 0.2f, 0.2f), FLinearColor(0.05f, 0.03f, 0.02f), 0, 0, false, false,
			{ TEXT("Schönes Wetter heute."), TEXT("Halten Sie beim Wirtshaus?"), TEXT("Der Bus war auch schon einmal pünktlicher."), TEXT("Ich steig eh bald aus.") }, { TEXT("Selber Trottel!"), TEXT("Das meld ich der Gemeinde!"), TEXT("Dein Opa war höflicher!") }, { TEXT("Für das Geld auch noch frech, verdammt?"), TEXT("So ein Sauhaufen.") }, { TEXT("Danke fürs Fahren."), TEXT("Passt.") }, },
		{ TEXT("Ein Fremder"), false, FLinearColor(0.03f, 0.03f, 0.03f), FLinearColor(0.02f, 0.02f, 0.02f), 0, 0, false, false,
			{ TEXT("Ich bin nur auf der Durchreise."), TEXT("Schaun Sie auf die Straße."), TEXT("Volle Taschen hier, äh, voller Bus."), TEXT("Ich kenn hier niemanden.") }, { TEXT("Vorsicht."), TEXT("Das merk ich mir."), TEXT("Schau woanders hin.") }, { TEXT("Schleich dich."), TEXT("Halt den Mund, Chauffeur.") }, { TEXT("Danke."), TEXT("Hm.") }, },
		{ TEXT("Sänger Franzi"), false, FLinearColor(0.5f, 0.02f, 0.4f), FLinearColor(0.3f, 0.12f, 0.02f), 1, 0, false, true,
			{ TEXT("Zahlen? Ich zahle in Kunst."), TEXT("Fahr mich dorthin, wo man mich noch nicht kennt."), TEXT("Das Schnitzel verdient eine Strophe."), TEXT("Mach das Radio lauter, nein, aus, ich sing.") }, { TEXT("Ein Künstler lässt sich nicht rauswerfen, er geht ab."), TEXT("Das wird ein Spottlied."), TEXT("Banausen.") }, { TEXT("Scheiß auf die Tonart."), TEXT("Sakrament, die Saite.") }, { TEXT("Du kommst in mein nächstes Lied."), TEXT("Fünf Sterne und ein Jodler.") }, },
		{ TEXT("Wirtin Hanni"), false, FLinearColor(0.35f, 0.02f, 0.04f), FLinearColor(0.12f, 0.05f, 0.02f), 2, 0, false, false,
			{ TEXT("Setz di her, du schaust schlecht aus."), TEXT("Von mir hast du das nicht."), TEXT("Fahr zu, die Knödel warten nicht."), TEXT("Beim Wirtshaus lässt du mich raus, gell?") }, { TEXT("Bei mir wärst du jetzt vor der Tür."), TEXT("So redet man nur nach dem fünften Bier."), TEXT("Du kriegst Lokalverbot.") }, { TEXT("Kruzitürken, so ein Saustall."), TEXT("Geh, leck mich am Ärmel.") }, { TEXT("Komm vorbei, das erste Seidel geht aufs Haus."), TEXT("So fahrt ein Guter.") }, },
		{ TEXT("Bäckerin Leni"), false, FLinearColor(0.75f, 0.7f, 0.6f), FLinearColor(0.55f, 0.3f, 0.07f), 1, 1, false, false,
			{ TEXT("Die Semmeln warten nicht."), TEXT("Du bist heute Stadtgespräch."), TEXT("Riechst du das? Frisches Brot."), TEXT("Fahr ruhig, ich hab Krapfen im Korb.") }, { TEXT("Dafür bin ich nicht um drei aufgestanden."), TEXT("Dir verkauf ich die von gestern."), TEXT("Unfreundlich wie ein Sauerteig.") }, { TEXT("Verflixt und zugenäht, die Krapfen."), TEXT("So ein Dreck, ehrlich.") }, { TEXT("Morgen liegt ein Kipferl für dich da."), TEXT("Du bist ein Schatz mit Lenkrad.") }, },
		{ TEXT("Mechaniker Toni"), false, FLinearColor(0.03f, 0.08f, 0.3f), FLinearColor(0.05f, 0.03f, 0.02f), 0, 3, false, true,
			{ TEXT("Das klingt teuer."), TEXT("Bring ihn her, ich hör mir das an."), TEXT("Deine Kupplung schleift ein bisschen."), TEXT("Schalt nicht so grob, bitte.") }, { TEXT("So behandelt man keinen Motor und keinen Menschen."), TEXT("Dann reparier dein Zeug selber."), TEXT("Dir verlang ich jetzt den Sonntagstarif.") }, { TEXT("Sakra, wie ein Franzose ohne Zündkerze."), TEXT("Himmel, so ein Pfusch.") }, { TEXT("Sauber gefahren. Das hört man."), TEXT("Komm in die Werkstatt, Ölwechsel geht auf mich.") }, },
		{ TEXT("Rudi Kranz"), false, FLinearColor(0.015f, 0.015f, 0.03f), FLinearColor(0.02f, 0.02f, 0.02f), 0, 0, false, false,
			{ TEXT("Jeder hat einen Preis."), TEXT("Denk drüber nach, solange das Angebot steht."), TEXT("Netter Bus. Ich hätte Platz für ihn."), TEXT("Normalerweise fahre ich nicht öffentlich.") }, { TEXT("Das wird dir noch leidtun."), TEXT("Ich kenne deine Bank sehr gut."), TEXT("Frech sein kann man sich nur mit Geld.") }, { TEXT("Verdammte Dorfkutsche."), TEXT("So ein Bettelhaufen.") }, { TEXT("Nicht übel. Du könntest für mich fahren."), TEXT("Ein Geschäft mit Zukunft, fast.") }, },
		{ TEXT("Bürgermeisterin Moser"), false, FLinearColor(0.4f, 0.02f, 0.1f), FLinearColor(0.3f, 0.1f, 0.03f), 1, 0, true, false,
			{ TEXT("Ich fahre heute volksnah."), TEXT("Wir prüfen das selbstverständlich."), TEXT("Winken Sie, die Leute schauen."), TEXT("Ist zufällig die Zeitung im Bus?") }, { TEXT("Das hat ein Nachspiel im Gemeinderat."), TEXT("So spricht man nicht mit dem Amt."), TEXT("Ich bin enttäuscht, und zwar öffentlich.") }, { TEXT("Himmelarsch, diese Schlaglöcher."), TEXT("Zum Teufel mit der Sitzung.") }, { TEXT("Vorbildlich. Das erwähne ich bei der Eröffnung."), TEXT("Bürger wie Sie braucht Bad Radau.") }, },
		{ TEXT("Pfarrer Benedikt"), false, FLinearColor(0.01f, 0.01f, 0.012f), FLinearColor(0.3f, 0.25f, 0.2f), 4, 0, true, false,
			{ TEXT("Der Herr fährt mit."), TEXT("Halten wir zufällig beim Wirtshaus?"), TEXT("Ein guter Fahrer ist ein Segen."), TEXT("Erzählen Sie nur, ich habe Zeit.") }, { TEXT("Das beichten Sie mir aber."), TEXT("Ich bete für Ihre Manieren."), TEXT("Selbst meine Geduld hat ein Ende.") }, { TEXT("Sakra, Verzeihung, nach oben."), TEXT("Himmel, Kreuz und Weihrauchfass.") }, { TEXT("Sie bekommen eine Kerze von mir."), TEXT("Gott vergelts, und ich auch.") }, },
	};

	static const TCHAR* const Rough[] = { TEXT("Setz di nieder, du Dillo!"), TEXT("Du Vollkoffer!"), TEXT("Schleich di, du Gfrast!"), TEXT("Halt die Pappn, du Wappler!"), TEXT("Geh scheißen!") };
	static const TCHAR* const News[] = { TEXT("Radio Radau. Am Hauptplatz wird wieder gegraben, niemand weiß warum."), TEXT("Radio Radau. Beim Wirtshaus gibt es heute Sonntagsbraten, auch wenn nicht Sonntag ist."), TEXT("Radio Radau. Der Wetterbericht: Draußen ist Wetter."), TEXT("Radio Radau. Die Gemeinde überlegt, Linien zu streichen. Der Busfahrer schweigt.") };
	static const TCHAR* const NewsCaught = TEXT("Radio Radau. Im Linienbus wurde ein Dieb erwischt. Der Fahrer will keinen Orden.");
	static const TCHAR* const NewsEscaped = TEXT("Radio Radau. Ein Dieb ist aus dem Linienbus entkommen. Halten Sie Ihre Börsen fest.");
	static const TCHAR* const NewsGood = TEXT("Radio Radau. Die Leute sagen, der neue Busfahrer ist gar nicht so übel.");
	static const TCHAR* const NewsBad = TEXT("Radio Radau. Bei der Gemeinde stapeln sich die Beschwerden über einen gewissen Bus.");
	// Small Talk je Figur, Reihenfolge wie oben
	struct FList { const TCHAR* const* Lines; int32 Num; };
	static const TCHAR* const Greet_Resi[] = { TEXT("Ja wer ist denn da?"), TEXT("Bist du gewachsen?"), TEXT("Komm rein, es zieht."), TEXT("Ich hab grad an dich gedacht.") };
	static const TCHAR* const Greet_Monika[] = { TEXT("Da bist du ja."), TEXT("Schuhe aus, ich hab gerade gewischt."), TEXT("Guten Morgen, mein Chef."), TEXT("Du schaust müde aus."), TEXT("Schön, dass du anrufst, auch wenn ich die Erste war.") };
	static const TCHAR* const Greet_Josef[] = { TEXT("Servus."), TEXT("Na."), TEXT("Auch schon auf?"), TEXT("Was ist kaputt?"), TEXT("Du bist früh dran, ist was passiert?") };
	static const TCHAR* const Greet_Sepp[] = { TEXT("Morgen."), TEXT("Du schon wieder."), TEXT("Pass auf, da liegt was."), TEXT("Riechst du das? Das ist Arbeit.") };
	static const TCHAR* const Greet_Gruber[] = { TEXT("Na endlich."), TEXT("Ich warte nicht gern."), TEXT("Sie sind also das."), TEXT("Grüß Gott, falls man das hier noch sagt.") };
	static const TCHAR* const Greet_Karl[] = { TEXT("Guten Tag, es ist 8 Uhr 03."), TEXT("Ah, die Kundschaft."), TEXT("Ich habe Sie erwartet, statistisch."), TEXT("Schönes Wetter, laut Aufzeichnung wie vor zwölf Jahren.") };
	static const TCHAR* const Greet_Kevin[] = { TEXT("Yo."), TEXT("Bin ich zu spät oder ihr zu früh?"), TEXT("Hast du WLAN?"), TEXT("Ich brauch nur kurz eine Steckdose.") };
	static const TCHAR* const Greet_Nicole[] = { TEXT("Oje, deine Haare."), TEXT("Schatzi, endlich."), TEXT("Termin? Nein? Egal, sitz."), TEXT("Du strahlst, was ist passiert?") };
	static const TCHAR* const Greet_Mia[] = { TEXT("Hallooo!"), TEXT("Du schon wieder."), TEXT("Rate, was ich in der Tasche hab."), TEXT("Bist du der Chef? Du schaust nicht so aus.") };
	static const TCHAR* const Greet_Tobi[] = { TEXT("Servus!"), TEXT("Hallo, Chauffeur!") };
	static const TCHAR* const Greet_Guest[] = { TEXT("Grüß Gott."), TEXT("Servus, Chef.") };
	static const TCHAR* const Greet_Thief[] = { TEXT("Hm.") };
	static const TCHAR* const Greet_Franzi[] = { TEXT("Trara, da bin ich!"), TEXT("Guten Morgen, ist es schon Nachmittag?"), TEXT("Chef meines Herzens!"), TEXT("Hast du mich vermisst? Sag ja.") };
	static const TCHAR* const Greet_Hanni[] = { TEXT("Grüß dich, Burschi."), TEXT("Na, ausgeschlafen?"), TEXT("Du warst lang nicht am Stammtisch."), TEXT("Hunger? Du schaust nach Hunger aus.") };
	static const TCHAR* const Greet_Leni[] = { TEXT("Guten Morgen, Sonnenschein!"), TEXT("Schon wach? Ich seit Stunden."), TEXT("Ein Kipferl auf die Hand?"), TEXT("Na, du Langschläfer.") };
	static const TCHAR* const Greet_Toni[] = { TEXT("Servus."), TEXT("Wart, ich hör erst den Motor."), TEXT("Na, läuft er?"), TEXT("Grüß dich, hab schmierige Finger.") };
	static const TCHAR* const Greet_Kranz[] = { TEXT("Ah, der Erbe."), TEXT("Na, noch nicht pleite?"), TEXT("Schönen Tag, Herr Unternehmer."), TEXT("Ich nehme an, hier gibt es keine erste Klasse.") };
	static const TCHAR* const Greet_Moser[] = { TEXT("Grüß Gott, liebe Bürger."), TEXT("Ah, unser junger Unternehmer."), TEXT("Schön, Sie zu sehen. Gibt es Fotos?"), TEXT("Ich habe genau vier Minuten.") };
	static const TCHAR* const Greet_Benedikt[] = { TEXT("Grüß Gott, mein Kind."), TEXT("Ah, ein bekanntes Gesicht. Nicht aus der Messe."), TEXT("Schönen Tag. Riecht es hier nach Jause?"), TEXT("Friede sei mit diesem Bus.") };
	static const FList Greet[] = { { Greet_Resi, 4 }, { Greet_Monika, 5 }, { Greet_Josef, 5 }, { Greet_Sepp, 4 }, { Greet_Gruber, 4 }, { Greet_Karl, 4 }, { Greet_Kevin, 4 }, { Greet_Nicole, 4 }, { Greet_Mia, 4 }, { Greet_Tobi, 2 }, { Greet_Guest, 2 }, { Greet_Thief, 1 }, { Greet_Franzi, 4 }, { Greet_Hanni, 4 }, { Greet_Leni, 4 }, { Greet_Toni, 4 }, { Greet_Kranz, 4 }, { Greet_Moser, 4 }, { Greet_Benedikt, 4 } };
	static const TCHAR* const Daily_Resi[] = { TEXT("Nimm a Keks."), TEXT("Wie bitte? Lauter!"), TEXT("Ich muss noch aufs Grab."), TEXT("Hören tu ich schlecht, sehen tu ich alles."), TEXT("Meine Brille such ich seit Dienstag.") };
	static const TCHAR* const Daily_Monika[] = { TEXT("Hast du was gegessen?"), TEXT("Die Wäsche wäscht sich nicht allein."), TEXT("Ich hab dir ein Jausenbrot eingepackt."), TEXT("Der Papa sagt nichts, aber er hat gefragt, wie es läuft."), TEXT("Heute gibt es Knödel, also sei pünktlich.") };
	static const TCHAR* const Daily_Josef[] = { TEXT("Passt schon."), TEXT("Was kostet das wieder?"), TEXT("Halt mal die Lampe."), TEXT("Ich hab das früher selber repariert."), TEXT("Nach der Schicht bin ich nicht zum Reden aufgelegt.") };
	static const TCHAR* const Daily_Sepp[] = { TEXT("Die Goaß fährt gratis."), TEXT("Früher war des besser."), TEXT("Um fünf melk ich, da schläfst du noch."), TEXT("Der Traktor hat seinen eigenen Kopf."), TEXT("Ich red lieber mit den Viechern.") };
	static const TCHAR* const Daily_Gruber[] = { TEXT("Das melde ich."), TEXT("Ich habe das fotografiert."), TEXT("Zu meiner Zeit gab es Manieren."), TEXT("Ich schreibe einen Leserbrief."), TEXT("Ich sage ja nur.") };
	static const TCHAR* const Daily_Karl[] = { TEXT("Sie sind zwei Minuten zu spät."), TEXT("Dazu habe ich eine Mappe."), TEXT("Die Hausnummern hier sind eine Katastrophe."), TEXT("Ich sammle alte Fahrscheine."), TEXT("Ordnung ist das halbe Leben, die andere Hälfte ist Ablage.") };
	static const TCHAR* const Daily_Kevin[] = { TEXT("Kann ich morgen zahlen?"), TEXT("Chill, das läuft."), TEXT("Ich hab seit Mittwoch nicht geschlafen."), TEXT("Meine App hat nur noch drei Fehler, große."), TEXT("Nudeln mit nichts, ein Klassiker.") };
	static const TCHAR* const Daily_Nicole[] = { TEXT("Nur die Spitzen, sagen alle."), TEXT("Erzähl, ich schneid eh langsam."), TEXT("So kannst du nicht zur Bank."), TEXT("Mein Sohn braucht schon wieder Schuhe."), TEXT("Die Föhnwelle kommt zurück, ich schwör.") };
	static const TCHAR* const Daily_Mia[] = { TEXT("Warum hast du so ein altes Auto?"), TEXT("Ich hab einen Wackelzahn, schau."), TEXT("Hausübung hab ich fast. Fast nicht."), TEXT("Wenn ich groß bin, gehört mir das alles."), TEXT("Warum sind Erwachsene so langsam?") };
	static const TCHAR* const Daily_Tobi[] = { TEXT("Ich hab heute einen Einser. Fast."), TEXT("Mein Pausenbrot war mit Essiggurkerl."), TEXT("Wir haben eine neue Lehrerin.") };
	static const TCHAR* const Daily_Guest[] = { TEXT("Ich muss zur Arbeit, leider."), TEXT("Heute Abend gibt es Schnitzel."), TEXT("Mein Auto ist schon wieder kaputt.") };
	static const TCHAR* const Daily_Thief[] = { TEXT("Ich hab zu tun.") };
	static const TCHAR* const Daily_Franzi[] = { TEXT("Ein Lied geht noch."), TEXT("Schreib’s an, Chef."), TEXT("Meine Stimme braucht Flüssigkeit."), TEXT("Ich hab einen neuen Refrain, er besteht aus Juhu."), TEXT("Proben ist was für Unsichere.") };
	static const TCHAR* const Daily_Hanni[] = { TEXT("Der Metzger hat mir schon wieder das falsche Fleisch geliefert."), TEXT("Seit sechs in der Früh steh ich in der Küche."), TEXT("Gulasch wird erst am zweiten Tag gut."), TEXT("Meine Füße wollen in Pension."), TEXT("Wer anschreiben lässt, spült ab.") };
	static const TCHAR* const Daily_Leni[] = { TEXT("Um drei in der Früh ist die Welt noch in Ordnung."), TEXT("Mehl hab ich sogar in den Ohren."), TEXT("Der Ofen hat heute gesponnen."), TEXT("Am Mittag sperr ich zu und fall ins Bett."), TEXT("Ein Brot ohne Kruste ist eine Beleidigung.") };
	static const TCHAR* const Daily_Toni[] = { TEXT("Heute hab ich ein französisches Auto. Reden wir nicht drüber."), TEXT("Zehner Schlüssel. Immer ist es der Zehner, der fehlt."), TEXT("Ein Motor lügt nie, die Besitzer schon."), TEXT("Ich geh noch auf den Schrottplatz."), TEXT("Mein Moped braucht nur noch ein Teil. Seit vier Jahren.") };
	static const TCHAR* const Daily_Kranz[] = { TEXT("Mein Wagen ist beim Service, deshalb das hier."), TEXT("Um eins habe ich Hummer, um drei Beton."), TEXT("Ich kaufe, was andere nicht halten können."), TEXT("Zeit ist Geld, und du trödelst."), TEXT("Dort drüben baue ich. Und dort. Und dort auch.") };
	static const TCHAR* const Daily_Moser[] = { TEXT("Heute eröffne ich einen Zebrastreifen."), TEXT("Ich muss zum Vereinsabend der Kaninchenzüchter."), TEXT("Meine Rede ist noch nicht fertig."), TEXT("Zwölf Jahre im Amt, und niemand dankt."), TEXT("Die Frisur muss bis zum Abend halten.") };
	static const TCHAR* const Daily_Benedikt[] = { TEXT("Heute besuche ich die alte Frau am Berg."), TEXT("Nach der Messe gibt es Krapfen, hoffe ich."), TEXT("Das Kirchendach tropft genau auf meine Kanzel."), TEXT("Ich habe nur ein ganz kleines Gulasch gegessen."), TEXT("Am Sonntag predige ich kurz. Versprochen.") };
	static const FList Daily[] = { { Daily_Resi, 5 }, { Daily_Monika, 5 }, { Daily_Josef, 5 }, { Daily_Sepp, 5 }, { Daily_Gruber, 5 }, { Daily_Karl, 5 }, { Daily_Kevin, 5 }, { Daily_Nicole, 5 }, { Daily_Mia, 5 }, { Daily_Tobi, 3 }, { Daily_Guest, 3 }, { Daily_Thief, 1 }, { Daily_Franzi, 5 }, { Daily_Hanni, 5 }, { Daily_Leni, 5 }, { Daily_Toni, 5 }, { Daily_Kranz, 5 }, { Daily_Moser, 5 }, { Daily_Benedikt, 5 } };
	static const TCHAR* const Gossip_Resi[] = { TEXT("Die Hanni will aufhören."), TEXT("Der Kranz war ein armer Bub, weißt du."), TEXT("Der Postler hebt alles auf, wirklich alles."), TEXT("Beim Ziegler liegt mehr, als man glaubt.") };
	static const TCHAR* const Gossip_Monika[] = { TEXT("Ich misch mich nicht ein, aber die Gruber war schon wieder bei der Bank."), TEXT("Der Kranz hat ein neues Auto."), TEXT("In der Praxis darf ich nichts sagen, also hast du es nicht von mir."), TEXT("Die Bäckerin schaut besorgt aus.") };
	static const TCHAR* const Gossip_Josef[] = { TEXT("In der Firma wird umgestellt."), TEXT("Der Autohändler schläft angeblich im Büro."), TEXT("Der Sepp verkauft vielleicht."), TEXT("Frag deine Mutter, die weiß das.") };
	static const TCHAR* const Gossip_Sepp[] = { TEXT("Der Kranz schleicht um meine Felder."), TEXT("Der Tierarzt kommt öfter, als die Kuh krank ist."), TEXT("Die neue Doktorin kann anpacken."), TEXT("Am See sind schon die Vermesser.") };
	static const TCHAR* const Gossip_Gruber[] = { TEXT("Die Jugend an der Tankstelle plant etwas."), TEXT("Der Postler liest Ansichtskarten, ich weiß es."), TEXT("Die Frau Doktor grüßt nur kurz."), TEXT("Beim Kranz gehen Gemeinderäte ein und aus.") };
	static const TCHAR* const Gossip_Karl[] = { TEXT("Der Herr Kranz bekommt viele Briefe vom Grundbuchamt."), TEXT("Die Bank verschickt heuer mehr Mahnungen."), TEXT("Jemand aus der Stadt schreibt dem Sänger."), TEXT("Ich sage nichts, Briefgeheimnis, aber es war rosa.") };
	static const TCHAR* const Gossip_Kevin[] = { TEXT("Der Kranz will auch so eine App."), TEXT("Die Tankwartin kennt alle Nummerntafeln."), TEXT("Am Berg gibt es genau einen Fleck mit Empfang."), TEXT("Der Autohändler hat mich nach Fotofiltern gefragt.") };
	static const TCHAR* const Gossip_Nicole[] = { TEXT("Die Bürgermeisterin färbt."), TEXT("Der Kranz auch, aber das stirbt mit mir."), TEXT("Beim Inspektor wird es oben dünn."), TEXT("Die Pichler hat geweint, beim Waschen.") };
	static const TCHAR* const Gossip_Mia[] = { TEXT("Die Frau Gruber redet mit ihren Blumen."), TEXT("Hinter der Bäckerei ist ein Loch im Zaun."), TEXT("Der Onkel mit der Glitzerjacke schläft auf der Bank."), TEXT("Ich hab den Mann mit dem Plan vom See gesehen.") };
	static const TCHAR* const Gossip_Tobi[] = { TEXT("Der Pfarrer hat beim Bäcker drei Krapfen gegessen."), TEXT("Der Mario hat sein Auto gegen den Brunnen geschoben.") };
	static const TCHAR* const Gossip_Guest[] = { TEXT("Beim Wirt soll gestern wer unter dem Tisch gelegen sein."), TEXT("Die Gemeinde hat kein Geld, aber einen neuen Springbrunnen."), TEXT("Der Kranz kauft schon wieder ein Grundstück.") };
	static const TCHAR* const Gossip_Thief[] = { TEXT("Ich weiß von nichts.") };
	static const TCHAR* const Gossip_Franzi[] = { TEXT("Nachts sieht ein Sänger vieles, meistens doppelt."), TEXT("Die Leni singt in der Backstube, falsch."), TEXT("Der Mario übt Verkaufsgespräche vor dem Spiegel."), TEXT("Beim Stadtfest sucht der Kranz die Band aus.") };
	static const TCHAR* const Gossip_Hanni[] = { TEXT("Der Bürgermeisterin ihr Mann isst heimlich beim Imbiss."), TEXT("Der Kranz hat nach meinem Haus gefragt."), TEXT("Der Pfarrer war dreimal beim Schweinsbraten."), TEXT("Die Bäckerin hat Sorgen wegen dem Supermarkt.") };
	static const TCHAR* const Gossip_Leni[] = { TEXT("Der Postler kauft immer genau eine Semmel."), TEXT("Die Friseurin hat gestern zwei Stück Torte geholt."), TEXT("Beim Kranz bestellen sie das Brot in der Stadt."), TEXT("Der Sänger schläft manchmal neben meinem Ofen.") };
	static const TCHAR* const Gossip_Toni[] = { TEXT("Der Autohändler klebt Rost einfach zu."), TEXT("Der junge Kranz hat seinen Sportwagen schon wieder verbeult."), TEXT("Die Tankwartin kann besser schrauben als ich. Fast."), TEXT("Der Feuerwehrwagen springt nur mit Zureden an.") };
	static const TCHAR* const Gossip_Kranz[] = { TEXT("Der Sepp unterschreibt früher oder später."), TEXT("Die Bürgermeisterin hört sehr gern auf mich."), TEXT("Frau Pichler wird sich noch bewegen."), TEXT("Mein Sohn eröffnet demnächst etwas. Leider.") };
	static const TCHAR* const Gossip_Moser[] = { TEXT("Unter uns, der Herr Kranz spendet sehr auffällig."), TEXT("Der Pfarrer will ein neues Dach, und wer zahlt?"), TEXT("Die Schule macht mir Kopfzerbrechen."), TEXT("Die Reporterin fragt schon wieder nach Grundstücken.") };
	static const TCHAR* const Gossip_Benedikt[] = { TEXT("Ich darf nichts sagen. Aber die Beichte war lang."), TEXT("Der Sepp war in der Kirche. Er hat die Goaß gesucht."), TEXT("Die Bürgermeisterin will beim Fest neben mir stehen."), TEXT("Der Sänger singt lauter als der ganze Chor.") };
	static const FList Gossip[] = { { Gossip_Resi, 4 }, { Gossip_Monika, 4 }, { Gossip_Josef, 4 }, { Gossip_Sepp, 4 }, { Gossip_Gruber, 4 }, { Gossip_Karl, 4 }, { Gossip_Kevin, 4 }, { Gossip_Nicole, 4 }, { Gossip_Mia, 4 }, { Gossip_Tobi, 2 }, { Gossip_Guest, 3 }, { Gossip_Thief, 1 }, { Gossip_Franzi, 4 }, { Gossip_Hanni, 4 }, { Gossip_Leni, 4 }, { Gossip_Toni, 4 }, { Gossip_Kranz, 4 }, { Gossip_Moser, 4 }, { Gossip_Benedikt, 4 } };
	static const TCHAR* const Friend_Resi[] = { TEXT("Dein Opa hat mir etwas gegeben."), TEXT("Den Brief kriegst du, wenn du so weit bist."), TEXT("Ich war auch einmal jung und dumm, es war herrlich."), TEXT("Heb dir einen Sonntag frei für mich.") };
	static const TCHAR* const Friend_Monika[] = { TEXT("Ich hätte damals mein Café aufmachen sollen."), TEXT("Du darfst auch einmal scheitern."), TEXT("Dein Zimmer bleibt dein Zimmer."), TEXT("Setz dich, die Arbeit läuft nicht davon.") };
	static const TCHAR* const Friend_Josef[] = { TEXT("Die wollen mich in der Firma loswerden."), TEXT("Sag der Mama noch nichts."), TEXT("Ich hätte mich das nicht getraut, was du machst."), TEXT("Wenn du wen zum Anpacken brauchst, ich hab Zeit.") };
	static const TCHAR* const Friend_Sepp[] = { TEXT("Lang halt ich den Hof nicht mehr."), TEXT("Meine Kinder wollen ihn nicht."), TEXT("Wenn du einmal groß bist mit deinen Betrieben, denk an die Höfe."), TEXT("Komm, ich zeig dir das Kälbchen.") };
	static const TCHAR* const Friend_Gruber[] = { TEXT("Es besucht mich ja sonst keiner."), TEXT("Bleiben Sie noch auf einen Kaffee?"), TEXT("Mein Mann hat immer am Fenster gesessen."), TEXT("Sagen Sie ruhig Traude.") };
	static const TCHAR* const Friend_Karl[] = { TEXT("Ich habe das alte Grundbuch kopiert."), TEXT("Ihr Großvater hat etwas unterschrieben."), TEXT("Sie sind der erste Mensch, der nach Mappe 17 fragt."), TEXT("Seit der Pension meiner Frau bin ich viel allein spazieren.") };
	static const TCHAR* const Friend_Kevin[] = { TEXT("Meine Eltern glauben, das Studium läuft."), TEXT("Der Kranz hat mir Geld für die App geboten."), TEXT("Du bist der Einzige, der mich anschreiben lässt."), TEXT("Ich will was bauen, das hier bleibt.") };
	static const TCHAR* const Friend_Nicole[] = { TEXT("Der Salon gehört bald wem anderen, außer ich."), TEXT("Allein mit Kind ist viel."), TEXT("Passt du Samstag auf ihn auf?"), TEXT("Bei dir muss ich nicht gut gelaunt sein.") };
	static const TCHAR* const Friend_Mia[] = { TEXT("Mein Kater Schnurrli ist weg."), TEXT("Ich zeig dir meinen Geheimweg, aber schwör."), TEXT("Die anderen in der Schule lachen über meine Brille."), TEXT("Du darfst zu meinem Geburtstag kommen.") };
	static const TCHAR* const Friend_Tobi[] = { TEXT("Ich will auch einmal Bus fahren."), TEXT("Meine Schwester nervt, sag es ihr nicht.") };
	static const TCHAR* const Friend_Guest[] = { TEXT("Ich wohne schon mein ganzes Leben hier."), TEXT("Eigentlich wollte ich Kapitän werden.") };
	static const TCHAR* const Friend_Thief[] = { TEXT("Wir sind keine Freunde.") };
	static const TCHAR* const Friend_Franzi[] = { TEXT("Einmal auf die große Bühne, mehr will ich nicht."), TEXT("Ich hab Lampenfieber, sag es keinem."), TEXT("Du hast mich nie ausgelacht, nur meistens."), TEXT("Kommst du, wenn ich spiele?") };
	static const TCHAR* const Friend_Hanni[] = { TEXT("Ich such wen, der das Wirtshaus weiterführt."), TEXT("Meine Tochter will nicht, die ist in Wien."), TEXT("Dein Opa hat bei mir den letzten Tanz getanzt."), TEXT("Manchmal ist es abends sehr still in der Gaststube.") };
	static const TCHAR* const Friend_Leni[] = { TEXT("Der Supermarkt draußen nimmt mir die Kunden."), TEXT("Lang geht sich das nicht mehr aus."), TEXT("Das Rezept ist von meiner Oma, das stirbt nicht mit mir."), TEXT("Ohne die Frühaufsteher wäre ich allein.") };
	static const TCHAR* const Friend_Toni[] = { TEXT("In der Halle steht der Wagen von meinem Bruder."), TEXT("Ich mach ihn fertig, ganz langsam."), TEXT("Er wollte damit ans Meer."), TEXT("Reden kann ich nicht gut, aber zuhören.") };
	static const TCHAR* const Friend_Kranz[] = { TEXT("Ich bin zwei Gassen weiter aufgewachsen, mit Löchern in den Schuhen."), TEXT("Dein Opa hat mir einmal Geld geliehen."), TEXT("Das habe ich nie jemandem erzählt."), TEXT("Manchmal frage ich mich, wem ich das alles zeigen will.") };
	static const TCHAR* const Friend_Moser[] = { TEXT("Ich will wiedergewählt werden. Unbedingt."), TEXT("Aber ohne den Kranz wird es schwer."), TEXT("Ich war einmal Lehrerin, wissen Sie."), TEXT("Eigentlich wollte ich nur, dass der Spielplatz repariert wird.") };
	static const TCHAR* const Friend_Benedikt[] = { TEXT("Die Kassa ist leer und das Dach ist offen."), TEXT("Manchmal zweifle ich, ob noch wer zuhört."), TEXT("Ihr Opa hat jedes Jahr heimlich gespendet."), TEXT("Ein Gespräch im Bus ist mir lieber als jede Predigt.") };
	static const FList Friend[] = { { Friend_Resi, 4 }, { Friend_Monika, 4 }, { Friend_Josef, 4 }, { Friend_Sepp, 4 }, { Friend_Gruber, 4 }, { Friend_Karl, 4 }, { Friend_Kevin, 4 }, { Friend_Nicole, 4 }, { Friend_Mia, 4 }, { Friend_Tobi, 2 }, { Friend_Guest, 2 }, { Friend_Thief, 1 }, { Friend_Franzi, 4 }, { Friend_Hanni, 4 }, { Friend_Leni, 4 }, { Friend_Toni, 4 }, { Friend_Kranz, 4 }, { Friend_Moser, 4 }, { Friend_Benedikt, 4 } };
	static const int32 VoiceType[] = { 81, 81, 80, 80, 81, 80, 80, 81, 82, 82, 80, 80, 80, 81, 81, 80, 80, 81, 80 }; // 80 Mann, 81 Frau, 82 Kind

	// Gespräche untereinander: Art 0 Plausch, 1 Streit, 2 Gaudi
	struct FChat { int32 Kind; bool bAdult; int32 Num; const TCHAR* Lines[4]; };
	static const FChat Chats[] =
	{
		{ 0, false, 3, { TEXT("Hast du schon gehört? Der Wirt braut jetzt selber."), TEXT("Um Gottes willen. Und wer soll das trinken?"), TEXT("Na du, wie ich dich kenne.") } },
		{ 0, false, 3, { TEXT("Wie geht's daheim?"), TEXT("Frag nicht. Die Waschmaschine tanzt durch die Küche."), TEXT("Dann lass sie, endlich bewegt sich was.") } },
		{ 0, false, 3, { TEXT("Warst du beim Kirtag?"), TEXT("Ja, aber ich weiß nichts mehr davon."), TEXT("Dann war es schön.") } },
		{ 0, false, 3, { TEXT("Der Bus riecht heute komisch."), TEXT("Das ist die Goaß."), TEXT("Ich dachte, das bist du.") } },
		{ 0, false, 2, { TEXT("Glaubst du, der neue Fahrer hat einen Führerschein?"), TEXT("Einen Führerschein schon. Ob er ihm gehört, ist die Frage.") } },
		{ 1, false, 4, { TEXT("Rutsch ein Stück, du sitzt auf meiner Jacke!"), TEXT("Deine Jacke sitzt unter mir, das ist ein Unterschied!"), TEXT("Gib sie her!"), TEXT("Hol sie dir!") } },
		{ 1, false, 3, { TEXT("Fenster zu!"), TEXT("Fenster auf! Ich ersticke!"), TEXT("Dann ersticken Sie leise!") } },
		{ 1, false, 3, { TEXT("Du schuldest mir noch zwanzig Euro!"), TEXT("Die habe ich dir in Bier bezahlt!"), TEXT("Das Bier war von mir!") } },
		{ 1, false, 4, { TEXT("Der schönste Garten in Bad Radau ist meiner."), TEXT("Dein Garten? Das ist ein Komposthaufen mit Zaun!"), TEXT("Sag das noch einmal!"), TEXT("Komposthaufen!") } },
		{ 1, true, 3, { TEXT("Nimm deinen Ellbogen weg, du Trottel!"), TEXT("Selber Trottel, du sitzt wie ein Sack Erdäpfel!"), TEXT("Halt die Pappn!") } },
		{ 2, false, 4, { TEXT("Kennst du den? Geht ein Bürgermeister zur Arbeit."), TEXT("Und?"), TEXT("Nichts und. Das war schon der Witz."), TEXT("Hahaha! Der ist gut!") } },
		{ 2, false, 3, { TEXT("Schau, der Pfarrer rennt dem Hendl nach!"), TEXT("Hahaha! Er holt es nicht ein!"), TEXT("Lauf, Hochwürden, lauf!") } },
		{ 2, false, 3, { TEXT("Alle miteinander! Schifoan!"), TEXT("Schifoan!"), TEXT("Schifoan ist das Leiwandste!") } },
	};
	static const FChat KidChats[] =
	{
		{ 2, false, 3, { TEXT("Wer am längsten die Luft anhält!"), TEXT("Los! Eins, zwei, drei!"), TEXT("Du hast geschummelt!") } },
		{ 1, false, 4, { TEXT("Das ist mein Sitz!"), TEXT("Gar nicht wahr!"), TEXT("Doch!"), TEXT("Nein!") } },
		{ 2, false, 3, { TEXT("Ich sehe was, was du nicht siehst."), TEXT("Eine Kuh!"), TEXT("Woher weißt du das? Hihi!") } },
	};
	static const TCHAR* const Shouts[] = { TEXT("He, Chauffeur! Geht's ein bisserl schneller?"), TEXT("Hallo! Die Heizung! Mir frieren die Zehen ab!"), TEXT("Fahrer! Mach Musik!"), TEXT("Sind wir bald da?"), TEXT("Zugabe! Noch eine Runde!"), TEXT("Aufpassen, da vorne ist eine Kurve!"), TEXT("Wer hat da hinten Leberkäs gegessen?"), TEXT("Halt! Ich glaub, ich hab den Herd angelassen!"), TEXT("Juhuu!"), TEXT("Hahaha!"), TEXT("Ja sag einmal, was ist denn da los?"), TEXT("Schneller, der Wirt sperrt zu!") };
	static const TCHAR* const NoDeal[] = { TEXT("Ach, dafür kennen wir uns noch zu wenig."), TEXT("Frag mich das ein anderes Mal.") };
	static const TCHAR* const PlayerTalk[] = { TEXT("Servus, wie geht's?"), TEXT("Was gibt's Neues?"), TEXT("Erzähl mir was von dir.") };
	static const TCHAR* const Mischief[] = { TEXT("Rutsch ein Stück!"), TEXT("Au! Wer war das?"), TEXT("He, das war ein Papierflieger!"), TEXT("Hahaha! Getroffen!") };

	struct FQuestion { const TCHAR* Ask; const TCHAR* Mine[3]; const TCHAR* Back[3]; };
	static const FQuestion Questions[] =
	{
		{ TEXT("Chauffeur, wie lange dauert das noch?"), { TEXT("Gleich sind wir da, versprochen."), TEXT("So lange, wie es dauert."), TEXT("Steig aus und schieb, dann geht es schneller.") }, { TEXT("Na, da bin ich gespannt."), TEXT("Frechheit! Aber lustig."), TEXT("Das merk ich mir!") } },
		{ TEXT("Darf man im Bus eine Jause essen?"), { TEXT("Freilich, aber nicht bröseln."), TEXT("Nur wenn ich die Hälfte krieg."), TEXT("Das ist ein Bus, kein Wirtshaus!") }, { TEXT("Du bist ein Guter."), TEXT("Hahaha! Abgemacht."), TEXT("Ist ja gut, ist ja gut.") } },
		{ TEXT("Sag einmal, bist du überhaupt ausgeschlafen?"), { TEXT("Wie ein Murmeltier."), TEXT("Ich fahr immer mit einem Auge zu."), TEXT("Das geht dich nichts an.") }, { TEXT("Das beruhigt mich."), TEXT("Jessas, ich steig hinten ein nächstes Mal!"), TEXT("Na bumm, gute Laune heute.") } },
		{ TEXT("Kannst du kurz beim Würstelstand halten?"), { TEXT("Am Rückweg vielleicht."), TEXT("Nur wenn du mir eine Käsekrainer zahlst."), TEXT("Nein. Sitzen bleiben.") }, { TEXT("Ich nehm dich beim Wort."), TEXT("Du bist ja ein Halsabschneider! Hahaha!"), TEXT("Du verstehst gar keinen Spaß.") } },
		{ TEXT("Ist das nicht der Bus von deinem Opa?"), { TEXT("Ja, und er läuft noch."), TEXT("Er läuft nicht, er hinkt."), TEXT("Schau aus dem Fenster und sei still.") }, { TEXT("Dein Opa wäre stolz."), TEXT("Hahaha! Wie dein Opa."), TEXT("So was von unhöflich!") } },
	};
}
