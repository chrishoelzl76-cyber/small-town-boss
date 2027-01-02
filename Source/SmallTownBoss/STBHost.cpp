// Wirtin Hanni bei der Arbeit: sichtbares Zapfen, Rühren am Herd und Tragen der Bestellung
#include "Engine/TextRenderActor.h"
#include "STBSongs.h"
#include "STBGameMode.h"
#include "STBAudio.h"
#include "STBLines.h"
#include "STBProps.h"
#include "STBShapes.h"

#include "Animation/SkeletalMeshActor.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	using STBLines::Hanni;
	using STBLines::Franzi;
	const FVector Room(-7000.f, 7000.f, 0.f);   // Gaststube
	const FVector MugSpot(266.f, -94.f, 112.f); // Krug unter dem Zapfhahn
	const FVector PanSpot(270.f, 250.f, 118.f);

	UMaterialInterface* Surface(UObject* Owner, const FLinearColor& Color, float Rough)
	{
		UMaterialInterface* Parent = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Umgebung/MI_STBFarbe_Putz.MI_STBFarbe_Putz"));
		UMaterialInstanceDynamic* Mid = Parent ? UMaterialInstanceDynamic::Create(Parent, Owner) : nullptr;
		if (Mid)
		{
			Mid->SetVectorParameterValue(TEXT("Color"), Color);
			Mid->SetScalarParameterValue(TEXT("Rough"), Rough);
		}
		return Mid;
	}

	FName FindBone(const UPoseableMeshComponent* Mesh, const TCHAR* End)
	{
		for (int32 b = 0; b < Mesh->GetNumBones(); ++b)
		{
			const FName Bone = Mesh->GetBoneName(b);
			if (Bone.ToString().EndsWith(End))
			{
				return Bone;
			}
		}
		return NAME_None;
	}

	// dreht einen Knochen so, dass er zum Kind in die gewünschte Richtung zeigt (Richtung im Modell, vorne = +Y)
	void Aim(UPoseableMeshComponent* Mesh, const TCHAR* Bone, const TCHAR* Child, const FVector& Direction)
	{
		const FName From = FindBone(Mesh, Bone);
		const FName To = FindBone(Mesh, Child);
		if (From.IsNone() || To.IsNone())
		{
			return;
		}
		const FVector Now = (Mesh->GetBoneLocationByName(To, EBoneSpaces::ComponentSpace) - Mesh->GetBoneLocationByName(From, EBoneSpaces::ComponentSpace)).GetSafeNormal();
		const FQuat Turn = FQuat::FindBetweenNormals(Now, Direction.GetSafeNormal());
		const FQuat Old = Mesh->GetBoneRotationByName(From, EBoneSpaces::ComponentSpace).Quaternion();
		Mesh->SetBoneRotationByName(From, (Turn * Old).Rotator(), EBoneSpaces::ComponentSpace);
		Mesh->RefreshBoneTransforms();
	}

	// führt das Handgelenk genau an eine Stelle im Raum; der Ellbogen weicht nach außen unten aus
	void Reach(UPoseableMeshComponent* Mesh, const TCHAR* Side, const FVector& Target, const FVector& Elbow)
	{
		const FString Upper = FString(Side) + TEXT("Arm"), Fore = FString(Side) + TEXT("ForeArm"), Hand = FString(Side) + TEXT("Hand");
		const FName A = FindBone(Mesh, *Upper), B = FindBone(Mesh, *Fore), C = FindBone(Mesh, *Hand);
		if (A.IsNone() || B.IsNone() || C.IsNone())
		{
			return;
		}
		const FVector S = Mesh->GetBoneLocationByName(A, EBoneSpaces::WorldSpace);
		const float La = static_cast<float>(FVector::Dist(S, Mesh->GetBoneLocationByName(B, EBoneSpaces::WorldSpace)));
		const float Lb = static_cast<float>(FVector::Dist(Mesh->GetBoneLocationByName(B, EBoneSpaces::WorldSpace), Mesh->GetBoneLocationByName(C, EBoneSpaces::WorldSpace)));
		const FVector Way = (Target - S).GetSafeNormal();
		const float D = FMath::Clamp(static_cast<float>(FVector::Dist(S, Target)), FMath::Abs(La - Lb) + 1.f, La + Lb - 0.5f);
		const float Cos = FMath::Clamp((La * La + D * D - Lb * Lb) / (2.f * La * D), -1.f, 1.f);
		const FVector Out = FVector::VectorPlaneProject(Elbow - S, Way).GetSafeNormal();
		const FVector Bend = S + Way * La * Cos + Out * La * FMath::Sqrt(1.f - Cos * Cos);
		const FTransform& Frame = Mesh->GetComponentTransform();
		Aim(Mesh, *Upper, *Fore, Frame.InverseTransformVector(Bend - S));
		Aim(Mesh, *Fore, *Hand, Frame.InverseTransformVector(S + Way * D - Bend));
	}

	// Blickrichtung und rechte Seite der Figur
	void Sides(UPoseableMeshComponent* Mesh, float Yaw, FVector& Ahead, FVector& Right)
	{
		Ahead = FRotator(0.f, Yaw, 0.f).Vector();
		const FName A = FindBone(Mesh, TEXT("RightArm")), B = FindBone(Mesh, TEXT("LeftArm"));
		Right = A.IsNone() || B.IsNone() ? FVector(-Ahead.Y, Ahead.X, 0.f)
			: (Mesh->GetBoneLocationByName(A, EBoneSpaces::WorldSpace) - Mesh->GetBoneLocationByName(B, EBoneSpaces::WorldSpace)).GetSafeNormal2D();
	}

	// Finger schließen: Hand in eine Richtung, die drei Fingerglieder nacheinander um den Gegenstand krümmen.
	// Liefert die Mitte der Finger, dort sitzt, was gehalten wird.
	FVector Grasp(UPoseableMeshComponent* Mesh, const TCHAR* Side, const FVector& Along, const FVector& Curl)
	{
		const FString Hand = FString(Side) + TEXT("Hand"), One = Hand + TEXT("Index1"), Two = Hand + TEXT("Index2"), Three = Hand + TEXT("Index3"), Tip = Hand + TEXT("Index4");
		const FName Wrist = FindBone(Mesh, *Hand), Mid = FindBone(Mesh, *Two);
		if (Wrist.IsNone())
		{
			return Mesh->GetComponentLocation();
		}
		const FTransform& Frame = Mesh->GetComponentTransform();
		auto Turn = [&](const FString& Bone, const FString& Child, const FVector& Way)
		{
			Aim(Mesh, *Bone, *Child, Frame.InverseTransformVector(Way.GetSafeNormal()));
		};
		Turn(Hand, One, Along);
		Turn(One, Two, Along + Curl * 0.45f);
		Turn(Two, Three, Along * 0.45f + Curl);
		Turn(Three, Tip, Curl - Along * 0.25f);
		return Mesh->GetBoneLocationByName(Mid.IsNone() ? Wrist : Mid, EBoneSpaces::WorldSpace);
	}

	// Farbzeichen einer Spielkarte (0 Herz, 1 Pik, 2 Karo, 3 Kreuz) flach auf der Karte:
	// Mid = Mitte, U = rechts, V = oben, N = aus der Karte heraus
	void Pip(FSTBShape& Ink, int32 Suit, const FVector& Mid, const FVector& U, const FVector& V, const FVector& N, float Size)
	{
		auto At = [&](float X, float Y) { return Mid + (U * X + V * Y) * Size + N * 0.04f; };
		auto Dot = [&](float X, float Y, float R)
		{
			const FVector Radii = (U.GetAbs() + V.GetAbs()) * (R * Size) + N.GetAbs() * 0.07f;
			Ink.Blob(At(X, Y), Radii);
		};
		auto Square = [&](float X, float Y, float Side)
		{
			const FMatrix Basis = FRotationMatrix::MakeFromXY((U + V).GetSafeNormal(), (V - U).GetSafeNormal());
			const FVector Thin = FVector(Side * Size, Side * Size, 0.1f);
			Ink.RoundBox(At(X, Y), Thin, 0.03f, Basis.Rotator());
		};
		if (Suit == 0) { Dot(-0.22f, 0.14f, 0.27f); Dot(0.22f, 0.14f, 0.27f); Square(0.f, -0.08f, 0.6f); }
		else if (Suit == 1) { Dot(-0.22f, -0.1f, 0.27f); Dot(0.22f, -0.1f, 0.27f); Square(0.f, 0.12f, 0.6f); Dot(0.f, -0.42f, 0.11f); }
		else if (Suit == 2) { Square(0.f, 0.f, 0.68f); }
		else { Dot(0.f, 0.24f, 0.25f); Dot(-0.26f, -0.12f, 0.25f); Dot(0.26f, -0.12f, 0.25f); Dot(0.f, -0.42f, 0.11f); }
	}

	// blaue Ringe und Henkel wie bei den Krügen auf den Tischen; der Henkel zeigt nach vorne (+X)
	void SteinTrim(FSTBShape& Glaze, FSTBShape& Handle)
	{
		Glaze.Lathe(FVector::ZeroVector, { {6.2f, 3.4f}, {7.05f, 3.9f}, {6.35f, 4.8f} });
		Glaze.Lathe(FVector::ZeroVector, { {6.35f, 12.4f}, {7.05f, 13.2f}, {6.25f, 14} });
		TArray<FVector> Bow; // glatter Henkel in einem Stück
		for (int32 i = 0; i <= 16; ++i)
		{
			const float A = PI * i / 16.f;
			Bow.Add(FVector(6.2f + 5.2f * FMath::Sin(A), 0.f, 9.f + 5.f * FMath::Cos(A)));
		}
		Handle.Tube(Bow, 1.4f, 10);
	}

	// Stab zwischen zwei Punkten (Bierstrahl, Kochlöffel)
	void Stretch(AActor* Actor, const FVector& From, const FVector& To, float Thickness)
	{
		if (Actor)
		{
			const FVector Delta = To - From;
			Actor->SetActorLocationAndRotation((From + To) * 0.5f, FRotationMatrix::MakeFromZ(Delta).Rotator());
			Actor->SetActorScale3D(FVector(Thickness / 100.f, Thickness / 100.f, Delta.Size() / 100.f));
		}
	}
}

