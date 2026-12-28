#include "STBGameMode.h"
#include "STBBus.h"
#include "STBWalker.h"
#include "STBShapes.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "Engine/SkyLight.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

// Die Leute im Bus. Die Sätze stammen aus dem Konzept (Tab "Dialoge").
namespace
{
	struct FSTBFigure
	{
		const TCHAR* Name;
		bool bChild;
		FLinearColor Coat;
		const TCHAR* Talk[4];
		const TCHAR* Angry[3];
		const TCHAR* Adult[2]; // derb, nur ohne Kinder
		const TCHAR* Happy[2];
	};

	enum { Resi, Monika, Josef, Sepp, Gruber, Karl, Kevin, Mia, Tobi, Guest, Thief };

	const FSTBFigure Figures[] =
	{
		{ TEXT("Oma Resi"), false, FLinearColor(0.25f, 0.05f, 0.2f),
			{ TEXT("Fahr nicht so wild, ich hab ein Ei in der Tasche."), TEXT("Stimmt so, behalt den Knopf."), TEXT("Früher hat das drei Schilling gekostet."), TEXT("Ein kleines Achterl, für den Kreislauf.") },
			{ TEXT("Schäm dich."), TEXT("Das sag ich beim Kartenspielen."), TEXT("So redet man nicht mit alten Leuten.") },
			{ TEXT("Kruzifix noch einmal."), TEXT("Der soll sich brausen gehen.") },
			{ TEXT("Ganz der Opa."), TEXT("Das hast du schön gemacht.") } },
		{ TEXT("Mama Monika"), false, FLinearColor(0.05f, 0.2f, 0.25f),
			{ TEXT("Fahr bitte langsam."), TEXT("Bei mir zahlst du aber nicht drauf, oder?"), TEXT("Sauber ist es hier, fast."), TEXT("Hast du was gegessen?") },
			{ TEXT("Nicht in diesem Ton."), TEXT("Ich bin nicht böse, ich bin enttäuscht."), TEXT("Wie redest du mit den Leuten?") },
			{ TEXT("So ein Schmarrn, verdammter."), TEXT("Heute brauch ich einen Schnaps.") },
			{ TEXT("Ich bin stolz auf dich."), TEXT("Das erzähl ich in der Praxis.") } },
		{ TEXT("Papa Josef"), false, FLinearColor(0.06f, 0.07f, 0.09f),
			{ TEXT("Fahr du, ich schau nur."), TEXT("Da klappert was, hörst du das nicht?"), TEXT("Für das Geld krieg ich im Nachbarort zwei."), TEXT("Passt schon.") },
			{ TEXT("So nicht."), TEXT("Ich hab es dir gesagt."), TEXT("Das diskutieren wir daheim.") },
			{ TEXT("Himmelherrgott nochmal."), TEXT("Die in der Firma sind lauter Trotteln.") },
			{ TEXT("Nicht schlecht."), TEXT("Das hat Hand und Fuß.") } },
		{ TEXT("Bauer Sepp"), false, FLinearColor(0.08f, 0.2f, 0.04f),
			{ TEXT("Die Goaß fährt gratis."), TEXT("Lass das Fenster zu, die Goaß zieht's."), TEXT("Eier gegen Fahrt, ist das ein Angebot?"), TEXT("Früher war des besser.") },
			{ TEXT("Deinetwegen ist mir die Milch sauer."), TEXT("Ich rede nicht mehr mit dir, bis morgen."), TEXT("Die Goaß mag dich auch nicht.") },
			{ TEXT("Saublöde Goaß."), TEXT("Der Kranz ist ein Hund.") },
			{ TEXT("Passt wie die Faust aufs Aug, im Guten."), TEXT("Du bist kein Städtischer.") } },
		{ TEXT("Frau Gruber"), false, FLinearColor(0.45f, 0.3f, 0.35f),
			{ TEXT("Ist dieser Sitz sauber?"), TEXT("Fenster zu. Nein, auf."), TEXT("Ich zähle das Wechselgeld nach."), TEXT("Ich warte nicht gern.") },
			{ TEXT("Unerhört."), TEXT("Das hat Folgen."), TEXT("Ich kenne jemanden bei der Gemeinde.") },
			{ TEXT("Herrschaftszeiten, verdammt."), TEXT("So eine Sauerei.") },
			{ TEXT("Na gut. Ausnahmsweise war es ordentlich."), TEXT("Vielleicht komme ich wieder.") } },
		{ TEXT("Postler Karl"), false, FLinearColor(0.45f, 0.35f, 0.02f),
			{ TEXT("Laut Aushang wäre die Abfahrt jetzt."), TEXT("Ich habe das Geld passend."), TEXT("Diese Kurve nahm man früher anders."), TEXT("Darf ich den Beleg haben?") },
			{ TEXT("Das widerspricht dem Fahrplan."), TEXT("Ich reiche eine schriftliche Beschwerde ein."), TEXT("Unordnung!") },
			{ TEXT("Verdammte Zustellbasis."), TEXT("Kreuzteufel, falsch abgelegt.") },
			{ TEXT("Auf die Minute."), TEXT("Vorbildlich.") } },
		{ TEXT("Student Kevin"), false, FLinearColor(0.02f, 0.3f, 0.35f),
			{ TEXT("Studententarif, ja? Bitte."), TEXT("Hast du WLAN?"), TEXT("Ich geb dir fünf Sterne statt Trinkgeld."), TEXT("Ich steig eine Station früher aus, wegen dem Preis.") },
			{ TEXT("Nicht cool."), TEXT("Ich schreib eine Bewertung, mit Bildern."), TEXT("Okay, Boss, wörtlich.") },
			{ TEXT("Alter, what the fuck."), TEXT("Scheiß Akku.") },
			{ TEXT("Ehrenmensch."), TEXT("Das ist wild gut.") } },
		{ TEXT("Mia"), true, FLinearColor(0.6f, 0.1f, 0.2f),
			{ TEXT("Sind wir bald da?"), TEXT("Ich sitz ganz vorne."), TEXT("Hup einmal!"), TEXT("Mein Taschengeld sind 2 Euro, reicht das?") },
			{ TEXT("Das sag ich meiner Mama."), TEXT("Du bist gemein."), TEXT("Das ist unfair!") },
			{ TEXT(""), TEXT("") },
			{ TEXT("Du bist voll okay."), TEXT("Bester Bus!") } },
		{ TEXT("Schulbub Tobi"), true, FLinearColor(0.05f, 0.15f, 0.6f),
			{ TEXT("Ich hab die Hausübung im Bus gemacht."), TEXT("Darf ich lenken?"), TEXT("Mein Jausenbrot ist weg. Ah, da."), TEXT("Wie schnell kann der Bus?") },
			{ TEXT("Selber!"), TEXT("Bäääh!"), TEXT("Das sag ich meiner Lehrerin.") },
			{ TEXT(""), TEXT("") },
			{ TEXT("Cool!"), TEXT("Bester Fahrer!") } },
		{ TEXT("Fahrgast"), false, FLinearColor(0.2f, 0.2f, 0.2f),
			{ TEXT("Schönes Wetter heute."), TEXT("Halten Sie beim Wirtshaus?"), TEXT("Der Bus war auch schon einmal pünktlicher."), TEXT("Ich steig eh bald aus.") },
			{ TEXT("Selber Trottel!"), TEXT("Das meld ich der Gemeinde!"), TEXT("Dein Opa war höflicher!") },
			{ TEXT("Für das Geld auch noch frech, verdammt?"), TEXT("So ein Sauhaufen.") },
			{ TEXT("Danke fürs Fahren."), TEXT("Passt.") } },
		{ TEXT("Ein Fremder"), false, FLinearColor(0.03f, 0.03f, 0.03f),
			{ TEXT("Ich bin nur auf der Durchreise."), TEXT("Schaun Sie auf die Straße."), TEXT("Volle Taschen hier, äh, voller Bus."), TEXT("Ich kenn hier niemanden.") },
			{ TEXT("Vorsicht."), TEXT("Das merk ich mir."), TEXT("Schau woanders hin.") },
			{ TEXT("Schleich dich."), TEXT("Halt den Mund, Chauffeur.") },
			{ TEXT("Danke."), TEXT("Hm.") } },
	};

