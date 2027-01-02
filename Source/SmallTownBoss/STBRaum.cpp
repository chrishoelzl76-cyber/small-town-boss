// Innenräume im Stil der Wirtsstube
#include "STBRaum.h"
#include "STBGameMode.h"

#include "Engine/World.h"

namespace
{
	const FLinearColor DunkelHolz(0.085f, 0.033f, 0.012f);
	const FLinearColor Dielen(0.20f, 0.085f, 0.028f);
	const FLinearColor Holz(0.28f, 0.125f, 0.04f);
	const FLinearColor Eisen(0.025f, 0.022f, 0.02f);
	const FLinearColor Messing(0.45f, 0.27f, 0.06f);
	const FLinearColor Leinen(0.72f, 0.66f, 0.52f);

	bool IsWood(const FLinearColor& C)
	{
		return C.R < 0.62f && C.R > C.G * 1.4f && C.G > C.B * 1.5f;
	}
}

FSTBShape& FSTBRaum::In(const TCHAR* Surface, const FLinearColor& Color, float Rough, float Glow)
{
	TSharedPtr<FTeil>& Zeiger = Parts.FindOrAdd(FString::Printf(TEXT("%s|%s|%.1f"), Surface, *Color.ToString(), Glow));
	if (!Zeiger)
	{
		Zeiger = MakeShared<FTeil>();
	}
	FTeil& Teil = *Zeiger;
	Teil.Surface = Surface;
	Teil.Color = Color;
	Teil.Rough = Rough;
	Teil.Glow = Glow;
	return Teil.Shape;
}

void FSTBRaum::Box(float X, float Y, float Z, const FVector& Size, const FLinearColor& Color)
{
	const float Bevel = FMath::Min(9.f, static_cast<float>(Size.GetMin()) * 0.3f);
	In(IsWood(Color) ? TEXT("Maserung") : TEXT("Putz"), Color).RoundBox(FVector(X, Y, Z), Size, Bevel);
}

void FSTBRaum::Cyl(float X, float Y, float Z, const FVector& Size, const FLinearColor& Color)
{
	const float H = Size.Z * 0.5f, B = FMath::Min(5.f, H * 0.4f);
	In(IsWood(Color) ? TEXT("Maserung") : TEXT("Putz"), Color).Lathe(FVector(X, Y, Z),
		{ {0.f, -H}, {50.f - B, -H}, {50.f, -H + B}, {50.f, H - B}, {50.f - B, H}, {0.f, H} }, 20, FVector(Size.X / 100.f, Size.Y / 100.f, 1.f));
}