ASkeletalMeshActor* ASTBGameMode::HanniBody() const
{
	for (const FSTBPuppet& Puppet : Puppets)
	{
		if (Puppet.Figure != Hanni || FVector::Dist2D(Puppet.Base, Room) > 900.f)
		{
			continue;
		}
		for (const TWeakObjectPtr<AActor>& Part : Puppet.Parts)
		{
			if (ASkeletalMeshActor* Body = Cast<ASkeletalMeshActor>(Part.Get()))
			{
				return Body;
			}
		}
	}
	return nullptr;
}

void ASTBGameMode::StartHanniWork(bool bFood)
{
	EndHanniWork();
	UWorld* World = GetWorld();
	WorkClock = 0.f;
	MakeHanniPose();
	if (bFood)
	{
		HanniSpoon = STBShapes::Cylinder(World, Room + PanSpot, FVector(5, 5, 40), FLinearColor(0.55f, 0.32f, 0.12f), false);
		if (AStaticMeshActor* Spoon = Cast<AStaticMeshActor>(HanniSpoon.Get()))
		{
			Spoon->GetStaticMeshComponent()->SetMaterial(0, Surface(this, FLinearColor(0.16f, 0.075f, 0.025f), 0.6f));
		}
		UMaterialInterface* Steam = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Umgebung/M_STBDampf.M_STBDampf"));
		for (int32 i = 0; i < 6; ++i)
		{
			AStaticMeshActor* Puff = Cast<AStaticMeshActor>(STBShapes::Sphere(World, Room + PanSpot, FVector(12), FLinearColor::White, false));
			if (Puff && Steam)
			{
				Puff->GetStaticMeshComponent()->SetMaterial(0, Steam);
				Puff->GetStaticMeshComponent()->SetCastShadow(false);
			}
			HanniSteam.Add(Puff);
		}
	}
	else
	{
		FSTBShape Mug;
		Mug.Lathe(FVector::ZeroVector, { {0, 0}, {6.2f, 0}, {6.9f, 0.8f}, {6.9f, 2.2f}, {6.1f, 3.4f}, {6.1f, 14}, {6.8f, 15.2f}, {6.8f, 17}, {5.6f, 16.6f}, {5.5f, 14}, {0, 14} });
		HanniMug = Mug.Spawn(World, Room + MugSpot, Surface(this, FLinearColor(0.38f, 0.35f, 0.29f), 0.28f));
		HanniStream = STBShapes::Cylinder(World, Room + MugSpot, FVector(2, 2, 14), FLinearColor(0.75f, 0.42f, 0.03f), false);
		FSTBShape Foam;
		Foam.Blob(FVector::ZeroVector, FVector(5.8f, 5.8f, 3.4f));
		for (int32 i = 0; i < 5; ++i)
		{
			Foam.Blob(FVector(FMath::Cos(i * 1.3f) * 3.f, FMath::Sin(i * 1.3f) * 3.f, 1.8f), FVector(2.6f, 2.6f, 2.2f));
		}
		FSTBShape Glaze, Handle;
		SteinTrim(Glaze, Handle);
		if (AActor* Cup = HanniMug.Get())
		{
			for (AActor* Part : { Glaze.Spawn(World, Room + MugSpot, Surface(this, FLinearColor(0.015f, 0.04f, 0.22f), 0.25f)), Handle.Spawn(World, Room + MugSpot, Surface(this, FLinearColor(0.38f, 0.35f, 0.29f), 0.28f)) })
			{
				if (Part) { Part->AttachToActor(Cup, FAttachmentTransformRules::KeepWorldTransform); }
			}
		}
		HanniFoam = Foam.Spawn(World, Room + MugSpot, Surface(this, FLinearColor(0.88f, 0.82f, 0.64f), 0.9f));
	}
	AnimateHanniWork(0.f, bFood, 0.f);
}