	const TCHAR* Pick(const TCHAR* const* Lines, int32 Count)
	{
		return Lines[FMath::RandRange(0, Count - 1)];
	}
}

ASTBGameMode::ASTBGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork; // nach der Kamera, damit die Hand ruhig bleibt
	DefaultPawnClass = ASTBBus::StaticClass();
}

APawn* ASTBGameMode::SpawnDefaultPawnFor_Implementation(AController* NewPlayer, AActor* StartSpot)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return GetWorld()->SpawnActor<APawn>(ASTBBus::StaticClass(), FVector(0.f, 200.f, 155.f), FRotator::ZeroRotator, Params);
}

void ASTBGameMode::StartPlay()
{
	SpawnLight();
	BuildTown();
	BuildWorkshop();
	BuildHands();
	Super::StartPlay();
}

void ASTBGameMode::SpawnLight()
{
	UWorld* World = GetWorld();

	// Drehung erst nach dem Spawnen setzen: die Lichtklasse bringt eine eigene Grunddrehung mit,
	// sonst scheint die Sonne fast senkrecht und alle Wände bleiben schwarz.
	ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>();
	Sun->GetLightComponent()->SetMobility(EComponentMobility::Movable);
	Sun->SetActorRotation(FRotator(-40.f, 30.f, 0.f));
	if (UDirectionalLightComponent* SunLight = Cast<UDirectionalLightComponent>(Sun->GetLightComponent()))
	{
		SunLight->ForwardShadingPriority = 1;
		SunLight->MarkRenderStateDirty();
	}

	// Zwei schwache Aufhell-Lichter ohne Schatten für die Seiten, die von der Sonne wegschauen.
	for (const float Yaw : { 150.f, 270.f })
	{
		ADirectionalLight* Fill = World->SpawnActor<ADirectionalLight>();
		Fill->GetLightComponent()->SetMobility(EComponentMobility::Movable);
		Fill->SetActorRotation(FRotator(-20.f, Yaw, 0.f));
		Fill->GetLightComponent()->SetCastShadows(false);
		Fill->GetLightComponent()->SetIntensity(2.f);
	}

	World->SpawnActor<ASkyAtmosphere>();

	ASkyLight* Sky = World->SpawnActor<ASkyLight>();
	Sky->GetLightComponent()->SetMobility(EComponentMobility::Movable);
	Sky->GetLightComponent()->bRealTimeCapture = true;
	Sky->GetLightComponent()->MarkRenderStateDirty();
	Sky->GetLightComponent()->RecaptureSky();
}

void ASTBGameMode::BuildTown()
{
	UWorld* World = GetWorld();
	const FLinearColor Grass(0.05f, 0.18f, 0.03f);
	const FLinearColor Road(0.03f, 0.03f, 0.035f);

	// Boden knapp unter dem Bus, Straßen als flache Platten ohne Kollision
	STBShapes::Box(World, FVector(6000, 6000, -55), FVector(30000, 30000, 100), Grass);
	const float Side = 12000.f;
	STBShapes::Box(World, FVector(Side / 2, 0, -3), FVector(Side + 900, 900, 2), Road, false);
	STBShapes::Box(World, FVector(Side / 2, Side, -3), FVector(Side + 900, 900, 2), Road, false);
	STBShapes::Box(World, FVector(0, Side / 2, -2), FVector(900, Side + 900, 2), Road, false);
	STBShapes::Box(World, FVector(Side, Side / 2, -2), FVector(900, Side + 900, 2), Road, false);

	// Häuser entlang der Straßen, innen und außen
	FRandomStream Random(1961);
	const FLinearColor Walls[] = { FLinearColor(0.7f, 0.55f, 0.25f), FLinearColor(0.6f, 0.6f, 0.55f), FLinearColor(0.45f, 0.15f, 0.1f), FLinearColor(0.2f, 0.3f, 0.45f) };
	for (float P = 2000.f; P <= Side - 2000.f; P += 1600.f)
	{
		for (const float Edge : { -1400.f, 1400.f, Side - 1400.f, Side + 1400.f })
		{
			const float H = Random.FRandRange(400.f, 800.f);
			STBShapes::Box(World, FVector(P, Edge, H / 2), FVector(900, 700, H), Walls[Random.RandRange(0, 3)]);
			const float H2 = Random.FRandRange(400.f, 800.f);
			STBShapes::Box(World, FVector(Edge, P, H2 / 2), FVector(700, 900, H2), Walls[Random.RandRange(0, 3)]);
		}
	}

	Stops = {
		{ TEXT("Hauptplatz"), FVector(5000, 0, 0) },
		{ TEXT("Wirtshaus"), FVector(Side, 6000, 0) },
		{ TEXT("Schule"), FVector(6000, Side, 0) },
		{ TEXT("Gewerbegebiet"), FVector(0, 6000, 0) },
	};
	for (int32 i = 0; i < Stops.Num(); ++i)
	{
		// Haltestellenschild am Straßenrand
		const FVector Sign = Stops[i].Location + FVector(0, 0, 150) + (i % 2 == 0 ? FVector(0, 600, 0) : FVector(600, 0, 0));
		STBShapes::Box(World, Sign, FVector(20, 20, 300), FLinearColor(0.3f, 0.3f, 0.3f), false);
		STBShapes::Box(World, Sign + FVector(0, 0, 170), FVector(80, 80, 60), FLinearColor(0.9f, 0.7f, 0.0f), false);
		AddWaiting(i, 2);
	}
}

