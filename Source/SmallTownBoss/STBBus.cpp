#include "STBBus.h"
#include "STBShapes.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputCoreTypes.h"
#include "UObject/ConstructorHelpers.h"

// Fahrwerte eines Linienbusses (cm und Sekunden). Zum Abstimmen nur hier ändern.
namespace
{
	const float MaxForward = 1670.f;   // ca. 60 km/h
	const float MaxReverse = 330.f;    // ca. 12 km/h
	const float Acceleration = 140.f;  // schwerer Bus: 0 auf 50 in ca. 14 Sekunden
	const float BrakeForce = 380.f;
	const float HandBrake = 550.f;
	const float RollDrag = 35.f;
	const float WheelBase = 580.f;
	const float MaxSteer = 42.f;       // Grad bei Schrittgeschwindigkeit
	const float SteerRate = 30.f;      // so schnell dreht man am großen Lenkrad
}

ASTBBus::ASTBBus()
{
	PrimaryActorTick.bCanEverTick = true;

	Body = CreateDefaultSubobject<UBoxComponent>(TEXT("Body"));
	Body->SetBoxExtent(FVector(450.f, 130.f, 150.f));
	Body->SetCollisionProfileName(TEXT("Pawn"));
	RootComponent = Body;

	Chassis = CreateDefaultSubobject<USceneComponent>(TEXT("Chassis"));
	Chassis->SetupAttachment(Body);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	const FLinearColor Red(0.6f, 0.03f, 0.02f);
	const FLinearColor Glass(0.05f, 0.1f, 0.15f);
	const FLinearColor Black(0.01f, 0.01f, 0.01f);
	const FLinearColor Grey(0.08f, 0.08f, 0.09f);
	const FLinearColor Cream(0.6f, 0.5f, 0.3f);

	// Außen
	OutsideParts.Add(AddPart(TEXT("Lower"), Chassis, FVector(0, 0, -50), FVector(900, 260, 140), Red, Cube.Object));
	OutsideParts.Add(AddPart(TEXT("Windows"), Chassis, FVector(0, 0, 60), FVector(880, 262, 80), Glass, Cube.Object));
	OutsideParts.Add(AddPart(TEXT("Roof"), Chassis, FVector(0, 0, 120), FVector(900, 260, 40), Red, Cube.Object));
	DoorPanel = AddPart(TEXT("Door"), Chassis, FVector(320, 133, -10), FVector(110, 6, 210), Cream, Cube.Object);
	OutsideParts.Add(DoorPanel);
	AddPart(TEXT("WheelFL"), Body, FVector(290, -125, -110), FVector(100, 40, 80), Black, Cube.Object);
	AddPart(TEXT("WheelFR"), Body, FVector(290, 125, -110), FVector(100, 40, 80), Black, Cube.Object);
	AddPart(TEXT("WheelRL"), Body, FVector(-290, -125, -110), FVector(100, 40, 80), Black, Cube.Object);
	AddPart(TEXT("WheelRR"), Body, FVector(-290, 125, -110), FVector(100, 40, 80), Black, Cube.Object);

	// Fahrerplatz (links vorne)
	CockpitParts.Add(AddPart(TEXT("Dash"), Chassis, FVector(430, 0, 5), FVector(40, 250, 30), Grey, Cube.Object));
	CockpitParts.Add(AddPart(TEXT("Hood"), Chassis, FVector(455, 0, -5), FVector(20, 258, 30), Red, Cube.Object));
	CockpitParts.Add(AddPart(TEXT("PillarL"), Chassis, FVector(445, -126, 70), FVector(10, 8, 110), Red, Cube.Object));
	CockpitParts.Add(AddPart(TEXT("PillarR"), Chassis, FVector(445, 126, 70), FVector(10, 8, 110), Red, Cube.Object));
	CockpitParts.Add(AddPart(TEXT("PillarM"), Chassis, FVector(450, 25, 70), FVector(5, 5, 110), Grey, Cube.Object));
	CockpitParts.Add(AddPart(TEXT("TopBeam"), Chassis, FVector(445, 0, 128), FVector(10, 260, 20), Red, Cube.Object));
	SteeringWheel = AddPart(TEXT("Steering"), Chassis, FVector(400, -65, 32), FVector(55, 55, 4), Black, Cylinder.Object);
	CockpitParts.Add(SteeringWheel);
	// Speiche, damit man das Drehen sieht (Maße relativ zum Lenkrad)
	UStaticMeshComponent* Spoke = AddPart(TEXT("Spoke"), SteeringWheel, FVector(0, 0, 60), FVector(100, 100, 100), Cream, Cube.Object);
	Spoke->SetRelativeScale3D(FVector(0.12f, 0.9f, 0.3f));
	CockpitParts.Add(Spoke);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	// Motorraum am Heck mit vier Schrauben, nur beim Reparieren sichtbar
	EngineParts.Add(AddPart(TEXT("Bay"), Body, FVector(-452, 0, -55), FVector(6, 200, 120), FLinearColor(0.004f, 0.004f, 0.004f), Cube.Object));
	EngineParts.Add(AddPart(TEXT("Block"), Body, FVector(-460, 0, -60), FVector(14, 130, 80), FLinearColor(0.18f, 0.18f, 0.2f), Cube.Object));
	EngineParts.Add(AddPart(TEXT("Pipe"), Body, FVector(-470, 0, -28), FVector(10, 150, 10), FLinearColor(0.3f, 0.12f, 0.03f), Cube.Object));
	EngineParts.Add(AddPart(TEXT("Cap"), Body, FVector(-470, 0, -70), FVector(12, 30, 30), FLinearColor(0.02f, 0.02f, 0.02f), Cube.Object));
	for (int32 i = 0; i < BoltCount; ++i)
	{
		const FVector Offset(-475, i % 2 == 0 ? -55 : 55, i < 2 ? -45 : -85);
		UStaticMeshComponent* Bolt = AddPart(FName(*FString::Printf(TEXT("Bolt%d"), i)), Body, Offset, FVector(18, 18, 18), FLinearColor(0.4f, 0.4f, 0.4f), Sphere.Object);
		Bolts.Add(Bolt);
		EngineParts.Add(Bolt);
	}

	// Innenraum (nur sichtbar, wenn man aufsteht)
	const FLinearColor Floor(0.05f, 0.035f, 0.025f);
	const FLinearColor Panel(0.35f, 0.28f, 0.16f);
	const FLinearColor Cloth(0.03f, 0.1f, 0.06f);
	auto Inside = [&](const FString& PartName, const FVector& Offset, const FVector& Size, const FLinearColor& Color)
	{
		InteriorParts.Add(AddPart(FName(*PartName), Chassis, Offset, Size, Color, Cube.Object));
	};
	Inside(TEXT("Floor"), FVector(0, 0, -75), FVector(900, 260, 10), Floor);
	Inside(TEXT("WallL"), FVector(0, -127, -40), FVector(900, 6, 60), Panel);
	Inside(TEXT("WallR"), FVector(-90, 127, -40), FVector(720, 6, 60), Panel);
	Inside(TEXT("WallBack"), FVector(-447, 0, -25), FVector(6, 260, 90), Panel);
	Inside(TEXT("RailL"), FVector(0, -127, 105), FVector(900, 6, 10), Red);
	Inside(TEXT("RailR"), FVector(0, 127, 105), FVector(900, 6, 10), Red);
	for (int32 i = 0; i < 5; ++i)
	{
		const float X = -445.f + i * 180.f;
		Inside(FString::Printf(TEXT("PostL%d"), i), FVector(X, -127, 45), FVector(10, 6, 115), Red);
		Inside(FString::Printf(TEXT("PostR%d"), i), FVector(X, 127, 45), FVector(10, 6, 115), Red);
	}
	for (int32 Seat = 0; Seat < SeatCount; ++Seat)
	{
		const FVector At = GetSeatOffset(Seat);
		Inside(FString::Printf(TEXT("Seat%d"), Seat), FVector(At.X, At.Y, -45), FVector(45, 55, 10), Cloth);
		Inside(FString::Printf(TEXT("SeatBack%d"), Seat), FVector(At.X - 24, At.Y, -10), FVector(8, 55, 70), Cloth);
	}
	People.SetNum(SeatCount);
	for (int32 Seat = 0; Seat < SeatCount; ++Seat)
	{
		BuildPerson(Seat, Cube.Object, Sphere.Object, Cylinder.Object);
	}

	// Koffer und Kinderwagen
	SuitcaseRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SuitcaseRoot"));
	SuitcaseRoot->SetupAttachment(Chassis);
	StrollerRoot = CreateDefaultSubobject<USceneComponent>(TEXT("StrollerRoot"));
	StrollerRoot->SetupAttachment(Chassis);
	auto Item = [&](TArray<UStaticMeshComponent*>& List, USceneComponent* Parent, const FString& PartName, const FVector& Offset, const FVector& Size, const FLinearColor& Color, UStaticMesh* Shape)
	{
		List.Add(AddPart(FName(*PartName), Parent, Offset, Size, Color, Shape));
	};
	const FLinearColor Leather(0.22f, 0.09f, 0.02f);
	Item(SuitcaseParts, SuitcaseRoot, TEXT("Case"), FVector(0, 0, -48), FVector(48, 20, 40), Leather, Cube.Object);
	Item(SuitcaseParts, SuitcaseRoot, TEXT("CaseGrip"), FVector(0, 0, -24), FVector(20, 5, 7), Black, Cube.Object);
	Item(SuitcaseParts, SuitcaseRoot, TEXT("CaseStrap"), FVector(0, 0, -48), FVector(6, 21, 41), Black, Cube.Object);
	const FLinearColor Blue(0.03f, 0.08f, 0.35f);
	Item(StrollerParts, StrollerRoot, TEXT("PramTub"), FVector(0, 0, -34), FVector(52, 32, 22), Blue, Cube.Object);
	Item(StrollerParts, StrollerRoot, TEXT("PramHood"), FVector(-16, 0, -16), FVector(30, 33, 28), Blue, Sphere.Object);
	Item(StrollerParts, StrollerRoot, TEXT("Baby"), FVector(4, 0, -21), FVector(16, 16, 16), FLinearColor(0.7f, 0.4f, 0.27f), Sphere.Object);
	Item(StrollerParts, StrollerRoot, TEXT("PramBar"), FVector(-34, 0, -10), FVector(4, 32, 4), Black, Cube.Object);
	for (int32 i = 0; i < 4; ++i)
	{
		Item(StrollerParts, StrollerRoot, FString::Printf(TEXT("PramWheel%d"), i), FVector(i < 2 ? -20 : 20, i % 2 == 0 ? -17 : 17, -61), FVector(17, 6, 17), Black, Sphere.Object);
	}

	CabinLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("CabinLight"));
	CabinLight->SetupAttachment(Chassis);
	CabinLight->SetRelativeLocation(FVector(0.f, 0.f, 120.f));
	CabinLight->SetIntensity(2000.f);
	CabinLight->SetAttenuationRadius(900.f);
	CabinLight->SetLightColor(FLinearColor(1.0f, 0.8f, 0.55f));
	CabinLight->SetCastShadows(false);

	// Die Goaß vom Bauern Sepp
	const FLinearColor Fur(0.7f, 0.66f, 0.55f);
	const FLinearColor Horn(0.12f, 0.08f, 0.04f);
	GoatRoot = CreateDefaultSubobject<USceneComponent>(TEXT("GoatRoot"));
	GoatRoot->SetupAttachment(Chassis);
	auto Goat = [&](const FString& PartName, const FVector& Offset, const FVector& Size, const FLinearColor& Color)
	{
		GoatParts.Add(AddPart(FName(*PartName), GoatRoot, Offset, Size, Color, Cube.Object));
	};
	Goat(TEXT("GoatBody"), FVector(0, 0, -36), FVector(55, 24, 26), Fur);
	Goat(TEXT("GoatNeck"), FVector(26, 0, -22), FVector(12, 12, 24), Fur);
	Goat(TEXT("GoatHead"), FVector(36, 0, -8), FVector(24, 16, 16), Fur);
	Goat(TEXT("GoatBeard"), FVector(42, 0, -20), FVector(5, 6, 12), Horn);
	Goat(TEXT("GoatHornL"), FVector(30, -6, 6), FVector(5, 4, 16), Horn);
	Goat(TEXT("GoatHornR"), FVector(30, 6, 6), FVector(5, 4, 16), Horn);
	Goat(TEXT("GoatLegA"), FVector(18, -8, -58), FVector(7, 7, 22), Fur);
	Goat(TEXT("GoatLegB"), FVector(18, 8, -58), FVector(7, 7, 22), Fur);
	Goat(TEXT("GoatLegC"), FVector(-18, -8, -58), FVector(7, 7, 22), Fur);
	Goat(TEXT("GoatLegD"), FVector(-18, 8, -58), FVector(7, 7, 22), Fur);

	// Schraubenschlüssel, der an der roten Schraube ansetzt
	const FLinearColor Steel(0.5f, 0.52f, 0.56f);
	WrenchPivot = CreateDefaultSubobject<USceneComponent>(TEXT("WrenchPivot"));
	WrenchPivot->SetupAttachment(Body);
	WrenchParts.Add(AddPart(TEXT("WrenchHandle"), WrenchPivot, FVector(0, 0, -34), FVector(6, 9, 46), Steel, Cube.Object));
	WrenchParts.Add(AddPart(TEXT("WrenchNeck"), WrenchPivot, FVector(0, 0, -11), FVector(6, 26, 6), Steel, Cube.Object));
	WrenchParts.Add(AddPart(TEXT("WrenchJawA"), WrenchPivot, FVector(0, -12, 0), FVector(6, 6, 20), Steel, Cube.Object));
	WrenchParts.Add(AddPart(TEXT("WrenchJawB"), WrenchPivot, FVector(0, 12, 0), FVector(6, 6, 20), Steel, Cube.Object));

	// Rauch am Heck, nur bei einer Panne sichtbar
	for (int32 i = 0; i < 6; ++i)
	{
		Smoke.Add(AddPart(FName(*FString::Printf(TEXT("Smoke%d"), i)), Body, FVector(-470, 0, 0), FVector(80, 80, 80), FLinearColor(0.12f, 0.12f, 0.12f), Sphere.Object));
	}

	USpringArmComponent* Arm = CreateDefaultSubobject<USpringArmComponent>(TEXT("Arm"));
	Arm->SetupAttachment(Body);
	Arm->TargetArmLength = 1500.f;
	Arm->SetRelativeLocation(FVector(0.f, 0.f, 150.f));
	Arm->SetRelativeRotation(FRotator(-18.f, 0.f, 0.f));
	Arm->bEnableCameraLag = true;
	Arm->bEnableCameraRotationLag = true;
	Arm->CameraLagSpeed = 6.f;
	Arm->CameraRotationLagSpeed = 3.f;
	Arm->bDoCollisionTest = false;

	ChaseCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	ChaseCamera->SetupAttachment(Arm);

	DriverCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("DriverCamera"));
	DriverCamera->SetupAttachment(Chassis);
	DriverCamera->SetRelativeLocation(FVector(320.f, -65.f, 75.f));
	DriverCamera->SetRelativeRotation(FRotator(-6.f, 0.f, 0.f));
	DriverCamera->SetFieldOfView(95.f);
	DriverCamera->bAutoActivate = false;
}