// Für Handgriffe und Tragen tritt eine Doppelgängerin an ihre Stelle, deren Arme wir selbst bewegen
UPoseableMeshComponent* ASTBGameMode::MakeHanniPose()
{
	ASkeletalMeshActor* Body = HanniBody();
	if (!Body)
	{
		return nullptr;
	}
	if (AActor* Old = HanniPose.Get())
	{
		return Cast<UPoseableMeshComponent>(Old->GetRootComponent());
	}
	USkeletalMeshComponent* Source = Body->GetSkeletalMeshComponent();
	AActor* Actor = GetWorld()->SpawnActor<AActor>();
	UPoseableMeshComponent* Pose = NewObject<UPoseableMeshComponent>(Actor);
	Actor->SetRootComponent(Pose);
	Pose->SetSkinnedAssetAndUpdate(Source->GetSkeletalMeshAsset());
	for (int32 i = 0; i < Source->GetNumMaterials(); ++i)
	{
		Pose->SetMaterial(i, Source->GetMaterial(i));
	}
	Pose->RegisterComponent();
	Actor->SetActorTransform(Body->GetActorTransform());
	Source->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Body->SetActorHiddenInGame(true);
	HanniPose = Actor;
	return Pose;
}

void ASTBGameMode::AnimateHanniWork(float DeltaSeconds, bool bFood, float Done)
{
	WorkClock += DeltaSeconds;
	AActor* Actor = HanniPose.Get();
	UPoseableMeshComponent* Pose = Actor ? Cast<UPoseableMeshComponent>(Actor->GetRootComponent()) : nullptr;
	if (Pose)
	{
		FVector Ahead, Right;
		Sides(Pose, Actor->GetActorRotation().Yaw + 90.f, Ahead, Right);
		const FVector Me(Actor->GetActorLocation().X, Actor->GetActorLocation().Y, Room.Z);
		auto At = [&](float Forward, float Side, float Height) { return Me + Ahead * Forward + Right * Side + FVector(0.f, 0.f, Height); };
		if (bFood) // rechte Hand rührt über der Pfanne, linke liegt daneben; beide über der Platte
		{
			Reach(Pose, TEXT("Right"), At(30.f + 5.f * FMath::Sin(WorkClock * 6.f), 10.f + 5.f * FMath::Cos(WorkClock * 6.f), 134.f), At(-5.f, 45.f, 105.f));
			Reach(Pose, TEXT("Left"), At(24.f, -20.f, 128.f), At(-5.f, -45.f, 105.f));
			Grasp(Pose, TEXT("Right"), Ahead - FVector(0.f, 0.f, 0.3f), -Right - FVector(0.f, 0.f, 0.5f));
		}
		else // rechte Hand zieht den Hahn, linke wartet beim Krug
		{
			Reach(Pose, TEXT("Left"), At(27.f, -9.f, 124.f), At(-5.f, -45.f, 105.f));
			// die Finger legen sich von oben um den Knauf am Zapfhebel: Handgelenk nachführen, bis sie dort sitzen
			const FVector Knob = Room + FVector(301.f, -111.f, 154.f);
			FVector Wrist = At(30.f, 15.f, 154.f);
			for (int32 Pass = 0; Pass < 3; ++Pass)
			{
				Reach(Pose, TEXT("Right"), Wrist, At(-5.f, 45.f, 105.f));
				Wrist += Knob - Grasp(Pose, TEXT("Right"), Ahead, -FVector(0.f, 0.f, 1.f) + Ahead * 0.2f);
			}
		}
	}	if (bFood)
	{
		const FVector Stir = Room + PanSpot + FVector(FMath::Cos(WorkClock * 6.f) * 9.f, FMath::Sin(WorkClock * 6.f) * 9.f, -2.f);
		const FName Wrist = Pose ? FindBone(Pose, TEXT("RightHandIndex2")) : NAME_None;
		// der Stiel liegt in der Faust, knapp neben dem Fingerglied, nicht mitten hindurch
		FVector Curl(0.f, 0.f, -1.f);
		if (Pose)
		{
			FVector Front, Side;
			Sides(Pose, Actor->GetActorRotation().Yaw + 90.f, Front, Side);
			Curl = (-Side - FVector(0.f, 0.f, 0.5f)).GetSafeNormal();
		}
		const FVector Grip = Wrist.IsNone() ? Stir + FVector(25, 0, 25) : Pose->GetBoneLocationByName(Wrist, EBoneSpaces::WorldSpace) + Curl * 2.8f;
		Stretch(HanniSpoon.Get(), Grip + (Grip - Stir).GetSafeNormal() * 7.f, Stir, 2.6f);
		for (int32 i = 0; i < HanniSteam.Num(); ++i)
		{
			if (AActor* Puff = HanniSteam[i].Get())
			{
				const float Up = FMath::Frac(WorkClock * 0.55f + i / 6.f);
				Puff->SetActorLocation(Room + PanSpot + FVector(FMath::Sin(i * 2.1f + WorkClock) * 12.f, FMath::Cos(i * 3.7f) * 14.f, 6.f + Up * 85.f));
				Puff->SetActorScale3D(FVector(0.025f + Up * 0.06f)); // feine Dampfwölkchen statt weißer Bälle
			}
		}
	}
	else
	{
		// erst läuft das Bier, dann wächst der Schaum
		const bool bFlows = Done < 0.85f;
		if (AActor* Stream = HanniStream.Get())
		{
			Stream->SetActorHiddenInGame(!bFlows);
			Stretch(Stream, Room + FVector(266, -95, 131), Room + MugSpot + FVector(0, 0, 4.f + 11.f * Done), 2.2f + 0.4f * FMath::Sin(WorkClock * 25.f));
		}
		if (AActor* Foam = HanniFoam.Get())
		{
			Foam->SetActorHiddenInGame(Done < 0.25f);
			Foam->SetActorLocation(Room + MugSpot + FVector(0, 0, 5.f + 12.f * FMath::Min(Done, 1.f)));
		}
	}
}

