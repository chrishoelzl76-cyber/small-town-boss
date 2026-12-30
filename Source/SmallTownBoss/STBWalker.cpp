#include "STBWalker.h"
#include "STBGameMode.h"
#include "STBShapes.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputCoreTypes.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

ASTBWalker::ASTBWalker()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true; // man sieht sich in der ganzen Stadt
	SetReplicatingMovement(true);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	const FLinearColor Jacket(0.12f, 0.05f, 0.015f);
	const FLinearColor Jeans(0.02f, 0.05f, 0.14f);
	const FLinearColor Skin(0.65f, 0.35f, 0.22f);
	const FLinearColor Hair(0.09f, 0.035f, 0.01f);
	const FLinearColor Steel(0.45f, 0.46f, 0.5f);

	HipL = CreateDefaultSubobject<USceneComponent>(TEXT("HipL"));
	HipL->SetupAttachment(Root);
	HipL->SetRelativeLocation(FVector(0, -13, -5));
	HipR = CreateDefaultSubobject<USceneComponent>(TEXT("HipR"));
	HipR->SetupAttachment(Root);
	HipR->SetRelativeLocation(FVector(0, 13, -5));
	Shoulder = CreateDefaultSubobject<USceneComponent>(TEXT("Shoulder"));
	Shoulder->SetupAttachment(Root);
	Shoulder->SetRelativeLocation(FVector(0, 32, 50));

	AddPart(TEXT("LegL"), HipL, FVector(0, 0, -42), FVector(20, 20, 85), Jeans, Cube.Object);
	AddPart(TEXT("LegR"), HipR, FVector(0, 0, -42), FVector(20, 20, 85), Jeans, Cube.Object);
	AddPart(TEXT("Torso"), Root, FVector(0, 0, 28), FVector(30, 52, 66), Jacket, Cube.Object);
	AddPart(TEXT("Head"), Root, FVector(0, 0, 80), FVector(32, 32, 34), Skin, Sphere.Object);
	AddPart(TEXT("Hair"), Root, FVector(-4, 0, 93), FVector(32, 34, 16), Hair, Sphere.Object);
	AddPart(TEXT("ArmL"), Root, FVector(0, -33, 25), FVector(13, 13, 62), Jacket, Cube.Object);
	AddPart(TEXT("ArmR"), Shoulder, FVector(16, 0, -20), FVector(45, 13, 13), Jacket, Cube.Object);
	AddPart(TEXT("WrenchGrip"), Shoulder, FVector(50, 0, -20), FVector(34, 5, 5), Steel, Cube.Object);
	AddPart(TEXT("WrenchJawA"), Shoulder, FVector(71, 0, -14), FVector(12, 5, 5), Steel, Cube.Object);
	AddPart(TEXT("WrenchJawB"), Shoulder, FVector(71, 0, -26), FVector(12, 5, 5), Steel, Cube.Object);

	USpringArmComponent* Arm = CreateDefaultSubobject<USpringArmComponent>(TEXT("Arm"));
	CameraArm = Arm;
	Arm->SetupAttachment(Root);
	Arm->TargetArmLength = 450.f;
	Arm->SetRelativeLocation(FVector(0.f, 0.f, 80.f));
	Arm->SetRelativeRotation(FRotator(-18.f, 0.f, 0.f));
	Arm->bDoCollisionTest = false;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(Arm);

	CloseCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("CloseCamera"));
	CloseCamera->SetupAttachment(Root);
	CloseCamera->bAutoActivate = false;

	EyeCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("EyeCamera"));
	EyeCamera->SetupAttachment(Root);
	EyeCamera->SetRelativeLocation(FVector(0.f, 0.f, 65.f));
	EyeCamera->SetRelativeRotation(FRotator(-12.f, 0.f, 0.f));
	EyeCamera->SetFieldOfView(95.f);
	EyeCamera->bAutoActivate = false;
}

void ASTBWalker::SetInside(AActor* Bus)
{
	bInside = true;
	Obstacle = Bus;
	SetActorHiddenInGame(true); // für Gäste: die Figur sitzt jetzt im Bus
	FollowCamera->SetActive(false);
	EyeCamera->SetActive(true);
	for (UStaticMeshComponent* Part : Parts)
	{
		Part->SetVisibility(false);
	}
}