UStaticMeshComponent* ASTBBus::AddPart(const FName Name, USceneComponent* Parent, const FVector& Offset, const FVector& Size, const FLinearColor& Color, UStaticMesh* Shape)
{
	UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	Part->SetupAttachment(Parent);
	Part->SetStaticMesh(Shape);
	Part->SetRelativeLocation(Offset);
	Part->SetRelativeScale3D(Size / 100.f);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Parts.Add(Part);
	PartColors.Add(Color);
	return Part;
}

void ASTBBus::BeginPlay()
{
	Super::BeginPlay();
	for (int32 i = 0; i < Parts.Num(); ++i)
	{
		STBShapes::Paint(Parts[i], PartColors[i]);
	}
	SetBroken(false);
	SetEngineOpen(false);
	SetWrench(-1, 0);
	SetInterior(false);
	SetPassengers(TArray<FSTBSeat>());
	SetGoat(false, 0.f, 0.f, 0.f);
	SetSuitcase(false, 0.f, 0.f);
	SetStroller(false, 0.f, 0.f);
	SetNight(false);
	ApplyView();
}

void ASTBBus::SetEngineOpen(bool bOpen)
{
	for (UStaticMeshComponent* Part : EngineParts)
	{
		Part->SetVisibility(bOpen);
	}
}

