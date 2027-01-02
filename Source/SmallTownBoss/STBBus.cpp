#include "STBBus.h"
#include "STBWalker.h"
#include "STBShapes.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputCoreTypes.h"
#include "Modules/ModuleManager.h"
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
	// Vordertür: dunkle Öffnung und zwei Flügel mit Fenster an Scharnieren
	DoorGap = AddPart(TEXT("DoorGap"), Chassis, FVector(320, 131.5f, -10), FVector(108, 1, 208), Black, Cube.Object);
	OutsideParts.Add(DoorGap);
	HingeRear = CreateDefaultSubobject<USceneComponent>(TEXT("HingeRear"));
	HingeRear->SetupAttachment(Chassis);
	HingeRear->SetRelativeLocation(FVector(265.f, 134.f, -10.f));
	HingeFront = CreateDefaultSubobject<USceneComponent>(TEXT("HingeFront"));
	HingeFront->SetupAttachment(Chassis);
	HingeFront->SetRelativeLocation(FVector(375.f, 134.f, -10.f));
	BlockExteriorExtras.Add(AddPart(TEXT("LeafRear"), HingeRear, FVector(27, 0, 0), FVector(53, 6, 210), Cream, Cube.Object));
	BlockExteriorExtras.Add(AddPart(TEXT("LeafFront"), HingeFront, FVector(-27, 0, 0), FVector(53, 6, 210), Cream, Cube.Object));
	BlockExteriorExtras.Add(AddPart(TEXT("PaneRear"), HingeRear, FVector(27, 3.5f, 45), FVector(38, 2, 90), Glass, Cube.Object));
	BlockExteriorExtras.Add(AddPart(TEXT("PaneFront"), HingeFront, FVector(-27, 3.5f, 45), FVector(38, 2, 90), Glass, Cube.Object));
	BlockExteriorExtras.Add(AddPart(TEXT("WheelFL"), Body, FVector(290, -125, -110), FVector(100, 40, 80), Black, Cube.Object));
	BlockExteriorExtras.Add(AddPart(TEXT("WheelFR"), Body, FVector(290, 125, -110), FVector(100, 40, 80), Black, Cube.Object));
	BlockExteriorExtras.Add(AddPart(TEXT("WheelRL"), Body, FVector(-290, -125, -110), FVector(100, 40, 80), Black, Cube.Object));
	BlockExteriorExtras.Add(AddPart(TEXT("WheelRR"), Body, FVector(-290, 125, -110), FVector(100, 40, 80), Black, Cube.Object));

	// Optionales echtes 3D-Busmodell aus /Game/Fahrzeuge/Bus (oder Reisebus)
	CustomBodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CustomBodyMesh"));
	CustomBodyMesh->SetupAttachment(Chassis);
	CustomBodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CustomBodyMesh->SetVisibility(false);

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

	// Echter 3D-Innenraum für alle 4 Privatautos (dunkle Kabine, Dachhimmel, Türverkleidung, Armaturenbrett mit Tacho/Radio, Rückspiegel, Lenkrad, Sitze & Rückbank!)
	const FLinearColor CarDashCol(0.07f, 0.07f, 0.08f);
	const FLinearColor CarTrimCol(0.11f, 0.10f, 0.10f);
	const FLinearColor CarRoofCol(0.22f, 0.21f, 0.19f);
	const FLinearColor CarSeatCol(0.24f, 0.13f, 0.07f);
	const FLinearColor CarFloorCol(0.05f, 0.05f, 0.05f);
	auto CarIn = [&](const TCHAR* Name, const FVector& Off, const FVector& Sz, const FLinearColor& Col, UStaticMesh* Shape) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* P = AddPart(Name, Chassis, Off, Sz, Col, Shape);
		P->SetCastShadow(false);
		P->SetVisibility(false);
		CarInteriorParts.Add(P);
		return P;
	};
	// Kompakte dunkle Kabinen-Wanne & Armaturenbrett (garantiert 100 % innerhalb von Auto, Lieferwagen & flacher Chef-Limousine!)
	CarIn(TEXT("CarFloor"),     FVector(-4,   0, -118), FVector(152, 104,   8), CarFloorCol, Cube.Object);
	CarIn(TEXT("CarFirewall"),  FVector( 68,   0,  -96), FVector( 10, 102,  46), CarFloorCol, Cube.Object);
	CarIn(TEXT("CarDoorL"),     FVector(-4, -50,  -98), FVector(142,   5,  38), CarTrimCol,  Cube.Object);
	CarIn(TEXT("CarDoorR"),     FVector(-4,  50,  -98), FVector(142,   5,  38), CarTrimCol,  Cube.Object);
	CarIn(TEXT("CarRearWall"),  FVector(-78,  0,  -94), FVector(  8, 100,  46), CarTrimCol,  Cube.Object);
	// Detailliertes Armaturenbrett mit Tacho-Anzeige, Radio & Schalthebel
	CarIn(TEXT("CarDash"),      FVector( 56,   0,  -74), FVector( 28, 100,  20), CarDashCol,  Cube.Object);
	CarIn(TEXT("CarCluster"),   FVector( 50, -26,  -62), FVector( 10,  32,  10), FLinearColor(0.06f, 0.28f, 0.36f), Cube.Object);
	CarIn(TEXT("CarRadio"),     FVector( 50,   0,  -68), FVector( 10,  22,   8), FLinearColor(0.16f, 0.24f, 0.16f), Cube.Object);
	CarIn(TEXT("CarConsole"),   FVector( 12,   0, -100), FVector( 96,  18,  28), CarDashCol,  Cube.Object);
	CarIn(TEXT("CarShifter"),   FVector( 28,   0,  -82), FVector(  4,   4,  22), Grey,        Cylinder.Object);
	// Fahrer- & Beifahrersitz (kompakt, unter Dachhöhe)
	for (const float SY : { -26.f, 26.f })
	{
		const bool bL = SY < 0.f;
		CarIn(bL ? TEXT("CarSeatFL") : TEXT("CarSeatFR"),   FVector(  4, SY, -104), FVector(40, 36, 12), CarSeatCol, Cube.Object);
		CarIn(bL ? TEXT("CarBackFL") : TEXT("CarBackFR"),   FVector(-14, SY,  -82), FVector(10, 36, 40), CarSeatCol, Cube.Object);
	}
	// Rückbank (kompakt)
	CarIn(TEXT("CarRearSeat"),  FVector(-52,  0, -104), FVector(38,  92, 12), CarSeatCol, Cube.Object);
	CarIn(TEXT("CarRearBack"),  FVector(-68,  0,  -82), FVector(10,  92, 38), CarSeatCol, Cube.Object);
	// Drehbares Auto-Lenkrad + Lenksäule
	CarIn(TEXT("CarSteerCol"),  FVector( 46, -26,  -68), FVector(18,   6,   6), Black,       Cube.Object);
	CarSteeringWheel = CarIn(TEXT("CarSteer"), FVector(38, -26, -62), FVector(28, 28, 4), Black, Cylinder.Object);
	(void)CarRoofCol;
	CarSteeringWheel->SetRelativeRotation(FRotator(68.f, 0.f, 0.f));
	UStaticMeshComponent* CarSpoke = AddPart(TEXT("CarSteerSpoke"), CarSteeringWheel, FVector(0, 0, 50), FVector(100, 100, 100), Cream, Cube.Object);
	CarSpoke->SetRelativeScale3D(FVector(0.14f, 0.88f, 0.32f));
	CarSpoke->SetVisibility(false);
	CarInteriorParts.Add(CarSpoke);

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

	// Innenraum wie im Konzeptbild: Holz, Creme, rotbraunes Leder, Messing und Gepäcknetze
	const FLinearColor Floor(0.09f, 0.045f, 0.02f);
	const FLinearColor Plank(0.05f, 0.025f, 0.012f);
	const FLinearColor Wood(0.22f, 0.09f, 0.025f);
	const FLinearColor Ivory(0.72f, 0.6f, 0.38f);
	const FLinearColor Leatherette(0.2f, 0.025f, 0.012f);
	const FLinearColor Brass(0.6f, 0.38f, 0.09f);
	const FLinearColor Lamp(1.0f, 0.85f, 0.45f);
	auto Inside = [&](const FString& PartName, const FVector& Offset, const FVector& Size, const FLinearColor& Color, UStaticMesh* Shape)
	{
		UStaticMeshComponent* Part = AddPart(FName(*PartName), Chassis, Offset, Size, Color, Shape);
		Part->SetCastShadow(false); // sonst wird es drinnen finster
		InteriorParts.Add(Part);
	};
	Inside(TEXT("Floor"), FVector(0, 0, -75), FVector(900, 260, 10), Floor, Cube.Object);
	for (int32 i = 0; i < 5; ++i)
	{
		Inside(FString::Printf(TEXT("Plank%d"), i), FVector(0, -40.f + i * 20.f, -69.5f), FVector(890, 2, 1), Plank, Cube.Object);
	}
	Inside(TEXT("WallL"), FVector(0, -127, -40), FVector(900, 6, 60), Wood, Cube.Object);
	Inside(TEXT("WallR"), FVector(-90, 127, -40), FVector(720, 6, 60), Wood, Cube.Object);
	Inside(TEXT("WallBack"), FVector(-447, 0, -25), FVector(6, 260, 90), Wood, Cube.Object);
	Inside(TEXT("TrimL"), FVector(0, -123, -9), FVector(900, 5, 6), Brass, Cube.Object);
	Inside(TEXT("TrimR"), FVector(-90, 123, -9), FVector(720, 5, 6), Brass, Cube.Object);
	Inside(TEXT("FrameL"), FVector(0, -127, 99), FVector(900, 8, 22), Ivory, Cube.Object);
	Inside(TEXT("FrameR"), FVector(0, 127, 99), FVector(900, 8, 22), Ivory, Cube.Object);
	Inside(TEXT("FrameBack"), FVector(-447, 0, 99), FVector(8, 260, 22), Ivory, Cube.Object);
	Inside(TEXT("Ceiling"), FVector(-20, 0, 138), FVector(860, 180, 6), Ivory, Cube.Object);
	Inside(TEXT("CurveL"), FVector(-20, -110, 124), FVector(860, 6, 48), Ivory, Cube.Object);
	Inside(TEXT("CurveR"), FVector(-20, 110, 124), FVector(860, 6, 48), Ivory, Cube.Object);
	for (int32 i = 0; i < 6; ++i)
	{
		const float X = -445.f + i * 160.f;
		Inside(FString::Printf(TEXT("PostL%d"), i), FVector(X, -127, 40), FVector(12, 7, 100), Ivory, Cube.Object);
		Inside(FString::Printf(TEXT("PostR%d"), i), FVector(X, 127, 40), FVector(12, 7, 100), Ivory, Cube.Object);
	}
	for (const float Side : { -1.f, 1.f })
	{
		const TCHAR* Which = Side < 0.f ? TEXT("L") : TEXT("R");
		// Gepäcknetz mit Paketen, Haltestange und Schlaufen
		Inside(FString::Printf(TEXT("Rack%s"), Which), FVector(-70, Side * 108, 80), FVector(740, 34, 3), Brass, Cube.Object);
		Inside(FString::Printf(TEXT("RackEdge%s"), Which), FVector(-70, Side * 91, 87), FVector(740, 3, 3), Brass, Cube.Object);
		Inside(FString::Printf(TEXT("Rail%s"), Which), FVector(-60, Side * 46, 118), FVector(5, 5, 740), Brass, Cylinder.Object);
		InteriorParts.Last()->SetRelativeRotation(FRotator(90.f, 0.f, 0.f));
		for (int32 i = 0; i < 5; ++i)
		{
			const float X = -360.f + i * 140.f;
			Inside(FString::Printf(TEXT("Strap%s%d"), Which, i), FVector(X, Side * 46, 108), FVector(3, 3, 18), Plank, Cube.Object);
			Inside(FString::Printf(TEXT("Loop%s%d"), Which, i), FVector(X, Side * 46, 96), FVector(4, 14, 10), Plank, Sphere.Object);
			const FLinearColor Parcel = i % 3 == 0 ? Wood : i % 3 == 1 ? FLinearColor(0.35f, 0.2f, 0.07f) : FLinearColor(0.05f, 0.09f, 0.05f);
			Inside(FString::Printf(TEXT("Parcel%s%d"), Which, i), FVector(X + Side * 30, Side * 108, 92), FVector(46 + (i % 2) * 18, 28, 20 + (i % 3) * 5), Parcel, Cube.Object);
		}
	}
	for (int32 i = 0; i < 4; ++i)
	{
		Inside(FString::Printf(TEXT("CeilLamp%d"), i), FVector(-330.f + i * 200.f, 0, 133), FVector(36, 36, 8), Lamp, Sphere.Object);
	}
	for (int32 Seat = 0; Seat < SeatCount; ++Seat)
	{
		const FVector At = GetSeatOffset(Seat);
		Inside(FString::Printf(TEXT("Seat%d"), Seat), FVector(At.X, At.Y, -45), FVector(48, 60, 12), Leatherette, Cube.Object);
		SeatMeshes.Add(InteriorParts.Last());
		Inside(FString::Printf(TEXT("SeatBack%d"), Seat), FVector(At.X - 26, At.Y, -12), FVector(11, 60, 62), Leatherette, Cube.Object);
		SeatMeshes.Add(InteriorParts.Last());
		Inside(FString::Printf(TEXT("SeatTop%d"), Seat), FVector(At.X - 26, At.Y, 19), FVector(11, 60, 14), Leatherette, Cylinder.Object);
		InteriorParts.Last()->SetRelativeRotation(FRotator(0.f, 0.f, 90.f));
		InteriorParts.Last()->SetRelativeScale3D(FVector(0.14f, 0.14f, 0.60f));
		SeatMeshes.Add(InteriorParts.Last());
		Inside(FString::Printf(TEXT("Grip%d"), Seat), FVector(At.X - 26, At.Y, 30), FVector(5, 44, 4), Brass, Cube.Object);
		SeatMeshes.Add(InteriorParts.Last());
		Inside(FString::Printf(TEXT("Leg%d"), Seat), FVector(At.X, At.Y, -61), FVector(8, 40, 20), Plank, Cube.Object);
		SeatMeshes.Add(InteriorParts.Last());
	}
	Ball = AddPart(TEXT("PaperBall"), Chassis, FVector::ZeroVector, FVector(14, 14, 14), FLinearColor(0.85f, 0.85f, 0.8f), Sphere.Object);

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

	// Scheinwerfer & Rücklichter
	HeadlightMeshes.Add(AddPart(TEXT("HeadLampL"), Chassis, FVector(452, -92, -45), FVector(8, 28, 18), FLinearColor(0.95f, 0.9f, 0.7f), Cube.Object));
	HeadlightMeshes.Add(AddPart(TEXT("HeadLampR"), Chassis, FVector(452, 92, -45), FVector(8, 28, 18), FLinearColor(0.95f, 0.9f, 0.7f), Cube.Object));
	TaillightMeshes.Add(AddPart(TEXT("TailLampL"), Chassis, FVector(-452, -92, -45), FVector(8, 30, 18), FLinearColor(0.55f, 0.02f, 0.02f), Cube.Object));
	TaillightMeshes.Add(AddPart(TEXT("TailLampR"), Chassis, FVector(-452, 92, -45), FVector(8, 30, 18), FLinearColor(0.55f, 0.02f, 0.02f), Cube.Object));

	HeadlightL = CreateDefaultSubobject<USpotLightComponent>(TEXT("HeadlightL"));
	HeadlightL->SetupAttachment(Chassis);
	HeadlightL->SetRelativeLocation(FVector(460.f, -92.f, -40.f));
	HeadlightL->SetRelativeRotation(FRotator(-8.f, 0.f, 0.f));
	HeadlightL->SetInnerConeAngle(22.f);
	HeadlightL->SetOuterConeAngle(46.f);
	HeadlightL->SetAttenuationRadius(4500.f);
	HeadlightL->SetIntensity(0.f);
	HeadlightL->SetLightColor(FLinearColor(1.0f, 0.95f, 0.82f));
	HeadlightL->SetCastShadows(false);

	HeadlightR = CreateDefaultSubobject<USpotLightComponent>(TEXT("HeadlightR"));
	HeadlightR->SetupAttachment(Chassis);
	HeadlightR->SetRelativeLocation(FVector(460.f, 92.f, -40.f));
	HeadlightR->SetRelativeRotation(FRotator(-8.f, 0.f, 0.f));
	HeadlightR->SetInnerConeAngle(22.f);
	HeadlightR->SetOuterConeAngle(46.f);
	HeadlightR->SetAttenuationRadius(4500.f);
	HeadlightR->SetIntensity(0.f);
	HeadlightR->SetLightColor(FLinearColor(1.0f, 0.95f, 0.82f));
	HeadlightR->SetCastShadows(false);

	TaillightGlow = CreateDefaultSubobject<UPointLightComponent>(TEXT("TaillightGlow"));
	TaillightGlow->SetupAttachment(Chassis);
	TaillightGlow->SetRelativeLocation(FVector(-475.f, 0.f, -45.f));
	TaillightGlow->SetAttenuationRadius(650.f);
	TaillightGlow->SetIntensity(0.f);
	TaillightGlow->SetLightColor(FLinearColor(1.0f, 0.08f, 0.04f));
	TaillightGlow->SetCastShadows(false);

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

	// Verlorene Sachen und Gepäck
	{
		const FLinearColor Pink(0.7f, 0.18f, 0.2f);
		const FLinearColor White(0.85f, 0.83f, 0.75f);
		const FLinearColor Feather(0.35f, 0.13f, 0.03f);
		const FLinearColor Comb(0.8f, 0.02f, 0.01f);
		const FLinearColor Beak(0.85f, 0.55f, 0.03f);
		const FLinearColor Card(0.3f, 0.17f, 0.06f);
		for (int32 i = 0; i < ItemCount; ++i)
		{
			USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(FName(*FString::Printf(TEXT("Item%d"), i)));
			Root->SetupAttachment(Chassis);
			ItemRoots.Add(Root);
		}
		auto Piece = [&](int32 Holder, const FVector& Offset, const FVector& Size, const FLinearColor& Color, UStaticMesh* Shape)
		{
			ItemParts.Add(AddPart(FName(*FString::Printf(TEXT("ItemPart%d"), ItemParts.Num())), ItemRoots[Holder], Offset, Size, Color, Shape));
			ItemOwner.Add(Holder);
		};
		Piece(0, FVector(0, 0, -67), FVector(14, 18, 4), Pink, Sphere.Object);
		Piece(0, FVector(3, 0, -64), FVector(7, 14, 3), White, Cube.Object);
		Piece(1, FVector(0, 0, -50), FVector(34, 24, 24), Feather, Sphere.Object);
		Piece(1, FVector(16, 0, -34), FVector(14, 14, 14), Feather, Sphere.Object);
		Piece(1, FVector(16, 0, -25), FVector(8, 3, 7), Comb, Cube.Object);
		Piece(1, FVector(25, 0, -35), FVector(8, 5, 4), Beak, Cube.Object);
		Piece(1, FVector(-18, 0, -42), FVector(12, 10, 18), Feather, Cube.Object);
		Piece(1, FVector(2, -6, -65), FVector(3, 3, 10), Beak, Cube.Object);
		Piece(1, FVector(2, 6, -65), FVector(3, 3, 10), Beak, Cube.Object);
		Piece(2, FVector(0, 0, -56), FVector(40, 32, 26), Card, Cube.Object);
		Piece(2, FVector(0, 0, -56), FVector(41, 4, 27), White, Cube.Object);

		// Wackeldackel
		const FLinearColor Fur2(0.25f, 0.09f, 0.02f);
		const FLinearColor Dark(0.02f, 0.01f, 0.005f);
		DackelParts.Add(AddPart(TEXT("DackelBody"), Chassis, FVector(428, -22, 27), FVector(8, 22, 9), Fur2, Cube.Object));
		DackelHead = CreateDefaultSubobject<USceneComponent>(TEXT("DackelHead"));
		DackelHead->SetupAttachment(Chassis);
		DackelHead->SetRelativeLocation(FVector(428, -11, 33));
		CustomDackelMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CustomDackelMesh"));
		CustomDackelMesh->SetupAttachment(DackelHead);
		CustomDackelMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		CustomDackelMesh->SetVisibility(false);
		DackelParts.Add(AddPart(TEXT("DackelSkull"), DackelHead, FVector(0, 3, 3), FVector(8, 9, 8), Fur2, Sphere.Object));
		DackelParts.Add(AddPart(TEXT("DackelEarA"), DackelHead, FVector(-4, 2, 1), FVector(2, 4, 9), Dark, Cube.Object));
		DackelParts.Add(AddPart(TEXT("DackelEarB"), DackelHead, FVector(4, 2, 1), FVector(2, 4, 9), Dark, Cube.Object));
		DackelParts.Add(AddPart(TEXT("DackelNose"), DackelHead, FVector(0, 8, 3), FVector(3, 3, 3), Dark, Sphere.Object));
	}

	// Haufen der Goaß, samt Dampf darüber
	const FLinearColor Dung(0.09f, 0.04f, 0.01f);
	const FLinearColor Stink(0.25f, 0.45f, 0.05f);
	for (int32 i = 0; i < PileCount; ++i)
	{
		USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(FName(*FString::Printf(TEXT("Pile%d"), i)));
		Root->SetupAttachment(Chassis);
		PileRoots.Add(Root);
		auto Lump = [&](const TCHAR* PartName, const FVector& Offset, const FVector& Size, const FLinearColor& Color)
		{
			PileParts.Add(AddPart(FName(*FString::Printf(TEXT("%s%d"), PartName, i)), Root, Offset, Size, Color, Sphere.Object));
		};
		Lump(TEXT("DungA"), FVector(0, 0, -65), FVector(28, 28, 10), Dung);
		Lump(TEXT("DungB"), FVector(2, 0, -58), FVector(19, 19, 10), Dung);
		Lump(TEXT("DungC"), FVector(3, 0, -51), FVector(10, 10, 10), Dung);
		Lump(TEXT("StinkA"), FVector(-6, -7, -34), FVector(4, 4, 14), Stink);
		Lump(TEXT("StinkB"), FVector(7, 6, -26), FVector(4, 4, 14), Stink);
	}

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
	CameraArm = Arm;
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
	Seats.SetNum(SeatCount);
	for (FSTBPerson& P : People)
	{
		for (UStaticMeshComponent* Part : P.All)
		{
			Part->SetVisibility(false);
		}
	}
	SetPassengers(TArray<FSTBSeat>());
	SetGoat(false, 0.f, 0.f, 0.f);
	for (int32 i = 0; i < ItemCount; ++i)
	{
		SetItem(i, false, 0.f, 0.f, 0.f);
	}
	SetDackel(false);
	for (int32 i = 0; i < PileCount; ++i)
	{
		SetPile(i, false, 0.f, 0.f);
	}
	SetSuitcase(false, 0.f, 0.f);
	SetStroller(false, 0.f, 0.f);
	// Suche nach echtem 3D-Bus in /Game/Fahrzeuge (z. B. Bus oder Reisebus)
	{
		IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
		TArray<FAssetData> Assets;
		Registry.GetAssetsByPath(FName(TEXT("/Game/Fahrzeuge")), Assets, true);
		for (const FAssetData& Data : Assets)
		{
			if (Data.AssetClassPath.GetAssetName() != FName(TEXT("StaticMesh")))
			{
				continue;
			}
			const FString PkgLower = Data.PackagePath.ToString().ToLower();
			const FString Key = (PkgLower + TEXT("_") + Data.AssetName.ToString().ToLower());
			if (PkgLower.StartsWith(TEXT("/game/fahrzeuge/reisebus")) || Key.Contains(TEXT("reisebus")) || Key.Contains(TEXT("modernbus")))
			{
				if (!ModernBusMesh)
				{
					ModernBusMesh = Cast<UStaticMesh>(Data.GetAsset());
				}
			}
			else if (PkgLower.StartsWith(TEXT("/game/fahrzeuge/bus/")) || PkgLower == TEXT("/game/fahrzeuge/bus"))
			{
				if (!StandardBusMesh)
				{
					StandardBusMesh = Cast<UStaticMesh>(Data.GetAsset());
				}
			}
			else if (PkgLower.StartsWith(TEXT("/game/fahrzeuge/auto/")) || PkgLower == TEXT("/game/fahrzeuge/auto"))
			{
				if (!PrivateCarMeshes[0])
				{
					PrivateCarMeshes[0] = Cast<UStaticMesh>(Data.GetAsset());
				}
			}
			else if (PkgLower.StartsWith(TEXT("/game/fahrzeuge/lieferwagen")))
			{
				if (!PrivateCarMeshes[1])
				{
					PrivateCarMeshes[1] = Cast<UStaticMesh>(Data.GetAsset());
				}
			}
			else if (PkgLower.StartsWith(TEXT("/game/fahrzeuge/traktor")))
			{
				if (!PrivateCarMeshes[2])
				{
					PrivateCarMeshes[2] = Cast<UStaticMesh>(Data.GetAsset());
				}
			}
			else if (PkgLower.StartsWith(TEXT("/game/fahrzeuge/limo")))
			{
				if (!PrivateCarMeshes[3])
				{
					PrivateCarMeshes[3] = Cast<UStaticMesh>(Data.GetAsset());
				}
			}
		}
		RefreshCustomBodyMesh();
		// Suche nach echtem 3D-Wackeldackel in /Game/Deko/Wackeldackel fürs Armaturenbrett
		TArray<FAssetData> DekoAssets;
		Registry.GetAssetsByPath(FName(TEXT("/Game/Deko")), DekoAssets, true);
		for (const FAssetData& Data : DekoAssets)
		{
			if (Data.AssetClassPath.GetAssetName() != FName(TEXT("StaticMesh")))
			{
				continue;
			}
			const FString Key = (Data.PackagePath.ToString() + TEXT("_") + Data.AssetName.ToString()).ToLower();
			if (Key.Contains(TEXT("wackeldackel")) || Key.Contains(TEXT("wackeldeckel")) || Key.Contains(TEXT("dackel")))
			{
				if (UStaticMesh* DogMesh = Cast<UStaticMesh>(Data.GetAsset()); DogMesh && CustomDackelMesh)
				{
					CustomDackelMesh->SetStaticMesh(DogMesh);
					const FBoxSphereBounds Bounds = DogMesh->GetBounds();
					const float SizeZ = FMath::Max(1.f, static_cast<float>(Bounds.BoxExtent.Z * 2.0));
					const float Scale = 22.f / SizeZ;
					const float MinZ = static_cast<float>(Bounds.Origin.Z - Bounds.BoxExtent.Z);
					CustomDackelMesh->SetRelativeScale3D(FVector(Scale));
					CustomDackelMesh->SetRelativeLocation(FVector(0.f, -8.f, -12.f - MinZ * Scale));
					CustomDackelMesh->SetRelativeRotation(FRotator(0.f, 180.f, 0.f));
					break;
				}
			}
		}
	}
	SetNight(false);
	SetBall(false, FVector::ZeroVector);
	ApplyView();
}

