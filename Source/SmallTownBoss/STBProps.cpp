#include "STBProps.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

int32 FSTBShape::Vert(const FVector& P, const FVector& N)
{
	Verts.Add(P);
	return Normals.Add(N.GetSafeNormal());
}

void FSTBShape::Tri(int32 A, int32 B, int32 C)
{
	// Vorderseite immer dorthin, wohin die Normale zeigt
	const FVector Face = FVector::CrossProduct(Verts[C] - Verts[A], Verts[B] - Verts[A]);
	if (FVector::DotProduct(Face, Normals[A] + Normals[B] + Normals[C]) < 0.f)
	{
		Swap(B, C);
	}
	Tris.Add(A);
	Tris.Add(B);
	Tris.Add(C);
}

void FSTBShape::Lathe(const FVector& At, const TArray<FVector2D>& Profile, int32 Segments, const FVector& Scale, const FRotator& Rot)
{
	const FQuat Q = Rot.Quaternion();
	auto SegmentNormal = [&Profile](int32 i)
	{
		const FVector2D D = Profile[i + 1] - Profile[i];
		return FVector2D(D.Y, -D.X).GetSafeNormal();
	};
	for (int32 i = 0; i + 1 < Profile.Num(); ++i)
	{
		const FVector2D Own = SegmentNormal(i);
		FVector2D N0 = Own;
		FVector2D N1 = Own;
		// weiche Übergänge, harte Kanten bleiben hart
		if (i > 0 && FVector2D::DotProduct(Own, SegmentNormal(i - 1)) > 0.6f)
		{
			N0 = (Own + SegmentNormal(i - 1)).GetSafeNormal();
		}
		if (i + 2 < Profile.Num() && FVector2D::DotProduct(Own, SegmentNormal(i + 1)) > 0.6f)
		{
			N1 = (Own + SegmentNormal(i + 1)).GetSafeNormal();
		}
		const int32 First = Verts.Num();
		for (int32 s = 0; s <= Segments; ++s)
		{
			const float A = s * 2.f * PI / Segments;
			const FVector Dir(FMath::Cos(A), FMath::Sin(A), 0.f);
			const FVector2D P[2] = { Profile[i], Profile[i + 1] };
			const FVector2D N[2] = { N0, N1 };
			for (int32 k = 0; k < 2; ++k)
			{
				const FVector Point = (Dir * P[k].X + FVector(0.f, 0.f, P[k].Y)) * Scale;
				const FVector Normal = (Dir * N[k].X + FVector(0.f, 0.f, N[k].Y)) / Scale;
				Vert(At + Q.RotateVector(Point), Q.RotateVector(Normal));
			}
		}
		for (int32 s = 0; s < Segments; ++s)
		{
			const int32 V = First + s * 2;
			Tri(V, V + 1, V + 2);
			Tri(V + 1, V + 3, V + 2);
		}
	}
}

void FSTBShape::Tube(const TArray<FVector>& Path, float Radius, int32 Segments)
{
	const int32 First = Verts.Num();
	for (int32 i = 0; i < Path.Num(); ++i)
	{
		const FVector Along = (Path[FMath::Min(i + 1, Path.Num() - 1)] - Path[FMath::Max(i - 1, 0)]).GetSafeNormal();
		FVector Side, Up;
		Along.FindBestAxisVectors(Side, Up);
		for (int32 s = 0; s <= Segments; ++s)
		{
			const float A = s * 2.f * PI / Segments;
			const FVector N = Side * FMath::Cos(A) + Up * FMath::Sin(A);
			Vert(Path[i] + N * Radius, N);
		}
	}
	for (int32 i = 0; i + 1 < Path.Num(); ++i)
	{
		for (int32 s = 0; s < Segments; ++s)
		{
			const int32 V = First + i * (Segments + 1) + s;
			const int32 W = V + Segments + 1;
			Tri(V, W, V + 1);
			Tri(V + 1, W, W + 1);
		}
	}
}

void FSTBShape::RoundBox(const FVector& Center, const FVector& Size, float Bevel, const FRotator& Rot)
{
	const FQuat Q = Rot.Quaternion();
	const FVector Half = Size * 0.5f;
	const float R = FMath::Min(Bevel, Half.GetMin() * 0.95f);
	const FVector Core = Half - FVector(R);
	auto Steps = [R](float H)
	{
		return TArray<float>{ -H, -H + R * 0.3f, -H + R, H - R, H - R * 0.3f, H };
	};
	for (int32 Axis = 0; Axis < 3; ++Axis)
	{
		const int32 U = (Axis + 1) % 3;
		const int32 V = (Axis + 2) % 3;
		const TArray<float> Su = Steps(Half[U]);
		const TArray<float> Sv = Steps(Half[V]);
		for (const float Side : { -1.f, 1.f })
		{
			const int32 First = Verts.Num();
			for (const float B : Sv)
			{
				for (const float A : Su)
				{
					FVector P;
					P[Axis] = Side * Half[Axis];
					P[U] = A;
					P[V] = B;
					const FVector Inner(FMath::Clamp(P.X, -Core.X, Core.X), FMath::Clamp(P.Y, -Core.Y, Core.Y), FMath::Clamp(P.Z, -Core.Z, Core.Z));
					const FVector N = (P - Inner).GetSafeNormal();
					Vert(Center + Q.RotateVector(Inner + N * R), Q.RotateVector(N));
				}
			}
			for (int32 j = 0; j < 5; ++j)
			{
				for (int32 i = 0; i < 5; ++i)
				{
					const int32 A = First + j * 6 + i;
					Tri(A, A + 1, A + 6);
					Tri(A + 1, A + 7, A + 6);
				}
			}
		}
	}
}

void FSTBShape::Blob(const FVector& Center, const FVector& Radii, const FRotator& Rot)
{
	TArray<FVector2D> Profile;
	for (int32 i = 0; i <= 10; ++i)
	{
		const float A = -PI * 0.5f + i * PI / 10.f;
		Profile.Add(FVector2D(FMath::Max(FMath::Cos(A), 0.f), FMath::Sin(A)));
	}
	Lathe(Center, Profile, 16, Radii, Rot);
}

AActor* FSTBShape::Spawn(UWorld* World, const FVector& Origin, UMaterialInterface* Material, bool bShadow) const
{
	AActor* Actor = World && Verts.Num() > 0 ? World->SpawnActor<AActor>() : nullptr;
	if (!Actor)
	{
		return nullptr;
	}
	UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(Actor);
	Actor->SetRootComponent(Mesh);
	Mesh->SetWorldLocation(Origin);
	Mesh->RegisterComponent();
	Mesh->CreateMeshSection_LinearColor(0, Verts, Tris, Normals, TArray<FVector2D>(), TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false);
	Mesh->SetMaterial(0, Material);
	Mesh->SetCastShadow(bShadow);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	return Actor;
}
