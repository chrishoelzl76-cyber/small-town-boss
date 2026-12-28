#include "STBGameMode.h"
#include "STBAudio.h"
#include "STBLines.h"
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

using namespace STBLines;

namespace
{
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
	Audio = GetWorld()->SpawnActor<ASTBAudio>();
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

	Lights.Add(Sun);

	// Zwei schwache Aufhell-Lichter ohne Schatten für die Seiten, die von der Sonne wegschauen.
	for (const float Yaw : { 150.f, 270.f })
	{
		ADirectionalLight* Fill = World->SpawnActor<ADirectionalLight>();
		Fill->GetLightComponent()->SetMobility(EComponentMobility::Movable);
		Fill->SetActorRotation(FRotator(-20.f, Yaw, 0.f));
		Fill->GetLightComponent()->SetCastShadows(false);
		Fill->GetLightComponent()->SetIntensity(2.f);
		Lights.Add(Fill);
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
	return StrollerState != 0 || Riders.ContainsByPredicate([](const FSTBRider& R) { return Figures[R.Figure].bChild; });
}

void ASTBGameMode::Tell(const FString& Text, const FColor& Color)
{
	GEngine->AddOnScreenDebugMessage(9, 7.f, Color, Text);
}

void ASTBGameMode::AddRuf(int32 Amount)
{
	Ruf = FMath::Clamp(Ruf + Amount, 0, 100);
	GEngine->AddOnScreenDebugMessage(7, 4.f, Amount > 0 ? FColor::Green : FColor::Red, FString::Printf(TEXT("Ruf %s%d (jetzt %d)"), Amount > 0 ? TEXT("+") : TEXT(""), Amount, Ruf));
}

void ASTBGameMode::Speak(int32 RiderIndex, const FString& Text, ASTBBus* Bus)
{
	if (!Riders.IsValidIndex(RiderIndex) || Text.IsEmpty())
	{
		return;
	}
	const int32 Figure = Riders[RiderIndex].Figure;
	GEngine->AddOnScreenDebugMessage(6, 6.f, FColor::Green, FString::Printf(TEXT("%s: %s"), Figures[Figure].Name, *Text));
	const float Seconds = Audio ? Audio->Say(Figure, Text) : 0.f;
	Bus->Speak(Riders[RiderIndex].Seat, Seconds > 0.f ? Seconds : 2.f);
}

void ASTBGameMode::SayAsDriver(const FString& Text)
{
	GEngine->AddOnScreenDebugMessage(5, 5.f, FColor::Cyan, FString::Printf(TEXT("Du: %s"), *Text));
	if (Audio)
	{
		Audio->Say(PlayerVoice, Text);
	}
}

bool ASTBGameMode::AddRider(int32 Figure, int32 From, ASTBBus* Bus)
{
	for (int32 Seat = 0; Seat < ASTBBus::SeatCount; ++Seat)
	{
		if (RiderAt(Seat) != INDEX_NONE)
		{
			continue;
		}
		FSTBRider Rider;
		Rider.Figure = Figure;
		Rider.From = From;
		Rider.Seat = Seat;
		const int32 Index = Riders.Add(Rider);
		const FVector At = Bus->GetSeatOffset(Seat);
		if (Figure == Sepp)
		{
			bGoatLoose = true;
			GoatTime = 0.f;
		}
		else if (Figure == Thief)
		{
			bStolen = false;
			TheftTime = 10.f;
		}
		else if (Figure == Gruber)
		{
			SuitcaseState = 1;
			SuitcaseAt = FVector2D(At.X, At.Y * 0.4f);
			SuitcaseShownX = SuitcaseAt.X;
			Tell(TEXT("Frau Gruber hat einen Koffer in den Gang gestellt. Aufstehen (G), hingehen, E."), FColor::Yellow);
		}
		else if (Figure == Nicole)
		{
			StrollerState = 1;
			StrollerAt = FVector2D(200.f, 0.f);
			StrollerShownX = StrollerAt.X;
			Tell(TEXT("Friseurin Nicole hat den Kinderwagen dabei. Bitte sichern: aufstehen (G), hingehen, E."), FColor::Yellow);
		}
		else if (Figure == Franzi)
		{
			Speak(Index, TEXT("Trara, da bin ich!"), Bus);
		}
		return true;
	}
	return false; // Bus voll
}

void ASTBGameMode::Board(int32 StopIndex, ASTBBus* Bus)
{
	FSTBStop& Stop = Stops[StopIndex];
	const bool bSchool = StopIndex == 2 && !bNight;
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
		else if (bNight && FindFigure(Franzi) == INDEX_NONE)
		{
			Figure = Franzi;
		}
		else
		{
			const TArray<int32> Pool = bNight
				? TArray<int32>{ Josef, Karl, Kevin }
				: TArray<int32>{ Resi, Monika, Josef, Sepp, Gruber, Karl, Kevin, Nicole };
			TArray<int32> Free;
			for (const int32 Candidate : Pool)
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
		// Ab dem dritten Fahrgast kann ein Dieb dabei sein, nachts öfter.
		if (!bSchool && Boarded >= 2 && FindFigure(Thief) == INDEX_NONE && FMath::FRand() < (bNight ? 0.45f : 0.2f))
		{
			Figure = Thief;
		}
		AddRider(Figure, StopIndex, Bus);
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

void ASTBGameMode::Arrive(int32 StopIndex, ASTBBus* Bus)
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
		if (Riders[i].bAsleep)
		{
			Tell(TEXT("Sänger Franzi schläft und fährt weiter mit. Weck ihn (aufstehen, E)."), FColor::Yellow);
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
	Board(StopIndex, Bus);
}

void ASTBGameMode::Annoy(int32 RiderIndex, int32 Amount, ASTBBus* Bus)
{
	if (!Riders.IsValidIndex(RiderIndex) || Riders[RiderIndex].bLeaving)
	{
		return;
	}
	Riders[RiderIndex].bAsleep = false;
	Riders[RiderIndex].Mood = FMath::Max(0, Riders[RiderIndex].Mood - Amount);
	if (Riders[RiderIndex].Mood == 0 && Riders[RiderIndex].Figure != Thief)
	{
		Riders[RiderIndex].bLeaving = true;
		Speak(RiderIndex, TEXT("Mir reicht's, ich steig aus! Mach die Tür auf!"), Bus);
		AddRuf(-3);
	}
}

void ASTBGameMode::UpdateRiders(float DeltaSeconds, APlayerController* PC, ASTBBus* Bus)
{
	// Vollbremsung: alle kippen nach vorne, loses Gepäck rutscht.
	const float Now = FMath::Abs(Bus->GetSpeed());
	JoltCooldown = FMath::Max(0.f, JoltCooldown - DeltaSeconds);
	if (JoltCooldown <= 0.f && PrevSpeed > 400.f && (PrevSpeed - Now) > 450.f * DeltaSeconds)
	{
		JoltCooldown = 4.f;
		Bus->Jolt();
		const int32 NicoleIndex = FindFigure(Nicole);
		const int32 GruberIndex = FindFigure(Gruber);
		if (StrollerState == 1 && NicoleIndex != INDEX_NONE)
		{
			StrollerAt.X = FMath::Min(300.f, static_cast<float>(StrollerAt.X) + 150.f);
			Speak(NicoleIndex, TEXT("Mein Kleiner! Kannst du nicht bremsen wie ein Mensch?"), Bus);
			Annoy(NicoleIndex, 2, Bus);
		}
		else if (SuitcaseState == 1 && GruberIndex != INDEX_NONE)
		{
			SuitcaseAt = FVector2D(FMath::Min(300.f, static_cast<float>(SuitcaseAt.X) + 150.f), 0.f);
			Speak(GruberIndex, TEXT("Mein Koffer! Passen Sie doch auf!"), Bus);
			Annoy(GruberIndex, 1, Bus);
		}
		else if (Riders.Num() > 0)
		{
			const int32 i = FMath::RandRange(0, Riders.Num() - 1);
			Speak(i, TEXT("Hoppla! Pass doch auf!"), Bus);
			Annoy(i, 1, Bus);
		}
	}
	PrevSpeed = Now;

	// I: Dieb zum Testen
	if (PC->WasInputKeyJustPressed(EKeys::I) && FindFigure(Thief) == INDEX_NONE && AddRider(Thief, -1, Bus))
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
			Speak(Victim, TEXT("Meine Geldbörse ist weg! Der mit der schwarzen Haube war's!"), Bus);
			Tell(TEXT("DIEB! Stehen bleiben, G, hingehen, E. Tür nicht aufmachen!"), FColor::Red);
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
				bEscapedNews = true;
				Tell(TEXT("Der Dieb ist mit der Geldbörse entwischt."), FColor::Red);
				AddRuf(-5);
			}
			else if (Riders[i].bLeaving)
			{
				Riders.RemoveAt(i);
			}
		}
	}

