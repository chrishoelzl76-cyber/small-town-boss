#include "STBBus.h"
#include "STBShapes.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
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

	// Rauch am Heck, nur bei einer Panne sichtbar
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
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
	ApplyView();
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

void ASTBBus::ApplyView()
{
	ChaseCamera->SetActive(!bDriverView);
	DriverCamera->SetActive(bDriverView);
	for (UStaticMeshComponent* Part : OutsideParts)
	{
		Part->SetVisibility(!bDriverView);
	}
	for (UStaticMeshComponent* Part : CockpitParts)
	{
		Part->SetVisibility(bDriverView);
	}
}

void ASTBBus::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC)
	{
		return;
	}
	const float Dt = FMath::Min(DeltaSeconds, 0.05f);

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
		SmokeTime += Dt;
		for (int32 i = 0; i < Smoke.Num(); ++i)
		{
			const float Age = FMath::Frac(SmokeTime * 0.6f + i / float(Smoke.Num()));
			Smoke[i]->SetRelativeLocation(FVector(-470.f - Age * 180.f, FMath::Sin(i * 2.f) * 70.f, -60.f + Age * 350.f));
			Smoke[i]->SetRelativeScale3D(FVector(0.3f + Age * 1.2f));
		}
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

	DoorSlide = FMath::FInterpConstantTo(DoorSlide, bDoorOpen ? 1.f : 0.f, Dt, 1.5f);
	DoorPanel->SetRelativeLocation(FVector(320.f - DoorSlide * 115.f, 133.f + DoorSlide * 6.f, -10.f));
}
