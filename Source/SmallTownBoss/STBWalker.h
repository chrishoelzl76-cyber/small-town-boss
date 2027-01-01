#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "STBWalker.generated.h"

class UAnimSequence;
class UCameraComponent;
class USceneComponent;
class USkeletalMeshComponent;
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
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// Online: der Gast rechnet seine Schritte selbst und meldet sie dem Gastgeber
	UFUNCTION(Server, Unreliable)
	void ServerPlace(FVector At, float Yaw);
	void ServerPlace_Implementation(FVector At, float Yaw);

	UPROPERTY(ReplicatedUsing = OnRep_Coat)
	FLinearColor SharedCoat = FLinearColor(0.f, 0.f, 0.f, 0.f); // Jacke, die auch die anderen sehen

	UFUNCTION()
	void OnRep_Coat();

	// Nahaufnahme auf den Motor ein- oder ausschalten
	void SetCloseUp(bool bOn, const FVector& Eye, const FVector& LookAt);
	void Swing() { SwingTime = 0.3f; } // Schlag mit dem Schraubenschlüssel

	// Im Bus: Ich-Perspektive, nur zwischen den Sitzen
	void SetInside(AActor* Bus);
	bool IsInside() const { return bInside; }
	static inline float MouseFactor = 1.f; // aus den Einstellungen
	bool bNoLook = false; // Mauszeiger ist am Bildschirm
	bool bFrozen = false; // während Film und Aufwachen
	float WalkSpeed = 220.f; // draußen schneller
	bool bTruck = false;     // am Steuer vom Abschleppwagen
	bool bMate = false;      // zweite Person: Pfeiltasten oder Gamepad
	bool IsRoom() const { return bHome; }
	void SetShared(bool bOn); // zu zweit: man sieht die eigene Figur nicht, die andere schon
	void CopyRoom(const ASTBWalker* Other); // dieselben Wände wie die erste Person
	void DressUp(const FLinearColor& Color); // andere Jacke
	float TruckSpeed = 0.f;

	// Daheim: Ich-Perspektive oder Third-Person (V/C umschaltbar), Shift-Sprinten & Ausdauer, Charakter-Aussehen!
	void SetHome(const TArray<FSTBRect>& NewFloor, const TArray<FSTBRect>& NewFurniture);
	void SetThirdPerson(bool bOn);
	// Ausruhen: sitzen (Bodenpunkt unter den Füßen) oder flach auf der Liege liegen (Liegefläche + Richtung Kopfende)
	void StartSit(const FVector& SeatBase, float Yaw);
	void StartLie(const FVector& PadTop, const FVector& HeadDir);
	void StopRest();
	bool IsLying() const { return RestKind == 2; }
	bool IsResting() const { return RestKind != 0; }
	bool IsThirdPerson() const { return bThirdPerson; }
	static inline bool bPreferredThirdPerson = false;
	float GetStamina() const { return Stamina; }
	bool IsSprinting() const { return bSprinting; }
	bool bSwimming = false;
	bool bFastRecovery = false;
	void ApplyAppearance(int32 Gender, int32 OutfitIdx, int32 HairIdx, int32 HatIdx, bool bGlasses);

	// Der Bus, durch den man nicht laufen soll
	TWeakObjectPtr<AActor> Obstacle;

private:
	UPROPERTY()
	USceneComponent* Root;

	UPROPERTY()
	USkeletalMeshComponent* PlayerMesh = nullptr;

	UPROPERTY()
	UStaticMeshComponent* HatPart = nullptr;

	UPROPERTY()
	UStaticMeshComponent* GlassesPart = nullptr;

	UPROPERTY()
	UAnimSequence* AnimIdle = nullptr;

	UPROPERTY()
	UAnimSequence* AnimWalk = nullptr;

	UPROPERTY()
	UAnimSequence* AnimRun = nullptr;

	int32 PlayingAnim = -1; // 0 Idle, 1 Walk, 2 Run
	UPROPERTY()
	UAnimSequence* AnimSit = nullptr;
	int32 RestKind = 0; // 0 nichts, 1 sitzen, 2 liegen
	bool bRestWasThirdPerson = false;
	FVector RestReturn = FVector::ZeroVector;
	FRotator RestReturnRot = FRotator::ZeroRotator;
	FTransform RestMeshHome;
	bool bThirdPerson = false;
	float Stamina = 100.f;
	bool bSprinting = false;
	bool bExhausted = false;
	float SwimClock = 0.f;
	void ApplyCameraMode();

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
	bool bShared = false;
	bool bGuestReady = false;   // beim Gast: Stadt steht
	bool bSeen = false;         // fremde Figur: Schrittbewegung aus der Position
	FVector LastSeen = FVector::ZeroVector;
	void UpdateMate(float DeltaSeconds);
	TArray<FSTBRect> Floor;
	TArray<FSTBRect> Furniture;
	bool CanStand(const FVector& At) const;

	void AddPart(const FName Name, USceneComponent* Parent, const FVector& Offset, const FVector& Size, const FLinearColor& Color, UStaticMesh* Shape);
};
