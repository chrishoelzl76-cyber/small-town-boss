#include "STBShapes.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	UStaticMesh* CachedCubeMesh = nullptr;
	UMaterialInterface* CachedBaseMat = nullptr;
	TMap<uint32, TWeakObjectPtr<UMaterialInstanceDynamic>> CachedColorMats;

	uint32 ColorKey(const FLinearColor& C)
	{
		const uint32 R = static_cast<uint32>(FMath::Clamp(FMath::RoundToInt(C.R * 255.f), 0, 255));
		const uint32 G = static_cast<uint32>(FMath::Clamp(FMath::RoundToInt(C.G * 255.f), 0, 255));
		const uint32 B = static_cast<uint32>(FMath::Clamp(FMath::RoundToInt(C.B * 255.f), 0, 255));
		const uint32 A = static_cast<uint32>(FMath::Clamp(FMath::RoundToInt(C.A * 255.f), 0, 255));
		return (R << 24) | (G << 16) | (B << 8) | A;
	}
}

void STBShapes::Paint(UStaticMeshComponent* Mesh, const FLinearColor& Color)
{
	if (!Mesh)
	{
		return;
	}
	if (!CachedBaseMat)
	{
		CachedBaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	}
	if (!CachedBaseMat)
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
	UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(CachedBaseMat, GetTransientPackage());
	if (Material)
	{
		Material->SetVectorParameterValue(TEXT("Color"), Color);
		CachedColorMats.Add(Key, Material);
		Mesh->SetMaterial(0, Material);
	}
}

AActor* STBShapes::Box(UWorld* World, const FVector& Center, const FVector& Size, const FLinearColor& Color, bool bSolid)
{
	AStaticMeshActor* Actor = World->SpawnActor<AStaticMeshActor>(Center, FRotator::ZeroRotator);
	UStaticMeshComponent* Mesh = Actor->GetStaticMeshComponent();
	Mesh->SetMobility(EComponentMobility::Movable);
	if (!CachedCubeMesh)
	{
		CachedCubeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	}
	Mesh->SetStaticMesh(CachedCubeMesh);
	Actor->SetActorScale3D(Size / 100.f);
	if (!bSolid)
	{
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	Paint(Mesh, Color);
	return Actor;
}
