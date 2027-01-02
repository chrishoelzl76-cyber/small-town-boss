#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "STBBus.generated.h"

class UBoxComponent;
class UCameraComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UPointLightComponent;
class USpotLightComponent;
class USpringArmComponent;

// Was auf einem Sitz zu sehen ist
struct FSTBSeat
{
	bool bUsed = false;
	bool bChild = false;
	bool bCap = false; // schwarze Haube: der Dieb
	bool bGlasses = false;
	bool bBeard = false;
	int32 HairStyle = 0; // 0 kurz, 1 lang, 2 Knoten, 3 Zöpfe, 4 Glatze
	int32 Hat = 0;       // 0 keiner, 1 Kopftuch, 2 Bauernhut, 3 Dienstkappe
	int32 Mood = 3;
	int32 Pose = 0;      // 0 sitzt, 1 schunkelt, 2 schläft
	int32 Who = -1;
	int32 Anim = 0;      // 0 nichts, 1 lacht, 2 streitet, 3 steht auf, 4 winkt
	float Look = 0.f;    // Kopf zum Gesprächspartner drehen (Grad)
	FLinearColor Coat = FLinearColor::Black;
	FLinearColor Hair = FLinearColor::Black;
};

// Die Bauteile einer sitzenden Figur
struct FSTBPerson
{
	USceneComponent* Body = nullptr;
	USceneComponent* Head = nullptr;
	UStaticMeshComponent* Mouth = nullptr;
	UStaticMeshComponent* BrowL = nullptr;
	UStaticMeshComponent* BrowR = nullptr;
	UStaticMeshComponent* EyeL = nullptr;
	UStaticMeshComponent* EyeR = nullptr;
	UStaticMeshComponent* PupilL = nullptr;
	UStaticMeshComponent* PupilR = nullptr;
	USceneComponent* ArmL = nullptr;
	USceneComponent* ArmR = nullptr;
	TArray<UStaticMeshComponent*> All;
	TArray<UStaticMeshComponent*> Coat;
	TArray<UStaticMeshComponent*> HairParts;
	TArray<UStaticMeshComponent*> Styles[4]; // lang, Knoten, Zöpfe, Deckhaar
	TArray<UStaticMeshComponent*> Hats[4];   // Kopftuch, Bauernhut, Dienstkappe, Diebeshaube
	TArray<UStaticMeshComponent*> Glasses;
	TArray<UStaticMeshComponent*> Beard;
	float Talk = 0.f;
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
	bool bParked = true; // im Kinderzimmer nimmt der Bus keine Tasten an

	// Moderner Reisebus (bei Autohändler Mario gekauft): 14 Sitze, schneller, edle Lackierung
	static constexpr int32 SeatCount = 14;
	int32 ActiveSeatCount() const { return bModernBus ? 14 : 10; }
	void SetModernBus(bool bModern);
	bool IsModernBus() const { return bModernBus; }

	// Privat-Auto-Modus (bei Autohaus Mario gekauft): 0 = Bus, 1 = Dorf-PKW, 2 = Lieferwagen, 3 = Traktor, 4 = Schwarze Limousine
	void SetPrivateCarMode(int32 CarKind);
	int32 GetPrivateCarMode() const { return PrivateCarMode; }
	UStaticMesh* GetPrivateCarMesh(int32 CarKind) const;

	// Innenraum und Fahrgäste
	void SetInterior(bool bOn);
	void SetPassengers(const TArray<FSTBSeat>& NewSeats); // ein Eintrag je Sitz
	void SetGoat(bool bShow, float X, float Y, float Yaw);
	static constexpr int32 PileCount = 3; // was die Goaß hinterlässt
	void SetPile(int32 Index, bool bShow, float X, float Y);
	// 0 Gebiss, 1 Henne, 2 Packerl
	static constexpr int32 ItemCount = 3;
	void SetItem(int32 Index, bool bShow, float X, float Y, float Yaw);
	void SetDackel(bool bShow);    // Wackeldackel auf dem Armaturenbrett
	bool bNoLook = false;          // beim Kassieren bleibt der Blick ruhig
	void SetDriverView(bool bOn) { bDriverView = bOn; LookYaw = 0.f; LookPitch = 0.f; ApplyView(); }
	void Jolt() { JoltTime = 1.f; } // Vollbremsung: alle fliegen nach vorne
	FVector GetSeatOffset(int32 Seat) const; // relativ zum Bus
	void Speak(int32 Seat, float Seconds); // der Mund bewegt sich
	void SetSuitcase(bool bShow, float X, float Y);
	void SetStroller(bool bShow, float X, float Y);
	void SetNight(bool bNewNight);
	void SetIcyRoad(bool bNewIcy) { bIcyRoad = bNewIcy; }
	bool IsIcyRoad() const { return bIcyRoad; }
	void SetBall(bool bShow, const FVector& At); // Papierkugel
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
	UStaticMeshComponent* DoorGap; // dunkle Öffnung hinter den Flügeln

