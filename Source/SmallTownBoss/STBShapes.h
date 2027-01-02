#pragma once
#include "CoreMinimal.h"

class UStaticMeshComponent;
class USkeletalMesh;

// 3D-Grundformen aus der Engine (Quader, gedrehte Quader, Zylinder, Kugeln, Kegel) + Bergstraßen-Höhenprofil.
namespace STBShapes
{
	// Malt ein Bauteil mit Farbe UND passender Oberfläche (Holz, Stein, Mauer, Putz oder Stoff)
	void Paint(UStaticMeshComponent* Mesh, const FLinearColor& Color);
	// Wie Paint, aber selbst leuchtend (Laternen am Abend)
	void PaintGlow(UStaticMeshComponent* Mesh, const FLinearColor& Color, float Glow);
	// Stoff ausdrücklich verlangen (Sofas, Teppiche)
	void PaintCloth(AActor* Actor, const FLinearColor& Color);
	bool ApplyMaterial(AActor* Actor, const TCHAR* MatPath);
	bool ApplyMaterialColor(AActor* Actor, const TCHAR* MatPath, const FLinearColor& Color);
	AActor* Box(UWorld* World, const FVector& Center, const FVector& Size, const FLinearColor& Color, bool bSolid = true);
	AActor* BoxRot(UWorld* World, const FVector& Center, const FVector& Size, const FRotator& Rot, const FLinearColor& Color, bool bSolid = true);
	AActor* Cylinder(UWorld* World, const FVector& Center, const FVector& Size, const FLinearColor& Color, bool bSolid = true, const FRotator& Rot = FRotator::ZeroRotator);
	AActor* Sphere(UWorld* World, const FVector& Center, const FVector& Size, const FLinearColor& Color, bool bSolid = true);
	AActor* Cone(UWorld* World, const FVector& Center, const FVector& Size, const FLinearColor& Color, bool bSolid = true, const FRotator& Rot = FRotator::ZeroRotator);

	// Lage einer Figur, die flach auf dem Rücken liegt. PadTop = Mitte der Liegefläche (Oberkante), HeadDir = Richtung zum Kopfende.
	FTransform LyingTransform(const USkeletalMesh* Mesh, float WantedHeight, const FVector& PadTop, const FVector& HeadDir);

	// Befahrbare Alpen-Serpentine & Gipfel-Wendeschleife (für Straßenbau, Bus- & Fußgänger-Höhenführung)
	const TArray<FVector>& GetMountainRoadPoints();
	FVector GetMountainSummit();
	float GetMountainSummitRadius();
	// Räder drehen: den gefahrenen Weg an das Fahrzeugmaterial weitergeben
	void RollWheels(class UStaticMeshComponent* Mesh, FVector& Last, float& Way);
	bool SampleRoadElevation(const FVector2D& Pos, float& OutZ, float ExtraHalfWidth = 0.f);
}
