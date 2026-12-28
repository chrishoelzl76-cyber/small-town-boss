#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "STBGameMode.generated.h"

class ASTBBus;
class ASTBWalker;

struct FSTBStop
{
	FString Name;
	FVector Location;
	TArray<TWeakObjectPtr<AActor>> Waiting;
};

UCLASS()
class ASTBGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ASTBGameMode();
	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual APawn* SpawnDefaultPawnFor_Implementation(AController* NewPlayer, AActor* StartSpot) override;

private:
	TArray<FSTBStop> Stops;
	TArray<int32> Riders; // Einstiegshaltestelle je Fahrgast
	int32 Money = 0;

	// Panne und Werkstatt
	float NextBreakdown = 20000.f; // erste Panne nach 200 Metern
	int32 BoltsDone = 0;
	int32 Turns = 0;      // Umdrehungen an der aktuellen Schraube
	bool bCloseUp = false;
	TWeakObjectPtr<ASTBBus> BusRef;

	// Leben im Bus
	TArray<AActor*> HandParts;
	TArray<AActor*> CigaretteParts;
	float FingerTime = 0.f;
	float SmokingTime = 0.f;
	int32 Complaints = 0;

	void BuildHands();
	void UpdateGestures(float DeltaSeconds, APlayerController* PC, ASTBBus* Bus, class ASTBWalker* Walker);
	void UpdateInside(APlayerController* PC, ASTBWalker* Walker, ASTBBus* Bus);
	void StandUp(APlayerController* PC, ASTBBus* Bus);
	void ShowPassengers(ASTBBus* Bus);
	void UpdateOnFoot(APlayerController* PC, ASTBWalker* Walker, ASTBBus* Bus);
	void LeaveBus(APlayerController* PC, ASTBBus* Bus);
	void EnterBus(APlayerController* PC, ASTBWalker* Walker, ASTBBus* Bus);
	void FinishRepair(ASTBBus* Bus);
	void UpdateBreakdown(float DeltaSeconds, APlayerController* PC, ASTBBus* Bus);
	void BuildWorkshop();
	void BuildTown();
	void SpawnLight();
	void AddWaiting(int32 StopIndex, int32 Count);
};