UStaticMesh* ASTBBus::GetPrivateCarMesh(int32 CarKind) const
{
	if (CarKind >= 1 && CarKind <= 4)
	{
		return PrivateCarMeshes[CarKind - 1];
	}
	return nullptr;
}

void ASTBBus::SetPrivateCarMode(int32 CarKind)
{
	PrivateCarMode = FMath::Clamp(CarKind, 0, 4);
	Speed = 0.f;
	GasPedal = 0.f;
	BrakePedal = 0.f;
	SteerAngle = 0.f;
	bDoorOpen = false;
	if (PrivateCarMode > 0)
	{
		bDriverView = false;
		bInterior = false;
		if (Body)
		{
			Body->SetBoxExtent(FVector(205.f, 92.f, 105.f));
		}
		if (CameraArm)
		{
			CameraArm->TargetArmLength = 760.f;
			CameraArm->SetRelativeLocation(FVector(0.f, 0.f, 125.f));
		}
		if (DriverCamera)
		{
			// Echte Cockpit-Kamera genau auf Augenhöhe hinter Lenkrad & Armaturenbrett!
			DriverCamera->SetRelativeLocation(FVector(14.f, -32.f, -38.f));
		}
	}
	else
	{
		if (Body)
		{
			Body->SetBoxExtent(FVector(450.f, 130.f, 150.f));
		}
		if (CameraArm)
		{
			CameraArm->TargetArmLength = 1350.f;
			CameraArm->SetRelativeLocation(FVector(0.f, 0.f, 220.f));
		}
		if (DriverCamera)
		{
			DriverCamera->SetRelativeLocation(FVector(365.f, -65.f, 82.f));
		}
	}
	RefreshCustomBodyMesh();
	ApplyView();
}

