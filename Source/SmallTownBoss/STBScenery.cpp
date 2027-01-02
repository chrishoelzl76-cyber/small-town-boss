// Landschaft & Stimmung: Alpen-Bergketten, Grasbüschel & Wildblumen, Dampf & Rauch, Ausruhen auf Liege und Bank.
#include "STBGameMode.h"
#include "STBShapes.h"
#include "STBWalker.h"
#include "Animation/SkeletalMeshActor.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MeshDescription.h"
#include "ProceduralMeshComponent.h"
#include "StaticMeshAttributes.h"

// ------------------------------------------------------------------ Alpen-Bergketten
namespace
{
	// Gezackte Grate: "ridged noise" in mehreren Lagen
	float STBRidgeNoise(float X, float Y)
	{
		float Sum = 0.f;
		float Amp = 0.62f;
		float Freq = 1.f;
		for (int32 o = 0; o < 3; ++o)
		{
			const float N = 1.f - FMath::Abs(FMath::PerlinNoise2D(FVector2D(X * Freq + o * 17.3f, Y * Freq - o * 9.1f)));
			Sum += N * N * Amp;
			Amp *= 0.42f;
			Freq *= 2.15f;
		}
		return Sum;
	}

	struct FSTBRange
	{
		float Radius;    // Abstand des Grats von der Dorfmitte
		float HalfWidth; // Breite des Bergfußes
		float Height;    // höchste Gipfel
		float Haze;      // blauer Taldunst (0..1)
		float Snow;      // ab diesem Höhenanteil Schnee
		float Seed;
	};

	// Höchste erlaubte Hanghöhe: dicht unter der Bergstraße, nach außen als felsige Böschung ansteigend
	float STBBelowRoad(float X, float Y)
	{
		const FVector2D P(X, Y);
		const float Rough = STBRidgeNoise(X / 900.f, Y / 900.f) - 0.5f;
		float Limit = UE_BIG_NUMBER;
		auto Apply = [&](float Dist, float RoadZ)
		{
			const float Out = FMath::Max(0.f, Dist);
			Limit = FMath::Min(Limit, RoadZ - 120.f + Out * 1.25f + Rough * 700.f * FMath::Min(1.f, Out / 500.f));
		};
		const TArray<FVector>& Pts = STBShapes::GetMountainRoadPoints();
		for (int32 i = 0; i + 1 < Pts.Num(); ++i)
		{
			const FVector2D A(Pts[i].X, Pts[i].Y);
			const FVector2D AB = FVector2D(Pts[i + 1].X, Pts[i + 1].Y) - A;
			const float Alpha = FMath::Clamp(FVector2D::DotProduct(P - A, AB) / FMath::Max(1.f, float(AB.SizeSquared())), 0.f, 1.f);
			Apply(FVector2D::Distance(P, A + AB * Alpha) - 820.f, FMath::Lerp(float(Pts[i].Z), float(Pts[i + 1].Z), Alpha));
		}
		const FVector Summit = STBShapes::GetMountainSummit();
		Apply(FVector2D::Distance(P, FVector2D(Summit.X, Summit.Y)) - STBShapes::GetMountainSummitRadius() - 500.f, Summit.Z);
		return Limit;
	}

