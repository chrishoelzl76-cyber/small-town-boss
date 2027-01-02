// Das Wirtshaus: Wochenmenü, ausschenken, kochen, servieren, kassieren, Stammtisch, Raufbolde.
// Dazu die Figuren aus Klötzen, deren Mund sich beim Sprechen bewegt.
#include "STBGameMode.h"
#include "STBAudio.h"
#include "STBDialog.h"
#include "STBHud.h"
#include "STBLines.h"
#include "STBProps.h"
#include "STBShapes.h"
#include "STBWalker.h"
#include "Algo/Reverse.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimSequence.h"
#include "Animation/SkeletalMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/Engine.h"
#include "Engine/PointLight.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TextRenderActor.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/ConfigCacheIni.h"

using namespace STBLines;

namespace
{
	const FVector InnAt(-7000.f, 7000.f, 0.f);
	const FVector2D TableAt[3] = { FVector2D(-60.f, -250.f), FVector2D(-60.f, 250.f), FVector2D(-360.f, 260.f) };
	const FVector2D RoundAt(-350.f, -270.f);     // Stammtisch
	const FVector2D TapAt(270.f, -110.f);        // Schank
	const FVector2D StoveAt(270.f, 290.f);       // Herd
	const FVector2D HostAt(270.f, 40.f);         // Wirtin Hanni
	const FVector2D ExitAt(-590.f, 0.f);
	const int32 Regulars[3] = { Sepp, Karl, Franzi };
	const int32 Customers[] = { Resi, Gruber, Nicole, Toni, Leni, Kranz, Moser, Benedikt, Pichler, Hubert, Ziegler, Jessi, Amara, Walter, Gerti, Mehmet, Sabine, Ferdl, Lisa, Alex, Josef, Monika };
	const int32 Rowdies[] = { Kevin, Mario, Dominik };

	struct FWeekMenu
	{
		const TCHAR* Name;
		const TCHAR* Dish[2];
		int32 Price[2];   // Cent
		float Cook;       // Sekunden am Herd
		int32 Guests;     // mehr oder weniger Andrang
		int32 PerGuest;   // Tagesumsatz je bedientem Gast in Euro
	};
	const FWeekMenu WeekMenus[3] =
	{
		{ TEXT("Hausmannskost"), { TEXT("Schnitzel"), TEXT("Gulasch") }, { 1350, 1180 }, 8.f, 0, 115 },
		{ TEXT("Sparwoche"), { TEXT("Würstel"), TEXT("Knödel") }, { 620, 790 }, 5.f, 3, 85 },
		{ TEXT("Feine Woche"), { TEXT("Forelle"), TEXT("Tafelspitz") }, { 1840, 1920 }, 12.f, -2, 160 },
	};
	const TCHAR* const Drinks[3] = { TEXT("Bier"), TEXT("Spritzer"), TEXT("Apfelsaft") };
	const int32 DrinkPrice[3] = { 420, 380, 290 };

	// Sekunden am Herd, mit großem Herd um ein Drittel schneller
	float CookTime(int32 MenuId, int32 Bought)
	{
		return WeekMenus[MenuId].Cook * ((Bought & 1) != 0 ? 0.65f : 1.f);
	}

	const TCHAR* ItemName(int32 Item, int32 MenuId)
	{
		return Item < 3 ? Drinks[Item] : WeekMenus[MenuId].Dish[Item - 3];
	}

	FVector OnFloor(const FVector2D& At, float Z)
	{
		return InnAt + FVector(At.X, At.Y, Z);
	}

	ATextRenderActor* InnLabel(UWorld* World, const FVector& At, const FString& Text, float Size)
	{
		ATextRenderActor* Label = World->SpawnActor<ATextRenderActor>(At, FRotator(0.f, 180.f, 0.f));
		if (Label)
		{
			UTextRenderComponent* Render = Label->GetTextRender();
			Render->SetMobility(EComponentMobility::Movable);
			Render->SetText(FText::FromString(Text));
			Render->SetWorldSize(Size);
			Render->SetHorizontalAlignment(EHTA_Center);
			Render->SetTextRenderColor(FColor::White);
		}
		return Label;
	}
}

// ------------------------------------------------------------------ Figuren

// Figur aus Klötzen; Yaw: wohin sie schaut
FSTBPuppet ASTBGameMode::SpawnPuppet(const FVector& Base, float Yaw, int32 Figure, bool bSitting)
{
	FSTBPuppet Puppet;
	Puppet.Figure = Figure;
	Puppet.Base = Base;
	Puppet.Yaw = Yaw;
	if (SpawnModel(Puppet, Base + FVector(0.f, 0.f, bSitting ? 5.f : 0.f), Yaw, Figure, bSitting))
	{
		Puppets.Add(Puppet);
		return Puppet;
	}
	UWorld* World = GetWorld();
	const FRotator Turn(0.f, Yaw, 0.f);
	const float Drop = bSitting ? 30.f : 0.f;
	auto Box = [World, &Base, &Turn, &Puppet](float X, float Y, float Z, const FVector& Size, const FLinearColor& Color)
	{
		AActor* Part = STBShapes::Box(World, Base + Turn.RotateVector(FVector(X, Y, Z)), Size, Color, false);
		Part->SetActorRotation(Turn);
		Puppet.Parts.Add(Part);
		return Part;
	};
	const FLinearColor Skin(0.65f, 0.35f, 0.22f);
	const FLinearColor Dark(0.01f, 0.01f, 0.01f);
	const FLinearColor Trousers(0.02f, 0.03f, 0.08f);
	if (bSitting)
	{
		Box(12, 0, 52, FVector(52, 36, 18), Trousers);
		Box(34, 0, 24, FVector(18, 36, 44), Trousers);
	}
	else
	{
		Box(0, 0, 45, FVector(30, 36, 86), Trousers);
	}
	Box(0, 0, 118 - Drop, FVector(34, 56, 62), Figures[Figure].Coat);
	Box(0, -35, 116 - Drop, FVector(14, 12, 60), Figures[Figure].Coat);
	Puppet.Arm = Box(0, 35, 116 - Drop, FVector(14, 12, 60), Figures[Figure].Coat);
	Box(0, 0, 168 - Drop, FVector(38, 38, 38), Skin);
	Box(0, 0, 191 - Drop, FVector(42, 42, 12), Figures[Figure].Hair);
	Box(19, -8, 172 - Drop, FVector(3, 6, 6), Dark);
	Box(19, 8, 172 - Drop, FVector(3, 6, 6), Dark);
	Puppet.Mouth = Box(19.5f, 0, 157 - Drop, FVector(3, 14, 3), FLinearColor(0.25f, 0.01f, 0.01f));
	Puppets.Add(Puppet);
	return Puppet;
}

void ASTBGameMode::RemovePuppet(int32 Figure, const FVector& Near)
{
	for (int32 i = Puppets.Num() - 1; i >= 0; --i)
	{
		const FSTBPuppet& Puppet = Puppets[i];
		if (Puppet.Figure != Figure || !Puppet.Mouth.IsValid() || FVector::Dist2D(Puppet.Mouth->GetActorLocation(), Near) > 120.f)
		{
			continue;
		}
		for (const TWeakObjectPtr<AActor>& Part : Puppet.Parts)
		{
			if (Part.IsValid())
			{
				Part->Destroy();
			}
		}
		if (Puppet.Label.IsValid())
		{
			Puppet.Label->Destroy();
		}
		Puppets.RemoveAt(i);
	}
}

// Wer gerade zu hören ist, macht den Mund auf und zu
void ASTBGameMode::AnimateMouths(float DeltaSeconds)
{
	MouthClock += DeltaSeconds;
	const int32 Speaking = Audio ? Audio->Speaker() : -1;
	for (const FSTBPuppet& Puppet : Puppets)
	{
		if (!Puppet.Mouth.IsValid())
		{
			continue;
		}
		const float Open = Puppet.Figure == Speaking ? FMath::Abs(FMath::Sin(MouthClock * 13.f)) : 0.f;
		Puppet.Mouth->SetActorScale3D(FVector(0.03f, 0.14f - 0.03f * Open, 0.03f + 0.11f * Open));
	}
}

// ------------------------------------------------------------------ Aufbau