void FSTBRaum::Shell(float MinX, float MaxX, float HalfY, float Height, const FLinearColor& Floor, const FLinearColor& Wall, bool bPlanks, const FSTBStil& Stil)
{
	const float Len = MaxX - MinX, Mid = (MaxX + MinX) * 0.5f;
	// ---- Boden: Dielen in drei Tönen oder Steinfliesen
	In(TEXT("Putz"), Floor * 0.25f).RoundBox(FVector(Mid, 0, -3), FVector(Len, HalfY * 2.f, 6), 1.f);
	FRandomStream Rand(static_cast<int32>(At.Y));
	const float Platz = Stil.bSteinboden ? 86.f : Len > 1500.f ? 96.f : 58.f; // große Hallen: größere Fliesen (weniger Teile)
	const float StepY = bPlanks ? 44.f : Platz, StepX = bPlanks ? 260.f : Platz;
	int32 Row = 0;
	for (float Y = -HalfY; Y < HalfY - 5.f; Y += StepY, ++Row)
	{
		const float W = FMath::Min(StepY, HalfY - Y);
		for (float X = MinX - (bPlanks ? Rand.FRandRange(0.f, StepX) : 0.f); X < MaxX - 5.f; X += StepX)
		{
			const float From = FMath::Max(X, MinX), To = FMath::Min(X + StepX, MaxX);
			const int32 Tone = bPlanks ? Rand.RandRange(0, 2) : (Row + static_cast<int32>((X - MinX) / StepX)) & 1;
			const float F = bPlanks ? 0.82f + Tone * 0.2f : 0.85f + Tone * 0.25f;
			const FLinearColor Platte = !bPlanks && Tone == 1 && Stil.Boden2.A > 0.f ? Stil.Boden2 : Floor * F;
			In(bPlanks ? TEXT("Maserung") : Stil.bSteinboden ? TEXT("Stein") : TEXT("Putz"), Platte, bPlanks ? 0.45f : Stil.bSteinboden ? 0.6f : 0.2f).RoundBox(FVector((From + To) * 0.5f, Y + W * 0.5f, 1.f), FVector(To - From - 2.f, W - 2.f, 5.f), 1.5f);
		}
	}
	// ---- Wände, Holzvertäfelung unten, Fachwerk, Deckenbalken
	const FVector Walls[4][2] = {
		{ { MaxX, 0, Height * 0.5f }, { 10, HalfY * 2.f, Height } }, { { MinX, 0, Height * 0.5f }, { 10, HalfY * 2.f, Height } },
		{ { Mid, -HalfY, Height * 0.5f }, { Len, 10, Height } }, { { Mid, HalfY, Height * 0.5f }, { Len, 10, Height } } };
	for (const auto& W : Walls)
	{
		// warmer Kalkputz wie in der Wirtsstube
		In(TEXT("Putz"), Wall * FLinearColor(0.92f, 0.78f, 0.56f), 0.9f).RoundBox(W[0], W[1], 1.f);
	}
	// Decke: Bretter oder heller Putz
	if (Stil.bHolzdecke)
	{
		int32 Board = 0;
		for (float Y = -HalfY; Y < HalfY - 5.f; Y += 50.f, ++Board)
		{
			const float W = FMath::Min(50.f, HalfY - Y);
			In(TEXT("Maserung"), Holz * (0.62f + (Board % 3) * 0.1f), 0.75f).RoundBox(FVector(Mid, Y + W * 0.5f, Height + 2.f), FVector(Len, W - 1.5f, 8), 1.5f);
		}
	}
	else
	{
		In(TEXT("Putz"), FLinearColor(0.55f, 0.52f, 0.46f), 0.95f).RoundBox(FVector(Mid, 0, Height + 2.f), FVector(Len, HalfY * 2.f, 8), 1.f);
	}
	// Rückwand über der Vertäfelung
	FRandomStream Stein(static_cast<int32>(At.Y) + 7);
	const float Fuss = 114.f, Kopf = Height - 24.f;
	auto Reihen = [&](const TCHAR* Surface, float ReiheH, float MinW, float MaxW, float Fuge, float Rund, float Rough, float Streuung)
	{
		int32 Reihe = 0;
		for (float Z = Fuss; Z < Kopf - 6.f; Z += ReiheH, ++Reihe)
		{
			const float H = FMath::Min(ReiheH, Kopf - Z);
			for (float Y = -HalfY + 12.f - (Reihe % 2) * MinW * 0.5f; Y < HalfY - 16.f;)
			{
				const float W = Stein.FRandRange(MinW, MaxW);
				const float Von = FMath::Max(Y, -HalfY + 12.f), Bis = FMath::Min(Y + W, HalfY - 12.f);
				Y += W;
				if (Bis - Von > Fuge * 2.f)
				{
					// drei Farbtöne, damit wenige Bauteile entstehen
					In(Surface, Stil.RueckFarbe * (1.f - Streuung + Stein.RandRange(0, 2) * Streuung), Rough).RoundBox(FVector(MaxX - 6.f, (Von + Bis) * 0.5f, Z + H * 0.5f), FVector(9, Bis - Von - Fuge, H - Fuge), Rund);
				}
			}
		}
	};
	switch (Stil.Rueckwand)
	{
	case FSTBStil::Bruchstein: Reihen(TEXT("Stein"), 34.f, 40.f, 92.f, 2.f, 13.f, 0.9f, 0.28f); break;
	case FSTBStil::Ziegel:     Reihen(TEXT("Stein"), 22.f, 52.f, 52.f, 3.f, 2.f, 0.9f, 0.22f); break;
	case FSTBStil::Kacheln:    Reihen(TEXT("Putz"), 30.f, 30.f, 30.f, 2.f, 2.f, 0.18f, 0.04f); break;
	case FSTBStil::Bretter:
		for (float Y = -HalfY + 14.f; Y < HalfY - 20.f; Y += 30.f)
		{
			In(TEXT("Maserung"), Stil.RueckFarbe * (0.85f + Stein.RandRange(0, 2) * 0.16f), 0.8f).RoundBox(FVector(MaxX - 6.f, Y + 14.f, (Fuss + Kopf) * 0.5f), FVector(9, 27, Kopf - Fuss), 2.f);
		}
		break;
	case FSTBStil::Kassetten:
		In(TEXT("Maserung"), Stil.RueckFarbe, 0.4f).RoundBox(FVector(MaxX - 5.f, 0, (Fuss + Kopf) * 0.5f), FVector(7, HalfY * 2.f - 20.f, Kopf - Fuss), 2.f);
		for (float Y = -HalfY + 80.f; Y < HalfY - 40.f; Y += 118.f)
		{
			In(TEXT("Maserung"), Stil.RueckFarbe * 1.5f, 0.35f).RoundBox(FVector(MaxX - 10.f, Y, (Fuss + Kopf) * 0.5f), FVector(6, 92, Kopf - Fuss - 30.f), 4.f);
			In(TEXT("Maserung"), Stil.RueckFarbe, 0.4f).RoundBox(FVector(MaxX - 13.f, Y, (Fuss + Kopf) * 0.5f), FVector(5, 64, Kopf - Fuss - 62.f), 3.f);
		}
		break;
	case FSTBStil::Streifen:
		In(TEXT("Stoff"), Stil.RueckFarbe, 0.95f).RoundBox(FVector(MaxX - 5.f, 0, (Fuss + Kopf) * 0.5f), FVector(6, HalfY * 2.f - 20.f, Kopf - Fuss), 1.f);
		for (float Y = -HalfY + 40.f; Y < HalfY - 20.f; Y += 56.f)
		{
			In(TEXT("Stoff"), Stil.RueckFarbe * 1.7f, 0.9f).RoundBox(FVector(MaxX - 8.5f, Y, (Fuss + Kopf) * 0.5f), FVector(2, 20, Kopf - Fuss), 0.5f);
		}
		break;
	}
	// Licht
	if (Stil.Licht == FSTBStil::Kerzenrad)
	{
		const FVector Rad(20.f, 0.f, Height - 62.f);
		TArray<FVector> Reif;
		for (int32 i = 0; i <= 24; ++i)
		{
			const float A = i / 24.f * 2.f * PI;
			Reif.Add(Rad + FVector(FMath::Cos(A) * 72.f, FMath::Sin(A) * 72.f, 0.f));
		}
		In(TEXT("Putz"), Eisen, 0.35f).Tube(Reif, 4.f);
		for (int32 i = 0; i < 8; ++i)
		{
			const FVector Kerze = Reif[i * 3];
			In(TEXT("Putz"), Leinen, 0.5f).Lathe(Kerze, { {0, 0}, {4, 0}, {4, 18}, {0, 18} }, 8);
			In(TEXT("Putz"), FLinearColor(1.f, 0.55f, 0.16f), 0.4f, 4.f).Blob(Kerze + FVector(0.f, 0.f, 24.f), FVector(3.f, 3.f, 7.f));
			if (i % 2 == 0)
			{
				In(TEXT("Putz"), Eisen, 0.35f).Tube({ Kerze, Rad + FVector(0.f, 0.f, 58.f) }, 1.5f);
			}
		}
	}
	else if (Stil.Licht == FSTBStil::Haengelampen)
	{
		for (const float Y : { -190.f, 0.f, 190.f })
		{
			const FVector Lampe(20.f, Y, Height - 72.f);
			In(TEXT("Putz"), Eisen, 0.35f).Tube({ Lampe + FVector(0.f, 0.f, 26.f), Lampe + FVector(0.f, 0.f, 70.f) }, 2.f);
			In(TEXT("Putz"), Stil.Schirm, 0.25f).Lathe(Lampe, { {34, 0}, {30, 12}, {18, 24}, {6, 28}, {0, 28} }, 20);
			In(TEXT("Putz"), FLinearColor(1.f, 0.7f, 0.35f), 0.4f, 3.f).Blob(Lampe + FVector(0.f, 0.f, 2.f), FVector(13.f, 13.f, 9.f));
		}
	}
	else
	{
		for (const float X : { Mid - Len * 0.2f, Mid + Len * 0.2f })
		{
			for (const float Y : { -HalfY * 0.43f, HalfY * 0.43f })
			{
				In(TEXT("Putz"), FLinearColor(0.8f, 0.82f, 0.85f), 0.4f).RoundBox(FVector(X, Y, Height - 6.f), FVector(116, 66, 10), 3.f);
				In(TEXT("Putz"), FLinearColor(1.f, 0.95f, 0.85f), 0.4f, 1.6f).RoundBox(FVector(X, Y, Height - 12.f), FVector(102, 52, 3), 1.f);
			}
		}
	}
	for (float X = MinX + 130.f; X < MaxX - 60.f; X += 230.f)
	{
		if (Stil.bBalken)
		{
			In(TEXT("Maserung"), DunkelHolz).RoundBox(FVector(X, 0, Height - 12.f), FVector(24, HalfY * 2.f, 24), 4.f);
		}
	}
	for (const float S : { -1.f, 1.f })
	{
		const float Y = S * (HalfY - 8.f);
		for (float X = MinX + 8.f; Stil.bBalken && X <= MaxX - 8.f; X += (Len - 16.f) / FMath::CeilToInt(Len / 260.f))
		{
			In(TEXT("Maserung"), DunkelHolz).RoundBox(FVector(X, Y, Height * 0.5f), FVector(16, 8, Height), 2.f);
		}
		In(TEXT("Maserung"), DunkelHolz).RoundBox(FVector(Mid, Y, Height - 14.f), FVector(Len, 10, 18), 2.f);
		In(TEXT("Maserung"), DunkelHolz).RoundBox(FVector(Mid, Y - S * 3.f, 108.f), FVector(Len, 12, 10), 2.f);
		for (float X = MinX + 18.f; X < MaxX - 10.f; X += 38.f)
		{
			In(TEXT("Maserung"), Stil.Vertaefelung).RoundBox(FVector(X, Y - S * 1.f, 55.f), FVector(34, 8, 100), 3.f);
		}
	}
	for (float Y = -HalfY + 20.f; Y < HalfY - 10.f; Y += 38.f)
	{
		In(TEXT("Maserung"), Stil.Vertaefelung).RoundBox(FVector(MaxX - 8.f, Y, 55.f), FVector(8, 34, 100), 3.f);
	}
	In(TEXT("Maserung"), DunkelHolz).RoundBox(FVector(MaxX - 10.f, 0, 108), FVector(12, HalfY * 2.f, 10), 2.f);
	// ---- Fenster mit Tageslicht, Sprossen, Vorhängen
	for (const float S : { -1.f, 1.f })
	{
		for (float X = Mid - 130.f; X <= Mid + 131.f; X += 260.f)
		{
			const float Y = S * (HalfY - 12.f);
			In(TEXT("Putz"), FLinearColor(0.30f, 0.52f, 0.72f), 0.2f, 0.55f).RoundBox(FVector(X, Y + S * 3.f, 190), FVector(140, 4, 110), 1.f);
			for (const float E : { -70.f, 0.f, 70.f })
			{
				In(TEXT("Maserung"), DunkelHolz).RoundBox(FVector(X + E, Y, 190), FVector(E == 0.f ? 6 : 12, 8, 118), 2.f);
			}
			for (const float E : { -55.f, 0.f, 55.f })
			{
				In(TEXT("Maserung"), DunkelHolz).RoundBox(FVector(X, Y, 190 + E), FVector(152, 8, E == 0.f ? 6 : 12), 2.f);
			}
			if (Stil.bVorhang)
			{
				In(TEXT("Stoff"), Stil.Vorhang, 0.9f).Tube({ { X - 92.f, Y - S * 12.f, 256.f }, { X + 92.f, Y - S * 12.f, 256.f } }, 3.f);
				for (const float E : { -1.f, 1.f })
				{
					for (int32 Fold = 0; Fold < 3; ++Fold)
					{
						In(TEXT("Stoff"), Stil.Vorhang, 0.9f).Blob(FVector(X + E * (62.f + Fold * 11.f), Y - S * 12.f, 190.f), FVector(8, 6, 66));
					}
				}
			}
		}
	}
	// ---- Tür
	In(TEXT("Maserung"), DunkelHolz).RoundBox(FVector(MinX + 7.f, 0, 120), FVector(10, 146, 240), 3.f);
	for (int32 i = 0; i < 5; ++i)
	{
		In(TEXT("Maserung"), Dielen).RoundBox(FVector(MinX + 12.f, -48.f + i * 24.f, 112), FVector(8, 22, 222), 3.f);
	}
	In(TEXT("Putz"), Messing, 0.25f).Blob(FVector(MinX + 22.f, 44.f, 108.f), FVector(7, 7, 7));
	// ---- Wandlampen
	for (const float S : { -1.f, 1.f })
	{
		const float Y = S * (HalfY - 20.f);
		for (const float X : { MinX + 70.f, MaxX - 70.f })
		{
			In(TEXT("Putz"), Eisen, 0.35f).Tube({ { X, Y + S * 14.f, 215.f }, { X, Y, 215.f }, { X, Y - S * 4.f, 225.f } }, 3.f);
			In(TEXT("Putz"), FLinearColor(1.f, 0.62f, 0.24f), 0.4f, 3.f).Blob(FVector(X, Y - S * 4.f, 240.f), FVector(9, 9, 13));
			In(TEXT("Putz"), Eisen, 0.35f).Lathe(FVector(X, Y - S * 4.f, 252.f), { {13, 0}, {0, 10} }, 10);
		}
	}
}

