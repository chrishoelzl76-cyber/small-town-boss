// Echte 3D-Modelle: Figuren (/Game/Figuren), Gebäude (/Game/Gebaeude), Fahrzeuge (/Game/Fahrzeuge) und Deko (/Game/Deko).
#include "ReferenceSkeleton.h"
#include "STBGameMode.h"
#include "STBLines.h"
#include "STBShapes.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Animation/SkeletalMeshActor.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Modules/ModuleManager.h"

using namespace STBLines;

namespace
{
	// Alles, was in einem Ordner unter /Game/Figuren liegt
	struct FSTBLook
	{
		FString Folder;
		TArray<USkeletalMesh*> Meshes; // eine oder mehrere Teile derselben Figur
		UAnimSequence* Idle = nullptr;
		FString IdleName;
		UAnimSequence* Walk = nullptr;
		UAnimSequence* Wave = nullptr;
		UAnimSequence* Angry = nullptr;
		UAnimSequence* Sit = nullptr;
		UAnimSequence* Talk = nullptr;
		UAnimSequence* Dance = nullptr;
		UAnimSequence* Clap = nullptr;
		UAnimSequence* Run = nullptr;
		UAnimSequence* Gestures[5] = {};
	};

	// Gesten erkennt man am Namen, z. B. Sepp_Nod
	const TCHAR* const GestureNames[5] = { TEXT("Nod"), TEXT("Shake"), TEXT("Happy"), TEXT("Rest"), TEXT("Dismiss") };

	// Normalisiert Ordner- und Dateinamen (klein, Umlaute groß & klein aufgelöst, nur Buchstaben/Ziffern)
	FString NormalizeAssetKey(const FString& Raw)
	{
		FString S = Raw;
		S.ReplaceInline(TEXT("Ä"), TEXT("ae"));
		S.ReplaceInline(TEXT("Ö"), TEXT("oe"));
		S.ReplaceInline(TEXT("Ü"), TEXT("ue"));
		S.ReplaceInline(TEXT("ä"), TEXT("ae"));
		S.ReplaceInline(TEXT("ö"), TEXT("oe"));
		S.ReplaceInline(TEXT("ü"), TEXT("ue"));
		S.ReplaceInline(TEXT("ß"), TEXT("ss"));
		S = S.ToLower();
		FString Clean;
		Clean.Reserve(S.Len());
		for (TCHAR Ch : S)
		{
			if (FChar::IsAlnum(Ch))
			{
				Clean.AppendChar(Ch);
			}
		}
		return Clean;
	}

	// Suchbegriffe je Figur (passt auf "01_Oma_Resi", "Oma Resi", "Resi", "Bauer", "Sänger Franzi", usw.)
	const TCHAR* FigureMatchToken(int32 Figure)
	{
		switch (Figure)
		{
		case Resi:     return TEXT("resi");
		case Monika:   return TEXT("monika");
		case Josef:    return TEXT("josef");
		case Sepp:     return TEXT("sepp");
		case Gruber:   return TEXT("gruber");
		case Karl:     return TEXT("karl");
		case Kevin:    return TEXT("kevin");
		case Nicole:   return TEXT("nicole");
		case Mia:      return TEXT("mia");
		case Tobi:     return TEXT("tobi");
		case Guest:    return TEXT("fahrgast");
		case Thief:    return TEXT("fremder");
		case Franzi:   return TEXT("franzi");
		case Hanni:    return TEXT("hanni");
		case Leni:     return TEXT("leni");
		case Toni:     return TEXT("toni");
		case Kranz:    return TEXT("rudikranz");
		case Moser:    return TEXT("moser");
		case Benedikt: return TEXT("benedikt");
		case Pichler:  return TEXT("pichler");
		case Hubert:   return TEXT("hubert");
		case Ziegler:  return TEXT("ziegler");
		case Mario:    return TEXT("mario");
		case Jessi:    return TEXT("jessi");
		case Amara:    return TEXT("amara");
		case Walter:   return TEXT("walter");
		case Gerti:    return TEXT("gerti");
		case Mehmet:   return TEXT("mehmet");
		case Sabine:   return TEXT("sabine");
		case Ferdl:    return TEXT("ferdl");
		case Lisa:     return TEXT("lisa");
		case Dominik:  return TEXT("dominik");
		case Alex:     return TEXT("alex");
		default:       return TEXT("");
		}
	}

	struct FSTBStaticEntry
	{
		FString FolderKey;
		FString Key;
		UStaticMesh* Mesh = nullptr;
	};

	struct FSTBAnimalEntry
	{
		FString FolderKey;
		USkeletalMesh* Mesh = nullptr;
	};

	TArray<FSTBStaticEntry> CachedBuildings;
	TArray<FSTBStaticEntry> CachedVehicles;
	TArray<FSTBStaticEntry> CachedProps;
	TArray<FSTBAnimalEntry> CachedAnimals;

	void ScanAnimalsFolder(TArray<FSTBAnimalEntry>& OutEntries, TArray<UObject*>& KeepAlive)
	{
		IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
		TArray<FAssetData> Assets;
		Registry.GetAssetsByPath(FName(TEXT("/Game/Tiere")), Assets, true);
		const FString RootStr(TEXT("/Game/Tiere"));
		for (const FAssetData& Data : Assets)
		{
			if (Data.AssetClassPath.GetAssetName() != FName(TEXT("SkeletalMesh")))
			{
				continue;
			}
			USkeletalMesh* Mesh = Cast<USkeletalMesh>(Data.GetAsset());
			if (!Mesh)
			{
				continue;
			}
			FString SubPath = Data.PackagePath.ToString();
			if (SubPath.StartsWith(RootStr))
			{
				SubPath = SubPath.RightChop(RootStr.Len());
			}
			SubPath.RemoveFromStart(TEXT("/"));
			FString FirstFolder = SubPath;
			int32 Slash = INDEX_NONE;
			if (FirstFolder.FindChar('/', Slash))
			{
				FirstFolder = FirstFolder.Left(Slash);
			}
			if (FirstFolder.IsEmpty())
			{
				FirstFolder = Data.AssetName.ToString();
			}
			FSTBAnimalEntry Entry;
			Entry.FolderKey = NormalizeAssetKey(FirstFolder);
			Entry.Mesh = Mesh;
			OutEntries.Add(Entry);
			KeepAlive.Add(Mesh);
		}
	}