void ASTBBus::RefreshCustomBodyMesh()
{
	if (!CustomBodyMesh)
	{
		return;
	}
	UStaticMesh* Chosen = PrivateCarMode > 0
		? GetPrivateCarMesh(PrivateCarMode)
		: ((bModernBus && ModernBusMesh) ? ModernBusMesh : StandardBusMesh);
	CustomBodyMesh->SetStaticMesh(Chosen);
	if (!Chosen)
	{
		CustomBodyMesh->SetVisibility(false);
		return;
	}
	const FBoxSphereBounds Bounds = Chosen->GetBounds();
	const float SizeX = FMath::Max(1.f, static_cast<float>(Bounds.BoxExtent.X * 2.0));
	const float SizeY = FMath::Max(1.f, static_cast<float>(Bounds.BoxExtent.Y * 2.0));
	const float SizeZ = FMath::Max(1.f, static_cast<float>(Bounds.BoxExtent.Z * 2.0));

	// Alle Meshy-3D-Fahrzeuge (Bus, Reisebus, PKW, Lieferwagen, Traktor, Limo) schauen entlang -Y -> +90° dreht die Front exakt nach vorne (+X)!
	const bool bLongIsY = SizeY > SizeX * 1.05f;
	const float YawOffset = bLongIsY ? 90.f : 180.f;
	const float LongAxis = bLongIsY ? SizeY : SizeX;
	const float ShortAxis = bLongIsY ? SizeX : SizeY;

	float TargetL = 900.f, TargetW = 275.f, TargetH = 300.f, FloorZ = -150.f;
	if (PrivateCarMode == 1)      { TargetL = 365.f; TargetW = 165.f; TargetH = 152.f; FloorZ = -150.f; }
	else if (PrivateCarMode == 2) { TargetL = 465.f; TargetW = 190.f; TargetH = 215.f; FloorZ = -150.f; }
	else if (PrivateCarMode == 3) { TargetL = 325.f; TargetW = 180.f; TargetH = 215.f; FloorZ = -150.f; }
	else if (PrivateCarMode == 4) { TargetL = 425.f; TargetW = 172.f; TargetH = 152.f; FloorZ = -150.f; }

	const float UniformScale = FMath::Min(TargetL / LongAxis, FMath::Min((TargetW / ShortAxis) * 1.15f, (TargetH / SizeZ) * 1.15f));
	const float MinZ = static_cast<float>(Bounds.Origin.Z - Bounds.BoxExtent.Z);
	const FRotator LocalRot(0.f, YawOffset, 0.f);
	const FVector LocalOff = LocalRot.RotateVector(FVector(-Bounds.Origin.X, -Bounds.Origin.Y, 0.0) * UniformScale)
		+ FVector(0.f, 0.f, FloorZ - MinZ * UniformScale);

	CustomBodyMesh->SetRelativeLocation(LocalOff);
	CustomBodyMesh->SetRelativeRotation(LocalRot);
	CustomBodyMesh->SetRelativeScale3D(FVector(UniformScale));
	UE_LOG(LogTemp, Display, TEXT("STB: 3D-Spielerfahrzeug (Mode %d) geladen -> %s (Scale %.2f)"), PrivateCarMode, *Chosen->GetName(), UniformScale);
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
	// Klassischer Bus: 5 Reihen (10 Sitze). Moderner Reisebus: 7 Reihen (14 Sitze). Alle bleiben sicher im Innenraum!
	const int32 Active = ActiveSeatCount();
	const int32 ClampedSeat = FMath::Clamp(Seat, 0, Active - 1);
	const float StartX = bModernBus ? 155.f : 120.f;
	const float StepX = bModernBus ? 88.f : 112.f;
	const float X = FMath::Clamp(StartX - (ClampedSeat / 2) * StepX, -385.f, 220.f);
	return FVector(X, ClampedSeat % 2 == 0 ? -90.f : 90.f, 0.f);
}