void ASTBWalker::SetHome(const TArray<FSTBRect>& NewFloor, const TArray<FSTBRect>& NewFurniture)
{
	bHome = true;
	bTruck = false;
	TruckSpeed = 0.f;
	Floor = NewFloor;
	Furniture = NewFurniture;
	FollowCamera->SetActive(false);
	EyeCamera->SetActive(true);
	for (UStaticMeshComponent* Part : Parts)
	{
		Part->SetVisibility(bShared);
	}
}

void ASTBWalker::SetShared(bool bOn)
{
	bShared = bOn;
	for (UStaticMeshComponent* Part : Parts)
	{
		Part->SetOwnerNoSee(bOn);
		if (bHome)
		{
			Part->SetVisibility(bOn);
		}
	}
}

void ASTBWalker::CopyRoom(const ASTBWalker* Other)
{
	Floor = Other->Floor;
	Furniture = Other->Furniture;
	WalkSpeed = Other->WalkSpeed;
}

void ASTBWalker::DressUp(const FLinearColor& Color)
{
	SharedCoat = Color;
	// Rumpf und Arme
	for (const int32 i : { 2, 5, 6 })
	{
		if (Parts.IsValidIndex(i))
		{
			STBShapes::Paint(Parts[i], Color);
		}
	}
}

// Die zweite Person läuft mit Pfeiltasten oder Gamepad; die Eingaben kommen beim ersten Spieler an.
void ASTBWalker::UpdateMate(float DeltaSeconds)
{
	const APlayerController* First = GetWorld()->GetFirstPlayerController();
	if (!First)
	{
		return;
	}
	auto Stick = [First](const FKey& Key)
	{
		const float Value = First->GetInputAnalogKeyState(Key);
		return FMath::Abs(Value) > 0.2f ? Value : 0.f; // kleines Wackeln am Stick zählt nicht
	};
	float Turn = (First->IsInputKeyDown(EKeys::Right) ? 1.f : 0.f) - (First->IsInputKeyDown(EKeys::Left) ? 1.f : 0.f) + Stick(EKeys::Gamepad_RightX);
	float Walk = (First->IsInputKeyDown(EKeys::Up) ? 1.f : 0.f) - (First->IsInputKeyDown(EKeys::Down) ? 1.f : 0.f) + Stick(EKeys::Gamepad_LeftY);
	const float Side = Stick(EKeys::Gamepad_LeftX);
	Turn = FMath::Clamp(Turn, -1.f, 1.f);
	Walk = FMath::Clamp(Walk, -1.f, 1.f);

	AddActorWorldRotation(FRotator(0.f, Turn * 130.f * DeltaSeconds, 0.f));
	if (Walk != 0.f || Side != 0.f)
	{
		const FVector Here = GetActorLocation();
		const FVector Next = Here + (GetActorForwardVector() * Walk + GetActorRightVector() * Side) * WalkSpeed * DeltaSeconds;
		if (CanStand(Next)) { SetActorLocation(Next); }
		else if (CanStand(FVector(Next.X, Here.Y, Here.Z))) { SetActorLocation(FVector(Next.X, Here.Y, Here.Z)); }
		else if (CanStand(FVector(Here.X, Next.Y, Here.Z))) { SetActorLocation(FVector(Here.X, Next.Y, Here.Z)); }
		Step += DeltaSeconds * 8.f;
	}
	const float Leg = Walk != 0.f || Side != 0.f ? FMath::Sin(Step) * 30.f : 0.f;
	HipL->SetRelativeRotation(FRotator(Leg, 0.f, 0.f));
	HipR->SetRelativeRotation(FRotator(-Leg, 0.f, 0.f));
}

bool ASTBWalker::CanStand(const FVector& At) const
{
	bool bOnFloor = false;
	for (const FSTBRect& Area : Floor)
	{
		bOnFloor = bOnFloor || Area.Has(At);
	}
	for (const FSTBRect& Thing : Furniture)
	{
		if (Thing.Has(At))
		{
			return false;
		}
	}
	return bOnFloor;
}

void ASTBWalker::AddPart(const FName Name, USceneComponent* Parent, const FVector& Offset, const FVector& Size, const FLinearColor& Color, UStaticMesh* Shape)
{
	UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	Part->SetupAttachment(Parent);
	Part->SetStaticMesh(Shape);
	Part->SetRelativeLocation(Offset);
	Part->SetRelativeScale3D(Size / 100.f);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Parts.Add(Part);
	PartColors.Add(Color);
}