// Mitte des Werkstatthofs, hinter dem Startpunkt
static const FVector WorkshopYard(-2400.f, 0.f, 0.f);

void ASTBGameMode::BuildWorkshop()
{
	UWorld* World = GetWorld();
	const FLinearColor Road(0.03f, 0.03f, 0.035f);
	const FLinearColor Blue(0.03f, 0.12f, 0.35f);
	const FLinearColor Yellow(0.9f, 0.6f, 0.0f);

	STBShapes::Box(World, FVector(-600, 0, -2), FVector(1400, 900, 2), Road, false);
	STBShapes::Box(World, WorkshopYard + FVector(0, 0, -1), FVector(2400, 2400, 2), FLinearColor(0.08f, 0.08f, 0.08f), false);
	STBShapes::Box(World, FVector(-4100, 0, 300), FVector(900, 2000, 600), Blue);
	STBShapes::Box(World, FVector(-3640, 0, 190), FVector(20, 700, 380), FLinearColor(0.01f, 0.01f, 0.01f), false); // Tor
	STBShapes::Box(World, FVector(-3630, 0, 480), FVector(20, 1200, 120), Yellow, false);                           // Schild
}

void ASTBGameMode::UpdateBreakdown(float DeltaSeconds, APlayerController* PC, ASTBBus* Bus)
{
	const bool bStanding = FMath::Abs(Bus->GetSpeed()) < 5.f;

	if (!Bus->IsBroken())
	{
		const bool bByDistance = Bus->GetDrivenDistance() > NextBreakdown && Bus->GetSpeed() > 300.f;
		if (bByDistance || PC->WasInputKeyJustPressed(EKeys::P)) // P: Panne zum Testen
		{
			Bus->SetBroken(true);
			BoltsDone = 0;
			Turns = 0;
		}
		GEngine->AddOnScreenDebugMessage(3, 0.f, FColor::White, TEXT(""));
		return;
	}

	const FVector ToYard = WorkshopYard - Bus->GetActorLocation();
	FString Text;

	if (ToYard.Size2D() < 1100.f && bStanding)
	{
		Text = TEXT("WERKSTATT. F: Aussteigen und selber reparieren. Oder 2: Mechaniker, 40 Euro.");
		if (PC->WasInputKeyJustPressed(EKeys::F))
		{
			LeaveBus(PC, Bus);
		}
		else if (PC->WasInputKeyJustPressed(EKeys::Two))
		{
			Money -= 40;
			FinishRepair(Bus);
			Text = TEXT("");
		}
	}
	else
	{
		const float Ahead = FVector::DotProduct(ToYard, Bus->GetActorForwardVector());
		const float Side = FVector::DotProduct(ToYard, Bus->GetActorRightVector());
		const TCHAR* Direction = FMath::Abs(Ahead) > FMath::Abs(Side) ? (Ahead > 0 ? TEXT("vor dir") : TEXT("hinter dir")) : (Side > 0 ? TEXT("rechts") : TEXT("links"));
		Text = FString::Printf(TEXT("PANNE! Nur noch Schritttempo. Werkstatt: %d m, %s. Oder stehen bleiben und T: Abschleppen, 30 Euro."), static_cast<int32>(ToYard.Size2D() / 100.0), Direction);
		if (bStanding && PC->WasInputKeyJustPressed(EKeys::T))
		{
			Money -= 30;
			Bus->TowTo(WorkshopYard + FVector(0, 0, 155), 0.f); // Schnauze zur Ausfahrt
		}
	}

	GEngine->AddOnScreenDebugMessage(3, 0.f, FColor::Orange, Text);
}

void ASTBGameMode::FinishRepair(ASTBBus* Bus)
{
	Bus->SetBroken(false);
	NextBreakdown = Bus->GetDrivenDistance() + FMath::FRandRange(60000.f, 100000.f);
	GEngine->AddOnScreenDebugMessage(4, 5.f, FColor::Green, TEXT("Repariert. Der Bus läuft wieder."));
}

void ASTBGameMode::LeaveBus(APlayerController* PC, ASTBBus* Bus)
{
	// Vorne rechts bei der Tür aussteigen
	FVector Spot = Bus->GetActorTransform().TransformPosition(FVector(320.f, 240.f, 0.f));
	Spot.Z = 90.f;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ASTBWalker* Walker = GetWorld()->SpawnActor<ASTBWalker>(ASTBWalker::StaticClass(), Spot, FRotator(0.f, Bus->GetActorRotation().Yaw + 180.f, 0.f), Params);
	if (!Walker)
	{
		return;
	}
	Walker->Obstacle = Bus;
	if (!Bus->IsDoorOpen())
	{
		Bus->ToggleDoor();
	}
	Bus->SetEngineOpen(Bus->IsBroken());
	for (int32 i = 0; i < ASTBBus::BoltCount; ++i)
	{
		Bus->SetBoltColor(i, i == BoltsDone ? FLinearColor(0.9f, 0.05f, 0.0f) : i < BoltsDone ? FLinearColor(0.05f, 0.6f, 0.05f) : FLinearColor(0.4f, 0.4f, 0.4f));
	}
	Bus->SetWrench(Bus->IsBroken() ? BoltsDone : -1, Turns);
	GEngine->AddOnScreenDebugMessage(2, 0.f, FColor::White, TEXT(""));
	PC->Possess(Walker);
}

void ASTBGameMode::EnterBus(APlayerController* PC, ASTBWalker* Walker, ASTBBus* Bus)
{
	Bus->SetEngineOpen(false);
	if (Bus->IsDoorOpen())
	{
		Bus->ToggleDoor();
	}
	PC->Possess(Bus);
	Walker->Destroy();
}