void ASTBGameMode::EndHanniWork()
{
	for (TWeakObjectPtr<AActor>* Part : { &HanniPose, &HanniSpoon, &HanniMug, &HanniStream, &HanniFoam })
	{
		if (Part->IsValid())
		{
			(*Part)->Destroy();
		}
		Part->Reset();
	}
	for (const TWeakObjectPtr<AActor>& Puff : HanniSteam)
	{
		if (Puff.IsValid())
		{
			Puff->Destroy();
		}
	}
	HanniSteam.Reset();
	if (ASkeletalMeshActor* Body = HanniBody())
	{
		Body->SetActorHiddenInGame(false);
	}
}

// Die Bestellung in ihrer Hand; Kind -1: nichts mehr tragen
void ASTBGameMode::CarryHanni(int32 Kind)
{
	for (const TWeakObjectPtr<AActor>& Part : HanniCarried)
	{
		if (Part.IsValid())
		{
			Part->Destroy();
		}
	}
	HanniCarried.Reset();
	if (Kind < 0)
	{
		EndHanniWork(); // Arme frei
		return;
	}
	UWorld* World = GetWorld();
	auto Keep = [this, World](const FSTBShape& Shape, const FLinearColor& Color, float Rough)
	{
		HanniCarried.Add(Shape.Spawn(World, Room, Surface(this, Color, Rough)));
	};
	bCarriesPlate = Kind >= 3;
	FSTBShape Body, Top, Food;
	if (Kind < 3) // Getränk mit Schaum
	{
		Body.Lathe(FVector::ZeroVector, { {0, 0}, {6.2f, 0}, {6.9f, 1}, {6.1f, 3.4f}, {6.1f, 14}, {6.8f, 15.2f}, {6.8f, 17}, {0, 16} });
		Top.Blob(FVector(0, 0, 17), FVector(5.8f, 5.8f, 3));
		Keep(Body, FLinearColor(0.38f, 0.35f, 0.29f), 0.28f);
		Keep(Top, FLinearColor(0.88f, 0.82f, 0.64f), 0.9f);
		FSTBShape Glaze, Handle;
		SteinTrim(Glaze, Handle);
		Keep(Glaze, FLinearColor(0.015f, 0.04f, 0.22f), 0.25f);
		Keep(Handle, FLinearColor(0.38f, 0.35f, 0.29f), 0.28f);
	}
	else // Teller mit Essen
	{
		Body.Lathe(FVector::ZeroVector, { {0, 0}, {10, 0}, {15, 2}, {15.6f, 3}, {14, 3}, {10, 1.6f}, {0, 1.6f} }, 24);
		Food.Blob(FVector(-3, 0, 4), FVector(3, 8, 3));
		Food.Blob(FVector(4, 0, 4), FVector(3, 8, 3));
		Food.Blob(FVector(0, 7, 4.5f), FVector(5, 4, 3.5f));
		Keep(Body, FLinearColor(0.62f, 0.58f, 0.5f), 0.25f);
		Keep(Food, FLinearColor(0.3f, 0.09f, 0.025f), 0.35f);
	}
	MoveCarried();
}

