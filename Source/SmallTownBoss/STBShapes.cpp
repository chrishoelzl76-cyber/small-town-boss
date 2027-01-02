#include "STBShapes.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	TWeakObjectPtr<UStaticMesh> CachedCubeMesh;
	TWeakObjectPtr<UStaticMesh> CachedCylinderMesh;
	TWeakObjectPtr<UStaticMesh> CachedSphereMesh;
	TWeakObjectPtr<UStaticMesh> CachedConeMesh;
	TWeakObjectPtr<UMaterialInterface> CachedBaseMat;
	TMap<uint32, TWeakObjectPtr<UMaterialInstanceDynamic>> CachedColorMats;
	TMap<FString, TWeakObjectPtr<UMaterialInterface>> CachedNamedMats;

	// Oberflächen für alle einfarbigen Bauteile (Material-Instanzen von M_STBFarbe)
	enum ESurface { SurfPutz, SurfHolz, SurfStein, SurfMauer, SurfStoff, SurfCount };
	const TCHAR* const SurfacePaths[SurfCount] = {
		TEXT("/Game/Umgebung/MI_STBFarbe_Putz.MI_STBFarbe_Putz"),
		TEXT("/Game/Umgebung/MI_STBFarbe_Holz.MI_STBFarbe_Holz"),
		TEXT("/Game/Umgebung/MI_STBFarbe_Stein.MI_STBFarbe_Stein"),
		TEXT("/Game/Umgebung/MI_STBFarbe_Mauer.MI_STBFarbe_Mauer"),
		TEXT("/Game/Umgebung/MI_STBFarbe_Stoff.MI_STBFarbe_Stoff")
	};
	TWeakObjectPtr<UMaterialInterface> CachedSurfaces[SurfCount];
	TMap<uint64, TWeakObjectPtr<UMaterialInstanceDynamic>> CachedSurfaceMats;

	// Die Oberfläche ergibt sich aus Form, Größe und Farbe
	ESurface PickSurface(const UStaticMeshComponent* Mesh, const FLinearColor& C)
	{
		const UStaticMesh* Shape = Mesh->GetStaticMesh();
		const FVector Size = Mesh->GetComponentScale().GetAbs() * 100.f;
		const float Hi = FMath::Max3(C.R, C.G, C.B);
		const float Lo = FMath::Min3(C.R, C.G, C.B);
		if (Shape && Shape->GetFName() == FName(TEXT("Cone")))
		{
			return SurfStoff; // Sonnenschirme
		}
		const bool bBrown = C.R > C.G && C.G >= C.B && C.R < 0.75f && (C.R - C.B) > 0.45f * C.R && C.G < 0.8f * C.R && C.G > 0.3f * C.R; // knalliges Rot ist kein Holz
		if (bBrown)
		{
			return SurfHolz;
		}
		const bool bGrey = (Hi - Lo) < 0.28f * Hi;
		if (bGrey && Hi >= 0.2f && Hi <= 0.74f)
		{
			return (Size.Z >= 100.f && (Size.X > 400.f || Size.Y > 400.f) && FMath::Min(Size.X, Size.Y) < 90.f) ? SurfMauer : SurfStein;
		}
		if (Size.Z >= 7.f && Size.Z <= 20.f && Size.X >= 30.f && Size.Y >= 30.f && Size.X <= 300.f && Size.Y <= 300.f && Hi > 0.05f)
		{
			return SurfStoff; // Matratzen, Handtücher, Decken
		}
		return SurfPutz;
	}

	UMaterialInstanceDynamic* SurfaceMaterial(ESurface Surface, const FLinearColor& Color, float Glow);

	uint32 ColorKey(const FLinearColor& C)
	{
		const uint32 R = static_cast<uint32>(FMath::Clamp(FMath::RoundToInt(C.R * 255.f), 0, 255));
		const uint32 G = static_cast<uint32>(FMath::Clamp(FMath::RoundToInt(C.G * 255.f), 0, 255));
		const uint32 B = static_cast<uint32>(FMath::Clamp(FMath::RoundToInt(C.B * 255.f), 0, 255));
		const uint32 A = static_cast<uint32>(FMath::Clamp(FMath::RoundToInt(C.A * 255.f), 0, 255));
		return (R << 24) | (G << 16) | (B << 8) | A;
	}

	UMaterialInstanceDynamic* SurfaceMaterial(ESurface Surface, const FLinearColor& Color, float Glow)
	{
		if (!CachedSurfaces[Surface].IsValid())
		{
			CachedSurfaces[Surface] = LoadObject<UMaterialInterface>(nullptr, SurfacePaths[Surface]);
		}
		if (!CachedSurfaces[Surface].IsValid())
		{
			return nullptr;
		}
		const uint64 Key = (static_cast<uint64>(ColorKey(Color)) << 16) | (static_cast<uint64>(Surface) << 8) | static_cast<uint64>(FMath::Clamp(FMath::RoundToInt(Glow * 20.f), 0, 255));
		if (const TWeakObjectPtr<UMaterialInstanceDynamic>* Found = CachedSurfaceMats.Find(Key))
		{
			if (Found->IsValid())
			{
				return Found->Get();
			}
		}
		UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(CachedSurfaces[Surface].Get(), GetTransientPackage());
		if (Material)
		{
			Material->SetVectorParameterValue(TEXT("Color"), Color);
			Material->SetScalarParameterValue(TEXT("Glow"), Glow);
			CachedSurfaceMats.Add(Key, Material);
		}
		return Material;
	}

	AActor* SpawnPrimitive(UWorld* World, TWeakObjectPtr<UStaticMesh>& Cache, const TCHAR* AssetPath,
		const FVector& Center, const FVector& Size, const FRotator& Rot, const FLinearColor& Color, bool bSolid)
	{
		AStaticMeshActor* Actor = World->SpawnActor<AStaticMeshActor>(Center, Rot);
		if (!Actor)
		{
			return nullptr;
		}
		UStaticMeshComponent* Mesh = Actor->GetStaticMeshComponent();
		Mesh->SetMobility(EComponentMobility::Movable);
		if (!Cache.IsValid())
		{
			Cache = LoadObject<UStaticMesh>(nullptr, AssetPath);
		}
		Mesh->SetStaticMesh(Cache.Get());
		Actor->SetActorScale3D(Size / 100.f);
		if (!bSolid)
		{
			Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		STBShapes::Paint(Mesh, Color);
		return Actor;
	}
}