void ASTBBus::SetWrench(int32 BoltIndex, int32 Turns)
{
	const bool bShow = Bolts.IsValidIndex(BoltIndex);
	for (UStaticMeshComponent* Part : WrenchParts)
	{
		Part->SetVisibility(bShow);
	}
	if (bShow)
	{
		WrenchPivot->SetRelativeLocation(Bolts[BoltIndex]->GetRelativeLocation() + FVector(-12.f, 0.f, 0.f));
		WrenchPivot->SetRelativeRotation(FRotator(0.f, 0.f, -40.f + Turns * 40.f));
	}
}

FVector ASTBBus::GetBoltLocation(int32 Index) const
{
	return Bolts[Index]->GetComponentLocation();
}

void ASTBBus::SetBoltColor(int32 Index, const FLinearColor& Color)
{
	STBShapes::Paint(Bolts[Index], Color);
}

void ASTBBus::SetBroken(bool bNewBroken)
{
	bBroken = bNewBroken;
	for (UStaticMeshComponent* Puff : Smoke)
	{
		Puff->SetVisibility(bBroken);
	}
}

void ASTBBus::TowTo(const FVector& Location, float Yaw)
{
	SetActorLocationAndRotation(Location, FRotator(0.f, Yaw, 0.f));
	Speed = 0.f;
	GasPedal = 0.f;
	SteerAngle = 0.f;
}