void ASTBGameMode::UpdateOnFoot(APlayerController* PC, ASTBWalker* Walker, ASTBBus* Bus)
{
	const FTransform BusTransform = Bus->GetActorTransform();
	const FVector Here = Walker->GetActorLocation();
	const FVector Engine = BusTransform.TransformPosition(FVector(-460.f, 0.f, -60.f));
	const FVector Door = BusTransform.TransformPosition(FVector(320.f, 140.f, 0.f));

	const bool bAtEngine = Bus->IsBroken() && FVector::Dist2D(Here, Engine) < 260.f;
	Walker->SetCloseUp(bAtEngine, BusTransform.TransformPosition(FVector(-700.f, 0.f, -10.f)), Engine);

	if (bAtEngine != bCloseUp)
	{
		// Am Motor braucht man den Mauszeiger zum Klicken.
		bCloseUp = bAtEngine;
		PC->bShowMouseCursor = bAtEngine;
		if (bAtEngine)
		{
			FInputModeGameAndUI Mode;
			Mode.SetHideCursorDuringCapture(false);
			PC->SetInputMode(Mode);
		}
		else
		{
			PC->SetInputMode(FInputModeGameOnly());
		}
	}

	FString Text;
	if (bAtEngine)
	{
		Text = FString::Printf(TEXT("Klick 3-mal auf die ROTE Schraube, dann die nächste. Fertig: %d von %d. S: zurücktreten."), BoltsDone, ASTBBus::BoltCount);
		FVector Origin, Direction;
		if (PC->WasInputKeyJustPressed(EKeys::LeftMouseButton) && PC->DeprojectMousePositionToWorld(Origin, Direction))
		{
			if (FMath::PointDistToLine(Bus->GetBoltLocation(BoltsDone), Direction, Origin) < 20.f)
			{
				Walker->Swing();
				if (++Turns >= 3)
				{
					Turns = 0;
					Bus->SetBoltColor(BoltsDone, FLinearColor(0.05f, 0.6f, 0.05f));
					++BoltsDone;
					if (BoltsDone >= ASTBBus::BoltCount)
					{
						Money -= 10; // Ersatzteil
						FinishRepair(Bus);
					}
					else
					{
						Bus->SetBoltColor(BoltsDone, FLinearColor(0.9f, 0.05f, 0.0f));
					}
				}
				Bus->SetWrench(Bus->IsBroken() ? BoltsDone : -1, Turns);
			}
		}
	}
	else if (Bus->IsBroken())
	{
		Text = TEXT("Zu Fuß: W/S gehen, A/D drehen. Geh nach hinten zum Motor.");
	}
	else
	{
		Text = TEXT("Alles repariert (Ersatzteil 10 Euro). Geh vorne rechts zur Tür und drück F.");
		if (FVector::Dist2D(Here, Door) < 220.f && PC->WasInputKeyJustPressed(EKeys::F))
		{
			GEngine->AddOnScreenDebugMessage(3, 0.f, FColor::Orange, TEXT(""));
			EnterBus(PC, Walker, Bus);
			return;
		}
	}
	GEngine->AddOnScreenDebugMessage(1, 0.f, FColor::Yellow, TEXT(""));
	GEngine->AddOnScreenDebugMessage(3, 0.f, FColor::Orange, Text);
}

void ASTBGameMode::BuildHands()
{
	UWorld* World = GetWorld();
	const FLinearColor Skin(0.65f, 0.35f, 0.22f);
	// Hand mit ausgestrecktem Mittelfinger
	HandParts.Add(STBShapes::Box(World, FVector::ZeroVector, FVector(3, 8, 7), Skin, false));
	HandParts.Add(STBShapes::Box(World, FVector::ZeroVector, FVector(2, 1.8f, 8), Skin, false));
	HandParts.Add(STBShapes::Box(World, FVector::ZeroVector, FVector(3, 1.8f, 2.5f), Skin, false));
	HandParts.Add(STBShapes::Box(World, FVector::ZeroVector, FVector(3, 1.8f, 2.5f), Skin, false));
	// Tschick: Papier, Glut und drei Rauchwölkchen
	CigaretteParts.Add(STBShapes::Box(World, FVector::ZeroVector, FVector(7, 0.8f, 0.8f), FLinearColor(0.8f, 0.8f, 0.75f), false));
	CigaretteParts.Add(STBShapes::Box(World, FVector::ZeroVector, FVector(1.2f, 0.9f, 0.9f), FLinearColor(1.0f, 0.15f, 0.0f), false));
	for (int32 i = 0; i < 3; ++i)
	{
		CigaretteParts.Add(STBShapes::Box(World, FVector::ZeroVector, FVector(1.5f, 1.5f, 1.5f), FLinearColor(0.5f, 0.5f, 0.5f), false));
	}
	for (AActor* Part : HandParts) { Part->SetActorHiddenInGame(true); }
	for (AActor* Part : CigaretteParts) { Part->SetActorHiddenInGame(true); }
}

int32 ASTBGameMode::RiderAt(int32 Seat) const
{
	return Riders.IndexOfByPredicate([Seat](const FSTBRider& R) { return R.Seat == Seat; });
}

int32 ASTBGameMode::FindFigure(int32 Figure) const
{
	return Riders.IndexOfByPredicate([Figure](const FSTBRider& R) { return R.Figure == Figure; });
}

bool ASTBGameMode::HasKids() const
{
	return Riders.ContainsByPredicate([](const FSTBRider& R) { return Figures[R.Figure].bChild; });
}

void ASTBGameMode::AddRuf(int32 Amount)
{
	Ruf = FMath::Clamp(Ruf + Amount, 0, 100);
	GEngine->AddOnScreenDebugMessage(7, 4.f, Amount > 0 ? FColor::Green : FColor::Red, FString::Printf(TEXT("Ruf %s%d (jetzt %d)"), Amount > 0 ? TEXT("+") : TEXT(""), Amount, Ruf));
}

bool ASTBGameMode::AddRider(int32 Figure, int32 From)
{
	for (int32 Seat = 0; Seat < ASTBBus::SeatCount; ++Seat)
	{
		if (RiderAt(Seat) == INDEX_NONE)
		{
			FSTBRider Rider;
			Rider.Figure = Figure;
			Rider.From = From;
			Rider.Seat = Seat;
			Riders.Add(Rider);
			if (Figure == Sepp)
			{
				bGoatLoose = true;
				GoatTime = 0.f;
			}
			if (Figure == Thief)
			{
				bStolen = false;
				TheftTime = 10.f;
			}
			return true;
		}
	}
	return false; // Bus voll
}