	// Baut aus einem Gitter (Columns x Rows Punkte) eine Fläche mit weichen Normalen.
	// Das Berg-Material rechnet Fels, Wald und Schnee: Farbe R = Dunst, B = Schneegrenze / 2; UV = (Höhe 0..1, Waldgrenze).
	void STBTerrain(UProceduralMeshComponent* Mesh, int32 Section, const TArray<FVector>& Grid, int32 Columns, int32 Rows,
		float Height, float Haze, float Snow, float Treeline)
	{
		TArray<FVector> Normals;
		TArray<FVector2D> UVs;
		TArray<FColor> Colors;
		TArray<FProcMeshTangent> Tangents;
		TArray<int32> Tris;
		Normals.SetNum(Grid.Num());
		UVs.SetNum(Grid.Num());
		Colors.Init(FLinearColor(Haze, 0.f, Snow * 0.5f).ToFColor(false), Grid.Num());
		Tangents.Init(FProcMeshTangent(1.f, 0.f, 0.f), Grid.Num());
		for (int32 a = 0; a < Columns; ++a)
		{
			// Erste und letzte Spalte liegen aufeinander: Nachbarn über die Naht hinweg nehmen
			const int32 Prev = a > 0 ? a - 1 : Columns - 2;
			const int32 Next = a < Columns - 1 ? a + 1 : 1;
			for (int32 c = 0; c < Rows; ++c)
			{
				const int32 i = a * Rows + c;
				const FVector Around = Grid[Next * Rows + c] - Grid[Prev * Rows + c];
				const FVector Across = Grid[a * Rows + FMath::Min(c + 1, Rows - 1)] - Grid[a * Rows + FMath::Max(c - 1, 0)];
				FVector N = FVector::CrossProduct(Around, Across).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
				if (N.Z < 0.f)
				{
					N = -N;
				}
				Normals[i] = N;
				UVs[i] = FVector2D(FMath::Clamp(Grid[i].Z / Height, 0.f, 1.f), Treeline);
			}
		}
		for (int32 a = 0; a + 1 < Columns; ++a)
		{
			for (int32 c = 0; c + 1 < Rows; ++c)
			{
				const int32 P00 = a * Rows + c;
				const int32 P10 = P00 + Rows;
				Tris.Append({ P00, P00 + 1, P10 + 1, P00, P10 + 1, P10 });
			}
		}
		Mesh->CreateMeshSection(Section, Grid, Tris, Normals, UVs, Colors, Tangents, false);
	}
}
void ASTBGameMode::BuildMountains()
{
	UWorld* World = GetWorld();
	UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Umgebung/M_STBBerg.M_STBBerg"));
	AActor* Holder = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (!Holder)
	{
		return;
	}
	UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(Holder);
	Holder->SetRootComponent(Mesh);
	Mesh->SetCastShadow(false);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->RegisterComponent();

	const FVector2D Mid(16000.f, 16000.f);
	// Vorberge (Wald), Felskette, ferne Schneegipfel: Abstand, halbe Breite, Höhe, Dunst, Schnee ab, Zufall
	const FSTBRange Ranges[] = {
		{ 52000.f, 12000.f,  7200.f, 0.10f, 1.60f, 3.7f },
		{ 66000.f, 16000.f, 13500.f, 0.24f, 0.70f, 11.9f },
		{ 84000.f, 19000.f, 20500.f, 0.44f, 0.56f, 23.4f },
	};
	const float Treelines[] = { 0.86f, 0.42f, 0.30f };

	int32 Section = 0;
	for (const FSTBRange& R : Ranges)
	{
		const int32 Around = 900;
		const int32 Across = 44;
		TArray<FVector> Grid;
		Grid.SetNum((Around + 1) * (Across + 1));
		for (int32 a = 0; a <= Around; ++a)
		{
			const float Angle = (a % Around) / float(Around) * 2.f * PI;
			const float CosA = FMath::Cos(Angle);
			const float SinA = FMath::Sin(Angle);
			// Gipfel und Sättel rund um den Horizont (auf dem Kreis abgetastet, damit die Naht schließt)
			const float Peaks = STBRidgeNoise(CosA * 3.6f + R.Seed, SinA * 3.6f - R.Seed);
			const float Teeth = STBRidgeNoise(CosA * 13.f - R.Seed, SinA * 13.f + R.Seed) - 0.5f;
			const float Crest = R.Height * FMath::Clamp(0.18f + 1.05f * (Peaks - 0.25f) + Teeth * 0.22f, 0.26f, 1.f);
			const float Wander = FMath::PerlinNoise2D(FVector2D(CosA * 5.f - R.Seed, SinA * 5.f + R.Seed)) * R.HalfWidth * 0.7f;
			for (int32 c = 0; c <= Across; ++c)
			{
				const float T = c / float(Across) * 2.f - 1.f; // -1 Dorfseite, 0 Grat, +1 hinten
				const float Rad = R.Radius + Wander + T * R.HalfWidth;
				const float X = Mid.X + CosA * Rad;
				const float Y = Mid.Y + SinA * Rad;
				const float Slope = FMath::Pow(FMath::Max(0.f, 1.f - FMath::Abs(T)), 1.15f);
				// Verbogene Grate und Rinnen, damit keine glatten Rampen entstehen
				const float WX = X + FMath::PerlinNoise2D(FVector2D(X / 9000.f, Y / 9000.f + R.Seed)) * 5200.f;
				const float WY = Y + FMath::PerlinNoise2D(FVector2D(X / 9000.f + R.Seed, Y / 9000.f)) * 5200.f;
				const float Crag = STBRidgeNoise(WX / 11000.f + R.Seed, WY / 11000.f) - 0.55f;
				const float Fine = STBRidgeNoise(WX / 3600.f - R.Seed, WY / 3600.f) - 0.55f;
				float Z = Crest * Slope * (1.f + Crag * 0.62f + Fine * 0.24f);
				Z = (c == 0 || c == Across) ? -300.f : FMath::Max(-200.f, Z);
				Grid[a * (Across + 1) + c] = FVector(X, Y, Z);
			}
		}
		STBTerrain(Mesh, Section, Grid, Around + 1, Across + 1, R.Height, R.Haze, R.Snow, Treelines[Section]);
		if (Mat)
		{
			Mesh->SetMaterial(Section, Mat);
		}
		++Section;
	}
}
// Bewaldeter oder felsiger Berghang beim Bergpass (bleibt immer unter der Bergstraße)
void ASTBGameMode::AddMound(const FVector2D& Center, float Radius, float Height, bool bRock)
{
	UWorld* World = GetWorld();
	AActor* Holder = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (!Holder)
	{
		return;
	}
	UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(Holder);
	Holder->SetRootComponent(Mesh);
	Mesh->SetCastShadow(false);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->RegisterComponent();

	const int32 Around = 320;
	const int32 Rings = 90;
	auto Point = [&](int32 a, int32 r) -> FVector
	{
		const float Angle = (a % Around) / float(Around) * 2.f * PI;
		const float T = r / float(Rings); // 0 Gipfel, 1 Fuß
		const float Wobble = 1.f + 0.22f * FMath::PerlinNoise2D(FVector2D(FMath::Cos(Angle) * 2.3f + Center.X / 3100.f, FMath::Sin(Angle) * 2.3f));
		const float X = Center.X + FMath::Cos(Angle) * Radius * T * Wobble;
		const float Y = Center.Y + FMath::Sin(Angle) * Radius * T * Wobble;
		const float Crag = STBRidgeNoise(X / 3800.f, Y / 3800.f) - 0.55f;
		float Z = Height * (1.f - FMath::Pow(T, bRock ? 1.15f : 1.7f)) * (1.f + Crag * (bRock ? 0.65f : 0.3f));
		Z = FMath::Min(Z, STBBelowRoad(X, Y));
		return FVector(X, Y, r == Rings ? -40.f : FMath::Max(-200.f, Z));
	};

	TArray<FVector> Grid;
	Grid.Reserve((Around + 1) * (Rings + 1));
	for (int32 a = 0; a <= Around; ++a)
	{
		for (int32 r = 0; r <= Rings; ++r)
		{
			Grid.Add(Point(a, r));
		}
	}
	STBTerrain(Mesh, 0, Grid, Around + 1, Rings + 1, Height, 0.05f, 1.6f, bRock ? 0.36f : 1.2f);
	if (UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Umgebung/M_STBBerg.M_STBBerg")))
	{
		Mesh->SetMaterial(0, Mat);
	}
}

// ------------------------------------------------------------------ Grasbüschel & Wildblumen
namespace
{
	// Kleines Modell zur Laufzeit: je Abschnitt eine Liste von Dreiecken (Ecke + Höhe 0..1)
	struct FSTBPlantPart
	{
		TArray<FVector3f> Points;
		TArray<float> Height;
		TArray<FVector3f> Normal; // leer = nach oben (weiches Licht wie auf der Wiese)
		UMaterialInterface* Mat = nullptr;
		void Tri(const FVector3f& A, float Ha, const FVector3f& B, float Hb, const FVector3f& C, float Hc)
		{
			// beide Seiten, damit man den Halm von überall sieht
			Points.Append({ A, B, C, A, C, B });
			Height.Append({ Ha, Hb, Hc, Ha, Hc, Hb });
		}
	};

	UStaticMesh* STBMakeMesh(const TArray<FSTBPlantPart>& Parts)
	{
		UStaticMesh* Mesh = NewObject<UStaticMesh>(GetTransientPackage(), NAME_None, RF_Transient);
		FMeshDescription Desc;
		FStaticMeshAttributes Attr(Desc);
		Attr.Register();
		TVertexAttributesRef<FVector3f> Pos = Attr.GetVertexPositions();
		TVertexInstanceAttributesRef<FVector3f> Normals = Attr.GetVertexInstanceNormals();
		TVertexInstanceAttributesRef<FVector3f> Tangents = Attr.GetVertexInstanceTangents();
		TVertexInstanceAttributesRef<float> Signs = Attr.GetVertexInstanceBinormalSigns();
		TVertexInstanceAttributesRef<FVector2f> UVs = Attr.GetVertexInstanceUVs();
		TPolygonGroupAttributesRef<FName> Slots = Attr.GetPolygonGroupMaterialSlotNames();
		int32 Index = 0;
		for (const FSTBPlantPart& Part : Parts)
		{
			const FName Slot(*FString::Printf(TEXT("Teil%d"), Index++));
			Mesh->GetStaticMaterials().Add(FStaticMaterial(Part.Mat, Slot, Slot));
			const FPolygonGroupID Group = Desc.CreatePolygonGroup();
			Slots[Group] = Slot;
			for (int32 t = 0; t + 2 < Part.Points.Num(); t += 3)
			{
				TArray<FVertexInstanceID> Corners;
				for (int32 k = 0; k < 3; ++k)
				{
					const FVertexID Vertex = Desc.CreateVertex();
					Pos[Vertex] = Part.Points[t + k];
					const FVertexInstanceID Corner = Desc.CreateVertexInstance(Vertex);
					Normals[Corner] = Part.Normal.Num() > 0 ? Part.Normal[t + k] : FVector3f(0.f, 0.f, 1.f);
					Tangents[Corner] = FVector3f(1.f, 0.f, 0.f);
					Signs[Corner] = 1.f;
					UVs.Set(Corner, 0, FVector2f(0.5f, Part.Height[t + k]));
					Corners.Add(Corner);
				}
				Desc.CreateTriangle(Group, Corners);
			}
		}
		UStaticMesh::FBuildMeshDescriptionsParams Params;
		Params.bFastBuild = true;
		Params.bAllowCpuAccess = true;
		Mesh->BuildFromMeshDescriptions({ &Desc }, Params);
		return Mesh;
	}

	void STBBlades(FSTBPlantPart& Part, FRandomStream& Rand, int32 Count, float Spread, float MinH, float MaxH)
	{
		for (int32 i = 0; i < Count; ++i)
		{
			const float A = Rand.FRandRange(0.f, 2.f * PI);
			const float D = Rand.FRandRange(0.f, Spread);
			const FVector3f Foot(FMath::Cos(A) * D, FMath::Sin(A) * D, 0.f);
			const FVector3f Out(FMath::Cos(A), FMath::Sin(A), 0.f);
			const FVector3f Side(-Out.Y, Out.X, 0.f);
			const float H = Rand.FRandRange(MinH, MaxH);
			const FVector3f Tip = Foot + Out * Rand.FRandRange(H * 0.15f, H * 0.6f) + FVector3f(0.f, 0.f, H);
			Part.Tri(Foot - Side * 1.9f, 0.f, Foot + Side * 1.9f, 0.f, Tip, 1.f);
		}
	}

	struct FSTBFlat
	{
		FVector2D Center;
		FVector2D Half;
		bool bRound = false;
		bool Has(const FVector2D& P, float Margin) const
		{
			const FVector2D D = P - Center;
			if (bRound)
			{
				return FMath::Square(D.X / (Half.X + Margin)) + FMath::Square(D.Y / (Half.Y + Margin)) < 1.f;
			}
			return FMath::Abs(D.X) < Half.X + Margin && FMath::Abs(D.Y) < Half.Y + Margin;
		}
	};
}

void ASTBGameMode::BuildVegetation()
{
	UWorld* World = GetWorld();
	UMaterialInterface* PlantMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Umgebung/M_STBPflanze.M_STBPflanze"));
	if (!PlantMat)
	{
		return;
	}
	auto Tinted = [this, PlantMat](const FLinearColor& Base, const FLinearColor& Tip) -> UMaterialInterface*
	{
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(PlantMat, this);
		Mid->SetVectorParameterValue(TEXT("ColorBase"), Base);
		Mid->SetVectorParameterValue(TEXT("ColorTip"), Tip);
		LookAssets.Add(Mid);
		return Mid;
	};

	// Alle flachen Beläge (Straße, Pflaster, Höfe, Wasser) merken: dort wächst nichts, an ihren Rändern besonders viel
	TArray<FSTBFlat> Flats;
	for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
	{
		if (*It == GroundActor.Get() || It->IsHidden())
		{
			continue;
		}
		const UStaticMeshComponent* Comp = It->GetStaticMeshComponent();
		const UStaticMesh* Shape = Comp ? Comp->GetStaticMesh() : nullptr;
		if (!Shape)
		{
			continue;
		}
		const FBox Box = Comp->Bounds.GetBox();
		if (Box.Max.Z > 16.f || Box.Max.Z < -20.f || Box.GetSize().Z > 60.f || Box.GetSize().X > 60000.f)
		{
			continue;
		}
		FSTBFlat Flat;
		Flat.Center = FVector2D(Box.GetCenter().X, Box.GetCenter().Y);
		Flat.Half = FVector2D(Box.GetExtent().X, Box.GetExtent().Y);
		Flat.bRound = Shape->GetFName() == FName(TEXT("Cylinder"));
		Flats.Add(Flat);
	}

	auto Free = [&](const FVector2D& P) -> bool
	{
		if (P.X < -4600.f || P.X > 33400.f || P.Y < -4900.f || P.Y > 33400.f)
		{
			return false;
		}
		for (const FSTBFlat& Flat : Flats)
		{
			if (Flat.Has(P, 12.f))
			{
				return false;
			}
		}
		for (const FSTBRect& Solid : Solids)
		{
			if (Solid.Has(FVector(P.X, P.Y, 0.f)))
			{
				return false;
			}
		}
		float RoadZ = 0.f;
		return !STBShapes::SampleRoadElevation(P, RoadZ, 120.f);
	};

	FRandomStream Rand(4711);
	AActor* Holder = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (!Holder)
	{
		return;
	}
	USceneComponent* Root = NewObject<USceneComponent>(Holder);
	Holder->SetRootComponent(Root);
	Root->RegisterComponent();
	Vegetation = Holder;

	auto Field = [&](UStaticMesh* Mesh) -> UHierarchicalInstancedStaticMeshComponent*
	{
		LookAssets.Add(Mesh);
		UHierarchicalInstancedStaticMeshComponent* Comp = NewObject<UHierarchicalInstancedStaticMeshComponent>(Holder);
		Comp->SetStaticMesh(Mesh);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetCastShadow(false);
		Comp->SetCullDistances(5500, 7500);
		Comp->SetupAttachment(Root);
		Comp->RegisterComponent();
		return Comp;
	};

	// 2 Grasbüschel-Formen
	TArray<UHierarchicalInstancedStaticMeshComponent*> Tufts;
	for (int32 v = 0; v < 2; ++v)
	{
		FSTBPlantPart Part;
		Part.Mat = Tinted(FLinearColor(0.055f, 0.125f, 0.022f), v == 0 ? FLinearColor(0.21f, 0.33f, 0.07f) : FLinearColor(0.31f, 0.36f, 0.09f));
		STBBlades(Part, Rand, v == 0 ? 13 : 10, 13.f, 11.f, v == 0 ? 27.f : 36.f);
		Tufts.Add(Field(STBMakeMesh({ Part })));
	}
	// 4 Wildblumen-Farben
	const FLinearColor Petals[4] = {
		FLinearColor(0.85f, 0.83f, 0.76f), FLinearColor(0.93f, 0.66f, 0.03f),
		FLinearColor(0.66f, 0.05f, 0.04f), FLinearColor(0.24f, 0.12f, 0.62f)
	};
	TArray<UHierarchicalInstancedStaticMeshComponent*> Flowers;
	for (const FLinearColor& Petal : Petals)
	{
		FSTBPlantPart Green;
		Green.Mat = Tinted(FLinearColor(0.05f, 0.12f, 0.02f), FLinearColor(0.16f, 0.28f, 0.05f));
		STBBlades(Green, Rand, 5, 7.f, 9.f, 18.f);
		FSTBPlantPart Bloom;
		Bloom.Mat = Tinted(Petal, Petal);
		FSTBPlantPart Heart;
		Heart.Mat = Tinted(FLinearColor(0.9f, 0.55f, 0.02f), FLinearColor(0.9f, 0.55f, 0.02f));
		for (int32 f = 0; f < 3; ++f)
		{
			const FVector3f Top(Rand.FRandRange(-9.f, 9.f), Rand.FRandRange(-9.f, 9.f), Rand.FRandRange(15.f, 26.f));
			Green.Tri(FVector3f(Top.X * 0.4f - 0.7f, Top.Y * 0.4f, 0.f), 0.f, FVector3f(Top.X * 0.4f + 0.7f, Top.Y * 0.4f, 0.f), 0.f, Top, 0.8f);
			for (int32 p = 0; p < 6; ++p)
			{
				const float A0 = p * PI / 3.f;
				const float A1 = A0 + 0.75f;
				Bloom.Tri(Top, 1.f, Top + FVector3f(FMath::Cos(A0) * 4.6f, FMath::Sin(A0) * 4.6f, 1.2f), 1.f,
					Top + FVector3f(FMath::Cos(A1) * 4.6f, FMath::Sin(A1) * 4.6f, 1.2f), 1.f);
			}
			for (int32 p = 0; p < 4; ++p)
			{
				const float A0 = p * PI / 2.f;
				Heart.Tri(Top + FVector3f(0.f, 0.f, 1.8f), 1.f, Top + FVector3f(FMath::Cos(A0) * 1.6f, FMath::Sin(A0) * 1.6f, 1.4f), 1.f,
					Top + FVector3f(FMath::Cos(A0 + PI / 2.f) * 1.6f, FMath::Sin(A0 + PI / 2.f) * 1.6f, 1.4f), 1.f);
			}
		}
		Flowers.Add(Field(STBMakeMesh({ Green, Bloom, Heart })));
	}

	int32 Planted = 0;
	auto Plant = [&](const FVector2D& P, float FlowerChance)
	{
		if (Planted >= 26000 || !Free(P))
		{
			return;
		}
		++Planted;
		const FTransform Where(FRotator(0.f, Rand.FRandRange(0.f, 360.f), 0.f), FVector(P.X, P.Y, -5.f), FVector(Rand.FRandRange(0.95f, 1.7f)));
		if (Rand.FRand() < FlowerChance)
		{
			Flowers[Rand.RandRange(0, Flowers.Num() - 1)]->AddInstance(Where, true);
		}
		else
		{
			Tufts[Rand.RandRange(0, Tufts.Num() - 1)]->AddInstance(Where, true);
		}
	};

	// 1) Entlang aller Belagskanten
	for (const FSTBFlat& Flat : Flats)
	{
		if (Flat.Half.X < 40.f && Flat.Half.Y < 40.f)
		{
			continue;
		}
		const float Around = Flat.bRound ? PI * (Flat.Half.X + Flat.Half.Y) : 4.f * (Flat.Half.X + Flat.Half.Y);
		const int32 Steps = FMath::Min(1400, FMath::CeilToInt(Around / 60.f));
		for (int32 s = 0; s < Steps; ++s)
		{
			const float T = s / float(Steps);
			FVector2D Edge;
			FVector2D Out;
			if (Flat.bRound)
			{
				Out = FVector2D(FMath::Cos(T * 2.f * PI), FMath::Sin(T * 2.f * PI));
				Edge = Flat.Center + FVector2D(Out.X * Flat.Half.X, Out.Y * Flat.Half.Y);
			}
			else
			{
				float D = T * Around;
				const float W = Flat.Half.X * 2.f;
				const float H = Flat.Half.Y * 2.f;
				if (D < W) { Edge = FVector2D(-Flat.Half.X + D, -Flat.Half.Y); Out = FVector2D(0.f, -1.f); }
				else if (D < W + H) { Edge = FVector2D(Flat.Half.X, -Flat.Half.Y + D - W); Out = FVector2D(1.f, 0.f); }
				else if (D < 2.f * W + H) { Edge = FVector2D(Flat.Half.X - (D - W - H), Flat.Half.Y); Out = FVector2D(0.f, 1.f); }
				else { Edge = FVector2D(-Flat.Half.X, Flat.Half.Y - (D - 2.f * W - H)); Out = FVector2D(-1.f, 0.f); }
				Edge += Flat.Center;
			}
			for (int32 k = 0; k < 2; ++k)
			{
				Plant(Edge + Out * Rand.FRandRange(14.f, k == 0 ? 40.f : 120.f) + FVector2D(Rand.FRandRange(-40.f, 40.f), Rand.FRandRange(-40.f, 40.f)), 0.16f);
			}
		}
	}
	// 2) Rund um Häuser & Mauern
	for (const FSTBRect& Solid : Solids)
	{
		const float W = Solid.X1 - Solid.X0;
		const float H = Solid.Y1 - Solid.Y0;
		if (W < 250.f && H < 250.f)
		{
			continue;
		}
		for (float X = Solid.X0; X < Solid.X1; X += 110.f)
		{
			Plant(FVector2D(X, Solid.Y0 - Rand.FRandRange(6.f, 35.f)), 0.22f);
			Plant(FVector2D(X, Solid.Y1 + Rand.FRandRange(6.f, 35.f)), 0.22f);
		}
		for (float Y = Solid.Y0; Y < Solid.Y1; Y += 110.f)
		{
			Plant(FVector2D(Solid.X0 - Rand.FRandRange(6.f, 35.f), Y), 0.22f);
			Plant(FVector2D(Solid.X1 + Rand.FRandRange(6.f, 35.f), Y), 0.22f);
		}
	}
	// Blumentröge vor Polizei und Haltestelle dicht bepflanzen
	for (const float BedX : { 8240.f, 9460.f })
	{
		for (int32 i = 0; i < 70; ++i)
		{
			const FVector At(BedX + Rand.FRandRange(-155.f, 155.f), 1080.f + Rand.FRandRange(-38.f, 38.f), Rand.FRandRange(44.f, 58.f));
			const int32 Colour = i % 5 == 0 ? 1 : 2; // meist rot wie Geranien, etwas gelb
			Flowers[Colour]->AddInstance(FTransform(FRotator(0.f, Rand.FRandRange(0.f, 360.f), 0.f), At, FVector(Rand.FRandRange(1.1f, 1.5f))), true);
		}
	}
	// 3) Lose Blumeninseln auf den Wiesen
	for (int32 i = 0; i < 900; ++i)
	{
		const FVector2D C(Rand.FRandRange(-4400.f, 33000.f), Rand.FRandRange(-4600.f, 33000.f));
		const float Bloomy = Rand.FRand() < 0.35f ? 0.55f : 0.05f;
		for (int32 k = 0; k < 6; ++k)
		{
			Plant(C + FVector2D(Rand.FRandRange(-130.f, 130.f), Rand.FRandRange(-130.f, 130.f)), Bloomy);
		}
	}
	// 4) Hohe Grasstauden mit Blumen auf den freien Wiesen, mit Abstand zu Wegen und Häusern
	for (int32 i = 0; i < 700; ++i)
	{
		const FVector2D C(Rand.FRandRange(-1800.f, 31000.f), Rand.FRandRange(-4600.f, 31000.f));
		if (!Free(C) || !Free(C + FVector2D(220.f, 0.f)) || !Free(C - FVector2D(220.f, 0.f)) || !Free(C + FVector2D(0.f, 220.f)) || !Free(C - FVector2D(0.f, 220.f)))
		{
			continue;
		}
		for (int32 k = 0; k < 7; ++k)
		{
			const FVector At(C.X + Rand.FRandRange(-75.f, 75.f), C.Y + Rand.FRandRange(-75.f, 75.f), -5.f);
			Tufts[Rand.RandRange(0, Tufts.Num() - 1)]->AddInstance(FTransform(FRotator(0.f, Rand.FRandRange(0.f, 360.f), 0.f), At, FVector(Rand.FRandRange(2.0f, 3.1f))), true);
		}
		for (int32 k = 0; k < 9; ++k)
		{
			Plant(C + FVector2D(Rand.FRandRange(-150.f, 150.f), Rand.FRandRange(-150.f, 150.f)), 0.8f);
		}
	}
	UE_LOG(LogTemp, Display, TEXT("STB: %d Grasbueschel und Blumen gepflanzt (%d Belagsflaechen)"), Planted, Flats.Num());
	RefreshWinterProps();
}

// ------------------------------------------------------------------ Baumkronen aus vielen einzelnen Blättern
bool ASTBGameMode::AddLeafCrown(const FVector& Base, float Scale, int32 ColorKind, bool bFir)
{
	const int32 Key = FMath::Clamp(ColorKind, 0, 3) * 2 + (bFir ? 1 : 0);
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent>& Comp = Crowns.FindOrAdd(Key);
	if (!Comp)
	{
		UMaterialInterface* PlantMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Umgebung/M_STBPflanze.M_STBPflanze"));
		if (!PlantMat)
		{
			return false;
		}
		const FLinearColor Leaves[4] = {
			FLinearColor(0.045f, 0.17f, 0.065f), FLinearColor(0.13f, 0.33f, 0.07f),
			FLinearColor(0.60f, 0.31f, 0.045f), FLinearColor(0.44f, 0.13f, 0.045f)
		};
		const FLinearColor Col = Leaves[Key / 2];
		FRandomStream Rand(900 + Key);
		FSTBPlantPart Part[2]; // zwei Farbtöne
		for (int32 p = 0; p < 2; ++p)
		{
			UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(PlantMat, this);
			const float Tone = p == 0 ? 0.85f : 1.2f;
			Mid->SetVectorParameterValue(TEXT("ColorBase"), Col * (0.65f * Tone));
			Mid->SetVectorParameterValue(TEXT("ColorTip"), Col * (1.25f * Tone));
			LookAssets.Add(Mid);
			Part[p].Mat = Mid;
		}
		auto Leaf = [&](const FVector3f& At, const FVector3f& Out, float Size)
		{
			FSTBPlantPart& P = Part[Rand.RandRange(0, 1)];
			const FVector3f N = (Out + FVector3f(0.f, 0.f, 0.6f)).GetSafeNormal();
			FVector3f A = FVector3f::CrossProduct(N, FVector3f(Rand.FRandRange(-1.f, 1.f), Rand.FRandRange(-1.f, 1.f), Rand.FRandRange(-1.f, 1.f))).GetSafeNormal();
			const FVector3f B = FVector3f::CrossProduct(N, A);
			const float H = FMath::Clamp((At.Z - 180.f) / 280.f, 0.f, 1.f);
			P.Tri(At + A * Size, H, At + B * (Size * 0.55f), H, At - A * Size, H);
			P.Tri(At - A * Size, H, At - B * (Size * 0.55f), H, At + A * Size, H);
			for (int32 k = 0; k < 12; ++k)
			{
				P.Normal.Add(N);
			}
		};
		if (bFir)
		{
			for (int32 i = 0; i < 3200; ++i) // Fichte: Zweige in Etagen, nach oben schmaler
			{
				const float T = Rand.FRand();
				const float Tier = FMath::Frac(T * 5.f); // 5 Etagen
				const float Radius = (1.f - T) * 112.f + 12.f + (1.f - Tier) * 24.f;
				const float A = Rand.FRandRange(0.f, 2.f * PI);
				const float D = Radius * FMath::Sqrt(Rand.FRandRange(0.35f, 1.f));
				const FVector3f Out(FMath::Cos(A), FMath::Sin(A), 0.f);
				const float Zacke = 1.f + 0.22f * FMath::Sin(A * 7.f + T * 41.f); // unruhiger Umriss statt glatter Kegel
				Leaf(Out * (D * Zacke) + FVector3f(0.f, 0.f, 150.f + T * 370.f - (D / Radius) * 30.f + Rand.FRandRange(-9.f, 9.f)), Out, Rand.FRandRange(6.f, 12.f));
			}
		}
		else
		{
			const FVector4f Blobs[6] = { // Mitte + Radius
				FVector4f(0.f, 0.f, 285.f, 88.f), FVector4f(66.f, 38.f, 258.f, 62.f), FVector4f(-64.f, 34.f, 265.f, 60.f),
				FVector4f(24.f, -62.f, 272.f, 60.f), FVector4f(-44.f, -40.f, 310.f, 54.f), FVector4f(10.f, 8.f, 356.f, 56.f) };
			for (const FVector4f& Blob : Blobs)
			{
				for (int32 i = 0; i < 520; ++i)
				{
					const FVector3f Out = FVector3f(Rand.FRandRange(-1.f, 1.f), Rand.FRandRange(-1.f, 1.f), Rand.FRandRange(-1.f, 1.f)).GetSafeNormal();
					Leaf(FVector3f(Blob.X, Blob.Y, Blob.Z) + Out * (Blob.W * Rand.FRandRange(0.5f, 1.22f)), Out, Rand.FRandRange(5.f, 10.f));
				}
			}
		}
		AActor* Holder = GetWorld()->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (!Holder)
		{
			return false;
		}
		UStaticMesh* Mesh = STBMakeMesh({ Part[0], Part[1] });
		LookAssets.Add(Mesh);
		Comp = NewObject<UHierarchicalInstancedStaticMeshComponent>(Holder);
		Holder->SetRootComponent(Comp);
		Comp->SetStaticMesh(Mesh);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->RegisterComponent();
	}
	const float Turn = static_cast<float>(FMath::Fmod(FMath::Abs(Base.X + Base.Y), 360.0));
	Comp->AddInstance(FTransform(FRotator(0.f, Turn, 0.f), Base, FVector(Scale)), true);
	return true;
}

// ------------------------------------------------------------------ Dampf & Rauch
AActor* ASTBGameMode::SpawnSoftPuff(const FVector& At, const FVector& Size, const FLinearColor& Color, float Opacity, UMaterialInstanceDynamic** OutMid)
{
	UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Umgebung/M_STBDampf.M_STBDampf"));
	if (!Mat)
	{
		return nullptr;
	}
	AActor* Puff = STBShapes::Sphere(GetWorld(), At, Size, Color, false);
	if (AStaticMeshActor* SMA = Cast<AStaticMeshActor>(Puff))
	{
		UStaticMeshComponent* Comp = SMA->GetStaticMeshComponent();
		Comp->SetCastShadow(false);
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Mat, SMA);
		Mid->SetVectorParameterValue(TEXT("Color"), Color);
		Mid->SetScalarParameterValue(TEXT("Opacity"), Opacity);
		Comp->SetMaterial(0, Mid);
		if (OutMid)
		{
			*OutMid = Mid;
		}
	}
	return Puff;
}

