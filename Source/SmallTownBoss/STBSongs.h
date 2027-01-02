// Franzis Lieder: 12 fürs Wirtshaus (lied_w01..w12), 12 fürs Dorffest (lied_d01..d12).
// Jedes Lied hat vier Zeilen zu je 4 Sekunden, die Melodie dazu entsteht in STBAudio.cpp.
#pragma once
#include "CoreMinimal.h"

namespace STBSongs
{
	struct FSong { const TCHAR* Lines[4]; };

	constexpr float LineSeconds = 4.f;

	inline const FSong Inn[12] = {
		{ { TEXT("♪ Die Stubn ist warm, der Ofen glüht, ♪"), TEXT("♪ der Sepp singt falsch, doch mit Gemüt. ♪"), TEXT("♪ Drum rückt zusammen, Bank an Bank, ♪"), TEXT("♪ beim Wirten wird heut keiner krank! ♪") } },
		{ { TEXT("♪ Die Hanni zapft, die Hanni lacht, ♪"), TEXT("♪ sie rennt vom Mittag bis zur Nacht. ♪"), TEXT("♪ Ein Schnitzel da, ein Bier ums Eck, ♪"), TEXT("♪ und schaust du weg, ist's Würstel weg! ♪") } },
		{ { TEXT("♪ Holladio, der Mond steht schief, ♪"), TEXT("♪ der Postler liest an fremden Brief. ♪"), TEXT("♪ Der Pfarrer sagt: Nur eins noch, gell? ♪"), TEXT("♪ Beim dritten Krug vergeht das schnell! ♪") } },
		{ { TEXT("♪ Am Stammtisch sitzen alte Leut, ♪"), TEXT("♪ die wissen alles, was dich freut. ♪"), TEXT("♪ Wer wen gegrüßt und wer nicht mehr, ♪"), TEXT("♪ das wiegt in Radau furchtbar schwer! ♪") } },
		{ { TEXT("♪ Beim Schnapsen ruft der Karl: Vierzig! ♪"), TEXT("♪ Die Karten sind vom Bier schon schmierig. ♪"), TEXT("♪ Er zählt und rechnet, schwitzt und flucht, ♪"), TEXT("♪ und findet nie, was er dort sucht! ♪") } },
		{ { TEXT("♪ Ein Knödel rund, ein Kraut dazu, ♪"), TEXT("♪ dann gibt der Magen endlich Ruh. ♪"), TEXT("♪ Und war er gestern noch so leer, ♪"), TEXT("♪ heut passt beim besten Willn nix mehr! ♪") } },
		{ { TEXT("♪ Es schneit aufs Dach, es pfeift ums Haus, ♪"), TEXT("♪ bei so an Wetter geht kaner raus. ♪"), TEXT("♪ Drum bleib ma sitzn bis in d'Früh, ♪"), TEXT("♪ das Heimgehn macht uns z'vü der Müh! ♪") } },
		{ { TEXT("♪ Die Frau hat gsagt: Um acht daham! ♪"), TEXT("♪ Jetzt ist es elfe, ach du Gram. ♪"), TEXT("♪ Ich bring ihr halt a Brezn mit, ♪"), TEXT("♪ vielleicht verzeiht sie, hoff ich, bitt! ♪") } },
		{ { TEXT("♪ Der alte Kachelofen weiß, ♪"), TEXT("♪ wer gschwindelt hat und wer ganz leis. ♪"), TEXT("♪ Er hört seit hundert Jahren zu ♪"), TEXT("♪ und sagt kein Wort, er wärmt in Ruh. ♪") } },
		{ { TEXT("♪ Der Bus steht still, der Chef ist da, ♪"), TEXT("♪ drum singen wir ihm Hopsasa. ♪"), TEXT("♪ Er zahlt a Runde, sagt man laut, ♪"), TEXT("♪ schau wie er jetzt erschrocken schaut! ♪") } },
		{ { TEXT("♪ Ein letztes Glas, ein letztes Lied, ♪"), TEXT("♪ bevor der Tag von dannen zieht. ♪"), TEXT("♪ Wir sehn uns morgen, gleiche Zeit, ♪"), TEXT("♪ am selben Tisch, mit selber Freud. ♪") } },
		{ { TEXT("♪ Juchhe, die Krüge klingen hell, ♪"), TEXT("♪ die Füße wippen auf der Stell. ♪"), TEXT("♪ Wer jetzt nicht mitsingt, Sapperlot, ♪"), TEXT("♪ der kriegt zur Straf a trocknes Brot! ♪") } },
	};