void STBShapes::PaintGlow(UStaticMeshComponent* Mesh, const FLinearColor& Color, float Glow)
{
	if (!Mesh)
	{
		return;
	}
	if (UMaterialInstanceDynamic* Material = SurfaceMaterial(SurfPutz, Color, Glow))
	{
		Mesh->SetMaterial(0, Material);
		return;
	}
	Paint(Mesh, Color);
}

void STBShapes::PaintCloth(AActor* Actor, const FLinearColor& Color)
{
	if (AStaticMeshActor* SMA = Cast<AStaticMeshActor>(Actor))
	{
		if (UMaterialInstanceDynamic* Material = SurfaceMaterial(SurfStoff, Color, 0.f))
		{
			SMA->GetStaticMeshComponent()->SetMaterial(0, Material);
		}
	}
}

FTransform STBShapes::LyingTransform(const USkeletalMesh* Mesh, float WantedHeight, const FVector& PadTop, const FVector& HeadDir)
{
	if (!Mesh)
	{
		return FTransform(PadTop);
	}
	const FBoxSphereBounds Bounds = Mesh->GetBounds();
	const float Low = static_cast<float>(Bounds.Origin.Z - Bounds.BoxExtent.Z);
	const float High = static_cast<float>(Bounds.Origin.Z + Bounds.BoxExtent.Z);
	const float Back = static_cast<float>(Bounds.Origin.Y - Bounds.BoxExtent.Y); // importierte Figuren schauen nach +Y
	const float Scale = (High - Low > 0.01f) ? WantedHeight / (High - Low) : 1.f;
	const FVector Head = FVector(HeadDir.X, HeadDir.Y, 0.f).GetSafeNormal();
	// Körperachse (Z der Figur) liegt waagrecht zum Kopfende, Gesicht (Y der Figur) schaut nach oben
	const FRotator Rot = FRotationMatrix::MakeFromZY(Head, FVector::UpVector).Rotator();
	const FVector At = PadTop - Head * ((Low + High) * 0.5f * Scale) + FVector(0.f, 0.f, -Back * Scale);
	return FTransform(Rot, At, FVector(Scale));
}