void FSTBRaum::Shelf(const FVector& Foot, float Yaw, float Width, float Height, EWare Ware, int32 Seed)
{
	const FRotator R(0.f, Yaw, 0.f);
	auto P = [&](float Out, float Side, float Up) { return Foot + R.RotateVector(FVector(Out, Side, Up)); };
	for (const float E : { -1.f, 1.f })
	{
		In(TEXT("Maserung"), DunkelHolz).RoundBox(P(0, E * Width * 0.5f, Height * 0.5f), FVector(46, 10, Height), 3.f, R);
	}
	In(TEXT("Maserung"), DunkelHolz).RoundBox(P(-20, 0, Height * 0.5f), FVector(6, Width, Height), 2.f, R);
	FRandomStream Rand(Seed);
	// gedeckte Naturfarben statt Spielzeugbunt
	const FLinearColor Colors[5] = { { 0.28f, 0.07f, 0.035f }, { 0.42f, 0.24f, 0.06f }, { 0.09f, 0.14f, 0.05f }, { 0.07f, 0.11f, 0.18f }, { 0.50f, 0.42f, 0.28f } };
	const int32 Boards = FMath::Max(2, static_cast<int32>(Height / 58.f));
	for (int32 b = 0; b <= Boards; ++b)
	{
		const float Z = 8.f + b * (Height - 16.f) / Boards;
		In(TEXT("Maserung"), Holz).RoundBox(P(0, 0, Z), FVector(48, Width, 7), 2.f, R);
		if (b == Boards)
		{
			break;
		}
		for (float Side = -Width * 0.5f + 22.f; Side < Width * 0.5f - 18.f;)
		{
			const FLinearColor C = Colors[Rand.RandRange(0, 4)];
			const float H = Rand.FRandRange(22.f, 34.f), Base = Z + 4.f;
			float Step = 26.f;
			switch (Ware)
			{
			case Glaeser:
				In(TEXT("Putz"), C, 0.1f).Lathe(P(0, Side, Base), { {0, 0}, {10, 1}, {11, 6}, {11, H * 0.7f}, {7, H * 0.82f}, {0, H * 0.82f} }, 10);
				In(TEXT("Putz"), Messing, 0.3f).Lathe(P(0, Side, Base + H * 0.8f), { {0, 0}, {8, 0}, {8, 5}, {0, 6} }, 10);
				break;
			case Flaschen:
				In(TEXT("Putz"), C * 0.6f, 0.08f).Lathe(P(0, Side, Base), { {0, 0}, {7, 1}, {8, 6}, {8, H * 0.62f}, {3, H * 0.82f}, {3, H + 4.f}, {0, H + 4.f} }, 10);
				Step = 20.f;
				break;
			case Brote:
				In(TEXT("Putz"), FLinearColor(0.42f, 0.19f, 0.04f) * Rand.FRandRange(0.7f, 1.3f), 0.7f).Blob(P(2, Side + 8.f, Base + 10.f), FVector(16, 20, 11), R);
				Step = 46.f;
				break;
			case Schachteln:
				In(TEXT("Putz"), C).RoundBox(P(2, Side, Base + H * 0.5f), FVector(26, 20, H), 2.f, R);
				Step = 24.f;
				break;
			case Buecher:
				In(TEXT("Stoff"), C * 0.7f, 0.7f).RoundBox(P(0, Side, Base + H * 0.6f), FVector(30, 8, H * 1.2f), 1.5f, R);
				Step = Rand.FRand() < 0.1f ? 30.f : 10.f;
				break;
			case Dosen:
				In(TEXT("Putz"), C, 0.25f).Lathe(P(2, Side, Base), { {0, 0}, {10, 0}, {10, 22}, {0, 22} }, 10);
				In(TEXT("Putz"), Leinen, 0.6f).Lathe(P(2, Side, Base + 7.f), { {10.4f, 0}, {10.4f, 9} }, 10);
				Step = 23.f;
				break;
			case Vasen:
				In(TEXT("Putz"), C, 0.15f).Lathe(P(0, Side + 6.f, Base), { {0, 0}, {9, 1}, {14, H * 0.35f}, {6, H * 0.75f}, {8, H}, {0, H} }, 12);
				Step = 40.f;
				break;
			}
			Side += Step;
		}
	}
}