	void ScanStaticFolder(const TCHAR* RootPath, TArray<FSTBStaticEntry>& OutEntries, TArray<UObject*>& KeepAlive)
	{
		IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
		TArray<FAssetData> Assets;
		Registry.GetAssetsByPath(FName(RootPath), Assets, true);
		const FString RootStr(RootPath);
		for (const FAssetData& Data : Assets)
		{
			if (Data.AssetClassPath.GetAssetName() != FName(TEXT("StaticMesh")))
			{
				continue;
			}
			UStaticMesh* Mesh = Cast<UStaticMesh>(Data.GetAsset());
			if (!Mesh)
			{
				continue;
			}
			// Ordnername + Assetname trennen, damit z. B. "Baum" NIEMALS "Weihnachtsbaum" oder "Maibaum" trifft!
			FString SubPath = Data.PackagePath.ToString();
			if (SubPath.StartsWith(RootStr))
			{
				SubPath = SubPath.RightChop(RootStr.Len());
			}
			SubPath.RemoveFromStart(TEXT("/"));
			FString FirstFolder = SubPath;
			int32 Slash = INDEX_NONE;
			if (FirstFolder.FindChar('/', Slash))
			{
				FirstFolder = FirstFolder.Left(Slash);
			}
			if (FirstFolder.IsEmpty())
			{
				FirstFolder = Data.AssetName.ToString();
			}
			FSTBStaticEntry Entry;
			Entry.FolderKey = NormalizeAssetKey(FirstFolder);
			Entry.Key = NormalizeAssetKey(SubPath + TEXT("_") + Data.AssetName.ToString());
			Entry.Mesh = Mesh;
			OutEntries.Add(Entry);
			KeepAlive.Add(Mesh);
		}
		OutEntries.Sort([](const FSTBStaticEntry& A, const FSTBStaticEntry& B) { return A.Key < B.Key; });
	}

	UStaticMesh* PickStaticMesh(const TArray<FSTBStaticEntry>& Entries, const TCHAR* Key, int32 VariantIndex)
	{
		const FString Needle = NormalizeAssetKey(Key);
		if (Needle.IsEmpty())
		{
			return nullptr;
		}
		TArray<UStaticMesh*> ExactMatches;
		TArray<UStaticMesh*> PrefixMatches;
		for (const FSTBStaticEntry& Entry : Entries)
		{
			if (!Entry.Mesh)
			{
				continue;
			}
			if (Entry.FolderKey == Needle)
			{
				ExactMatches.Add(Entry.Mesh);
			}
			else if (Entry.FolderKey.StartsWith(Needle))
			{
				PrefixMatches.Add(Entry.Mesh);
			}
		}
		const TArray<UStaticMesh*>& Chosen = ExactMatches.Num() > 0 ? ExactMatches : PrefixMatches;
		if (Chosen.Num() == 0)
		{
			return nullptr;
		}
		const int32 SafeIdx = FMath::Abs(VariantIndex) % Chosen.Num();
		return Chosen[SafeIdx];
	}

	void FindLooks(TArray<FSTBLook>& Looks)
	{
		IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
		TArray<FAssetData> Assets;
		Registry.GetAssetsByPath(FName(TEXT("/Game/Figuren")), Assets, true);
		const FString Root = TEXT("/Game/Figuren/");
		for (const FAssetData& Data : Assets)
		{
			const FString Path = Data.PackagePath.ToString();
			if (!Path.StartsWith(Root))
			{
				continue;
			}
			FString Folder = Path.RightChop(Root.Len());
			int32 Slash = INDEX_NONE;
			if (Folder.FindChar('/', Slash))
			{
				Folder = Folder.Left(Slash);
			}
			int32 At = INDEX_NONE;
			for (int32 i = 0; i < Looks.Num(); ++i)
			{
				if (Looks[i].Folder == Folder)
				{
					At = i;
				}
			}
			if (At == INDEX_NONE)
			{
				FSTBLook Fresh;
				Fresh.Folder = Folder;
				At = Looks.Add(Fresh);
			}
			UObject* Asset = Data.GetAsset();
			USkeletalMesh* Mesh = Cast<USkeletalMesh>(Asset);
			const FString Title = Data.AssetName.ToString();
			if (Mesh && !Title.Contains(TEXT("Walk")) && !Title.Contains(TEXT("Wav")) && !Title.Contains(TEXT("Angry")))
			{
				Looks[At].Meshes.Add(Mesh);
			}
			else if (UAnimSequence* Sequence = Cast<UAnimSequence>(Asset))
			{
				// Die Ruhebewegung: der kürzeste Name mit "Idle"
				const FString Name = Data.AssetName.ToString();
				if (Name.Contains(TEXT("Walk")))
				{
					Looks[At].Walk = Sequence; // die Gehbewegung
				}
				if (Name.Contains(TEXT("Wav")))
				{
					Looks[At].Wave = Sequence; // Winken ("Wave" oder "Waving")
				}
				if (Name.Contains(TEXT("Angry")))
				{
					Looks[At].Angry = Sequence;
				}
				if (Name.Contains(TEXT("Sit")) && !Name.Contains(TEXT("Talk")))
				{
					Looks[At].Sit = Sequence;
				}
				if (Name.Contains(TEXT("Talk")) && !Name.Contains(TEXT("Sit")))
				{
					Looks[At].Talk = Sequence;
				}
				if (Name.Contains(TEXT("Dance")))
				{
					Looks[At].Dance = Sequence;
				}
				if (Name.Contains(TEXT("Clap")))
				{
					Looks[At].Clap = Sequence;
				}
				if (Name.Contains(TEXT("Run")))
				{
					Looks[At].Run = Sequence;
				}
				for (int32 g = 0; g < 5; ++g)
				{
					if (Name.Contains(GestureNames[g]))
					{
						Looks[At].Gestures[g] = Sequence;
					}
				}
				if (Name.Contains(TEXT("Idle")) && (!Looks[At].Idle || Name.Len() < Looks[At].IdleName.Len()))
				{
					Looks[At].Idle = Sequence;
					Looks[At].IdleName = Name;
				}
			}
		}
	}