void ASTBGameMode::Board(int32 StopIndex)
{
	FSTBStop& Stop = Stops[StopIndex];
	const bool bSchool = StopIndex == 2;
	bool bSomeoneBoarded = false;
	while (Stop.Waiting.Num() > 0 && Riders.Num() < ASTBBus::SeatCount)
	{
		int32 Figure = Guest;
		if (bSchool)
		{
			Figure = FindFigure(Mia) == INDEX_NONE ? Mia : Tobi;
		}
		else if (!bSeppSeen)
		{
			Figure = Sepp; // der Bauer mit der Goaß steigt gleich am Anfang ein
			bSeppSeen = true;
		}
		else
		{
			TArray<int32> Free;
			for (int32 Candidate = Resi; Candidate <= Kevin; ++Candidate)
			{
				if (FindFigure(Candidate) == INDEX_NONE)
				{
					Free.Add(Candidate);
				}
			}
			if (Free.Num() > 0)
			{
				Figure = Free[FMath::RandRange(0, Free.Num() - 1)];
			}
		}
		// Ab dem dritten Fahrgast kann ein Dieb dabei sein.
		if (!bSchool && Boarded >= 2 && FindFigure(Thief) == INDEX_NONE && FMath::FRand() < 0.25f)
		{
			Figure = Thief;
		}
		AddRider(Figure, StopIndex);
		++Boarded;
		bSomeoneBoarded = true;
		const TWeakObjectPtr<AActor> Person = Stop.Waiting.Pop();
		if (Person.IsValid())
		{
			Person->Destroy();
		}
	}
	if (bSomeoneBoarded)
	{
		// Guter Ruf bringt mehr Leute.
		AddWaiting((StopIndex + 2) % Stops.Num(), Ruf < 30 ? 1 : Ruf >= 70 ? 3 : 2);
	}
}

void ASTBGameMode::Arrive(int32 StopIndex)
{
	int32 Paid = 0;
	int32 Tips = 0;
	FString Thanks;
	for (int32 i = Riders.Num() - 1; i >= 0; --i)
	{
		if (Riders[i].From == StopIndex || Riders[i].Figure == Thief)
		{
			continue;
		}
		++Paid;
		if (Riders[i].Mood >= 4)
		{
			++Tips;
			Thanks = FString::Printf(TEXT("%s: %s"), Figures[Riders[i].Figure].Name, Pick(Figures[Riders[i].Figure].Happy, 2));
		}
		Riders.RemoveAt(i);
	}
	Money += Paid * 3 + Tips;
	if (Paid > 0)
	{
		AddRuf(1);
	}
	if (Tips > 0)
	{
		GEngine->AddOnScreenDebugMessage(6, 5.f, FColor::Green, FString::Printf(TEXT("%s  (Trinkgeld %d Euro)"), *Thanks, Tips));
	}
	Board(StopIndex);
}

void ASTBGameMode::Annoy(int32 RiderIndex, int32 Amount)
{
	if (!Riders.IsValidIndex(RiderIndex) || Riders[RiderIndex].bLeaving)
	{
		return;
	}
	Riders[RiderIndex].Mood = FMath::Max(0, Riders[RiderIndex].Mood - Amount);
	if (Riders[RiderIndex].Mood == 0 && Riders[RiderIndex].Figure != Thief)
	{
		Riders[RiderIndex].bLeaving = true;
		GEngine->AddOnScreenDebugMessage(9, 7.f, FColor::Red, FString::Printf(TEXT("%s: Mir reicht's, ich steig aus! Mach die Tür auf!"), Figures[Riders[RiderIndex].Figure].Name));
		AddRuf(-3);
	}
}

void ASTBGameMode::UpdateRiders(float DeltaSeconds, APlayerController* PC, ASTBBus* Bus)
{
	// Vollbremsung: alle kippen nach vorne.
	const float Now = FMath::Abs(Bus->GetSpeed());
	JoltCooldown = FMath::Max(0.f, JoltCooldown - DeltaSeconds);
	if (JoltCooldown <= 0.f && PrevSpeed > 400.f && (PrevSpeed - Now) > 450.f * DeltaSeconds)
	{
		JoltCooldown = 4.f;
		Bus->Jolt();
		if (Riders.Num() > 0)
		{
			const int32 i = FMath::RandRange(0, Riders.Num() - 1);
			GEngine->AddOnScreenDebugMessage(6, 4.f, FColor::Green, FString::Printf(TEXT("%s: Hoppla! Pass doch auf!"), Figures[Riders[i].Figure].Name));
			Annoy(i, 1);
		}
	}
	PrevSpeed = Now;

	// I: Dieb zum Testen
	if (PC->WasInputKeyJustPressed(EKeys::I) && FindFigure(Thief) == INDEX_NONE && AddRider(Thief, -1))
	{
		TheftTime = 3.f;
	}

	const int32 ThiefIndex = FindFigure(Thief);
	if (ThiefIndex != INDEX_NONE && !bStolen)
	{
		TheftTime -= DeltaSeconds;
		const int32 Victim = Riders.IndexOfByPredicate([](const FSTBRider& R) { return R.Figure != Thief && !Figures[R.Figure].bChild; });
		if (TheftTime <= 0.f && Victim != INDEX_NONE)
		{
			bStolen = true;
			Bus->Upset(Riders[Victim].Seat);
			GEngine->AddOnScreenDebugMessage(9, 10.f, FColor::Red, FString::Printf(TEXT("%s: Meine Geldbörse ist weg! Der mit der schwarzen Haube war's! (stehen bleiben, G, hingehen, E)"), Figures[Riders[Victim].Figure].Name));
		}
	}

	// Offene Tür: wer genug hat, geht. Ein Dieb mit Beute auch.
	if (Bus->IsDoorOpen())
	{
		for (int32 i = Riders.Num() - 1; i >= 0; --i)
		{
			if (Riders[i].Figure == Thief && bStolen)
			{
				Riders.RemoveAt(i);
				bStolen = false;
				GEngine->AddOnScreenDebugMessage(9, 6.f, FColor::Red, TEXT("Der Dieb ist mit der Geldbörse entwischt."));
				AddRuf(-5);
			}
			else if (Riders[i].bLeaving)
			{
				Riders.RemoveAt(i);
			}
		}
	}

	// Die Goaß spaziert durch den Gang, bis man sie einfängt.
	const int32 SeppIndex = FindFigure(Sepp);
	if (SeppIndex == INDEX_NONE)
	{
		bGoatLoose = false;
		Bus->SetGoat(false, 0.f, 0.f, 0.f);
	}
	else if (bGoatLoose)
	{
		GoatTime += DeltaSeconds;
		GoatX = -100.f + 240.f * FMath::Sin(GoatTime * 0.35f);
		Bus->SetGoat(true, GoatX, 0.f, FMath::Cos(GoatTime * 0.35f) >= 0.f ? 0.f : 180.f);
	}
	else
	{
		const FVector At = Bus->GetSeatOffset(Riders[SeppIndex].Seat);
		Bus->SetGoat(true, At.X, At.Y * 0.55f, 0.f);
	}

	// Sitze anzeigen
	TArray<FSTBSeat> Shown;
	Shown.SetNum(ASTBBus::SeatCount);
	for (const FSTBRider& Rider : Riders)
	{
		FSTBSeat& Seat = Shown[Rider.Seat];
		Seat.bUsed = true;
		Seat.bChild = Figures[Rider.Figure].bChild;
		Seat.bCap = Rider.Figure == Thief && bStolen;
		Seat.Coat = Figures[Rider.Figure].Coat;
	}
	Bus->SetPassengers(Shown);
}

