// Dorfhäuser im Stil der Wirtsstube: Putz, dunkles Fachwerk, Steinsockel, Fensterläden, Blumen, Ziegeldach
#include "STBGameMode.h"
#include "STBProps.h"
#include "STBShapes.h"

#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace
{
	enum EHausTeil { Putz, Balken, Tuer, Laden, Rahmen, Glas, Licht, SteinHell, SteinDunkel, Ziegel, Rot, Gruen, Eisen, HausTeile };

	// Kantige Kiste: viel weniger Punkte als die abgerundete, für die vielen Hausteile
	void Block(FSTBShape& S, const FVector& C, const FVector& Size, const FRotator& Turn = FRotator::ZeroRotator)
	{
		const FQuat Q = Turn.Quaternion();
		const FVector H = Size * 0.5f;
		for (int32 Axis = 0; Axis < 3; ++Axis)
		{
			const int32 U = (Axis + 1) % 3, V = (Axis + 2) % 3;
			for (const float Side : { -1.f, 1.f })
			{
				FVector N = FVector::ZeroVector;
				N[Axis] = Side;
				const int32 First = S.Verts.Num();
				for (int32 k = 0; k < 4; ++k)
				{
					FVector P;
					P[Axis] = Side * H[Axis];
					P[U] = (k == 1 || k == 2) ? H[U] : -H[U];
					P[V] = (k >= 2) ? H[V] : -H[V];
					S.Verts.Add(C + Q.RotateVector(P));
					S.Normals.Add(Q.RotateVector(N));
				}
				// Vorderseite nach außen
				const bool bFlip = FVector::DotProduct(FVector::CrossProduct(S.Verts[First + 2] - S.Verts[First], S.Verts[First + 1] - S.Verts[First]), Q.RotateVector(N)) < 0.f;
				S.Tris.Append({ First, First + (bFlip ? 2 : 1), First + (bFlip ? 1 : 2), First, First + (bFlip ? 3 : 2), First + (bFlip ? 2 : 3) });
			}
		}
	}

	// flaches Dreieck (Giebelwand)
	void Wedge(FSTBShape& S, const FVector& A, const FVector& B, const FVector& C, const FVector& N)
	{
		const int32 First = S.Verts.Num();
		S.Verts.Append({ A, B, C });
		S.Normals.Append({ N, N, N });
		const bool bFlip = FVector::DotProduct(FVector::CrossProduct(C - A, B - A), N) < 0.f;
		S.Tris.Append({ First, First + (bFlip ? 2 : 1), First + (bFlip ? 1 : 2) });
	}

	// eine Blüte oder ein Blattbüschel, grob genug für hunderte davon
	void Bud(FSTBShape& S, const FVector& At, float R)
	{
		S.Lathe(At, { {0.f, -R}, {R * 0.9f, -R * 0.35f}, {R * 0.8f, R * 0.55f}, {0.f, R} }, 6);
	}
}