	// Der Nachtschwärmer singt und schläft irgendwann ein.
	const int32 FranziIndex = FindFigure(Franzi);
	if (FranziIndex != INDEX_NONE && !Riders[FranziIndex].bAsleep)
	{
		Riders[FranziIndex].Awake -= DeltaSeconds;
		Riders[FranziIndex].Chatter -= DeltaSeconds;
		if (Riders[FranziIndex].Awake <= 0.f)
		{
			Riders[FranziIndex].bAsleep = true;
			Speak(FranziIndex, TEXT("Schnarch."), Bus);
		}
		else if (Riders[FranziIndex].Chatter <= 0.f && Audio && !Audio->IsSpeaking())
		{
			Riders[FranziIndex].Chatter = 12.f;
			Speak(FranziIndex, TEXT("Ein Lied geht noch."), Bus);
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

	// Gepäck verschwindet mit seinen Leuten.
	if (FindFigure(Gruber) == INDEX_NONE)
	{
		SuitcaseState = 0;
	}
	if (FindFigure(Nicole) == INDEX_NONE)
	{
		StrollerState = 0;
	}
	SuitcaseShownX = FMath::FInterpTo(SuitcaseShownX, static_cast<float>(SuitcaseAt.X), DeltaSeconds, 4.f);
	StrollerShownX = FMath::FInterpTo(StrollerShownX, static_cast<float>(StrollerAt.X), DeltaSeconds, 4.f);
	Bus->SetSuitcase(SuitcaseState != 0, SuitcaseShownX, static_cast<float>(SuitcaseAt.Y));
	Bus->SetStroller(StrollerState != 0, StrollerShownX, static_cast<float>(StrollerAt.Y));

	// Sitze anzeigen
	TArray<FSTBSeat> Shown;
	Shown.SetNum(ASTBBus::SeatCount);
	for (const FSTBRider& Rider : Riders)
	{
		const FFigure& Who = Figures[Rider.Figure];
		FSTBSeat& Seat = Shown[Rider.Seat];
		Seat.bUsed = true;
		Seat.Who = Rider.Figure;
		Seat.bChild = Who.bChild;
		Seat.bCap = Rider.Figure == Thief && bStolen;
		Seat.bGlasses = Who.bGlasses;
		Seat.bBeard = Who.bBeard;
		Seat.HairStyle = Who.HairStyle;
		Seat.Hat = Who.Hat;
		Seat.Coat = Who.Coat;
		Seat.Hair = Who.Hair;
		Seat.Mood = Rider.Mood;
		Seat.Pose = Rider.bAsleep ? 2 : Rider.Figure == Franzi ? 1 : 0;
	}
	Bus->SetPassengers(Shown);
}

void ASTBGameMode::UpdateSound(float DeltaSeconds, APlayerController* PC, ASTBBus* Bus)
{
	if (!Audio)
	{
		return;
	}
	const float Speed = FMath::Abs(Bus->GetSpeed());

	if (!Audio->IsPlaying(ASTBAudio::Engine))
	{
		Audio->Play(ASTBAudio::Engine, TEXT("motor"), 0.12f, true);
	}
	Audio->SetPitch(ASTBAudio::Engine, 0.8f + Speed / 1600.f);
	Audio->SetVolume(ASTBAudio::Engine, 0.1f + Speed / 12000.f);

	if (Bus->IsDoorOpen() != bPrevDoor)
	{
		bPrevDoor = Bus->IsDoorOpen();
		Audio->Play(ASTBAudio::Door, TEXT("tuer"), 0.5f);
	}

	// H: Hupe
	HornCooldown = FMath::Max(0.f, HornCooldown - DeltaSeconds);
	if (PC->WasInputKeyJustPressed(EKeys::H) && HornCooldown <= 0.f)
	{
		HornCooldown = 1.f;
		Audio->Play(ASTBAudio::Horn, TEXT("hupe"), 0.6f);
		const int32 MiaIndex = FindFigure(Mia);
		if (MiaIndex != INDEX_NONE)
		{
			Riders[MiaIndex].Mood = FMath::Min(5, Riders[MiaIndex].Mood + 1);
			Speak(MiaIndex, TEXT("Hihi, nochmal!"), Bus);
		}
	}

	if (bGoatLoose && (BleatTime -= DeltaSeconds) <= 0.f)
	{
		BleatTime = FMath::FRandRange(9.f, 16.f);
		Audio->Play(ASTBAudio::Goat, TEXT("goass"), 0.7f);
	}

	// K: Radio durchschalten
	if (PC->WasInputKeyJustPressed(EKeys::K))
	{
		Station = (Station + 1) % 3;
		NewsTime = 8.f;
		if (Station == 0)
		{
			Audio->Stop(ASTBAudio::Radio);
			Tell(TEXT("Radio aus."), FColor::White);
		}
		else
		{
			Audio->Play(ASTBAudio::Radio, Station == 1 ? TEXT("radio_radau") : TEXT("welle_berg"), 0.25f, true);
			Tell(Station == 1 ? TEXT("Radio Radau: Musik und Ortsnachrichten.") : TEXT("Welle Berg: Volksmusik."), FColor::White);
		}
	}
	if (Station != 0)
	{
		Audio->SetVolume(ASTBAudio::Radio, Audio->IsPlaying(ASTBAudio::Voice) ? 0.07f : 0.25f);
	}
	if (Station == 1 && (NewsTime -= DeltaSeconds) <= 0.f && !Audio->IsSpeaking())
	{
		NewsTime = 35.f;
		// Die Nachrichten reagieren auf das, was passiert ist.
		const TCHAR* Text = bCaughtNews ? NewsCaught : bEscapedNews ? NewsEscaped : (Ruf >= 65 && FMath::RandBool()) ? NewsGood : (Ruf <= 35) ? NewsBad : Pick(News, 4);
		bCaughtNews = false;
		bEscapedNews = false;
		GEngine->AddOnScreenDebugMessage(10, 7.f, FColor::White, Text);
		Audio->Say(RadioVoice, Text);
	}
}

void ASTBGameMode::UpdateDayNight(float DeltaSeconds, APlayerController* PC, ASTBBus* Bus)
{
	DayTime += DeltaSeconds;
	if (DayTime < (bNight ? 180.f : 360.f) && !PC->WasInputKeyJustPressed(EKeys::Z))
	{
		return;
	}
	DayTime = 0.f;
	bNight = !bNight;
	for (int32 i = 0; i < Lights.Num(); ++i)
	{
		if (ADirectionalLight* Light = Lights[i].Get())
		{
			Light->GetLightComponent()->SetIntensity(i == 0 ? (bNight ? 0.6f : 10.f) : (bNight ? 0.25f : 2.f));
			Light->GetLightComponent()->SetLightColor(bNight ? FLinearColor(0.35f, 0.45f, 1.0f) : FLinearColor::White);
		}
	}
	Bus->SetNight(bNight);
	Tell(bNight ? TEXT("Es wird Nacht. Jetzt steigen die Nachtschwärmer ein.") : TEXT("Guten Morgen, Bad Radau."), FColor::Yellow);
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

	auto Complaint = [bKids](const FFigure& Who)
	{
		return FString((!bKids && FMath::RandBool()) ? Pick(Who.Adult, 2) : Pick(Who.Angry, 3));
	};

	AnnounceCooldown = FMath::Max(0.f, AnnounceCooldown - DeltaSeconds);
	if (PC->WasInputKeyJustPressed(EKeys::B))
	{
		const TCHAR* Mild[] = { TEXT("Ruhe auf den billigen Plätzen!"), TEXT("Na servas, so ein Benehmen!"), TEXT("Jetzt reicht's aber!") };
		SayAsDriver(bKids ? Pick(Mild, 3) : Pick(Rough, 5));
		if (Target != INDEX_NONE)
		{
			Bus->Upset(Riders[Target].Seat);
			Speak(Target, Complaint(Figures[Riders[Target].Figure]), Bus);
			AddRuf(-1);
			Annoy(Target, bKids ? 1 : 2, Bus);
		}
	}
	else if (PC->WasInputKeyJustPressed(EKeys::M) && FingerTime <= 0.f)
	{
		FingerTime = 2.f;
		bIndexFinger = bKids && bInBus;
		if (bIndexFinger)
		{
			SayAsDriver(TEXT("Du du du!"));
		}
		if (Target != INDEX_NONE)
		{
			Bus->Upset(Riders[Target].Seat);
			if (bIndexFinger)
			{
				Speak(Target, TEXT("Ja, ja, schon gut."), Bus);
			}
			else
			{
				Speak(Target, Complaint(Figures[Riders[Target].Figure]), Bus);
				AddRuf(-1);
				Annoy(Target, 2, Bus);
			}
		}
	}
	else if (PC->WasInputKeyJustPressed(EKeys::R) && SmokingTime <= 0.f)
	{
		if (bKids && bInBus)
		{
			SayAsDriver(TEXT("Nein, nicht vor den Kindern."));
		}
		else
		{
			SmokingTime = 6.f;
			if (bInBus && Riders.Num() > 0)
			{
				const int32 Cougher = Target != INDEX_NONE ? Target : 0;
				Bus->Upset(Riders[Cougher].Seat);
				Speak(Cougher, TEXT("Hust! Im Bus ist Rauchverbot!"), Bus);
				AddRuf(-1);
				for (int32 i = 0; i < Riders.Num(); ++i)
				{
					Annoy(i, 1, Bus);
				}
			}
		}
	}
	else if (PC->WasInputKeyJustPressed(EKeys::N) && bInBus && AnnounceCooldown <= 0.f)
	{
		AnnounceCooldown = 30.f;
		SayAsDriver(TEXT("Liebe Fahrgäste, bitte Ruhe bewahren. Wir sind gleich da."));
		for (FSTBRider& Rider : Riders)
		{
			Rider.Mood = FMath::Min(5, Rider.Mood + 1);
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

	// Wer oder was steht vor mir?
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
	auto Near = [&](float X, float Y)
	{
		return FVector::Dist2D(Ahead, BusTransform.TransformPosition(FVector(X, Y, 0.f))) < 100.f;
	};
	const bool bAtGoat = bGoatLoose && Near(GoatX, 0.f);
	const bool bAtStroller = StrollerState == 1 && Near(static_cast<float>(StrollerAt.X), static_cast<float>(StrollerAt.Y));
	const bool bAtSuitcase = SuitcaseState == 1 && Near(static_cast<float>(SuitcaseAt.X), static_cast<float>(SuitcaseAt.Y));

	FString Look = TEXT("Niemand vor dir.");
	if (bAtGoat)
	{
		Look = TEXT("Die Goaß! E: einfangen.");
	}
	else if (bAtStroller)
	{
		Look = TEXT("Der Kinderwagen. E: hinten sichern.");
	}
	else if (bAtSuitcase)
	{
		Look = TEXT("Ein Koffer im Gang. E: verstauen.");
	}
	else if (Target != INDEX_NONE)
	{
		const FSTBRider& Seen = Riders[Target];
		Look = FString::Printf(TEXT("Vor dir: %s (%s). E: reden."), Figures[Seen.Figure].Name, Seen.bAsleep ? TEXT("schläft") : Seen.bLeaving ? TEXT("will raus") : Seen.Mood >= 4 ? TEXT("gut drauf") : Seen.Mood >= 2 ? TEXT("geht so") : TEXT("grantig"));
	}
	GEngine->AddOnScreenDebugMessage(1, 0.f, FColor::Yellow, FString::Printf(TEXT("Im Bus: W/S gehen, A/D drehen, G hinsetzen (vorne). B schimpfen, M Finger, R rauchen, N Durchsage, K Radio.   Ruf: %d"), Ruf));
	GEngine->AddOnScreenDebugMessage(3, 0.f, FColor::White, Look);

	if (PC->WasInputKeyJustPressed(EKeys::E))
	{
		if (bAtGoat)
		{
			bGoatLoose = false;
			const int32 SeppIndex = FindFigure(Sepp);
			Speak(SeppIndex, TEXT("Passt wie die Faust aufs Aug, im Guten."), Bus);
			AddRuf(3);
		}
		else if (bAtStroller)
		{
			StrollerState = 2;
			StrollerAt = FVector2D(-385.f, 0.f);
			Speak(FindFigure(Nicole), TEXT("Danke, so steht er gut."), Bus);
			AddRuf(2);
		}
		else if (bAtSuitcase)
		{
			SuitcaseState = 2;
			SuitcaseAt = FVector2D(-400.f, -60.f);
			Speak(FindFigure(Gruber), TEXT("Na endlich. Danke."), Bus);
			AddRuf(1);
		}
		else if (Target != INDEX_NONE && Riders[Target].Figure == Thief && bStolen)
		{
			Riders.RemoveAt(Target);
			bStolen = false;
			bCaughtNews = true;
			Money += 5;
			ChoiceTime = 0.f;
			Tell(TEXT("Erwischt! Die Geldbörse ist wieder da, 5 Euro Finderlohn. Der Dieb fliegt raus."), FColor::Green);
			AddRuf(5);
			return;
		}
		else if (Target != INDEX_NONE && Riders[Target].bAsleep)
		{
			Riders[Target].bAsleep = false;
			Riders[Target].Awake = 40.f;
			Speak(Target, TEXT("Hä? Samma da?"), Bus);
			AddRuf(1);
		}
		else if (Target != INDEX_NONE && !Riders[Target].bLeaving)
		{
			const FFigure& Who = Figures[Riders[Target].Figure];
			ChoiceSeat = Riders[Target].Seat;
			ChoiceTime = 12.f;
			Speak(Target, Pick(Who.Talk, 4), Bus);
		}
	}

	// Antwort wählen
	ChoiceTime -= GetWorld()->GetDeltaSeconds();
	const int32 Partner = ChoiceTime > 0.f ? RiderAt(ChoiceSeat) : INDEX_NONE;
	if (Partner != INDEX_NONE)
	{
		const FFigure& Who = Figures[Riders[Partner].Figure];
		GEngine->AddOnScreenDebugMessage(8, 0.f, FColor::Cyan, Who.bChild
			? TEXT("1: Wir sind gleich da.   2: Ab in die erste Reihe!   3: Das sag ich deinen Eltern!")
			: TEXT("1: freundlich   2: schlagfertig   3: grantig"));
		const int32 Choice = PC->WasInputKeyJustPressed(EKeys::One) ? 1 : PC->WasInputKeyJustPressed(EKeys::Two) ? 2 : PC->WasInputKeyJustPressed(EKeys::Three) ? 3 : 0;
		if (Choice != 0)
		{
			ChoiceTime = 0.f;
			if (Who.bChild && Choice == 1)
			{
				SayAsDriver(TEXT("Wir sind gleich da."));
				Speak(Partner, Pick(Who.Happy, 2), Bus);
				Riders[Partner].Mood = FMath::Min(5, Riders[Partner].Mood + 1);
			}
			else if (Who.bChild && Choice == 2)
			{
				SayAsDriver(TEXT("Ab in die erste Reihe!"));
				Speak(Partner, TEXT("Ja, ich darf ganz vorne sitzen!"), Bus);
				// Auf den ersten Sitz, wer dort sitzt, tauscht.
				const int32 Front = RiderAt(0);
				if (Front != INDEX_NONE)
				{
					Riders[Front].Seat = Riders[Partner].Seat;
				}
				Riders[Partner].Seat = 0;
			}
			else if (Who.bChild)
			{
				SayAsDriver(TEXT("Das sag ich deinen Eltern!"));
				Speak(Partner, TEXT("Nein, bitte nicht!"), Bus);
				Riders[Partner].Mood = FMath::Max(1, Riders[Partner].Mood - 1);
			}
			else if (Choice == 1)
			{
				SayAsDriver(TEXT("Aber gern, für Sie immer."));
				Speak(Partner, Pick(Who.Happy, 2), Bus);
				Riders[Partner].Mood = FMath::Min(5, Riders[Partner].Mood + 1);
			}
			else if (Choice == 2)
			{
				SayAsDriver(TEXT("Beschwerden bitte in den Auspuff sprechen."));
				if (FMath::RandBool())
				{
					Speak(Partner, TEXT("Ha! Der war gut."), Bus);
					Riders[Partner].Mood = FMath::Min(5, Riders[Partner].Mood + 1);
				}
				else
				{
					Speak(Partner, Pick(Who.Angry, 3), Bus);
					Annoy(Partner, 1, Bus);
				}
			}
			else
			{
				SayAsDriver(bKids ? TEXT("Wem's nicht passt, der geht zu Fuß.") : TEXT("Halt die Pappn oder geh zu Fuß!"));
				Speak(Partner, (!bKids && FMath::RandBool()) ? Pick(Who.Adult, 2) : Pick(Who.Angry, 3), Bus);
				Bus->Upset(Riders[Partner].Seat);
				AddRuf(-1);
				Annoy(Partner, 2, Bus);
			}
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
	UpdateDayNight(DeltaSeconds, PC, Bus);
	UpdateRiders(DeltaSeconds, PC, Bus);
	UpdateSound(DeltaSeconds, PC, Bus);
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

	FString Hint = TEXT("W Gas, S Bremse/Rückwärts, A/D Lenkrad, Leertaste Vollbremsung, C Sicht, G aufstehen, B schimpfen, M Finger, R rauchen, N Durchsage, H Hupe, K Radio, Z Tag/Nacht.");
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
			Arrive(AtStop, Bus); // aussteigen, kassieren, einsteigen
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