void ASTBGameMode::UpdateGestures(float DeltaSeconds, APlayerController* PC, ASTBBus* Bus, ASTBWalker* Walker)
{
	const bool bKids = HasKids();
	const bool bInBus = !Walker || Walker->IsInside();

	// Wen erwischt es? Zu Fuß den Fahrgast vor einem, am Steuer irgendeinen.
	int32 Target = INDEX_NONE;
	if (bInBus && Riders.Num() > 0)
	{
		if (Walker)
		{
			float Best = 220.f;
			for (int32 i = 0; i < Riders.Num(); ++i)
			{
				const FVector At = Bus->GetActorTransform().TransformPosition(Bus->GetSeatOffset(Riders[i].Seat));
				const float Distance = FVector::Dist2D(Walker->GetActorLocation() + Walker->GetActorForwardVector() * 80.f, At);
				if (Distance < Best)
				{
					Best = Distance;
					Target = i;
				}
			}
		}
		else
		{
			Target = FMath::RandRange(0, Riders.Num() - 1);
		}
	}

	FString Said;
	FString Answer;
	int32 Speaker = Target;
	int32 Hurt = 0;
	auto Complaint = [bKids](const FSTBFigure& Who)
	{
		return FString((!bKids && FMath::RandBool()) ? Pick(Who.Adult, 2) : Pick(Who.Angry, 3));
	};

	AnnounceCooldown = FMath::Max(0.f, AnnounceCooldown - DeltaSeconds);
	if (PC->WasInputKeyJustPressed(EKeys::B))
	{
		const TCHAR* Rough[] = { TEXT("Setz di nieder, du Dillo!"), TEXT("Du Vollkoffer!"), TEXT("Schleich di, du Gfrast!"), TEXT("Halt die Pappn, du Wappler!"), TEXT("Geh scheißen!") };
		const TCHAR* Mild[] = { TEXT("Ruhe auf den billigen Plätzen!"), TEXT("Na servas, so ein Benehmen!"), TEXT("Jetzt reicht's aber!") };
		Said = bKids ? Pick(Mild, 3) : Pick(Rough, 5);
		if (Target != INDEX_NONE)
		{
			Answer = Complaint(Figures[Riders[Target].Figure]);
			Hurt = bKids ? 1 : 2;
		}
	}
	else if (PC->WasInputKeyJustPressed(EKeys::M) && FingerTime <= 0.f)
	{
		FingerTime = 2.f;
		bIndexFinger = bKids && bInBus;
		if (bIndexFinger)
		{
			Said = TEXT("Du du du!");
		}
		if (Target != INDEX_NONE)
		{
			Answer = bIndexFinger ? FString(TEXT("Ja, ja, schon gut.")) : Complaint(Figures[Riders[Target].Figure]);
			Hurt = bIndexFinger ? 0 : 2;
		}
	}
	else if (PC->WasInputKeyJustPressed(EKeys::R) && SmokingTime <= 0.f)
	{
		if (bKids && bInBus)
		{
			Said = TEXT("Nein, nicht vor den Kindern.");
		}
		else
		{
			SmokingTime = 6.f;
			if (bInBus && Riders.Num() > 0)
			{
				Answer = TEXT("Hust! Im Bus ist Rauchverbot!");
				Speaker = Target != INDEX_NONE ? Target : 0;
				AddRuf(-1);
				for (int32 i = 0; i < Riders.Num(); ++i)
				{
					Annoy(i, 1);
				}
			}
		}
	}
	else if (PC->WasInputKeyJustPressed(EKeys::N) && bInBus && AnnounceCooldown <= 0.f)
	{
		AnnounceCooldown = 30.f;
		Said = TEXT("Liebe Fahrgäste, bitte Ruhe bewahren. Wir sind gleich da. (Durchsage)");
		for (FSTBRider& Rider : Riders)
		{
			Rider.Mood = FMath::Min(5, Rider.Mood + 1);
		}
	}

	if (!Said.IsEmpty())
	{
		GEngine->AddOnScreenDebugMessage(5, 4.f, FColor::Cyan, FString::Printf(TEXT("Du: %s"), *Said));
	}
	if (!Answer.IsEmpty() && Riders.IsValidIndex(Speaker))
	{
		Bus->Upset(Riders[Speaker].Seat);
		GEngine->AddOnScreenDebugMessage(6, 4.f, FColor::Green, FString::Printf(TEXT("%s: %s"), Figures[Riders[Speaker].Figure].Name, *Answer));
		if (Hurt > 0)
		{
			AddRuf(-1);
			Annoy(Speaker, Hurt);
		}
	}

	// Hand und Tschick vor die Kamera setzen
	const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
	const FRotator View = PC->PlayerCameraManager->GetCameraRotation();
	const FRotationMatrix Axes(View);
	const FVector Ahead = Axes.GetUnitAxis(EAxis::X);
	const FVector Right = Axes.GetUnitAxis(EAxis::Y);
	const FVector Up = Axes.GetUnitAxis(EAxis::Z);

	FingerTime = FMath::Max(0.f, FingerTime - DeltaSeconds);
	const FVector Palm = Eye + Ahead * 45.f + Right * 14.f - Up * 9.f;
	// Mittelfinger in der Mitte, Zeigefinger daneben (und er wackelt)
	const FVector Wag = bIndexFinger ? Right * FMath::Sin(FingerTime * 14.f) * 1.5f : FVector::ZeroVector;
	const FVector LongFinger = bIndexFinger ? Up * 7.f - Right * 2.5f + Wag : Up * 7.f;
	const FVector StubA = bIndexFinger ? Up * 4.f : Up * 4.f - Right * 2.5f;
	const FVector HandOffsets[] = { FVector::ZeroVector, LongFinger, StubA, Up * 4.f + Right * 2.5f };
	for (int32 i = 0; i < HandParts.Num(); ++i)
	{
		HandParts[i]->SetActorHiddenInGame(FingerTime <= 0.f);
		HandParts[i]->SetActorLocationAndRotation(Palm + HandOffsets[i], View);
	}

	SmokingTime = FMath::Max(0.f, SmokingTime - DeltaSeconds);
	const FVector Mouth = Eye + Ahead * 30.f + Right * 5.f - Up * 9.f;
	for (int32 i = 0; i < CigaretteParts.Num(); ++i)
	{
		CigaretteParts[i]->SetActorHiddenInGame(SmokingTime <= 0.f);
		FVector At = Mouth;
		if (i == 1)
		{
			At += Ahead * 4.f;
		}
		else if (i >= 2)
		{
			const float Age = FMath::Frac(SmokingTime * 0.5f + i / 3.f);
			At += Ahead * (6.f + (1.f - Age) * 8.f) + Up * (1.f - Age) * 12.f;
		}
		CigaretteParts[i]->SetActorLocationAndRotation(At, View);
	}
}