// Gaststube im Stil des Grafik-Entwurfs: Dielen, Steinmauer, Fachwerk, Kamin, Fässer, Kerzen und warmes Licht
void ASTBGameMode::BuildInn()
{
	bInnBuilt = true;
	UWorld* World = GetWorld();
	FRandomStream Rand(77);

	// Gleiche Farbe + Oberfläche teilt sich ein Material
	TMap<FString, UMaterialInterface*> Mats;
	auto Surface = [this, &Mats](AActor* Actor, const TCHAR* Name, const FLinearColor& Color)
	{
		const FString Key = FString(Name) + Color.ToString();
		UMaterialInterface*& Mat = Mats.FindOrAdd(Key);
		if (!Mat)
		{
			const FString Path = FString::Printf(TEXT("/Game/Umgebung/MI_STBFarbe_%s.MI_STBFarbe_%s"), Name, Name);
			if (UMaterialInterface* Parent = LoadObject<UMaterialInterface>(nullptr, *Path))
			{
				UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Parent, this);
				Mid->SetVectorParameterValue(TEXT("Color"), Color);
				LookAssets.Add(Mid);
				Mat = Mid;
			}
		}
		if (AStaticMeshActor* Mesh = Cast<AStaticMeshActor>(Actor); Mesh && Mat)
		{
			Mesh->GetStaticMeshComponent()->SetMaterial(0, Mat);
		}
	};

	const FLinearColor Plank(0.20f, 0.085f, 0.028f);
	const FLinearColor Beam(0.085f, 0.033f, 0.012f);
	const FLinearColor Table(0.28f, 0.125f, 0.04f);
	const FLinearColor Plaster(0.68f, 0.50f, 0.25f);
	const FLinearColor Mortar(0.075f, 0.058f, 0.042f);
	const FLinearColor Iron(0.025f, 0.022f, 0.02f);
	const FLinearColor Clay(0.28f, 0.09f, 0.035f);
	const FLinearColor Wax(0.85f, 0.74f, 0.50f);
	const FLinearColor Brass(0.45f, 0.27f, 0.06f);
	const FLinearColor Bread(0.42f, 0.19f, 0.04f);
	const FLinearColor Green(0.035f, 0.12f, 0.03f);
	const FLinearColor Red(0.28f, 0.015f, 0.01f);
	const FLinearColor Steel(0.22f, 0.23f, 0.25f);

	// ---- Bausteine
	auto Box = [&](float X, float Y, float Z, const FVector& Size, const FLinearColor& Color, const TCHAR* Name = TEXT("Putz"))
	{
		AActor* Actor = STBShapes::Box(World, InnAt + FVector(X, Y, Z), Size, Color, false);
		Surface(Actor, Name, Color);
		return Actor;
	};
	// Holz mit Maserung längs: Achse 0 = entlang X, 1 = entlang Y, 2 = senkrecht
	auto Wood = [&](float X, float Y, float Z, float Length, float Width, float Height, int32 Axis, const FLinearColor& Color)
	{
		const FRotator Rot = Axis == 1 ? FRotator(0.f, 90.f, 0.f) : Axis == 2 ? FRotator(90.f, 0.f, 0.f) : FRotator::ZeroRotator;
		const FVector Size = Axis == 2 ? FVector(Length, Width, Height) : FVector(Length, Width, Height);
		AActor* Actor = STBShapes::BoxRot(World, InnAt + FVector(X, Y, Z), Size, Rot, Color, false);
		Surface(Actor, TEXT("Maserung"), Color);
	};
	auto Round = [&](float X, float Y, float Z, const FVector& Size, const FLinearColor& Color, const TCHAR* Name = TEXT("Putz"))
	{
		AActor* Actor = STBShapes::Cylinder(World, InnAt + FVector(X, Y, Z), Size, Color, false);
		Surface(Actor, Name, Color);
	};
	auto Ball = [&](float X, float Y, float Z, const FVector& Size, const FLinearColor& Color)
	{
		STBShapes::Sphere(World, InnAt + FVector(X, Y, Z), Size, Color, false);
	};
	FSTBShape FlameOuter, FlameInner;
	auto Flame = [&](float X, float Y, float Z, const FVector& Size)
	{
		const TArray<FVector2D> Drop = { {0, 0}, {0.42f, 0.08f}, {0.5f, 0.25f}, {0.36f, 0.5f}, {0.16f, 0.76f}, {0, 1} };
		const FVector Foot(X, Y, Z - Size.Z * 0.5f);
		FlameOuter.Lathe(Foot, Drop, 10, Size);
		// heller Kern, ein Stück nach vorne in den Raum
		FlameInner.Lathe(Foot + FVector(0.f, Y > 300.f ? -Size.Y * 0.35f : 0.f, Size.Z * 0.04f), Drop, 8, Size * FVector(0.6f, 0.6f, 0.55f));
	};
	auto Light = [&](float X, float Y, float Z, float Intensity, float Radius, const FLinearColor& Color, bool bShadow = false)
	{
		if (APointLight* L = World->SpawnActor<APointLight>(InnAt + FVector(X, Y, Z), FRotator::ZeroRotator))
		{
			L->PointLightComponent->SetMobility(EComponentMobility::Movable);
			L->PointLightComponent->SetIntensity(Intensity);
			L->PointLightComponent->SetAttenuationRadius(Radius);
			L->PointLightComponent->SetLightColor(Color);
			L->PointLightComponent->SetCastShadows(bShadow);
			L->PointLightComponent->SetSourceRadius(12.f);
		}
	};
	// ---- Runde Deko: alles mit gleicher Oberfläche wird gesammelt und einmal aufgestellt
	auto Mat = [this](const TCHAR* Name, const FLinearColor& Color, float Gloss) -> UMaterialInterface*
	{
		const FString Path = FString::Printf(TEXT("/Game/Umgebung/MI_STBFarbe_%s.MI_STBFarbe_%s"), Name, Name);
		UMaterialInterface* Parent = LoadObject<UMaterialInterface>(nullptr, *Path);
		if (!Parent)
		{
			return nullptr;
		}
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Parent, this);
		Mid->SetVectorParameterValue(TEXT("Color"), Color);
		Mid->SetScalarParameterValue(TEXT("Rough"), Gloss);
		LookAssets.Add(Mid);
		return Mid;
	};
	FSTBShape TopWood, LegWood, Stone, BlueGlaze, ClayS, FoamS, WaxS, BrassS, IronS, BreadS, CrustS, PorcelainS, SausageS, RedCloth, GreenCloth, GreenGlass, BrownGlass, LeafS, BerryS;

	auto Arc = [](const FVector& From, const FVector& Bend, const FVector& To)
	{
		TArray<FVector> Path;
		for (int32 i = 0; i <= 10; ++i)
		{
			const float A = i / 10.f;
			Path.Add(FMath::Lerp(FMath::Lerp(From, Bend, A), FMath::Lerp(Bend, To, A), A));
		}
		return Path;
	};
	auto Candle = [&](float X, float Y, float Z)
	{
		const FVector At(X, Y, Z);
		BrassS.Lathe(At, { {0, 0}, {5.5f, 0}, {6.4f, 1.6f}, {5.4f, 1.8f}, {2.2f, 1.2f}, {1.8f, 3}, {3, 4.6f}, {2.6f, 5}, {0, 5} }, 16);
		BrassS.Tube(Arc(At + FVector(5.5f, 0, 1.4f), At + FVector(11, 0, 4.5f), At + FVector(5, 0, 2)), 0.8f, 6);
		WaxS.Lathe(At, { {0, 5}, {2.3f, 5}, {2.2f, 21}, {2.6f, 22.6f}, {1.6f, 22.8f}, {1, 22}, {0, 22} }, 12);
		for (int32 i = 0; i < 3; ++i)
		{
			const float A = i * 2.3f + X;
			WaxS.Blob(At + FVector(FMath::Cos(A) * 2.2f, FMath::Sin(A) * 2.2f, 18.f - i * 2.5f), FVector(0.8f, 0.8f, 2.6f));
		}
		Flame(X, Y, Z + 27.f, FVector(3, 3, 8));
	};
	// Steinkrug mit blauen Ringen, Henkel und Schaum
	auto Mug = [&](float X, float Y, float Z)
	{
		const FVector At(X, Y, Z);
		const float Yaw = Rand.FRandRange(-180.f, 180.f);
		const FVector Side = FRotator(0.f, Yaw, 0.f).Vector();
		Stone.Lathe(At, { {0, 0}, {6.2f, 0}, {6.9f, 0.8f}, {6.9f, 2.2f}, {6.1f, 3.4f}, {6.2f, 9}, {6.1f, 14}, {6.8f, 15.2f}, {6.8f, 17}, {6.2f, 17.4f}, {5.6f, 16.6f}, {5.5f, 14}, {0, 14} });
		BlueGlaze.Lathe(At, { {6.2f, 3.4f}, {6.65f, 3.9f}, {6.35f, 4.8f} });
		BlueGlaze.Lathe(At, { {6.35f, 12.4f}, {6.65f, 13.2f}, {6.25f, 14} });
		BlueGlaze.Blob(At + FVector(-Side.Y, Side.X, 0.f) * 5.9f + FVector(0, 0, 8.6f), FVector(2.4f, 2.4f, 3));
		Stone.Tube(Arc(At + Side * 6.f + FVector(0, 0, 14), At + Side * 14.f + FVector(0, 0, 10), At + Side * 6.f + FVector(0, 0, 4)), 1.4f);
		FoamS.Blob(At + FVector(0, 0, 16.4f), FVector(5.8f, 5.8f, 2.6f));
		for (int32 i = 0; i < 6; ++i)
		{
			const float A = i * 1.1f;
			FoamS.Blob(At + FVector(FMath::Cos(A) * 3.f, FMath::Sin(A) * 3.f, 17.4f + Rand.FRandRange(0.f, 1.4f)), FVector(2.4f, 2.4f, 1.9f));
		}
		FoamS.Blob(At + Side * 5.8f + FVector(0, 0, 14.5f), FVector(1.2f, 1.2f, 3));
	};
	auto Jug = [&](float X, float Y, float Z, float S)
	{
		const FVector At(X, Y, Z);
		ClayS.Lathe(At, { {0, 0}, {6, 0}, {9, 3}, {10.5f, 9}, {9.5f, 14}, {6, 18.5f}, {4, 21}, {4.2f, 25}, {5.6f, 27}, {4.6f, 27.4f}, {3.4f, 25}, {0, 25} }, 20, FVector(S));
		BlueGlaze.Lathe(At, { {10.5f, 9}, {10.75f, 10.2f}, {10.25f, 12} }, 20, FVector(S));
		ClayS.Tube(Arc(At + FVector(-4, 0, 24) * S, At + FVector(-15, 0, 23) * S, At + FVector(-9, 0, 12) * S), 1.5f * S);
	};
	auto Loaf = [&](float X, float Y, float Z)
	{
		const FVector At(X, Y, Z);
		BreadS.Blob(At + FVector(0, 0, 5.5f), FVector(10, 15, 7));
		for (const float D : { -6.f, 0.f, 6.f })
		{
			CrustS.Blob(At + FVector(0, D, 11.6f - FMath::Abs(D) * 0.18f), FVector(6.5f, 1.3f, 1), FRotator(0.f, 28.f, 0.f));
		}
	};
	auto Plate = [&](float X, float Y, float Z, bool bPretzel)
	{
		const FVector At(X, Y, Z);
		PorcelainS.Lathe(At, { {0, 0}, {9, 0}, {13, 1.6f}, {13.6f, 2.4f}, {12.6f, 2.6f}, {9.2f, 1.3f}, {0, 1.3f} }, 24);
		if (bPretzel)
		{
			const FVector2D Knot[] = { {-5, -7}, {-1, -1}, {4, 5}, {8, 6}, {10, 1}, {7, -5}, {0, -8}, {-7, -5}, {-10, 1}, {-8, 6}, {-4, 5}, {1, -1}, {5, -7} };
			const int32 Last = UE_ARRAY_COUNT(Knot) - 1;
			TArray<FVector> Path;
			for (int32 i = 0; i < Last; ++i)
			{
				for (int32 s = 0; s < 4; ++s)
				{
					const FVector2D P = FMath::CubicCRSplineInterp(Knot[FMath::Max(i - 1, 0)], Knot[i], Knot[i + 1], Knot[FMath::Min(i + 2, Last)], 0.f, 1.f, 2.f, 3.f, 1.f + s * 0.25f);
					Path.Add(At + FVector(P.X * 0.95f, P.Y * 0.95f, i < 2 ? 4.4f : 3.4f));
				}
			}
			CrustS.Tube(Path, 1.7f);
			for (int32 i = 2; i < Path.Num(); i += 5)
			{
				PorcelainS.Blob(Path[i] + FVector(0, 0, 1.7f), FVector(0.45f));
			}
		}
		else
		{
			for (const float D : { -3.5f, 1.5f })
			{
				const TArray<FVector> Path = Arc(At + FVector(D - 1, -7, 3.6f), At + FVector(D + 3, 0, 3.6f), At + FVector(D - 1, 7, 3.6f));
				SausageS.Tube(Path, 2.1f);
				SausageS.Blob(Path[0], FVector(2.1f));
				SausageS.Blob(Path.Last(), FVector(2.1f));
			}
			BreadS.Blob(At + FVector(6.5f, -3, 3.4f), FVector(3.4f, 4, 2.6f));
			BreadS.Blob(At + FVector(6, 4.5f, 3.2f), FVector(3, 3.4f, 2.4f));
			LeafS.Blob(At + FVector(-7, 3, 2.4f), FVector(3.5f, 4, 1.2f));
		}
	};
	auto Bottle = [&](float X, float Y, float Z, FSTBShape& Glass)
	{
		const FVector At(X, Y, Z);
		Glass.Lathe(At, { {0, 0}, {4.2f, 0}, {4.6f, 1}, {4.6f, 17}, {3.4f, 20}, {1.7f, 23}, {1.6f, 29}, {2.1f, 29.5f}, {2.1f, 30.5f}, {0, 30.5f} }, 14);
		PorcelainS.Lathe(At, { {4.62f, 6}, {4.75f, 9}, {4.62f, 13} }, 14);
		CrustS.Lathe(At, { {0, 30.5f}, {1.4f, 30.5f}, {1.5f, 33}, {0, 33.4f} }, 8);
	};
	// bauchiges Fass mit Dauben und Eisenreifen; Rot legt es um
	auto Barrel = [&](float X, float Y, float Z, float R, float H, const FRotator& Rot = FRotator::ZeroRotator)
	{
		const FVector At(X, Y, Z);
		auto Wide = [R, H](float Up) { return R * (0.82f + 0.2f * FMath::Cos(PI * Up / H)); };
		TArray<FVector2D> Profile = { {0, -H * 0.46f}, {R * 0.72f, -H * 0.46f}, {R * 0.74f, -H * 0.5f} };
		for (int32 i = 0; i <= 8; ++i)
		{
			const float Up = -H * 0.5f + H * i / 8.f;
			Profile.Add(FVector2D(Wide(Up), Up));
		}
		Profile.Append({ {R * 0.74f, H * 0.5f}, {R * 0.72f, H * 0.46f}, {0, H * 0.46f} });
		TopWood.Lathe(At, Profile, 28, FVector::OneVector, Rot);
		for (const float T : { -0.42f, -0.25f, 0.25f, 0.42f })
		{
			const float Up = T * H;
			IronS.Lathe(At, { {Wide(Up - 2.2f) - 0.2f, Up - 2.4f}, {Wide(Up - 2.2f) + 0.8f, Up - 2}, {Wide(Up + 2.2f) + 0.8f, Up + 2}, {Wide(Up + 2.2f) - 0.2f, Up + 2.4f} }, 28, FVector::OneVector, Rot);
		}
		for (int32 s = 0; s < 14; ++s)
		{
			const float A = s * 2.f * PI / 14.f;
			TArray<FVector> Seam;
			for (int32 i = 0; i <= 8; ++i)
			{
				const float Up = -H * 0.5f + H * i / 8.f;
				Seam.Add(At + Rot.RotateVector(FVector(FMath::Cos(A) * Wide(Up), FMath::Sin(A) * Wide(Up), Up)));
			}
			LegWood.Tube(Seam, 0.55f, 4);
		}
	};
	FSTBShape WallStone[4];
	// Steinmauer aus einzelnen Quadern; AlongX: Wand läuft entlang X bei Y = At, sonst entlang Y bei X = At
	auto Stones = [&](bool bAlongX, float At, float From, float To, float Height, float Inward)
	{
		for (float Z = 0.f; Z < Height - 5.f;)
		{
			const float H = FMath::Min(Rand.FRandRange(20.f, 29.f), Height - Z);
			for (float U = From; U < To - 5.f;)
			{
				const float W = FMath::Min(Rand.FRandRange(30.f, 62.f), To - U);
				const float Depth = Rand.FRandRange(8.f, 15.f);
				const int32 Shade = Rand.RandRange(0, 3);
				const float Off = At + Inward * Depth * 0.5f;
				const FVector Center = bAlongX ? FVector(U + W * 0.5f, Off, Z + H * 0.5f) : FVector(Off, U + W * 0.5f, Z + H * 0.5f);
				const FVector Size = bAlongX ? FVector(W - 2.f, Depth, H - 2.f) : FVector(Depth, W - 2.f, H - 2.f);
				const float Tilt = Rand.FRandRange(-2.f, 2.f);
				WallStone[Shade].RoundBox(Center, Size, 6.f, bAlongX ? FRotator(Tilt, 0.f, 0.f) : FRotator(0.f, 0.f, Tilt));
				U += W;
			}
			Z += H;
		}
	};

	// ---- Boden: lange Dielen
	for (float Y = -510.f; Y < 505.f;)
	{
		const float W = Rand.FRandRange(26.f, 38.f);
		for (float X = -610.f - Rand.FRandRange(0.f, 200.f); X < 410.f;)
		{
			const float Len = Rand.FRandRange(190.f, 320.f);
			const float X0 = FMath::Max(X, -610.f);
			const float X1 = FMath::Min(X + Len, 410.f);
			const float Shade = 0.75f + 0.125f * Rand.RandRange(0, 4);
			Wood((X0 + X1) * 0.5f, Y + W * 0.5f, 0.f, X1 - X0 - 1.5f, W - 1.5f, 6.f, 0, Plank * Shade);
			X += Len;
		}
		Y += W;
	}
	Box(-100, 0, -5, FVector(1030, 1030, 4), Beam * 0.5f);

	// ---- Wände: Putz, unten Stein; linke Wand ganz aus Stein
	Box( 405,    0, 160, FVector(10, 1020, 320), Plaster);
	Box(-100,  505, 160, FVector(1020, 10, 320), Plaster);
	Box(-605,    0, 160, FVector(10, 1020, 320), Plaster);
	Box(-100, -505, 160, FVector(1020, 10, 320), Mortar);
	Stones(true, -500.f, -600.f, 400.f, 310.f, 1.f);
	Stones(false, 400.f, -490.f, 490.f, 108.f, -1.f);
	Stones(true, 500.f, -600.f, 400.f, 108.f, -1.f);
	Stones(false, -600.f, -490.f, -70.f, 108.f, 1.f);
	Stones(false, -600.f, 70.f, 490.f, 108.f, 1.f);

	// ---- Fachwerk und Decke
	for (const float Z : { 116.f, 245.f })
	{
		Wood(392, 0, Z, 990, 10, 16, 1, Beam);
		Wood(-100, 492, Z, 1000, 10, 16, 0, Beam);
	}
	for (const float Y : { -490.f, -165.f, 165.f, 490.f })
	{
		Wood(393, Y, 215, 200, 20, 10, 2, Beam);
	}
	for (const float X : { -590.f, -380.f, 80.f, 390.f })
	{
		Wood(X, 493, 215, 200, 20, 10, 2, Beam);
	}
	for (const float Y : { -330.f, 330.f })
	{
		Box(398, Y, 180, FVector(5, 12, 160), Beam)->SetActorRotation(FRotator(0.f, 0.f, Y > 0.f ? -38.f : 38.f));
	}
	Box(-100, 0, 322, FVector(1030, 1030, 8), Beam * 1.2f);
	for (const float X : { -470.f, -240.f, -10.f, 220.f })
	{
		Wood(X, 0, 304, 1010, 26, 28, 1, Beam);
	}

	// ---- Tür und Fenster
	Box(-597, 0, 110, FVector(6, 120, 220), Beam, TEXT("Maserung"));
	for (const float Y : { -66.f, 66.f })
	{
		Wood(-592, Y, 112, 228, 12, 14, 2, Table);
	}
	Wood(-592, 0, 228, 144, 14, 12, 1, Table);
	Ball(-591, 40, 105, FVector(9, 9, 9), Brass);
	for (const float WX : { -300.f, 120.f })
	{
		Box(WX, -482, 180, FVector(112, 6, 92), FLinearColor(0.42f, 0.58f, 0.78f));
		for (const float DX : { -58.f, 0.f, 58.f })
		{
			Wood(WX + DX, -478, 180, 104, 8, 8, 2, Beam);
		}
		for (const float DZ : { -49.f, 0.f, 49.f })
		{
			Wood(WX, -478, 180 + DZ, 124, 8, 8, 0, Beam);
		}
	}

	// ---- Kamin mit Feuer an der rechten Wand
	const float Fx = -150.f;
	for (const float DX : { -82.f, 82.f })
	{
		for (int32 i = 0; i < 5; ++i)
		{
			Box(Fx + DX, 478, 14.f + i * 27.f, FVector(38.f + (i % 2) * 5.f, 46, 25), FLinearColor(0.24f, 0.19f, 0.13f), TEXT("Stein"));
		}
	}
	Box(Fx, 496, 68, FVector(128, 6, 136), FLinearColor(0.004f, 0.003f, 0.002f));
	Box(Fx, 470, 5, FVector(220, 66, 10), FLinearColor(0.2f, 0.16f, 0.11f), TEXT("Stein"));
	Wood(Fx, 474, 146, 240, 58, 22, 0, Beam);
	Box(Fx, 486, 240, FVector(170, 26, 165), Plaster);
	for (const float DX : { -30.f, 0.f, 30.f })
	{
		Round(Fx + DX * 0.4f, 476, 16.f, FVector(13, 13, 13), Beam, TEXT("Maserung"));
		Wood(Fx + DX * 0.5f, 478, 16.f, 90, 14, 14, 0, Beam);
	}
	for (int32 i = 0; i < 34; ++i)
	{
		const float DX = Rand.FRandRange(-40.f, 40.f);
		const float Tall = Rand.FRandRange(12.f, 44.f) * (1.f - FMath::Abs(DX) / 60.f);
		Flame(Fx + DX, Rand.FRandRange(470.f, 488.f), 22.f + Tall * 0.4f, FVector(9, 7, Tall));
	}
	Light(Fx, 430.f, 70.f, 2600.f, 620.f, FLinearColor(1.f, 0.42f, 0.12f), true);
	for (const float DX : { -96.f, -68.f, 70.f, 97.f })
	{
		Jug(Fx + DX, 470, 157, Rand.FRandRange(0.9f, 1.25f));
	}
	Candle(Fx - 34.f, 466, 157);
	Candle(Fx + 34.f, 466, 157);
	{ // Kranz
		TArray<FVector> Ring;
		for (int32 i = 0; i <= 40; ++i)
		{
			const float A = i * 2.f * PI / 40.f;
			Ring.Add(FVector(Fx + FMath::Cos(A) * 36.f, 470.f, 232.f + FMath::Sin(A) * 36.f));
		}
		LegWood.Tube(Ring, 3.5f);
		for (int32 i = 0; i < 150; ++i)
		{
			const float A = i * 2.f * PI / 150.f;
			const FVector P(Fx + FMath::Cos(A) * 36.f + Rand.FRandRange(-4.f, 4.f), 468.f + Rand.FRandRange(-4.f, 3.f), 232.f + FMath::Sin(A) * 36.f + Rand.FRandRange(-4.f, 4.f));
			LeafS.Blob(P, FVector(7, 1.4f, 3), FRotator(FMath::RadiansToDegrees(A) + 90.f + Rand.FRandRange(-50.f, 50.f), 0.f, 0.f));
			if (i % 13 == 0)
			{
				BerryS.Blob(P + FVector(0, -4, 0), FVector(2.6f));
				BerryS.Blob(P + FVector(3, -3, 2), FVector(2.2f));
			}
		}
	}
	// ---- Schank: senkrechte Bretter, dicke Platte, Zapfhahn, Regal mit Krügen und Flaschen
	Box(272, -240, 52, FVector(68, 466, 100), Beam * 0.6f);
	for (float Y = -462.f; Y <= -18.f; Y += 24.6f)
	{
		Wood(234, Y, 52, 98, 22, 5, 2, Table * (0.6f + 0.1f * Rand.RandRange(0, 2)));
	}
	Wood(270, -240, 107, 494, 100, 10, 1, Table);
	// kleiner Zapfhahn auf dem Tresen, Auslauf zur Seite, damit man das Bier laufen sieht
	BrassS.Lathe(FVector(266, -120, 112), { {0, 0}, {9, 0}, {9, 2}, {4, 4}, {4, 30}, {6, 33}, {3, 37}, {0, 37} }, 16);
	BrassS.Tube(Arc(FVector(266, -117, 140), FVector(266, -95, 143), FVector(266, -95, 131)), 1.8f);
	BrassS.RoundBox(FVector(266, -120, 154), FVector(13, 4, 4), 1.5f);
	BrassS.Tube({ FVector(266, -119, 148), FVector(284, -114, 149), FVector(300, -111, 150) }, 1.6f); // Hebel zur Wirtin hin
	BrassS.Blob(FVector(301, -111, 150), FVector(3.5f, 3.5f, 3.5f));
	// große Fässer hinten an der Wand auf einem Gestell
	for (const float KY : { -266.f, -198.f })
	{
		for (const float DX : { -18.f, 18.f })
		{
			LegWood.RoundBox(FVector(368 + DX, KY, 49), FVector(9, 54, 98), 2.f);
		}
		LegWood.RoundBox(FVector(368, KY, 100), FVector(52, 60, 8), 2.f);
		Barrel(368, KY, 130, 27.f, 52.f, FRotator(90.f, 0.f, 0.f));
		BrassS.Tube(Arc(FVector(343, KY, 122), FVector(332, KY, 122), FVector(332, KY, 113)), 2.f);
	}
	Plate(262, -180, 112, true);
	Mug(250, -330, 112);
	Mug(258, -370, 112);
	Mug(255, -215, 112);
	Loaf(262, -45, 112);
	Loaf(285, -20, 112);
	Candle(285, -440, 112);
	Jug(290, -410, 112, 1.5f);
	for (const float Z : { 162.f, 212.f })
	{
		Wood(386, -260, Z, 400, 30, 6, 1, Beam * 1.5f);
		for (float Y = -440.f; Y < -75.f; Y += Rand.FRandRange(26.f, 40.f))
		{
			const int32 Kind = Rand.RandRange(0, 2);
			if (Kind == 0) { Jug(383, Y, Z + 3.f, Rand.FRandRange(0.8f, 1.2f)); }
			else if (Kind == 1) { Mug(383, Y, Z + 3.f); }
			else
			{
				Bottle(383, Y, Z + 3.f, Rand.RandRange(0, 1) ? GreenGlass : BrownGlass);
			}
		}
	}
	// Würste und Kräuter hängen vom Balken
	for (float Y = -440.f; Y < -60.f; Y += 22.f)
	{
		LegWood.Tube({ FVector(222, Y, 292), FVector(222, Y, 271) }, 0.5f, 4);
		if (Rand.RandRange(0, 1))
		{
			const TArray<FVector> Path = Arc(FVector(222, Y - 2, 271), FVector(222, Y + 7, 258), FVector(222, Y - 1, 245));
			SausageS.Tube(Path, 3.4f);
			SausageS.Blob(Path[0], FVector(3.4f));
			SausageS.Blob(Path.Last(), FVector(3.4f));
		}
		else
		{
			for (int32 k = 0; k < 14; ++k)
			{
				LeafS.Blob(FVector(222 + Rand.FRandRange(-6.f, 6.f), Y + Rand.FRandRange(-6.f, 6.f), 262 + Rand.FRandRange(-14.f, 8.f)), FVector(1.6f, 3, 7), FRotator(Rand.FRandRange(-30.f, 30.f), Rand.FRandRange(0.f, 180.f), Rand.FRandRange(-30.f, 30.f)));
			}
		}
	}
	// ---- Küche: gemauerter Herd mit zwei Pfannen und Abzug
	Box(272, 288, 50, FVector(72, 386, 96), Mortar);
	Stones(false, 240.f, 95.f, 481.f, 96.f, -1.f);
	Wood(270, 288, 101, 392, 80, 8, 1, Beam);
	Box(270, 290, 108, FVector(62, 174, 6), Iron);
	for (const float PY : { 250.f, 335.f })
	{
		const FVector At(270, PY, 111);
		IronS.Lathe(At, { {0, 0}, {18, 0}, {22, 7}, {23, 8}, {21.6f, 8.2f}, {17.5f, 2}, {0, 2} }, 24);
		IronS.Tube({ At + FVector(-21, 0, 6), At + FVector(-46, 6, 10) }, 1.8f);
		for (int32 i = 0; i < 7; ++i)
		{
			const FVector P = At + FVector(Rand.FRandRange(-11.f, 11.f), Rand.FRandRange(-11.f, 11.f), 4);
			(PY < 300.f ? SausageS : BreadS).Blob(P, PY < 300.f ? FVector(7, 2.4f, 2.4f) : FVector(4.5f, 4.5f, 3), FRotator(0.f, Rand.FRandRange(0.f, 180.f), 0.f));
		}
	}
	Box(378, 290, 262, FVector(48, 200, 50), Iron);

	// ---- Wirtshausschild
	Wood(397, 40, 262, 190, 8, 44, 1, Table * 0.7f);
	if (ATextRenderActor* Sign = InnLabel(World, OnFloor(FVector2D(391.f, 40.f), 253.f), TEXT("ZUM RADAUWIRT"), 19.f))
	{
		Sign->GetTextRender()->SetTextRenderColor(FColor(255, 222, 150));
	}

	// ---- Fässer in der Ecke
	Barrel(355, 458, 148, 30.f, 76.f);
	Barrel(-555, -445, 43, 36.f, 86.f);
	Barrel(-478, -455, 40, 33.f, 80.f);
	Barrel(-548, -446, 116, 27.f, 58.f);
	Barrel(-555, 445, 43, 36.f, 86.f);

	// ---- Tische aus Bohlen mit Bank, gedeckt mit Bier, Brotzeit und Kerze
	auto Bench = [&](float X, float Y)
	{
		TopWood.RoundBox(FVector(X, Y, 34), FVector(30, 112, 8), 3.f);
		for (const float DY : { -42.f, 42.f })
		{
			for (const float DX : { -9.f, 9.f })
			{
				LegWood.Tube({ FVector(X + DX, Y + DY, 31), FVector(X + DX * 1.55f, Y + DY * 1.08f, 2) }, 3.4f);
			}
		}
		LegWood.RoundBox(FVector(X, Y, 16), FVector(6, 86, 6), 2.f);
	};
	for (const FVector2D& At : TableAt)
	{
		for (int32 i = 0; i < 4; ++i)
		{
			TopWood.RoundBox(FVector(At.X - 37.5f + i * 25.f, At.Y, 74), FVector(24.4f, 108, 8), 2.2f);
		}
		for (const float DY : { -38.f, 38.f })
		{
			LegWood.RoundBox(FVector(At.X, At.Y + DY, 67), FVector(86, 12, 7), 2.f);
			LegWood.RoundBox(FVector(At.X, At.Y + DY, 6), FVector(78, 12, 9), 3.f);
			for (const float Lean : { -1.f, 1.f })
			{
				LegWood.RoundBox(FVector(At.X, At.Y + DY, 37), FVector(9, 8, 72), 2.f, FRotator(Lean * 30.f, 0.f, 0.f));
			}
		}
		LegWood.RoundBox(FVector(At.X, At.Y, 34), FVector(8, 92, 8), 2.5f);
		// Läufer, an den Enden überhängend
		RedCloth.RoundBox(FVector(At.X, At.Y, 78.5f), FVector(104, 30, 1.2f), 0.5f);
		for (const float DX : { -52.4f, 52.4f })
		{
			RedCloth.RoundBox(FVector(At.X + DX, At.Y, 70), FVector(1.2f, 30, 17), 0.5f);
		}
		Candle(At.X + 4.f, At.Y + 4.f, 79);
		for (const float DX : { -76.f, 74.f })
		{
			Bench(At.X + DX, At.Y);
		}
	}
	// runder Stammtisch mit gedrechseltem Fuß und Hockern
	{
		const FVector At(RoundAt.X, RoundAt.Y, 0);
		TopWood.Lathe(At, { {0, 70}, {72, 70}, {75.5f, 72}, {76, 75}, {74.5f, 77.4f}, {72, 78}, {0, 78} }, 40);
		LegWood.Lathe(At, { {0, 4}, {22, 4}, {16, 12}, {9, 18}, {14, 32}, {15, 40}, {9, 54}, {8, 62}, {16, 70}, {0, 70} }, 20);
		LegWood.RoundBox(At + FVector(0, 0, 6), FVector(92, 13, 9), 3.f);
		LegWood.RoundBox(At + FVector(0, 0, 6), FVector(13, 92, 9), 3.f);
		GreenCloth.Lathe(At, { {47, 78.2f}, {46, 78.8f}, {0, 78.8f} }, 32);
	}
	for (const FVector2D& Off : { FVector2D(100.f, 0.f), FVector2D(0.f, -100.f), FVector2D(0.f, 100.f) })
	{
		const FVector At(RoundAt.X + Off.X, RoundAt.Y + Off.Y, 0);
		TopWood.Lathe(At, { {0, 30}, {19, 30}, {21, 32}, {21.4f, 35}, {20, 37.4f}, {17, 38}, {0, 37} }, 24);
		for (int32 i = 0; i < 3; ++i)
		{
			const FVector Dir = FRotator(0.f, i * 120.f + 30.f, 0.f).Vector();
			LegWood.Tube({ At + Dir * 11.f + FVector(0, 0, 31), At + Dir * 19.f + FVector(0, 0, 1) }, 3.f);
		}
	}
	Candle(RoundAt.X - 44.f, RoundAt.Y + 2.f, 78.6f); // die Mitte bleibt für die Karten frei
	// ---- Kronleuchter und Wandkerzen
	const float Lx = -170.f;
	for (int32 i = 0; i < 28; ++i)
	{
		const float A = i * 2.f * PI / 28.f;
		AActor* Rim = Box(Lx + FMath::Cos(A) * 62.f, FMath::Sin(A) * 62.f, 250, FVector(6, 16, 7), Iron);
		Rim->SetActorRotation(FRotator(0.f, FMath::RadiansToDegrees(A), 0.f));
	}
	Box(Lx, 0, 250, FVector(124, 3, 3), Iron);
	Box(Lx, 0, 250, FVector(3, 124, 3), Iron);
	Box(Lx, 0, 284, FVector(2.5f, 2.5f, 68), Iron);
	for (int32 i = 0; i < 6; ++i)
	{
		const float A = i * PI / 3.f + 0.3f;
		Candle(Lx + FMath::Cos(A) * 62.f, FMath::Sin(A) * 62.f, 252);
	}
	for (const float Y : { -165.f, 165.f })
	{
		Box(389, Y, 184, FVector(18, 5, 5), Iron);
		Candle(381, Y, 184);
	}
	Light(Lx, 0.f, 228.f, 2600.f, 760.f, FLinearColor(1.f, 0.68f, 0.36f), true);
	Light(290.f, -250.f, 235.f, 1300.f, 520.f, FLinearColor(1.f, 0.62f, 0.28f));
	Light(220.f, 230.f, 235.f, 1100.f, 520.f, FLinearColor(1.f, 0.66f, 0.32f));
	Light(-380.f, -250.f, 200.f, 900.f, 460.f, FLinearColor(1.f, 0.6f, 0.26f));

	// ---- gesammelte Deko aufstellen
	TopWood.Spawn(World, InnAt, Mat(TEXT("Maserung"), Table * 1.1f, 0.45f));
	LegWood.Spawn(World, InnAt, Mat(TEXT("Maserung"), Beam * 1.4f, 0.55f));
	Stone.Spawn(World, InnAt, Mat(TEXT("Putz"), FLinearColor(0.38f, 0.35f, 0.29f), 0.28f));
	BlueGlaze.Spawn(World, InnAt, Mat(TEXT("Putz"), FLinearColor(0.012f, 0.035f, 0.16f), 0.22f));
	ClayS.Spawn(World, InnAt, Mat(TEXT("Putz"), Clay, 0.3f));
	FoamS.Spawn(World, InnAt, Mat(TEXT("Putz"), FLinearColor(0.88f, 0.82f, 0.64f), 0.9f));
	WaxS.Spawn(World, InnAt, Mat(TEXT("Putz"), Wax, 0.5f));
	BrassS.Spawn(World, InnAt, Mat(TEXT("Putz"), Brass, 0.22f));
	IronS.Spawn(World, InnAt, Mat(TEXT("Putz"), Iron * 2.f, 0.35f));
	BreadS.Spawn(World, InnAt, Mat(TEXT("Putz"), FLinearColor(0.46f, 0.21f, 0.045f), 0.65f));
	CrustS.Spawn(World, InnAt, Mat(TEXT("Putz"), FLinearColor(0.2f, 0.07f, 0.012f), 0.45f));
	PorcelainS.Spawn(World, InnAt, Mat(TEXT("Putz"), FLinearColor(0.62f, 0.58f, 0.5f), 0.25f));
	SausageS.Spawn(World, InnAt, Mat(TEXT("Putz"), FLinearColor(0.25f, 0.055f, 0.022f), 0.35f));
	RedCloth.Spawn(World, InnAt, Mat(TEXT("Stoff"), Red, 0.95f));
	GreenCloth.Spawn(World, InnAt, Mat(TEXT("Stoff"), Green, 0.95f));
	GreenGlass.Spawn(World, InnAt, Mat(TEXT("Putz"), FLinearColor(0.015f, 0.08f, 0.02f), 0.08f));
	BrownGlass.Spawn(World, InnAt, Mat(TEXT("Putz"), FLinearColor(0.09f, 0.03f, 0.006f), 0.08f));
	LeafS.Spawn(World, InnAt, Mat(TEXT("Putz"), Green * 1.3f, 0.6f));
	BerryS.Spawn(World, InnAt, Mat(TEXT("Putz"), Red * 1.3f, 0.3f));
	const float Shades[4] = { 0.7f, 0.88f, 1.05f, 1.25f };
	for (int32 i = 0; i < 4; ++i)
	{
		WallStone[i].Spawn(World, InnAt, Mat(TEXT("Stein"), FLinearColor(0.23f, 0.17f, 0.11f) * Shades[i], 0.75f));
	}
	auto Glow = [&Mat](const FLinearColor& Color, float Strength)
	{
		UMaterialInterface* Material = Mat(TEXT("Putz"), Color, 1.f);
		if (UMaterialInstanceDynamic* Mid = Cast<UMaterialInstanceDynamic>(Material))
		{
			Mid->SetScalarParameterValue(TEXT("Glow"), Strength);
		}
		return Material;
	};
	FlameOuter.Spawn(World, InnAt, Glow(FLinearColor(1.f, 0.22f, 0.015f), 5.f), false);
	FlameInner.Spawn(World, InnAt, Glow(FLinearColor(1.f, 0.62f, 0.12f), 9.f), false);
	// ---- Gedeck für die Gästetische: fertig vorbereitet, aber erst beim Servieren sichtbar
	{
		UMaterialInterface* StoneMat = Mat(TEXT("Putz"), FLinearColor(0.38f, 0.35f, 0.29f), 0.28f);
		UMaterialInterface* BlueMat = Mat(TEXT("Putz"), FLinearColor(0.012f, 0.035f, 0.16f), 0.22f);
		UMaterialInterface* FoamMat = Mat(TEXT("Putz"), FLinearColor(0.88f, 0.82f, 0.64f), 0.9f);
		UMaterialInterface* PlateMat = Mat(TEXT("Putz"), FLinearColor(0.62f, 0.58f, 0.5f), 0.25f);
		UMaterialInterface* CrustMat = Mat(TEXT("Putz"), FLinearColor(0.2f, 0.07f, 0.012f), 0.45f);
		UMaterialInterface* BreadMat = Mat(TEXT("Putz"), FLinearColor(0.46f, 0.21f, 0.045f), 0.65f);
		UMaterialInterface* SausageMat = Mat(TEXT("Putz"), FLinearColor(0.25f, 0.055f, 0.022f), 0.35f);
		UMaterialInterface* LeafMat = Mat(TEXT("Putz"), Green * 1.3f, 0.6f);
		UMaterialInterface* SpritzMat = Mat(TEXT("Putz"), FLinearColor(0.75f, 0.62f, 0.18f), 0.08f);
		UMaterialInterface* AppleMat = Mat(TEXT("Putz"), FLinearColor(0.55f, 0.2f, 0.01f), 0.08f);
		for (int32 i = 0; i < 3; ++i)
		{
			const float X = static_cast<float>(TableAt[i].X);
			const float Y = static_cast<float>(TableAt[i].Y);
			for (int32 Kind = 0; Kind < 5; ++Kind)
			{
				Stone = BlueGlaze = FoamS = PorcelainS = CrustS = BreadS = SausageS = LeafS = FSTBShape();
				FSTBShape Drink;
				if (Kind == 0)
				{
					Mug(X + 30.f, Y + 28.f, 78);
				}
				else if (Kind < 3) // Glas mit Spritzer oder Apfelsaft
				{
					const FVector At(X + (Kind == 1 ? 30.f : 14.f), Y + (Kind == 1 ? 44.f : 38.f), 78.f);
					Drink.Lathe(At, { {0, 0}, {4.2f, 0}, {4.6f, 1}, {5.4f, 15}, {0, 15} }, 16);
					PorcelainS.Lathe(At, { {5.4f, 15}, {5.6f, 17.5f}, {5.2f, 17.6f}, {5, 15} }, 16);
				}
				else
				{
					Plate(X + (Kind == 3 ? 26.f : 22.f), Y + (Kind == 3 ? -10.f : -36.f), 79, Kind == 3);
				}
				auto Keep = [this, World, i, Kind](const FSTBShape& Shape, UMaterialInterface* Material)
				{
					if (AActor* Part = Shape.Spawn(World, InnAt, Material))
					{
						Part->SetActorHiddenInGame(true);
						TableServed[i][Kind].Add(Part);
					}
				};
				Keep(Stone, StoneMat);
				Keep(BlueGlaze, BlueMat);
				Keep(FoamS, FoamMat);
				Keep(PorcelainS, PlateMat);
				Keep(CrustS, CrustMat);
				Keep(BreadS, BreadMat);
				Keep(SausageS, SausageMat);
				Keep(LeafS, LeafMat);
				Keep(Drink, Kind == 1 ? SpritzMat : AppleMat);
			}
		}
	}
	// ---- Gedeck am Stammtisch: eigene Teile, damit es nach der Sperrstunde weggeräumt ist
	{
		Stone = BlueGlaze = ClayS = FoamS = PorcelainS = CrustS = BreadS = SausageS = LeafS = FSTBShape();
		Plate(RoundAt.X - 24.f, RoundAt.Y - 20.f, 79, true);
		Jug(RoundAt.X - 22.f, RoundAt.Y + 26.f, 79, 1.1f);
		for (const FVector2D& Off : { FVector2D(44.f, -42.f), FVector2D(44.f, 42.f), FVector2D(-30.f, 52.f) })
		{
			Mug(RoundAt.X + Off.X, RoundAt.Y + Off.Y, 78);
		}
		auto Keep = [this, World](const FSTBShape& Shape, UMaterialInterface* Material)
		{
			if (AActor* Part = Shape.Spawn(World, InnAt, Material)) { StammProps.Add(Part); }
		};
		Keep(Stone, Mat(TEXT("Putz"), FLinearColor(0.38f, 0.35f, 0.29f), 0.28f));
		Keep(BlueGlaze, Mat(TEXT("Putz"), FLinearColor(0.012f, 0.035f, 0.16f), 0.22f));
		Keep(ClayS, Mat(TEXT("Putz"), Clay, 0.3f));
		Keep(FoamS, Mat(TEXT("Putz"), FLinearColor(0.88f, 0.82f, 0.64f), 0.9f));
		Keep(PorcelainS, Mat(TEXT("Putz"), FLinearColor(0.62f, 0.58f, 0.5f), 0.25f));
		Keep(CrustS, Mat(TEXT("Putz"), FLinearColor(0.2f, 0.07f, 0.012f), 0.45f));
		Keep(BreadS, Mat(TEXT("Putz"), FLinearColor(0.46f, 0.21f, 0.045f), 0.65f));
	}
	// ---- Warme Abendstimmung nur in diesem Raum
	if (AActor* Mood = World->SpawnActor<AActor>())
	{
		UBoxComponent* Bounds = NewObject<UBoxComponent>(Mood);
		Mood->SetRootComponent(Bounds);
		Bounds->SetBoxExtent(FVector(515.f, 515.f, 175.f));
		// braucht eine Abfrage-Form, sonst wirkt die Stimmung nicht
		Bounds->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Bounds->SetCollisionResponseToAllChannels(ECR_Ignore);
		Bounds->SetWorldLocation(InnAt + FVector(-100.f, 0.f, 160.f));
		Bounds->RegisterComponent();
		UPostProcessComponent* Post = NewObject<UPostProcessComponent>(Mood);
		Post->SetupAttachment(Bounds);
		Post->bUnbound = false;
		Post->BlendRadius = 0.f;
		Post->Settings.bOverride_ColorGain = true;
		Post->Settings.ColorGain = FVector4(0.80, 0.62, 0.46, 1.0);
		Post->Settings.bOverride_ColorContrast = true;
		Post->Settings.ColorContrast = FVector4(1.12, 1.12, 1.12, 1.0);
		Post->Settings.bOverride_VignetteIntensity = true;
		Post->Settings.VignetteIntensity = 0.65f;
		Post->Settings.bOverride_BloomIntensity = true;
		Post->Settings.BloomIntensity = 1.1f;
		Post->Settings.bOverride_AmbientOcclusionIntensity = true;
		Post->Settings.AmbientOcclusionIntensity = 0.9f;
		Post->Settings.bOverride_AmbientOcclusionRadius = true;
		Post->Settings.AmbientOcclusionRadius = 70.f;
		Post->RegisterComponent();
	}

	// ---- Figuren und Beschriftungen
	StammProps.Add(InnLabel(World, OnFloor(RoundAt, 128.f), TEXT("STAMMTISCH"), 12.f));
	SpawnPuppet(OnFloor(RoundAt + FVector2D(100.f, 0.f), -3.f), 180.f, Regulars[0], true);
	SpawnPuppet(OnFloor(RoundAt + FVector2D(0.f, -100.f), -3.f), 90.f, Regulars[1], true);
	SpawnPuppet(OnFloor(RoundAt + FVector2D(0.f, 100.f), -3.f), -90.f, Regulars[2], true);
	StammProps.Add(InnLabel(World, OnFloor(RoundAt + FVector2D(100.f, 0.f), 190.f), Figures[Regulars[0]].Name, 13.f));
	StammProps.Add(InnLabel(World, OnFloor(RoundAt + FVector2D(0.f, -100.f), 190.f), Figures[Regulars[1]].Name, 13.f));
	StammProps.Add(InnLabel(World, OnFloor(RoundAt + FVector2D(0.f, 100.f), 190.f), Figures[Regulars[2]].Name, 13.f));

	// Wirtin hinter der Theke
	SpawnPuppet(OnFloor(FVector2D(350.f, 40.f), 0.f), 180.f, Hanni, false);
	InnLabel(World, OnFloor(FVector2D(350.f, 40.f), 200.f), Figures[Hanni].Name, 13.f);
}