void ASTBBus::UpdateSeatLayout()
{
	const int32 Active = ActiveSeatCount();
	for (int32 Seat = 0; Seat < SeatCount; ++Seat)
	{
		const FVector At = GetSeatOffset(Seat);
		const bool bShow = Seat < Active && ShowsInside();
		const float Zs[5] = { -45.f, -12.f, 19.f, 30.f, -61.f };
		const float Xs[5] = { 0.f, -26.f, -26.f, -26.f, 0.f };
		for (int32 m = 0; m < 5; ++m)
		{
			const int32 Idx = Seat * 5 + m;
			if (SeatMeshes.IsValidIndex(Idx) && SeatMeshes[Idx])
			{
				SeatMeshes[Idx]->SetRelativeLocation(FVector(At.X + Xs[m], At.Y, Zs[m]));
				SeatMeshes[Idx]->SetVisibility(bShow);
			}
		}
	}
}

void ASTBBus::SetModernBus(bool bModern)
{
	bModernBus = bModern;
	const FLinearColor BodyColor = bModernBus ? FLinearColor(0.03f, 0.14f, 0.42f) : FLinearColor(0.6f, 0.03f, 0.02f);
	for (int32 i : { 0, 2 })
	{
		if (OutsideParts.IsValidIndex(i) && OutsideParts[i])
		{
			STBShapes::Paint(OutsideParts[i], BodyColor);
		}
	}
	for (int32 i : { 1, 2, 3, 5 })
	{
		if (CockpitParts.IsValidIndex(i) && CockpitParts[i])
		{
			STBShapes::Paint(CockpitParts[i], BodyColor);
		}
	}
	RefreshCustomBodyMesh();
	ApplyView();
	UpdateSeatLayout();
	RefreshPassengersVisibility();
}

