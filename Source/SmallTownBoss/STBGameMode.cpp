#include "STBGameMode.h"
#include "STBBus.h"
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
	ASTBBus* Bus = PC ? Cast<ASTBBus>(PC->GetPawn()) : nullptr;
	if (!Bus || !GEngine)
	{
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

	GEngine->AddOnScreenDebugMessage(1, 0.f, FColor::Yellow, Hint);
	GEngine->AddOnScreenDebugMessage(2, 0.f, FColor::White, FString::Printf(TEXT("Fahrgäste: %d   Kassa: %d Euro   Tempo: %d km/h"), Riders.Num(), Money, FMath::RoundToInt(FMath::Abs(Bus->GetSpeed()) * 0.036f)));
}