	inline const FSong Fest[12] = {
		{ { TEXT("♪ Heut ist Dorffest, auf die Wiesn, ♪"), TEXT("♪ wo die Würstel duftend fließen! ♪"), TEXT("♪ Blasmusi, spiel auf geschwind, ♪"), TEXT("♪ dass ma alle lustig sind! ♪") } },
		{ { TEXT("♪ Der Maibaum steht, er steht ganz grad, ♪"), TEXT("♪ weil ihn der Ferdl ghalten hat. ♪"), TEXT("♪ Drei Nächt hat er ihn treu bewacht ♪"), TEXT("♪ und zwei davon im Schlaf verbracht! ♪") } },
		{ { TEXT("♪ Dreh di, dreh di, Dirndl fein, ♪"), TEXT("♪ heut soll niemand traurig sein. ♪"), TEXT("♪ Rechtsherum und linksherum, ♪"), TEXT("♪ bis der Bursch fällt selig um! ♪") } },
		{ { TEXT("♪ Die Dosen stehn, der Ball ist rund, ♪"), TEXT("♪ der Bürgermeisterin wird's zu bunt. ♪"), TEXT("♪ Zehnmal daneben, einmal drin, ♪"), TEXT("♪ sie sagt: Das war schon so im Sinn! ♪") } },
		{ { TEXT("♪ Ein Lebkuchenherz, rot und süß, ♪"), TEXT("♪ leg ich dem Schatzerl vor die Füß. ♪"), TEXT("♪ Drauf steht in Zucker: Nur für di! ♪"), TEXT("♪ Das andre kriegt die Resi, hi! ♪") } },
		{ { TEXT("♪ Hoch die Krüge, hoch das Zelt, ♪"), TEXT("♪ schönster Fleck auf dieser Welt! ♪"), TEXT("♪ Zwischen Berg und Wiesengrund ♪"), TEXT("♪ schlägt das Herz von Radau rund. ♪") } },
		{ { TEXT("♪ Die Tuba brummt, die Gretl springt, ♪"), TEXT("♪ sogar der alte Sepp heut singt. ♪"), TEXT("♪ Die Goaß, die meckert laut im Takt, ♪"), TEXT("♪ die hat den Rhythmus voll gepackt! ♪") } },
		{ { TEXT("♪ Stellt die Bänke auf die Reih, ♪"), TEXT("♪ alle Nachbarn sind dabei! ♪"), TEXT("♪ Wer im Jahr gestritten hat, ♪"), TEXT("♪ trinkt sich heut mit jedem satt. ♪") } },
		{ { TEXT("♪ Feuerwehr, die löscht den Durst, ♪"), TEXT("♪ an jedem Standl gibt's a Wurst. ♪"), TEXT("♪ Und brennt der Grill amol zu hoch, ♪"), TEXT("♪ dann löschn s' den natürlich doch! ♪") } },
		{ { TEXT("♪ Holleri, du grüne Au, ♪"), TEXT("♪ nix geht über Bad Radau! ♪"), TEXT("♪ Holleri und holladrei, ♪"), TEXT("♪ nächstes Jahr san ma wieder dabei! ♪") } },
		{ { TEXT("♪ Der Chef, der fährt die Leut zum Fest, ♪"), TEXT("♪ der Bus ist voll bis auf den Rest. ♪"), TEXT("♪ Sie singen laut, sie singen schräg, ♪"), TEXT("♪ die Vögel fliegen lieber weg! ♪") } },
		{ { TEXT("♪ Die Sterne funkeln übern Platz, ♪"), TEXT("♪ ich such im Gwühl nach meinem Schatz. ♪"), TEXT("♪ Noch einen Walzer, ganz zum Schluss, ♪"), TEXT("♪ und dann an Busserl statt an Gruß. ♪") } },
	};
}