void STBShapes::Paint(UStaticMeshComponent* Mesh, const FLinearColor& Color)
{
	if (!Mesh)
	{
		return;
	}
	if (UMaterialInstanceDynamic* Surface = SurfaceMaterial(PickSurface(Mesh, Color), Color, 0.f))
	{
		Mesh->SetMaterial(0, Surface);
		return;
	}
	if (!CachedBaseMat.IsValid())
	{
		CachedBaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	}
	if (!CachedBaseMat.IsValid())
	{
		return;
	}
	const uint32 Key = ColorKey(Color);
	if (const TWeakObjectPtr<UMaterialInstanceDynamic>* Found = CachedColorMats.Find(Key))
	{
		if (Found->IsValid())
		{
			Mesh->SetMaterial(0, Found->Get());
			return;
		}
	}
	UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(CachedBaseMat.Get(), GetTransientPackage());
	if (Material)
	{
		Material->SetVectorParameterValue(TEXT("Color"), Color);
		CachedColorMats.Add(Key, Material);
		Mesh->SetMaterial(0, Material);
	}
}

bool STBShapes::ApplyMaterial(AActor* Actor, const TCHAR* MatPath)
{
	AStaticMeshActor* SMA = Cast<AStaticMeshActor>(Actor);
	if (!SMA || !MatPath)
	{
		return false;
	}
	UStaticMeshComponent* Comp = SMA->GetStaticMeshComponent();
	if (!Comp)
	{
		return false;
	}
	const FString Key(MatPath);
	UMaterialInterface* Mat = nullptr;
	if (const TWeakObjectPtr<UMaterialInterface>* Found = CachedNamedMats.Find(Key))
	{
		Mat = Found->Get();
	}
	if (!Mat)
	{
		Mat = LoadObject<UMaterialInterface>(nullptr, MatPath);
		if (Mat)
		{
			CachedNamedMats.Add(Key, Mat);
		}
	}
	if (Mat)
	{
		Comp->SetMaterial(0, Mat);
		return true;
	}
	return false;
}

bool STBShapes::ApplyMaterialColor(AActor* Actor, const TCHAR* MatPath, const FLinearColor& Color)
{
	AStaticMeshActor* SMA = Cast<AStaticMeshActor>(Actor);
	if (!SMA || !MatPath)
	{
		return false;
	}
	UStaticMeshComponent* Comp = SMA->GetStaticMeshComponent();
	if (!Comp)
	{
		return false;
	}
	const FString Key(MatPath);
	UMaterialInterface* Mat = nullptr;
	if (const TWeakObjectPtr<UMaterialInterface>* Found = CachedNamedMats.Find(Key))
	{
		Mat = Found->Get();
	}
	if (!Mat)
	{
		Mat = LoadObject<UMaterialInterface>(nullptr, MatPath);
		if (Mat)
		{
			CachedNamedMats.Add(Key, Mat);
		}
	}
	if (!Mat)
	{
		return false;
	}
	if (UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Mat, GetTransientPackage()))
	{
		Mid->SetVectorParameterValue(TEXT("Color"), Color);
		Comp->SetMaterial(0, Mid);
		return true;
	}
	return false;
}

AActor* STBShapes::Box(UWorld* World, const FVector& Center, const FVector& Size, const FLinearColor& Color, bool bSolid)
{
	return SpawnPrimitive(World, CachedCubeMesh, TEXT("/Engine/BasicShapes/Cube.Cube"), Center, Size, FRotator::ZeroRotator, Color, bSolid);
}

AActor* STBShapes::BoxRot(UWorld* World, const FVector& Center, const FVector& Size, const FRotator& Rot, const FLinearColor& Color, bool bSolid)
{
	return SpawnPrimitive(World, CachedCubeMesh, TEXT("/Engine/BasicShapes/Cube.Cube"), Center, Size, Rot, Color, bSolid);
}

