#include "STBWalker.h"
#include "STBGameMode.h"
#include "STBShapes.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputCoreTypes.h"
#include "Modules/ModuleManager.h"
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

	// Echter animierter 3D-Spielercharakter für Third-Person-Ansicht & Charakter-Editor!
	PlayerMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("PlayerMesh"));
	PlayerMesh->SetupAttachment(Root);
	PlayerMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PlayerMesh->SetVisibility(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	HatPart = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HatPart"));
	HatPart->SetupAttachment(Root);
	HatPart->SetStaticMesh(Cylinder.Object);
	HatPart->SetRelativeLocation(FVector(0.f, 0.f, 102.f));
	HatPart->SetRelativeScale3D(FVector(0.36f, 0.36f, 0.16f));
	HatPart->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HatPart->SetVisibility(false);

	GlassesPart = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GlassesPart"));
	GlassesPart->SetupAttachment(Root);
	GlassesPart->SetStaticMesh(Cube.Object);
	GlassesPart->SetRelativeLocation(FVector(16.f, 0.f, 84.f));
	GlassesPart->SetRelativeScale3D(FVector(0.06f, 0.28f, 0.08f));
	GlassesPart->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GlassesPart->SetVisibility(false);

	USpringArmComponent* Arm = CreateDefaultSubobject<USpringArmComponent>(TEXT("Arm"));
	CameraArm = Arm;
	Arm->SetupAttachment(Root);
	Arm->TargetArmLength = 340.f;
	Arm->SetRelativeLocation(FVector(0.f, 0.f, 75.f));
	Arm->SetRelativeRotation(FRotator(-16.f, 0.f, 0.f));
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
	bSwimming = false;
	TruckSpeed = 0.f;
	Floor = NewFloor;
	Furniture = NewFurniture;
	if (CameraArm)
	{
		// In Innenräumen etwas näher dran, damit die Kamera nie hinter Möbeln/Wänden landet
		const bool bSmallRoom = (NewFloor.Num() > 0 && (NewFloor[0].X1 - NewFloor[0].X0) < 3500.f);
		CameraArm->TargetArmLength = bSmallRoom ? 210.f : 320.f;
	}
	bThirdPerson = bPreferredThirdPerson;
	ApplyCameraMode();
}

void ASTBWalker::SetThirdPerson(bool bOn)
{
	bThirdPerson = bOn;
	bPreferredThirdPerson = bOn;
	ApplyCameraMode();
}

void ASTBWalker::StartSit(const FVector& SeatBase, float Yaw)
{
	StopRest();
	USkeletalMesh* Mesh = PlayerMesh ? PlayerMesh->GetSkeletalMeshAsset() : nullptr;
	if (!Mesh)
	{
		return;
	}
	RestKind = 1;
	RestMeshHome = PlayerMesh->GetRelativeTransform();
	const FBoxSphereBounds B = Mesh->GetBounds();
	const float Low = static_cast<float>(B.Origin.Z - B.BoxExtent.Z);
	const float Scale = RestMeshHome.GetScale3D().Z;
	PlayerMesh->SetUsingAbsoluteLocation(true);
	PlayerMesh->SetUsingAbsoluteRotation(true);
	PlayerMesh->SetWorldLocationAndRotation(SeatBase + FVector(0.f, 0.f, 3.f - Low * Scale), FRotator(0.f, Yaw - 90.f, 0.f));
	if (AnimSit)
	{
		PlayerMesh->PlayAnimation(AnimSit, true);
	}
}