void ASTBGameMode::StandUp(APlayerController* PC, ASTBBus* Bus)
{
	FVector Spot = Bus->GetActorTransform().TransformPosition(FVector(230.f, 0.f, 0.f));
	Spot.Z = Bus->GetActorLocation().Z + 20.f; // Fußboden plus halbe Körpergröße
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	// Blick nach hinten zu den Fahrgästen
	ASTBWalker* Walker = GetWorld()->SpawnActor<ASTBWalker>(ASTBWalker::StaticClass(), Spot, FRotator(0.f, Bus->GetActorRotation().Yaw + 180.f, 0.f), Params);
	if (!Walker)
	{
		return;
	}
	Bus->SetInterior(true);
	ChoiceTime = 0.f;
	PC->Possess(Walker);
	Walker->SetInside(Bus);
	GEngine->AddOnScreenDebugMessage(2, 0.f, FColor::White, TEXT(""));
}

void ASTBGameMode::UpdateInside(APlayerController* PC, ASTBWalker* Walker, ASTBBus* Bus)
{
	const FTransform BusTransform = Bus->GetActorTransform();
	const FVector Local = BusTransform.InverseTransformPosition(Walker->GetActorLocation());
	const FVector Ahead = Walker->GetActorLocation() + Walker->GetActorForwardVector() * 80.f;
	const bool bKids = HasKids();

	// Wer steht vor mir?
	int32 Target = INDEX_NONE;
	float Best = 220.f;
	for (int32 i = 0; i < Riders.Num(); ++i)
	{
		const float Distance = FVector::Dist2D(Ahead, BusTransform.TransformPosition(Bus->GetSeatOffset(Riders[i].Seat)));
		if (Distance < Best)
		{
			Best = Distance;
			Target = i;
		}
	}
	const bool bAtGoat = bGoatLoose && FVector::Dist2D(Walker->GetActorLocation(), BusTransform.TransformPosition(FVector(GoatX, 0.f, 0.f))) < 140.f;

	FString Look = TEXT("Niemand vor dir.");
	if (bAtGoat)
	{
		Look = TEXT("Die Goaß! E: einfangen.");
	}
	else if (Target != INDEX_NONE)
	{
		const int32 Mood = Riders[Target].Mood;
		Look = FString::Printf(TEXT("Vor dir: %s (%s). E: reden."), Figures[Riders[Target].Figure].Name, Riders[Target].bLeaving ? TEXT("will raus") : Mood >= 4 ? TEXT("gut drauf") : Mood >= 2 ? TEXT("geht so") : TEXT("grantig"));
	}
	GEngine->AddOnScreenDebugMessage(1, 0.f, FColor::Yellow, FString::Printf(TEXT("Im Bus: W/S gehen, A/D drehen, G hinsetzen (vorne). B schimpfen, M Finger, R rauchen, N Durchsage.   Ruf: %d"), Ruf));
	GEngine->AddOnScreenDebugMessage(3, 0.f, FColor::White, Look);

	if (PC->WasInputKeyJustPressed(EKeys::E))
	{
		if (bAtGoat)
		{
			bGoatLoose = false;
			GEngine->AddOnScreenDebugMessage(6, 4.f, FColor::Green, TEXT("Bauer Sepp: Passt wie die Faust aufs Aug, im Guten."));
			AddRuf(3);
		}
		else if (Target != INDEX_NONE && Riders[Target].Figure == Thief && bStolen)
		{
			Riders.RemoveAt(Target);
			bStolen = false;
			Money += 5;
			ChoiceTime = 0.f;
			GEngine->AddOnScreenDebugMessage(9, 6.f, FColor::Green, TEXT("Erwischt! Die Geldbörse ist wieder da, 5 Euro Finderlohn. Der Dieb fliegt raus."));
			AddRuf(5);
			return;
		}
		else if (Target != INDEX_NONE && !Riders[Target].bLeaving)
		{
			const FSTBFigure& Who = Figures[Riders[Target].Figure];
			ChoiceSeat = Riders[Target].Seat;
			ChoiceTime = 12.f;
			GEngine->AddOnScreenDebugMessage(6, 8.f, FColor::Green, FString::Printf(TEXT("%s: %s"), Who.Name, Pick(Who.Talk, 4)));
		}
	}

	// Antwort wählen
	ChoiceTime -= GetWorld()->GetDeltaSeconds();
	const int32 Partner = ChoiceTime > 0.f ? RiderAt(ChoiceSeat) : INDEX_NONE;
	if (Partner != INDEX_NONE)
	{
		const FSTBFigure& Who = Figures[Riders[Partner].Figure];
		GEngine->AddOnScreenDebugMessage(8, 0.f, FColor::Cyan, Who.bChild
			? TEXT("1: Wir sind gleich da.   2: Ab in die erste Reihe!   3: Das sag ich deinen Eltern!")
			: TEXT("1: freundlich   2: schlagfertig   3: grantig"));
		const int32 Choice = PC->WasInputKeyJustPressed(EKeys::One) ? 1 : PC->WasInputKeyJustPressed(EKeys::Two) ? 2 : PC->WasInputKeyJustPressed(EKeys::Three) ? 3 : 0;
		if (Choice != 0)
		{
			ChoiceTime = 0.f;
			FString Said;
			FString Answer;
			if (Who.bChild)
			{
				if (Choice == 1)
				{
					Said = TEXT("Wir sind gleich da.");
					Answer = Pick(Who.Happy, 2);
					Riders[Partner].Mood = FMath::Min(5, Riders[Partner].Mood + 1);
				}
				else if (Choice == 2)
				{
					Said = TEXT("Ab in die erste Reihe!");
					Answer = TEXT("Ja, ich darf ganz vorne sitzen!");
					// Auf den ersten Sitz, wer dort sitzt, tauscht.
					const int32 Front = RiderAt(0);
					if (Front != INDEX_NONE)
					{
						Riders[Front].Seat = Riders[Partner].Seat;
					}
					Riders[Partner].Seat = 0;
				}
				else
				{
					Said = TEXT("Das sag ich deinen Eltern!");
					Answer = TEXT("Nein, bitte nicht!");
					Riders[Partner].Mood = FMath::Max(1, Riders[Partner].Mood - 1);
				}
			}
			else if (Choice == 1)
			{
				Said = TEXT("Aber gern, für Sie immer.");
				Answer = Pick(Who.Happy, 2);
				Riders[Partner].Mood = FMath::Min(5, Riders[Partner].Mood + 1);
			}
			else if (Choice == 2)
			{
				Said = TEXT("Beschwerden bitte in den Auspuff sprechen.");
				if (FMath::RandBool())
				{
					Answer = TEXT("Ha! Der war gut.");
					Riders[Partner].Mood = FMath::Min(5, Riders[Partner].Mood + 1);
				}
				else
				{
					Answer = Pick(Who.Angry, 3);
					Annoy(Partner, 1);
				}
			}
			else
			{
				Said = bKids ? TEXT("Wem's nicht passt, der geht zu Fuß.") : TEXT("Halt die Pappn oder geh zu Fuß!");
				Answer = (!bKids && FMath::RandBool()) ? Pick(Who.Adult, 2) : Pick(Who.Angry, 3);
				Bus->Upset(Riders[Partner].Seat);
				AddRuf(-1);
				Annoy(Partner, 2);
			}
			GEngine->AddOnScreenDebugMessage(5, 4.f, FColor::Cyan, FString::Printf(TEXT("Du: %s"), *Said));
			GEngine->AddOnScreenDebugMessage(6, 6.f, FColor::Green, FString::Printf(TEXT("%s: %s"), Who.Name, *Answer));
		}
	}

	if (PC->WasInputKeyJustPressed(EKeys::G) && Local.X > 150.f)
	{
		ChoiceTime = 0.f;
		GEngine->AddOnScreenDebugMessage(3, 0.f, FColor::White, TEXT(""));
		Bus->SetInterior(false);
		PC->Possess(Bus);
		Walker->Destroy();
	}
}