	// Erst exakter Figuren-Ordner (alle 33 Bewohner einzeln!), dann Rolle (Bauer, Polizist ...), sonst Mann/Frau
	const FSTBLook* PickLook(const TArray<FSTBLook>& Looks, int32 Figure)
	{
		const FString Token = FigureMatchToken(Figure);
		const FString NumPrefix = FString::Printf(TEXT("%02d"), Figure + 1);
		if (!Token.IsEmpty())
		{
			for (const FSTBLook& Look : Looks)
			{
				if (Look.Meshes.Num() == 0)
				{
					continue;
				}
				const FString NormFolder = NormalizeAssetKey(Look.Folder);
				if (NormFolder.Contains(Token) || NormFolder.StartsWith(NumPrefix))
				{
					return &Look;
				}
			}
		}
		const TCHAR* Role = Figure == Sepp ? TEXT("Bauer") : Figure == Toni ? TEXT("Arbeiter") : Figure == Kranz ? TEXT("Chef")
			: Figure == Hubert ? TEXT("Polizist") : Figure == Kevin ? TEXT("Student") : nullptr;
		const bool bWoman = VoiceType[Figure] == 81 || Figure == Mia;
		const FString Prefix = bWoman ? TEXT("Frau") : TEXT("Mann");
		TArray<const FSTBLook*> Fitting;
		for (const FSTBLook& Look : Looks)
		{
			if (Look.Meshes.Num() == 0)
			{
				continue;
			}
			if (Role && Look.Folder == Role)
			{
				return &Look;
			}
			if (Look.Folder.StartsWith(Prefix))
			{
				Fitting.Add(&Look);
			}
		}
		return Fitting.Num() > 0 ? Fitting[Figure % Fitting.Num()] : nullptr;
	}

	// Falls eine Figur nur ihr 3D-Modell im eigenen Ordner hat, können geteilte Mixamo-Animationen aus /Game/Figuren/Animationen genutzt werden
	void FillSharedAnimations(TArray<FSTBLook>& Looks)
	{
		const FSTBLook* Shared = nullptr;
		for (const FSTBLook& Look : Looks)
		{
			const FString Norm = NormalizeAssetKey(Look.Folder);
			if (Norm == TEXT("animationen") || Norm == TEXT("animations") || Norm == TEXT("shared"))
			{
				Shared = &Look;
				break;
			}
		}
		if (!Shared)
		{
			return;
		}
		for (FSTBLook& Look : Looks)
		{
			if (&Look == Shared)
			{
				continue;
			}
			if (!Look.Idle) { Look.Idle = Shared->Idle; Look.IdleName = Shared->IdleName; }
			if (!Look.Walk) { Look.Walk = Shared->Walk; }
			if (!Look.Wave) { Look.Wave = Shared->Wave; }
			if (!Look.Angry) { Look.Angry = Shared->Angry; }
			if (!Look.Sit) { Look.Sit = Shared->Sit; }
			if (!Look.Talk) { Look.Talk = Shared->Talk; }
			if (!Look.Dance) { Look.Dance = Shared->Dance; }
			if (!Look.Clap) { Look.Clap = Shared->Clap; }
			if (!Look.Run) { Look.Run = Shared->Run; }
			for (int32 g = 0; g < 5; ++g)
			{
				if (!Look.Gestures[g]) { Look.Gestures[g] = Shared->Gestures[g]; }
			}
		}
	}

	TArray<FSTBLook> CachedLooks;
	TWeakObjectPtr<ASTBGameMode> ScannedFor;

	void EnsureAssetCaches(ASTBGameMode* Owner, TArray<UObject*>& KeepAlive)
	{
		if (ScannedFor.Get() == Owner)
		{
			return;
		}
		ScannedFor = Owner;
		CachedLooks.Reset();
		CachedBuildings.Reset();
		CachedVehicles.Reset();
		CachedProps.Reset();
		CachedAnimals.Reset();
		KeepAlive.Reset();

		FindLooks(CachedLooks);
		FillSharedAnimations(CachedLooks);
		// WICHTIG: Skelett-Retargeting auf 'Skeleton' stellen (nur Hips = AnimationScaled!), damit dünne Figuren
		// wie Tobi, Lisa & Oma Resi ihre EIGENEN Schultern behalten und niemals Inspektor Huberts breite Arm-Abstände übernehmen!
		TSet<USkeleton*> FixedSkels;
		for (const FSTBLook& Found : CachedLooks)
		{
			for (USkeletalMesh* Mesh : Found.Meshes)
			{
				KeepAlive.Add(Mesh);
				if (USkeleton* Skel = Mesh ? Mesh->GetSkeleton() : nullptr)
				{
					if (!FixedSkels.Contains(Skel))
					{
						FixedSkels.Add(Skel);
						const FReferenceSkeleton& Ref = Skel->GetReferenceSkeleton();
						const int32 NumBones = Ref.GetNum();
						for (int32 b = 0; b < NumBones; ++b)
						{
							const FString BName = Ref.GetBoneName(b).ToString().ToLower();
							const bool bIsRootOrHips = (b == 0) || BName.Contains(TEXT("hips")) || BName.Contains(TEXT("pelvis")) || BName == TEXT("armature");
							Skel->SetBoneTranslationRetargetingMode(b,
								bIsRootOrHips ? EBoneTranslationRetargetingMode::AnimationScaled : EBoneTranslationRetargetingMode::Skeleton,
								false);
						}
					}
				}
			}
			KeepAlive.Add(Found.Idle);
			KeepAlive.Add(Found.Walk);
			KeepAlive.Add(Found.Wave);
			KeepAlive.Add(Found.Angry);
			KeepAlive.Add(Found.Sit);
			KeepAlive.Add(Found.Talk);
			KeepAlive.Add(Found.Dance);
			KeepAlive.Add(Found.Clap);
			KeepAlive.Add(Found.Run);
			for (int32 g = 0; g < 5; ++g)
			{
				KeepAlive.Add(Found.Gestures[g]);
			}
		}
		ScanStaticFolder(TEXT("/Game/Gebaeude"), CachedBuildings, KeepAlive);
		ScanStaticFolder(TEXT("/Game/Fahrzeuge"), CachedVehicles, KeepAlive);
		ScanStaticFolder(TEXT("/Game/Deko"), CachedProps, KeepAlive);
		ScanAnimalsFolder(CachedAnimals, KeepAlive);
		UE_LOG(LogTemp, Display, TEXT("STB: Modelle gescannt -> Figuren=%d, Gebaeude=%d, Fahrzeuge=%d, Deko=%d, Tiere=%d"),
			CachedLooks.Num(), CachedBuildings.Num(), CachedVehicles.Num(), CachedProps.Num(), CachedAnimals.Num());
	}
}