void FSTBRaum::Plant(float X, float Y)
{
	In(TEXT("Putz"), FLinearColor(0.28f, 0.09f, 0.035f), 0.75f).Lathe(FVector(X, Y, 3), { {0, 0}, {18, 0}, {25, 42}, {28, 44}, {28, 50}, {0, 50} }, 14);
	// Zimmerpflanze mit einzelnen Blättern an Stielen (statt Kugeln)
	FRandomStream Rand(static_cast<int32>(X * 7.f + Y));
	FSTBShape& Stiel = In(TEXT("Putz"), FLinearColor(0.05f, 0.10f, 0.02f), 0.8f);
	for (int32 s = 0; s < 11; ++s)
	{
		const float Dreh = s * 137.5f, Neig = Rand.FRandRange(0.15f, 0.75f), Lang = Rand.FRandRange(48.f, 82.f);
		const FVector Aus = FRotator(0.f, Dreh, 0.f).Vector();
		const FVector Fuss(X, Y, 50.f), Mitte = Fuss + Aus * (Lang * Neig * 0.35f) + FVector(0, 0, Lang * 0.65f), Spitze = Fuss + Aus * (Lang * Neig) + FVector(0, 0, Lang * (1.1f - Neig * 0.5f));
		Stiel.Tube({ Fuss, Mitte, Spitze }, 1.1f, 5);
		FSTBShape& Blatt = In(TEXT("Putz"), FLinearColor(0.035f, 0.15f, 0.025f) * (0.75f + (s % 3) * 0.3f), 0.45f);
		for (int32 k = 0; k < 5; ++k)
		{
			const float T = 0.35f + k * 0.16f;
			const FVector Punkt = T < 0.65f ? FMath::Lerp(Fuss, Mitte, T / 0.65f) : FMath::Lerp(Mitte, Spitze, (T - 0.65f) / 0.35f);
			const float Seite = k % 2 ? 58.f : -58.f, Gross = 12.f - k * 0.8f;
			const FRotator Lage(Rand.FRandRange(-10.f, 35.f), Dreh + (k == 4 ? 0.f : Seite), Rand.FRandRange(-22.f, 22.f));
			Blatt.Blob(Punkt + Lage.Vector() * Gross, FVector(Gross, Gross * 0.52f, 0.9f), Lage);
		}
	}
}

