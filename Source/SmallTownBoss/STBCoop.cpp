// Koop, Stufe 1: eine zweite Person am selben PC, mit geteiltem Bildschirm.
// Die erste spielt mit WASD und Maus, die zweite mit den Pfeiltasten oder einem Gamepad.
// Online, Stufe 1: ein Gast tritt bei und geht mit eigener Figur durch Bad Radau.
#include "STBGameMode.h"
#include "STBBus.h"
#include "STBWalker.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"

// Nur der Gastgeber bekommt den Bus. Ein Gast übers Netz bekommt eine Figur zu Fuß,
// die zweite Person am selben PC stellen wir selbst hin (siehe unten).
void ASTBGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	if (NewPlayer == GetWorld()->GetFirstPlayerController())
	{
		Super::HandleStartingNewPlayer_Implementation(NewPlayer);
		return;
	}
	if (NewPlayer->IsLocalController())
	{
		return;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ASTBWalker* Guest = GetWorld()->SpawnActor<ASTBWalker>(ASTBWalker::StaticClass(), FVector(800.f, 850.f, 90.f), FRotator(0.f, -125.f, 0.f), Params);
	if (!Guest)
	{
		return;
	}
	Guest->DressUp(FLinearColor(0.03f, 0.25f, 0.06f));
	NewPlayer->Possess(Guest);
	Tell(TEXT("Ein Gast ist da! Er steht vor deinem Haus (grüne Jacke)."), FColor::Green);
}

bool ASTBGameMode::BuildGuestWorld(UWorld* World, TArray<FSTBRect>& OutSolids)
{
	AGameStateBase* Real = World->GetGameState();
	if (!Real)
	{
		return false; // noch nicht alles vom Gastgeber angekommen
	}
	ASTBGameMode* Builder = World->SpawnActor<ASTBGameMode>();
	if (!Builder)
	{
		return false;
	}
	// Der Baumeister legt einen eigenen Spielstand an, der echte bleibt der vom Gastgeber
	AGameStateBase* Extra = World->GetGameState();
	if (Extra && Extra != Real)
	{
		Extra->Destroy();
	}
	World->SetGameState(Real);
	Builder->SetActorTickEnabled(false);
	Builder->SpawnLight();
	Builder->BuildTown();
	Builder->BuildWorkshop();
	Builder->BuildRoom();
	Builder->BuildStreetLife();
	OutSolids = Builder->Solids;
	return true;
}

void ASTBGameMode::ToggleMate(APlayerController* PC)
{
	if (APlayerController* Mate = MateControl.Get())
	{
		if (MatePawn.IsValid())
		{
			MatePawn->Destroy();
		}
		UGameplayStatics::RemovePlayer(Mate, false);
		MateControl = nullptr;
		MatePawn = nullptr;
		MateView = nullptr;
		if (ASTBWalker* Mine = Cast<ASTBWalker>(PC->GetPawn()))
		{
			Mine->SetShared(false);
		}
		Tell(TEXT("Wieder allein unterwegs."), FColor::White);
		return;
	}
	APlayerController* Mate = UGameplayStatics::CreatePlayer(this, -1, true);
	if (!Mate)
	{
		Tell(TEXT("Zweiter Spieler geht gerade nicht."), FColor::Red);
		return;
	}
	MateControl = Mate;
	Tell(TEXT("Zu zweit! Unten: Pfeiltasten (oder Gamepad). X beendet den Koop."), FColor::Green);
}

void ASTBGameMode::UpdateMatePlayer(APlayerController* PC)
{
	if (PC->WasInputKeyJustPressed(EKeys::X) || PC->WasInputKeyJustPressed(EKeys::Gamepad_Special_Right))
	{
		ToggleMate(PC);
		return;
	}
	APlayerController* Mate = MateControl.Get();
	if (!Mate)
	{
		return;
	}

	ASTBWalker* Mine = Cast<ASTBWalker>(PC->GetPawn());
	if (!Mine || !Mine->IsRoom() || Mine->IsInside() || Mine->bTruck)
	{
		// Im Bus, beim Kontrollieren oder im Abschleppwagen fährt die zweite Person mit
		AActor* Ride = PC->GetPawn();
		if (Ride && MateView.Get() != Ride)
		{
			MateView = Ride;
			Mate->SetViewTargetWithBlend(Ride);
		}
		if (MatePawn.IsValid())
		{
			MatePawn->Destroy();
			MatePawn = nullptr;
		}
		return;
	}

	Mine->SetShared(true);
	ASTBWalker* Other = MatePawn.Get();
	const FVector Beside = Mine->GetActorLocation() - Mine->GetActorForwardVector() * 20.f;
	if (!Other)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Other = GetWorld()->SpawnActor<ASTBWalker>(ASTBWalker::StaticClass(), Beside, Mine->GetActorRotation(), Params);
		if (!Other)
		{
			return;
		}
		Other->bMate = true;
		Other->SetHome(TArray<FSTBRect>(), TArray<FSTBRect>());
		Other->SetShared(true);
		Other->DressUp(FLinearColor(0.02f, 0.12f, 0.35f));
		MatePawn = Other;
		MateView = nullptr;
		Mate->Possess(Other);
	}
	Other->CopyRoom(Mine);
	// Ging die erste Person durch eine Tür (oder ist weit weg), kommt die zweite nach
	if (FVector::Dist2D(Other->GetActorLocation(), Mine->GetActorLocation()) > 2500.f)
	{
		Other->SetActorLocationAndRotation(Beside, Mine->GetActorRotation());
	}
	if (MateView.Get() != Other)
	{
		MateView = Other;
		Mate->SetViewTargetWithBlend(Other);
	}
}