// Stellt das Modell einer Figur auf. Falsch, wenn es keines gibt: dann kommen die Klötze.
bool ASTBGameMode::SpawnModel(FSTBPuppet& Puppet, const FVector& Base, float Yaw, int32 Figure, bool bSitting)
{
	EnsureAssetCaches(this, LookAssets);
	const FSTBLook* Look = PickLook(CachedLooks, Figure);
	if (!Look || (bSitting && !Look->Sit))
	{
		return false;
	}
	// Größe und Sohle aus allen Teilen zusammen
	float Low = 1000000.f;
	float High = -1000000.f;
	for (USkeletalMesh* Mesh : Look->Meshes)
	{
		const FBoxSphereBounds Bounds = Mesh->GetBounds();
		Low = FMath::Min(Low, static_cast<float>(Bounds.Origin.Z - Bounds.BoxExtent.Z));
		High = FMath::Max(High, static_cast<float>(Bounds.Origin.Z + Bounds.BoxExtent.Z));
	}
	if (High - Low < 0.01f)
	{
		return false;
	}
	const bool bWoman = VoiceType[Figure] == 81;
	const float Wanted = Figures[Figure].bChild ? 125.f : bWoman ? 170.f : 180.f;
	const float Scale = Wanted / (High - Low);
	const FRotator Turn(0.f, Yaw - 90.f, 0.f); // importierte Figuren schauen nach +Y
	for (USkeletalMesh* Mesh : Look->Meshes)
	{
		ASkeletalMeshActor* Actor = GetWorld()->SpawnActor<ASkeletalMeshActor>(Base + FVector(0.f, 0.f, 3.f - Low * Scale), Turn);
		if (!Actor)
		{
			continue;
		}
		USkeletalMeshComponent* Body = Actor->GetSkeletalMeshComponent();
		Body->SetMobility(EComponentMobility::Movable);
		Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Body->SetSkeletalMeshAsset(Mesh);
		Actor->SetActorScale3D(FVector(Scale));
		// Stehende Dorfbewohner spielen IMMER ihre entspannte Steh-Animation (Idle), NIEMALS Sitzen in der Luft!
		if (UAnimSequence* Start = bSitting ? Look->Sit : Look->Idle)
		{
			Body->PlayAnimation(Start, true);
			Body->TickAnimation(0.f, false); // sofort in Haltung, nie kurz mit ausgestreckten Armen auf der Bank
			Body->RefreshBoneTransforms();
		}
		Puppet.Parts.Add(Actor);
	}
	Puppet.bModel = true;
	Puppet.Idle = Look->Idle;
	Puppet.Walk = Look->Walk;
	Puppet.Wave = Look->Wave;
	Puppet.Angry = Look->Angry;
	for (int32 g = 0; g < 5; ++g)
	{
		Puppet.Gestures[g] = Look->Gestures[g];
	}
	if (bSitting) // Sitzende bleiben sitzen, egal was sie gerade tun
	{
		Puppet.Idle = Puppet.Walk = Puppet.Wave = Puppet.Angry = Look->Sit;
		for (int32 g = 0; g < 5; ++g)
		{
			Puppet.Gestures[g] = Look->Sit;
		}
	}
	// Der Mund bleibt unsichtbar; er merkt sich nur, wo die Figur steht
	AActor* Spot = STBShapes::Box(GetWorld(), Base + FVector(0.f, 0.f, 157.f), FVector(3, 3, 3), FLinearColor::Black, false);
	Spot->SetActorHiddenInGame(true);
	Puppet.Parts.Add(Spot);
	Puppet.Mouth = Spot;
	UE_LOG(LogTemp, Display, TEXT("STB: Modell %s für %s (%d Teile, Bewegung: %s)"), *Look->Folder, Figures[Figure].Name, Look->Meshes.Num(), Look->Idle ? *Look->IdleName : TEXT("keine"));
	return true;
}

// Setzt ein vorhandenes 3D-Figurenmodell (z. B. Bauer Sepp) in ein Verkehrsfahrzeug.
bool ASTBGameMode::SpawnDriverModel(int32 Figure, TArray<TWeakObjectPtr<AActor>>& OutParts, TArray<FVector>& OutOffsets, TArray<float>& OutYawOffsets, const FVector& SeatOffset, float WantedHeight)
{
	EnsureAssetCaches(this, LookAssets);
	const FSTBLook* Look = PickLook(CachedLooks, Figure);
	if (!Look)
	{
		return false;
	}
	float Low = 1000000.f;
	float High = -1000000.f;
	for (USkeletalMesh* Mesh : Look->Meshes)
	{
		const FBoxSphereBounds Bounds = Mesh->GetBounds();
		Low = FMath::Min(Low, static_cast<float>(Bounds.Origin.Z - Bounds.BoxExtent.Z));
		High = FMath::Max(High, static_cast<float>(Bounds.Origin.Z + Bounds.BoxExtent.Z));
	}
	if (High - Low < 0.01f)
	{
		return false;
	}
	const float Scale = WantedHeight / (High - Low);
	const FVector DriverOffset = SeatOffset + FVector(0.f, 0.f, -Low * Scale);
	for (USkeletalMesh* Mesh : Look->Meshes)
	{
		ASkeletalMeshActor* Actor = GetWorld()->SpawnActor<ASkeletalMeshActor>(FVector(0.f, 0.f, -3000.f), FRotator(0.f, -90.f, 0.f));
		if (!Actor)
		{
			continue;
		}
		USkeletalMeshComponent* Body = Actor->GetSkeletalMeshComponent();
		Body->SetMobility(EComponentMobility::Movable);
		Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Body->SetSkeletalMeshAsset(Mesh);
		Actor->SetActorScale3D(FVector(Scale));
		// Fahrer im Auto spielen natürlich ihre Sitz-Animation (Sit)!
		if (UAnimSequence* DriveAnim = Look->Sit ? Look->Sit : Look->Idle)
		{
			Body->PlayAnimation(DriveAnim, true);
		}
		OutParts.Add(Actor);
		OutOffsets.Add(DriverOffset);
		OutYawOffsets.Add(-90.f);
	}
	return true;
}

