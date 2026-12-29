// Echte Figurenmodelle: wer Ordner unter Content/Figuren anlegt, sieht sie statt der Klötze.
#include "STBGameMode.h"
#include "STBLines.h"
#include "STBShapes.h"
#include "Animation/AnimSequence.h"
#include "Animation/SkeletalMeshActor.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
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
		UAnimSequence* Gestures[5] = {};
	};

	// Gesten erkennt man am Namen, z. B. Sepp_Nod
	const TCHAR* const GestureNames[5] = { TEXT("Nod"), TEXT("Shake"), TEXT("Happy"), TEXT("Rest"), TEXT("Dismiss") };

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

	// Eigene Rolle zuerst (Bauer, Polizist ...), sonst reihum Mann... oder Frau...
	const FSTBLook* PickLook(const TArray<FSTBLook>& Looks, int32 Figure)
	{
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

	TArray<FSTBLook> CachedLooks;
	TWeakObjectPtr<ASTBGameMode> ScannedFor;
}

// Stellt das Modell einer Figur auf. Falsch, wenn es keines gibt: dann kommen die Klötze.
bool ASTBGameMode::SpawnModel(FSTBPuppet& Puppet, const FVector& Base, float Yaw, int32 Figure)
{
	// Pro Spielstart neu suchen; LookAssets hält die gefundenen Modelle im Speicher
	if (ScannedFor.Get() != this)
	{
		ScannedFor = this;
		CachedLooks.Reset();
		FindLooks(CachedLooks);
		LookAssets.Reset();
		for (const FSTBLook& Found : CachedLooks)
		{
			for (USkeletalMesh* Mesh : Found.Meshes)
			{
				LookAssets.Add(Mesh);
			}
			LookAssets.Add(Found.Idle);
			LookAssets.Add(Found.Walk);
			LookAssets.Add(Found.Wave);
			LookAssets.Add(Found.Angry);
			for (int32 g = 0; g < 5; ++g)
			{
				LookAssets.Add(Found.Gestures[g]);
			}
		}
	}
	const FSTBLook* Look = PickLook(CachedLooks, Figure);
	if (!Look)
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
		if (Look->Idle)
		{
			Body->PlayAnimation(Look->Idle, true);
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
	if (ScannedFor.Get() != this)
	{
		ScannedFor = this;
		CachedLooks.Reset();
		FindLooks(CachedLooks);
		LookAssets.Reset();
		for (const FSTBLook& Found : CachedLooks)
		{
			for (USkeletalMesh* Mesh : Found.Meshes)
			{
				LookAssets.Add(Mesh);
			}
			LookAssets.Add(Found.Idle);
			LookAssets.Add(Found.Walk);
			LookAssets.Add(Found.Wave);
			LookAssets.Add(Found.Angry);
			for (int32 g = 0; g < 5; ++g)
			{
				LookAssets.Add(Found.Gestures[g]);
			}
		}
	}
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
		if (Look->Idle)
		{
			Body->PlayAnimation(Look->Idle, true);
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
	}
	Puppet.Base = Base;
	Puppet.Yaw = Yaw;
	Puppet.Motion = Motion;
}
