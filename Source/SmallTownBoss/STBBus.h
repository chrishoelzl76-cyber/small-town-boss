#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "STBBus.generated.h"

class UBoxComponent;
class UCameraComponent;
class UStaticMesh;
class UStaticMeshComponent;

// Was auf einem Sitz zu sehen ist
struct FSTBSeat
{
	bool bUsed = false;
	bool bChild = false;
	bool bCap = false; // schwarze Haube: der Dieb
	FLinearColor Coat = FLinearColor::Black;
};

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

	// Innenraum und Fahrgäste
	static constexpr int32 SeatCount = 10;
	void SetInterior(bool bOn);
	void SetPassengers(const TArray<FSTBSeat>& NewSeats); // ein Eintrag je Sitz
	void SetGoat(bool bShow, float X, float Y, float Yaw);
	void Jolt() { JoltTime = 1.f; } // Vollbremsung: alle fliegen nach vorne
	FVector GetSeatOffset(int32 Seat) const; // relativ zum Bus
	void Upset(int32 Seat) { UpsetSeat = Seat; UpsetTime = 1.2f; }

	// Motorraum am Heck
	static constexpr int32 BoltCount = 4;
	void SetEngineOpen(bool bOpen);
	FVector GetBoltLocation(int32 Index) const;
	void SetBoltColor(int32 Index, const FLinearColor& Color);
	void SetWrench(int32 BoltIndex, int32 Turns); // -1 blendet den Schlüssel aus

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

	UPROPERTY()
	TArray<UStaticMeshComponent*> EngineParts;

	UPROPERTY()
	TArray<UStaticMeshComponent*> Bolts;

	UPROPERTY()
	USceneComponent* WrenchPivot;

	UPROPERTY()
	TArray<UStaticMeshComponent*> WrenchParts;

	UPROPERTY()
	TArray<UStaticMeshComponent*> InteriorParts;

	UPROPERTY()
	TArray<UStaticMeshComponent*> Torsos;

	UPROPERTY()
	TArray<UStaticMeshComponent*> Heads;

	UPROPERTY()
	TArray<UStaticMeshComponent*> Caps;

	UPROPERTY()
	USceneComponent* GoatRoot;

	UPROPERTY()
	TArray<UStaticMeshComponent*> GoatParts;

	TArray<FSTBSeat> Seats;
	float JoltTime = 0.f;
	bool bInterior = false;
	int32 UpsetSeat = -1;
	float UpsetTime = 0.f;

	TArray<FLinearColor> PartColors;
	void UpdateEffects(float Dt);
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