void ASTBBus::SetInterior(bool bOn)
{
	bInterior = bOn;
	LookYaw = 0.f;
	LookPitch = 0.f;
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
	const FLinearColor Brass(0.25f, 0.14f, 0.03f);

	P.Body = CreateDefaultSubobject<USceneComponent>(FName(*FString::Printf(TEXT("Person%d"), Seat)));
	P.Body->SetupAttachment(Chassis);
	P.Head = CreateDefaultSubobject<USceneComponent>(FName(*FString::Printf(TEXT("Neck%d"), Seat)));
	P.Head->SetupAttachment(P.Body);
	P.Head->SetRelativeLocation(FVector(0.f, 0.f, 36.f));
	P.Head->SetRelativeScale3D(FVector(1.35f)); // Comic-Stil wie im Konzeptbild: große Köpfe
	P.ArmL = CreateDefaultSubobject<USceneComponent>(FName(*FString::Printf(TEXT("ArmL%d"), Seat)));
	P.ArmL->SetupAttachment(P.Body);
	P.ArmL->SetRelativeLocation(FVector(0.f, -25.f, 12.f));
	P.ArmR = CreateDefaultSubobject<USceneComponent>(FName(*FString::Printf(TEXT("ArmR%d"), Seat)));
	P.ArmR->SetupAttachment(P.Body);
	P.ArmR->SetRelativeLocation(FVector(0.f, 25.f, 12.f));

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
		USceneComponent* Arm = Side < 0.f ? P.ArmL : P.ArmR;
		P.Coat.Add(Add(Arm, FVector(3, 0, -19), FVector(13, 12, 42), Dark, Cylinder));
		Add(Arm, FVector(13, -Side * 4, -39), FVector(12, 12, 12), Skin, Sphere);
	}
	// Halstuch
	Add(P.Body, FVector(3, 0, 22), FVector(28, 30, 10), Cloth, Sphere);

	// Gesicht mit großen Augen
	const FLinearColor White(0.85f, 0.85f, 0.82f);
	Add(P.Head, FVector(0, 0, 0), FVector(28, 28, 30), Skin, Sphere);
	P.EyeL = Add(P.Head, FVector(11.5f, -6, 2), FVector(6, 9, 10), White, Sphere);
	P.EyeR = Add(P.Head, FVector(11.5f, 6, 2), FVector(6, 9, 10), White, Sphere);
	P.PupilL = Add(P.Head, FVector(14, -5.5f, 1.5f), FVector(3, 5, 6), Dark, Sphere);
	P.PupilR = Add(P.Head, FVector(14, 5.5f, 1.5f), FVector(3, 5, 6), Dark, Sphere);
	Add(P.Head, FVector(15, 0, -3), FVector(7, 7, 6), FLinearColor(0.6f, 0.24f, 0.17f), Sphere);
	Add(P.Head, FVector(1, -14, 0), FVector(6, 5, 9), Skin, Sphere);
	Add(P.Head, FVector(1, 14, 0), FVector(6, 5, 9), Skin, Sphere);
	P.Mouth = Add(P.Head, FVector(12.5f, 0, -8.5f), FVector(3, 9, 2), Lips, Sphere);
	P.BrowL = Add(P.Head, FVector(13.5f, -6, 9), FVector(2, 9, 2.5f), Dark, Cube);
	P.BrowR = Add(P.Head, FVector(13.5f, 6, 9), FVector(2, 9, 2.5f), Dark, Cube);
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
	P.Hats[0].Add(Add(P.Head, FVector(-4, 0, 8), FVector(31, 34, 24), FLinearColor(0.45f, 0.28f, 0.12f), Sphere));
	P.Hats[1].Add(Add(P.Head, FVector(0, 0, 13), FVector(44, 44, 3), Straw, Cylinder));
	P.Hats[1].Add(Add(P.Head, FVector(0, 0, 19), FVector(27, 27, 12), Straw, Cylinder));
	P.Hats[2].Add(Add(P.Head, FVector(0, 0, 15), FVector(30, 30, 9), Uniform, Cylinder));
	P.Hats[2].Add(Add(P.Head, FVector(15, 0, 12), FVector(12, 22, 2), Dark, Cube));
	P.Hats[3].Add(Add(P.Head, FVector(-1, 0, 9), FVector(32, 32, 22), Dark, Sphere));

	// Brille und Bart
	// runde, große Brille
	for (const float Side : { -6.5f, 6.5f })
	{
		for (int32 i = 0; i < 8; ++i)
		{
			const float A = i * PI / 4.f;
			UStaticMeshComponent* Rim = Add(P.Head, FVector(16.f, Side + FMath::Cos(A) * 5.8f, 2.f + FMath::Sin(A) * 5.8f), FVector(1, 1.4f, 4.8f), Brass, Cube);
			Rim->SetRelativeRotation(FRotator(0.f, 0.f, i * 45.f));
			P.Glasses.Add(Rim);
		}
	}
	P.Glasses.Add(Add(P.Head, FVector(16, 0, 3), FVector(1, 2, 1.4f), Brass, Cube));
	UStaticMeshComponent* Moustache = Add(P.Head, FVector(14.5f, 0, -5), FVector(3, 13, 3), Dark, Cube);
	UStaticMeshComponent* Chin = Add(P.Head, FVector(9, 0, -12), FVector(11, 17, 11), Dark, Sphere);
	P.Beard.Add(Moustache);
	P.Beard.Add(Chin);
	P.HairParts.Add(Moustache);
	P.HairParts.Add(Chin);
}