void ASTBWalker::StartLie(const FVector& PadTop, const FVector& HeadDir)
{
	StopRest();
	USkeletalMesh* Mesh = PlayerMesh ? PlayerMesh->GetSkeletalMeshAsset() : nullptr;
	if (!Mesh)
	{
		return;
	}
	RestKind = 2;
	RestReturn = GetActorLocation();
	RestReturnRot = GetActorRotation();
	RestMeshHome = PlayerMesh->GetRelativeTransform();
	bRestWasThirdPerson = bThirdPerson;
	bFrozen = true;
	bThirdPerson = true;
	// Kamera schaut von der Seite auf die Liege
	SetActorLocationAndRotation(PadTop + FVector(0.f, 0.f, 50.f), FRotator(0.f, HeadDir.Rotation().Yaw + 90.f, 0.f));
	ApplyCameraMode();
	CameraArm->SetRelativeRotation(FRotator(-34.f, 0.f, 0.f));
	CameraArm->TargetArmLength = 260.f;
	for (UStaticMeshComponent* Part : Parts) { Part->SetVisibility(false); }
	if (HatPart) { HatPart->SetVisibility(false); }
	if (GlassesPart) { GlassesPart->SetVisibility(false); }
	const FTransform Lie = STBShapes::LyingTransform(Mesh, 176.f, PadTop, HeadDir);
	PlayerMesh->SetUsingAbsoluteLocation(true);
	PlayerMesh->SetUsingAbsoluteRotation(true);
	PlayerMesh->SetWorldLocationAndRotation(Lie.GetLocation(), Lie.GetRotation());
	PlayerMesh->SetVisibility(true);
	if (AnimIdle)
	{
		PlayerMesh->PlayAnimation(AnimIdle, true);
		PlayerMesh->SetPlayRate(0.f);
		PlayerMesh->SetPosition(0.5f, false);
	}
}

void ASTBWalker::StopRest()
{
	if (RestKind == 0)
	{
		return;
	}
	const bool bWasLying = RestKind == 2;
	RestKind = 0;
	PlayerMesh->SetUsingAbsoluteLocation(false);
	PlayerMesh->SetUsingAbsoluteRotation(false);
	PlayerMesh->SetRelativeTransform(RestMeshHome);
	PlayerMesh->SetPlayRate(1.f);
	if (AnimIdle)
	{
		PlayerMesh->PlayAnimation(AnimIdle, true);
	}
	PlayingAnim = 0;
	if (bWasLying)
	{
		bFrozen = false;
		bThirdPerson = bRestWasThirdPerson;
		CameraArm->TargetArmLength = 340.f;
		SetActorLocationAndRotation(RestReturn, RestReturnRot);
		ApplyCameraMode();
	}
}

void ASTBWalker::ApplyCameraMode()
{
	if (bInside || bTruck)
	{
		FollowCamera->SetActive(false);
		EyeCamera->SetActive(true);
		if (PlayerMesh) { PlayerMesh->SetVisibility(false); }
		if (HatPart) { HatPart->SetVisibility(false); }
		if (GlassesPart) { GlassesPart->SetVisibility(false); }
		for (UStaticMeshComponent* Part : Parts) { Part->SetVisibility(false); }
		return;
	}
	const bool bShowBody = bThirdPerson || bShared;
	FollowCamera->SetActive(bThirdPerson);
	EyeCamera->SetActive(!bThirdPerson);
	const bool bHasSkel = PlayerMesh && PlayerMesh->GetSkeletalMeshAsset() != nullptr;
	if (PlayerMesh) { PlayerMesh->SetVisibility(bShowBody && bHasSkel); }
	for (UStaticMeshComponent* Part : Parts) { Part->SetVisibility(bShowBody && !bHasSkel); }
	if (HatPart) { HatPart->SetVisibility(bShowBody && HatPart->GetRelativeScale3D().Z > 0.01f); }
	if (GlassesPart) { GlassesPart->SetVisibility(bShowBody && GlassesPart->GetRelativeScale3D().Y > 0.01f); }
}