void ASTBGameMode::AddPuffEmitter(const FVector& At, int32 Count, const FVector& Area, const FVector& Size, float Rise, float Period, float Opacity, const FLinearColor& Color)
{
	for (int32 i = 0; i < Count; ++i)
	{
		FSTBPuff Puff;
		Puff.Base = At + FVector(FMath::FRandRange(-Area.X, Area.X), FMath::FRandRange(-Area.Y, Area.Y), FMath::FRandRange(0.f, Area.Z));
		Puff.Size = Size * FMath::FRandRange(0.75f, 1.25f);
		Puff.Rise = Rise;
		Puff.Speed = 1.f / (Period * FMath::FRandRange(0.85f, 1.2f));
		Puff.Age = (i + FMath::FRand()) / Count;
		Puff.Opacity = Opacity;
		Puff.Color = Color;
		UMaterialInstanceDynamic* Mid = nullptr;
		Puff.Actor = SpawnSoftPuff(Puff.Base, Puff.Size, Color, 0.f, &Mid);
		Puff.Mid = Mid;
		if (Puff.Actor.IsValid())
		{
			Puffs.Add(Puff);
		}
	}
}

void ASTBGameMode::BuildAmbientSteam()
{
	const FVector Therme(20200.f, 7800.f, 0.f);
	const FLinearColor Steam(0.86f, 0.90f, 0.93f);
	AddPuffEmitter(Therme + FVector(-760.f, -480.f, 34.f), 22, FVector(620.f, 400.f, 10.f), FVector(210.f, 210.f, 80.f), 150.f, 7.f, 0.20f, Steam);
	AddPuffEmitter(Therme + FVector(960.f, -520.f, 34.f), 16, FVector(420.f, 420.f, 10.f), FVector(190.f, 190.f, 75.f), 140.f, 6.5f, 0.20f, Steam);
	// Schornsteine
	for (const FVector& Top : ChimneyTops)
	{
		AddPuffEmitter(Top, 5, FVector(6.f, 6.f, 4.f), FVector(70.f, 70.f, 60.f), 320.f, 9.f, 0.34f, FLinearColor(0.62f, 0.63f, 0.66f));
	}
}