void ASTBWalker::BeginPlay()
{
	Super::BeginPlay();
	for (int32 i = 0; i < Parts.Num(); ++i)
	{
		STBShapes::Paint(Parts[i], PartColors[i]);
	}
	OnRep_Coat();
}

void ASTBWalker::OnRep_Coat()
{
	if (SharedCoat.A > 0.f)
	{
		DressUp(FLinearColor(SharedCoat));
	}
}

void ASTBWalker::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ASTBWalker, SharedCoat);
}

void ASTBWalker::ServerPlace_Implementation(FVector At, float Yaw)
{
	SetActorLocationAndRotation(At, FRotator(0.f, Yaw, 0.f));
}

void ASTBWalker::SetCloseUp(bool bOn, const FVector& Eye, const FVector& LookAt)
{
	if (bOn)
	{
		CloseCamera->SetWorldLocationAndRotation(Eye, (LookAt - Eye).Rotation());
	}
	if (bOn != bCloseUp)
	{
		bCloseUp = bOn;
		FollowCamera->SetActive(!bOn);
		CloseCamera->SetActive(bOn);
		// In der Nahaufnahme würde die Figur den Motor verdecken.
		for (UStaticMeshComponent* Part : Parts)
		{
			Part->SetVisibility(!bOn);
		}
	}
}