void FSTBRaum::Rug(float X, float Y, float SizeX, float SizeY, const FLinearColor& Color)
{
	In(TEXT("Stoff"), Color, 0.95f).RoundBox(FVector(X, Y, 4.f), FVector(SizeX, SizeY, 3), 1.f);
	In(TEXT("Stoff"), Leinen, 0.95f).RoundBox(FVector(X, Y, 4.6f), FVector(SizeX - 34.f, SizeY - 34.f, 3), 1.f);
	In(TEXT("Stoff"), Color, 0.95f).RoundBox(FVector(X, Y, 5.2f), FVector(SizeX - 52.f, SizeY - 52.f, 3), 1.f);
}

void FSTBRaum::Picture(const FVector& Center, float Yaw, float W, float H, const FLinearColor& Color)
{
	const FRotator R(0.f, Yaw, 0.f);
	auto P = [&](float Out, float Side, float Up) { return Center + R.RotateVector(FVector(Out, Side, Up)); };
	In(TEXT("Maserung"), DunkelHolz).RoundBox(Center, FVector(5, W + 14.f, H + 14.f), 2.f, R);
	In(TEXT("Putz"), Color, 0.7f).RoundBox(P(3, 0, 0), FVector(3, W, H), 1.f, R);
	// kleine Berglandschaft
	In(TEXT("Putz"), FLinearColor(0.10f, 0.16f, 0.22f), 0.8f).Blob(P(4, -W * 0.18f, -H * 0.2f), FVector(2, W * 0.3f, H * 0.3f), R);
	In(TEXT("Putz"), FLinearColor(0.06f, 0.18f, 0.05f), 0.8f).Blob(P(5, W * 0.2f, -H * 0.32f), FVector(2, W * 0.28f, H * 0.18f), R);
}

