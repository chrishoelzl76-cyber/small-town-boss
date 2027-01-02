// Franzis Lieder: 12 fürs Wirtshaus (lied_w01..w12), 12 fürs Dorffest (lied_d01..d12).
// Jedes Lied dauert 2 Minuten (Audio/lied_*.wav): Vorspiel, dann Strophe und Refrain im Wechsel.
#pragma once
#include "CoreMinimal.h"

namespace STBSongs
{
	struct FSong { const TCHAR* Lines[16]; }; // Strophe 1, Refrain, Strophe 2, Strophe 3

	constexpr float IntroSeconds = 8.f;  // Vorspiel ohne Text
	constexpr float OutroSeconds = 6.f;
	constexpr int32 SungLines = 24;      // S1, R, S2, R, S3, R

	// Zeit je Zeile, passend zur LÃ¤nge der Aufnahme (sie sind nicht alle gleich lang)
	inline float Step(float Total)
	{
		return FMath::Clamp((Total - IntroSeconds - OutroSeconds) / SungLines, 3.5f, 5.f);
	}

	// die i-te gesungene Zeile eines Liedes
	inline const TCHAR* Line(const FSong& Song, int32 i)
	{
		static const int32 Base[6] = { 0, 4, 8, 4, 12, 4 };
		return Song.Lines[Base[i / 4] + i % 4];
	}