// ------------------------------------------------------------------ Kommen und Gehen

void ASTBGameMode::EnterInn(APlayerController* PC, ASTBWalker* Walker)
{
	if (!bInnBuilt)
	{
		BuildInn();
	}
	ClearInn();
	bInn = true;
	bOutside = false;
	ChatWith = -1;
	const float Ox = static_cast<float>(InnAt.X);
	const float Oy = static_cast<float>(InnAt.Y);
	auto Rect = [Ox, Oy](float X0, float Y0, float X1, float Y1) { return FSTBRect{ Ox + X0, Oy + Y0, Ox + X1, Oy + Y1 }; };
	const TArray<FSTBRect> Floor = { Rect(-590, -490, 390, 490) };
	TArray<FSTBRect> Furniture = { Rect(215, -500, 400, 500) }; // Theke und Küche
	for (const FVector2D& At : TableAt)
	{
		Furniture.Add(Rect(At.X - 60, At.Y - 60, At.X + 105, At.Y + 60));
	}
	Furniture.Add(Rect(RoundAt.X - 80, RoundAt.Y - 130, RoundAt.X + 125, RoundAt.Y + 130));
	Walker->SetHome(Floor, Furniture);
	Walker->WalkSpeed = bFit || SkillLevel[3] >= 2 ? 460.f : 380.f;
	Walker->SetActorLocationAndRotation(InnAt + FVector(-500.f, 0.f, 90.f), FRotator::ZeroRotator);
	GEngine->ClearOnScreenDebugMessages();
	Tell(((OwnedBranches & 2) != 0) ? TEXT("Dein Wirtshaus. Hanni hilft dir noch in den ersten Wochen.") : TEXT("Hanni: Magst du heute die Wirtschaft machen?"), FColor::Cyan);
}