// beim Tragen: Beine wie beim Gehen, beide Arme halten die Bestellung
void ASTBGameMode::MoveCarried()
{
	ASkeletalMeshActor* Body = HanniBody();
	UPoseableMeshComponent* Pose = Body && HanniCarried.Num() > 0 ? MakeHanniPose() : nullptr;
	if (!Pose)
	{
		return;
	}
	Pose->GetOwner()->SetActorTransform(Body->GetActorTransform());
	Pose->CopyPoseFromSkeletalComponent(Body->GetSkeletalMeshComponent());
	Pose->RefreshBoneTransforms();
	const FRotator Facing(0.f, Body->GetActorRotation().Yaw + 90.f, 0.f);
	FVector Ahead, Right;
	Sides(Pose, Facing.Yaw, Ahead, Right);
	const FVector At = FVector(Body->GetActorLocation().X, Body->GetActorLocation().Y, Room.Z + 108.f) + Ahead * 25.f;
	// Die Hände werden so nachgeführt, dass die Fingermitte genau auf dem Griff liegt
	const float Wide = bCarriesPlate ? 17.f : 11.f;
	const float Lift = bCarriesPlate ? -6.f : 7.f;
	const FVector Under(0.f, 0.f, bCarriesPlate ? 0.25f : 0.f);
	for (const float E : { 1.f, -1.f }) // 1 = rechts, -1 = links
	{
		const TCHAR* Side = E > 0.f ? TEXT("Right") : TEXT("Left");
		const FVector Elbow = At - Ahead * 25.f + Right * (E * 35.f) - FVector(0.f, 0.f, 20.f);
		FVector Wrist = At - Ahead * 6.f + Right * (E * Wide) + FVector(0.f, 0.f, Lift);
		// Krug: rechts durch den Henkel, links außen an den Bauch des Krugs. Teller: unter den Rand.
		const FVector Hold = bCarriesPlate ? At + Right * (E * 14.f) - FVector(0.f, 0.f, 4.f)
			: At + Right * (E > 0.f ? 9.f : -7.2f) + Ahead * (E > 0.f ? 0.f : 1.5f) + FVector(0.f, 0.f, 9.f);
		for (int32 Pass = 0; Pass < 3; ++Pass)
		{
			Reach(Pose, Side, Wrist, Elbow);
			const FVector Fingers = Grasp(Pose, Side, Ahead + Under, -Right * (E * (bCarriesPlate ? 1.f : E > 0.f ? 1.1f : 0.8f)));
			Wrist += Hold - Fingers;
		}
	}
	for (const TWeakObjectPtr<AActor>& Part : HanniCarried)
	{
		if (Part.IsValid())
		{
			Part->SetActorLocationAndRotation(At + FVector(0.f, 0.f, bCarriesPlate ? -4.f : 0.f), bCarriesPlate ? Facing : Right.Rotation()); // Henkel zur rechten Hand
		}
	}
}

// ------------------------------------------------------------------ Stimmung: Franzis Lieder und das Gerede in der Stube

namespace
{
	struct FTalk { const TCHAR* Lines[3]; }; // reihum: Sepp, Karl, Franzi
	const FTalk InnTalks[] = {
		{ { TEXT("Meine Kuh schaut seit gestern so komisch."), TEXT("Vielleicht hat sie dich gesehen."), TEXT("Darüber schreib ich ein Lied!") } },
		{ { TEXT("Karl, hast du meine Post schon wieder gelesen?"), TEXT("Nur die erste Seite, ehrlich."), TEXT("Und, steht was Spannendes drin?") } },
		{ { TEXT("Das Bier ist heute besonders gut."), TEXT("Das sagst du bei jedem Krug."), TEXT("Weil jeder Krug sein Bestes gibt!") } },
		{ { TEXT("Beim Wetter wird das nix mit dem Heu."), TEXT("Die Wettervorhersage sagt Sonne."), TEXT("Die sagt auch, ich sing leise.") } },
		{ { TEXT("Noch eine Runde Schnapsen?"), TEXT("Du mischelst aber nicht mehr."), TEXT("Ich spiel um ein Lied, ihr um Geld.") } },
		{ { TEXT("Früher hat das Bier drei Schilling gekostet."), TEXT("Früher hast du auch bezahlt."), TEXT("Aua. Der hat gesessen.") } },
		{ { TEXT("Die Hanni schaut müde aus."), TEXT("Dann trag du einmal die Krüge."), TEXT("Ich trag nur die Stimmung.") } },
		{ { TEXT("Am Sonntag ist Frühschoppen."), TEXT("Und am Montag Spätschoppen."), TEXT("Und dazwischen üb ich.") } },
	};

	const TCHAR* const InnChatter[] = {
		TEXT("So gemütlich hat man's daheim nicht."),
		TEXT("Riecht das gut aus der Küche!"),
		TEXT("Der Franzi trifft heute sogar ein paar Töne."),
		TEXT("Nur auf ein Glaserl, hab ich gesagt. Vor drei Stunden."),
		TEXT("Hast du das vom Kranz schon gehört?"),
		TEXT("Die Hanni ist einfach die Beste."),
		TEXT("Ein Schnitzel geht immer."),
		TEXT("Beim Feuer da möcht ich überwintern."),
		TEXT("Morgen fang ich mit der Diät an. Vielleicht."),
		TEXT("Wer zahlt die nächste Runde? Ich frag für einen Freund."),
		TEXT("Das Brot ist von der Leni, das schmeckt man."),
		TEXT("Im Fernsehen kommt eh nichts, da bleib ich lieber."),
		TEXT("Prost! Auf Bad Radau!"),
		TEXT("Die Bürgermeisterin will wieder Parkuhren. In Radau!"),
		TEXT("Meine bessere Hälfte glaubt, ich bin beim Sport."),
		TEXT("Noch zehn Minuten, dann geh ich. Sagen wir zwanzig."),
	};
}