FVector ASTBBus::GetSeatOffset(int32 Seat) const
{
	// Zwei Reihen zu je fünf Sitzen, der Mittelgang bleibt frei
	return FVector(120.f - (Seat / 2) * 115.f, Seat % 2 == 0 ? -90.f : 90.f, 0.f);
}

void ASTBBus::SetInterior(bool bOn)
{
	bInterior = bOn;
	for (UStaticMeshComponent* Part : InteriorParts)
	{
		Part->SetVisibility(bOn);
	}
	ApplyView();
}

void ASTBBus::BuildPerson(int32 Seat, UStaticMesh* Cube, UStaticMesh* Sphere, UStaticMesh* Cylinder)
{
	FSTBPerson& P = People[Seat];
	const FLinearColor Skin(0.65f, 0.35f, 0.22f);
	const FLinearColor Trousers(0.03f, 0.035f, 0.06f);
	const FLinearColor Shoe(0.015f, 0.01f, 0.008f);
	const FLinearColor Dark(0.008f, 0.006f, 0.005f);
	const FLinearColor Lips(0.25f, 0.02f, 0.02f);
	const FLinearColor Cloth(0.5f, 0.02f, 0.02f);
	const FLinearColor Straw(0.12f, 0.07f, 0.02f);
	const FLinearColor Uniform(0.02f, 0.03f, 0.08f);

	P.Body = CreateDefaultSubobject<USceneComponent>(FName(*FString::Printf(TEXT("Person%d"), Seat)));
	P.Body->SetupAttachment(Chassis);
	P.Head = CreateDefaultSubobject<USceneComponent>(FName(*FString::Printf(TEXT("Neck%d"), Seat)));
	P.Head->SetupAttachment(P.Body);
	P.Head->SetRelativeLocation(FVector(0.f, 0.f, 28.f));

	int32 Number = 0;
	auto Add = [&](USceneComponent* Parent, const FVector& Offset, const FVector& Size, const FLinearColor& Color, UStaticMesh* Shape)
	{
		UStaticMeshComponent* Part = AddPart(FName(*FString::Printf(TEXT("P%d_%d"), Seat, Number++)), Parent, Offset, Size, Color, Shape);
		P.All.Add(Part);
		return Part;
	};

	// Rumpf, Beine und Arme
	P.Coat.Add(Add(P.Body, FVector(0, 0, -12), FVector(30, 42, 54), Dark, Cylinder));
	P.Coat.Add(Add(P.Body, FVector(0, 0, 14), FVector(30, 42, 18), Dark, Sphere));
	for (const float Side : { -1.f, 1.f })
	{
		Add(P.Body, FVector(16, Side * 10, -34), FVector(38, 15, 14), Trousers, Cube);
		Add(P.Body, FVector(34, Side * 10, -52), FVector(13, 13, 34), Trousers, Cube);
		Add(P.Body, FVector(40, Side * 10, -66), FVector(22, 13, 8), Shoe, Cube);
		P.Coat.Add(Add(P.Body, FVector(3, Side * 25, -7), FVector(12, 11, 42), Dark, Cylinder));
		Add(P.Body, FVector(14, Side * 21, -27), FVector(10, 10, 10), Skin, Sphere);
	}

	// Gesicht
	Add(P.Head, FVector(0, 0, 0), FVector(28, 27, 30), Skin, Sphere);
	P.EyeL = Add(P.Head, FVector(13, -6, 2), FVector(4, 5, 5), Dark, Sphere);
	P.EyeR = Add(P.Head, FVector(13, 6, 2), FVector(4, 5, 5), Dark, Sphere);
	Add(P.Head, FVector(15, 0, -2), FVector(6, 5, 6), Skin, Sphere);
	P.Mouth = Add(P.Head, FVector(13, 0, -8), FVector(2, 9, 2), Lips, Cube);
	P.BrowL = Add(P.Head, FVector(13.5f, -6, 7), FVector(2, 8, 2), Dark, Cube);
	P.BrowR = Add(P.Head, FVector(13.5f, 6, 7), FVector(2, 8, 2), Dark, Cube);
	P.HairParts.Add(P.BrowL);
	P.HairParts.Add(P.BrowR);

	// Frisuren
	auto Hair = [&](int32 Style, const FVector& Offset, const FVector& Size)
	{
		UStaticMeshComponent* Part = Add(P.Head, Offset, Size, Dark, Sphere);
		P.Styles[Style].Add(Part);
		P.HairParts.Add(Part);
	};
	Hair(3, FVector(-3, 0, 9), FVector(30, 31, 17));
	Hair(0, FVector(-9, 0, -5), FVector(15, 31, 34));
	Hair(1, FVector(-14, 0, 12), FVector(15, 15, 15));
	Hair(2, FVector(-3, -18, -3), FVector(11, 11, 17));
	Hair(2, FVector(-3, 18, -3), FVector(11, 11, 17));

	// Kopfbedeckungen
	P.Hats[0].Add(Add(P.Head, FVector(-3, 0, 8), FVector(32, 33, 23), Cloth, Sphere));
	P.Hats[1].Add(Add(P.Head, FVector(0, 0, 13), FVector(44, 44, 3), Straw, Cylinder));
	P.Hats[1].Add(Add(P.Head, FVector(0, 0, 19), FVector(27, 27, 12), Straw, Cylinder));
	P.Hats[2].Add(Add(P.Head, FVector(0, 0, 15), FVector(30, 30, 9), Uniform, Cylinder));
	P.Hats[2].Add(Add(P.Head, FVector(15, 0, 12), FVector(12, 22, 2), Dark, Cube));
	P.Hats[3].Add(Add(P.Head, FVector(-1, 0, 9), FVector(32, 32, 22), Dark, Sphere));

	// Brille und Bart
	P.Glasses.Add(Add(P.Head, FVector(15.5f, 0, 5), FVector(1, 22, 1.5f), Dark, Cube));
	for (const float Side : { -6.f, 6.f })
	{
		P.Glasses.Add(Add(P.Head, FVector(15.5f, Side, -1), FVector(1, 9, 1.5f), Dark, Cube));
	}
	P.Glasses.Add(Add(P.Head, FVector(15.5f, -11, 2), FVector(1, 1.5f, 7), Dark, Cube));
	P.Glasses.Add(Add(P.Head, FVector(15.5f, 11, 2), FVector(1, 1.5f, 7), Dark, Cube));
	UStaticMeshComponent* Moustache = Add(P.Head, FVector(14.5f, 0, -5), FVector(3, 13, 3), Dark, Cube);
	UStaticMeshComponent* Chin = Add(P.Head, FVector(9, 0, -12), FVector(11, 17, 11), Dark, Sphere);
	P.Beard.Add(Moustache);
	P.Beard.Add(Chin);
	P.HairParts.Add(Moustache);
	P.HairParts.Add(Chin);
}