void ASTBGameMode::LeaveInn(APlayerController* PC, ASTBWalker* Walker)
{
	ClearInn();
	SetCursor(PC, false);
	GoOutside(Walker);
	Walker->SetActorLocationAndRotation(FVector(5480.f, 3250.f, 90.f), FRotator(0.f, 0.f, 0.f));
}

void ASTBGameMode::ClearInn()
{
	for (int32 i = 0; i < 3; ++i)
	{
		EmptyTable(i);
	}
	// Hanni wieder hinter die Theke
	MoveHanni(FVector2D(350.f, 40.f) - HanniPos, 180.f);
	AnimateHanni(false);
	HanniPath.Reset();
	HanniTable = -1;
	EndHanniWork();
	CarryHanni(-1);
	HanniPhase = 0;
	WalkingGuest = -1;
	SongLine = -1;
	if (Audio) { Audio->Stop(ASTBAudio::Song); }
	TalkLine = -1;
	bInn = false;
	bInnOpen = false;
	bHanniRuns = false;
	bWantShift = false;
	Till.bOpen = false;
	PayTable = -1;
	Tray.Reset();
	PourKind = -1;
	PourLevel = 0.f;
	PanDish[0] = -1;
	PanDish[1] = -1;
	RoundOrder = -1;
	LeaveArmed = 0.f;
	if (ASTBWalker* Walker = HomeWalker.Get())
	{
		Walker->bNoLook = false;
	}
}