void FSTBRaum::Clock(const FVector& Center, float Yaw)
{
	const FRotator R(0.f, Yaw, 0.f);
	auto P = [&](float Out, float Side, float Up) { return Center + R.RotateVector(FVector(Out, Side, Up)); };
	In(TEXT("Maserung"), DunkelHolz).Blob(Center, FVector(6, 30, 30), R);
	In(TEXT("Putz"), Leinen, 0.5f).Blob(P(3, 0, 0), FVector(5, 24, 24), R);
	In(TEXT("Putz"), Eisen, 0.3f).RoundBox(P(9, 0, 7), FVector(2, 3, 16), 1.f, R);
	In(TEXT("Putz"), Eisen, 0.3f).RoundBox(P(9, 5, 0), FVector(2, 12, 3), 1.f, R);
}

void FSTBRaum::Chair(float X, float Y, float Yaw, const FLinearColor& Seat)
{
	// Wirtshaussessel: gedrechselte Beine, runder Sitz, gebogene Lehne
	const FRotator R(0.f, Yaw, 0.f);
	auto P = [&](float Out, float Side, float Up) { return FVector(X, Y, 0) + R.RotateVector(FVector(Out, Side, Up)); };
	FSTBShape& Dunkel = In(TEXT("Maserung"), DunkelHolz, 0.45f);
	for (const float A : { -1.f, 1.f })
	{
		for (const float B : { -1.f, 1.f })
		{
			Dunkel.Tube({ P(A * 20.f, B * 20.f, 3.f), P(A * 16.f, B * 16.f, 47.f) }, 3.2f);
		}
		Dunkel.Tube({ P(A * 18.f, -18.f, 18.f), P(A * 18.f, 18.f, 18.f) }, 1.8f);
	}
	In(TEXT("Maserung"), Holz, 0.4f).Lathe(P(0, 0, 45.f), { {0, 0}, {21, 0}, {25, 3}, {24, 6}, {0, 6} }, 24);
	In(TEXT("Stoff"), Seat, 0.9f).Blob(P(0, 0, 52.f), FVector(20, 20, 4.5f), R);
	// Lehne: zwei geschwungene Holme, Bogen oben, Mittelsprosse
	for (const float B : { -1.f, 1.f })
	{
		Dunkel.Tube({ P(-18.f, B * 17.f, 48.f), P(-22.f, B * 18.f, 70.f), P(-26.f, B * 17.f, 92.f) }, 3.f);
	}
	TArray<FVector> Bogen;
	for (int32 k = 0; k <= 8; ++k)
	{
		const float T = k / 8.f * 2.f - 1.f;
		Bogen.Add(P(-26.f - 4.f * (1.f - T * T), T * 17.f, 92.f + 9.f * (1.f - T * T)));
	}
	Dunkel.Tube(Bogen, 3.4f);
	Dunkel.Tube({ P(-21.f, 0.f, 50.f), P(-26.f, 0.f, 76.f), P(-29.f, 0.f, 99.f) }, 2.6f);
}