void ASTBGameMode::UpdatePuffs(float DeltaSeconds)
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	const FVector Eye = Pawn ? Pawn->GetActorLocation() : FVector::ZeroVector;
	const float Daylight = FMath::Lerp(1.f, 0.22f, CurrentNightFactor);
	for (FSTBPuff& Puff : Puffs)
	{
		AActor* Actor = Puff.Actor.Get();
		if (!Actor)
		{
			continue;
		}
		const bool bNear = FVector::DistSquared2D(Eye, Puff.Base) < FMath::Square(9000.f);
		Actor->SetActorHiddenInGame(!bNear);
		if (!bNear)
		{
			continue;
		}
		Puff.Age = FMath::Frac(Puff.Age + DeltaSeconds * Puff.Speed);
		const float A = Puff.Age;
		Actor->SetActorLocation(Puff.Base + FVector(70.f * A * A, 40.f * A * A, Puff.Rise * A));
		Actor->SetActorScale3D(Puff.Size * (0.55f + A * 0.9f) / 100.f);
		if (UMaterialInstanceDynamic* Mid = Puff.Mid.Get())
		{
			Mid->SetScalarParameterValue(TEXT("Opacity"), Puff.Opacity * FMath::Sin(PI * A));
			Mid->SetVectorParameterValue(TEXT("Color"), Puff.Color * Daylight);
		}
	}
}