void ASTBGameMode::EmptyTable(int32 Index)
{
	if (Tables[Index].Figure >= 0)
	{
		RemovePuppet(Tables[Index].Figure, OnFloor(Tables[Index].Pos, 130.f));
	}
	Tables[Index] = FSTBTable();
	ShowServed(Index, -1);
	if (PayTable == Index)
	{
		PayTable = -1;
		Till.bOpen = false;
	}
}

// Geh- oder Steh-Bewegung für den Gast an diesem Tisch
void ASTBGameMode::PlayGuest(int32 Index, bool bWalk)
{
	for (FSTBPuppet& Puppet : Puppets)
	{
		UAnimSequence* Anim = bWalk ? Puppet.Walk.Get() : Puppet.Idle.Get();
		if (Puppet.Figure != Tables[Index].Figure || !Puppet.Mouth.IsValid() || !Anim || FVector::Dist2D(Puppet.Mouth->GetActorLocation(), OnFloor(Tables[Index].Pos, 0.f)) > 60.f)
		{
			continue;
		}
		for (const TWeakObjectPtr<AActor>& Part : Puppet.Parts)
		{
			if (const ASkeletalMeshActor* Body = Cast<ASkeletalMeshActor>(Part.Get()))
			{
				Body->GetSkeletalMeshComponent()->PlayAnimation(Anim, true);
			}
		}
	}
}

// Gast ein Stück weitergehen lassen; am Ziel stellt er sich an die Schank oder setzt sich
void ASTBGameMode::WalkGuest(int32 Index, float DeltaSeconds)
{
	FSTBTable& T = Tables[Index];
	const FVector2D To = T.Path[0] - T.Pos;
	const float Distance = static_cast<float>(To.Size());
	const float Step = FMath::Min(170.f * DeltaSeconds, Distance);
	const FVector2D Move = Distance > 0.1f ? To / Distance * Step : FVector2D::ZeroVector;
	const float Yaw = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X)));
	for (FSTBPuppet& Puppet : Puppets)
	{
		if (Puppet.Figure != T.Figure || !Puppet.Mouth.IsValid() || FVector::Dist2D(Puppet.Mouth->GetActorLocation(), OnFloor(T.Pos, 0.f)) > 60.f)
		{
			continue;
		}
		const FVector Shift(Move.X, Move.Y, 0.f);
		for (const TWeakObjectPtr<AActor>& Part : Puppet.Parts)
		{
			if (AActor* Actor = Part.Get())
			{
				Actor->AddActorWorldOffset(Shift);
				if (Actor->IsA<ASkeletalMeshActor>() && Distance > 1.f)
				{
					Actor->SetActorRotation(FRotator(0.f, Yaw - 90.f, 0.f));
				}
			}
		}
		if (Puppet.Label.IsValid())
		{
			Puppet.Label->AddActorWorldOffset(Shift);
		}
		Puppet.Base += Shift;
	}
	T.Pos += Move;
	if (Distance - Step > 1.f)
	{
		return;
	}
	T.Path.RemoveAt(0);
	if (T.Path.Num() > 0)
	{
		return;
	}
	WalkingGuest = -1;
	// beim Tisch: hinsetzen
	const FVector2D Seat = TableAt[Index] + FVector2D(72.f, 0.f);
	RemovePuppet(T.Figure, OnFloor(T.Pos, 130.f));
	T.Pos = Seat;
	T.bSeated = true;
	SpawnPuppet(OnFloor(Seat, -3.f), 180.f, T.Figure, true);
	Puppets.Last().Label = InnLabel(GetWorld(), OnFloor(Seat, 190.f), Figures[T.Figure].Name, 16.f);
}

// Bestellung aufnehmen (Hanni oder du am Tisch)
void ASTBGameMode::TakeOrder(int32 Index)
{
	FSTBTable& T = Tables[Index];
	T.State = 2;
	T.Left = (T.Order < 3 ? 60.f : 80.f) + ((Goods & 2) != 0 ? 20.f : 0.f);
	GuestSays(T.Figure, Greet[T.Figure].Lines[FMath::RandRange(0, Greet[T.Figure].Num - 1)]);
	Tell(FString::Printf(TEXT("Tisch %d bestellt: %s"), Index + 1, ItemName(T.Order, WeekMenuId)), FColor::Yellow);
}

void ASTBGameMode::ServeTable(int32 Index)
{
	FSTBTable& T = Tables[Index];
	ShowServed(Index, T.Order);
	T.Price += T.Order < 3 ? DrinkPrice[T.Order] : WeekMenus[WeekMenuId].Price[T.Order - 3];
	T.State = 3;
	T.Left = FMath::FRandRange(8.f, 14.f);
	GuestSays(T.Figure, Figures[T.Figure].Happy[FMath::RandRange(0, 1)]);
}

void ASTBGameMode::MoveHanni(const FVector2D& Step, float Yaw)
{
	for (FSTBPuppet& Puppet : Puppets)
	{
		if (Puppet.Figure != Hanni || FVector::Dist2D(Puppet.Base, InnAt) > 900.f)
		{
			continue;
		}
		const FVector Shift(Step.X, Step.Y, 0.f);
		for (const TWeakObjectPtr<AActor>& Part : Puppet.Parts)
		{
			if (AActor* Actor = Part.Get())
			{
				Actor->AddActorWorldOffset(Shift);
				if (Actor->IsA<ASkeletalMeshActor>())
				{
					Actor->SetActorRotation(FRotator(0.f, Yaw - 90.f, 0.f));
				}
			}
		}
		if (Puppet.Label.IsValid())
		{
			Puppet.Label->AddActorWorldOffset(Shift);
		}
		Puppet.Base += Shift;
	}
	HanniPos += Step;
}

void ASTBGameMode::AnimateHanni(bool bWalk)
{
	for (FSTBPuppet& Puppet : Puppets)
	{
		UAnimSequence* Anim = bWalk ? Puppet.Walk.Get() : Puppet.Idle.Get();
		if (Puppet.Figure != Hanni || !Anim || FVector::Dist2D(Puppet.Base, InnAt) > 900.f)
		{
			continue;
		}
		for (const TWeakObjectPtr<AActor>& Part : Puppet.Parts)
		{
			if (const ASkeletalMeshActor* Body = Cast<ASkeletalMeshActor>(Part.Get()))
			{
				Body->GetSkeletalMeshComponent()->PlayAnimation(Anim, true);
			}
		}
	}
}