void ASTBBus::SetPassengers(const TArray<FSTBSeat>& NewSeats)
{
	Seats.SetNum(SeatCount);
	auto Show = [](const TArray<UStaticMeshComponent*>& List, bool bShow)
	{
		for (UStaticMeshComponent* Part : List)
		{
			Part->SetVisibility(bShow);
		}
	};
	for (int32 Seat = 0; Seat < People.Num() && Seat < SeatCount; ++Seat)
	{
		const FSTBSeat New = NewSeats.IsValidIndex(Seat) ? NewSeats[Seat] : FSTBSeat();
		const FSTBSeat Old = Seats[Seat];
		Seats[Seat] = New;
		// Nur anfassen, wenn jemand anderer dort sitzt oder sich etwas geändert hat.
		if (Old.Who == New.Who && Old.bUsed == New.bUsed && Old.bCap == New.bCap)
		{
			continue;
		}
		FSTBPerson& P = People[Seat];
		if (New.bUsed)
		{
			for (UStaticMeshComponent* Part : P.Coat)
			{
				STBShapes::Paint(Part, New.Coat);
			}
			for (UStaticMeshComponent* Part : P.HairParts)
			{
				STBShapes::Paint(Part, New.Hair);
			}
		}
		Show(P.All, New.bUsed);
		for (int32 Style = 0; Style < 3; ++Style)
		{
			Show(P.Styles[Style], New.bUsed && New.HairStyle == Style + 1);
		}
		Show(P.Styles[3], New.bUsed && New.HairStyle != 4 && New.Hat == 0 && !New.bCap);
		for (int32 Hat = 0; Hat < 3; ++Hat)
		{
			Show(P.Hats[Hat], New.bUsed && New.Hat == Hat + 1 && !New.bCap);
		}
		Show(P.Hats[3], New.bUsed && New.bCap);
		Show(P.Glasses, New.bUsed && New.bGlasses);
		Show(P.Beard, New.bUsed && New.bBeard);
	}
}