void FSTBRaum::Sofa(float X, float Y, float Yaw, float Length, const FLinearColor& Color)
{
	const FRotator R(0.f, Yaw, 0.f);
	auto P = [&](float Out, float Side, float Up) { return FVector(X, Y, 0) + R.RotateVector(FVector(Out, Side, Up)); };
	FSTBShape& Polster = In(TEXT("Stoff"), Color, 0.92f);
	for (const float A : { -24.f, 24.f })
	{
		for (const float B : { -1.f, 1.f })
		{
			In(TEXT("Maserung"), DunkelHolz).Lathe(P(A, B * (Length * 0.5f - 12.f), 2.f), { {0, 0}, {3, 0}, {5, 13}, {0, 13} }, 10);
		}
	}
	Polster.RoundBox(P(0, 0, 26.f), FVector(66, Length, 24), 9.f, R);
	const int32 Sitze = FMath::Max(1, FMath::RoundToInt((Length - 30.f) / 70.f));
	const float W = (Length - 30.f) / Sitze;
	for (int32 i = 0; i < Sitze; ++i)
	{
		const float Side = -(Length - 30.f) * 0.5f + W * (i + 0.5f);
		Polster.RoundBox(P(5, Side, 44.f), FVector(54, W - 2.f, 17), 8.f, R);
		Polster.RoundBox(P(-23, Side, 70.f), FVector(20, W - 3.f, 44), 10.f, R);
	}
	for (const float B : { -1.f, 1.f })
	{
		Polster.RoundBox(P(0, B * (Length * 0.5f - 8.f), 42.f), FVector(66, 17, 30), 8.f, R);
		Polster.Tube({ P(-30.f, B * (Length * 0.5f - 8.f), 58.f), P(30.f, B * (Length * 0.5f - 8.f), 58.f) }, 10.f);
		Polster.Blob(P(31.f, B * (Length * 0.5f - 8.f), 58.f), FVector(4, 10, 10), R);
	}
}

void FSTBRaum::Crate(float X, float Y, float Z, const FLinearColor& Fruit)
{
	for (const float S : { -1.f, 1.f })
	{
		for (const float H : { 7.f, 22.f })
		{
			In(TEXT("Maserung"), Holz).RoundBox(FVector(X + S * 30.f, Y, Z + H), FVector(5, 66, 11), 1.5f);
			In(TEXT("Maserung"), Holz).RoundBox(FVector(X, Y + S * 32.f, Z + H), FVector(60, 5, 11), 1.5f);
		}
	}
	FRandomStream Rand(static_cast<int32>(X + Y * 3.f));
	for (float A = -18.f; A <= 19.f; A += 18.f)
	{
		for (float B = -21.f; B <= 22.f; B += 14.f)
		{
			In(TEXT("Putz"), Fruit * Rand.FRandRange(0.75f, 1.25f), 0.25f).Blob(FVector(X + A, Y + B, Z + 27.f + Rand.FRandRange(-2.f, 3.f)), FVector(8, 8, 7.5f));
		}
	}
}