void ASTBGameMode::UpdateInnTalk(float DeltaSeconds)
{
	// Franzi stimmt immer wieder ein Lied an. Die Musik läuft auch während eines Gesprächs weiter,
	// darum zählen die Zeilen immer mit.
	InnSingTime -= DeltaSeconds;
	const int32 No = FranziSongIndex % UE_ARRAY_COUNT(STBSongs::Inn);
	if (SongLine >= 0)
	{
		for (FSTBTable& T : Tables)
		{
			if (T.State == 1 || T.State == 2 || T.State == 4)
			{
				T.Left += DeltaSeconds * 0.35f; // Gäste warten durch die Musik länger
			}
		}
	}
	if (InnSingTime <= 0.f && SongLine < 0 && TalkLine < 0 && ChatWith < 0) // nicht mitten ins Gespräch
	{
		if (!bSongWanted) // erst ruft ihm jemand zu
		{
			GuestSays(BanterNext % 2 == 0 ? STBLines::Sepp : STBLines::Karl, TEXT("Franzi, sing moi!"));
			bSongWanted = true;
			InnSingTime = 3.5f;
		}
		else
		{
			bSongWanted = false;
			FestSongLine = -1;
			SongLine = 0;
			InnSingTime = STBSongs::IntroSeconds;
			if (Audio) { Audio->Play(ASTBAudio::Song, FString::Printf(TEXT("lied_w%02d"), No + 1), 0.4f); }
			SongStep = STBSongs::Step(Audio ? Audio->Remaining(ASTBAudio::Song) : 120.f);
		}
	}
	else if (InnSingTime <= 0.f && SongLine >= 0 && SongLine < STBSongs::SungLines)
	{
		if (ChatWith < 0)
		{
			ShowSubtitle(Franzi, STBSongs::Line(STBSongs::Inn[No], SongLine), SongStep - 0.1f);
		}
		InnSingTime = SongStep;
		++SongLine;
	}
	else if (InnSingTime <= 0.f && SongLine >= STBSongs::SungLines) // Lied aus: Applaus, Spende, Pause
	{
		SongLine = -1;
		++FranziSongIndex;
		++SongCount;
		InnSingTime = FMath::FRandRange(150.f, 300.f);
		BanterTime = 4.5f;
		Money += 2; // Musik-Spende in die Kassa
	}
	if (ChatWith >= 0)
	{
		return;
	}

	// dazwischen wird geredet: Wortwechsel am Stammtisch und Gäste an den Tischen
	BanterTime -= DeltaSeconds;
	if (SongLine >= 0 || (bSongWanted && TalkLine < 0) || BanterTime > 0.f || !Audio || Audio->IsSpeaking())
	{
		return;
	}
	if (TalkLine < 0 && BanterNext % 2 == 1)
	{
		TArray<int32> Seated;
		for (int32 i = 0; i < 3; ++i)
		{
			if (Tables[i].State >= 1 && Tables[i].State <= 4 && Tables[i].bSeated) { Seated.Add(i); }
		}
		if (Seated.Num() > 0)
		{
			++BanterNext;
			BanterTime = 7.f;
			GuestSays(Tables[Seated[FMath::RandRange(0, Seated.Num() - 1)]].Figure, InnChatter[FMath::RandRange(0, 15)]);
			return;
		}
	}
	const int32 Speakers[3] = { STBLines::Sepp, STBLines::Karl, STBLines::Franzi };
	TalkLine = FMath::Max(0, TalkLine);
	GuestSays(Speakers[TalkLine], InnTalks[TalkCount % UE_ARRAY_COUNT(InnTalks)].Lines[TalkLine]);
	BanterTime = 4.5f;
	if (++TalkLine >= 3)
	{
		TalkLine = -1;
		++TalkCount;
		++BanterNext;
		BanterTime = 8.f;
	}
}

// ------------------------------------------------------------------ Stammtisch: Kartenrunde, nur solange offen ist