void ASTBBus::Speak(int32 Seat, float Seconds)
{
	if (People.IsValidIndex(Seat))
	{
		People[Seat].Talk = Seconds;
	}
}

void ASTBBus::SetSuitcase(bool bShow, float X, float Y)
{
	SuitcaseRoot->SetRelativeLocation(FVector(X, Y, 0.f));
	for (UStaticMeshComponent* Part : SuitcaseParts)
	{
		Part->SetVisibility(bShow && bInterior);
	}
}

void ASTBBus::SetStroller(bool bShow, float X, float Y)
{
	StrollerRoot->SetRelativeLocation(FVector(X, Y, 0.f));
	for (UStaticMeshComponent* Part : StrollerParts)
	{
		Part->SetVisibility(bShow && bInterior);
	}
}

void ASTBBus::SetNight(bool bNewNight)
{
	CabinLight->SetVisibility(bNewNight);
}

void ASTBBus::UpdatePeople(float Dt)
{
	// Wer sich aufregt, springt kurz hoch. Bei der Vollbremsung kippen alle nach vorne.
	Clock += Dt;
	UpsetTime = FMath::Max(0.f, UpsetTime - Dt);
	JoltTime = FMath::Max(0.f, JoltTime - Dt);
	const float Lurch = FMath::Sin(JoltTime * PI) * 30.f;
	for (int32 Seat = 0; Seat < Seats.Num() && Seat < People.Num(); ++Seat)
	{
		FSTBPerson& P = People[Seat];
		const FSTBSeat& S = Seats[Seat];
		const float Scale = S.bChild ? 0.74f : 1.f;
		const float Jump = Seat == UpsetSeat ? FMath::Abs(FMath::Sin(UpsetTime * 8.f)) * 18.f * FMath::Min(1.f, UpsetTime) : 0.f;
		const float Breathe = FMath::Sin(Clock * 2.f + Seat) * 0.6f;
		P.Body->SetRelativeLocation(GetSeatOffset(Seat) + FVector(Lurch * 0.3f, 0.f, (S.bChild ? -11.f : 0.f) + Jump + Breathe));
		P.Body->SetRelativeScale3D(FVector(Scale));
		P.Body->SetRelativeRotation(FRotator(-Lurch * 0.6f, 0.f, S.Pose == 1 ? FMath::Sin(Clock * 2.2f) * 12.f : 0.f));

		// Kopf: schaut ab und zu zur Seite, im Schlaf hängt er
		P.Talk = FMath::Max(0.f, P.Talk - Dt);
		const float LookYaw = S.Pose == 2 || P.Talk > 0.f ? 0.f : FMath::Clamp(FMath::Sin(Clock * 0.5f + Seat * 1.7f) * 2.f - 1.f, 0.f, 1.f) * (Seat % 2 == 0 ? 30.f : -30.f);
		P.Head->SetRelativeRotation(FRotator(S.Pose == 2 ? -25.f : 0.f, LookYaw, S.Pose == 2 ? 15.f : 0.f));

		// Mund, Augen und Augenbrauen zeigen die Laune
		const float Open = P.Talk > 0.f ? 0.02f + 0.06f * FMath::Abs(FMath::Sin(Clock * 14.f)) : 0.02f;
		const float Wide = S.Mood >= 4 ? 0.13f : S.Mood <= 1 ? 0.06f : 0.09f;
		P.Mouth->SetRelativeScale3D(FVector(0.02f, Wide, Open));
		const bool bShut = S.Pose == 2 || FMath::Fmod(Clock + Seat * 0.7f, 4.f) < 0.12f;
		P.EyeL->SetRelativeScale3D(FVector(0.04f, 0.05f, bShut ? 0.008f : 0.05f));
		P.EyeR->SetRelativeScale3D(FVector(0.04f, 0.05f, bShut ? 0.008f : 0.05f));
		const float Angry = S.Mood <= 1 ? 22.f : S.Mood == 2 ? 10.f : 0.f;
		P.BrowL->SetRelativeRotation(FRotator(0.f, 0.f, Angry));
		P.BrowR->SetRelativeRotation(FRotator(0.f, 0.f, -Angry));
	}
}

