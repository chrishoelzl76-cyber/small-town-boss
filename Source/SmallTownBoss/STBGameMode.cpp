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
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

ASTBGameMode::ASTBGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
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
	if (ASTBWalker* Walker = Cast<ASTBWalker>(PC->GetPawn()))
	{
		UpdateOnFoot(PC, Walker, Bus);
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

	FString Hint = TEXT("W Gas, S Bremse/Rückwärts, A/D Lenkrad, Leertaste Handbremse, C Sicht. Halte bei einem gelben Schild.");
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
			// Wer woanders eingestiegen ist, steigt aus und zahlt.
			const int32 Before = Riders.Num();
			Riders.RemoveAll([AtStop](int32 From) { return From != AtStop; });
			Money += (Before - Riders.Num()) * 3;

			const bool bSomeoneWaiting = Stops[AtStop].Waiting.Num() > 0;
			for (const TWeakObjectPtr<AActor>& Person : Stops[AtStop].Waiting)
			{
				if (Person.IsValid())
				{
					Person->Destroy();
					Riders.Add(AtStop);
				}
			}
			Stops[AtStop].Waiting.Empty();
			if (bSomeoneWaiting)
			{
				AddWaiting((AtStop + 2) % Stops.Num(), 2);
			}
		}
	}

	UpdateBreakdown(DeltaSeconds, PC, Bus);
	if (PC->GetPawn() != Bus)
	{
		return; // gerade ausgestiegen
	}

	GEngine->AddOnScreenDebugMessage(1, 0.f, FColor::Yellow, Hint);
	GEngine->AddOnScreenDebugMessage(2, 0.f, FColor::White, FString::Printf(TEXT("Fahrgäste: %d   Kassa: %d Euro   Tempo: %d km/h"), Riders.Num(), Money, FMath::RoundToInt(FMath::Abs(Bus->GetSpeed()) * 0.036f)));
}