bool ASTBGameMode::SpawnInnStyleHouse(const TCHAR* Key, const FVector& Base, float Yaw, float Depth, float Width, float TargetHeight, int32 Variant, bool bSolid, AActor** OutSpawned)
{
	const FString Name = FString(Key).ToUpper();
	// Sonderbauten behalten vorerst ihr eigenes Modell
	for (const TCHAR* Special : { TEXT("KIRCHE"), TEXT("BRUNNEN"), TEXT("TANKSTELLE"), TEXT("THERME"), TEXT("GEWERK"), TEXT("DEPOT") })
	{
		if (Name.Contains(Special))
		{
			return false;
		}
	}
	UWorld* World = GetWorld();
	AActor* House = World->SpawnActor<AActor>();
	if (!House)
	{
		return false;
	}
	const bool bFire = Name.Contains(TEXT("FEUERWEHR"));
	const bool bFarm = Name.Contains(TEXT("BAUERN")) || Name.Contains(TEXT("BOOT"));
	const bool bBalcony = Name.Contains(TEXT("WIRTSHAUS")) || Name.Contains(TEXT("GASTHOF")) || Name.Contains(TEXT("BANK"))
		|| Name.Contains(TEXT("IMBISS")) || Name.Contains(TEXT("PENSION")) || Name.Contains(TEXT("WOHNHAUS_")) || Variant % 3 == 0;
	const int32 Look = FMath::Abs(Variant * 7 + static_cast<int32>(FMath::Abs(Base.X + Base.Y) / 500.0)) % 5;
	const int32 Tone = Name.Contains(TEXT("WIRTSHAUS")) ? 0 : Name.Contains(TEXT("CKEREI")) ? 1 : Look;

	FSTBShape S[HausTeile];
	const bool bReal = Name.Contains(TEXT("WIRTSHAUS"));
	// Blüte: beim Musterhaus viele kleine Blütenblätter statt eines eckigen Knopfs
	auto Bloom = [&](FSTBShape& Into, const FVector& At, float R)
	{
		if (!bReal || (&Into != &S[Rot] && &Into != &S[Gruen]))
		{
			Bud(Into, At, R);
			return;
		}
		const bool bLeaf = &Into == &S[Gruen];
		for (int32 k = 0; k < (bLeaf ? 5 : 6); ++k)
		{
			const float A = k * (bLeaf ? 2.4f : PI / 3.f) + static_cast<float>(At.Y) * 0.13f;
			const FVector Out(FMath::Sin(A * 1.7f) * R * 0.35f, FMath::Cos(A) * R * 0.65f, FMath::Sin(A) * R * 0.65f);
			Into.Blob(At + Out, bLeaf ? FVector(R * 0.25f, R * 0.7f, R * 0.4f) : FVector(R * 0.38f, R * 0.45f, R * 0.45f), FRotator(0.f, 0.f, bLeaf ? A * 57.f : 0.f));
		}
	};
	const float Hx = Depth * 0.5f, Hy = Width * 0.5f;
	const float WallH = TargetHeight >= 800.f ? 540.f : 470.f;
	const float Floor2 = 300.f;

	// ---- Mauern, Steinsockel, Balken
	Block(S[Putz], FVector(0, 0, WallH * 0.5f), FVector(Depth, Width, WallH));
	Block(S[SteinDunkel], FVector(0, 0, 30), FVector(Depth + 12.f, Width + 12.f, 60));
	for (int32 Row = 0; Row < 2; ++Row)
	{
		for (float Y = -Hy + (Row ? 10.f : 45.f); Y < Hy - 30.f; Y += 86.f)
		{
			if (FMath::Abs(Y) > 88.f)
			{
				S[(static_cast<int32>(Y / 86.f) + Row) & 1 ? SteinHell : SteinDunkel].RoundBox(FVector(Hx + 7.f, Y, 16.f + Row * 31.f), FVector(16, 78, 28), 7.f);
			}
		}
	}
	for (const float Z : { Floor2, WallH - 9.f })
	{
		Block(S[Balken], FVector(0, 0, Z), FVector(Depth + 10.f, Width + 10.f, 18));
	}
	for (const float X : { -Hx, Hx })
	{
		for (const float Y : { -Hy, Hy })
		{
			Block(S[Balken], FVector(X, Y, WallH * 0.5f + 30.f), FVector(20, 20, WallH - 60.f));
		}
	}

	// ---- Fenster mit Rahmen, Läden und Blumenkistl; Out zeigt von der Wand weg
	auto Window = [&](const FVector& At, float Turn, float W, float H, bool bLit, bool bFlowers)
	{
		const FRotator R(0.f, Turn, 0.f);
		auto P = [&](float Out, float Side, float Up) { return At + R.RotateVector(FVector(Out, Side, Up)); };
		Block(S[bLit ? Licht : Glas], P(2, 0, 0), FVector(4, W, H), R);
		if (bReal) // Vorhänge hinter den Sprossen
		{
			for (const float E : { -1.f, 1.f })
			{
				for (int32 f = 0; f < 3; ++f)
				{
					Block(S[Rahmen], P(3.f + (f % 2), E * (W * 0.47f - f * W * 0.07f), H * 0.06f * f), FVector(2, W * 0.08f, H * (0.98f - 0.12f * f)), R);
				}
			}
			Block(S[Rahmen], P(8, 0, -H * 0.5f - 6.f), FVector(16, W + 22.f, 7), R); // Fensterbank
		}
		for (const float E : { -0.5f, 0.f, 0.5f })
		{
			Block(S[Rahmen], P(5, E * W, 0), FVector(6, E == 0.f ? 5.f : 10.f, H + 8.f), R);
			Block(S[Rahmen], P(5, 0, E * H), FVector(6, W + 8.f, E == 0.f ? 5.f : 10.f), R);
		}
		for (const float E : { -1.f, 1.f })
		{
			const float Side = E * (W * 0.5f + 27.f);
			Block(S[Laden], P(6, Side, 0), FVector(8, 42, H + 6.f), R);
			for (int32 i = 0; i < 5; ++i)
			{
				Block(S[Laden], P(12, Side, -H * 0.4f + i * H * 0.2f), FVector(5, 34, 7), R);
			}
		}
		if (bFlowers)
		{
			Block(S[Tuer], P(17, 0, -H * 0.5f - 18.f), FVector(28, W + 14.f, 22), R);
			for (float Y = -W * 0.5f; Y <= W * 0.5f; Y += 17.f)
			{
				Bloom(S[Gruen], P(20, Y + 5.f, -H * 0.5f - 5.f), 9.f);
				Bloom(S[Rot], P(24, Y, -H * 0.5f + 1.f), 7.5f);
			}
		}
	};

	// Vorderfront: Tür in der Mitte, Fenster links und rechts
	const int32 Bays = Width >= 1250.f ? 2 : 1;
	const float Bay = (Hy - 90.f) / (Bays + 0.f);
	auto Door = [&](float Y, float W, float H)
	{
		Block(S[SteinHell], FVector(Hx + 4.f, Y, H * 0.5f + 8.f), FVector(12, W + 34.f, H + 16.f));
		for (int32 i = 0; i < 6; ++i)
		{
			Block(S[Tuer], FVector(Hx + 12.f, Y - W * 0.5f + W * (i + 0.5f) / 6.f, H * 0.5f), FVector(10, W / 6.f - 2.f, H));
		}
		for (const float Z : { 40.f, H - 45.f })
		{
			Block(S[Eisen], FVector(Hx + 18.f, Y, Z), FVector(4, W - 16.f, 7));
		}
		Bud(S[Eisen], FVector(Hx + 22.f, Y + W * 0.3f, 105.f), 6.f);
	};
	if (bFire || bFarm)
	{
		for (const float E : { -1.f, 1.f })
		{
			Door(E * Hy * 0.48f, Hy * 0.72f, 265.f);
		}
	}
	else
	{
		Door(0.f, 128.f, 215.f);
		for (const float E : { -1.f, 1.f })
		{
			for (int32 i = 0; i < Bays; ++i)
			{
				Window(FVector(Hx, E * (90.f + Bay * (i + 0.5f)), 162), 0.f, FMath::Min(Bay - 130.f, 130.f), 116.f, true, true);
			}
			// Laterne neben der Tür
			Block(S[Eisen], FVector(Hx + 12.f, E * 92.f, 216), FVector(22, 5, 5));
			Block(S[Licht], FVector(Hx + 20.f, E * 92.f, 197), FVector(14, 14, 24));
			Block(S[Eisen], FVector(Hx + 20.f, E * 92.f, 212), FVector(20, 20, 5));
			Block(S[Eisen], FVector(Hx + 20.f, E * 92.f, 183), FVector(16, 16, 4));
		}
	}

	// Obergeschoss: Fensterreihe und Fachwerk dazwischen
	const float Up = Floor2 + (WallH - Floor2) * 0.5f;
	const int32 Count = FMath::Clamp(static_cast<int32>(Width / 300.f), 2, 5);
	for (int32 i = 0; i < Count; ++i)
	{
		Window(FVector(Hx, -Hy + Width * (i + 0.5f) / Count, Up), 0.f, 92.f, FMath::Min(118.f, WallH - Floor2 - 70.f), false, !bBalcony);
		if (i > 0)
		{
			Block(S[Balken], FVector(Hx + 2.f, -Hy + Width * i / Count, Up), FVector(8, 16, WallH - Floor2));
		}
	}
	// Seiten und Rückseite
	for (const float E : { -1.f, 1.f })
	{
		for (const float X : { -Depth * 0.22f, Depth * 0.22f })
		{
			Window(FVector(X, E * Hy, 162), E * 90.f, 92.f, 110.f, true, false);
			Window(FVector(X, E * Hy, Up), E * 90.f, 92.f, 110.f, false, true);
		}
	}
	for (int32 i = 0; i < Count; ++i)
	{
		Window(FVector(-Hx, -Hy + Width * (i + 0.5f) / Count, Up), 180.f, 92.f, 110.f, false, false);
	}

	// ---- Holzbalkon mit Blumen
	if (bBalcony && !bFire)
	{
		const float Z = Floor2 + 12.f;
		Block(S[Balken], FVector(Hx + 48.f, 0, Z), FVector(100, Width * 0.94f, 16));
		Block(S[Balken], FVector(Hx + 94.f, 0, Z + 82.f), FVector(16, Width * 0.94f, 12));
		for (float Y = -Width * 0.47f + 8.f; Y <= Width * 0.47f; Y += 42.f)
		{
			Block(S[Tuer], FVector(Hx + 94.f, Y, Z + 42.f), FVector(8, 22, 72));
		}
		for (float Y = -Width * 0.45f; Y <= Width * 0.45f; Y += 26.f)
		{
			Bloom(S[Gruen], FVector(Hx + 100.f, Y + 9.f, Z + 92.f), 12.f);
			Bloom(S[Rot], FVector(Hx + 104.f, Y, Z + 97.f), 9.f);
		}
	}

	// ---- Dach: bei schmalen Häusern Giebel nach vorne, bei breiten Traufe nach vorne
	const bool bGableFront = Width <= 1300.f;
	const float Span = bGableFront ? Hy : Hx;   // halbe Breite quer zum First
	const float Long = bGableFront ? Hx : Hy;   // halbe Länge entlang des Firsts
	const float Rise = FMath::Clamp(Span * 0.62f, 210.f, 390.f);
	auto At = [&](float A, float B, float Z) { return bGableFront ? FVector(A, B, Z) : FVector(B, A, Z); };
	const float Slope = FMath::Atan2(Rise, Span);
	const float Eave = 62.f;
	const float Run = (Span + Eave) / FMath::Cos(Slope);
	const int32 Rows = 9;
	for (const float E : { -1.f, 1.f })
	{
		const float Deg = FMath::RadiansToDegrees(Slope);
		const FRotator Tilt = bGableFront ? FRotator(0.f, 0.f, E * Deg) : FRotator(-E * Deg, 0.f, 0.f);
		const FRotator Bent = bGableFront ? FRotator(0.f, 0.f, E * (Deg - 4.f)) : FRotator(-E * (Deg - 4.f), 0.f, 0.f);
		for (int32 i = 0; i < Rows; ++i) // Ziegelreihen, jede leicht über der unteren
		{
			const float D = (i + 0.5f) / Rows * Run;       // vom First nach unten
			const float B = E * D * FMath::Cos(Slope);
			const float Z = WallH + Rise - D * FMath::Sin(Slope) + 14.f;
			Block(S[Ziegel], At(0, B, Z), At(2.f * (Long + 58.f), Run / Rows + 10.f, 12.f), Bent);
		}
		// Stirnbretter an beiden Enden
		for (const float End : { -1.f, 1.f })
		{
			Block(S[Balken], At(End * (Long + 54.f), E * Run * 0.5f * FMath::Cos(Slope), WallH + Rise - Run * 0.5f * FMath::Sin(Slope) + 4.f), At(18.f, Run, 24.f), Tilt);
		}
	}
	Block(S[Balken], At(0, 0, WallH + Rise + 20.f), At(2.f * Long + 124.f, 26.f, 22.f));
	for (const float End : { -1.f, 1.f })
	{
		const float A = End * Long;
		const FVector N = At(End, 0, 0);
		Wedge(S[Putz], At(A, -Span, WallH), At(A, Span, WallH), At(A, 0, WallH + Rise), N);
		// Fachwerk im Giebel: Mittelpfosten und zwei Streben
		Block(S[Balken], At(A + End * 3.f, 0, WallH + Rise * 0.82f), At(8.f, 16.f, Rise * 0.34f));
		Block(S[Balken], At(A + End * 3.f, 0, WallH + Rise * 0.62f), At(8.f, Span * 0.76f, 16.f));
		for (const float E : { -1.f, 1.f })
		{
			const FVector From = At(A + End * 3.f, E * Span * 0.72f, WallH + 6.f);
			const FVector To = At(A + End * 3.f, E * Span * 0.36f, WallH + Rise * 0.62f);
			Block(S[Balken], (From + To) * 0.5f, FVector(9, 14, (To - From).Size()), FRotationMatrix::MakeFromZ(To - From).Rotator());
		}
		Window(At(A, 0, WallH + Rise * 0.3f), bGableFront ? (End > 0 ? 0.f : 180.f) : End * 90.f, 72.f, 84.f, false, true);
	}
	// breite Häuser bekommen zur Straße hin einen Zwerchgiebel
	if (!bGableFront)
	{
		const float W = 170.f, Z = WallH - 6.f, H = 190.f, Front = Hx + 16.f;
		Block(S[Putz], FVector(Hx - 60.f, 0, Z + 20.f), FVector(150, 2.f * W, 40));
		Wedge(S[Putz], FVector(Front, -W, Z + 40.f), FVector(Front, W, Z + 40.f), FVector(Front, 0, Z + H), FVector(1, 0, 0));
		const float A = FMath::Atan2(H - 40.f, W), Len = FMath::Sqrt(W * W + (H - 40.f) * (H - 40.f)) + 40.f;
		for (const float E : { -1.f, 1.f })
		{
			Block(S[Ziegel], FVector(Hx - 60.f, E * W * 0.5f, Z + 40.f + (H - 40.f) * 0.5f + 10.f), FVector(220, Len, 16), FRotator(0.f, 0.f, E * FMath::RadiansToDegrees(A)));
		}
		Window(FVector(Front, 0, Z + 80.f), 0.f, 58.f, 60.f, false, false);
	}
	// Kamin
	Block(S[SteinDunkel], At(-Long * 0.45f, Span * 0.5f, WallH + Rise * 0.5f + 90.f), FVector(62, 62, 170));
	Block(S[Balken], At(-Long * 0.45f, Span * 0.5f, WallH + Rise * 0.5f + 182.f), FVector(80, 80, 16));

	// ---- alles als ein Bauteil aufstellen, je Oberfläche ein Abschnitt
	const FLinearColor Walls[5] = { { 0.80f, 0.72f, 0.54f }, { 0.62f, 0.34f, 0.075f }, { 0.74f, 0.60f, 0.36f }, { 0.46f, 0.15f, 0.05f }, { 0.44f, 0.48f, 0.30f } };
	const FLinearColor Roofs[3] = { { 0.24f, 0.045f, 0.016f }, { 0.11f, 0.045f, 0.018f }, { 0.30f, 0.07f, 0.022f } };
	struct FLookOf { const TCHAR* Surface; FLinearColor Color; float Rough; };
	const FLookOf Looks[HausTeile] = {
		{ TEXT("Putz"), Walls[Tone], 0.85f },
		{ TEXT("Maserung"), FLinearColor(0.075f, 0.03f, 0.009f), 0.55f },
		{ TEXT("Maserung"), FLinearColor(0.23f, 0.095f, 0.022f), 0.5f },
		{ TEXT("Putz"), FLinearColor(0.022f, 0.115f, 0.032f), 0.55f },
		{ TEXT("Putz"), FLinearColor(0.72f, 0.68f, 0.56f), 0.6f },
		{ TEXT("Putz"), FLinearColor(0.012f, 0.028f, 0.065f), 0.08f },
		{ TEXT("Putz"), bReal ? FLinearColor(0.42f, 0.27f, 0.12f) : FLinearColor(1.f, 0.55f, 0.18f), bReal ? 0.08f : 0.4f },
		{ TEXT("Stein"), FLinearColor(0.36f, 0.28f, 0.18f), 0.8f },
		{ TEXT("Stein"), FLinearColor(0.20f, 0.155f, 0.10f), 0.8f },
		{ TEXT("Putz"), bReal ? FLinearColor(0.36f, 0.085f, 0.03f) : Roofs[(Look + Variant) % 3], 0.6f },
		{ TEXT("Putz"), FLinearColor(0.55f, 0.012f, 0.012f), 0.45f },
		{ TEXT("Putz"), FLinearColor(0.025f, 0.13f, 0.018f), 0.6f },
		{ TEXT("Putz"), FLinearColor(0.02f, 0.018f, 0.016f), 0.35f },
	};
	UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(House);
	House->SetRootComponent(Mesh);
	Mesh->SetWorldLocationAndRotation(Base, FRotator(0.f, Yaw, 0.f));
	Mesh->RegisterComponent();
	int32 Section = 0;
	for (int32 i = 0; i < HausTeile; ++i)
	{
		if (S[i].Verts.Num() == 0)
		{
			continue;
		}
		Mesh->CreateMeshSection_LinearColor(Section, S[i].Verts, S[i].Tris, S[i].Normals, TArray<FVector2D>(), TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false);
		// Musterhaus: echt wirkende Oberflächen mit Relief (zuerst nur am Wirtshaus zum Anschauen)
		const TCHAR* Real = !bReal ? nullptr
			: i == Ziegel ? TEXT("Dach") : i == Putz ? TEXT("Putz")
			: (i == Balken || i == Tuer || i == Laden) ? TEXT("Maserung")
			: (i == SteinHell || i == SteinDunkel) ? TEXT("Putz") : nullptr;
		const FString Family = Real ? TEXT("Echt") : TEXT("Farbe");
		const TCHAR* Surface = Real ? Real : Looks[i].Surface;
		const FString MatName = FString::Printf(TEXT("%s|%s|%s"), *Family, Surface, *Looks[i].Color.ToString());
		UMaterialInstanceDynamic*& Mid = HouseMaterials.FindOrAdd(MatName);
		if (!Mid)
		{
			const FString Path = FString::Printf(TEXT("/Game/Umgebung/MI_STB%s_%s.MI_STB%s_%s"), *Family, Surface, *Family, Surface);
			if (UMaterialInterface* Parent = LoadObject<UMaterialInterface>(nullptr, *Path))
			{
				Mid = UMaterialInstanceDynamic::Create(Parent, this);
				Mid->SetVectorParameterValue(TEXT("Color"), Looks[i].Color);
				if (!Real) { Mid->SetScalarParameterValue(TEXT("Rough"), Looks[i].Rough); }
				LookAssets.Add(Mid);
				if (i == Licht)
				{
					Mid->SetScalarParameterValue(TEXT("Glow"), 0.6f);
					HouseGlow.Add(Mid);
				}
			}
		}
		Mesh->SetMaterial(Section++, Mid);
	}
	if (bSolid) // unsichtbarer Klotz: niemand geht oder fährt durch die Mauern
	{
		if (AActor* Wall = STBShapes::BoxRot(World, Base + FVector(0, 0, WallH * 0.5f), FVector(Depth, Width, WallH), FRotator(0.f, Yaw, 0.f), FLinearColor::White, true))
		{
			Wall->SetActorHiddenInGame(true);
			Wall->AttachToActor(House, FAttachmentTransformRules::KeepWorldTransform);
			Wall->SetOwner(House);
			House->OnDestroyed.AddUniqueDynamic(this, &ASTBGameMode::DropHouseWall);
		}
	}
	if (OutSpawned)
	{
		*OutSpawned = House;
	}
	return true;
}

