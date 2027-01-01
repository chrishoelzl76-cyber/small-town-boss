// Wirtin Hanni bei der Arbeit: sichtbares Zapfen, Rühren am Herd und Tragen der Bestellung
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
		const FName Shoulder = FindBone(Pose, TEXT("RightArm"));
		const float R = !Shoulder.IsNone() && Pose->GetBoneLocationByName(Shoulder, EBoneSpaces::ComponentSpace).X > 0.f ? 1.f : -1.f;
		if (bFood) // rechte Hand rührt, linke hält die Pfanne
		{
			Aim(Pose, TEXT("RightArm"), TEXT("RightForeArm"), FVector(R * 0.2f, 0.6f, -0.75f));
			Aim(Pose, TEXT("RightForeArm"), TEXT("RightHand"), FVector(R * 0.1f + 0.45f * FMath::Cos(WorkClock * 6.f), 1.f, 0.45f * FMath::Sin(WorkClock * 6.f)));
			Aim(Pose, TEXT("LeftArm"), TEXT("LeftForeArm"), FVector(-R * 0.25f, 0.4f, -0.85f));
			Aim(Pose, TEXT("LeftForeArm"), TEXT("LeftHand"), FVector(R * 0.1f, 1.f, -0.25f));
		}
		else // rechte Hand zieht den Hahn, linke hält den Krug
		{
			Aim(Pose, TEXT("RightArm"), TEXT("RightForeArm"), FVector(R * 0.25f, 0.5f, -0.65f));
			Aim(Pose, TEXT("RightForeArm"), TEXT("RightHand"), FVector(-R * 0.15f, 1.f, 0.55f + 0.2f * FMath::Sin(WorkClock * 4.f)));
			Aim(Pose, TEXT("LeftArm"), TEXT("LeftForeArm"), FVector(-R * 0.15f, 0.5f, -0.75f));
			Aim(Pose, TEXT("LeftForeArm"), TEXT("LeftHand"), FVector(R * 0.25f, 1.f, -0.15f));
		}
	}
	if (bFood)
	{
		const FVector Stir = Room + PanSpot + FVector(FMath::Cos(WorkClock * 6.f) * 9.f, FMath::Sin(WorkClock * 6.f) * 9.f, -2.f);
		const FName Wrist = Pose ? FindBone(Pose, TEXT("RightHand")) : NAME_None;
		const FVector Grip = Wrist.IsNone() ? Stir + FVector(25, 0, 25) : Pose->GetBoneLocationByName(Wrist, EBoneSpaces::WorldSpace);
		Stretch(HanniSpoon.Get(), Grip + FVector(0, 0, 12), Stir, 4.f);
		for (int32 i = 0; i < HanniSteam.Num(); ++i)
		{
			if (AActor* Puff = HanniSteam[i].Get())
			{
				const float Up = FMath::Frac(WorkClock * 0.55f + i / 6.f);
				Puff->SetActorLocation(Room + PanSpot + FVector(FMath::Sin(i * 2.1f + WorkClock) * 12.f, FMath::Cos(i * 3.7f) * 14.f, 6.f + Up * 85.f));
				Puff->SetActorScale3D(FVector(0.06f + Up * 0.22f));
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
	FSTBShape Body, Top, Food;
	if (Kind < 3) // Getränk mit Schaum
	{
		Body.Lathe(FVector::ZeroVector, { {0, 0}, {6.2f, 0}, {6.9f, 1}, {6.1f, 3.4f}, {6.1f, 14}, {6.8f, 15.2f}, {6.8f, 17}, {0, 16} });
		Top.Blob(FVector(0, 0, 17), FVector(5.8f, 5.8f, 3));
		Keep(Body, FLinearColor(0.38f, 0.35f, 0.29f), 0.28f);
		Keep(Top, FLinearColor(0.88f, 0.82f, 0.64f), 0.9f);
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
	const FName Shoulder = FindBone(Pose, TEXT("RightArm"));
	const float R = !Shoulder.IsNone() && Pose->GetBoneLocationByName(Shoulder, EBoneSpaces::ComponentSpace).X > 0.f ? 1.f : -1.f;
	Aim(Pose, TEXT("RightArm"), TEXT("RightForeArm"), FVector(R * 0.15f, 0.3f, -0.9f));
	Aim(Pose, TEXT("RightForeArm"), TEXT("RightHand"), FVector(-R * 0.3f, 1.f, 0.15f));
	Aim(Pose, TEXT("LeftArm"), TEXT("LeftForeArm"), FVector(-R * 0.15f, 0.3f, -0.9f));
	Aim(Pose, TEXT("LeftForeArm"), TEXT("LeftHand"), FVector(R * 0.3f, 1.f, 0.15f));

	const FRotator Facing(0.f, Body->GetActorRotation().Yaw + 90.f, 0.f);
	const FName Right = FindBone(Pose, TEXT("RightHand"));
	const FName Left = FindBone(Pose, TEXT("LeftHand"));
	const FVector Hands = Right.IsNone() || Left.IsNone()
		? FVector(Body->GetActorLocation().X, Body->GetActorLocation().Y, Room.Z + 103.f) + Facing.Vector() * 30.f
		: (Pose->GetBoneLocationByName(Right, EBoneSpaces::WorldSpace) + Pose->GetBoneLocationByName(Left, EBoneSpaces::WorldSpace)) * 0.5f + Facing.Vector() * 9.f;
	for (const TWeakObjectPtr<AActor>& Part : HanniCarried)
	{
		if (Part.IsValid())
		{
			Part->SetActorLocationAndRotation(Hands + FVector(0.f, 0.f, -3.f), Facing);
		}
	}
}

// ------------------------------------------------------------------ Stimmung: Franzis Lieder und das Gerede in der Stube

namespace
{
	struct FSong { const TCHAR* Tune; const TCHAR* Lines[4]; };
	const FSong InnTunes[] = {
		{ TEXT("franzi_lied"), {
			TEXT("♪ Ein Prosit, ein Prosit der Gemütlichkeit! ♪"),
			TEXT("♪ In Bad Radau, da hat a jeder Zeit. ♪"),
			TEXT("♪ Der Krug ist voll, der Tisch ist rund, ♪"),
			TEXT("♪ wer heimgeht jetzt, der ist nicht gsund! ♪") } },
		{ TEXT("franzi_lied2"), {
			TEXT("♪ Die Hanni zapft, die Hanni lacht, ♪"),
			TEXT("♪ sie rennt vom Mittag bis zur Nacht. ♪"),
			TEXT("♪ Ein Schnitzel da, ein Bier ums Eck, ♪"),
			TEXT("♪ und schaust du weg, ist's Würstel weg! ♪") } },
		{ TEXT("franzi_lied3"), {
			TEXT("♪ Der Bus, der kommt, der Bus, der fährt, ♪"),
			TEXT("♪ der Chef, der hat sich gut bewährt. ♪"),
			TEXT("♪ Und bleibt er einmal wo im Schnee, ♪"),
			TEXT("♪ dann schiebt ganz Radau, eins, zwei, drei, juchhe! ♪") } },
		{ TEXT("franzi_lied4"), {
			TEXT("♪ Holladio, der Mond steht schief, ♪"),
			TEXT("♪ der Postler liest an fremde Brief. ♪"),
			TEXT("♪ Der Pfarrer sagt: Nur eins noch, gell? ♪"),
			TEXT("♪ Beim dritten Krug vergeht das schnell! ♪") } },
	};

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
	if (ChatWith >= 0)
	{
		return;
	}

	// Franzi stimmt immer wieder ein Lied an, Zeile für Zeile
	InnSingTime -= DeltaSeconds;
	if (InnSingTime <= 0.f && TalkLine < 0) // nicht mitten ins Gespräch
	{
		const FSong& Song = InnTunes[FranziSongIndex % UE_ARRAY_COUNT(InnTunes)];
		if (SongLine < 0)
		{
			SongLine = 0;
		}
		if (Audio) { Audio->Play(ASTBAudio::Chat1, Song.Tune, 0.42f); }
		ShowSubtitle(Franzi, Song.Lines[SongLine], 3.8f);
		InnSingTime = 3.6f;
		if (++SongLine >= 4) // Lied aus: Applaus, Spende, Pause
		{
			SongLine = -1;
			++FranziSongIndex;
			++SongCount;
			InnSingTime = FMath::FRandRange(18.f, 28.f);
			BanterTime = 4.5f;
			for (FSTBTable& T : Tables)
			{
				if (T.State == 1 || T.State == 2 || T.State == 4)
				{
					T.Left += 6.f; // Gäste warten durch die Musik länger
				}
			}
			Money += 2; // Musik-Spende in die Kassa
		}
	}

	// dazwischen wird geredet: Wortwechsel am Stammtisch und Gäste an den Tischen
	BanterTime -= DeltaSeconds;
	if (SongLine >= 0 || BanterTime > 0.f || !Audio || Audio->IsSpeaking())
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