AActor* STBShapes::Cylinder(UWorld* World, const FVector& Center, const FVector& Size, const FLinearColor& Color, bool bSolid, const FRotator& Rot)
{
	return SpawnPrimitive(World, CachedCylinderMesh, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), Center, Size, Rot, Color, bSolid);
}

AActor* STBShapes::Sphere(UWorld* World, const FVector& Center, const FVector& Size, const FLinearColor& Color, bool bSolid)
{
	return SpawnPrimitive(World, CachedSphereMesh, TEXT("/Engine/BasicShapes/Sphere.Sphere"), Center, Size, FRotator::ZeroRotator, Color, bSolid);
}

AActor* STBShapes::Cone(UWorld* World, const FVector& Center, const FVector& Size, const FLinearColor& Color, bool bSolid, const FRotator& Rot)
{
	return SpawnPrimitive(World, CachedConeMesh, TEXT("/Engine/BasicShapes/Cone.Cone"), Center, Size, Rot, Color, bSolid);
}

const TArray<FVector>& STBShapes::GetMountainRoadPoints()
{
	static TArray<FVector> Points;
	if (Points.Num() == 0)
	{
		// Imposante, breite Alpen-Serpentine im Nordosten (Anschluss an Oststraße X=32000 bei Y=17800 bis 48m hohen Gipfel Z=4800!)
		// 4 große, weit geschwungene Kehren (Radius >= 1650 cm, perfekt für den Bus!)
		const TArray<FVector> Ctrl = {
			FVector(31700.f, 17800.f,    0.f),
			FVector(32600.f, 17800.f,    0.f),
			FVector(35600.f, 17900.f,  260.f),
			FVector(39000.f, 18500.f,  580.f),
			FVector(40800.f, 20400.f,  900.f), // Kehre 1 (Südost)
			FVector(39000.f, 22400.f, 1240.f),
			FVector(35800.f, 23000.f, 1580.f),
			FVector(34200.f, 24800.f, 1920.f), // Kehre 2 (Mitte)
			FVector(35800.f, 26800.f, 2280.f),
			FVector(39400.f, 27600.f, 2660.f),
			FVector(41200.f, 29600.f, 3040.f), // Kehre 3 (Hoch-Alpen)
			FVector(39400.f, 31600.f, 3420.f),
			FVector(36200.f, 32200.f, 3780.f),
			FVector(34600.f, 34000.f, 4120.f), // Kehre 4 (Gipfel-Anstieg)
			FVector(36400.f, 36000.f, 4460.f),
			FVector(38600.f, 37400.f, 4720.f),
			FVector(38200.f, 39200.f, 4800.f), // Hoher Gipfel-Aussichtsplatz (48 m über dem Tal!)
		};

		auto Catmull = [](const FVector& P0, const FVector& P1, const FVector& P2, const FVector& P3, float T) -> FVector
		{
			const float T2 = T * T;
			const float T3 = T2 * T;
			return 0.5f * ((2.f * P1) + (-P0 + P2) * T
				+ (2.f * P0 - 5.f * P1 + 4.f * P2 - P3) * T2
				+ (-P0 + 3.f * P1 - 3.f * P2 + P3) * T3);
		};

		const int32 SubSteps = 10;
		for (int32 i = 0; i < Ctrl.Num() - 1; ++i)
		{
			const FVector& P0 = Ctrl[FMath::Max(0, i - 1)];
			const FVector& P1 = Ctrl[i];
			const FVector& P2 = Ctrl[i + 1];
			const FVector& P3 = Ctrl[FMath::Min(Ctrl.Num() - 1, i + 2)];
			for (int32 s = 0; s < SubSteps; ++s)
			{
				const float T = static_cast<float>(s) / static_cast<float>(SubSteps);
				FVector Pt = Catmull(P0, P1, P2, P3, T);
				Pt.Z = FMath::Max(0.0, Pt.Z);
				Points.Add(Pt);
			}
		}
		Points.Add(Ctrl.Last());
	}
	return Points;
}