void ASTBBus::RefreshPassengersVisibility()
{
	// Mit echtem 3D-Bus & durchsichtigen Scheiben sieht man eingestiegene Fahrgäste auch von außen durch die Fenster!
	const bool bHasCustomBus = CustomBodyMesh && CustomBodyMesh->GetStaticMesh() != nullptr;
	const bool bCanSeePassengers = ShowsInside() || bHasCustomBus;
	const int32 Active = ActiveSeatCount();
	auto Show = [](const TArray<UStaticMeshComponent*>& List, bool bShow)
	{
		for (UStaticMeshComponent* Part : List)
		{
			Part->SetVisibility(bShow);
		}
	};
	for (int32 Seat = 0; Seat < People.Num() && Seat < Seats.Num(); ++Seat)
	{
		const FSTBSeat& S = Seats[Seat];
		const bool bShowSeat = bCanSeePassengers && Seat < Active && S.bUsed;
		FSTBPerson& P = People[Seat];
		Show(P.All, bShowSeat);
		for (int32 Style = 0; Style < 3; ++Style)
		{
			Show(P.Styles[Style], bShowSeat && S.HairStyle == Style + 1);
		}
		Show(P.Styles[3], bShowSeat && S.HairStyle != 4 && S.Hat == 0 && !S.bCap);
		for (int32 Hat = 0; Hat < 3; ++Hat)
		{
			Show(P.Hats[Hat], bShowSeat && S.Hat == Hat + 1 && !S.bCap);
		}
		Show(P.Hats[3], bShowSeat && S.bCap);
		Show(P.Glasses, bShowSeat && S.bGlasses);
		Show(P.Beard, bShowSeat && S.bBeard);
	}
}

void ASTBBus::SetPassengers(const TArray<FSTBSeat>& NewSeats)
{
	Seats.SetNum(SeatCount);
	for (int32 Seat = 0; Seat < People.Num() && Seat < SeatCount; ++Seat)
	{
		const FSTBSeat New = NewSeats.IsValidIndex(Seat) ? NewSeats[Seat] : FSTBSeat();
		const FSTBSeat Old = Seats[Seat];
		Seats[Seat] = New;
		if (New.bUsed && (Old.Who != New.Who || !Old.bUsed || Old.bCap != New.bCap))
		{
			FSTBPerson& P = People[Seat];
			for (UStaticMeshComponent* Part : P.Coat)
			{
				STBShapes::Paint(Part, New.Coat);
			}
			for (UStaticMeshComponent* Part : P.HairParts)
			{
				STBShapes::Paint(Part, New.Hair);
			}
		}
	}
	RefreshPassengersVisibility();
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
		Part->SetVisibility(bShow && ShowsInside());
	}
}

void ASTBBus::SetStroller(bool bShow, float X, float Y)
{
	StrollerRoot->SetRelativeLocation(FVector(X, Y, 0.f));
	for (UStaticMeshComponent* Part : StrollerParts)
	{
		Part->SetVisibility(bShow && ShowsInside());
	}
}

void ASTBBus::SetNight(bool bNewNight)
{
	bIsNight = bNewNight;
	CabinLight->SetIntensity(bNewNight ? 2500.f : 1200.f);
	const float Beam = bNewNight ? 22000.f : 0.f;
	if (HeadlightL) { HeadlightL->SetIntensity(Beam); }
	if (HeadlightR) { HeadlightR->SetIntensity(Beam); }
	for (UStaticMeshComponent* Lamp : HeadlightMeshes)
	{
		if (Lamp)
		{
			STBShapes::Paint(Lamp, bNewNight ? FLinearColor(1.f, 0.98f, 0.85f) : FLinearColor(0.55f, 0.55f, 0.5f));
		}
	}
}

void ASTBBus::SetBall(bool bShow, const FVector& At)
{
	Ball->SetVisibility(bShow && ShowsInside());
	Ball->SetRelativeLocation(At);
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
		// Lachen, streiten, aufstehen, winken
		const float Fast = Clock * 9.f + Seat;
		const float Laugh = S.Anim == 1 ? FMath::Abs(FMath::Sin(Fast)) * 6.f : 0.f;
		const float Stand = S.Anim == 3 ? 22.f : 0.f;
		P.Body->SetRelativeLocation(GetSeatOffset(Seat) + FVector(Lurch * 0.3f, 0.f, (S.bChild ? -11.f : 0.f) + Jump + Breathe + Laugh + Stand));
		P.Body->SetRelativeScale3D(FVector(Scale));
		const float Sway = S.Pose == 1 ? FMath::Sin(Clock * 2.2f) * 12.f : S.Anim == 2 ? FMath::Sin(Fast) * 6.f : 0.f;
		P.Body->SetRelativeRotation(FRotator(-Lurch * 0.6f + (S.Anim == 2 ? -8.f : 0.f), S.Look * 0.35f, Sway));

		float Left = 10.f;
		float Right = 10.f;
		if (S.Anim == 2) { Left = 75.f + FMath::Sin(Fast) * 45.f; Right = 75.f - FMath::Sin(Fast * 1.3f) * 45.f; }
		else if (S.Anim == 1) { Left = 35.f + Laugh * 4.f; Right = 35.f + Laugh * 4.f; }
		else if (S.Anim == 3) { Left = 155.f + FMath::Sin(Fast) * 15.f; Right = 155.f - FMath::Sin(Fast) * 15.f; }
		else if (S.Anim == 4) { Right = 150.f + FMath::Sin(Fast * 1.5f) * 30.f; }
		P.ArmL->SetRelativeRotation(FRotator(Left, 0.f, 0.f));
		P.ArmR->SetRelativeRotation(FRotator(Right, 0.f, 0.f));

		// Kopf: schaut zum Gesprächspartner oder ab und zu herum, im Schlaf hängt er
		P.Talk = FMath::Max(0.f, P.Talk - Dt);
		const float Idle = FMath::Clamp(FMath::Sin(Clock * 0.5f + Seat * 1.7f) * 2.f - 1.f, 0.f, 1.f) * (Seat % 2 == 0 ? 30.f : -30.f);
		const float LookAt = S.Pose == 2 ? 0.f : S.Look != 0.f ? S.Look : P.Talk > 0.f ? 0.f : Idle;
		const float Nod = P.Talk > 0.f ? FMath::Sin(Clock * 7.f) * 5.f : 0.f;
		P.Head->SetRelativeRotation(FRotator(S.Pose == 2 ? -25.f : S.Anim == 1 ? 14.f : Nod, LookAt, S.Pose == 2 ? 15.f : 0.f));

		// Mund, Augen und Augenbrauen zeigen die Laune
		const float Open = S.Anim == 1 ? 0.07f : P.Talk > 0.f ? 0.02f + 0.07f * FMath::Abs(FMath::Sin(Clock * 14.f)) : 0.02f;
		const float Wide = S.Anim == 1 || S.Mood >= 4 ? 0.14f : S.Mood <= 1 ? 0.06f : 0.09f;
		P.Mouth->SetRelativeScale3D(FVector(0.03f, Wide, Open));
		const bool bShut = S.Pose == 2 || S.Anim == 1 || FMath::Fmod(Clock + Seat * 0.7f, 4.f) < 0.12f;
		P.EyeL->SetRelativeScale3D(FVector(0.06f, 0.09f, bShut ? 0.012f : 0.10f));
		P.EyeR->SetRelativeScale3D(FVector(0.06f, 0.09f, bShut ? 0.012f : 0.10f));
		P.PupilL->SetRelativeScale3D(FVector(0.03f, 0.05f, bShut ? 0.008f : 0.06f));
		P.PupilR->SetRelativeScale3D(FVector(0.03f, 0.05f, bShut ? 0.008f : 0.06f));
		const float Angry = S.Anim == 2 || S.Mood <= 1 ? 22.f : S.Mood == 2 ? 10.f : 0.f;
		P.BrowL->SetRelativeRotation(FRotator(0.f, 0.f, Angry));
		P.BrowR->SetRelativeRotation(FRotator(0.f, 0.f, -Angry));
	}
}