// Die Bewegung zu einer Nummer. Fehlt das Winken, freut sie sich; fehlt das Abwinken, schimpft sie.
namespace
{
	UAnimSequence* ClipFor(const FSTBPuppet& Puppet, int32 Motion)
	{
		if (Motion == 1)
		{
			return Puppet.Walk.Get();
		}
		if (Motion == 2)
		{
			return Puppet.Wave.IsValid() ? Puppet.Wave.Get() : Puppet.Gestures[2].Get();
		}
		if (Motion == 3)
		{
			return Puppet.Angry.Get();
		}
		if (Motion == 8 && !Puppet.Gestures[4].IsValid())
		{
			return Puppet.Angry.Get();
		}
		return Motion >= 4 && Motion <= 8 ? Puppet.Gestures[Motion - 4].Get() : nullptr;
	}
}

// Manche Bewegungen ziehen die Figur in den Boden. Der Fußknochen sitzt über der Sohle: dieser Abstand
// (aus der Grundhaltung des Modells) bleibt erhalten, so dass die Schuhsohle genau auf dem Boden steht.
float ASTBGameMode::FootGap(const USkeletalMeshComponent* Mesh, float FloorZ)
{
	const USkeletalMesh* Asset = Mesh ? Mesh->GetSkeletalMeshAsset() : nullptr;
	if (!Asset)
	{
		return 0.f;
	}
	const FReferenceSkeleton& Ref = Asset->GetRefSkeleton();
	const FBoxSphereBounds Bounds = Asset->GetBounds();
	const float MeshLow = static_cast<float>(Bounds.Origin.Z - Bounds.BoxExtent.Z);
	const float Scale = static_cast<float>(Mesh->GetComponentScale().Z);
	float Gap = TNumericLimits<float>::Max();
	for (int32 b = 0; b < Ref.GetNum(); ++b)
	{
		const FName Bone = Ref.GetBoneName(b);
		const FString Name = Bone.ToString();
		if (!Name.Contains(TEXT("Foot")) && !Name.Contains(TEXT("Toe")))
		{
			continue;
		}
		FTransform T = Ref.GetRefBonePose()[b];
		for (int32 P = Ref.GetParentIndex(b); P >= 0; P = Ref.GetParentIndex(P))
		{
			T *= Ref.GetRefBonePose()[P];
		}
		const float Sole = (static_cast<float>(T.GetLocation().Z) - MeshLow) * Scale;
		Gap = FMath::Min(Gap, static_cast<float>(Mesh->GetSocketLocation(Bone).Z) - Sole - FloorZ);
	}
	return Gap < TNumericLimits<float>::Max() ? Gap : 0.f;
}

void ASTBGameMode::KeepFeetOnFloor(AActor* Actor, float FootHeight)
{
	const ASkeletalMeshActor* Body = Cast<ASkeletalMeshActor>(Actor);
	if (!Body)
	{
		return;
	}
	const float Gap = FootGap(Body->GetSkeletalMeshComponent(), FootHeight - 1.f);
	if (FMath::Abs(Gap) > 0.3f)
	{
		Actor->AddActorWorldOffset(FVector(0.f, 0.f, FMath::Clamp(-Gap, -25.f, 25.f)));
	}
}
// Stellt eine Figur woanders hin und wechselt zwischen Stehen und Gehen
void ASTBGameMode::PosePuppet(FSTBPuppet& Puppet, const FVector& Base, float Yaw, int32 Motion)
{
	const FRotator Old(0.f, Puppet.Yaw, 0.f);
	const FRotator Now(0.f, Yaw, 0.f);
	for (const TWeakObjectPtr<AActor>& Part : Puppet.Parts)
	{
		AActor* Actor = Part.Get();
		if (!Actor)
		{
			continue;
		}
		const FVector Offset = Old.UnrotateVector(Actor->GetActorLocation() - Puppet.Base);
		FRotator Turn = Actor->GetActorRotation();
		Turn.Yaw += Yaw - Puppet.Yaw;
		Actor->SetActorLocationAndRotation(Base + Now.RotateVector(Offset), Turn);
		ASkeletalMeshActor* Model = Motion != Puppet.Motion ? Cast<ASkeletalMeshActor>(Actor) : nullptr;
		UAnimSequence* Clip = ClipFor(Puppet, Motion);
		Clip = Clip ? Clip : Puppet.Idle.Get();
		if (Model && Clip)
		{
			Model->GetSkeletalMeshComponent()->PlayAnimation(Clip, true);
		}
		if (Puppet.Idle != Puppet.Walk) // nicht bei Sitzenden
		{
			KeepFeetOnFloor(Actor, static_cast<float>(Base.Z) + 1.5f);
		}
	}
	Puppet.Base = Base;
	Puppet.Yaw = Yaw;
	Puppet.Motion = Motion;
}