	inline const FSong Inn[12] = {
		{ {
			TEXT("♪ Die Stubn ist warm, der Ofen glüht, ♪"), TEXT("♪ der Sepp singt falsch, doch mit Gemüt. ♪"), TEXT("♪ Drum rückt zusammen, Bank an Bank, ♪"), TEXT("♪ beim Wirten wird heut keiner krank! ♪"),
			TEXT("♪ Holleri, die Stubn ist mein, ♪"), TEXT("♪ nirgends kann's so gmüatlich sein! ♪"), TEXT("♪ Holleri und holladrei, ♪"), TEXT("♪ setz di her und sei dabei! ♪"),
			TEXT("♪ Die Katz liegt brav am Ofenrand, ♪"), TEXT("♪ der Wirt putzt Krüge mit der Hand. ♪"), TEXT("♪ Der Toni schnarcht schon auf der Bank, ♪"), TEXT("♪ sein Dackel sagt dafür schön Dank. ♪"),
			TEXT("♪ Und pfeift der Wind auch noch so wild, ♪"), TEXT("♪ die Suppn dampft, der Durst wird gstillt. ♪"), TEXT("♪ Wer einmal bei uns gsessen hat, ♪"), TEXT("♪ der geht nicht heim und wird nicht satt! ♪"),
		} },
		{ {
			TEXT("♪ Die Hanni zapft, die Hanni lacht, ♪"), TEXT("♪ sie rennt vom Mittag bis zur Nacht. ♪"), TEXT("♪ Ein Schnitzel da, ein Bier ums Eck, ♪"), TEXT("♪ und schaust du weg, ist's Würstel weg! ♪"),
			TEXT("♪ Holleri, du Hanni mein, ♪"), TEXT("♪ schenk uns noch a Glaserl ein! ♪"), TEXT("♪ Holleri und holladrei, ♪"), TEXT("♪ bei der Hanni bleib ma treu! ♪"),
			TEXT("♪ Sie kennt an jeden Gast beim Nam', ♪"), TEXT("♪ und schickt ihn erst am Morgen ham. ♪"), TEXT("♪ Der Teller voll, der Krug nicht leer, ♪"), TEXT("♪ so gut wie hier geht's nirgends mehr! ♪"),
			TEXT("♪ Und wenn amol der Karl nicht zahlt, ♪"), TEXT("♪ dann wird er auf die Tafel gmalt. ♪"), TEXT("♪ Die Hanni schaut, die Hanni schmollt, ♪"), TEXT("♪ dann bringt s' ihm doch, was er gewollt. ♪"),
		} },
		{ {
			TEXT("♪ Holladio, der Mond steht schief, ♪"), TEXT("♪ der Postler liest an fremden Brief. ♪"), TEXT("♪ Der Pfarrer sagt: Nur eins noch, gell? ♪"), TEXT("♪ Beim dritten Krug vergeht das schnell! ♪"),
			TEXT("♪ Holladio, holladio, ♪"), TEXT("♪ beim Wirten samma alle froh! ♪"), TEXT("♪ Holladio und eins, zwei, drei, ♪"), TEXT("♪ der Postler, der is auch dabei! ♪"),
			TEXT("♪ Er tragt die Briaf von Haus zu Haus ♪"), TEXT("♪ und plaudert alles wieder aus. ♪"), TEXT("♪ Wer Post vom Amt kriagt, wer vom Schatz, ♪"), TEXT("♪ des weiß bald jeder auf dem Platz. ♪"),
			TEXT("♪ Die Burgamoasterin wird rot, ♪"), TEXT("♪ sie schimpft auf ihn in ihrer Not. ♪"), TEXT("♪ Er lacht und sagt: I red ja nie! ♪"), TEXT("♪ Und trinkt sein Achterl vis-à-vis. ♪"),
		} },
		{ {
			TEXT("♪ Am Stammtisch sitzen alte Leut, ♪"), TEXT("♪ die wissen alles, was dich freut. ♪"), TEXT("♪ Wer wen gegrüßt und wer nicht mehr, ♪"), TEXT("♪ das wiegt in Radau furchtbar schwer! ♪"),
			TEXT("♪ Am Stammtisch, am Stammtisch, ♪"), TEXT("♪ da is die Welt no recht! ♪"), TEXT("♪ Am Stammtisch, am Stammtisch, ♪"), TEXT("♪ da geht's an keinem schlecht! ♪"),
			TEXT("♪ Der Sepp erzählt vom großen Schnee, ♪"), TEXT("♪ der höher war als jeder Klee. ♪"), TEXT("♪ Bis übern Kirchturm, sagt er stolz, ♪"), TEXT("♪ da lacht sogar das Ofenholz. ♪"),
			TEXT("♪ Der Karl, der weiß es besser noch, ♪"), TEXT("♪ bei ihm war's Sommer ohne Loch. ♪"), TEXT("♪ So streiten s' bis die Kerzn brennt, ♪"), TEXT("♪ weil keiner je a Ende kennt. ♪"),
		} },
		{ {
			TEXT("♪ Beim Schnapsen ruft der Karl: Vierzig! ♪"), TEXT("♪ Die Karten sind vom Bier schon schmierig. ♪"), TEXT("♪ Er zählt und rechnet, schwitzt und flucht, ♪"), TEXT("♪ und findet nie, was er dort sucht! ♪"),
			TEXT("♪ Schnapsen, schnapsen, Herz ist Trumpf, ♪"), TEXT("♪ wer nix zählen kann, schaut dumpf! ♪"), TEXT("♪ Schnapsen, schnapsen, noch a Spiel, ♪"), TEXT("♪ Bummerl hab ma schon recht viel! ♪"),
			TEXT("♪ Der Franzi mischt, der Franzi teilt, ♪"), TEXT("♪ und hofft, dass ihm das Glück enteilt. ♪"), TEXT("♪ Vier Zehner hat er in der Hand, ♪"), TEXT("♪ drum grinst er bis zum Tellerrand. ♪"),
			TEXT("♪ Am Ende liegt der Karl ganz hint, ♪"), TEXT("♪ er sagt, dass des ned gelten kinnt. ♪"), TEXT("♪ Die Karten waren falsch gedruckt, ♪"), TEXT("♪ drum hat er eine schnell verschluckt! ♪"),
		} },
		{ {
			TEXT("♪ Ein Knödel rund, ein Kraut dazu, ♪"), TEXT("♪ dann gibt der Magen endlich Ruh. ♪"), TEXT("♪ Und war er gestern noch so leer, ♪"), TEXT("♪ heut passt beim besten Willn nix mehr! ♪"),
			TEXT("♪ Knödel, Knödel, rund und warm, ♪"), TEXT("♪ nimm mi, Hanni, in den Arm! ♪"), TEXT("♪ Knödel, Knödel, Kraut und Speck, ♪"), TEXT("♪ morgen is der Hunger weg! ♪"),
			TEXT("♪ Der Schweinsbraten hat a Kruste fein, ♪"), TEXT("♪ da beißt sogar der Pfarrer rein. ♪"), TEXT("♪ Er sagt, es wär a Fastenspeis, ♪"), TEXT("♪ weil er vom Freitag nix mehr weiß. ♪"),
			TEXT("♪ Zum Schluss kommt noch der Apfelstrudl, ♪"), TEXT("♪ dazu a Rahm, a ganze Sudl. ♪"), TEXT("♪ Dann mach ma'n Gürtel weit und weiter ♪"), TEXT("♪ und singen trotzdem froh und heiter. ♪"),
		} },
		{ {
			TEXT("♪ Es schneit aufs Dach, es pfeift ums Haus, ♪"), TEXT("♪ bei so an Wetter geht kaner raus. ♪"), TEXT("♪ Drum bleib ma sitzn bis in d'Früh, ♪"), TEXT("♪ das Heimgehn macht uns z'vü der Müh! ♪"),
			TEXT("♪ Lass es schneibn, lass es wehn, ♪"), TEXT("♪ heut muss keiner außi gehn! ♪"), TEXT("♪ Lass es schneibn, Flockn dicht, ♪"), TEXT("♪ bei uns brennt das warme Licht! ♪"),
			TEXT("♪ Der Bus steckt in der Wechtn drin, ♪"), TEXT("♪ da hat das Fahren keinen Sinn. ♪"), TEXT("♪ Der Chauffeur sagt: Na, dann halt morgen, ♪"), TEXT("♪ und bstellt sich an Punsch ohne Sorgen. ♪"),
			TEXT("♪ Die Fenster san voll Blumen aus Eis, ♪"), TEXT("♪ der Ofen knistert still und leis. ♪"), TEXT("♪ Wir rucken zamm auf alle Bänk, ♪"), TEXT("♪ und jeder kriagt a warms Getränk. ♪"),
		} },
		{ {
			TEXT("♪ Die Frau hat gsagt: Um acht daham! ♪"), TEXT("♪ Jetzt ist es elfe, ach du Gram. ♪"), TEXT("♪ Ich bring ihr halt a Brezn mit, ♪"), TEXT("♪ vielleicht verzeiht sie, hoff ich, bitt! ♪"),
			TEXT("♪ Nur no oans, nur no oans, ♪"), TEXT("♪ dann geh i wirklich ham! ♪"), TEXT("♪ Nur no oans, nur no oans, ♪"), TEXT("♪ sonst wird die Alte gram! ♪"),
			TEXT("♪ I hab's ihr gschworen in die Hand, ♪"), TEXT("♪ dass i bald kimm, so wie a Mann von Stand. ♪"), TEXT("♪ Doch dann hat wer a Runde zahlt, ♪"), TEXT("♪ und d'Uhr hat sich vom Nagl gschnallt. ♪"),
			TEXT("♪ Jetzt schleich i barfuß übern Gang, ♪"), TEXT("♪ die Stiegn knarrt a Ewigkeit lang. ♪"), TEXT("♪ Da steht sie mit dem Nudelholz ♪"), TEXT("♪ und sagt: Na servus, du mein Stolz! ♪"),
		} },
		{ {
			TEXT("♪ Der alte Kachelofen weiß, ♪"), TEXT("♪ wer gschwindelt hat und wer ganz leis. ♪"), TEXT("♪ Er hört seit hundert Jahren zu ♪"), TEXT("♪ und sagt kein Wort, er wärmt in Ruh. ♪"),
			TEXT("♪ Ofen, Ofen, grüner Stein, ♪"), TEXT("♪ du derfst unser Beichtstuhl sein! ♪"), TEXT("♪ Ofen, Ofen, warm und breit, ♪"), TEXT("♪ du hast alle Zeit der Zeit! ♪"),
			TEXT("♪ Die Großmutter hat dort gestrickt, ♪"), TEXT("♪ der Großvater is eingenickt. ♪"), TEXT("♪ Die Buam ham Äpfel drauf gebratn ♪"), TEXT("♪ und s' Christkind konnten s' kaum erwartn. ♪"),
			TEXT("♪ Und wenn wir einmal nimmer san, ♪"), TEXT("♪ dann wärmt er no den nächsten Mann. ♪"), TEXT("♪ Er merkt sich jedes Lied und Wort ♪"), TEXT("♪ und tragt sie leise mit sich fort. ♪"),
		} },
		{ {
			TEXT("♪ Der Bus steht still, der Chef ist da, ♪"), TEXT("♪ drum singen wir ihm Hopsasa. ♪"), TEXT("♪ Er zahlt a Runde, sagt man laut, ♪"), TEXT("♪ schau wie er jetzt erschrocken schaut! ♪"),
			TEXT("♪ Hoch der Chef, hoch der Chef, ♪"), TEXT("♪ der uns fahrt und zahlt und treff! ♪"), TEXT("♪ Hoch der Chef vom Autobus, ♪"), TEXT("♪ dem ma heute danken muss! ♪"),
			TEXT("♪ Er bringt die Resi zum Friseur, ♪"), TEXT("♪ den Sepp zum Markt, das is ned schwer. ♪"), TEXT("♪ Nur manchmal bremst er gar so fest, ♪"), TEXT("♪ dass d'Henn verliert ihr ganzes Nest. ♪"),
			TEXT("♪ Er hat a Wirtshaus, hat a Gschäft, ♪"), TEXT("♪ und rennt, bis ihn der Schlag fast trefft. ♪"), TEXT("♪ Drum setz di nieder, trink a Bier, ♪"), TEXT("♪ das Lied, das ghört heut einmal dir! ♪"),
		} },
		{ {
			TEXT("♪ Ein letztes Glas, ein letztes Lied, ♪"), TEXT("♪ bevor der Tag von dannen zieht. ♪"), TEXT("♪ Wir sehn uns morgen, gleiche Zeit, ♪"), TEXT("♪ am selben Tisch, mit selber Freud. ♪"),
			TEXT("♪ Pfiat euch Gott und gute Nacht, ♪"), TEXT("♪ schön war's, wie ma gsungen habn! ♪"), TEXT("♪ Pfiat euch Gott und gebts schön acht, ♪"), TEXT("♪ fallts mir ned in Nachbars Grabn! ♪"),
			TEXT("♪ Die Kerzen brennen klein herab, ♪"), TEXT("♪ die Hanni wischt die Tische ab. ♪"), TEXT("♪ Der Letzte sucht noch seinen Hut, ♪"), TEXT("♪ er hat ihn auf, na dann is gut. ♪"),
			TEXT("♪ Der Mond scheint hell auf Bad Radau, ♪"), TEXT("♪ die Gassn liegen still und blau. ♪"), TEXT("♪ Doch morgen, wenn es dunkel wird, ♪"), TEXT("♪ dann sitz ma wieder da beim Wirt. ♪"),
		} },
		{ {
			TEXT("♪ Juchhe, die Krüge klingen hell, ♪"), TEXT("♪ die Füße wippen auf der Stell. ♪"), TEXT("♪ Wer jetzt nicht mitsingt, Sapperlot, ♪"), TEXT("♪ der kriegt zur Straf a trocknes Brot! ♪"),
			TEXT("♪ Juchheirassa, Juchheirassa, ♪"), TEXT("♪ die Gaudi, die is heut no da! ♪"), TEXT("♪ Juchheirassa und trallalla, ♪"), TEXT("♪ wer geht, der is a Tropf, jaja! ♪"),
			TEXT("♪ Die Liesl haut am Tisch den Takt, ♪"), TEXT("♪ der Toni hat den Besen packt. ♪"), TEXT("♪ Er tanzt mit ihm die halbe Nacht, ♪"), TEXT("♪ dass 's ganze Wirtshaus wackelt und lacht. ♪"),
			TEXT("♪ Der Schandarm kommt und will a Ruh, ♪"), TEXT("♪ dann hört er kurz und singt dazu. ♪"), TEXT("♪ Die Kappn fliegt ihm übers Eck, ♪"), TEXT("♪ und alle Strafen san jetzt weg! ♪"),
		} },
	};

