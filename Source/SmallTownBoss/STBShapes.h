#pragma once
#include "CoreMinimal.h"

class UStaticMeshComponent;

// Platzhalter-Formen aus der Engine, bis echte Modelle da sind.
namespace STBShapes
{
	void Paint(UStaticMeshComponent* Mesh, const FLinearColor& Color);
	AActor* Box(UWorld* World, const FVector& Center, const FVector& Size, const FLinearColor& Color, bool bSolid = true);
}
