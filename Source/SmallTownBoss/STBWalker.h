#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "STBWalker.generated.h"

class UCameraComponent;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;

// Rechteck am Boden (Weltkoordinaten): begehbar oder verstellt
struct FSTBRect
{
	float X0, Y0, X1, Y1;
	bool Has(const FVector& At) const { return At.X >= X0 && At.X <= X1 && At.Y >= Y0 && At.Y <= Y1; }
};

// Die Figur zu Fuß: wird nur gespawnt, solange man aus dem Bus ausgestiegen ist.
UCLASS()
class ASTBWalker : public APawn
{
	GENERATED_BODY()

public:
	ASTBWalker();
	virtual void Tick(float DeltaSeconds) override;
	virtual void BeginPlay() override;

	// Nahaufnahme auf den Motor ein- oder ausschalten
	void SetCloseUp(bool bOn, const FVector& Eye, const FVector& LookAt);
	void Swing() { SwingTime = 0.3f; } // Schlag mit dem Schraubenschlüssel

	// Im Bus: Ich-Perspektive, nur zwischen den Sitzen
	void SetInside(AActor* Bus);
	bool IsInside() const { return bInside; }
	bool bNoLook = false; // Mauszeiger ist am Bildschirm
	float WalkSpeed = 220.f; // draußen schneller
	bool bTruck = false;     // am Steuer vom Abschleppwagen
	float TruckSpeed = 0.f;

	// Daheim: Ich-Perspektive, frei durch die Räume
	void SetHome(const TArray<FSTBRect>& NewFloor, const TArray<FSTBRect>& NewFurniture);

	// Der Bus, durch den man nicht laufen soll
	TWeakObjectPtr<AActor> Obstacle;

private:
	UPROPERTY()
	USceneComponent* Root;

	UPROPERTY()
	USceneComponent* HipL;

	UPROPERTY()
	USceneComponent* HipR;

	UPROPERTY()
	USceneComponent* Shoulder;

	UPROPERTY()
	UCameraComponent* FollowCamera;

	UPROPERTY()
	UCameraComponent* CloseCamera;

	UPROPERTY()
	UCameraComponent* EyeCamera;

	UPROPERTY()
	class USpringArmComponent* CameraArm;

	UPROPERTY()
	TArray<UStaticMeshComponent*> Parts;

	TArray<FLinearColor> PartColors;
	float Step = 0.f;
	float LookPitch = 0.f; // mit der Maus nach oben und unten
	float SwingTime = 0.f;
	bool bCloseUp = false;
	bool bInside = false;
	bool bHome = false;
	TArray<FSTBRect> Floor;
	TArray<FSTBRect> Furniture;
	bool CanStand(const FVector& At) const;

	void AddPart(const FName Name, USceneComponent* Parent, const FVector& Offset, const FVector& Size, const FLinearColor& Color, UStaticMesh* Shape);
};