void ASTBGameMode::UpdateStammtisch(float DeltaSeconds)
{
	const int32 Players[3] = { STBLines::Sepp, STBLines::Karl, STBLines::Franzi };
	const FVector Seat[3] = { FVector(1.f, 0.f, 0.f), FVector(0.f, -1.f, 0.f), FVector(0.f, 1.f, 0.f) };
	const FVector Table = Room + FVector(-350.f, -270.f, 0.f);
	UWorld* World = GetWorld();
	CardClock += DeltaSeconds;
	for (const TWeakObjectPtr<AActor>& Prop : StammProps)
	{
		if (Prop.IsValid()) { Prop->SetActorHiddenInGame(!bInnOpen); }
	}
	StammPoses.SetNum(3);
	if (APlayerController* Viewer = GetWorld()->GetFirstPlayerController())
	{
		FVector Eye;
		FRotator Look;
		Viewer->GetPlayerViewPoint(Eye, Look);
		for (const TWeakObjectPtr<AActor>& Prop : StammProps)
		{
			ATextRenderActor* Sign = Cast<ATextRenderActor>(Prop.Get());
			if (Sign)
			{
				Sign->SetActorRotation(FRotator(0.f, (Eye - Sign->GetActorLocation()).Rotation().Yaw, 0.f));
			}
		}
	}
	if (StammFans.Num() == 0)
	{
		UMaterialInterface* Paper = Surface(this, FLinearColor(0.75f, 0.72f, 0.62f), 0.6f);
		UMaterialInterface* Back = Surface(this, FLinearColor(0.35f, 0.02f, 0.02f), 0.5f);
		UMaterialInterface* Red = Surface(this, FLinearColor(0.5f, 0.004f, 0.004f), 0.5f);
		UMaterialInterface* Black = Surface(this, FLinearColor(0.004f, 0.004f, 0.006f), 0.5f);
		UMaterialInterface* Gold = Surface(this, FLinearColor(0.62f, 0.4f, 0.06f), 0.35f);
		for (int32 k = 0; k < 3; ++k)
		{
			// Fächer aus fünf Karten: Bildseite zum Spieler, roter Rücken mit Goldmuster zur Tischmitte
			FSTBShape Front, Rear, RedInk, BlackInk, Ornament;
			for (int32 i = 0; i < 5; ++i)
			{
				const float A = (i - 2) * 13.f;
				const FRotator Fan(0.f, 0.f, A);
				const FVector Mid = Fan.RotateVector(FVector(0.f, 0.f, 9.f)) + FVector(i * 0.45f, 0.f, 0.f);
				Front.RoundBox(Mid, FVector(0.35f, 8.4f, 13.f), 0.12f, Fan);
				Rear.RoundBox(Mid + FVector(0.2f, 0.f, 0.f), FVector(0.2f, 7.8f, 12.4f), 0.06f, Fan);
				const FVector U = Fan.RotateVector(FVector(0.f, -1.f, 0.f)), V = Fan.RotateVector(FVector(0.f, 0.f, 1.f)), N(-1.f, 0.f, 0.f);
				const int32 Suit = (i + k) % 4;
				FSTBShape& Ink = Suit % 2 == 0 ? RedInk : BlackInk;
				const FVector Face = Mid + FVector(-0.2f, 0.f, 0.f);
				Pip(Ink, Suit, Face - U * 2.7f + V * 4.6f, U, V, N, 2.2f);
				Pip(Ink, Suit, Face + U * 0.4f, U, V, N, 4.2f);
				// Rücken: Goldrand und Raute
				const FVector Rim = Mid + FVector(0.34f, 0.f, 0.f);
				for (const float E : { -1.f, 1.f })
				{
					Ornament.RoundBox(Rim + Fan.RotateVector(FVector(0.f, E * 3.1f, 0.f)), FVector(0.06f, 0.3f, 11.2f), 0.02f, Fan);
					Ornament.RoundBox(Rim + V * (E * 5.6f), FVector(0.06f, 6.5f, 0.3f), 0.02f, Fan);
				}
				Pip(Ornament, 2, Rim, -U, V, FVector(1.f, 0.f, 0.f), 3.6f);
			}
			StammFans.Add(Front.Spawn(World, Table, Paper));
			StammFans.Add(Rear.Spawn(World, Table, Back));
			StammFans.Add(RedInk.Spawn(World, Table, Red));
			StammFans.Add(BlackInk.Spawn(World, Table, Black));
			StammFans.Add(Ornament.Spawn(World, Table, Gold));

			// ausgespielte Karte: große Bildseite nach oben mit Ecken und Farbzeichen
			FSTBShape Card, Face;
			Card.RoundBox(FVector::ZeroVector, FVector(12.f, 8.f, 0.4f), 0.18f);
			const FVector U(0.f, 1.f, 0.f), V(1.f, 0.f, 0.f), N(0.f, 0.f, 1.f);
			const FVector Top(0.f, 0.f, 0.2f);
			const int32 Suit = k == 0 ? 0 : k == 1 ? 1 : 2;
			Pip(Face, Suit, Top + V * 4.3f - U * 2.5f, U, V, N, 2.f);
			Pip(Face, Suit, Top - V * 4.3f + U * 2.5f, -U, -V, N, 2.f);
			if (k == 1)
			{
				Pip(Face, Suit, Top, U, V, N, 5.f);
			}
			else
			{
				const int32 Count = k == 0 ? 3 : 2;
				for (int32 i = 0; i < Count; ++i)
				{
					Pip(Face, Suit, Top + V * ((i - (Count - 1) * 0.5f) * 3.4f), U, V, N, 2.8f);
				}
			}
			StammPlayed.Add(Card.Spawn(World, Table, Paper));
			StammPlayed.Add(Face.Spawn(World, Table, Suit % 2 == 0 ? Red : Black));
		}
	}
	const float Turn = CardClock / 3.2f;
	const int32 Active = static_cast<int32>(Turn) % 3;
	const float Part = FMath::Frac(Turn);
	for (int32 k = 0; k < 3; ++k)
	{
		ASkeletalMeshActor* Body = nullptr;
		for (const FSTBPuppet& Puppet : Puppets)
		{
			if (Puppet.Figure != Players[k] || FVector::Dist2D(Puppet.Base, Table) > 150.f)
			{
				continue;
			}
			for (const TWeakObjectPtr<AActor>& Piece : Puppet.Parts)
			{
				Body = Body ? Body : Cast<ASkeletalMeshActor>(Piece.Get());
			}
		}
		// Karte liegt, sobald sie ausgespielt ist; nach einer Runde wird abgeräumt
		const bool bLies = k < Active || (k == Active && Part > 0.5f);
		for (int32 c = k * 2; c < k * 2 + 2 && c < StammPlayed.Num(); ++c)
		{
			if (AActor* Card = StammPlayed[c].Get())
			{
				Card->SetActorHiddenInGame(!bInnOpen || !bLies);
				Card->SetActorLocationAndRotation(Table + Seat[k] * 13.f + FVector(0.f, 0.f, 79.2f + k * 0.4f), Seat[k].Rotation() + FRotator(0.f, k * 17.f - 14.f, 0.f));
			}
		}
		for (int32 f = k * 5; f < k * 5 + 5 && f < StammFans.Num(); ++f)
		{
			if (StammFans[f].IsValid()) { StammFans[f]->SetActorHiddenInGame(!bInnOpen || !Body); }
		}
		AActor* Double = StammPoses[k].Get();
		if (!Body || !bInnOpen)
		{
			if (Double) { Double->Destroy(); }
			if (Body) { Body->SetActorHiddenInGame(!bInnOpen); }
			continue;
		}
		USkeletalMeshComponent* Source = Body->GetSkeletalMeshComponent();
		if (!Double)
		{
			Double = World->SpawnActor<AActor>();
			UPoseableMeshComponent* Fresh = NewObject<UPoseableMeshComponent>(Double);
			Double->SetRootComponent(Fresh);
			Fresh->SetSkinnedAssetAndUpdate(Source->GetSkeletalMeshAsset());
			for (int32 m = 0; m < Source->GetNumMaterials(); ++m)
			{
				Fresh->SetMaterial(m, Source->GetMaterial(m));
			}
			Fresh->RegisterComponent();
			Source->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
			StammPoses[k] = Double;
		}
		UPoseableMeshComponent* Pose = Cast<UPoseableMeshComponent>(Double->GetRootComponent());
		Body->SetActorHiddenInGame(true);
		Double->SetActorTransform(Body->GetActorTransform());
		Pose->CopyPoseFromSkeletalComponent(Source);
		Pose->RefreshBoneTransforms();

		FVector Ahead, Right;
		Sides(Pose, (-Seat[k]).Rotation().Yaw, Ahead, Right);
		auto At = [&](float Out, float Side, float Height) { return Table + Seat[k] * Out + Right * Side + FVector(0.f, 0.f, Height); };
		const float Play = k == Active ? FMath::Sin(PI * Part) : 0.f;
		const FVector Rest = At(64.f, 20.f, 89.f);
		Reach(Pose, TEXT("Left"), At(52.f, -13.f, 86.f), At(105.f, -48.f, 70.f));
		Reach(Pose, TEXT("Right"), FMath::Lerp(Rest, At(30.f, 6.f, 92.f), Play) + FVector(0.f, 0.f, 10.f * Play), At(105.f, 48.f, 70.f));
		// Die Finger stehen hinter den Karten: Fächer zwischen Fingern und Spieler, nichts geht durch die Hand
		const FName Wrist = FindBone(Pose, TEXT("LeftHand"));
		if (!Wrist.IsNone())
		{
			const FVector Up(0.f, 0.f, 1.f);
			const FVector Fingers = Grasp(Pose, TEXT("Left"), Up - Seat[k] * 0.25f + Right * 0.35f, Right - Seat[k] * 0.2f);
			const FVector Grip = Fingers + Seat[k] * 2.6f - Up * 2.f;
			for (int32 f = k * 5; f < k * 5 + 5 && f < StammFans.Num(); ++f)
			{
				if (StammFans[f].IsValid()) { StammFans[f]->SetActorLocationAndRotation(Grip, FRotator(22.f, (-Seat[k]).Rotation().Yaw, 0.f)); }
			}
		}
		// die ausspielende Hand greift flach
		Grasp(Pose, TEXT("Right"), -Seat[k] - FVector(0.f, 0.f, 0.05f), -FVector(0.f, 0.f, 0.25f) - Seat[k] * 0.1f);
	}
}