void FSTBRaum::Counter(float X, float Y, float Length, const FLinearColor& Accent)
{
	In(TEXT("Maserung"), DunkelHolz).RoundBox(FVector(X, Y, 50), FVector(72, Length, 94), 4.f);
	const int32 Fields = FMath::Max(1, FMath::RoundToInt(Length / 82.f));
	const float W = Length / Fields;
	for (int32 i = 0; i < Fields; ++i)
	{
		const float CY = Y - Length * 0.5f + W * (i + 0.5f);
		In(TEXT("Maserung"), Holz).RoundBox(FVector(X - 38.f, CY, 48), FVector(6, W - 16.f, 66), 3.f);
		In(TEXT("Stoff"), Accent * 0.5f, 0.85f).RoundBox(FVector(X - 42.f, CY, 48), FVector(4, W - 34.f, 44), 1.5f);
		In(TEXT("Maserung"), DunkelHolz).RoundBox(FVector(X - 44.f, CY, 48), FVector(3, 6, 44), 1.f);
	}
	In(TEXT("Maserung"), Holz * 1.5f, 0.35f).RoundBox(FVector(X - 4.f, Y, 102), FVector(94, Length + 20.f, 10), 4.f);
	In(TEXT("Putz"), Messing, 0.25f).Tube({ { X - 46.f, Y - Length * 0.5f, 18.f }, { X - 46.f, Y + Length * 0.5f, 18.f } }, 4.f);
}

void FSTBRaum::Table(float X, float Y, float Radius, float Height)
{
	In(TEXT("Putz"), Eisen, 0.35f).Lathe(FVector(X, Y, 3), { {0, 0}, {Radius * 0.55f, 0}, {Radius * 0.5f, 6}, {6, 12}, {6, Height - 6.f}, {0, Height - 6.f} });
	In(TEXT("Maserung"), Holz * 1.3f, 0.4f).Lathe(FVector(X, Y, Height - 6.f), { {0, 0}, {Radius, 0}, {Radius + 2.f, 5}, {Radius, 9}, {0, 9} }, 24);
	In(TEXT("Putz"), Leinen, 0.2f).Lathe(FVector(X + 8.f, Y - 6.f, Height + 3.f), { {0, 0}, {6, 0}, {7, 12}, {0, 11} }, 10);
}

void FSTBRaum::Spawn(ASTBGameMode* Mode, TArray<TWeakObjectPtr<AActor>>* Made) const
{
	for (const TPair<FString, TSharedPtr<FTeil>>& Pair : Parts)
	{
		const FTeil& T = *Pair.Value;
		AActor* Actor = T.Shape.Spawn(Mode->GetWorld(), At, Mode->FarbMat(*T.Surface, T.Color, T.Rough, T.Glow));
		if (Made && Actor) { Made->Add(Actor); }
	}
}

TArray<FSTBRect> FSTBRaum::Blockers() const
{
	// alles zwischen Knöchel und Brust in ein Raster eintragen, Zeilen zu Rechtecken zusammenfassen
	const float Cell = 20.f, Margin = 14.f;
	TSet<FIntPoint> Taken;
	for (const TPair<FString, TSharedPtr<FTeil>>& Pair : Parts)
	{
		const FSTBShape& S = Pair.Value->Shape;
		for (int32 i = 0; i + 2 < S.Tris.Num(); i += 3)
		{
			FBox Box(ForceInit);
			for (int32 k = 0; k < 3; ++k) { Box += S.Verts[S.Tris[i + k]]; }
			if (Box.Max.Z < 15.f || Box.Min.Z > 130.f)
			{
				continue;
			}
			for (int32 X = FMath::CeilToInt((Box.Min.X - Margin) / Cell); X * Cell <= Box.Max.X + Margin; ++X)
			{
				for (int32 Y = FMath::CeilToInt((Box.Min.Y - Margin) / Cell); Y * Cell <= Box.Max.Y + Margin; ++Y)
				{
					Taken.Add(FIntPoint(X, Y));
				}
			}
		}
	}
	TArray<FSTBRect> Result;
	TArray<FIntPoint> Sorted = Taken.Array();
	Sorted.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.X != B.X ? A.X < B.X : A.Y < B.Y; });
	for (int32 i = 0; i < Sorted.Num();)
	{
		int32 j = i;
		while (j + 1 < Sorted.Num() && Sorted[j + 1].X == Sorted[i].X && Sorted[j + 1].Y == Sorted[j].Y + 1) { ++j; }
		const float X = At.X + Sorted[i].X * Cell;
		Result.Add(FSTBRect{ X - Cell * 0.5f, static_cast<float>(At.Y) + Sorted[i].Y * Cell - Cell * 0.5f, X + Cell * 0.5f, static_cast<float>(At.Y) + Sorted[j].Y * Cell + Cell * 0.5f });
		i = j + 1;
	}
	return Result;
}