void ASTBGameMode::DropHouseWall(AActor* House)
{
	TArray<AActor*> Attached;
	House->GetAttachedActors(Attached);
	for (AActor* Wall : Attached)
	{
		Wall->Destroy();
	}
}

UMaterialInterface* ASTBGameMode::FarbMat(const TCHAR* Surface, const FLinearColor& Color, float Rough, float Glow)
{
	UMaterialInstanceDynamic*& Mid = HouseMaterials.FindOrAdd(FString::Printf(TEXT("R|%s|%s|%.2f|%.2f"), Surface, *Color.ToString(), Rough, Glow));
	if (!Mid)
	{
		const FString Path = FString::Printf(TEXT("/Game/Umgebung/MI_STBFarbe_%s.MI_STBFarbe_%s"), Surface, Surface);
		if (UMaterialInterface* Parent = LoadObject<UMaterialInterface>(nullptr, *Path))
		{
			Mid = UMaterialInstanceDynamic::Create(Parent, this);
			Mid->SetVectorParameterValue(TEXT("Color"), Color);
			Mid->SetScalarParameterValue(TEXT("Rough"), Rough);
			Mid->SetScalarParameterValue(TEXT("Glow"), Glow);
			LookAssets.Add(Mid);
		}
	}
	return Mid;
}