void ASTBBus::SetGoat(bool bShow, float X, float Y, float Yaw)
{
	GoatRoot->SetRelativeLocationAndRotation(FVector(X, Y, 0.f), FRotator(0.f, Yaw, 0.f));
	for (UStaticMeshComponent* Part : GoatParts)
	{
		Part->SetVisibility(bShow && ShowsInside());
	}
}

void ASTBBus::SetPile(int32 Index, bool bShow, float X, float Y)
{
	if (!PileRoots.IsValidIndex(Index))
	{
		return;
	}
	PileRoots[Index]->SetRelativeLocation(FVector(X, Y, 0.f));
	const int32 Each = PileParts.Num() / PileCount;
	for (int32 i = 0; i < Each; ++i)
	{
		PileParts[Index * Each + i]->SetVisibility(bShow && ShowsInside());
	}
}

void ASTBBus::SetItem(int32 Index, bool bShow, float X, float Y, float Yaw)
{
	if (!ItemRoots.IsValidIndex(Index))
	{
		return;
	}
	ItemRoots[Index]->SetRelativeLocationAndRotation(FVector(X, Y, 0.f), FRotator(0.f, Yaw, 0.f));
	for (int32 i = 0; i < ItemParts.Num(); ++i)
	{
		if (ItemOwner[i] == Index)
		{
			ItemParts[i]->SetVisibility(bShow && ShowsInside());
		}
	}
}

void ASTBBus::SetDackel(bool bShow)
{
	const bool bHas3D = CustomDackelMesh && CustomDackelMesh->GetStaticMesh() != nullptr;
	if (CustomDackelMesh)
	{
		// Der echte 3D-Wackeldackel fährt stolz im Cockpit mit und wippt beim Fahren!
		CustomDackelMesh->SetVisibility(bHas3D && ShowsInside());
	}
	for (UStaticMeshComponent* Part : DackelParts)
	{
		Part->SetVisibility(!bHas3D && bShow && ShowsInside());
	}
	const float Amp = FMath::Abs(Speed) > 30.f ? 14.f : 3.f;
	DackelHead->SetRelativeRotation(FRotator(FMath::Sin(Clock * 6.5f) * (Amp * 0.65f), 0.f, FMath::Sin(Clock * 7.f) * Amp));
}

void ASTBBus::ApplyView()
{
	ChaseCamera->SetActive(!bDriverView);
	DriverCamera->SetActive(bDriverView);
	const bool bHasCustom = CustomBodyMesh && CustomBodyMesh->GetStaticMesh() != nullptr;
	if (PrivateCarMode > 0)
	{
		if (CustomBodyMesh)
		{
			CustomBodyMesh->SetVisibility(bHasCustom);
		}
		for (UStaticMeshComponent* Part : OutsideParts)        { Part->SetVisibility(false); }
		for (UStaticMeshComponent* Part : BlockExteriorExtras) { Part->SetVisibility(false); }
		for (UStaticMeshComponent* Part : CockpitParts)        { Part->SetVisibility(false); }
		for (UStaticMeshComponent* Part : InteriorParts)       { Part->SetVisibility(false); }
		for (UStaticMeshComponent* Part : SeatMeshes)          { if (Part) { Part->SetVisibility(false); } }
		for (UStaticMeshComponent* Part : HeadlightMeshes)     { if (Part) { Part->SetVisibility(false); } }
		for (UStaticMeshComponent* Part : TaillightMeshes)     { if (Part) { Part->SetVisibility(false); } }
		for (UStaticMeshComponent* Part : CarInteriorParts)    { if (Part) { Part->SetVisibility(true); } }
		for (FSTBPerson& P : People)
		{
			for (UStaticMeshComponent* Part : P.All) { Part->SetVisibility(false); }
		}
		return;
	}
	for (UStaticMeshComponent* Part : CarInteriorParts) { if (Part) { Part->SetVisibility(false); } }
	const bool bShowExterior = !bDriverView && !bInterior;
	if (CustomBodyMesh)
	{
		CustomBodyMesh->SetVisibility(bHasCustom && bShowExterior);
	}
	for (UStaticMeshComponent* Part : OutsideParts)
	{
		Part->SetVisibility(!bHasCustom && bShowExterior);
	}
	for (UStaticMeshComponent* Part : BlockExteriorExtras)
	{
		Part->SetVisibility(!bHasCustom);
	}
	for (UStaticMeshComponent* Part : CockpitParts)
	{
		Part->SetVisibility(bDriverView || bInterior);
	}
	for (UStaticMeshComponent* Part : InteriorParts)
	{
		Part->SetVisibility(ShowsInside());
	}
	for (UStaticMeshComponent* Part : HeadlightMeshes) { if (Part) { Part->SetVisibility(!bHasCustom && bShowExterior); } }
	for (UStaticMeshComponent* Part : TaillightMeshes) { if (Part) { Part->SetVisibility(!bHasCustom && bShowExterior); } }
	UpdateSeatLayout();
	// Sitze im 3D-Bus auch von außen durch die klaren Scheiben sichtbar halten!
	if (bHasCustom && bShowExterior)
	{
		const int32 Active = ActiveSeatCount();
		for (int32 Seat = 0; Seat < Active; ++Seat)
		{
			for (int32 m = 0; m < 5; ++m)
			{
				const int32 Idx = Seat * 5 + m;
				if (SeatMeshes.IsValidIndex(Idx) && SeatMeshes[Idx])
				{
					SeatMeshes[Idx]->SetVisibility(true);
				}
			}
		}
	}
	RefreshPassengersVisibility();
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
	HingeRear->SetRelativeRotation(FRotator(0.f, DoorSlide * 95.f, 0.f));
	HingeFront->SetRelativeRotation(FRotator(0.f, DoorSlide * -95.f, 0.f));
	DoorGap->SetHiddenInGame(DoorSlide < 0.02f);
}