void ASTBBus::SetGoat(bool bShow, float X, float Y, float Yaw)
{
	GoatRoot->SetRelativeLocationAndRotation(FVector(X, Y, 0.f), FRotator(0.f, Yaw, 0.f));
	for (UStaticMeshComponent* Part : GoatParts)
	{
		Part->SetVisibility(bShow && bInterior);
	}
}

void ASTBBus::ApplyView()
{
	ChaseCamera->SetActive(!bDriverView);
	DriverCamera->SetActive(bDriverView);
	for (UStaticMeshComponent* Part : OutsideParts)
	{
		Part->SetVisibility(!bDriverView && !bInterior);
	}
	for (UStaticMeshComponent* Part : CockpitParts)
	{
		Part->SetVisibility(bDriverView || bInterior);
	}
}

void ASTBBus::UpdateEffects(float Dt)
{
	UpdatePeople(Dt);

	if (bBroken)
	{
		SmokeTime += Dt;
		for (int32 i = 0; i < Smoke.Num(); ++i)
		{
			const float Age = FMath::Frac(SmokeTime * 0.6f + i / float(Smoke.Num()));
			Smoke[i]->SetRelativeLocation(FVector(-470.f - Age * 180.f, FMath::Sin(i * 2.f) * 70.f, -60.f + Age * 350.f));
			Smoke[i]->SetRelativeScale3D(FVector(0.3f + Age * 1.2f));
		}
	}

	DoorSlide = FMath::FInterpConstantTo(DoorSlide, bDoorOpen ? 1.f : 0.f, Dt, 1.5f);
	DoorPanel->SetRelativeLocation(FVector(320.f - DoorSlide * 115.f, 133.f + DoorSlide * 6.f, -10.f));
}

