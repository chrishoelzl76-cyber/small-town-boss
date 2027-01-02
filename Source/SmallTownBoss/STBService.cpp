// Dorfleben: Öffnungszeiten, eigene Sätze in den Läden, blinkendes Blaulicht
#include "STBGameMode.h"
#include "STBShapes.h"

#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"

namespace
{
	// Öffnungszeiten je Laden (Reihenfolge wie die Läden); 0 bis 24 = immer offen
	struct FHours { int32 From, To; };
	const FHours StoreTimes[19] = {
		{ 6, 18 },  // Bäckerei
		{ 8, 23 },  // Wirtshaus
		{ 8, 17 },  // Dorfbank
		{ 7, 18 },  // Trafik
		{ 8, 18 },  // Salon
		{ 10, 23 }, // Imbiss
		{ 7, 19 },  // Greißlerei
		{ 8, 18 },  // Baumarkt
		{ 0, 24 },  // Tankstelle
		{ 0, 24 },  // Werkstatt
		{ 8, 18 },  // Autohaus
		{ 0, 24 },  // Kirche
		{ 8, 17 },  // Gemeindeamt
		{ 8, 18 },  // Ordination
		{ 0, 24 },  // Polizei
		{ 0, 24 },  // Feuerwehr
		{ 8, 18 },  // Pfandleihe
		{ 8, 22 },  // Therme
		{ 7, 16 },  // Volksschule
	};