// Sitzende Gäste legen die Hände auf den Tisch statt in die Platte
void ASTBGameMode::UpdateSeatedArms()
{
	const FVector2D Tables2D[3] = { FVector2D(-60.f, -250.f), FVector2D(-60.f, 250.f), FVector2D(-360.f, 260.f) };
	for (int32 i = 0; i < 3; ++i)
	{
		const FSTBTable& T = Tables[i];
		const FVector Middle = Room + FVector(Tables2D[i].X, Tables2D[i].Y, 0.f);
		ASkeletalMeshActor* Body = nullptr;
		if (T.State > 0 && T.bSeated)
		{
			for (const FSTBPuppet& Puppet : Puppets)
			{
				if (Puppet.Figure != T.Figure || FVector::Dist2D(Puppet.Base, Middle) > 130.f)
				{
					continue;
				}
				for (const TWeakObjectPtr<AActor>& Piece : Puppet.Parts)
				{
					Body = Body ? Body : Cast<ASkeletalMeshActor>(Piece.Get());
				}
			}
		}
		AActor* Double = SeatPoses[i].Get();
		// alte Doppelgängerin gehört zu einem anderen Gast
		if (Double && (!Body || Double->GetOwner() != Body))
		{
			Double->Destroy();
			Double = nullptr;
			SeatPoses[i].Reset();
		}
		if (!Body)
		{
			continue;
		}
		USkeletalMeshComponent* Source = Body->GetSkeletalMeshComponent();
		if (!Double)
		{
			Source->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
			FActorSpawnParameters Params;
			Params.Owner = Body;
			Double = GetWorld()->SpawnActor<AActor>(Params);
			UPoseableMeshComponent* Fresh = NewObject<UPoseableMeshComponent>(Double);
			Double->SetRootComponent(Fresh);
			Fresh->SetSkinnedAssetAndUpdate(Source->GetSkeletalMeshAsset());
			for (int32 m = 0; m < Source->GetNumMaterials(); ++m)
			{
				Fresh->SetMaterial(m, Source->GetMaterial(m));
			}
			Fresh->RegisterComponent();
			SeatPoses[i] = Double;
		}
		UPoseableMeshComponent* Pose = Cast<UPoseableMeshComponent>(Double->GetRootComponent());
		Body->SetActorHiddenInGame(true);
		Double->SetActorTransform(Body->GetActorTransform());
		Pose->CopyPoseFromSkeletalComponent(Source);
		Pose->RefreshBoneTransforms();
		for (const TCHAR* Side : { TEXT("Left"), TEXT("Right") })
		{
			const FName Wrist = FindBone(Pose, *(FString(Side) + TEXT("Hand")));
			const FName Arm = FindBone(Pose, *(FString(Side) + TEXT("Arm")));
			if (Wrist.IsNone() || Arm.IsNone())
			{
				continue;
			}
			const FVector Grip = Pose->GetBoneLocationByName(Wrist, EBoneSpaces::WorldSpace);
			const FVector Off = Grip - Middle;
			if (FMath::Abs(Off.X) > 62.f || FMath::Abs(Off.Y) > 64.f || Off.Z > 83.f || Off.Z < 58.f)
			{
				continue;
			}
			const FVector Shoulder = Pose->GetBoneLocationByName(Arm, EBoneSpaces::WorldSpace);
			const FVector Out = Grip + (Shoulder - Middle).GetSafeNormal2D() * 40.f;
			Reach(Pose, Side, FVector(Grip.X, Grip.Y, Room.Z + 84.f), FVector(Out.X, Shoulder.Y + (Shoulder.Y - Grip.Y), Room.Z + 70.f));
		}
	}
}