// Wirtin Hanni: Wenn du nichts tust, macht sie alles selbst. Was schon am Tablett ist, trägt sie sofort hin.
void ASTBGameMode::UpdateHanni(float DeltaSeconds)
{
	const FVector2D Home(350.f, 40.f);
	const FVector2D Gap(150.f, 50.f); // zwischen Theke und Herd hinaus
	const FVector2D Aisle(70.f, 50.f);
	auto Out = [&](int32 Where)
	{
		TArray<FVector2D> Path = { Gap, Aisle };
		if (Where < 2)
		{
			const float Side = Where == 0 ? -165.f : 165.f;
			Path.Append({ FVector2D(70.f, Side), FVector2D(TableAt[Where].X, Side) });
		}
		else if (Where == 2)
		{
			Path.Append({ FVector2D(70.f, 0.f), FVector2D(-220.f, 0.f), FVector2D(TableAt[2].X, 165.f) });
		}
		else
		{
			Path.Append({ FVector2D(70.f, 0.f), FVector2D(-220.f, 0.f), FVector2D(RoundAt.X, -100.f) });
		}
		return Path;
	};

	for (const FSTBPuppet& Puppet : Puppets) // Füße auf die Dielen: Hanni und Gäste, die unterwegs sind
	{
		const bool bHost = Puppet.Figure == Hanni && FVector::Dist2D(Puppet.Base, InnAt) < 900.f;
		bool bWalks = false;
		for (const FSTBTable& T : Tables)
		{
			bWalks |= T.Figure == Puppet.Figure && T.Path.Num() > 0 && FVector::Dist2D(Puppet.Base, OnFloor(T.Pos, 0.f)) < 80.f;
		}
		if (bHost || bWalks)
		{
			for (const TWeakObjectPtr<AActor>& Part : Puppet.Parts)
			{
				KeepFeetOnFloor(Part.Get(), static_cast<float>(InnAt.Z) + 4.5f);
			}
		}
	}

	RoundWait = RoundOrder >= 0 ? RoundWait + DeltaSeconds : 0.f;
	for (FSTBTable& T : Tables)
	{
		T.Wait = T.State == T.Seen ? T.Wait + DeltaSeconds : 0.f;
		T.Seen = T.State;
	}

	if (HanniPhase == 0) // frei: was ist am dringendsten?
	{
		if (!bInnOpen)
		{
			return;
		}
		auto Find = [this](int32 State, float MinWait)
		{
			for (int32 i = 0; i < 3; ++i)
			{
				if (Tables[i].State == State && Tables[i].bSeated && Tables[i].Path.Num() == 0 && Tables[i].Wait >= MinWait && PayTable != i)
				{
					return i;
				}
			}
			return -1;
		};
		int32 Ready = -1;
		for (int32 i = 0; i < 3; ++i)
		{
			if (Tables[i].State == 2 && Tables[i].bSeated && Tray.Contains(Tables[i].Order)) { Ready = i; break; }
		}
		int32 i = -1;
		if ((i = Find(5, 2.f)) >= 0) { HanniJob = 3; }
		else if (Ready >= 0) { i = Ready; HanniJob = 1; Tray.RemoveSingle(Tables[i].Order); }
		else if ((i = Find(1, 1.f)) >= 0) { HanniJob = 0; }
		else if ((i = Find(4, 6.f)) >= 0) { HanniJob = 2; }
		else if ((i = Find(2, 2.f)) >= 0) // selbst zapfen oder kochen
		{
			HanniJob = 1;
			HanniTable = i;
			const bool bFood = Tables[i].Order >= 3;
			HanniPath = { bFood ? FVector2D(334.f, 250.f) : FVector2D(338.f, -96.f) };
			HanniBusy = HanniBusyFull = bFood ? 8.f : 4.f;
			HanniPhase = 1;
			AnimateHanni(true);
			return;
		}
		else if (RoundOrder >= 0 && RoundWait > 5.f) { i = 3; HanniJob = 4; }
		else
		{
			return;
		}
		HanniTable = i;
		HanniPhase = 3;
		if (HanniJob == 4) // Stammtisch: erst zapfen
		{
			HanniPath = { FVector2D(338.f, -96.f) };
			HanniBusy = HanniBusyFull = 4.f;
			HanniPhase = 1;
			AnimateHanni(true);
			return;
		}
		if (HanniJob == 1) // schon fertig am Tablett
		{
			CarryHanni(Tables[i].Order);
		}
	}

	if (HanniPhase == 2) // richtet die Bestellung her
	{
		const bool bFood = HanniJob == 1 && Tables[HanniTable].Order >= 3;
		HanniBusy -= DeltaSeconds;
		AnimateHanniWork(DeltaSeconds, bFood, 1.f - FMath::Max(0.f, HanniBusy) / HanniBusyFull);
		if (HanniBusy > 0.f)
		{
			return;
		}
		EndHanniWork();
		CarryHanni(HanniJob == 4 ? 0 : Tables[HanniTable].Order);
		HanniPhase = 3;
	}

	if (HanniPhase == 3) // wartet, bis der Weg frei ist
	{
		if (WalkingGuest >= 0 && WalkingGuest < 3 && Tables[WalkingGuest].Path.Num() > 0)
		{
			return;
		}
		WalkingGuest = 3;
		HanniPath = Out(HanniTable);
		if (HanniPos.X > 300.f && FMath::Abs(HanniPos.Y - Home.Y) > 5.f)
		{
			HanniPath.Insert(Home, 0);
		}
		HanniPhase = 4;
		AnimateHanni(true);
	}

	if (HanniPath.Num() > 0)
	{
		const FVector2D To = HanniPath[0] - HanniPos;
		const float Distance = static_cast<float>(To.Size());
		const float Step = FMath::Min(220.f * DeltaSeconds, Distance);
		if (Distance > 1.f)
		{
			MoveHanni(To / Distance * Step, static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X))));
		}
		if (Distance - Step <= 1.f)
		{
			HanniPath.RemoveAt(0);
		}
		if (HanniPath.Num() > 0)
		{
			return;
		}
	}

	if (HanniPhase == 1) // an Zapfhahn oder Herd
	{
		MoveHanni(FVector2D::ZeroVector, 180.f);
		AnimateHanni(false);
		HanniPhase = 2;
		StartHanniWork(HanniJob == 1 && Tables[HanniTable].Order >= 3);
	}
	else if (HanniPhase == 4) // angekommen: erledigen und zurück
	{
		const int32 i = HanniTable;
		CarryHanni(-1);
		if (HanniJob == 0 && Tables[i].State == 1)
		{
			TakeOrder(i);
		}
		else if (HanniJob == 1 && Tables[i].State == 2)
		{
			ServeTable(i);
		}
		else if (HanniJob == 2 && Tables[i].State == 4 && PayTable != i)
		{
			Cash(Tables[i].Price);
			++GuestsServed;
			AddRuf(1);
			Tell(FString::Printf(TEXT("Hanni hat Tisch %d kassiert."), i + 1), FColor::Green);
			EmptyTable(i);
		}
		else if (HanniJob == 3 && Tables[i].State == 5)
		{
			Tell(TEXT("Hanni hat den Raufbold hinausgeworfen."), FColor::Green);
			AddRuf(1);
			EmptyTable(i);
		}
		else if (HanniJob == 4 && RoundOrder >= 0)
		{
			Cash(DrinkPrice[RoundOrder] * 3);
			RoundOrder = -1;
			RoundTime = FMath::FRandRange(45.f, 70.f);
		}
		UE_LOG(LogTemp, Display, TEXT("STB: Hanni erledigt Aufgabe %d bei %d (bedient %d)"), HanniJob, i, GuestsServed);
		HanniPath = Out(i);
		HanniPath.Pop();
		Algo::Reverse(HanniPath);
		HanniPath.Add(Home);
		HanniPhase = 5;
	}
	else if (HanniPhase == 5) // daheim: wieder zum Gastraum schauen
	{
		MoveHanni(FVector2D::ZeroVector, 180.f);
		AnimateHanni(false);
		HanniPhase = 0;
		HanniTable = -1;
		WalkingGuest = -1;
	}
}
void ASTBGameMode::ShowServed(int32 Index, int32 Kind)
{
	for (int32 k = 0; k < 5; ++k)
	{
		if (Kind >= 0 && k != Kind)
		{
			continue;
		}
		for (const TWeakObjectPtr<AActor>& Part : TableServed[Index][k])
		{
			if (Part.IsValid())
			{
				Part->SetActorHiddenInGame(Kind < 0);
			}
		}
	}
}

void ASTBGameMode::GuestSays(int32 Figure, const TCHAR* Text)
{
	ShowSubtitle(Figure, Text, 5.5f);
	if (Audio && !Audio->IsSpeaking() && ChatWith < 0)
	{
		Audio->Say(Figure, Text);
	}
}

void ASTBGameMode::GetInnHudInfo(FString& OutSummary, FString& OutTables, float& OutPourPct, FString& OutPourName, float& OutPan0Pct, FString& OutPan0Name, float& OutPan1Pct, FString& OutPan1Name) const
{
	FString Carry;
	for (const int32 Item : Tray)
	{
		Carry += Carry.IsEmpty() ? TEXT("") : TEXT(" & ");
		Carry += ItemName(Item, WeekMenuId);
	}
	OutSummary = FString::Printf(TEXT("Wirtshaus (%s)  |  Gäste: %d/%d (zufrieden %d, verloren %d)  |  Kassa: %d €  |  Tablett: %s"),
		WeekMenus[WeekMenuId].Name, GuestsCome, GuestsTotal, GuestsServed, GuestsLost, Money, Carry.IsEmpty() ? TEXT("leer") : *Carry);

	if (bHanniRuns)
	{
		OutSummary = TEXT("Hanni führt das Wirtshaus (8 bis 23 Uhr)  |  ENTER: selbst arbeiten");
	}

	OutTables.Reset();
	for (int32 i = 0; i < 3; ++i)
	{
		const FSTBTable& T = Tables[i];
		const int32 Sec = FMath::Max(0, FMath::CeilToInt(T.Left));
		const FString What = T.State == 0 ? FString(TEXT("frei"))
			: T.State == 1 ? FString::Printf(TEXT("bestellt (%d s)"), Sec)
			: T.State == 2 ? FString::Printf(TEXT("wartet auf %s (%d s)"), ItemName(T.Order, WeekMenuId), Sec)
			: T.State == 3 ? FString(TEXT("isst/trinkt"))
			: T.State == 4 ? FString::Printf(TEXT("zahlt (%d s)"), Sec)
			: FString::Printf(TEXT("RAUFT! (%d s)"), Sec);
		OutTables += FString::Printf(TEXT("Tisch %d: %s   |   "), i + 1, *What);
	}
	OutTables += RoundOrder >= 0 ? FString::Printf(TEXT("Stammtisch: %s!"), Drinks[RoundOrder]) : TEXT("Stammtisch: versorgt");

	OutPourPct = PourKind >= 0 ? FMath::Clamp(PourLevel / 100.f, 0.f, 1.f) : -1.f;
	OutPourName = PourKind >= 0 ? Drinks[PourKind] : TEXT("");

	auto FillPan = [&](int32 p, float& OutPct, FString& OutName)
	{
		if (PanDish[p] < 0)
		{
			OutPct = -1.f;
			OutName = TEXT("leer");
			return;
		}
		const float Need = CookTime(WeekMenuId, Goods) * (Craft(1, 2) ? 0.75f : 1.f);
		const float BurnAt = Need + (Craft(1, 3) ? 20.f : 10.f);
		if (PanTime[p] < Need)
		{
			OutPct = FMath::Clamp(PanTime[p] / FMath::Max(0.1f, Need), 0.f, 1.f);
			OutName = FString::Printf(TEXT("%s (brät noch %d s)"), ItemName(PanDish[p], WeekMenuId), FMath::CeilToInt(Need - PanTime[p]));
		}
		else if (PanTime[p] < BurnAt)
		{
			OutPct = 1.0f;
			OutName = FString::Printf(TEXT("%s (FERTIG! E drücken)"), ItemName(PanDish[p], WeekMenuId));
		}
		else
		{
			OutPct = 1.5f; // signalisiert verbrannt
			OutName = FString::Printf(TEXT("%s (VERBRANNT!)"), ItemName(PanDish[p], WeekMenuId));
		}
	};
	FillPan(0, OutPan0Pct, OutPan0Name);
	FillPan(1, OutPan1Pct, OutPan1Name);
}

// Während der Öffnungszeiten läuft das Wirtshaus von selbst: Hanni bedient, der Tag des Spielers bleibt unberührt
void ASTBGameMode::OpenForHanni()
{
	bInnOpen = true;
	bHanniRuns = true;
	UE_LOG(LogTemp, Display, TEXT("STB: Hanni sperrt auf (%.1f Uhr)"), WorldClockHours);
	GuestsTotal = MAX_int32;
	GuestsCome = 0;
	GuestsServed = 0;
	GuestsLost = 0;
	Brawls = 0;
	InnDamage = 0;
	NextGuest = 2.f;
	RoundTime = 40.f;
	BanterTime = 14.f;
	InnSingTime = 5.f;
	GEngine->ClearOnScreenDebugMessages();
	Tell(TEXT("Hanni hat offen (8 bis 23 Uhr). ENTER: selbst mitarbeiten."), FColor::Green);
}

void ASTBGameMode::CloseForHanni()
{
	UE_LOG(LogTemp, Display, TEXT("STB: Hanni sperrt zu (%.1f Uhr, bedient %d, Kassa %d)"), WorldClockHours, GuestsServed, Money);
	ClearInn();
	bInn = true;
	GEngine->ClearOnScreenDebugMessages();
}

void ASTBGameMode::StartInnShift()
{
	bHanniRuns = false;
	bWantShift = false;
	bInnOpen = true;
	GuestsTotal = FMath::Max(6, 8 + Ruf / 20 + WeekMenus[WeekMenuId].Guests) + (DayEvent == 3 ? 3 : 0);
	GuestsCome = 0;
	GuestsServed = 0;
	GuestsLost = 0;
	Brawls = 0;
	InnDamage = 0;
	TillCents = 0;
	Money = 0;
	NextGuest = 2.f;
	RoundTime = 40.f;
	BanterTime = 14.f;
	InnSingTime = 5.f;
	GEngine->ClearOnScreenDebugMessages();
	Tell(FString::Printf(TEXT("Aufgesperrt! %s. Heute kommen etwa %d Gäste."), WeekMenus[WeekMenuId].Name, GuestsTotal), FColor::Green);
}

// ------------------------------------------------------------------ Tische