	// je Laden: 2x Begrüßung, 2x Dank, 2x Gerede zwischendurch
	const TCHAR* const StoreTalk[19][6] = {
		{ TEXT("Grüß dich! Die Semmeln sind noch warm."), TEXT("Guten Morgen, was darf's aus dem Ofen sein?"), TEXT("Lass es dir schmecken!"), TEXT("Dank dir, beehr uns wieder."), TEXT("Um vier steh ich auf, damit ihr um sieben was zum Beißen habt."), TEXT("Die Kipferl gehen heute weg wie nix.") },
		{ TEXT("Servus, setz dich her."), TEXT("Grüß dich, was magst trinken?"), TEXT("Wohl bekomm's!"), TEXT("Dank dir schön."), TEXT("Heute ist wieder was los."), TEXT("Der Stammtisch hat schon Durst.") },
		{ TEXT("Willkommen bei der Dorfbank. Haben Sie einen Termin?"), TEXT("Guten Tag. Worum geht's, Sparen oder Schulden?"), TEXT("Die Buchung ist erledigt."), TEXT("Vielen Dank für Ihr Vertrauen."), TEXT("Die Zinsen machen leider nicht ich."), TEXT("Bitte Kugelschreiber wieder zurücklegen.") },
		{ TEXT("Hereinspaziert! Zeitung, Los oder Tschik?"), TEXT("Na, schon die Schlagzeile von heute gesehen?"), TEXT("Viel Glück damit!"), TEXT("Dank dir, bis morgen."), TEXT("Beim Lotto gewinnt immer der Nachbarort."), TEXT("Die Rätselhefte sind schon wieder aus.") },
		{ TEXT("Na endlich, deine Spitzen haben mich schon gerufen."), TEXT("Setz dich, was machen wir heute?"), TEXT("Schaust gleich zehn Jahre jünger aus!"), TEXT("So kannst du unter die Leute."), TEXT("Was hier geredet wird, bleibt hier. Meistens."), TEXT("Die Pichler will schon wieder Strähnchen.") },
		{ TEXT("Servus Chef! Mit allem und scharf?"), TEXT("Komm rein, der Spieß dreht sich schon."), TEXT("Guten Appetit, mein Freund!"), TEXT("Dank dir, nächstes Mal mit extra Soße."), TEXT("Mein Kebab hat schon Männer zum Weinen gebracht."), TEXT("Nach dem Wirtshaus wird's hier richtig voll.") },
		{ TEXT("Grüß dich, brauchst den Wocheneinkauf?"), TEXT("Hallo! Das Obst ist ganz frisch gekommen."), TEXT("Soll ich dir's einpacken? Schon passiert."), TEXT("Dank dir, grüß daheim."), TEXT("Bei mir gibt's alles, nur keine Parkplätze."), TEXT("Der Speck ist vom Sepp, der beste weit und breit.") },
		{ TEXT("Servus! Was reparieren wir heute selber?"), TEXT("Schrauben Gang drei, Rat gratis."), TEXT("Damit hält das bis zum Jüngsten Tag."), TEXT("Dank dir, und Finger weg vom Blatt."), TEXT("Erst zweimal messen, dann einmal fluchen."), TEXT("Wer Klebeband hat, braucht keinen Handwerker.") },
		{ TEXT("Hallo! Tanken, waschen oder Jause?"), TEXT("Servus, Säule zwei spinnt heute wieder."), TEXT("Gute Fahrt!"), TEXT("Passt, und nicht zu schnell."), TEXT("Nachts kommen die komischsten Kunden."), TEXT("Der Kaffee ist stark, ich warne dich.") },
		{ TEXT("Servus, was klappert?"), TEXT("Stell ihn auf die Bühne, ich schau."), TEXT("Läuft wieder wie neu."), TEXT("Dank dir, bis zum nächsten Pickerl."), TEXT("Das Geräusch macht er nur, wenn ich nicht zuhör."), TEXT("Rost ist auch nur eine Farbe.") },
		{ TEXT("Willkommen! Für Sie hab ich was ganz Besonderes."), TEXT("Probefahrt gefällig, Chef?"), TEXT("Glückwunsch, eine ausgezeichnete Wahl!"), TEXT("Sie werden staunen, wie der läuft."), TEXT("Erstbesitz, Garage, nur sonntags gefahren. Ehrlich."), TEXT("Der Lack glänzt, fragen Sie nicht nach dem Unterboden.") },
		{ TEXT("Grüß Gott, schön dass du hereinschaust."), TEXT("Tritt ein, hier ist es ruhig."), TEXT("Vergelt's Gott."), TEXT("Der Herr wird's dir danken, und die Dachdecker auch."), TEXT("Die Turmuhr geht schon wieder nach."), TEXT("Beichte ist am Samstag, Krapfen nehme ich täglich.") },
		{ TEXT("Grüß Gott im Gemeindeamt. Nummer gezogen?"), TEXT("Guten Tag, welches Formular darf's sein?"), TEXT("Gestempelt und erledigt."), TEXT("Die Gemeinde dankt."), TEXT("Für den neuen Brunnen war Geld da, fragen Sie nicht."), TEXT("Das Bauamt hat auch Gefühle.") },
		{ TEXT("Hallo, wo tut's weh?"), TEXT("Nimm Platz, ich bin gleich bei dir."), TEXT("Gute Besserung!"), TEXT("Und mehr Wasser trinken."), TEXT("Männer kommen erst, wenn der Arm schon ab ist."), TEXT("Die nächste Grippewelle kommt bestimmt.") },
		{ TEXT("Polizeiwache Bad Radau. Was ist passiert?"), TEXT("Na, Selbstanzeige oder Kaffee?"), TEXT("Ist notiert. Also der Dank."), TEXT("Sehr vorbildlich."), TEXT("Die Goaß hat immer noch keinen Ausweis."), TEXT("Falschparker werden hier persönlich begrüßt.") },
		{ TEXT("Servus Kamerad, Helm liegt bereit."), TEXT("Grüß dich, Florian sei mit dir."), TEXT("Die Wehr sagt danke!"), TEXT("Dank dir, das hilft uns sehr."), TEXT("Wasser marsch heißt nicht, dass du in der Küche üben sollst."), TEXT("Beim Fest stehen wir am Bierstand, rein dienstlich.") },
		{ TEXT("Willkommen, schauen kostet nix."), TEXT("Na, bringen oder holen?"), TEXT("Ein gutes Geschäft für uns beide."), TEXT("Beehren Sie mich wieder."), TEXT("Jedes Stück hat eine Geschichte, manche sogar eine wahre."), TEXT("Diskretion ist mein zweiter Vorname.") },
		{ TEXT("Willkommen in der Therme! Handtuch dabei?"), TEXT("Hallo, das Becken hat herrliche 34 Grad."), TEXT("Gute Erholung!"), TEXT("Danke, und bleib nicht zu lang in der Sauna."), TEXT("Bitte nicht vom Beckenrand springen."), TEXT("Der Aufguss beginnt gleich.") },
		{ TEXT("Grüß Gott, bitte leise, wir haben Unterricht."), TEXT("Schön, dass Sie uns besuchen."), TEXT("Die Kinder werden sich freuen."), TEXT("Herzlichen Dank im Namen der Klasse."), TEXT("Heute will schon wieder jemand Busfahrer werden."), TEXT("Wer hat den Schwamm versteckt?") },
	};