void ASTBWalker::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bMate)
	{
		UpdateMate(DeltaSeconds);
		return;
	}

	// Die Figur von jemand anderem: nur die Beine bewegen
	if (!IsLocallyControlled())
	{
		const FVector Now = GetActorLocation();
		const bool bMoves = bSeen && FVector::Dist2D(Now, LastSeen) > 0.5f;
		bSeen = true;
		LastSeen = Now;
		Step += DeltaSeconds * 8.f;
		const float Swung = bMoves ? FMath::Sin(Step) * 30.f : 0.f;
		HipL->SetRelativeRotation(FRotator(Swung, 0.f, 0.f));
		HipR->SetRelativeRotation(FRotator(-Swung, 0.f, 0.f));
		return;
	}

	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC)
	{
		return;
	}

	// Online-Gast: zuerst die Stadt auf diesem Rechner aufbauen, dann losgehen
	if (!HasAuthority())
	{
		if (!bGuestReady)
		{
			TArray<FSTBRect> Houses;
			if (!ASTBGameMode::BuildGuestWorld(GetWorld(), Houses))
			{
				return;
			}
			const TArray<FSTBRect> Ground = { FSTBRect{ -4800.f, -2600.f, 44500.f, 43200.f } };
			SetHome(Ground, Houses);
			SetShared(true);
			WalkSpeed = 450.f;
			bGuestReady = true;
			GEngine->AddOnScreenDebugMessage(-1, 15.f, FColor::Green, TEXT("Du bist zu Besuch in Bad Radau. WASD gehen, Maus umsehen (einmal ins Fenster klicken)."));
		}
		ServerPlace(GetActorLocation(), static_cast<float>(GetActorRotation().Yaw));
	}

	if (bFrozen)
	{
		return;
	}

	if (bTruck)
	{
		// W Gas, S Bremse und rückwärts, A/D lenken. Die Maus schaut nur hinauf und hinunter.
		float LookX = 0.f;
		float LookY = 0.f;
		PC->GetInputMouseDelta(LookX, LookY);
		LookPitch = FMath::Clamp(LookPitch + LookY * 2.5f * ASTBWalker::MouseFactor, -40.f, 30.f);
		EyeCamera->SetRelativeRotation(FRotator(-10.f + LookPitch, 0.f, 0.f));
		const float Gas = (PC->IsInputKeyDown(EKeys::W) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::S) ? 1.f : 0.f);
		const float Wheel = (PC->IsInputKeyDown(EKeys::D) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::A) ? 1.f : 0.f);
		TruckSpeed += Gas * 600.f * DeltaSeconds;
		if (Gas == 0.f)
		{
			TruckSpeed -= TruckSpeed * FMath::Min(1.f, DeltaSeconds * 1.2f); // ausrollen
		}
		TruckSpeed = FMath::Clamp(TruckSpeed, -400.f, 1400.f);
		AddActorWorldRotation(FRotator(0.f, Wheel * 65.f * FMath::Clamp(TruckSpeed / 500.f, -1.f, 1.f) * DeltaSeconds, 0.f));
		const FVector Ahead = GetActorForwardVector();
		FVector Next = GetActorLocation() + Ahead * TruckSpeed * DeltaSeconds;
		float TruckRoadZ = 0.f;
		if (STBShapes::SampleRoadElevation(FVector2D(static_cast<float>(Next.X), static_cast<float>(Next.Y)), TruckRoadZ, 60.f))
		{
			Next.Z = TruckRoadZ + 230.f;
		}
		else if (Next.Z > 260.f)
		{
			TruckSpeed = 0.f;
			return;
		}
		else
		{
			Next.Z = 230.f;
		}
		if (CanStand(Next + Ahead * (TruckSpeed >= 0.f ? 260.f : -420.f)) && CanStand(Next))
		{
			SetActorLocation(Next);
		}
		else
		{
			TruckSpeed = 0.f;
		}
		return;
	}

	// Maus: umsehen. W/S gehen, A/D zur Seite.
	float MouseX = 0.f;
	float MouseY = 0.f;
	if (!bCloseUp && !bNoLook)
	{
		PC->GetInputMouseDelta(MouseX, MouseY);
	}
	AddActorWorldRotation(FRotator(0.f, MouseX * 2.5f * ASTBWalker::MouseFactor, 0.f));
	LookPitch = FMath::Clamp(LookPitch + MouseY * 2.5f * ASTBWalker::MouseFactor, -55.f, 45.f);
	EyeCamera->SetRelativeRotation(FRotator(-10.f + LookPitch, 0.f, 0.f));
	CameraArm->SetRelativeRotation(FRotator(FMath::Clamp(-18.f + LookPitch, -60.f, 10.f), 0.f, 0.f));

	const float Side = (PC->IsInputKeyDown(EKeys::D) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::A) ? 1.f : 0.f);
	const float Walk = (PC->IsInputKeyDown(EKeys::W) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::S) ? 1.f : 0.f);

	if (Walk != 0.f || Side != 0.f)
	{
		FVector Next = GetActorLocation() + (GetActorForwardVector() * Walk + GetActorRightVector() * Side) * WalkSpeed * DeltaSeconds;
		if (bHome && !bInside)
		{
			float WalkRoadZ = 0.f;
			if (STBShapes::SampleRoadElevation(FVector2D(static_cast<float>(Next.X), static_cast<float>(Next.Y)), WalkRoadZ, 80.f))
			{
				Next.Z = WalkRoadZ + 90.f;
			}
			else if (GetActorLocation().Z > 150.f)
			{
				Next = GetActorLocation(); // Am Berg-Geländer sicher auf der Straße bleiben
			}
			else if (GetActorLocation().X > -5000.f)
			{
				Next.Z = 90.f;
			}
		}
		bool bBlocked = false;
		if (bInside && Obstacle.IsValid())
		{
			const FVector Local = Obstacle->GetActorTransform().InverseTransformPosition(Next);
			bBlocked = Local.X < -420.f || Local.X > 340.f || FMath::Abs(Local.Y) > 55.f;
		}
		else if (Obstacle.IsValid())
		{
			const FVector Local = Obstacle->GetActorTransform().InverseTransformPosition(Next);
			bBlocked = FMath::Abs(Local.X) < 485.f && FMath::Abs(Local.Y) < 160.f;
		}
		if (bHome)
		{
			// An Wänden und Möbeln entlanggleiten
			const FVector Here = GetActorLocation();
			if (CanStand(Next)) { SetActorLocation(Next); }
			else if (CanStand(FVector(Next.X, Here.Y, Here.Z))) { SetActorLocation(FVector(Next.X, Here.Y, Here.Z)); }
			else if (CanStand(FVector(Here.X, Next.Y, Here.Z))) { SetActorLocation(FVector(Here.X, Next.Y, Here.Z)); }
		}
		else if (!bBlocked)
		{
			SetActorLocation(Next);
		}
		Step += DeltaSeconds * 8.f;
	}
	const float Leg = Walk != 0.f || Side != 0.f ? FMath::Sin(Step) * 30.f : 0.f;
	HipL->SetRelativeRotation(FRotator(Leg, 0.f, 0.f));
	HipR->SetRelativeRotation(FRotator(-Leg, 0.f, 0.f));

	SwingTime = FMath::Max(0.f, SwingTime - DeltaSeconds);
	Shoulder->SetRelativeRotation(FRotator(SwingTime > 0.f ? FMath::Sin(SwingTime / 0.3f * PI) * 40.f : 0.f, 0.f, 0.f));
}