// ------------------------------------------------------------------ Liegende Gäste & Ausruhen des Spielers
AActor* ASTBGameMode::SpawnLyingCharacter(const TCHAR* Token, const FVector& PadTop, const FVector& HeadDir, float WantedHeight)
{
	AActor* Actor = SpawnExtraCharacter(Token, FVector(PadTop.X, PadTop.Y, 0.f), 0.f, WantedHeight, TEXT("Idle"));
	ASkeletalMeshActor* Model = Cast<ASkeletalMeshActor>(Actor);
	if (!Model)
	{
		return Actor;
	}
	USkeletalMeshComponent* Body = Model->GetSkeletalMeshComponent();
	Model->SetActorTransform(STBShapes::LyingTransform(Body->GetSkeletalMeshAsset(), WantedHeight, PadTop, HeadDir));
	// Ruhig liegen bleiben statt von einem Bein aufs andere zu treten
	Body->SetPlayRate(0.f);
	Body->SetPosition(0.5f, false);
	return Actor;
}

bool ASTBGameMode::UpdateResting(APlayerController* PC, ASTBWalker* Walker)
{
	if (!Walker || !Walker->IsLying())
	{
		return false;
	}
	NeedEnergy = FMath::Min(100.f, NeedEnergy + 12.f * GetWorld()->GetDeltaSeconds());
	SetPrompt(TEXT("Du liegst entspannt auf der Liege  |  E oder Leertaste: Wieder aufstehen"));
	if (PC->WasInputKeyJustPressed(EKeys::E) || PC->WasInputKeyJustPressed(EKeys::SpaceBar) || PC->WasInputKeyJustPressed(EKeys::W) || PC->WasInputKeyJustPressed(EKeys::S))
	{
		Walker->StopRest();
	}
	return true;
}