FVector STBShapes::GetMountainSummit()
{
	return FVector(38200.f, 39200.f, 4800.f);
}

float STBShapes::GetMountainSummitRadius()
{
	return 2150.f;
}

bool STBShapes::SampleRoadElevation(const FVector2D& Pos, float& OutZ, float ExtraHalfWidth)
{
	OutZ = 0.f;
	if (Pos.X < 31200.f || Pos.Y < 16400.f)
	{
		return false;
	}

	// 1. Flache Gipfel-Wendeschleife auf Z = 2400 cm
	const FVector Summit = GetMountainSummit();
	const float SummitDist = FVector2D::Distance(Pos, FVector2D(static_cast<float>(Summit.X), static_cast<float>(Summit.Y)));
	if (SummitDist <= GetMountainSummitRadius() + ExtraHalfWidth)
	{
		OutZ = static_cast<float>(Summit.Z);
		return true;
	}

	// 2. Nächsten Punkt auf der 3D-Serpentinen-Mittellinie finden (Straße ist 1240 cm breit -> Halbbreite 660 cm)
	const TArray<FVector>& Pts = GetMountainRoadPoints();
	const float MaxDistSq = FMath::Square(660.f + ExtraHalfWidth);
	float BestDistSq = MaxDistSq;
	float BestZ = 0.f;
	bool bFound = false;

	for (int32 i = 0; i < Pts.Num() - 1; ++i)
	{
		const FVector2D A(static_cast<float>(Pts[i].X), static_cast<float>(Pts[i].Y));
		const FVector2D B(static_cast<float>(Pts[i + 1].X), static_cast<float>(Pts[i + 1].Y));
		const FVector2D AB = B - A;
		const float LenSq = AB.SizeSquared();
		const float Alpha = LenSq > 1.f ? FMath::Clamp(FVector2D::DotProduct(Pos - A, AB) / LenSq, 0.f, 1.f) : 0.f;
		const FVector2D Closest = A + AB * Alpha;
		const float DistSq = (Pos - Closest).SizeSquared();
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			BestZ = static_cast<float>(FMath::Lerp(Pts[i].Z, Pts[i + 1].Z, static_cast<double>(Alpha)));
			bFound = true;
		}
	}

	if (bFound)
	{
		OutZ = BestZ;
	}
	return bFound;
}

void STBShapes::RollWheels(UStaticMeshComponent* Mesh, FVector& Last, float& Way)
{
	if (!Mesh)
	{
		return;
	}
	const FVector Now = Mesh->GetComponentLocation();
	const FVector Delta(Now.X - Last.X, Now.Y - Last.Y, 0.f);
	Last = Now;
	if (Delta.SizeSquared() > FMath::Square(400.f))
	{
		return; // versetzt, nicht gefahren
	}
	// die Modelle schauen mit der Front nach -X
	const float Ahead = -static_cast<float>(FVector::DotProduct(Delta, Mesh->GetForwardVector()));
	Way = FMath::Fmod(Way + Ahead, 100000.f);
	Mesh->SetCustomPrimitiveDataFloat(0, Way);

	// Vorderräder schlagen in die Kurve ein: Winkel aus Drehung je gefahrenem Stück (Radstand rund 3 m)
	static TMap<TWeakObjectPtr<UStaticMeshComponent>, FVector2f> Turning; // x = Blickrichtung, y = Lenkwinkel
	const float Yaw = static_cast<float>(Mesh->GetComponentRotation().Yaw);
	FVector2f& State = Turning.FindOrAdd(Mesh, FVector2f(Yaw, 0.f));
	if (FMath::Abs(Ahead) > 0.5f)
	{
		const float Turned = FMath::DegreesToRadians(FMath::FindDeltaAngleDegrees(State.X, Yaw));
		const float Wanted = FMath::Clamp(FMath::Atan(300.f * Turned / Ahead), -0.55f, 0.55f);
		State.Y = FMath::Lerp(State.Y, Wanted, FMath::Min(1.f, FMath::Abs(Ahead) / 40.f));
		State.X = Yaw;
		Mesh->SetCustomPrimitiveDataFloat(1, State.Y);
	}
}