void ASTBGameMode::AddWaiting(int32 StopIndex, int32 Count)
{
	FSTBStop& Stop = Stops[StopIndex];
	const FVector Base = Stop.Location + (StopIndex % 2 == 0 ? FVector(150, 650, 90) : FVector(650, 150, 90));
	for (int32 i = 0; i < Count && Stop.Waiting.Num() < 5; ++i)
	{
		const FVector Offset = StopIndex % 2 == 0 ? FVector(Stop.Waiting.Num() * 90.f, 0, 0) : FVector(0, Stop.Waiting.Num() * 90.f, 0);
		Stop.Waiting.Add(STBShapes::Box(GetWorld(), Base + Offset, FVector(40, 50, 180), FLinearColor(0.1f, 0.2f, 0.6f), false));
	}
}

void ASTBGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !GEngine)
	{
		return;
	}
	if (ASTBBus* Possessed = Cast<ASTBBus>(PC->GetPawn()))
	{
		BusRef = Possessed;
	}
	ASTBBus* Bus = BusRef.Get();
	if (!Bus)
	{
		return;
	}
	ASTBWalker* OnFeet = Cast<ASTBWalker>(PC->GetPawn());
	UpdateRiders(DeltaSeconds, PC, Bus);
	UpdateGestures(DeltaSeconds, PC, Bus, OnFeet);
	if (OnFeet)
	{
		if (OnFeet->IsInside())
		{
			UpdateInside(PC, OnFeet, Bus);
		}
		else
		{
			UpdateOnFoot(PC, OnFeet, Bus);
		}
		return;
	}
	if (FMath::Abs(Bus->GetSpeed()) < 5.f && PC->WasInputKeyJustPressed(EKeys::G))
	{
		StandUp(PC, Bus);
		return;
	}

	const bool bStanding = FMath::Abs(Bus->GetSpeed()) < 5.f;
	int32 AtStop = INDEX_NONE;
	for (int32 i = 0; i < Stops.Num(); ++i)
	{
		if (bStanding && FVector::Dist2D(Bus->GetActorLocation(), Stops[i].Location) < 900.f)
		{
			AtStop = i;
		}
	}

	FString Hint = TEXT("W Gas, S Bremse/Rückwärts, A/D Lenkrad, Leertaste Vollbremsung, C Sicht, G aufstehen, B schimpfen, M Finger, R rauchen, N Durchsage.");
	if (Bus->IsDoorOpen())
	{
		Hint = TEXT("Tür offen. E schließt die Tür.");
	}
	else if (AtStop != INDEX_NONE)
	{
		Hint = FString::Printf(TEXT("%s: E öffnet die Tür"), *Stops[AtStop].Name);
	}

	if (bStanding && PC->WasInputKeyJustPressed(EKeys::E))
	{
		Bus->ToggleDoor();
		if (Bus->IsDoorOpen() && AtStop != INDEX_NONE)
		{
			Arrive(AtStop); // aussteigen, kassieren, einsteigen
		}
	}

	UpdateBreakdown(DeltaSeconds, PC, Bus);
	if (PC->GetPawn() != Bus)
	{
		return; // gerade ausgestiegen
	}

	GEngine->AddOnScreenDebugMessage(1, 0.f, FColor::Yellow, Hint);
	GEngine->AddOnScreenDebugMessage(2, 0.f, FColor::White, FString::Printf(TEXT("Fahrgäste: %d   Kassa: %d Euro   Ruf: %d   Tempo: %d km/h"), Riders.Num(), Money, Ruf, FMath::RoundToInt(FMath::Abs(Bus->GetSpeed()) * 0.036f)));
}