	inline const FSong Fest[12] = {
		{ {
			TEXT("♪ Heut ist Dorffest, auf die Wiesn, ♪"), TEXT("♪ wo die Würstel duftend fließen! ♪"), TEXT("♪ Blasmusi, spiel auf geschwind, ♪"), TEXT("♪ dass ma alle lustig sind! ♪"),
			TEXT("♪ Auf zum Fest, auf zum Fest, ♪"), TEXT("♪ weil sich's so gut feiern lässt! ♪"), TEXT("♪ Auf zum Fest in Bad Radau, ♪"), TEXT("♪ Mann und Kind und Katz und Frau! ♪"),
			TEXT("♪ Die Fahnen flattern rot und weiß, ♪"), TEXT("♪ die Sonne brennt a wenig heiß. ♪"), TEXT("♪ Der Brezenmann ruft laut sein Gschäft, ♪"), TEXT("♪ dass jeder ihn am Standl trefft. ♪"),
			TEXT("♪ Und wird es Abend überm Feld, ♪"), TEXT("♪ dann leuchtet unsre kleine Welt. ♪"), TEXT("♪ Mit Lampions und mit Feuerschein, ♪"), TEXT("♪ so schön kann nur a Dorffest sein! ♪"),
		} },
		{ {
			TEXT("♪ Der Maibaum steht, er steht ganz grad, ♪"), TEXT("♪ weil ihn der Ferdl ghalten hat. ♪"), TEXT("♪ Drei Nächt hat er ihn treu bewacht ♪"), TEXT("♪ und zwei davon im Schlaf verbracht! ♪"),
			TEXT("♪ Maibaum hoch, Maibaum schön, ♪"), TEXT("♪ weit und breit kann man di sehn! ♪"), TEXT("♪ Maibaum grün und blau und weiß, ♪"), TEXT("♪ für di gibt's den ersten Preis! ♪"),
			TEXT("♪ Die Nachbarn aus dem andern Ort, ♪"), TEXT("♪ die wollten ihn bei Nacht gleich fort. ♪"), TEXT("♪ Doch wie der Ferdl gschnarcht hat laut, ♪"), TEXT("♪ da ham sie si dann doch ned traut. ♪"),
			TEXT("♪ Jetzt kraxelt er zum Kranz hinauf, ♪"), TEXT("♪ die halbe Gemeinde schaut drauf. ♪"), TEXT("♪ Er holt die Wurst, er winkt, er lacht, ♪"), TEXT("♪ und rutscht herunter, dass es kracht! ♪"),
		} },
		{ {
			TEXT("♪ Dreh di, dreh di, Dirndl fein, ♪"), TEXT("♪ heut soll niemand traurig sein. ♪"), TEXT("♪ Rechtsherum und linksherum, ♪"), TEXT("♪ bis der Bursch fällt selig um! ♪"),
			TEXT("♪ Rundherum, rundherum, ♪"), TEXT("♪ gib mir deine Hand! ♪"), TEXT("♪ Rundherum, rundherum, ♪"), TEXT("♪ tanzt das ganze Land! ♪"),
			TEXT("♪ Der Bursch im neuen Lederg'wand, ♪"), TEXT("♪ der haltet sie ganz leicht am Rand. ♪"), TEXT("♪ Er steigt ihr zweimal auf die Zeh, ♪"), TEXT("♪ sie lacht und sagt: Es tut ned weh. ♪"),
			TEXT("♪ Die Alten drehn sich langsam mit, ♪"), TEXT("♪ nach fünfzig Jahr'n sitzt jeder Schritt. ♪"), TEXT("♪ Sie schaun sich an wie dazumal, ♪"), TEXT("♪ am ersten Tanz im Gemeindesaal. ♪"),
		} },
		{ {
			TEXT("♪ Die Dosen stehn, der Ball ist rund, ♪"), TEXT("♪ der Bürgermeisterin wird's zu bunt. ♪"), TEXT("♪ Zehnmal daneben, einmal drin, ♪"), TEXT("♪ sie sagt: Das war schon so im Sinn! ♪"),
			TEXT("♪ Wirf den Ball, wirf den Ball, ♪"), TEXT("♪ einmal trifft a jeder halt! ♪"), TEXT("♪ Wirf den Ball, mach es knall'n, ♪"), TEXT("♪ lass die Dosen alle fall'n! ♪"),
			TEXT("♪ Der Pfarrer krempelt d'Ärmel auf, ♪"), TEXT("♪ er zielt und schnauft und nimmt an Lauf. ♪"), TEXT("♪ Der Ball fliegt übers Zelt hinaus ♪"), TEXT("♪ und landet drin im Wirtefass. ♪"),
			TEXT("♪ Der kleine Maxl kommt daher, ♪"), TEXT("♪ er wirft amol, die Wand is leer. ♪"), TEXT("♪ Er nimmt den Bären groß und braun, ♪"), TEXT("♪ die Großen können nur no schaun. ♪"),
		} },
		{ {
			TEXT("♪ Ein Lebkuchenherz, rot und süß, ♪"), TEXT("♪ leg ich dem Schatzerl vor die Füß. ♪"), TEXT("♪ Drauf steht in Zucker: Nur für di! ♪"), TEXT("♪ Das andre kriegt die Resi, hi! ♪"),
			TEXT("♪ Herzerl rot, Herzerl fein, ♪"), TEXT("♪ sag, wem soll'n die deine sein? ♪"), TEXT("♪ Herzerl süß und Zuckerguss, ♪"), TEXT("♪ dafür krieg i gern an Kuss! ♪"),
			TEXT("♪ Die Resi tragt es um den Hals, ♪"), TEXT("♪ die Vroni schaut ganz voller Gall's. ♪"), TEXT("♪ Jetzt kauf i ihr halt aa a Stück, ♪"), TEXT("♪ sonst is es aus mit meinem Glück. ♪"),
			TEXT("♪ Am Abend zähl i nach mein Geld, ♪"), TEXT("♪ fünf Herzen hab i schon bestellt. ♪"), TEXT("♪ Die Börse leer, das Herz ganz voll, ♪"), TEXT("♪ i weiß ned, was i machen soll! ♪"),
		} },
		{ {
			TEXT("♪ Hoch die Krüge, hoch das Zelt, ♪"), TEXT("♪ schönster Fleck auf dieser Welt! ♪"), TEXT("♪ Zwischen Berg und Wiesengrund ♪"), TEXT("♪ schlägt das Herz von Radau rund. ♪"),
			TEXT("♪ Prost, ihr Leut, Prost, ihr Leut, ♪"), TEXT("♪ weil uns heut das Lebn gfreut! ♪"), TEXT("♪ Prost, ihr Leut, schenkt's no ein, ♪"), TEXT("♪ morgen darf der Kopfweh sein! ♪"),
			TEXT("♪ Die Kellnerin mit starkem Arm ♪"), TEXT("♪ tragt zehne auf amol, dass Gott erbarm. ♪"), TEXT("♪ Sie lacht und ruft: Gebts Obacht da! ♪"), TEXT("♪ Und wer im Weg steht, der is nass. ♪"),
			TEXT("♪ Vom Berg herunter schaut die Kuh, ♪"), TEXT("♪ sie hört uns schon seit Mittag zu. ♪"), TEXT("♪ Sie muht im Takt, sie muht recht laut, ♪"), TEXT("♪ die hat si bloß ned zuwi traut. ♪"),
		} },
		{ {
			TEXT("♪ Die Tuba brummt, die Gretl springt, ♪"), TEXT("♪ sogar der alte Sepp heut singt. ♪"), TEXT("♪ Die Goaß, die meckert laut im Takt, ♪"), TEXT("♪ die hat den Rhythmus voll gepackt! ♪"),
			TEXT("♪ Bum, sagt die Tuba, bum, bum, bum, ♪"), TEXT("♪ alles tanzt und dreht sich um! ♪"), TEXT("♪ Bum, sagt die Tuba, tschin, tschin, tschin, ♪"), TEXT("♪ in der Musi liegt der Sinn! ♪"),
			TEXT("♪ Der Kapellmeister mit dem Stab, ♪"), TEXT("♪ der haut sich fast die Brillen ab. ♪"), TEXT("♪ Er fuchtelt wild, er schwitzt und springt, ♪"), TEXT("♪ obwohl die Musi eh so klingt. ♪"),
			TEXT("♪ Die Klarinett, die quietscht amol, ♪"), TEXT("♪ der Trommler sucht sein Schlegerl wohl. ♪"), TEXT("♪ Doch keiner hört an falschen Ton, ♪"), TEXT("♪ beim dritten Krug, da passt das schon. ♪"),
		} },
		{ {
			TEXT("♪ Stellt die Bänke auf die Reih, ♪"), TEXT("♪ alle Nachbarn sind dabei! ♪"), TEXT("♪ Wer im Jahr gestritten hat, ♪"), TEXT("♪ trinkt sich heut mit jedem satt. ♪"),
			TEXT("♪ Alle zamm, alle zamm, ♪"), TEXT("♪ heut geht keiner grantig ham! ♪"), TEXT("♪ Alle zamm auf einer Bank, ♪"), TEXT("♪ sagt dem lieben Nachbarn Dank! ♪"),
			TEXT("♪ Der Huber und der Gruber Hans, ♪"), TEXT("♪ die stritten um a Gartengans. ♪"), TEXT("♪ Drei Jahr lang ham sie nix mehr gredt, ♪"), TEXT("♪ heut teiln s' a Hendl um die Wett. ♪"),
			TEXT("♪ Die Zugereisten aus der Stadt, ♪"), TEXT("♪ die schaun, was so a Dorffest hat. ♪"), TEXT("♪ Sie lernen schnell und jodeln mit ♪"), TEXT("♪ und bleiben, weil's ihnen gfallt damit. ♪"),
		} },
		{ {
			TEXT("♪ Feuerwehr, die löscht den Durst, ♪"), TEXT("♪ an jedem Standl gibt's a Wurst. ♪"), TEXT("♪ Und brennt der Grill amol zu hoch, ♪"), TEXT("♪ dann löschn s' den natürlich doch! ♪"),
			TEXT("♪ Tatü, tata, die Wehr ist da, ♪"), TEXT("♪ sie löscht den Durst, das is ganz klar! ♪"), TEXT("♪ Tatü, tata, der Schlauch rollt aus, ♪"), TEXT("♪ heut kommt kein Feuerwehrmann z'Haus! ♪"),
			TEXT("♪ Der Hauptmann in der Uniform, ♪"), TEXT("♪ der hat an Hunger ganz enorm. ♪"), TEXT("♪ Er kostet jede Wurst am Rost, ♪"), TEXT("♪ als wär's a Übung auf der Post. ♪"),
			TEXT("♪ Und piept auf einmal der Alarm, ♪"), TEXT("♪ dann rennen alle, dass Gott erbarm. ♪"), TEXT("♪ Es war bloß Mehmet, der beim Grill ♪"), TEXT("♪ die Pfefferoni räuchern will. ♪"),
		} },
		{ {
			TEXT("♪ Holleri, du grüne Au, ♪"), TEXT("♪ nix geht über Bad Radau! ♪"), TEXT("♪ Holleri und holladrei, ♪"), TEXT("♪ nächstes Jahr san ma wieder dabei! ♪"),
			TEXT("♪ Bad Radau, Bad Radau, ♪"), TEXT("♪ Himmel weiß und Himmel blau! ♪"), TEXT("♪ Bad Radau, i hab di gern, ♪"), TEXT("♪ lieber als die große Fern! ♪"),
			TEXT("♪ Die Therme dampft am Waldesrand, ♪"), TEXT("♪ die Kirche steht wie hingemalt ins Land. ♪"), TEXT("♪ Die Säg, die singt vom frühen Tag, ♪"), TEXT("♪ weil jeder hier was schaffen mag. ♪"),
			TEXT("♪ Und zieh i einmal in die Welt, ♪"), TEXT("♪ mit leerem Sack und wenig Geld, ♪"), TEXT("♪ dann denk i an den Glockenklang ♪"), TEXT("♪ und bin bald wieder, gar ned lang. ♪"),
		} },
		{ {
			TEXT("♪ Der Chef, der fährt die Leut zum Fest, ♪"), TEXT("♪ der Bus ist voll bis auf den Rest. ♪"), TEXT("♪ Sie singen laut, sie singen schräg, ♪"), TEXT("♪ die Vögel fliegen lieber weg! ♪"),
			TEXT("♪ Brumm, brumm, brumm, der Bus ist voll, ♪"), TEXT("♪ singen tun wir wirklich toll! ♪"), TEXT("♪ Brumm, brumm, brumm, um jede Kehr, ♪"), TEXT("♪ hinten is kein Platz nimmer mehr! ♪"),
			TEXT("♪ Die Oma hat a Torten mit, ♪"), TEXT("♪ der Bauer zwei Henderln und an Kitt. ♪"), TEXT("♪ Die Goaß, die frisst den Fahrplan auf, ♪"), TEXT("♪ der Chef nimmt alles in den Kauf. ♪"),
			TEXT("♪ Er schaltet runter, gibt dann Gas, ♪"), TEXT("♪ die Weiber kreischen voller Spaß. ♪"), TEXT("♪ Und wie er auf der Festwies bremst, ♪"), TEXT("♪ dann steigt a jeder aus, der bremst! ♪"),
		} },
		{ {
			TEXT("♪ Die Sterne funkeln übern Platz, ♪"), TEXT("♪ ich such im Gwühl nach meinem Schatz. ♪"), TEXT("♪ Noch einen Walzer, ganz zum Schluss, ♪"), TEXT("♪ und dann an Busserl statt an Gruß. ♪"),
			TEXT("♪ Noch a Tanz, noch a Tanz, ♪"), TEXT("♪ unterm bunten Lichterkranz! ♪"), TEXT("♪ Noch a Tanz, halt mi fest, ♪"), TEXT("♪ es ist so schön auf unserm Fest! ♪"),
			TEXT("♪ Die Musi spielt jetzt leis und lind, ♪"), TEXT("♪ vom Berg her weht a lauer Wind. ♪"), TEXT("♪ Die Kinder schlafen auf der Bank, ♪"), TEXT("♪ die Mutter deckt sie zu, gottlob und Dank. ♪"),
			TEXT("♪ Das letzte Lamperl geht jetzt aus, ♪"), TEXT("♪ Hand in Hand gehn wir nach Haus. ♪"), TEXT("♪ Und was ma heut versprochen habn, ♪"), TEXT("♪ das kann uns keiner mehr vergrabn. ♪"),
		} },
	};
}
