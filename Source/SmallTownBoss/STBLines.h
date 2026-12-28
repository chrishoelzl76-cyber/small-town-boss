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

	enum { Resi, Monika, Josef, Sepp, Gruber, Karl, Kevin, Nicole, Mia, Tobi, Guest, Thief, Franzi, FigureCount };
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
	};

	static const TCHAR* const Rough[] = { TEXT("Setz di nieder, du Dillo!"), TEXT("Du Vollkoffer!"), TEXT("Schleich di, du Gfrast!"), TEXT("Halt die Pappn, du Wappler!"), TEXT("Geh scheißen!") };
	static const TCHAR* const News[] = { TEXT("Radio Radau. Am Hauptplatz wird wieder gegraben, niemand weiß warum."), TEXT("Radio Radau. Beim Wirtshaus gibt es heute Sonntagsbraten, auch wenn nicht Sonntag ist."), TEXT("Radio Radau. Der Wetterbericht: Draußen ist Wetter."), TEXT("Radio Radau. Die Gemeinde überlegt, Linien zu streichen. Der Busfahrer schweigt.") };
	static const TCHAR* const NewsCaught = TEXT("Radio Radau. Im Linienbus wurde ein Dieb erwischt. Der Fahrer will keinen Orden.");
	static const TCHAR* const NewsEscaped = TEXT("Radio Radau. Ein Dieb ist aus dem Linienbus entkommen. Halten Sie Ihre Börsen fest.");
	static const TCHAR* const NewsGood = TEXT("Radio Radau. Die Leute sagen, der neue Busfahrer ist gar nicht so übel.");
	static const TCHAR* const NewsBad = TEXT("Radio Radau. Bei der Gemeinde stapeln sich die Beschwerden über einen gewissen Bus.");
}