	bool ValidStore(int32 Which)
	{
		return Which >= 0 && Which < 19;
	}
}

bool ASTBGameMode::IsStoreOpen(int32 Which) const
{
	return !ValidStore(Which) || (WorldClockHours >= StoreTimes[Which].From && WorldClockHours < StoreTimes[Which].To);
}

FString ASTBGameMode::StoreHoursText(int32 Which) const
{
	if (!ValidStore(Which) || (StoreTimes[Which].From == 0 && StoreTimes[Which].To == 24))
	{
		return TEXT("immer offen");
	}
	return FString::Printf(TEXT("%d bis %d Uhr"), StoreTimes[Which].From, StoreTimes[Which].To);
}

const TCHAR* ASTBGameMode::StoreLine(int32 Which, int32 Kind) const
{
	return StoreTalk[ValidStore(Which) ? Which : 0][Kind * 2 + FMath::RandRange(0, 1)];
}

// Zwei blaue Lampen, die abwechselnd doppelt blitzen
AActor* ASTBGameMode::SpawnBeacon(const FVector& At, float Yaw)
{
	UWorld* World = GetWorld();
	AActor* Actor = World->SpawnActor<AActor>();
	USceneComponent* Root = NewObject<USceneComponent>(Actor);
	Actor->SetRootComponent(Root);
	Root->RegisterComponent();
	Actor->SetActorLocation(At);
	const FVector Side = FRotator(0.f, Yaw + 90.f, 0.f).Vector() * 42.f;
	for (int32 i = 0; i < 2; ++i)
	{
		const FVector Where = At + Side * (i == 0 ? 1.f : -1.f);
		UPointLightComponent* Light = NewObject<UPointLightComponent>(Actor);
		Light->SetupAttachment(Root);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetLightColor(FLinearColor(0.05f, 0.25f, 1.f));
		Light->SetAttenuationRadius(1400.f);
		Light->SetCastShadows(false);
		Light->RegisterComponent();
		Light->SetWorldLocation(Where + FVector(0.f, 0.f, 22.f));
		FBeacon Beacon;
		Beacon.Light = Light;
		Beacon.Lamp = STBShapes::Sphere(World, Where, FVector(26, 26, 22), FLinearColor(0.05f, 0.35f, 1.f), false);
		Beacon.Phase = i * 0.25f;
		Beacon.Owner = Actor;
		Beacons.Add(Beacon);
	}
	return Actor;
}

void ASTBGameMode::UpdateBeacons(float DeltaSeconds)
{
	BeaconClock += DeltaSeconds;
	for (int32 i = Beacons.Num() - 1; i >= 0; --i)
	{
		FBeacon& Beacon = Beacons[i];
		if (!Beacon.Owner.IsValid()) // Fahrzeug weg: Lampe auch
		{
			if (Beacon.Lamp.IsValid()) { Beacon.Lamp->Destroy(); }
			Beacons.RemoveAt(i);
			continue;
		}
		const float T = FMath::Frac(BeaconClock * 2.f + Beacon.Phase * 2.f);
		const bool bOn = T < 0.12f || (T > 0.2f && T < 0.32f);
		if (Beacon.Light.IsValid()) { Beacon.Light->SetIntensity(bOn ? 350.f : 0.f); }
		if (Beacon.Lamp.IsValid()) { Beacon.Lamp->SetActorScale3D(Beacon.Lamp->GetActorScale3D().GetSafeNormal() * (bOn ? 0.52f : 0.34f)); }
	}

	// Polizeiwagen fährt nach dem Einsatz wieder weg
	if (PoliceTimer > 0.f)
	{
		PoliceTimer -= DeltaSeconds;
		if (PoliceTimer <= 0.f)
		{
			for (const TWeakObjectPtr<AActor>& Part : PoliceVisuals)
			{
				if (Part.IsValid()) { Part->Destroy(); }
			}
			PoliceVisuals.Reset();
		}
	}
}