// Stellt ein 3D-Gebäude aus /Game/Gebaeude/ passgenau auf seinen Bauplatz (automatisch skaliert & auf Boden gesetzt).
bool ASTBGameMode::SpawnTownMesh(const TCHAR* Key, const FVector& Base, float Yaw, float TargetDepth, float TargetWidth, float TargetHeight, int32 VariantIndex, bool bWithCollision, AActor** OutSpawned)
{
	EnsureAssetCaches(this, LookAssets);
	// Häuser sehen außen wie die 3D-Vorlagen aus (Christopher, 2027-01-02), nicht wie die gebauten Wirtsstuben-Häuser
	UStaticMesh* Mesh = PickStaticMesh(CachedBuildings, Key, VariantIndex);
	if (!Mesh)
	{
		return false;
	}
	const FBoxSphereBounds Bounds = Mesh->GetBounds();
	const float SizeX = FMath::Max(1.f, static_cast<float>(Bounds.BoxExtent.X * 2.0));
	const float SizeY = FMath::Max(1.f, static_cast<float>(Bounds.BoxExtent.Y * 2.0));
	const float SizeZ = FMath::Max(1.f, static_cast<float>(Bounds.BoxExtent.Z * 2.0));

	// Die meisten Meshy-Gebäude haben ihre Fassade auf +Y (ExtraYaw = -90°);
	// Feuerwehrhaus, Tankstelle & Kirche haben ihre Front auf +X (ExtraYaw = 0°);
	// Pfandleihe hat Eingangstür & goldene Taschenuhr auf -X (ExtraYaw = 180°)!
	const FString NormKey = NormalizeAssetKey(Key);
	const bool bFrontIsPlusX  = NormKey.Contains(TEXT("feuerwehr")) || NormKey.Contains(TEXT("tankstelle")) || NormKey.Contains(TEXT("kirche"));
	const bool bFrontIsMinusX = NormKey.Contains(TEXT("pfandleihe"));
	const float ExtraYaw = bFrontIsPlusX ? 0.f : bFrontIsMinusX ? 180.f : -90.f;
	const float FootprintDepth = (bFrontIsPlusX || bFrontIsMinusX) ? SizeX : SizeY;
	const float FootprintWidth = (bFrontIsPlusX || bFrontIsMinusX) ? SizeY : SizeX;

	const float ScaleD = TargetDepth / FootprintDepth;
	const float ScaleW = TargetWidth / FootprintWidth;
	const float ScaleH = TargetHeight / SizeZ;
	const float UniformScale = FMath::Min(FMath::Min(ScaleD * 1.3f, ScaleW), ScaleH * 1.35f); // hinten darf das Haus tiefer werden
	const float MinZ = static_cast<float>(Bounds.Origin.Z - Bounds.BoxExtent.Z);

	const FRotator WorldRot(0.f, Yaw + ExtraYaw, 0.f);
	const FVector CenterOffset = WorldRot.RotateVector(FVector(-Bounds.Origin.X, -Bounds.Origin.Y, 0.0) * UniformScale);
	// Wird das Haus tiefer als der Platz, wächst es nach hinten: Fassade, Tür und Schild bleiben an ihrem Ort
	const FVector Back = FRotator(0.f, Yaw, 0.f).Vector() * FMath::Max(0.f, (FootprintDepth * UniformScale - TargetDepth) * 0.5f);
	const FVector SpawnLoc = Base - Back + CenterOffset + FVector(0.f, 0.f, -MinZ * UniformScale);

	AStaticMeshActor* Actor = GetWorld()->SpawnActor<AStaticMeshActor>(SpawnLoc, WorldRot);
	if (!Actor)
	{
		return false;
	}
	UStaticMeshComponent* Comp = Actor->GetStaticMeshComponent();
	Comp->SetMobility(EComponentMobility::Movable);
	Comp->SetStaticMesh(Mesh);
	Comp->SetCollisionEnabled(bWithCollision ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	Actor->SetActorScale3D(FVector(UniformScale));
	// Dynamische Material-Instanz für Glas-Spiegelung, warmes Abend-Fensterlicht & Regen-Glanz
	const int32 NumMats = Comp->GetNumMaterials();
	for (int32 m = 0; m < NumMats; ++m)
	{
		if (UMaterialInstanceDynamic* Mid = Comp->CreateAndSetMaterialInstanceDynamic(m))
		{
			Mid->SetScalarParameterValue(TEXT("NightGlow"), CurrentNightFactor);
			Mid->SetScalarParameterValue(TEXT("Wetness"), (DailyWeather == 2) ? 1.f : 0.f);
			BuildingWindowMIDs.Add(Mid);
		}
	}
	if (OutSpawned)
	{
		*OutSpawned = Actor;
	}
	UE_LOG(LogTemp, Display, TEXT("STB: 3D-Gebaeude [%s] -> %s (Scale %.2f)"), Key, *Mesh->GetName(), UniformScale);
	return true;
}

// Stellt ein 3D-Fahrzeug aus /Game/Fahrzeuge/ als Verkehrsfahrzeug auf (längste Achse automatisch in Fahrtrichtung +X).
bool ASTBGameMode::SpawnVehicleMesh(const TCHAR* Key, TArray<TWeakObjectPtr<AActor>>& OutParts, TArray<FVector>& OutOffsets, TArray<float>& OutYawOffsets, float TargetLength, float TargetWidth, float TargetHeight, int32 VariantIndex)
{
	EnsureAssetCaches(this, LookAssets);
	UStaticMesh* Mesh = PickStaticMesh(CachedVehicles, Key, VariantIndex);
	if (!Mesh)
	{
		return false;
	}
	const FBoxSphereBounds Bounds = Mesh->GetBounds();
	const float SizeX = FMath::Max(1.f, static_cast<float>(Bounds.BoxExtent.X * 2.0));
	const float SizeY = FMath::Max(1.f, static_cast<float>(Bounds.BoxExtent.Y * 2.0));
	const float SizeZ = FMath::Max(1.f, static_cast<float>(Bounds.BoxExtent.Z * 2.0));

	// Alle 10 Meshy-3D-Fahrzeuge schauen im Rohmodell entlang -Y (bzw. -X) -> +90° (bzw. +180°) dreht die Front exakt nach vorne (+X)!
	const bool bLongIsY = SizeY > SizeX * 1.05f;
	const float YawOffset = bLongIsY ? 90.f : 180.f;
	const float LongAxis = bLongIsY ? SizeY : SizeX;
	const float ShortAxis = bLongIsY ? SizeX : SizeY;

	const float ScaleL = TargetLength / LongAxis;
	const float ScaleW = TargetWidth / ShortAxis;
	const float ScaleH = TargetHeight / SizeZ;
	const float UniformScale = FMath::Min(ScaleL, FMath::Min(ScaleW * 1.15f, ScaleH * 1.25f));
	const float MinZ = static_cast<float>(Bounds.Origin.Z - Bounds.BoxExtent.Z);

	AStaticMeshActor* Actor = GetWorld()->SpawnActor<AStaticMeshActor>(FVector(0.f, 0.f, -3000.f), FRotator(0.f, YawOffset, 0.f));
	if (!Actor)
	{
		return false;
	}
	UStaticMeshComponent* Comp = Actor->GetStaticMeshComponent();
	Comp->SetMobility(EComponentMobility::Movable);
	Comp->SetStaticMesh(Mesh);
	Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Actor->SetActorScale3D(FVector(UniformScale));

	const FRotator LocalRot(0.f, YawOffset, 0.f);
	const FVector LocalOff = LocalRot.RotateVector(FVector(-Bounds.Origin.X, -Bounds.Origin.Y, 0.0) * UniformScale) + FVector(0.f, 0.f, -MinZ * UniformScale);
	OutParts.Add(Actor);
	OutOffsets.Add(LocalOff);
	OutYawOffsets.Add(YawOffset);
	Wheels.Add({ Comp, Comp->GetComponentLocation(), 0.f });
	UE_LOG(LogTemp, Display, TEXT("STB: 3D-Fahrzeug [%s] -> %s (Scale %.2f)"), Key, *Mesh->GetName(), UniformScale);
	return true;
}

// Stellt 3D-Deko aus /Game/Deko/ auf (Bäume, Bänke, Sonnenschirme, Tiere, Fest-Deko) und gibt den Actor zurück.
AActor* ASTBGameMode::SpawnPropActor(const TCHAR* Key, const FVector& Base, float Yaw, float TargetHeight, int32 VariantIndex)
{
	EnsureAssetCaches(this, LookAssets);
	UStaticMesh* Mesh = PickStaticMesh(CachedProps, Key, VariantIndex);
	if (!Mesh)
	{
		return nullptr;
	}
	const FBoxSphereBounds Bounds = Mesh->GetBounds();
	const float SizeZ = FMath::Max(1.f, static_cast<float>(Bounds.BoxExtent.Z * 2.0));
	const float UniformScale = TargetHeight / SizeZ;
	const float MinZ = static_cast<float>(Bounds.Origin.Z - Bounds.BoxExtent.Z);

	const FRotator WorldRot(0.f, Yaw, 0.f);
	const FVector CenterOffset = WorldRot.RotateVector(FVector(-Bounds.Origin.X, -Bounds.Origin.Y, 0.0) * UniformScale);
	const FVector SpawnLoc = Base + CenterOffset + FVector(0.f, 0.f, -MinZ * UniformScale);

	AStaticMeshActor* Actor = GetWorld()->SpawnActor<AStaticMeshActor>(SpawnLoc, WorldRot);
	if (!Actor)
	{
		return nullptr;
	}
	UStaticMeshComponent* Comp = Actor->GetStaticMeshComponent();
	Comp->SetMobility(EComponentMobility::Movable);
	Comp->SetStaticMesh(Mesh);
	Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Actor->SetActorScale3D(FVector(UniformScale));
	return Actor;
}

bool ASTBGameMode::SpawnPropMesh(const TCHAR* Key, const FVector& Base, float Yaw, float TargetHeight, int32 VariantIndex)
{
	return SpawnPropActor(Key, Base, Yaw, TargetHeight, VariantIndex) != nullptr;
}

// Findet ein geriggtes 3D-Tiermodell (USkeletalMesh) aus /Game/Tiere/<Name>/
USkeletalMesh* ASTBGameMode::FindAnimalMesh(const TCHAR* Key)
{
	EnsureAssetCaches(this, LookAssets);
	const FString Needle = NormalizeAssetKey(Key);
	if (Needle.IsEmpty())
	{
		return nullptr;
	}
	for (const FSTBAnimalEntry& Entry : CachedAnimals)
	{
		if (Entry.Mesh && Entry.FolderKey == Needle)
		{
			return Entry.Mesh;
		}
	}
	for (const FSTBAnimalEntry& Entry : CachedAnimals)
	{
		if (Entry.Mesh && Entry.FolderKey.StartsWith(Needle))
		{
			return Entry.Mesh;
		}
	}
	return nullptr;
}

// Unbekannte Dorfbewohner gibt es mehrfach: jede bekommt reihum eine andere Kleiderfarbe
static void DressUp(USkeletalMeshComponent* Body, const TCHAR* Token)
{
	const FString Who = FString(Token).ToLower();
	if (!Who.Contains(TEXT("fahrgast")) && !Who.Contains(TEXT("charakter")))
	{
		return;
	}
	static int32 Next = 0;
	const float Turns[6] = { 0.f, 0.36f, 0.72f, 0.18f, 0.54f, 0.88f };
	const float Turn = Turns[Next++ % 6];
	for (int32 m = 0; m < Body->GetNumMaterials(); ++m)
	{
		if (UMaterialInstanceDynamic* Mid = Body->CreateAndSetMaterialInstanceDynamic(m))
		{
			Mid->SetScalarParameterValue(TEXT("Kleidfarbe"), Turn);
		}
	}
}

// Stellt eine zusätzliche animierte 3D-Figur auf (z. B. Inspektor Hannes, Schulbub Lukas, Schulmädl Lina, Dorffest-Tänzer!)
AActor* ASTBGameMode::SpawnExtraCharacter(const TCHAR* Token, const FVector& Base, float Yaw, float WantedHeight, const TCHAR* AnimKeyword)
{
	EnsureAssetCaches(this, LookAssets);
	const FString Needle = NormalizeAssetKey(Token);
	const FSTBLook* Found = nullptr;
	for (const FSTBLook& Look : CachedLooks)
	{
		if (Look.Meshes.Num() > 0 && NormalizeAssetKey(Look.Folder).Contains(Needle))
		{
			Found = &Look;
			break;
		}
	}
	if (!Found || Found->Meshes.Num() == 0)
	{
		return nullptr;
	}
	USkeletalMesh* Mesh = Found->Meshes[0];
	const FBoxSphereBounds Bounds = Mesh->GetBounds();
	const float Low = static_cast<float>(Bounds.Origin.Z - Bounds.BoxExtent.Z);
	const float High = static_cast<float>(Bounds.Origin.Z + Bounds.BoxExtent.Z);
	if (High - Low < 0.01f)
	{
		return nullptr;
	}
	const float Scale = WantedHeight / (High - Low);
	ASkeletalMeshActor* Actor = GetWorld()->SpawnActor<ASkeletalMeshActor>(Base + FVector(0.f, 0.f, 3.f - Low * Scale), FRotator(0.f, Yaw - 90.f, 0.f));
	if (!Actor)
	{
		return nullptr;
	}
	USkeletalMeshComponent* Body = Actor->GetSkeletalMeshComponent();
	Body->SetMobility(EComponentMobility::Movable);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetSkeletalMeshAsset(Mesh);
	DressUp(Body, Token);
	Actor->SetActorScale3D(FVector(Scale));

	const FString WantedAnim = FString(AnimKeyword).ToLower();
	UAnimSequence* Clip = Found->Idle;
	if (WantedAnim.Contains(TEXT("dance")) && Found->Dance) { Clip = Found->Dance; }
	else if (WantedAnim.Contains(TEXT("clap")) && Found->Clap) { Clip = Found->Clap; }
	else if (WantedAnim.Contains(TEXT("talk")) && Found->Talk) { Clip = Found->Talk; }
	else if (WantedAnim.Contains(TEXT("sit")) && Found->Sit) { Clip = Found->Sit; }
	else if (WantedAnim.Contains(TEXT("wave")) && Found->Wave) { Clip = Found->Wave; }
	else if (WantedAnim.Contains(TEXT("happy")) && Found->Gestures[2]) { Clip = Found->Gestures[2]; }
	if (Clip)
	{
		Body->PlayAnimation(Clip, true);
	}
	if (!WantedAnim.Contains(TEXT("sit")))
	{
		Body->TickAnimation(0.f, false);
		Body->RefreshBoneTransforms();
		KeepFeetOnFloor(Actor, static_cast<float>(Base.Z) + 0.5f);
	}
	return Actor;
}

// Setzt eine sitzende Figur wirklich auf die Sitzfläche: das Becken kommt an die Stelle, egal wie die Figur gebaut ist
void ASTBGameMode::SitDown(AActor* Actor, const FVector& Seat)
{
	ASkeletalMeshActor* Model = Cast<ASkeletalMeshActor>(Actor);
	if (!Model)
	{
		return;
	}
	USkeletalMeshComponent* Body = Model->GetSkeletalMeshComponent();
	Body->TickAnimation(0.f, false);
	Body->RefreshBoneTransforms();
	for (int32 b = 0; b < Body->GetNumBones(); ++b)
	{
		const FName Bone = Body->GetBoneName(b);
		if (Bone.ToString().EndsWith(TEXT("Hips")))
		{
			Model->AddActorWorldOffset(Seat + FVector(0.f, 0.f, 9.f) - Body->GetBoneLocation(Bone));
			return;
		}
	}
}

// Spawnt einen lebendigen Spaziergänger / Touristen / Einkäufer mit echter Walk- & Idle-Animation für belebte Straßen & Dorfplatz!
bool ASTBGameMode::SpawnStrollingVillager(const TCHAR* Token, const FVector& StartPos, const FVector& EndPos, float WantedHeight, float WalkSpeed, FSTBExtraWalker& OutWalker)
{
	EnsureAssetCaches(this, LookAssets);
	const FString Needle = NormalizeAssetKey(Token);
	const FSTBLook* Found = nullptr;
	for (const FSTBLook& Look : CachedLooks)
	{
		if (Look.Meshes.Num() > 0 && NormalizeAssetKey(Look.Folder).Contains(Needle))
		{
			Found = &Look;
			break;
		}
	}
	if (!Found || Found->Meshes.Num() == 0)
	{
		return false;
	}
	USkeletalMesh* Mesh = Found->Meshes[0];
	const FBoxSphereBounds Bounds = Mesh->GetBounds();
	const float Low = static_cast<float>(Bounds.Origin.Z - Bounds.BoxExtent.Z);
	const float High = static_cast<float>(Bounds.Origin.Z + Bounds.BoxExtent.Z);
	if (High - Low < 0.01f)
	{
		return false;
	}
	const float Scale = WantedHeight / (High - Low);
	const float T = FMath::FRand();
	const FVector InitPos = FMath::Lerp(StartPos, EndPos, T);
	const bool bInitToEnd = FMath::RandBool();
	const FVector InitDir = (bInitToEnd ? (EndPos - StartPos) : (StartPos - EndPos));
	const float InitYaw = static_cast<float>(InitDir.Rotation().Yaw);
	ASkeletalMeshActor* Actor = GetWorld()->SpawnActor<ASkeletalMeshActor>(
		FVector(InitPos.X, InitPos.Y, 3.f - Low * Scale),
		FRotator(0.f, InitYaw - 90.f, 0.f));
	if (!Actor)
	{
		return false;
	}
	USkeletalMeshComponent* Body = Actor->GetSkeletalMeshComponent();
	Body->SetMobility(EComponentMobility::Movable);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetSkeletalMeshAsset(Mesh);
	DressUp(Body, Token);
	Actor->SetActorScale3D(FVector(Scale));
	if (Found->Walk)
	{
		Body->PlayAnimation(Found->Walk, true);
		OutWalker.bWalking = true;
	}
	else if (Found->Idle)
	{
		Body->PlayAnimation(Found->Idle, true);
		OutWalker.bWalking = false;
	}
	OutWalker.Actor = Actor;
	OutWalker.IdleAnim = Found->Idle;
	OutWalker.WalkAnim = Found->Walk;
	OutWalker.Start = FVector(StartPos.X, StartPos.Y, 3.f - Low * Scale);
	OutWalker.End = FVector(EndPos.X, EndPos.Y, 3.f - Low * Scale);
	OutWalker.Pos = FVector(InitPos.X, InitPos.Y, 3.f - Low * Scale);
	OutWalker.Yaw = InitYaw;
	OutWalker.Wait = FMath::FRandRange(0.f, 3.f);
	OutWalker.Speed = WalkSpeed;
	OutWalker.bToEnd = bInitToEnd;
	return true;
}