void ASTBWalker::ApplyAppearance(int32 Gender, int32 OutfitIdx, int32 HairIdx, int32 HatIdx, bool bGlasses)
{
	static const FLinearColor OutfitColors[5] = {
		FLinearColor(0.14f, 0.24f, 0.42f), // 0 Alltag (Jeans-Blau)
		FLinearColor(0.05f, 0.14f, 0.36f), // 1 Busfahrer-Uniform (Dunkelblau)
		FLinearColor(0.10f, 0.34f, 0.14f), // 2 Trachten-Janker (Tannengrün)
		FLinearColor(0.72f, 0.08f, 0.06f), // 3 Feuerwehr-Jacke (Signalrot)
		FLinearColor(0.04f, 0.04f, 0.05f), // 4 Boss-Anzug (Edelschwarz)
	};
	static const FLinearColor HairColors[5] = {
		FLinearColor(0.14f, 0.08f, 0.03f), // 0 Braun
		FLinearColor(0.78f, 0.62f, 0.22f), // 1 Blond
		FLinearColor(0.03f, 0.03f, 0.04f), // 2 Schwarz
		FLinearColor(0.58f, 0.18f, 0.06f), // 3 Rotbraun
		FLinearColor(0.64f, 0.66f, 0.68f), // 4 Silbergrau
	};
	static const FLinearColor HatColors[5] = {
		FLinearColor::Black,
		FLinearColor(0.04f, 0.12f, 0.34f), // 1 Busfahrer-Kappe
		FLinearColor(0.32f, 0.20f, 0.08f), // 2 Bauernhut
		FLinearColor(0.12f, 0.36f, 0.14f), // 3 Trachtenhut
		FLinearColor(0.95f, 0.84f, 0.10f), // 4 Feuerwehr-Helm
	};

	const int32 SafeOut = FMath::Clamp(OutfitIdx, 0, 4);
	const int32 SafeHair = FMath::Clamp(HairIdx, 0, 4);
	const int32 SafeHat = FMath::Clamp(HatIdx, 0, 4);
	DressUp(OutfitColors[SafeOut]);
	if (Parts.IsValidIndex(4) && Parts[4])
	{
		STBShapes::Paint(Parts[4], HairColors[SafeHair]);
	}

	// Passendes geriggtes 3D-Charaktermodell + Mixamo-Animationen (Idle/Walk/Run) aus /Game/Figuren laden!
	if (PlayerMesh)
	{
		IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
		TArray<FAssetData> Assets;
		Registry.GetAssetsByPath(FName(TEXT("/Game/Figuren")), Assets, true);
		const TCHAR* WantedToken = (Gender == 0)
			? (SafeOut == 1 ? TEXT("jessi") : SafeOut == 2 ? TEXT("leni") : SafeOut == 3 ? TEXT("nicole") : SafeOut == 4 ? TEXT("moser") : TEXT("charakter_sie"))
			: (SafeOut == 1 ? TEXT("walter") : SafeOut == 2 ? TEXT("sepp") : SafeOut == 3 ? TEXT("ferdl") : SafeOut == 4 ? TEXT("mario") : TEXT("charakter_er"));
		USkeletalMesh* FoundMesh = nullptr;
		FString BestIdleName;
		for (const FAssetData& Data : Assets)
		{
			const FName Cls = Data.AssetClassPath.GetAssetName();
			if (Cls == FName(TEXT("SkeletalMesh")) && !FoundMesh)
			{
				const FString Path = (Data.PackagePath.ToString() + TEXT("_") + Data.AssetName.ToString()).ToLower();
				if (Path.Contains(WantedToken))
				{
					FoundMesh = Cast<USkeletalMesh>(Data.GetAsset());
				}
			}
			else if (Cls == FName(TEXT("AnimSequence")))
			{
				const FString AName = Data.AssetName.ToString();
				const FString Low = AName.ToLower();
				if (Low.Contains(TEXT("sit")) && !Low.Contains(TEXT("talk")) && (!AnimSit || Data.PackagePath.ToString().Contains(TEXT("Animationen"))))
				{
					AnimSit = Cast<UAnimSequence>(Data.GetAsset());
				}
				else if (Low.Contains(TEXT("idle")) && (!AnimIdle || AName.Len() < BestIdleName.Len()))
				{
					AnimIdle = Cast<UAnimSequence>(Data.GetAsset());
					BestIdleName = AName;
				}
				else if (!AnimWalk && Low.Contains(TEXT("walk"))) { AnimWalk = Cast<UAnimSequence>(Data.GetAsset()); }
				else if (!AnimRun && Low.Contains(TEXT("run")))   { AnimRun = Cast<UAnimSequence>(Data.GetAsset()); }
			}
		}
		if (FoundMesh)
		{
			if (USkeleton* Skel = FoundMesh->GetSkeleton())
			{
				const FReferenceSkeleton& Ref = Skel->GetReferenceSkeleton();
				for (int32 b = 0; b < Ref.GetNum(); ++b)
				{
					const FString BName = Ref.GetBoneName(b).ToString().ToLower();
					const bool bRoot = (b == 0) || BName.Contains(TEXT("hips")) || BName.Contains(TEXT("pelvis")) || BName == TEXT("armature");
					Skel->SetBoneTranslationRetargetingMode(b,
						bRoot ? EBoneTranslationRetargetingMode::AnimationScaled : EBoneTranslationRetargetingMode::Skeleton, false);
				}
			}
			PlayerMesh->SetSkeletalMeshAsset(FoundMesh);
			const FBoxSphereBounds B = FoundMesh->GetBounds();
			const float Low = static_cast<float>(B.Origin.Z - B.BoxExtent.Z);
			const float High = static_cast<float>(B.Origin.Z + B.BoxExtent.Z);
			const float Scale = (High - Low > 0.01f) ? (176.f / (High - Low)) : 1.f;
			PlayerMesh->SetRelativeScale3D(FVector(Scale));
			PlayerMesh->SetRelativeLocation(FVector(0.f, 0.f, -88.f - Low * Scale));
			PlayerMesh->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
			PlayingAnim = -1;
			if (AnimIdle)
			{
				PlayerMesh->PlayAnimation(AnimIdle, true);
				PlayingAnim = 0;
			}
		}
	}

	if (HatPart)
	{
		if (SafeHat > 0)
		{
			HatPart->SetRelativeLocation(FVector(0.f, 0.f, 92.f));
			HatPart->SetRelativeScale3D(SafeHat == 2 || SafeHat == 3 ? FVector(0.46f, 0.46f, 0.14f) : FVector(0.32f, 0.32f, 0.16f));
			STBShapes::Paint(HatPart, HatColors[SafeHat]);
		}
		else
		{
			HatPart->SetRelativeScale3D(FVector(0.001f));
		}
	}
	if (GlassesPart)
	{
		if (bGlasses)
		{
			GlassesPart->SetRelativeLocation(FVector(15.f, 0.f, 76.f));
			GlassesPart->SetRelativeScale3D(FVector(0.05f, 0.26f, 0.07f));
			STBShapes::Paint(GlassesPart, FLinearColor(0.02f, 0.02f, 0.03f));
		}
		else
		{
			GlassesPart->SetRelativeScale3D(FVector(0.001f));
		}
	}
	ApplyCameraMode();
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

	// V oder C wechselt zu Fuß jederzeit zwischen Ego-Sicht & Third-Person-Ansicht!
	if (bHome && !bInside && !bNoLook && (PC->WasInputKeyJustPressed(EKeys::V) || PC->WasInputKeyJustPressed(EKeys::C)))
	{
		SetThirdPerson(!bThirdPerson);
	}

	// Maus: umsehen. W/S gehen, A/D zur Seite, Shift sprinten mit Ausdauer!
	float MouseX = 0.f;
	float MouseY = 0.f;
	if (!bCloseUp && !bNoLook)
	{
		PC->GetInputMouseDelta(MouseX, MouseY);
	}
	AddActorWorldRotation(FRotator(0.f, MouseX * 2.5f * ASTBWalker::MouseFactor, 0.f));
	LookPitch = FMath::Clamp(LookPitch + MouseY * 2.5f * ASTBWalker::MouseFactor, -55.f, 45.f);
	EyeCamera->SetRelativeRotation(FRotator(-10.f + LookPitch, 0.f, 0.f));
	CameraArm->SetRelativeRotation(FRotator(FMath::Clamp(-16.f + LookPitch, -55.f, 15.f), 0.f, 0.f));

	const float Side = (PC->IsInputKeyDown(EKeys::D) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::A) ? 1.f : 0.f);
	const float Walk = (PC->IsInputKeyDown(EKeys::W) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::S) ? 1.f : 0.f);
	const bool bMoving = (Walk != 0.f || Side != 0.f);

	const bool bWantsSprint = bMoving && !bSwimming && !bInside && PC->IsInputKeyDown(EKeys::LeftShift);
	if (bWantsSprint && !bExhausted && Stamina > 1.f)
	{
		bSprinting = true;
		Stamina = FMath::Max(0.f, Stamina - 22.f * DeltaSeconds);
		if (Stamina <= 0.5f) { bExhausted = true; bSprinting = false; }
	}
	else
	{
		bSprinting = false;
		const float Regen = bFastRecovery ? 26.f : 16.f;
		Stamina = FMath::Min(100.f, Stamina + Regen * DeltaSeconds);
		if (Stamina >= 22.f) { bExhausted = false; }
	}

	const float MoveSpeed = WalkSpeed * (bSwimming ? 0.62f : bSprinting ? 1.62f : 1.0f);

	if (bMoving)
	{
		FVector Next = GetActorLocation() + (GetActorForwardVector() * Walk + GetActorRightVector() * Side) * MoveSpeed * DeltaSeconds;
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
		Step += DeltaSeconds * (bSprinting ? 13.f : 8.f);
	}
	if (bSwimming)
	{
		SwimClock += DeltaSeconds;
		const FVector Cur = GetActorLocation();
		SetActorLocation(FVector(Cur.X, Cur.Y, 54.f + FMath::Sin(SwimClock * 3.4f) * 5.f));
	}
	const float Leg = bMoving ? FMath::Sin(Step) * (bSprinting ? 44.f : 30.f) : 0.f;
	HipL->SetRelativeRotation(FRotator(Leg, 0.f, 0.f));
	HipR->SetRelativeRotation(FRotator(-Leg, 0.f, 0.f));

	// Mixamo-Animation auf dem echten 3D-Spielercharakter flüssig umschalten (Idle / Walk / Run!)
	if (PlayerMesh && PlayerMesh->GetSkeletalMeshAsset() && RestKind == 0)
	{
		const int32 WantedAnim = !bMoving ? 0 : bSprinting ? 2 : 1;
		if (WantedAnim != PlayingAnim)
		{
			PlayingAnim = WantedAnim;
			UAnimSequence* Clip = (WantedAnim == 2 && AnimRun) ? AnimRun : (WantedAnim >= 1 && AnimWalk) ? AnimWalk : AnimIdle;
			if (Clip) { PlayerMesh->PlayAnimation(Clip, true); }
		}
	}

	// Auch die eigene Figur steht mit den Sohlen auf dem Boden (die Figur selbst bleibt, nur das Modell rückt)
	if (PlayerMesh && PlayerMesh->IsVisible() && RestKind == 0 && !bSwimming)
	{
		const float Gap = ASTBGameMode::FootGap(PlayerMesh, static_cast<float>(GetActorLocation().Z) - 89.f);
		PlayerMesh->AddRelativeLocation(FVector(0.f, 0.f, -FMath::Clamp(Gap, -20.f, 20.f)));
	}

	SwingTime = FMath::Max(0.f, SwingTime - DeltaSeconds);
	Shoulder->SetRelativeRotation(FRotator(SwingTime > 0.f ? FMath::Sin(SwingTime / 0.3f * PI) * 40.f : 0.f, 0.f, 0.f));
}