void ASTBGameMode::UpdateTables(float DeltaSeconds, APlayerController* PC)
{
	// Neuer Gast auf einen freien Tisch
	NextGuest -= DeltaSeconds;
	// neuer Gast erst, wenn gerade niemand unterwegs ist
	const bool bBusy = Tables[0].Path.Num() + Tables[1].Path.Num() + Tables[2].Path.Num() > 0;
	if (NextGuest <= 0.f && GuestsCome < GuestsTotal && !bBusy)
	{
		TArray<int32> Free;
		for (int32 i = 0; i < 3; ++i)
		{
			if (Tables[i].State == 0) { Free.Add(i); }
		}
		if (Free.Num() > 0)
		{
			const int32 i = Free[FMath::RandRange(0, Free.Num() - 1)];
			// der vierte und der neunte Gast suchen Streit
			const bool bRowdy = GuestsCome == 3 || GuestsCome == 8;
			int32 Figure = -1;
			for (int32 Try = 0; Try < 20; ++Try)
			{
				Figure = bRowdy ? Rowdies[FMath::RandRange(0, 2)] : Customers[FMath::RandRange(0, static_cast<int32>(UE_ARRAY_COUNT(Customers)) - 1)];
				if (Tables[0].Figure != Figure && Tables[1].Figure != Figure && Tables[2].Figure != Figure)
				{
					break;
				}
			}
			FSTBTable& T = Tables[i];
			T.Figure = Figure;
			T.State = 1;
			T.Order = FMath::FRand() < 0.5f ? FMath::RandRange(0, 2) : FMath::RandRange(3, 4);
			T.Left = (Goods & 2) != 0 ? 60.f : 45.f;
			// kommt bei der Tür herein und setzt sich an seinen Tisch
			const FVector2D Door(-540.f, 0.f);
			T.Pos = Door;
			T.bSeated = false;
			const FVector2D Seat = TableAt[i] + FVector2D(72.f, 0.f);
			const float Front = static_cast<float>(TableAt[i].X) + 115.f; // vor der Bank, nicht hindurch
			T.Path = i < 2 ? TArray<FVector2D>{ FVector2D(70.f, 0.f), FVector2D(70.f, Seat.Y), FVector2D(Front, Seat.Y) } : TArray<FVector2D>{ FVector2D(70.f, 0.f), FVector2D(Front, 0.f), FVector2D(Front, Seat.Y) };
			SpawnPuppet(OnFloor(Door, -3.f), 0.f, Figure, false);
			Puppets.Last().Label = InnLabel(GetWorld(), OnFloor(Door, 190.f), Figures[Figure].Name, 16.f);
			++GuestsCome;
			if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("piep"), 0.25f); }
		}
		NextGuest = FMath::FRandRange(7.f, 13.f);
	}

	for (int32 i = 0; i < 3; ++i)
	{
		FSTBTable& T = Tables[i];
		if (T.State == 0)
		{
			continue;
		}
		if (T.Path.Num() > 0)
		{
			// unterwegs läuft keine Wartezeit; die anderen warten, bis der Weg frei ist
			if (WalkingGuest < 0 || (WalkingGuest < 3 && Tables[WalkingGuest].Path.Num() == 0))
			{
				WalkingGuest = i;
				PlayGuest(i, true);
			}
			if (WalkingGuest == i)
			{
				WalkGuest(i, DeltaSeconds);
			}
			continue;
		}
		// "Geduldige Gäste": beim Warten läuft die Zeit langsamer
		const bool bWaits = T.State == 1 || T.State == 2 || T.State == 4;
		T.Left -= (HanniPhase > 0 && HanniTable == i ? 0.f : DeltaSeconds) * (bWaits && ((OwnedBranches & 2) != 0) && SkillLevel[2] >= 2 ? 0.7f : 1.f);
		const bool bRowdy = T.Figure == Kevin || T.Figure == Mario || T.Figure == Dominik;
		if (T.State == 3 && T.Left <= 0.f)
		{
			if (bRowdy)
			{
				T.State = 5;
				T.Left = 16.f;
				T.Shoves = 0;
				++Brawls;
				GuestSays(T.Figure, Figures[T.Figure].Angry[FMath::RandRange(0, 2)]);
				Tell(FString::Printf(TEXT("RAUFEREI an Tisch %d! Geh hin und drück dreimal E!"), i + 1), FColor::Red);
			}
			else if (!T.bSecond && FMath::FRand() < 0.35f)
			{
				T.bSecond = true;
				T.State = 1;
				T.Order = FMath::RandRange(0, 2);
				T.Left = (Goods & 2) != 0 ? 60.f : 45.f;
			}
			else
			{
				T.State = 4;
				T.Left = 60.f;
			}
		}
		else if (T.State == 5 && T.Left <= 0.f)
		{
			InnDamage += 60;
			AddRuf(-3);
			++GuestsLost;
			Tell(TEXT("Ein Sessel ist hin und zwei Gläser auch: 60 Euro Schaden."), FColor::Red);
			EmptyTable(i);
			for (FSTBTable& Other : Tables)
			{
				if (Other.State == 1 || Other.State == 2 || Other.State == 4) { Other.Left -= 15.f; }
			}
		}
		else if ((T.State == 1 || T.State == 2 || T.State == 4) && T.Left <= 0.f && PayTable != i)
		{
			GuestSays(T.Figure, Figures[T.Figure].Angry[FMath::RandRange(0, 2)]);
			Tell(T.State == 4 ? TEXT("Geht, ohne zu zahlen! Zechpreller!") : TEXT("Zu lange gewartet: Der Gast geht."), FColor::Red);
			AddRuf(-2);
			++GuestsLost;
			EmptyTable(i);
		}
	}

	// Stammtisch hat Durst und lässt anschreiben
	RoundTime -= DeltaSeconds;
	if (RoundOrder < 0 && RoundTime <= 0.f)
	{
		RoundOrder = FMath::RandRange(0, 2);
		Tell(FString::Printf(TEXT("Stammtisch: Noch ein %s!"), Drinks[RoundOrder]), FColor::Yellow);
	}
}

// Münzautomat beim Kassieren, wie im Bus
void ASTBGameMode::UpdatePaying(APlayerController* PC, ASTBWalker* Walker)
{
	if (PayTable >= 0 && (Tables[PayTable].State != 4 || FVector::Dist2D(Walker->GetActorLocation(), OnFloor(TableAt[PayTable], 90.f)) > 330.f))
	{
		PayTable = -1;
		Till.bOpen = false;
	}
	SetCursor(PC, Till.bOpen);
	Walker->bNoLook = Till.bOpen;
	if (PayTable < 0)
	{
		return;
	}
	const bool bDone = RunTill(PC, Tables[PayTable].Figure);
	if (bDone)
	{
		++GuestsServed;
		if (!bHanniRuns) { AddXP(8); } // Gast bedient
		if (Craft(1, 5))
		{
			Money += 3; // "Haubenküche"
		}
		AddRuf(1);
		EmptyTable(PayTable);
		SetCursor(PC, false);
		Walker->bNoLook = false;
	}
}

// Klicks am Münzautomaten, für Wirtshaus und Werkstatt
bool ASTBGameMode::RunTill(APlayerController* PC, int32 Payer)
{
	float MouseX = 0.f;
	float MouseY = 0.f;
	const ASTBHud* Hud = Cast<ASTBHud>(PC->GetHUD());
	const int32 Code = Hud && PC->WasInputKeyJustPressed(EKeys::LeftMouseButton) && PC->GetMousePosition(MouseX, MouseY) ? Hud->ButtonAt(MouseX, MouseY) : 0;
	if (Code == ASTBHud::CardButton && Till.bCard)
	{
		if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("piep"), 0.5f); }
		Cash(Till.Price);
		Tell(TEXT("PIEP. Karte bezahlt."), FColor::Green);
		return true;
	}
	if (Code > 0 && !Till.bCard && Till.Coins.Num() < 14)
	{
		Till.Coins.Add(Code);
		Till.Sum += Code;
		if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("muenze"), 0.6f); }
	}
	else if (Code == ASTBHud::BackButton && Till.Coins.Num() > 0)
	{
		Till.Sum -= Till.Coins.Pop();
	}
	else if (Code == ASTBHud::GiveButton && !Till.bCard)
	{
		const int32 Over = Till.Sum - (Till.Given - Till.Price);
		if (Over < 0)
		{
			GuestSays(Payer, TEXT("He, da fehlt was beim Rückgeld!"));
			AddRuf(-1);
		}
		else
		{
			const int32 Tip = Over == 0 ? 100 : 0;
			Cash(Till.Price - Over + Tip);
			Tell(Over == 0 ? FString(TEXT("Stimmt genau. 1 Euro Trinkgeld!")) : FString::Printf(TEXT("Zu viel zurückgegeben: %d,%02d Euro futsch."), Over / 100, Over % 100), Over == 0 ? FColor::Green : FColor::Red);
			return true;
		}
	}
	return false;
}

// ------------------------------------------------------------------ Schicht