void ASTBGameMode::STBFoto(const FString& What)
{
#if !UE_BUILD_SHIPPING
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC)
	{
		return;
	}
	if (MenuPage >= 0)
	{
		CloseMenu(PC); // Startbildschirm weg, ohne einen Spielstand anzufassen
	}
	Phase = 0;
	ASTBWalker* Walker = Cast<ASTBWalker>(PC->GetPawn());
	if (What == TEXT("tag"))
	{
		WorldClockHours = 16.f;
	}
	else if (What == TEXT("abend"))
	{
		WorldClockHours = 21.5f;
	}
	else if (What == TEXT("liege") && Walker)
	{
		// dritte Außenliege der Therme (ThermeAt + -630 / -1315)
		Walker->SetActorLocation(FVector(19570.f, 6560.f, 90.f));
		Walker->StartLie(FVector(19570.f, 6485.f, 38.f), FVector(0.f, -1.f, 0.f));
	}
	else if (What == TEXT("wirtshaus") && Walker)
	{
		EnterInn(PC, Walker);
	}
	else if (What == TEXT("schicht") && Walker)
	{
		StartInnShift();
		NextGuest = 0.2f;
	}
	else if (What == TEXT("zapft") || What == TEXT("kocht")) // Hanni bei der Arbeit zeigen
	{
		const bool bFood = What == TEXT("kocht");
		if (!bInnOpen) { StartInnShift(); }
		NextGuest = 9999.f;
		CarryHanni(-1);
		HanniTable = 0;
		Tables[0].Order = bFood ? 3 : 0;
		Tables[0].State = 2;
		Tables[0].Figure = 0; // Oma Resi
		Tables[0].Left = 999.f;
		Tables[0].bSeated = false;
		HanniJob = 1;
		HanniPhase = 1;
		HanniPath = { bFood ? FVector2D(328.f, 250.f) : FVector2D(338.f, -96.f) };
		HanniBusy = HanniBusyFull = 9.f;
		AnimateHanni(true);
	}
	else if (What == TEXT("traegt") || What == TEXT("traegtessen")) // Hanni mit Bestellung mitten im Raum
	{
		EndHanniWork();
		HanniPath.Reset();
		HanniPhase = 0;
		bInnOpen = false;
		bHanniRuns = false;
		bWantShift = true;
		MoveHanni(FVector2D(60.f, -40.f) - HanniPos, 180.f);
		CarryHanni(What == TEXT("traegt") ? 0 : 3);
	}
	else if (What == TEXT("einsatz")) // Feuerwehr mit Blaulicht zeigen
	{
		TriggerFireCall(0);
	}
	else if (What == TEXT("polizei")) // Streifenwagen mit Blaulicht zeigen
	{
		CallPolice(FVector(8600.f, 2600.f, 0.f));
		PoliceTimer = 60.f;
	}
	else if (What == TEXT("sperrstunde"))
	{
		WorldClockHours = 22.9f; // kurz vor Sperrstunde
	}
	else if (What == TEXT("bestellt"))
	{
		for (int32 i = 0; i < 3; ++i)
		{
			if (Tables[i].State == 1 && Tables[i].Path.Num() == 0) { TakeOrder(i); }
		}
	}
	else if (What == TEXT("tablett"))
	{
		for (const FSTBTable& T : Tables)
		{
			if (T.State == 2) { Tray.Add(T.Order); }
		}
	}
	else if (What == TEXT("serviert"))
	{
		for (int32 i = 0; i < 3; ++i)
		{
			if (Tables[i].State == 2 && Tables[i].Path.Num() == 0) { Tables[i].State = 3; Tables[i].Left = 60.f; ShowServed(i, Tables[i].Order); }
		}
	}
	else if (What == TEXT("werkstatt") && Walker)
	{
		EnterGarage(PC, Walker);
	}
	else if (What.StartsWith(TEXT("laden")) && Walker)
	{
		WorldClockHours = 10.f; // Prüffotos: zur Öffnungszeit
		EnterStore(FCString::Atoi(*What.Mid(5)), PC, Walker); // laden0, laden1, ...
	}
	else if (What == TEXT("sitz") && Walker)
	{
		Walker->SetActorLocation(FVector(6180.f, 2875.f, 90.f));
		Walker->StartSit(FVector(6180.f, 2875.f, 5.f), 90.f);
	}
#endif
}