	UPROPERTY()
	USceneComponent* HingeRear;

	UPROPERTY()
	USceneComponent* HingeFront;

	UPROPERTY()
	UStaticMeshComponent* SteeringWheel;

	UPROPERTY()
	TArray<UStaticMeshComponent*> Parts;

	UPROPERTY()
	TArray<UStaticMeshComponent*> OutsideParts;

	UPROPERTY()
	TArray<UStaticMeshComponent*> BlockExteriorExtras;

	UPROPERTY()
	UStaticMeshComponent* CustomBodyMesh = nullptr;

	UPROPERTY()
	UStaticMesh* StandardBusMesh = nullptr;

	UPROPERTY()
	UStaticMesh* ModernBusMesh = nullptr;

	UPROPERTY()
	UStaticMesh* PrivateCarMeshes[4] = {};

	int32 PrivateCarMode = 0; // 0 = Bus, 1..4 = Privatauto (Auto, Lieferwagen, Traktor, Limo)

	UPROPERTY()
	TArray<UStaticMeshComponent*> CockpitParts;

	UPROPERTY()
	TArray<UStaticMeshComponent*> CarInteriorParts;

	UPROPERTY()
	UStaticMeshComponent* CarSteeringWheel = nullptr;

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
	TArray<UStaticMeshComponent*> SeatMeshes;

	UPROPERTY()
	USceneComponent* SuitcaseRoot;

	UPROPERTY()
	USceneComponent* StrollerRoot;

	UPROPERTY()
	TArray<UStaticMeshComponent*> SuitcaseParts;

	UPROPERTY()
	TArray<UStaticMeshComponent*> StrollerParts;

	UPROPERTY()
	UPointLightComponent* CabinLight;

	UPROPERTY()
	USpotLightComponent* HeadlightL;

	UPROPERTY()
	USpotLightComponent* HeadlightR;

	UPROPERTY()
	UPointLightComponent* TaillightGlow;

	UPROPERTY()
	TArray<UStaticMeshComponent*> HeadlightMeshes;

	UPROPERTY()
	TArray<UStaticMeshComponent*> TaillightMeshes;

	UPROPERTY()
	UStaticMeshComponent* Ball;

	UPROPERTY()
	USpringArmComponent* CameraArm;

	float LookYaw = 0.f;   // mit der Maus umsehen
	float LookPitch = 0.f;
	bool ShowsInside() const { return bInterior || bDriverView; }
	bool bModernBus = false;

	TArray<FSTBPerson> People;
	float Clock = 0.f;

	UPROPERTY()
	USceneComponent* GoatRoot;

	UPROPERTY()
	TArray<UStaticMeshComponent*> GoatParts;

	UPROPERTY()
	TArray<USceneComponent*> PileRoots;

	UPROPERTY()
	TArray<UStaticMeshComponent*> PileParts;

	UPROPERTY()
	TArray<USceneComponent*> ItemRoots;

	UPROPERTY()
	TArray<UStaticMeshComponent*> ItemParts;
	TArray<int32> ItemOwner;

	UPROPERTY()
	USceneComponent* DackelHead;

	UPROPERTY()
	UStaticMeshComponent* CustomDackelMesh = nullptr;

	UPROPERTY()
	TArray<UStaticMeshComponent*> DackelParts;

	TArray<FSTBSeat> Seats;
	float JoltTime = 0.f;
	bool bInterior = false;
	int32 UpsetSeat = -1;
	float UpsetTime = 0.f;

	TArray<FLinearColor> PartColors;
	void UpdateEffects(float Dt);
	void RefreshPassengersVisibility();
	void UpdatePeople(float Dt);
	void BuildPerson(int32 Seat, UStaticMesh* Cube, UStaticMesh* Sphere, UStaticMesh* Cylinder);
	void UpdateSeatLayout();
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
	bool bIcyRoad = false;
	bool bIsNight = false;

	UStaticMeshComponent* AddPart(const FName Name, USceneComponent* Parent, const FVector& Offset, const FVector& Size, const FLinearColor& Color, UStaticMesh* Shape);
	void RefreshCustomBodyMesh();
	FVector WheelLast = FVector::ZeroVector; // Räder drehen sich mit dem gefahrenen Weg
	float WheelWay = 0.f;
	void ApplyView();
};
