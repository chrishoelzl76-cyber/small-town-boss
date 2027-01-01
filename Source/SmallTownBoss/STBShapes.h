#pragma once
#include "CoreMinimal.h"

class UStaticMeshComponent;

// 3D-Grundformen aus der Engine (Quader, gedrehte Quader, Zylinder, Kugeln, Kegel) + Bergstraßen-Höhenprofil.
namespace STBShapes
{
	void Paint(UStaticMeshComponent* Mesh, const FLinearColor& Color);
	bool ApplyMaterial(AActor* Actor, const TCHAR* MatPath);
	bool ApplyMaterialColor(AActor* Actor, const TCHAR* MatPath, const FLinearColor& Color);
	AActor* Box(UWorld* World, const FVector& Center, const FVector& Size, const FLinearColor& Color, bool bSolid = true);
	AActor* BoxRot(UWorld* World, const FVector& Center, const FVector& Size, const FRotator& Rot, const FLinearColor& Color, bool bSolid = true);
	AActor* Cylinder(UWorld* World, const FVector& Center, const FVector& Size, const FLinearColor& Color, bool bSolid = true, const FRotator& Rot = FRotator::ZeroRotator);
	AActor* Sphere(UWorld* World, const FVector& Center, const FVector& Size, const FLinearColor& Color, bool bSolid = true);
	AActor* Cone(UWorld* World, const FVector& Center, const FVector& Size, const FLinearColor& Color, bool bSolid = true, const FRotator& Rot = FRotator::ZeroRotator);

	// Befahrbare Alpen-Serpentine & Gipfel-Wendeschleife (für Straßenbau, Bus- & Fußgänger-Höhenführung)
	const TArray<FVector>& GetMountainRoadPoints();
	FVector GetMountainSummit();
	float GetMountainSummitRadius();
	bool SampleRoadElevation(const FVector2D& Pos, float& OutZ, float ExtraHalfWidth = 0.f);
}