void ASTBGameMode::UpdateInn(float DeltaSeconds, APlayerController* PC, ASTBWalker* Walker, ASTBBus* Bus)
{
	const FVector Here = Walker->GetActorLocation() - InnAt;
	const FVector Forward = Walker->GetActorForwardVector();
	const int32 Week = (Day - 1) / 6 + 1;

	// Was ist vor mir? 0-2 Tische, 3 Schank, 4 Herd, 5 Stammtisch, 6 Hanni, 7 Tür
	FVector2D Spots[] = { TableAt[0], TableAt[1], TableAt[2], TapAt, StoveAt, RoundAt, HostAt, ExitAt };
	Spots[6] = HanniPos; // Hanni ist anzureden, wo sie gerade ist
	int32 Target = INDEX_NONE;
	float Best = 1000.f;
	for (int32 i = 0; i < 8; ++i)
	{
		const float Dx = static_cast<float>(Spots[i].X - Here.X);
		const float Dy = static_cast<float>(Spots[i].Y - Here.Y);
		const float Distance = FMath::Sqrt(Dx * Dx + Dy * Dy);
		const float Reach = i == 5 ? 260.f : 210.f;
		const float Aim = Dx * static_cast<float>(Forward.X) + Dy * static_cast<float>(Forward.Y);
		// was man anschaut, gewinnt
		const float Score = Distance * (2.f - Aim / FMath::Max(1.f, Distance));
		if (Distance < Reach && Aim > 0.4f * Distance && Score < Best)
		{
			Best = Score;
			Target = i;
		}
	}

	UpdateStammtisch(DeltaSeconds);
	UpdateSeatedArms();
	if (!bInnOpen && !bWantShift && IsInnHours() && ChatWith < 0)
	{
		SetCursor(PC, false);
		Walker->bNoLook = false;
		OpenForHanni();
		return;
	}
	// was Hanni allein umsetzt, bleibt ihr Geschäft
	struct FHannisOwn
	{
		int32& Value;
		const int32 Before;
		const bool bKeep;
		~FHannisOwn() { if (bKeep) { Value = Before; } }
	} OwnMoney{ Money, Money, bHanniRuns };

	if (!bInnOpen)
	{
		const bool bChoose = MenuWeek != Week;
		if (ChatWith < 0)
		{
			SetCursor(PC, true);
			Walker->bNoLook = true;
			float MouseX = 0.f;
			float MouseY = 0.f;
			const ASTBHud* Hud = Cast<ASTBHud>(PC->GetHUD());
			const int32 Code = Hud && PC->WasInputKeyJustPressed(EKeys::LeftMouseButton) && PC->GetMousePosition(MouseX, MouseY) ? Hud->ButtonAt(MouseX, MouseY) : 0;

			if (bChoose)
			{
				int32 Choice = PC->WasInputKeyJustPressed(EKeys::One) ? 0 : PC->WasInputKeyJustPressed(EKeys::Two) ? 1 : PC->WasInputKeyJustPressed(EKeys::Three) ? 2 : -1;
				if (Code >= ASTBHud::PCButton && Code < ASTBHud::PCButton + 3)
				{
					Choice = Code - ASTBHud::PCButton;
				}
				if (Choice >= 0)
				{
					WeekMenuId = Choice;
					MenuWeek = Week;
					GConfig->SetInt(*SlotSection(), TEXT("Wochenmenue"), WeekMenuId, GGameUserSettingsIni);
					GConfig->SetInt(*SlotSection(), TEXT("MenueWoche"), MenuWeek, GGameUserSettingsIni);
					GConfig->Flush(false, GGameUserSettingsIni);
					return;
				}
			}
			else if (PC->WasInputKeyJustPressed(EKeys::Enter) || Code == ASTBHud::ContinueButton)
			{
				SetCursor(PC, false);
				Walker->bNoLook = false;
				StartInnShift();
				return;
			}
			if (Code == ASTBHud::BackButton)
			{
				SetCursor(PC, false);
				Walker->bNoLook = false;
				LeaveInn(PC, Walker);
				return;
			}
		}
	}
	else
	{
		UpdateTables(DeltaSeconds, PC);
		for (int32 p = 0; p < 2; ++p)
		{
			if (PanDish[p] >= 0) { PanTime[p] += DeltaSeconds; }
		}
		UpdatePaying(PC, Walker);

		UpdateInnTalk(DeltaSeconds);

		// Tafel: was ist offen?
		FString Carry;
		for (const int32 Item : Tray)
		{
			Carry += Carry.IsEmpty() ? TEXT("") : TEXT(" und ");
			Carry += ItemName(Item, WeekMenuId);
		}
		if (!bHanniRuns) GEngine->AddOnScreenDebugMessage(1, 0.f, FColor::Yellow, FString::Printf(TEXT("Wirtshaus, Tag %d.  Gäste %d von %d, zufrieden %d, verloren %d.  Kassa %d Euro, Ruf %d.  Tablett: %s"), Day, GuestsCome, GuestsTotal, GuestsServed, GuestsLost, Money, Ruf, Carry.IsEmpty() ? TEXT("leer") : *Carry));
		FString List;
		for (int32 i = 0; i < 3; ++i)
		{
			const FSTBTable& T = Tables[i];
			const int32 Sec = FMath::Max(0, FMath::CeilToInt(T.Left));
			const FString What = T.State == 0 ? FString(TEXT("frei"))
				: T.State == 1 ? FString::Printf(TEXT("will bestellen (%d s)"), Sec)
				: T.State == 2 ? FString::Printf(TEXT("wartet auf %s (%d s)"), ItemName(T.Order, WeekMenuId), Sec)
				: T.State == 3 ? FString(TEXT("genießt"))
				: T.State == 4 ? FString::Printf(TEXT("will zahlen (%d s)"), Sec)
				: FString::Printf(TEXT("RAUFT! Noch %d s"), Sec);
			List += FString::Printf(TEXT("Tisch %d: %s     "), i + 1, *What);
		}
		if (RoundOrder >= 0)
		{
			List += FString::Printf(TEXT("Stammtisch: %s"), Drinks[RoundOrder]);
		}
		GEngine->AddOnScreenDebugMessage(2, 0.f, FColor::White, List);
		FString Pans;
		for (int32 p = 0; p < 2; ++p)
		{
			if (PanDish[p] < 0) { continue; }
			const float Rest = CookTime(WeekMenuId, Goods) * (Craft(1, 2) ? 0.75f : 1.f) - PanTime[p];
			Pans += Rest > 0.f ? FString::Printf(TEXT("Pfanne: %s noch %d s     "), ItemName(PanDish[p], WeekMenuId), FMath::CeilToInt(Rest))
				: Rest > -10.f ? FString::Printf(TEXT("Pfanne: %s FERTIG!     "), ItemName(PanDish[p], WeekMenuId))
				: FString::Printf(TEXT("Pfanne: %s VERBRANNT     "), ItemName(PanDish[p], WeekMenuId));
		}
		GEngine->AddOnScreenDebugMessage(4, 0.f, FColor::Orange, Pans);
	}

	UpdateHanni(DeltaSeconds);

	MoveCarried();

	// Beschriftungen drehen sich zum Spieler
	for (const FSTBPuppet& Puppet : Puppets)
	{
		if (Puppet.Label.IsValid())
		{
			const FVector To = Walker->GetActorLocation() - Puppet.Label->GetActorLocation();
			Puppet.Label->SetActorRotation(FRotator(0.f, static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X))), 0.f));
		}
	}

	if (ChatWith >= 0)
	{
		GEngine->AddOnScreenDebugMessage(3, 0.f, FColor::White, TEXT(""));
		UpdateChat(PC, Walker->GetActorLocation());
		return;
	}

	// Früher zusperren
	LeaveArmed = FMath::Max(0.f, LeaveArmed - DeltaSeconds);
	if (bHanniRuns)
	{
		if (!IsInnHours())
		{
			CloseForHanni();
			Tell(TEXT("Sperrstunde. Hanni sperrt zu."), FColor::Yellow);
			return;
		}
		if (PC->WasInputKeyJustPressed(EKeys::Enter))
		{
			CloseForHanni();
			bWantShift = true;
			return;
		}
	}
	else if (bInnOpen)
	{
		const bool bAllGone = GuestsCome >= GuestsTotal && Tables[0].State == 0 && Tables[1].State == 0 && Tables[2].State == 0;
		if (bAllGone)
		{
			EndInnDay(PC, Bus);
			return;
		}
		if (PC->WasInputKeyJustPressed(EKeys::Enter))
		{
			if (LeaveArmed > 0.f)
			{
				EndInnDay(PC, Bus);
				return;
			}
			LeaveArmed = 4.f;
			Tell(TEXT("Jetzt schon Sperrstunde? Drück nochmal ENTER."), FColor::Yellow);
		}
	}

	// Zapfen: Taste halten, zwischen 75 und 100 loslassen
	if (bInnOpen && Target == 3)
	{
		const int32 Held = PC->IsInputKeyDown(EKeys::One) ? 0 : PC->IsInputKeyDown(EKeys::Two) ? 1 : PC->IsInputKeyDown(EKeys::Three) ? 2 : -1;
		if (Held >= 0 && Tray.Num() < 2)
		{
			if (Held != PourKind)
			{
				PourKind = Held;
				PourLevel = 0.f;
			}
			PourLevel += DeltaSeconds * ((Goods & 4) != 0 ? 28.f : 40.f) * (Craft(1, 1) ? 0.75f : 1.f); // neuer Zapfhahn: ruhiger
			if (PourLevel > 100.f)
			{
				Tell(TEXT("Übergeschäumt! 1 Euro im Ausguss."), FColor::Red);
				Money -= 1;
				PourLevel = 0.f;
			}
		}
		else if (PourKind >= 0 && PourLevel >= 75.f)
		{
			Tray.Add(PourKind);
			Tell(FString::Printf(TEXT("%s ist am Tablett."), Drinks[PourKind]), FColor::Green);
			if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("muenze"), 0.3f); }
			PourKind = -1;
			PourLevel = 0.f;
		}
		FString Glass = TEXT("");
		for (int32 i = 0; i < 20; ++i)
		{
			Glass += i < static_cast<int32>(PourLevel / 5.f) ? TEXT("#") : i >= 15 ? TEXT("=") : TEXT(".");
		}
		SetPrompt(TEXT("SCHANK: 1 Bier, 2 Spritzer, 3 Apfelsaft gedrückt halten (im grünen Bereich loslassen)  |  E: Tablett leeren"));
		if (PC->WasInputKeyJustPressed(EKeys::E))
		{
			Tray.Reset();
			PourKind = -1;
			PourLevel = 0.f;
		}
		return;
	}
	PourKind = -1;
	PourLevel = 0.f;

	if (bInnOpen && Target == 4)
	{
		SetPrompt(FString::Printf(TEXT("HERD: 1 %s aufsetzen  |  2 %s aufsetzen  |  E: fertiges Essen nehmen"), WeekMenus[WeekMenuId].Dish[0], WeekMenus[WeekMenuId].Dish[1]));
		const int32 Dish = PC->WasInputKeyJustPressed(EKeys::One) ? 3 : PC->WasInputKeyJustPressed(EKeys::Two) ? 4 : -1;
		if (Dish >= 0)
		{
			const int32 Pan = PanDish[0] < 0 ? 0 : PanDish[1] < 0 ? 1 : -1;
			if (Pan < 0)
			{
				Tell(TEXT("Beide Pfannen sind voll."), FColor::Yellow);
			}
			else
			{
				PanDish[Pan] = Dish;
				PanTime[Pan] = 0.f;
			}
		}
		if (PC->WasInputKeyJustPressed(EKeys::E))
		{
			for (int32 p = 0; p < 2; ++p)
			{
				if (PanDish[p] < 0 || PanTime[p] < CookTime(WeekMenuId, Goods) * (Craft(1, 2) ? 0.75f : 1.f)) { continue; }
				if (PanTime[p] >= CookTime(WeekMenuId, Goods) * (Craft(1, 2) ? 0.75f : 1.f) + (Craft(1, 3) ? 20.f : 10.f))
				{
					Tell(TEXT("Verbrannt. Ab in den Mistkübel: 4 Euro."), FColor::Red);
					Money -= 4;
					PanDish[p] = -1;
				}
				else if (Tray.Num() < 2)
				{
					Tray.Add(PanDish[p]);
					Tell(FString::Printf(TEXT("%s ist am Tablett."), ItemName(PanDish[p], WeekMenuId)), FColor::Green);
					PanDish[p] = -1;
				}
				else
				{
					Tell(TEXT("Dein Tablett ist voll."), FColor::Yellow);
				}
				break;
			}
		}
		return;
	}

	FString Prompt;
	if (Target >= 0 && Target < 3 && bInnOpen)
	{
		const FSTBTable& T = Tables[Target];
		Prompt = T.Path.Num() > 0 ? TEXT("") : T.State == 1 ? TEXT("E: Bestellung aufnehmen") : T.State == 2 ? TEXT("E: servieren") : T.State == 4 ? TEXT("E: kassieren (dann mit der Maus)") : T.State == 5 ? TEXT("E E E: am Kragen packen und hinauswerfen") : TEXT("");
	}
	else if (Target == 5)
	{
		Prompt = bInnOpen && RoundOrder >= 0 && Tray.Contains(RoundOrder) ? TEXT("E: Stammtisch bedienen") : bInnOpen ? TEXT("E: zum Stammtisch setzen und reden") : TEXT("Der Stammtisch ist leer.");
	}
	else if (Target == 6)
	{
		Prompt = TEXT("E: mit Hanni reden");
	}
	else if (Target == 7)
	{
		Prompt = bInnOpen && !bHanniRuns ? TEXT("Erst zusperren: zweimal ENTER.") : TEXT("E: hinausgehen");
	}
	SetPrompt(Prompt);
	if (Target == INDEX_NONE || !PC->WasInputKeyJustPressed(EKeys::E))
	{
		return;
	}

	if (Target < 3 && bInnOpen)
	{
		FSTBTable& T = Tables[Target];
		if (T.Path.Num() > 0)
		{
			return; // Gast ist noch unterwegs
		}
		if (T.State == 1)
		{
			TakeOrder(Target);
		}
		else if (T.State == 2)
		{
			if (!Tray.Contains(T.Order))
			{
				Tell(FString::Printf(TEXT("Am Tablett fehlt: %s"), ItemName(T.Order, WeekMenuId)), FColor::Yellow);
				return;
			}
			Tray.RemoveSingle(T.Order);
			ServeTable(Target);
		}
		else if (T.State == 4 && PayTable != Target)
		{
			PayTable = Target;
			Till = FSTBTill();
			Till.bOpen = true;
			Till.Price = T.Price;
			Till.bCard = FMath::FRand() < 0.3f;
			Till.Given = Till.bCard ? 0 : T.Price <= 500 ? 500 : T.Price <= 1000 ? 1000 : T.Price <= 2000 ? 2000 : 5000;
			Till.Title = FString::Printf(TEXT("%s, Tisch %d"), Figures[T.Figure].Name, Target + 1);
		}
		else if (T.State == 5)
		{
			if (++T.Shoves >= (Craft(1, 4) ? 2 : 3))
			{
				GuestSays(T.Figure, Figures[T.Figure].Angry[FMath::RandRange(0, 2)]);
				Tell(TEXT("Hinausgeworfen! Die anderen Gäste klatschen."), FColor::Green);
				AddRuf(3);
				EmptyTable(Target);
			}
			else
			{
				Tell(T.Shoves == 1 ? TEXT("Am Kragen gepackt!") : TEXT("Noch einmal, er ist fast bei der Tür!"), FColor::Yellow);
				if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("piep"), 0.3f); }
			}
		}
	}
	else if (Target == 5)
	{
		if (bInnOpen && RoundOrder >= 0 && Tray.Contains(RoundOrder))
		{
			Tray.RemoveSingle(RoundOrder);
			Cash(DrinkPrice[RoundOrder] * 3);
			AddRuf(1);
			RoundOrder = -1;
			RoundTime = FMath::FRandRange(45.f, 70.f);
			Tell(TEXT("Stammtisch zufrieden. Die Runde ist bezahlt."), FColor::Green);
		}
		else
		{
			const int32 Who = Regulars[BanterNext++ % 3];
			StartChat(Who, Walker->GetActorLocation());
		}
	}
	else if (Target == 6)
	{
		StartChat(Hanni, Walker->GetActorLocation());
	}
	else if (Target == 7 && (!bInnOpen || bHanniRuns))
	{
		LeaveInn(PC, Walker);
	}
}

void ASTBGameMode::EndInnDay(APlayerController* PC, ASTBBus* Bus)
{
	if (((OwnedBranches & 2) == 0))
	{
		// Aushilfe bei Hanni: fairer Schichtlohn + Trinkgeldanteil + Freundschaft
		const int32 BaseWage = 120;
		const int32 GuestPay = GuestsServed * 35;
		const int32 TipShare = FMath::Max(0, Money / 2);
		const int32 Profit = BaseWage + GuestPay + TipShare - InnDamage;
		Account += Profit;
		AddXP(25);
		if (GuestsServed >= 3)
		{
			Hearts[Hanni] = FMath::Min(5, Hearts[Hanni] + 1);
		}
		LastProfit = Profit;
		Report = FString::Printf(TEXT("SPERRSTUNDE, Tag %d (Aushilfe bei Hanni)\n\nBediente Gäste:  %d     Verloren:  %d     Raufereien:  %d\n\nGrundlohn von Hanni:  %d Euro\nBedienungsprämie:  %d Euro\nTrinkgeld-Anteil:  %d Euro\nBruch & Schäden:  -%d Euro\n\nHeute verdient:  %d Euro"),
			Day, GuestsServed, GuestsLost, Brawls, BaseWage, GuestPay, TipShare, InnDamage, Profit);
		FinishDay(PC, Bus);
		return;
	}

	const FWeekMenu& Week = WeekMenus[WeekMenuId];
	const int32 Trade = DayTrade(GuestsServed * Week.PerGuest); // jeder Gast steht für viele über den ganzen Tag
	const int32 Kitty = Money;
	const int32 Supplies = Trade / 4;
	const int32 Fixed = SkillLevel[2] >= 4 ? 90 : 150;
	const int32 Income = Trade + Kitty;
	const int32 Taxes = FMath::Max(0, Income) / (SkillLevel[3] >= 4 ? 20 : 10);
	const int32 Profit = Income - Supplies - Fixed - InnDamage - Taxes + DayBonus();
	Account += Profit;
	AddXP(30); // Tag geschafft
	LastProfit = Profit;
	Report = FString::Printf(TEXT("SPERRSTUNDE, Tag %d (%s)\n\nZufriedene Gäste:  %d     Verloren:  %d     Raufereien:  %d\n\nUmsatz den Tag über:  %d Euro\nKassa und Trinkgeld:  %d Euro\nWareneinsatz:  -%d Euro\nAushilfe und Fixkosten:  -%d Euro\nSchäden:  -%d Euro\nAbgaben (vereinfacht):  -%d Euro\n\nHeute verdient:  %d Euro"),
		Day, Week.Name, GuestsServed, GuestsLost, Brawls, Trade, Kitty, Supplies, Fixed, InnDamage, Taxes, Profit);
	if (DayBonus() > 0)
	{
		Report += FString::Printf(TEXT("\nDarin durch deine Fähigkeiten:  %d Euro"), DayBonus());
	}
	FinishDay(PC, Bus);
}
