// Koop, Stufe 1: eine zweite Person am selben PC, mit geteiltem Bildschirm.
// Die erste spielt mit WASD und Maus, die zweite mit den Pfeiltasten oder einem Gamepad.
#include "STBGameMode.h"
#include "STBBus.h"
#include "STBWalker.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"

// Der zweite Spieler bekommt keinen eigenen Bus, seine Figur stellen wir selbst hin.
void ASTBGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	if (NewPlayer == GetWorld()->GetFirstPlayerController())
	{
		Super::HandleStartingNewPlayer_Implementation(NewPlayer);
	}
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