void ASTBBus::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const float Dt = FMath::Min(DeltaSeconds, 0.05f);
	UpdateEffects(Dt);

	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC)
	{
		return;
	}

	if (PC->WasInputKeyJustPressed(EKeys::C))
	{
		bDriverView = !bDriverView;
		ApplyView();
	}

	const bool bForwardKey = PC->IsInputKeyDown(EKeys::W);
	const bool bBackKey = PC->IsInputKeyDown(EKeys::S);
	const bool bHandBrake = PC->IsInputKeyDown(EKeys::SpaceBar);

	// W ist Gas vorwärts, S bremst und legt erst im Stand den Rückwärtsgang ein.
	float Drive = 0.f;
	bool bBrake = false;
	if (bForwardKey && !bBackKey)
	{
		if (Speed < -5.f) { bBrake = true; } else { Drive = 1.f; }
	}
	else if (bBackKey && !bForwardKey)
	{
		if (Speed > 5.f) { bBrake = true; } else { Drive = -1.f; }
	}
	if (bDoorOpen)
	{
		Drive = 0.f; // Haltestellenbremse: mit offener Tür fährt der Bus nicht.
	}

	// Pedale werden nach und nach durchgetreten.
	GasPedal = FMath::FInterpConstantTo(GasPedal, FMath::Abs(Drive), Dt, Drive != 0.f ? 1.2f : 4.f);
	BrakePedal = FMath::FInterpConstantTo(BrakePedal, bBrake ? 1.f : 0.f, Dt, bBrake ? 1.5f : 5.f);

	const float OldSpeed = Speed;
	if (Drive > 0.f)
	{
		Speed += Acceleration * GasPedal * (1.f - 0.6f * FMath::Clamp(Speed / MaxForward, 0.f, 1.f)) * Dt;
	}
	else if (Drive < 0.f)
	{
		Speed -= Acceleration * 0.6f * GasPedal * Dt;
	}
	const float Stopping = (Drive == 0.f ? RollDrag : 0.f) + BrakeForce * BrakePedal + (bHandBrake || bDoorOpen ? HandBrake : 0.f);
	Speed = FMath::FInterpConstantTo(Speed, 0.f, Dt, Stopping);
	Speed = FMath::Clamp(Speed, -MaxReverse, MaxForward);
	if (bBroken)
	{
		// Notlauf: der Bus rollt aus und schafft nur noch Schritttempo.
		const float Limp = FMath::Clamp(Speed, -150.f, 280.f);
		Speed = FMath::FInterpConstantTo(Speed, Limp, Dt, 250.f);
	}
	Driven += FMath::Abs(Speed) * Dt;

	// Lenkrad: dreht langsam, stellt sich beim Rollen von selbst gerade.
	const float Steer = (PC->IsInputKeyDown(EKeys::D) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::A) ? 1.f : 0.f);
	const float SpeedShare = FMath::Clamp(FMath::Abs(Speed) / MaxForward, 0.f, 1.f);
	const float Limit = FMath::Lerp(MaxSteer, 8.f, FMath::Sqrt(SpeedShare));
	if (Steer != 0.f)
	{
		SteerAngle = FMath::FInterpConstantTo(SteerAngle, Steer * Limit, Dt, SteerRate);
	}
	else if (FMath::Abs(Speed) > 20.f)
	{
		SteerAngle = FMath::FInterpConstantTo(SteerAngle, 0.f, Dt, SteerRate * 0.8f);
	}
	SteerAngle = FMath::Clamp(SteerAngle, -MaxSteer, MaxSteer);

	// Gedreht wird um die Hinterachse, so schwenkt die Front wie beim echten Bus aus.
	const float YawRate = FMath::RadiansToDegrees(Speed / WheelBase * FMath::Tan(FMath::DegreesToRadians(SteerAngle)));
	const FVector OldForward = GetActorForwardVector();
	const FRotator OldRotation = GetActorRotation();
	const FRotator NewRotation(0.f, OldRotation.Yaw + YawRate * Dt, 0.f);
	const FVector Rear = GetActorLocation() - OldForward * (WheelBase / 2.f) + OldForward * Speed * Dt;
	const FVector Target = Rear + NewRotation.Vector() * (WheelBase / 2.f);

	const FVector Delta = Target - GetActorLocation();
	FHitResult Hit;
	SetActorRotation(NewRotation);
	AddActorWorldOffset(Delta, true, &Hit);
	if (Hit.bBlockingHit)
	{
		SetActorRotation(OldRotation);
		Speed = 0.f;
	}

	// Aufbau nickt beim Bremsen und neigt sich in der Kurve.
	const float Accel = (Speed - OldSpeed) / FMath::Max(Dt, 0.001f);
	Pitch = FMath::FInterpTo(Pitch, FMath::Clamp(Accel / 250.f, -2.f, 2.f), Dt, 3.f);
	Roll = FMath::FInterpTo(Roll, FMath::Clamp(-YawRate * Speed / 8000.f, -3.f, 3.f), Dt, 3.f);
	Chassis->SetRelativeRotation(FRotator(Pitch, 0.f, Roll));

	SteeringWheel->SetRelativeRotation(FRotator(25.f, 0.f, 0.f).Quaternion() * FRotator(0.f, SteerAngle * 6.f, 0.f).Quaternion());
}