void ASTBBus::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	STBShapes::RollWheels(CustomBodyMesh, WheelLast, WheelWay);

	const float Dt = FMath::Min(DeltaSeconds, 0.05f);
	UpdateEffects(Dt);

	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || bParked)
	{
		return;
	}

	if (PC->WasInputKeyJustPressed(EKeys::C))
	{
		bDriverView = !bDriverView;
		LookYaw = 0.f;
		LookPitch = 0.f;
		ApplyView();
	}

	float MouseX = 0.f;
	float MouseY = 0.f;
	if (!bNoLook)
	{
		PC->GetInputMouseDelta(MouseX, MouseY);
	}
	LookYaw = FMath::UnwindDegrees(LookYaw + MouseX * 2.5f * ASTBWalker::MouseFactor);
	LookPitch = FMath::Clamp(LookPitch + MouseY * 2.5f * ASTBWalker::MouseFactor, -40.f, 40.f);
	DriverCamera->SetRelativeRotation(FRotator(-6.f + LookPitch, LookYaw, 0.f));
	CameraArm->SetRelativeRotation(FRotator(FMath::Clamp(-18.f + LookPitch, -60.f, 5.f), LookYaw, 0.f));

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

	const float Grip = bIcyRoad ? 0.55f : 1.0f;
	float TopForward = bModernBus ? 2080.f : MaxForward;
	float AccelBase = bModernBus ? Acceleration * 1.35f : Acceleration;
	float BrakeBase = bModernBus ? BrakeForce * 1.25f : BrakeForce;
	float EffSteerRate = SteerRate;
	float EffWheelBase = WheelBase;
	if (PrivateCarMode == 1)      { TopForward = 2350.f; AccelBase = 1150.f; BrakeBase = 1650.f; EffSteerRate = 115.f; EffWheelBase = 320.f; }
	else if (PrivateCarMode == 2) { TopForward = 2120.f; AccelBase =  980.f; BrakeBase = 1520.f; EffSteerRate =  96.f; EffWheelBase = 380.f; }
	else if (PrivateCarMode == 3) { TopForward = 1480.f; AccelBase =  860.f; BrakeBase = 1500.f; EffSteerRate = 110.f; EffWheelBase = 280.f; }
	else if (PrivateCarMode == 4) { TopForward = 2680.f; AccelBase = 1320.f; BrakeBase = 1850.f; EffSteerRate = 122.f; EffWheelBase = 360.f; }

	const float AccelRate = AccelBase * (bIcyRoad ? 0.82f : 1.0f);
	const float BrakeRate = BrakeBase * Grip;
	const float OldSpeed = Speed;
	if (Drive > 0.f)
	{
		Speed += AccelRate * GasPedal * (1.f - 0.6f * FMath::Clamp(Speed / TopForward, 0.f, 1.f)) * Dt;
	}
	else if (Drive < 0.f)
	{
		Speed -= AccelRate * 0.6f * GasPedal * Dt;
	}
	const float Stopping = (Drive == 0.f ? RollDrag * Grip : 0.f) + BrakeRate * BrakePedal + (bHandBrake || bDoorOpen ? HandBrake * Grip : 0.f);

	// Bremslichter leuchten hellrot beim Bremsen
	const bool bBrakingNow = bBrake || bHandBrake || bDoorOpen;
	if (TaillightGlow)
	{
		TaillightGlow->SetIntensity(bBrakingNow ? 3200.f : bIsNight ? 700.f : 0.f);
	}
	Speed = FMath::FInterpConstantTo(Speed, 0.f, Dt, Stopping);
	Speed = FMath::Clamp(Speed, -MaxReverse, TopForward);
	if (bBroken && PrivateCarMode == 0)
	{
		// Notlauf: der Bus rollt aus und schafft nur noch Schritttempo.
		const float Limp = FMath::Clamp(Speed, -150.f, 280.f);
		Speed = FMath::FInterpConstantTo(Speed, Limp, Dt, 250.f);
	}
	Driven += FMath::Abs(Speed) * Dt;

	// Lenkrad: dreht langsam, stellt sich beim Rollen von selbst gerade.
	const float Steer = (PC->IsInputKeyDown(EKeys::D) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::A) ? 1.f : 0.f);
	const float SpeedShare = FMath::Clamp(FMath::Abs(Speed) / TopForward, 0.f, 1.f);
	const float Limit = FMath::Lerp(MaxSteer, 8.f, FMath::Sqrt(SpeedShare));
	if (Steer != 0.f)
	{
		SteerAngle = FMath::FInterpConstantTo(SteerAngle, Steer * Limit, Dt, EffSteerRate * (bIcyRoad ? 0.72f : 1.0f));
	}
	else if (FMath::Abs(Speed) > 20.f)
	{
		SteerAngle = FMath::FInterpConstantTo(SteerAngle, 0.f, Dt, EffSteerRate * 0.8f);
	}
	SteerAngle = FMath::Clamp(SteerAngle, -MaxSteer, MaxSteer);

	// Gedreht wird um die Hinterachse, so schwenkt die Front realistisch aus.
	const float YawRate = FMath::RadiansToDegrees(Speed / EffWheelBase * FMath::Tan(FMath::DegreesToRadians(SteerAngle)));
	const FVector OldForward = GetActorForwardVector();
	const FRotator OldRotation = GetActorRotation();
	const FRotator NewRotation(0.f, OldRotation.Yaw + YawRate * Dt, 0.f);
	const FVector Rear = GetActorLocation() - OldForward * (EffWheelBase / 2.f) + OldForward * Speed * Dt;
	const FVector Target = Rear + NewRotation.Vector() * (EffWheelBase / 2.f);

	const FVector Delta = Target - GetActorLocation();
	FHitResult Hit;
	SetActorRotation(NewRotation);
	AddActorWorldOffset(FVector(Delta.X, Delta.Y, 0.f), true, &Hit);
	if (Hit.bBlockingHit)
	{
		SetActorRotation(OldRotation);
		Speed = 0.f;
	}

	// Höhenführung & Steigung auf der Alpen-Serpentine (echtes Bergauf-/Bergab-Fahrgefühl + Leitplanken-Schutz!)
	const FVector CurLoc = GetActorLocation();
	float RoadZ = 0.f;
	const bool bOnSerpentine = STBShapes::SampleRoadElevation(FVector2D(static_cast<float>(CurLoc.X), static_cast<float>(CurLoc.Y)), RoadZ, 90.f);
	float RoadSlopePitch = 0.f;
	if (bOnSerpentine)
	{
		const FVector Fwd2D = NewRotation.Vector();
		float FrontZ = RoadZ;
		float BackZ = RoadZ;
		STBShapes::SampleRoadElevation(FVector2D(static_cast<float>(CurLoc.X + Fwd2D.X * 260.f), static_cast<float>(CurLoc.Y + Fwd2D.Y * 260.f)), FrontZ, 260.f);
		STBShapes::SampleRoadElevation(FVector2D(static_cast<float>(CurLoc.X - Fwd2D.X * 260.f), static_cast<float>(CurLoc.Y - Fwd2D.Y * 260.f)), BackZ, 260.f);
		RoadSlopePitch = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(FrontZ - BackZ, 520.f)), -16.f, 16.f);

		// Realistische Hangabtriebskraft auf der Bergstraße (bergauf muss der Motor ziehen, bergab rollt der Bus!)
		Speed -= FMath::Sin(FMath::DegreesToRadians(RoadSlopePitch)) * 220.f * Dt;
		const float TargetBusZ = RoadZ + 155.f;
		SetActorLocation(FVector(CurLoc.X, CurLoc.Y, FMath::FInterpTo(static_cast<float>(CurLoc.Z), TargetBusZ, Dt, 14.f)));
	}
	else if (CurLoc.Z > 215.f)
	{
		// Leitplanken-Schutz oben am Berg: Bus kann nie von der Serpentine in den Abgrund stürzen!
		SetActorLocationAndRotation(FVector(CurLoc.X - Delta.X, CurLoc.Y - Delta.Y, CurLoc.Z), OldRotation);
		Speed *= 0.2f;
	}
	else
	{
		SetActorLocation(FVector(CurLoc.X, CurLoc.Y, FMath::FInterpTo(static_cast<float>(CurLoc.Z), 155.f, Dt, 10.f)));
	}

	// Aufbau folgt der Bergsteigung, nickt beim Bremsen und neigt sich in der Kurve.
	const float Accel = (Speed - OldSpeed) / FMath::Max(Dt, 0.001f);
	const float TargetPitch = RoadSlopePitch + FMath::Clamp(Accel / 250.f, -2.f, 2.f);
	Pitch = FMath::FInterpTo(Pitch, TargetPitch, Dt, 5.f);
	Roll = FMath::FInterpTo(Roll, FMath::Clamp(-YawRate * Speed / 8000.f, -3.f, 3.f), Dt, 3.f);
	Chassis->SetRelativeRotation(FRotator(Pitch, 0.f, Roll));

	SteeringWheel->SetRelativeRotation(FRotator(25.f, 0.f, 0.f).Quaternion() * FRotator(0.f, SteerAngle * 6.f, 0.f).Quaternion());
	if (CarSteeringWheel)
	{
		CarSteeringWheel->SetRelativeRotation(FRotator(68.f, 0.f, 0.f).Quaternion() * FRotator(0.f, SteerAngle * 6.f, 0.f).Quaternion());
	}
}
