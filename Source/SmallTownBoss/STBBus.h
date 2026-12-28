#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "STBBus.generated.h"

class UBoxComponent;
class UCameraComponent;
class UStaticMesh;
class UStaticMeshComponent;

UCLASS()
class ASTBBus : public APawn
{
	GENERATED_BODY()

public:
	ASTBBus();
	virtual void Tick(float DeltaSeconds) override;
	virtual void BeginPlay() override;

	float GetSpeed() const { return Speed; }
	bool IsDoorOpen() const { return bDoorOpen; }
	void ToggleDoor() { bDoorOpen = !bDoorOpen; }
	bool IsBroken() const { return bBroken; }
	void SetBroken(bool bNewBroken);
	void TowTo(const FVector& Location, float Yaw);
	float GetDrivenDistance() const { return Driven; }

private:
	UPROPERTY()
	UBoxComponent* Body;

	UPROPERTY()
	USceneComponent* Chassis; // nur Optik: nickt und wankt

	UPROPERTY()
	UCameraComponent* ChaseCamera;

	UPROPERTY()
	UCameraComponent* DriverCamera;

	UPROPERTY()
	UStaticMeshComponent* DoorPanel;

	UPROPERTY()
	UStaticMeshComponent* SteeringWheel;

	UPROPERTY()
	TArray<UStaticMeshComponent*> Parts;

	UPROPERTY()
	TArray<UStaticMeshComponent*> OutsideParts;

	UPROPERTY()
	TArray<UStaticMeshComponent*> CockpitParts;

	UPROPERTY()
	TArray<UStaticMeshComponent*> Smoke;

	TArray<FLinearColor> PartColors;
	bool bBroken = false;
	float Driven = 0.f;    // gefahrene Strecke in cm
	float SmokeTime = 0.f;

	float Speed = 0.f;      // cm pro Sekunde
	float GasPedal = 0.f;   // 0 bis 1
	float BrakePedal = 0.f; // 0 bis 1
	float SteerAngle = 0.f; // Einschlag der Vorderräder in Grad
	float Pitch = 0.f;
	float Roll = 0.f;
	float DoorSlide = 0.f;
	bool bDoorOpen = false;
	bool bDriverView = false;

	UStaticMeshComponent* AddPart(const FName Name, USceneComponent* Parent, const FVector& Offset, const FVector& Size, const FLinearColor& Color, UStaticMesh* Shape);
	void ApplyView();
};
