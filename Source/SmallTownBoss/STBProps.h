#pragma once

#include "CoreMinimal.h"

class UMaterialInterface;

// Runde, weiche Formen für Deko (Krüge, Teller, Brot, Fässer, Möbel), direkt im Spiel erzeugt.
// Alles mit derselben Oberfläche wird in EINER Form gesammelt und einmal aufgestellt (schnell).
struct FSTBShape
{
	TArray<FVector> Verts;
	TArray<FVector> Normals;
	TArray<int32> Tris;

	// Drehkörper: Profil aus (Radius, Höhe), von unten nach oben
	void Lathe(const FVector& At, const TArray<FVector2D>& Profile, int32 Segments = 20, const FVector& Scale = FVector::OneVector, const FRotator& Rot = FRotator::ZeroRotator);
	// Rundes Rohr entlang eines Wegs (Henkel, Brezn, Reifen)
	void Tube(const TArray<FVector>& Path, float Radius, int32 Segments = 8);
	// Kiste mit abgerundeten Kanten
	void RoundBox(const FVector& Center, const FVector& Size, float Bevel, const FRotator& Rot = FRotator::ZeroRotator);
	// Ei-/Kugelform
	void Blob(const FVector& Center, const FVector& Radii, const FRotator& Rot = FRotator::ZeroRotator);

	class AActor* Spawn(class UWorld* World, const FVector& Origin, UMaterialInterface* Material, bool bShadow = true) const;

private:
	int32 Vert(const FVector& P, const FVector& N);
	void Tri(int32 A, int32 B, int32 C);
};
