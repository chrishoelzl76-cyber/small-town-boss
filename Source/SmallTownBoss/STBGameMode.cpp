#include "STBGameMode.h"
#include "STBHud.h"
#include "STBDialog.h"
#include "STBAudio.h"
#include "STBLines.h"
#include "STBBus.h"
#include "STBWalker.h"
#include "STBShapes.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "Engine/SkyLight.h"
#include "Camera/PlayerCameraManager.h"
#include "Misc/ConfigCacheIni.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

using namespace STBLines;

namespace
{
	const TCHAR* Pick(const TCHAR* const* Lines, int32 Count)
	{
		return Lines[FMath::RandRange(0, Count - 1)];
	}
}

ASTBGameMode::ASTBGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true; // der Fähigkeitenbaum hält das Spiel an
	PrimaryActorTick.TickGroup = TG_PostUpdateWork; // nach der Kamera, damit die Hand ruhig bleibt
	DefaultPawnClass = ASTBBus::StaticClass();
	HUDClass = ASTBHud::StaticClass();
	CompanyNames[0] = TEXT("BUSDEPOT");
	CompanyNames[1] = TEXT("WIRTSHAUS");
	CompanyNames[2] = TEXT("WERKSTATT");
}

APawn* ASTBGameMode::SpawnDefaultPawnFor_Implementation(AController* NewPlayer, AActor* StartSpot)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return GetWorld()->SpawnActor<APawn>(ASTBBus::StaticClass(), BusParkingLocation(), FRotator(0.f, BusParkingYaw(), 0.f), Params);
}

void ASTBGameMode::StartPlay()
{
	SpawnLight();
	BuildTown();
	BuildWorkshop();
	BuildHands();
	Audio = GetWorld()->SpawnActor<ASTBAudio>();
	GConfig->GetBool(TEXT("SmallTownBoss"), TEXT("Fahrerin"), bFahrerin, GGameUserSettingsIni);
	GConfig->GetInt(TEXT("SmallTownBoss"), TEXT("LetzterSlot"), SaveSlot, GGameUserSettingsIni);
	SaveSlot = FMath::Clamp(SaveSlot, 0, 2);
	MigrateLegacySave();

	Hearts.Init(0, FigureCount);
	Talks.Init(0, FigureCount);
	ChatCount.Init(0, FigureCount * 5);
	LineCount.Init(0, FigureCount * 4);
	DlgDone.Init(0, STBDialog::TalkCount);
	DuoDone.Init(0, STBDialog::DuoCount);
	BuildRoom();
	BuildStreetLife();
	LoadGame();
	SpawnTraffic();
	GConfig->GetInt(*SlotSection(), TEXT("Ausbau"), Upgrades, GGameUserSettingsIni);
	Super::StartPlay();
}

void ASTBGameMode::SpawnLight()
{
	UWorld* World = GetWorld();

	ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>();
	Sun->GetLightComponent()->SetMobility(EComponentMobility::Movable);
	Sun->SetActorRotation(FRotator(-40.f, 30.f, 0.f));
	if (UDirectionalLightComponent* SunLight = Cast<UDirectionalLightComponent>(Sun->GetLightComponent()))
	{
		SunLight->ForwardShadingPriority = 1;
		SunLight->MarkRenderStateDirty();
	}

	Lights.Add(Sun);

	for (const float Yaw : { 150.f, 270.f })
	{
		ADirectionalLight* Fill = World->SpawnActor<ADirectionalLight>();
		Fill->GetLightComponent()->SetMobility(EComponentMobility::Movable);
		Fill->SetActorRotation(FRotator(-20.f, Yaw, 0.f));
		Fill->GetLightComponent()->SetCastShadows(false);
		Fill->GetLightComponent()->SetIntensity(2.f);
		Lights.Add(Fill);
	}

	World->SpawnActor<ASkyAtmosphere>();

	ASkyLight* Sky = World->SpawnActor<ASkyLight>();
	Sky->GetLightComponent()->SetMobility(EComponentMobility::Movable);
	SkyLightRef = Sky;
	Sky->GetLightComponent()->bRealTimeCapture = false;
	Sky->GetLightComponent()->MarkRenderStateDirty();
	Sky->GetLightComponent()->RecaptureSky();
}

void ASTBGameMode::BuildTown()
{
	UWorld* World = GetWorld();
	const FLinearColor Grass(0.05f, 0.18f, 0.03f);
	const FLinearColor Road(0.03f, 0.03f, 0.035f);

	GroundActor = STBShapes::Box(World, FVector(6000, 6000, -55), FVector(30000, 30000, 100), Grass);
	const float Side = 12000.f;
	STBShapes::Box(World, FVector(Side / 2, 0, -3), FVector(Side + 900, 900, 2), Road, false);
	STBShapes::Box(World, FVector(Side / 2, Side, -3), FVector(Side + 900, 900, 2), Road, false);
	STBShapes::Box(World, FVector(0, Side / 2, -2), FVector(900, Side + 900, 2), Road, false);
	STBShapes::Box(World, FVector(Side, Side / 2, -2), FVector(900, Side + 900, 2), Road, false);
	// Zentrum-Querstraßen (Nord-Süd- und Ost-West-Achse für dichten Stadtverkehr)
	STBShapes::Box(World, FVector(Side / 2, Side / 2, -3), FVector(820, Side + 820, 2), Road, false);
	STBShapes::Box(World, FVector(Side / 2, Side / 2, -2), FVector(Side + 820, 820, 2), Road, false);

	FRandomStream Random(1961);
	const FLinearColor Walls[] = { FLinearColor(0.7f, 0.55f, 0.25f), FLinearColor(0.6f, 0.6f, 0.55f), FLinearColor(0.45f, 0.15f, 0.1f), FLinearColor(0.2f, 0.3f, 0.45f) };
	for (float P = 2000.f; P <= Side - 2000.f; P += 1600.f)
	{
		for (const float Edge : { -1400.f, 1400.f, Side - 1400.f, Side + 1400.f })
		{
			const float H = Random.FRandRange(400.f, 800.f);
			STBShapes::Box(World, FVector(P, Edge, H / 2), FVector(900, 700, H), Walls[Random.RandRange(0, 3)]);
			Solids.Add(FSTBRect{ P - 480.f, Edge - 380.f, P + 480.f, Edge + 380.f });
			const float H2 = Random.FRandRange(400.f, 800.f);
			STBShapes::Box(World, FVector(Edge, P, H2 / 2), FVector(700, 900, H2), Walls[Random.RandRange(0, 3)]);
			Solids.Add(FSTBRect{ Edge - 380.f, P - 480.f, Edge + 380.f, P + 480.f });
		}
	}

	Stops = {
		{ TEXT("Hauptplatz"), FVector(5000, 0, 0) },
		{ TEXT("Wirtshaus"), FVector(Side, 6000, 0) },
		{ TEXT("Schule"), FVector(6000, Side, 0) },
		{ TEXT("Gewerbegebiet"), FVector(0, 6000, 0) },
	};
	for (int32 i = 0; i < Stops.Num(); ++i)
	{
		const FVector Sign = Stops[i].Location + FVector(0, 0, 150) + (i % 2 == 0 ? FVector(0, 600, 0) : FVector(600, 0, 0));
		STBShapes::Box(World, Sign, FVector(20, 20, 300), FLinearColor(0.3f, 0.3f, 0.3f), false);
		STBShapes::Box(World, Sign + FVector(0, 0, 170), FVector(80, 80, 60), FLinearColor(0.9f, 0.7f, 0.0f), false);
		AddWaiting(i, 2);
	}

	// Straßenlaternen entlang der Hauptstraßen
	const FLinearColor PoleColor(0.15f, 0.16f, 0.18f);
	const FLinearColor BulbOff(0.45f, 0.45f, 0.42f);
	for (float P = 1500.f; P <= Side - 1500.f; P += 2200.f)
	{
		const FVector LampSpots[4] = {
			FVector(P, 480.f, 0.f),
			FVector(P, Side - 480.f, 0.f),
			FVector(480.f, P, 0.f),
			FVector(Side - 480.f, P, 0.f)
		};
		for (const FVector& Base : LampSpots)
		{
			STBShapes::Box(World, Base + FVector(0.f, 0.f, 210.f), FVector(16, 16, 420), PoleColor, false);
			StreetLampBulbs.Add(STBShapes::Box(World, Base + FVector(0.f, 0.f, 425.f), FVector(46, 46, 22), BulbOff, false));
		}
	}
}

// ------------------------------------------------------------------ KI-Gegenverkehr (24 Fahrzeuge mit sichtbaren Fahrern)

void ASTBGameMode::ClearTraffic()
{
	for (FSTBTrafficCar& Car : TrafficCars)
	{
		for (const TWeakObjectPtr<AActor>& Part : Car.Parts)
		{
			if (Part.IsValid())
			{
				Part->Destroy();
			}
		}
	}
	TrafficCars.Reset();
}

bool ASTBGameMode::IsFigureInTraffic(int32 Figure) const
{
	if (Figure < 0 || Figure == Guest)
	{
		return false;
	}
	for (const FSTBTrafficCar& Car : TrafficCars)
	{
		if (Car.Figure == Figure)
		{
			return true;
		}
	}
	return false;
}

void ASTBGameMode::SpawnTraffic()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	ClearTraffic();

	// Hilfsfunktion: baut den Fahrer (3D-Modell wenn vorhanden, sonst Klotz-Fahrer) ins Fahrzeug
	auto AddDriverToCar = [&](FSTBTrafficCar& Car, float SeatX, float SeatY, float SeatZ, float ModelHeight = 100.f)
	{
		const int32 Fig = FMath::Clamp(Car.Figure, 0, FigureCount - 1);
		const FFigure& Who = Figures[Fig];
		const FLinearColor Skin(0.65f, 0.35f, 0.22f);
		const FLinearColor Dark(0.01f, 0.01f, 0.01f);
		const FLinearColor Straw(0.45f, 0.30f, 0.10f);
		const FLinearColor Uniform(0.02f, 0.04f, 0.12f);
		const FLinearColor Brass(0.35f, 0.22f, 0.05f);

		auto AddPart = [&](const FVector& Off, const FVector& Size, const FLinearColor& Col)
		{
			Car.Parts.Add(STBShapes::Box(World, FVector(0.f, 0.f, -3000.f), Size, Col, false));
			Car.Offsets.Add(Off);
			Car.YawOffsets.Add(0.f);
		};

		// Lenkrad vor dem Fahrer (bei 3D-Sitzmodell etwas höher auf Brust-/Handhöhe)
		const bool bHas3DDriver = (Car.Figure != Guest);
		if (!bHas3DDriver)
		{
			AddPart(FVector(SeatX + 26.f, SeatY, SeatZ + 12.f), FVector(6.f, 26.f, 26.f), Dark);
		}
		else if (SpawnDriverModel(Car.Figure, Car.Parts, Car.Offsets, Car.YawOffsets, FVector(SeatX - 4.f, SeatY, SeatZ - 10.f), ModelHeight))
		{
			// Lenkrad & Lenksäule vor dem sitzenden 3D-Fahrer
			AddPart(FVector(SeatX + 26.f, SeatY, SeatZ + 80.f), FVector(8.f, 28.f, 28.f), Dark);
			AddPart(FVector(SeatX + 32.f, SeatY, SeatZ + 62.f), FVector(10.f, 10.f, 34.f), Dark);
			return;
		}
		else
		{
			AddPart(FVector(SeatX + 26.f, SeatY, SeatZ + 12.f), FVector(6.f, 26.f, 26.f), Dark);
		}
		// Oberkörper & Schultern in der Jackenfarbe der Figur
		AddPart(FVector(SeatX, SeatY, SeatZ + 12.f), FVector(22.f, 34.f, 28.f), Who.Coat);
		// Arme nach vorne ans Lenkrad
		AddPart(FVector(SeatX + 14.f, SeatY - 14.f, SeatZ + 14.f), FVector(22.f, 8.f, 8.f), Who.Coat);
		AddPart(FVector(SeatX + 14.f, SeatY + 14.f, SeatZ + 14.f), FVector(22.f, 8.f, 8.f), Who.Coat);
		// Kopf
		AddPart(FVector(SeatX + 2.f, SeatY, SeatZ + 35.f), FVector(22.f, 22.f, 22.f), Skin);
		// Augen
		AddPart(FVector(SeatX + 13.f, SeatY - 5.f, SeatZ + 37.f), FVector(2.f, 4.f, 4.f), Dark);
		AddPart(FVector(SeatX + 13.f, SeatY + 5.f, SeatZ + 37.f), FVector(2.f, 4.f, 4.f), Dark);

		// Haare & Kopfbedeckung
		if (Who.Hat == 1)
		{
			// Kopftuch (Oma Resi, Bäckerin Leni)
			AddPart(FVector(SeatX, SeatY, SeatZ + 43.f), FVector(25.f, 25.f, 12.f), Who.Coat);
		}
		else if (Who.Hat == 2)
		{
			// Bauernhut (Sepp, Walter)
			AddPart(FVector(SeatX + 2.f, SeatY, SeatZ + 46.f), FVector(34.f, 34.f, 3.f), Straw);
			AddPart(FVector(SeatX + 2.f, SeatY, SeatZ + 51.f), FVector(22.f, 22.f, 9.f), Straw);
		}
		else if (Who.Hat == 3)
		{
			// Dienstkappe (Hubert, Karl, Toni, Ferdl)
			AddPart(FVector(SeatX + 2.f, SeatY, SeatZ + 47.f), FVector(24.f, 24.f, 7.f), Uniform);
			AddPart(FVector(SeatX + 14.f, SeatY, SeatZ + 45.f), FVector(9.f, 18.f, 2.f), Dark);
		}
		else if (Who.HairStyle != 4)
		{
			AddPart(FVector(SeatX + 1.f, SeatY, SeatZ + 47.f), FVector(24.f, 24.f, 7.f), Who.Hair);
			if (Who.HairStyle == 1)
			{
				AddPart(FVector(SeatX - 8.f, SeatY, SeatZ + 34.f), FVector(8.f, 24.f, 22.f), Who.Hair);
			}
		}
		if (Who.bGlasses)
		{
			AddPart(FVector(SeatX + 13.5f, SeatY, SeatZ + 37.f), FVector(2.f, 18.f, 5.f), Brass);
		}
		if (Who.bBeard)
		{
			AddPart(FVector(SeatX + 11.f, SeatY, SeatZ + 27.f), FVector(6.f, 16.f, 8.f), Who.Hair);
		}
	};

	// Kind: 0 PKW, 1 Traktor, 2 Lieferwagen, 3 Polizei, 4 Arzt-Kombi, 5 Langholz-LKW, 6 Überlandbus
	auto MakeTrafficVehicle = [&](FSTBTrafficCar& Car, int32 Kind)
	{
		auto AddPart = [&](const FVector& Off, const FVector& Size, const FLinearColor& Col)
		{
			Car.Parts.Add(STBShapes::Box(World, FVector(0.f, 0.f, -3000.f), Size, Col, false));
			Car.Offsets.Add(Off);
			Car.YawOffsets.Add(0.f);
		};
		const FLinearColor Black(0.01f, 0.01f, 0.01f);
		const FLinearColor SeatCol(0.12f, 0.08f, 0.05f);
		if (Kind == 1)
		{
			// Traktor mit offener Kabine, Sitzlehne und Armaturenbrett, damit Sepp wirklich darin sitzt
			AddPart(FVector(25, 0, 72), FVector(200, 120, 62), Car.Color);
			AddPart(FVector(-35, 0, 72), FVector(110, 110, 62), Car.Color);
			AddPart(FVector(-35, 0, 105), FVector(110, 110, 10), SeatCol);
			AddPart(FVector(-4, 0, 122), FVector(32, 98, 34), Black);        // Armaturenbrett vor den Knien
			AddPart(FVector(-68, 0, 128), FVector(14, 52, 44), SeatCol);    // Rückenlehne
			for (const float PX : { -82.f, 12.f })
			{
				for (const float PY : { -50.f, 50.f })
				{
					AddPart(FVector(PX, PY, 158), FVector(8, 8, 98), Car.Color);
				}
			}
			AddPart(FVector(-35, 0, 210), FVector(112, 114, 10), Car.Color);
			AddPart(FVector(85, -35, 126), FVector(14, 14, 60), Black);
			AddPart(FVector(-55, -75, 55), FVector(105, 32, 105), Black);
			AddPart(FVector(-55, 75, 55), FVector(105, 32, 105), Black);
			AddPart(FVector(80, -68, 36), FVector(68, 24, 68), Black);
			AddPart(FVector(80, 68, 36), FVector(68, 24, 68), Black);
			if (Car.Figure != Guest)
			{
				// Tief eingesetzt: Beine im Traktor-Rumpf, Oberkörper & Hut auf Sitzhöhe hinter dem Lenkrad
				AddDriverToCar(Car, -38.f, 0.f, 64.f, 144.f);
			}
			else
			{
				AddDriverToCar(Car, -38.f, 0.f, 112.f, 100.f);
			}
		}
		else if (Kind == 2)
		{
			// Lieferwagen mit offenem Fahrerhaus vorne (A-Säulen + Dach)
			AddPart(FVector(0, 0, 56), FVector(370, 155, 50), Car.Color);
			AddPart(FVector(-55, 0, 124), FVector(250, 152, 86), Car.Color); // Laderaum hinten
			for (const float PY : { -70.f, 70.f })
			{
				AddPart(FVector(165, PY, 118), FVector(10, 10, 74), Car.Color);
			}
			AddPart(FVector(118, 0, 160), FVector(115, 152, 10), Car.Color);
			for (const float X : { -120.f, 120.f })
			{
				for (const float Y : { -76.f, 76.f })
				{
					AddPart(FVector(X, Y, 34), FVector(64, 24, 64), Black);
				}
			}
			for (const float Y : { -50.f, 50.f })
			{
				AddPart(FVector(186, Y, 62), FVector(4, 28, 16), FLinearColor(0.95f, 0.9f, 0.6f));
				AddPart(FVector(-186, Y, 62), FVector(4, 28, 16), FLinearColor(0.6f, 0.02f, 0.02f));
			}
			AddDriverToCar(Car, 105.f, -34.f, 84.f);
		}
		else if (Kind == 5)
		{
			// Schwerer Langholz-LKW vom Sägewerk mit offenem Führerhaus
			AddPart(FVector(0, 0, 56), FVector(520, 175, 34), FLinearColor(0.14f, 0.14f, 0.16f));
			AddPart(FVector(195, 0, 88), FVector(120, 168, 36), Car.Color);
			AddPart(FVector(142, 0, 146), FVector(14, 168, 86), Car.Color);
			for (const float PY : { -76.f, 76.f })
			{
				AddPart(FVector(246, PY, 146), FVector(10, 10, 86), Car.Color);
			}
			AddPart(FVector(195, 0, 192), FVector(122, 170, 10), Car.Color);
			const FLinearColor Bark(0.32f, 0.17f, 0.05f);
			const FLinearColor CutWood(0.75f, 0.55f, 0.25f);
			for (const float LY : { -42.f, 0.f, 42.f })
			{
				AddPart(FVector(-75, LY, 92), FVector(370, 38, 38), Bark);
				AddPart(FVector(-261, LY, 92), FVector(4, 34, 34), CutWood);
			}
			for (const float LY : { -22.f, 22.f })
			{
				AddPart(FVector(-75, LY, 127), FVector(370, 38, 38), Bark);
				AddPart(FVector(-261, LY, 127), FVector(4, 34, 34), CutWood);
			}
			for (const float X : { -195.f, -110.f, 185.f })
			{
				for (const float Y : { -86.f, 86.f })
				{
					AddPart(FVector(X, Y, 38), FVector(74, 28, 74), Black);
				}
			}
			AddDriverToCar(Car, 182.f, -40.f, 108.f);
		}
		else if (Kind == 6)
		{
			// Regionaler Linienbus mit offenen Fensterstreben & Dach
			AddPart(FVector(0, 0, 65), FVector(640, 195, 75), Car.Color);
			for (int32 p = 0; p < 5; ++p)
			{
				const float PX = -290.f + p * 145.f;
				AddPart(FVector(PX, -90.f, 145), FVector(12, 10, 86), Car.Color);
				AddPart(FVector(PX, 90.f, 145), FVector(12, 10, 86), Car.Color);
			}
			AddPart(FVector(0, 0, 194), FVector(642, 198, 16), FLinearColor(0.88f, 0.86f, 0.80f));
			for (const float X : { -210.f, 215.f })
			{
				for (const float Y : { -96.f, 96.f })
				{
					AddPart(FVector(X, Y, 40), FVector(80, 28, 80), Black);
				}
			}
			for (const float Y : { -65.f, 65.f })
			{
				AddPart(FVector(321, Y, 65), FVector(4, 32, 18), FLinearColor(0.95f, 0.9f, 0.6f));
				AddPart(FVector(-321, Y, 65), FVector(4, 32, 18), FLinearColor(0.6f, 0.02f, 0.02f));
			}
			AddDriverToCar(Car, 235.f, -48.f, 105.f);
		}
		else
		{
			// PKW / Kombi / Polizei mit dünnen Dachsäulen, damit der Fahrer im Innenraum sichtbar ist!
			const float CabinStart = (Kind == 4) ? -125.f : -65.f;
			const float CabinEnd = 85.f;
			const float CabinMid = (CabinStart + CabinEnd) * 0.5f;
			const float CabinLen = CabinEnd - CabinStart;

			AddPart(FVector(0, 0, 54), FVector(320, 145, 46), Car.Color);
			for (const float PX : { CabinStart + 6.f, CabinEnd - 6.f })
			{
				for (const float PY : { -62.f, 62.f })
				{
					AddPart(FVector(PX, PY, 104), FVector(9, 9, 54), Car.Color);
				}
			}
			AddPart(FVector(CabinMid, 0, 134), FVector(CabinLen, 134, 8), Car.Color);

			for (const float X : { -100.f, 100.f })
			{
				for (const float Y : { -72.f, 72.f })
				{
					AddPart(FVector(X, Y, 32), FVector(60, 22, 60), Black);
				}
			}
			for (const float Y : { -46.f, 46.f })
			{
				AddPart(FVector(161, Y, 60), FVector(4, 26, 14), FLinearColor(0.95f, 0.9f, 0.6f));
				AddPart(FVector(-161, Y, 60), FVector(4, 26, 14), FLinearColor(0.6f, 0.02f, 0.02f));
			}
			if (Kind == 3)
			{
				AddPart(FVector(CabinMid, -26, 143), FVector(22, 36, 10), FLinearColor(0.05f, 0.25f, 0.95f));
				AddPart(FVector(CabinMid, 26, 143), FVector(22, 36, 10), FLinearColor(0.9f, 0.1f, 0.1f));
			}
			else if (Kind == 4)
			{
				AddPart(FVector(-30, 0, 142), FVector(44, 14, 8), FLinearColor(0.85f, 0.05f, 0.05f));
				AddPart(FVector(-30, 0, 142), FVector(14, 44, 8), FLinearColor(0.85f, 0.05f, 0.05f));
			}
			AddDriverToCar(Car, 12.f, -30.f, 78.f);
		}
	};

	// 4 komplett getrennte Rundkurse ohne Doppelbelegung auf derselben Spur:
	// Loop 0: Außenring im Uhrzeigersinn (innere Spur: 220..11780)
	// Loop 1: Außenring gegen Uhrzeigersinn (äußere Spur: -220..12220)
	// Loop 2: Südwest-Quartier gegen Uhrzeigersinn (X: 220..5800, Y: 220..5800 -> Südseite Y=220 fährt -X, also Gegenrichtung!)
	// Loop 3: Nordost-Quartier im Uhrzeigersinn (X: 6200..11780, Y: 6200..11780)
	struct FLoopBounds { float MinX, MaxX, MinY, MaxY; };
	const FLoopBounds Loops[4] = {
		{  220.f, 11780.f,  220.f, 11780.f },
		{ -220.f, 12220.f, -220.f, 12220.f },
		{  220.f,  5800.f,  220.f,  5800.f },
		{ 6200.f, 11780.f, 6200.f, 11780.f },
	};

	// Sepp fährt immer fest auf Slot 0 mit seinem grünen Traktor die Hauptstraße entlang;
	// die übrigen 15 bekannten Dorfbewohner wechseln sich auf den weiteren 13 Dorf-Slots ab.
	struct FVillagerDriver { int32 Fig; const TCHAR* Name; FLinearColor Col; float Spd; int32 Kind; };
	const FVillagerDriver DriverPool[15] = {
		{ Kranz,   TEXT("Kranz Limousine"),      FLinearColor(0.02f, 0.02f, 0.03f), 780.f, 0 },
		{ Hubert,  TEXT("Polizei Hubert"),       FLinearColor(0.82f, 0.84f, 0.88f), 700.f, 3 },
		{ Mario,   TEXT("Marios Flitzer"),       FLinearColor(0.03f, 0.35f, 0.42f), 830.f, 0 },
		{ Leni,    TEXT("Lenis Bäckerbus"),      FLinearColor(0.86f, 0.72f, 0.42f), 650.f, 2 },
		{ Amara,   TEXT("Arzt-Kombi Amara"),     FLinearColor(0.90f, 0.91f, 0.93f), 750.f, 4 },
		{ Karl,    TEXT("Postler Karls Bus"),    FLinearColor(0.92f, 0.72f, 0.04f), 620.f, 2 },
		{ Franzi,  TEXT("Franzis Tour-Bus"),     FLinearColor(0.52f, 0.08f, 0.42f), 670.f, 2 },
		{ Moser,   TEXT("Dienstwagen Moser"),    FLinearColor(0.45f, 0.04f, 0.12f), 720.f, 0 },
		{ Walter,  TEXT("Walters Oldtimer"),     FLinearColor(0.55f, 0.42f, 0.25f), 590.f, 0 },
		{ Dominik, TEXT("Dominiks Coupé"),       FLinearColor(0.78f, 0.08f, 0.08f), 850.f, 0 },
		{ Ferdl,   TEXT("Baumarkt-Transporter"), FLinearColor(0.78f, 0.32f, 0.04f), 610.f, 2 },
		{ Nicole,  TEXT("Nicoles Stadtflitzer"), FLinearColor(0.65f, 0.08f, 0.35f), 650.f, 0 },
		{ Mehmet,  TEXT("Mehmets Lieferwagen"),  FLinearColor(0.72f, 0.12f, 0.04f), 620.f, 2 },
		{ Pichler, TEXT("Frau Pichlers Kombi"),  FLinearColor(0.22f, 0.24f, 0.28f), 660.f, 0 },
		{ Toni,    TEXT("Tonis Werkstatt-Bus"),  FLinearColor(0.82f, 0.42f, 0.02f), 680.f, 2 },
	};

	struct FSlotDef { int32 Loop; int32 Leg; bool bCW; FVector Start; float Yaw; bool bVillagerSlot; FLinearColor FallbackCol; float FallbackSpd; int32 FallbackKind; const TCHAR* FallbackName; };
	const FSlotDef Slots[24] = {
		// Loop 0: Außenring CW (Slot 0 = immer Bauer Sepp mit seinem grünen Traktor auf der Hauptstraße!)
		{ 0, 0, true,  FVector(1600.f,   220.f, 0.f),   0.f, true,  FLinearColor(0.06f, 0.34f, 0.06f), 440.f, 1, TEXT("Sepps Traktor") },
		{ 0, 0, true,  FVector(8400.f,   220.f, 0.f),   0.f, false, FLinearColor(0.18f, 0.34f, 0.16f), 560.f, 5, TEXT("Holz-LKW Sägewerk") },
		{ 0, 1, true,  FVector(11780.f, 2600.f, 0.f),  90.f, true,  FLinearColor::Black, 700.f, 0, TEXT("PKW") },
		{ 0, 1, true,  FVector(11780.f, 8600.f, 0.f),  90.f, false, FLinearColor(0.92f, 0.74f, 0.05f), 630.f, 6, TEXT("Überlandbus Post") },
		{ 0, 2, true,  FVector(9200.f, 11780.f, 0.f), 180.f, true,  FLinearColor::Black, 700.f, 0, TEXT("PKW") },
		{ 0, 2, true,  FVector(3200.f, 11780.f, 0.f), 180.f, false, FLinearColor(0.12f, 0.22f, 0.45f), 720.f, 0, TEXT("Kurgast-Limousine") },
		{ 0, 3, true,  FVector(220.f,   9200.f, 0.f), -90.f, true,  FLinearColor::Black, 700.f, 0, TEXT("PKW") },
		{ 0, 3, true,  FVector(220.f,   3200.f, 0.f), -90.f, false, FLinearColor(0.65f, 0.12f, 0.05f), 430.f, 1, TEXT("Bauern-Traktor") },

		// Loop 1: Außenring CCW (8 Fahrzeuge, 6000 cm Abstand)
		{ 1, 0, false, FVector(9600.f,  -220.f, 0.f), 180.f, true,  FLinearColor::Black, 700.f, 0, TEXT("PKW") },
		{ 1, 0, false, FVector(3600.f,  -220.f, 0.f), 180.f, true,  FLinearColor::Black, 700.f, 0, TEXT("PKW") },
		{ 1, 3, false, FVector(-220.f,  2600.f, 0.f),  90.f, true,  FLinearColor::Black, 700.f, 0, TEXT("PKW") },
		{ 1, 3, false, FVector(-220.f,  8600.f, 0.f),  90.f, true,  FLinearColor::Black, 700.f, 0, TEXT("PKW") },
		{ 1, 2, false, FVector(2800.f, 12220.f, 0.f),   0.f, true,  FLinearColor::Black, 700.f, 0, TEXT("PKW") },
		{ 1, 2, false, FVector(8800.f, 12220.f, 0.f),   0.f, false, FLinearColor(0.08f, 0.48f, 0.55f), 640.f, 6, TEXT("Therme-Shuttlebus") },
		{ 1, 1, false, FVector(12220.f, 9400.f, 0.f), -90.f, true,  FLinearColor::Black, 700.f, 0, TEXT("PKW") },
		{ 1, 1, false, FVector(12220.f, 3400.f, 0.f), -90.f, false, FLinearColor(0.45f, 0.22f, 0.05f), 550.f, 5, TEXT("Sägewerk-Holztransp.") },

		// Loop 2: Südwest-Quartier CCW (4 Fahrzeuge)
		{ 2, 0, false, FVector(4600.f,   220.f, 0.f), 180.f, true,  FLinearColor::Black, 650.f, 0, TEXT("PKW") },
		{ 2, 3, false, FVector(220.f,   1800.f, 0.f),  90.f, false, FLinearColor(0.08f, 0.28f, 0.48f), 420.f, 1, TEXT("Landwirt-Traktor") },
		{ 2, 2, false, FVector(1800.f,  5800.f, 0.f),   0.f, true,  FLinearColor::Black, 650.f, 0, TEXT("PKW") },
		{ 2, 1, false, FVector(5800.f,  4200.f, 0.f), -90.f, false, FLinearColor(0.25f, 0.45f, 0.65f), 640.f, 2, TEXT("Lieferdienst") },

		// Loop 3: Nordost-Quartier CW (4 Fahrzeuge)
		{ 3, 0, true,  FVector(7400.f,  6200.f, 0.f),   0.f, true,  FLinearColor::Black, 660.f, 0, TEXT("PKW") },
		{ 3, 1, true,  FVector(11780.f, 7600.f, 0.f),  90.f, false, FLinearColor(0.35f, 0.35f, 0.38f), 660.f, 0, TEXT("Kurgast-Kombi") },
		{ 3, 2, true,  FVector(10200.f,11780.f, 0.f), 180.f, true,  FLinearColor::Black, 660.f, 0, TEXT("PKW") },
		{ 3, 3, true,  FVector(6200.f, 10200.f, 0.f), -90.f, false, FLinearColor(0.16f, 0.32f, 0.14f), 430.f, 1, TEXT("Forst-Traktor") },
	};

	int32 PoolCursor = (Day * 3) % 15;
	for (int32 s = 0; s < 24; ++s)
	{
		const FSlotDef& S = Slots[s];
		FSTBTrafficCar Car;
		Car.Leg = S.Leg;
		Car.bClockwise = S.bCW;
		Car.MinX = Loops[S.Loop].MinX;
		Car.MaxX = Loops[S.Loop].MaxX;
		Car.MinY = Loops[S.Loop].MinY;
		Car.MaxY = Loops[S.Loop].MaxY;
		Car.Pos = S.Start;
		Car.Yaw = S.Yaw;

		int32 Kind = S.FallbackKind;
		if (s == 0)
		{
			Car.Figure = Sepp;
			Car.Name = TEXT("Sepps Traktor");
			Car.Color = FLinearColor(0.06f, 0.34f, 0.06f);
			Car.BaseSpeed = 440.f;
			Kind = 1;
		}
		else if (S.bVillagerSlot)
		{
			const FVillagerDriver& V = DriverPool[PoolCursor % 15];
			++PoolCursor;
			Car.Figure = V.Fig;
			Car.Name = V.Name;
			Car.Color = V.Col;
			Car.BaseSpeed = V.Spd;
			Kind = V.Kind;
		}
		else
		{
			Car.Figure = Guest;
			Car.Name = S.FallbackName;
			Car.Color = S.FallbackCol;
			Car.BaseSpeed = S.FallbackSpd;
		}
		Car.Speed = Car.BaseSpeed;
		MakeTrafficVehicle(Car, Kind);
		TrafficCars.Add(Car);
	}

	// Alle Personen, die jetzt im Auto sitzen, auf dem Gehsteig ausblenden!
	RefreshPeople();
}

void ASTBGameMode::UpdateTraffic(float DeltaSeconds, ASTBBus* Bus)
{
	if (GetWorld()->IsPaused() || TrafficCars.Num() == 0)
	{
		return;
	}
	const float Dt = FMath::Min(DeltaSeconds, 0.05f);
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const APawn* PlayerPawn = PC ? PC->GetPawn() : nullptr;
	const FVector PlayerLoc = PlayerPawn ? PlayerPawn->GetActorLocation() : FVector(0.f, 0.f, -50000.f);
	const bool bPlayerHonked = (HornCooldown > 0.85f);

	for (int32 i = 0; i < TrafficCars.Num(); ++i)
	{
		FSTBTrafficCar& Car = TrafficCars[i];
		Car.HonkCooldown = FMath::Max(0.f, Car.HonkCooldown - Dt);
		Car.HitCooldown = FMath::Max(0.f, Car.HitCooldown - Dt);

		const FRotator Facing(0.f, Car.Yaw, 0.f);
		const FVector Fwd = Facing.Vector();
		const FVector Right = FRotationMatrix(Facing).GetUnitAxis(EAxis::Y);

		float TargetSpeed = Car.BaseSpeed;
		const FVector ToPlayer = PlayerLoc - Car.Pos;
		const float DistPlayer = static_cast<float>(ToPlayer.Size2D());
		const float AheadPlayer = static_cast<float>(FVector::DotProduct(ToPlayer, Fwd));
		const float SidePlayer = FMath::Abs(static_cast<float>(FVector::DotProduct(ToPlayer, Right)));

		// Nur abbremsen, wenn der Spieler wirklich auf derselben Fahrspur direkt voraus ist
		if (AheadPlayer > 0.f && AheadPlayer < 950.f && SidePlayer < 210.f)
		{
			TargetSpeed = AheadPlayer < 500.f ? 0.f : Car.BaseSpeed * 0.4f;
			if (AheadPlayer < 560.f && Car.HonkCooldown <= 0.f && Phase == 1)
			{
				Car.HonkCooldown = 7.f;
				if (Audio) { Audio->Play(ASTBAudio::Horn, TEXT("hupe"), 0.35f); }
			}
		}
		else if (bPlayerHonked && DistPlayer < 1800.f && Car.HonkCooldown <= 0.f)
		{
			Car.HonkCooldown = 5.f;
			if (Audio) { Audio->Play(ASTBAudio::Horn, TEXT("hupe"), 0.30f); }
		}

		// Folgeabstand nur zu Fahrzeugen in DERSSELBEN Fahrtrichtung halten (kein Blockieren bei Gegenverkehr!)
		for (int32 j = 0; j < TrafficCars.Num(); ++j)
		{
			if (i == j)
			{
				continue;
			}
			const FVector OtherFwd = FRotator(0.f, TrafficCars[j].Yaw, 0.f).Vector();
			const float DirDot = static_cast<float>(FVector::DotProduct(Fwd, OtherFwd));
			const FVector ToOther = TrafficCars[j].Pos - Car.Pos;
			const float AheadOther = static_cast<float>(FVector::DotProduct(ToOther, Fwd));
			const float SideOther = FMath::Abs(static_cast<float>(FVector::DotProduct(ToOther, Right)));

			if (DirDot > 0.7f && AheadOther > 0.f && AheadOther < 850.f && SideOther < 160.f)
			{
				const float FollowSpeed = AheadOther < 480.f ? 0.f : FMath::Min(Car.BaseSpeed, TrafficCars[j].Speed * 0.92f);
				TargetSpeed = FMath::Min(TargetSpeed, FollowSpeed);
			}
			else if (FMath::Abs(DirDot) < 0.3f && AheadOther > 180.f && AheadOther < 580.f && SideOther < 260.f && TrafficCars[j].Speed > 120.f && i > j)
			{
				// Vorfahrt an Kreuzung nur gewähren, wenn Querverkehr aktiv fährt (kein Deadlock möglich)
				TargetSpeed = FMath::Min(TargetSpeed, 0.f);
			}
		}

		// Zusammenstoß während der Busfahrt
		if (Phase == 1 && DistPlayer < 350.f && Car.HitCooldown <= 0.f && Bus && FMath::Abs(Bus->GetSpeed()) > 160.f)
		{
			Car.HitCooldown = 6.f;
			Bus->Jolt();
			if (Car.Figure == Hubert)
			{
				Money -= 100;
				AddRuf(-4);
				ShowSubtitle(Hubert, TEXT("Das ist ein Streifenwagen! 100 Euro Organmandat!"), 5.5f);
				Tell(TEXT("Unfall mit Inspektor Hubert! 100 Euro Strafe & Ruf -4."), FColor::Red);
			}
			else
			{
				Money -= 50;
				AddRuf(-2);
				ShowSubtitle(Car.Figure, Figures[Car.Figure].Angry[0], 5.f);
				Tell(FString::Printf(TEXT("Blechschaden mit %s! 50 Euro Selbstbehalt & Ruf -2."), *Car.Name), FColor::Red);
			}
		}

		Car.Speed = FMath::FInterpConstantTo(Car.Speed, TargetSpeed, Dt, 750.f);
		Car.Pos += Fwd * Car.Speed * Dt;

		// Wegpunkte entlang des jeweiligen Rundkurses (MinX..MaxX, MinY..MaxY)
		if (Car.bClockwise)
		{
			if (Car.Leg == 0 && Car.Pos.X >= Car.MaxX) { Car.Pos.X = Car.MaxX; Car.Leg = 1; Car.Yaw = 90.f; }
			else if (Car.Leg == 1 && Car.Pos.Y >= Car.MaxY) { Car.Pos.Y = Car.MaxY; Car.Leg = 2; Car.Yaw = 180.f; }
			else if (Car.Leg == 2 && Car.Pos.X <= Car.MinX) { Car.Pos.X = Car.MinX; Car.Leg = 3; Car.Yaw = -90.f; }
			else if (Car.Leg == 3 && Car.Pos.Y <= Car.MinY) { Car.Pos.Y = Car.MinY; Car.Leg = 0; Car.Yaw = 0.f; }
		}
		else
		{
			if (Car.Leg == 0 && Car.Pos.X <= Car.MinX) { Car.Pos.X = Car.MinX; Car.Leg = 3; Car.Yaw = 90.f; }
			else if (Car.Leg == 3 && Car.Pos.Y >= Car.MaxY) { Car.Pos.Y = Car.MaxY; Car.Leg = 2; Car.Yaw = 0.f; }
			else if (Car.Leg == 2 && Car.Pos.X >= Car.MaxX) { Car.Pos.X = Car.MaxX; Car.Leg = 1; Car.Yaw = -90.f; }
			else if (Car.Leg == 1 && Car.Pos.Y <= Car.MinY) { Car.Pos.Y = Car.MinY; Car.Leg = 0; Car.Yaw = 180.f; }
		}

		// Alle Fahrzeuge jederzeit sichtbar bewegen!
		const FRotator NowRot(0.f, Car.Yaw, 0.f);
		for (int32 p = 0; p < Car.Parts.Num(); ++p)
		{
			if (Car.Parts[p].IsValid())
			{
				const float PartYaw = Car.Yaw + (Car.YawOffsets.IsValidIndex(p) ? Car.YawOffsets[p] : 0.f);
				Car.Parts[p]->SetActorLocationAndRotation(Car.Pos + NowRot.RotateVector(Car.Offsets[p]), FRotator(0.f, PartYaw, 0.f));
			}
		}
	}
}

void ASTBGameMode::GetMinimapData(FVector2D& OutPlayerPos, float& OutPlayerYaw, TArray<FVector2D>& OutTrafficPos, TArray<FLinearColor>& OutTrafficColors) const
{
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (Pawn)
	{
		const FVector Loc = Pawn->GetActorLocation();
		OutPlayerPos = FVector2D(static_cast<float>(Loc.X), static_cast<float>(Loc.Y));
		OutPlayerYaw = static_cast<float>(Pawn->GetActorRotation().Yaw);
	}
	for (const FSTBTrafficCar& Car : TrafficCars)
	{
		OutTrafficPos.Add(FVector2D(static_cast<float>(Car.Pos.X), static_cast<float>(Car.Pos.Y)));
		OutTrafficColors.Add(Car.Figure == Hubert ? FLinearColor(0.25f, 0.6f, 1.f) : Car.Figure == Sepp ? FLinearColor(0.3f, 0.9f, 0.3f) : FLinearColor(1.f, 0.55f, 0.2f));
	}
}

// ------------------------------------------------------------------ Sichtbares Wetter (Regen & Schnee)

void ASTBGameMode::UpdateWeather(float DeltaSeconds)
{
	const int32 DesiredKind = (Season() == 2 || DayEvent == 4) ? 2 : (DayEvent == 2) ? 1 : 0;
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	if (DesiredKind != ActiveWeatherKind)
	{
		ActiveWeatherKind = DesiredKind;
		for (const TWeakObjectPtr<AActor>& Drop : WeatherDrops)
		{
			if (Drop.IsValid()) { Drop->Destroy(); }
		}
		WeatherDrops.Reset();
		WeatherOffsets.Reset();

		if (ActiveWeatherKind != 0)
		{
			const bool bSnow = (ActiveWeatherKind == 2);
			const FVector Size = bSnow ? FVector(9.f, 9.f, 9.f) : FVector(3.f, 3.f, 38.f);
			const FLinearColor Col = bSnow ? FLinearColor(0.92f, 0.95f, 1.0f) : FLinearColor(0.45f, 0.65f, 0.95f);
			for (int32 i = 0; i < 40; ++i)
			{
				WeatherOffsets.Add(FVector(FMath::FRandRange(-1000.f, 1000.f), FMath::FRandRange(-1000.f, 1000.f), FMath::FRandRange(40.f, 850.f)));
				WeatherDrops.Add(STBShapes::Box(World, FVector(0.f, 0.f, -4000.f), Size, Col, false));
			}
		}
	}

	if (ActiveWeatherKind == 0 || WeatherDrops.Num() == 0)
	{
		return;
	}
	const APlayerController* PC = World->GetFirstPlayerController();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	const FVector Center = Pawn ? Pawn->GetActorLocation() : FVector::ZeroVector;
	const bool bSnow = (ActiveWeatherKind == 2);
	const float FallSpeed = bSnow ? 210.f : 980.f;

	for (int32 i = 0; i < WeatherDrops.Num(); ++i)
	{
		FVector& Off = WeatherOffsets[i];
		Off.Z -= FallSpeed * DeltaSeconds;
		if (bSnow)
		{
			Off.X += FMath::Sin(MouthClock * 2.f + i) * 35.f * DeltaSeconds;
		}
		if (Off.Z < -40.f)
		{
			Off.Z = 850.f;
			Off.X = FMath::FRandRange(-1000.f, 1000.f);
			Off.Y = FMath::FRandRange(-1000.f, 1000.f);
		}
		if (WeatherDrops[i].IsValid())
		{
			WeatherDrops[i]->SetActorLocation(FVector(Center.X + Off.X, Center.Y + Off.Y, Center.Z + Off.Z));
		}
	}
}

static const FVector WorkshopYard(-2400.f, 0.f, 0.f);

void ASTBGameMode::BuildWorkshop()
{
	UWorld* World = GetWorld();
	const FLinearColor Road(0.03f, 0.03f, 0.035f);
	const FLinearColor Blue(0.03f, 0.12f, 0.35f);
	const FLinearColor Yellow(0.9f, 0.6f, 0.0f);

	STBShapes::Box(World, FVector(-600, 0, -2), FVector(1400, 900, 2), Road, false);
	STBShapes::Box(World, WorkshopYard + FVector(0, 0, -1), FVector(2400, 2400, 2), FLinearColor(0.08f, 0.08f, 0.08f), false);
	STBShapes::Box(World, FVector(-4100, 0, 300), FVector(900, 2000, 600), Blue);
	STBShapes::Box(World, FVector(-3640, 0, 190), FVector(20, 700, 380), FLinearColor(0.01f, 0.01f, 0.01f), false);
	STBShapes::Box(World, FVector(-3630, 0, 480), FVector(20, 1200, 120), Yellow, false);
}

void ASTBGameMode::UpdateBreakdown(float DeltaSeconds, APlayerController* PC, ASTBBus* Bus)
{
	const bool bStanding = FMath::Abs(Bus->GetSpeed()) < 5.f;

	if (!Bus->IsBroken())
	{
		const bool bByDistance = Bus->GetDrivenDistance() > NextBreakdown && Bus->GetSpeed() > 300.f;
		if (bByDistance || PC->WasInputKeyJustPressed(EKeys::P))
		{
			Bus->SetBroken(true);
			BoltsDone = 0;
			Turns = 0;
			Tell(TEXT("PANNE! Der Bus läuft nur noch im Notlauf. Fahr zur Werkstatt (-X) oder drück T zum Abschleppen (30 Euro)."), FColor::Orange);
		}
		return;
	}

	const FVector ToYard = WorkshopYard - Bus->GetActorLocation();
	if (ToYard.Size2D() < 1100.f && bStanding)
	{
		SetPrompt(TEXT("WERKSTATT: F zum Aussteigen & Reparieren  |  2: Mechaniker (40 Euro)"));
		if (PC->WasInputKeyJustPressed(EKeys::F))
		{
			LeaveBus(PC, Bus);
		}
		else if (PC->WasInputKeyJustPressed(EKeys::Two))
		{
			Money -= 40;
			FinishRepair(Bus);
		}
	}
	else
	{
		const float Ahead = FVector::DotProduct(ToYard, Bus->GetActorForwardVector());
		const float Side = FVector::DotProduct(ToYard, Bus->GetActorRightVector());
		const TCHAR* Direction = FMath::Abs(Ahead) > FMath::Abs(Side) ? (Ahead > 0 ? TEXT("vor dir") : TEXT("hinter dir")) : (Side > 0 ? TEXT("rechts") : TEXT("links"));
		SetPrompt(FString::Printf(TEXT("PANNE! Werkstatt: %d m (%s)  |  Anhalten + T: Abschleppen (30 Euro)"), static_cast<int32>(ToYard.Size2D() / 100.0), Direction));
		if (bStanding && PC->WasInputKeyJustPressed(EKeys::T))
		{
			Money -= 30;
			Bus->TowTo(WorkshopYard + FVector(0, 0, 155), 0.f);
		}
	}
}

void ASTBGameMode::FinishRepair(ASTBBus* Bus)
{
	Bus->SetBroken(false);
	NextBreakdown = Bus->GetDrivenDistance() + FMath::FRandRange(60000.f, 100000.f);
	BusHealth = FMath::Max(BusHealth, 50);
	Tell(TEXT("Repariert. Der Bus läuft wieder."), FColor::Green);
}

void ASTBGameMode::LeaveBus(APlayerController* PC, ASTBBus* Bus)
{
	FVector Spot = Bus->GetActorTransform().TransformPosition(FVector(320.f, 240.f, 0.f));
	Spot.Z = 90.f;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ASTBWalker* Walker = GetWorld()->SpawnActor<ASTBWalker>(ASTBWalker::StaticClass(), Spot, FRotator(0.f, Bus->GetActorRotation().Yaw + 180.f, 0.f), Params);
	if (!Walker)
	{
		return;
	}
	Walker->Obstacle = Bus;
	if (!Bus->IsDoorOpen())
	{
		Bus->ToggleDoor();
	}
	Bus->SetEngineOpen(Bus->IsBroken());
	for (int32 i = 0; i < ASTBBus::BoltCount; ++i)
	{
		Bus->SetBoltColor(i, i == BoltsDone ? FLinearColor(0.9f, 0.05f, 0.0f) : i < BoltsDone ? FLinearColor(0.05f, 0.6f, 0.05f) : FLinearColor(0.4f, 0.4f, 0.4f));
	}
	Bus->SetWrench(Bus->IsBroken() ? BoltsDone : -1, Turns);
	PC->Possess(Walker);
}

void ASTBGameMode::EnterBus(APlayerController* PC, ASTBWalker* Walker, ASTBBus* Bus)
{
	Bus->SetEngineOpen(false);
	if (Bus->IsDoorOpen())
	{
		Bus->ToggleDoor();
	}
	PC->Possess(Bus);
	Walker->Destroy();
}

void ASTBGameMode::UpdateOnFoot(APlayerController* PC, ASTBWalker* Walker, ASTBBus* Bus)
{
	const FTransform BusTransform = Bus->GetActorTransform();
	const FVector Here = Walker->GetActorLocation();
	const FVector Engine = BusTransform.TransformPosition(FVector(-460.f, 0.f, -60.f));
	const FVector Door = BusTransform.TransformPosition(FVector(320.f, 140.f, 0.f));

	const bool bAtEngine = Bus->IsBroken() && FVector::Dist2D(Here, Engine) < 260.f;
	Walker->SetCloseUp(bAtEngine, BusTransform.TransformPosition(FVector(-700.f, 0.f, -10.f)), Engine);

	if (bAtEngine != bCloseUp)
	{
		bCloseUp = bAtEngine;
		SetCursor(PC, bAtEngine);
	}

	if (bAtEngine)
	{
		SetPrompt(FString::Printf(TEXT("Klick 3-mal auf die ROTE Schraube (%d von %d fertig)  |  S: zurücktreten"), BoltsDone, ASTBBus::BoltCount));
		FVector Origin, Direction;
		if (PC->WasInputKeyJustPressed(EKeys::LeftMouseButton) && PC->DeprojectMousePositionToWorld(Origin, Direction))
		{
			if (FMath::PointDistToLine(Bus->GetBoltLocation(BoltsDone), Direction, Origin) < 20.f)
			{
				Walker->Swing();
				if (++Turns >= 3)
				{
					Turns = 0;
					Bus->SetBoltColor(BoltsDone, FLinearColor(0.05f, 0.6f, 0.05f));
					++BoltsDone;
					if (BoltsDone >= ASTBBus::BoltCount)
					{
						Money -= 10;
						FinishRepair(Bus);
					}
					else
					{
						Bus->SetBoltColor(BoltsDone, FLinearColor(0.9f, 0.05f, 0.0f));
					}
				}
				Bus->SetWrench(Bus->IsBroken() ? BoltsDone : -1, Turns);
			}
		}
	}
	else if (Bus->IsBroken())
	{
		SetPrompt(TEXT("Zu Fuß: Geh nach hinten zum Motor (W/A/S/D)."));
	}
	else
	{
		SetPrompt(TEXT("Alles repariert (Ersatzteil 10 Euro). Geh vorne rechts zur Tür und drück F."));
		if (FVector::Dist2D(Here, Door) < 220.f && PC->WasInputKeyJustPressed(EKeys::F))
		{
			EnterBus(PC, Walker, Bus);
			return;
		}
	}
}

void ASTBGameMode::BuildHands()
{
	UWorld* World = GetWorld();
	const FLinearColor Skin(0.65f, 0.35f, 0.22f);
	HandParts.Add(STBShapes::Box(World, FVector::ZeroVector, FVector(3, 8, 7), Skin, false));
	HandParts.Add(STBShapes::Box(World, FVector::ZeroVector, FVector(2, 1.8f, 8), Skin, false));
	HandParts.Add(STBShapes::Box(World, FVector::ZeroVector, FVector(3, 1.8f, 2.5f), Skin, false));
	HandParts.Add(STBShapes::Box(World, FVector::ZeroVector, FVector(3, 1.8f, 2.5f), Skin, false));
	CigaretteParts.Add(STBShapes::Box(World, FVector::ZeroVector, FVector(7, 0.8f, 0.8f), FLinearColor(0.8f, 0.8f, 0.75f), false));
	CigaretteParts.Add(STBShapes::Box(World, FVector::ZeroVector, FVector(1.2f, 0.9f, 0.9f), FLinearColor(1.0f, 0.15f, 0.0f), false));
	for (int32 i = 0; i < 3; ++i)
	{
		CigaretteParts.Add(STBShapes::Box(World, FVector::ZeroVector, FVector(1.5f, 1.5f, 1.5f), FLinearColor(0.5f, 0.5f, 0.5f), false));
	}
	for (AActor* Part : HandParts) { Part->SetActorHiddenInGame(true); }
	for (AActor* Part : CigaretteParts) { Part->SetActorHiddenInGame(true); }
}

int32 ASTBGameMode::RiderAt(int32 Seat) const
{
	return Riders.IndexOfByPredicate([Seat](const FSTBRider& R) { return R.Seat == Seat; });
}

int32 ASTBGameMode::FindFigure(int32 Figure) const
{
	return Riders.IndexOfByPredicate([Figure](const FSTBRider& R) { return R.Figure == Figure; });
}

bool ASTBGameMode::HasKids() const
{
	return StrollerState != 0 || Riders.ContainsByPredicate([](const FSTBRider& R) { return Figures[R.Figure].bChild; });
}

void ASTBGameMode::Tell(const FString& Text, const FColor& Color)
{
	BannerText = Text;
	BannerColor = Color;
	BannerTimer = 6.5f;
}

bool ASTBGameMode::GetBanner(FString& OutText, FLinearColor& OutColor) const
{
	if (BannerTimer <= 0.f || BannerText.IsEmpty())
	{
		return false;
	}
	OutText = BannerText;
	OutColor = FLinearColor(BannerColor);
	return true;
}

void ASTBGameMode::ShowSubtitle(int32 FigureOrVoice, const FString& Text, float Duration)
{
	if (Text.IsEmpty())
	{
		return;
	}
	if (FigureOrVoice == PlayerVoice || FigureOrVoice == 92)
	{
		SubtitleSpeaker = bFahrerin ? TEXT("Du (Fahrerin)") : TEXT("Du");
		SubtitleColor = FLinearColor(0.35f, 0.85f, 1.f);
	}
	else if (FigureOrVoice == RadioVoice)
	{
		SubtitleSpeaker = TEXT("Radio Radau");
		SubtitleColor = FLinearColor(1.f, 0.75f, 0.2f);
	}
	else if (FigureOrVoice >= 0 && FigureOrVoice < FigureCount)
	{
		SubtitleSpeaker = Figures[FigureOrVoice].Name;
		const FLinearColor& C = Figures[FigureOrVoice].Coat;
		SubtitleColor = FLinearColor(FMath::Clamp(C.R * 1.6f + 0.35f, 0.45f, 1.f), FMath::Clamp(C.G * 1.6f + 0.35f, 0.45f, 1.f), FMath::Clamp(C.B * 1.6f + 0.35f, 0.45f, 1.f));
	}
	else
	{
		SubtitleSpeaker = TEXT("Bad Radau");
		SubtitleColor = FLinearColor::White;
	}
	SubtitleText = Text;
	SubtitleTimer = Duration;
}

bool ASTBGameMode::GetSubtitle(FString& OutSpeaker, FString& OutText, FLinearColor& OutColor) const
{
	if (SubtitleTimer <= 0.f || SubtitleText.IsEmpty())
	{
		return false;
	}
	OutSpeaker = SubtitleSpeaker;
	OutText = SubtitleText;
	OutColor = SubtitleColor;
	return true;
}

void ASTBGameMode::AddRuf(int32 Amount)
{
	if (Amount > 0 && SkillLevel[0] >= 1)
	{
		++Amount; // "Gutes Mundwerk"
	}
	if (Amount < 0 && SkillLevel[0] >= 4)
	{
		Amount = (Amount - 1) / 2; // "Dicke Haut"
	}
	Ruf = FMath::Clamp(Ruf + Amount, 0, 100);
	Tell(FString::Printf(TEXT("Ruf %s%d (jetzt %d/100)"), Amount > 0 ? TEXT("+") : TEXT(""), Amount, Ruf), Amount > 0 ? FColor::Green : FColor::Red);
}

void ASTBGameMode::Speak(int32 RiderIndex, const FString& Text, ASTBBus* Bus)
{
	if (!Riders.IsValidIndex(RiderIndex) || Text.IsEmpty())
	{
		return;
	}
	const int32 Figure = Riders[RiderIndex].Figure;
	const float Seconds = Audio ? Audio->Say(Figure, Text) : 0.f;
	ShowSubtitle(Figure, Text, Seconds > 0.f ? Seconds + 1.5f : 5.f);
	Animate(RiderIndex, 0, 0.f);
	Bus->Speak(Riders[RiderIndex].Seat, Seconds > 0.f ? Seconds : 2.f);
}

void ASTBGameMode::SayAsDriver(const FString& Text)
{
	ShowSubtitle(PlayerVoice, Text, 4.5f);
	if (Audio)
	{
		if (!bFahrerin || Audio->Say(92, Text) <= 0.f)
		{
			Audio->Say(PlayerVoice, Text);
		}
	}
}

bool ASTBGameMode::AddRider(int32 Figure, int32 From, ASTBBus* Bus)
{
	const int32 MaxSeats = Bus ? Bus->ActiveSeatCount() : 10;
	for (int32 Seat = 0; Seat < MaxSeats; ++Seat)
	{
		if (RiderAt(Seat) != INDEX_NONE)
		{
			continue;
		}
		FSTBRider Rider;
		Rider.Figure = Figure;
		Rider.From = From;
		Rider.Seat = Seat;
		Rider.Id = NextRiderId++;
		if ((Upgrades & 1) != 0)
		{
			Rider.Mood = 4; // der Wackeldackel macht gute Laune
		}
		if (Figures[Figure].bChild)
		{
			Rider.bChecked = true;
		}
		else if (Figure == Thief)
		{
			Rider.Ticket = 2;
		}
		else if (From >= 0)
		{
			const bool bDodger = Figure != Sepp && Figure != Nicole && Figure != Gruber && FMath::FRand() < 0.15f;
			Rider.Ticket = bDodger ? 2 : 1;
			if (bDodger)
			{
				Tell(TEXT("Schwarzfahrer! Da ist wer ohne zu zahlen nach hinten gehuscht (G zum Kontrollieren)."), FColor::Orange);
			}
		}
		const int32 Index = Riders.Add(Rider);
		const FVector At = Bus->GetSeatOffset(Seat);
		if (Figure == Sepp)
		{
			bGoatLoose = true;
			GoatTime = 0.f;
			GoatEventTime = 10.f;
			GoatEvents = 0;
			SeppStops = 1;
			Tell(TEXT("Bauer Sepp steigt ein. Mit der Goaß. Das kann was werden."), FColor::Yellow);
		}
		else if (Figure == Thief)
		{
			bStolen = false;
			TheftTime = 10.f;
		}
		else if (Figure == Gruber)
		{
			SuitcaseState = 1;
			SuitcaseAt = FVector2D(At.X, At.Y * 0.4f);
			SuitcaseShownX = SuitcaseAt.X;
			Tell(TEXT("Frau Gruber hat einen Koffer in den Gang gestellt. Aufstehen (G), hingehen, E."), FColor::Yellow);
		}
		else if (Figure == Nicole)
		{
			StrollerState = 1;
			StrollerAt = FVector2D(200.f, 0.f);
			StrollerShownX = StrollerAt.X;
			Tell(TEXT("Friseurin Nicole hat den Kinderwagen dabei. Bitte sichern: aufstehen (G), hingehen, E."), FColor::Yellow);
		}
		else if (Figure == Franzi)
		{
			Speak(Index, TEXT("Trara, da bin ich!"), Bus);
		}
		return true;
	}
	return false; // Bus voll
}

void ASTBGameMode::Board(int32 StopIndex, ASTBBus* Bus)
{
	FSTBStop& Stop = Stops[StopIndex];
	const bool bSchool = StopIndex == 2 && !bNight;
	const int32 MaxSeats = Bus ? Bus->ActiveSeatCount() : 10;
	bool bSomeoneBoarded = false;
	while (Stop.Waiting.Num() > 0 && Riders.Num() < MaxSeats)
	{
		int32 Figure = Guest;
		if (bSchool)
		{
			Figure = FindFigure(Mia) == INDEX_NONE ? Mia : Tobi;
		}
		else if (bGoatDay && !bSeppSeen && Boarded >= GoatAt)
		{
			Figure = Sepp;
			bSeppSeen = true;
		}
		else if (bNight && FindFigure(Franzi) == INDEX_NONE)
		{
			Figure = Franzi;
		}
		else
		{
			const TArray<int32> Pool = bNight
				? TArray<int32>{ Josef, Karl, Kevin, Hanni, Toni, Jessi, Mehmet, Alex }
				: TArray<int32>{ Resi, Monika, Josef, Gruber, Karl, Kevin, Nicole, Hanni, Leni, Toni, Kranz, Moser, Benedikt, Pichler, Hubert, Ziegler, Mario, Jessi, Amara, Walter, Gerti, Mehmet, Sabine, Ferdl, Lisa, Dominik, Alex };
			TArray<int32> Free;
			for (const int32 Candidate : Pool)
			{
				if (FindFigure(Candidate) == INDEX_NONE)
				{
					Free.Add(Candidate);
				}
			}
			if (Free.Num() > 0)
			{
				Figure = Free[FMath::RandRange(0, Free.Num() - 1)];
			}
		}
		if (!bSchool && Boarded >= 4 && !bThiefSeen && FindFigure(Thief) == INDEX_NONE && FMath::FRand() < (bNight ? 0.08f : 0.025f))
		{
			Figure = Thief;
			bThiefSeen = true;
		}
		AddRider(Figure, StopIndex, Bus);
		++Boarded;
		bSomeoneBoarded = true;
		const TWeakObjectPtr<AActor> Person = Stop.Waiting.Pop();
		if (Person.IsValid())
		{
			Person->Destroy();
		}
	}
	if (bSomeoneBoarded)
	{
		AddWaiting((StopIndex + 2) % Stops.Num(), Ruf < 30 ? 1 : Ruf >= 70 ? 3 : 2);
	}
}

void ASTBGameMode::Arrive(int32 StopIndex, ASTBBus* Bus)
{
	CountStop(StopIndex, Bus);
	CheckTaxiStop(StopIndex, Bus);

	int32 Paid = 0;
	int32 Tips = 0;
	int32 Escaped = 0;
	FString Thanks;
	for (int32 i = Riders.Num() - 1; i >= 0; --i)
	{
		if (Riders[i].From == StopIndex || Riders[i].Figure == Thief)
		{
			continue;
		}
		// Taxi-Fahrgast steigt erst an seinem Ziel aus
		if (TaxiStage == 3 && Riders[i].Figure == TaxiFigure && StopIndex != TaxiToStop)
		{
			continue;
		}
		if (Riders[i].bAsleep)
		{
			Tell(TEXT("Sänger Franzi schläft und fährt weiter mit. Weck ihn (aufstehen, E)."), FColor::Yellow);
			continue;
		}
		if (Riders[i].Figure == Sepp && SeppStops > 0)
		{
			--SeppStops;
			continue;
		}
		if (Riders[i].Ticket == 2)
		{
			++Escaped;
			Riders.RemoveAt(i);
			continue;
		}
		++Paid;
		if (Riders[i].Mood >= 4)
		{
			++Tips;
			Thanks = FString::Printf(TEXT("%s: %s"), Figures[Riders[i].Figure].Name, Pick(Figures[Riders[i].Figure].Happy, 2));
		}
		Riders.RemoveAt(i);
	}
	Money += Tips;
	if (Escaped > 0)
	{
		Tell(FString::Printf(TEXT("%d ohne Fahrschein ausgestiegen. Nächstes Mal kontrollieren!"), Escaped), FColor::Red);
	}
	DayRides += Paid;
	if (Paid > 0)
	{
		AddRuf(1);
	}
	if (Tips > 0 && !Thanks.IsEmpty())
	{
		Tell(FString::Printf(TEXT("%s  (Trinkgeld %d Euro)"), *Thanks, Tips), FColor::Green);
	}
	CheckParcel(StopIndex, Bus);
	Board(StopIndex, Bus);
	StartRequest(Bus);
}

void ASTBGameMode::Annoy(int32 RiderIndex, int32 Amount, ASTBBus* Bus)
{
	if (!Riders.IsValidIndex(RiderIndex) || Riders[RiderIndex].bLeaving)
	{
		return;
	}
	Riders[RiderIndex].bAsleep = false;
	Riders[RiderIndex].Mood = FMath::Max(0, Riders[RiderIndex].Mood - Amount);
	if (Riders[RiderIndex].Mood == 0 && Riders[RiderIndex].Figure != Thief)
	{
		Riders[RiderIndex].bLeaving = true;
		Speak(RiderIndex, TEXT("Mir reicht's, ich steig aus! Mach die Tür auf!"), Bus);
		AddRuf(-3);
	}
}

void ASTBGameMode::SingFranziInBus(int32 FranziIndex, ASTBBus* Bus)
{
	if (!Riders.IsValidIndex(FranziIndex))
	{
		return;
	}
	static const TCHAR* const BusSongs[] =
	{
		TEXT("♪ Der Bus, der Bus, er fahrt durch Bad Radau, vorne sitzt der Chef und hinten schaut die Frau! ♪"),
		TEXT("♪ Oh Zenzi, liebe Goaß, im Bus da wird es hoaß, fress uns net die Fahrkartn auf! ♪"),
		TEXT("♪ Achtzigtausend Schulden, aber mir san guat drauf, mach ma halt beim Wirten die nächste Runde auf! ♪"),
		TEXT("♪ Übern Hauptplatz, zur Schul und wieder zruck, im alten roten Bus da find ma unser Glück! ♪"),
		TEXT("♪ Die Pichler zählt die Zinsen, der Postler zählt die Zeit, doch wenn der Franzi singt, dann gfrein si alle Leut! ♪"),
		TEXT("♪ Schifoan, Busfoan, durchs ganze Weinviertel, in Bad Radau da spielt die Musi im ersten Viertel! ♪"),
	};
	const TCHAR* Verse = BusSongs[FranziSongIndex++ % static_cast<int32>(UE_ARRAY_COUNT(BusSongs))];
	if (Audio)
	{
		Audio->Play(ASTBAudio::Chat1, TEXT("franzi_lied"), 0.45f);
	}
	ShowSubtitle(Franzi, Verse, 6.f);
	Animate(FranziIndex, 1, 4.5f);
	if (Bus)
	{
		Bus->Speak(Riders[FranziIndex].Seat, 3.5f);
	}
	// Gute Laune für die Fahrgäste (außer Frau Gruber grantelt manchmal)
	for (int32 i = 0; i < Riders.Num(); ++i)
	{
		if (Riders[i].Figure == Gruber && FMath::RandBool())
		{
			Annoy(i, 1, Bus);
		}
		else if (Riders[i].Figure != Thief)
		{
			Riders[i].Mood = FMath::Min(5, Riders[i].Mood + 1);
		}
	}
}

void ASTBGameMode::UpdateRiders(float DeltaSeconds, APlayerController* PC, ASTBBus* Bus)
{
	const float Now = FMath::Abs(Bus->GetSpeed());
	JoltCooldown = FMath::Max(0.f, JoltCooldown - DeltaSeconds);
	if (JoltCooldown <= 0.f && PrevSpeed > 400.f && (PrevSpeed - Now) > 450.f * DeltaSeconds)
	{
		JoltCooldown = 4.f;
		Bus->Jolt();
		const int32 NicoleIndex = FindFigure(Nicole);
		const int32 GruberIndex = FindFigure(Gruber);
		if (StrollerState == 1 && NicoleIndex != INDEX_NONE)
		{
			StrollerAt.X = FMath::Min(300.f, static_cast<float>(StrollerAt.X) + 150.f);
			Speak(NicoleIndex, TEXT("Mein Kleiner! Kannst du nicht bremsen wie ein Mensch?"), Bus);
			Annoy(NicoleIndex, 2, Bus);
		}
		else if (SuitcaseState == 1 && GruberIndex != INDEX_NONE)
		{
			SuitcaseAt = FVector2D(FMath::Min(300.f, static_cast<float>(SuitcaseAt.X) + 150.f), 0.f);
			Speak(GruberIndex, TEXT("Mein Koffer! Passen Sie doch auf!"), Bus);
			Annoy(GruberIndex, 1, Bus);
		}
		else if (Riders.Num() > 0)
		{
			const int32 i = FMath::RandRange(0, Riders.Num() - 1);
			Speak(i, TEXT("Hoppla! Pass doch auf!"), Bus);
			Annoy(i, 1, Bus);
		}
	}
	PrevSpeed = Now;

	// I: Dieb zum Testen
	if (PC->WasInputKeyJustPressed(EKeys::I) && FindFigure(Thief) == INDEX_NONE && AddRider(Thief, -1, Bus))
	{
		TheftTime = 3.f;
	}

	const int32 ThiefIndex = FindFigure(Thief);
	if (ThiefIndex != INDEX_NONE && !bStolen)
	{
		TheftTime -= DeltaSeconds;
		const int32 Victim = Riders.IndexOfByPredicate([](const FSTBRider& R) { return R.Figure != Thief && !Figures[R.Figure].bChild; });
		if (TheftTime <= 0.f && Victim != INDEX_NONE)
		{
			bStolen = true;
			Bus->Upset(Riders[Victim].Seat);
			Speak(Victim, TEXT("Meine Geldbörse ist weg! Der mit der schwarzen Haube war's!"), Bus);
			Tell(TEXT("DIEB! Stehen bleiben, G, hingehen, E. Tür nicht aufmachen!"), FColor::Red);
		}
	}

	if (Bus->IsDoorOpen())
	{
		for (int32 i = Riders.Num() - 1; i >= 0; --i)
		{
			if (Riders[i].Figure == Thief && bStolen)
			{
				Riders.RemoveAt(i);
				bStolen = false;
				bEscapedNews = true;
				Tell(TEXT("Der Dieb ist mit der Geldbörse entwischt."), FColor::Red);
				AddRuf(-5);
			}
			else if (Riders[i].bLeaving)
			{
				Riders.RemoveAt(i);
			}
		}
	}

	const int32 FranziIndex = FindFigure(Franzi);
	if (FranziIndex != INDEX_NONE && !Riders[FranziIndex].bAsleep && !(TaxiStage == 3 && TaxiFigure == Franzi))
	{
		Riders[FranziIndex].Awake -= DeltaSeconds * 0.45f; // bleibt deutlich länger munter zum Singen
		Riders[FranziIndex].Chatter -= DeltaSeconds;
		if (Riders[FranziIndex].Awake <= 0.f)
		{
			Riders[FranziIndex].bAsleep = true;
			Speak(FranziIndex, TEXT("Schnarch."), Bus);
		}
		else if (Riders[FranziIndex].Chatter <= 0.f)
		{
			Riders[FranziIndex].Chatter = 16.f;
			SingFranziInBus(FranziIndex, Bus);
		}
	}

	UpdateGoat(DeltaSeconds, Bus);

	if (FindFigure(Gruber) == INDEX_NONE)
	{
		SuitcaseState = 0;
	}
	if (FindFigure(Nicole) == INDEX_NONE)
	{
		StrollerState = 0;
	}
	SuitcaseShownX = FMath::FInterpTo(SuitcaseShownX, static_cast<float>(SuitcaseAt.X), DeltaSeconds, 4.f);
	StrollerShownX = FMath::FInterpTo(StrollerShownX, static_cast<float>(StrollerAt.X), DeltaSeconds, 4.f);
	Bus->SetSuitcase(SuitcaseState != 0, SuitcaseShownX, static_cast<float>(SuitcaseAt.Y));
	Bus->SetStroller(StrollerState != 0, StrollerShownX, static_cast<float>(StrollerAt.Y));

	// Sitze anzeigen
	TArray<FSTBSeat> Shown;
	Shown.SetNum(ASTBBus::SeatCount);
	for (const FSTBRider& Rider : Riders)
	{
		if (!Shown.IsValidIndex(Rider.Seat))
		{
			continue;
		}
		const FFigure& Who = Figures[Rider.Figure];
		FSTBSeat& Seat = Shown[Rider.Seat];
		Seat.bUsed = true;
		Seat.Who = Rider.Figure;
		Seat.bChild = Who.bChild;
		Seat.bCap = Rider.Figure == Thief && bStolen;
		Seat.bGlasses = Who.bGlasses;
		Seat.bBeard = Who.bBeard;
		Seat.HairStyle = Who.HairStyle;
		Seat.Hat = Who.Hat;
		Seat.Coat = Who.Coat;
		Seat.Hair = Who.Hair;
		Seat.Mood = Rider.Mood;
		Seat.Anim = Rider.Anim;
		if (Rider.LookSeat >= 0 && Rider.LookSeat != Rider.Seat)
		{
			const FVector To = Bus->GetSeatOffset(Rider.LookSeat) - Bus->GetSeatOffset(Rider.Seat);
			Seat.Look = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(static_cast<float>(To.Y), static_cast<float>(To.X))), -110.f, 110.f);
		}
		Seat.Pose = Rider.bAsleep ? 2 : Rider.Figure == Franzi ? 1 : 0;
	}
	Bus->SetPassengers(Shown);
}

void ASTBGameMode::UpdateGoat(float DeltaSeconds, ASTBBus* Bus)
{
	const int32 SeppIndex = FindFigure(Sepp);
	if (SeppIndex == INDEX_NONE)
	{
		bGoatLoose = false;
		Bus->SetGoat(false, 0.f, 0.f, 0.f);
	}
	else if (bGoatLoose)
	{
		GoatTime += DeltaSeconds;
		GoatX = -100.f + 240.f * FMath::Sin(GoatTime * 0.5f);
		Bus->SetGoat(true, GoatX, FMath::Sin(GoatTime * 3.f) * 12.f, FMath::Cos(GoatTime * 0.5f) >= 0.f ? 0.f : 180.f);

		if ((GoatEventTime -= DeltaSeconds) <= 0.f)
		{
			GoatEventTime = FMath::FRandRange(18.f, 30.f);
			if (GoatEvents++ % 2 == 0 && Piles.Num() < ASTBBus::PileCount)
			{
				Piles.Add(FVector2D(GoatX, 0.f));
				StinkTime = 14.f;
				if (Audio) { Audio->Play(ASTBAudio::Goat, TEXT("goass"), 0.7f); }
				Tell(TEXT("PLATSCH. Die Goaß hat in den Gang geschissen!"), FColor::Red);
				const int32 Victim = Riders.IndexOfByPredicate([](const FSTBRider& R) { return R.Figure != Sepp && R.Figure != Thief && !R.bAsleep; });
				if (Victim != INDEX_NONE)
				{
					Speak(Victim, TEXT("Pfui Teufel! Die Goaß hat da hingeschissen!"), Bus);
					Animate(Victim, 3, 3.f);
					Bus->Upset(Riders[Victim].Seat);
				}
				else
				{
					Speak(SeppIndex, TEXT("Das ist nur Dünger."), Bus);
				}
			}
			else
			{
				Money = FMath::Max(0, Money - 5);
				Tell(TEXT("Die Goaß hat einen 5er aus der Kassa gefressen! Fang sie ein: G, hingehen, E."), FColor::Red);
				if (Audio) { Audio->Play(ASTBAudio::Goat, TEXT("goass"), 0.7f); }
			}
		}
	}
	else
	{
		const FVector At = Bus->GetSeatOffset(Riders[SeppIndex].Seat);
		Bus->SetGoat(true, At.X, At.Y * 0.55f, 0.f);
	}

	for (int32 i = 0; i < ASTBBus::PileCount; ++i)
	{
		const bool bThere = Piles.IsValidIndex(i);
		Bus->SetPile(i, bThere, bThere ? static_cast<float>(Piles[i].X) : 0.f, bThere ? static_cast<float>(Piles[i].Y) : 0.f);
	}
	if (Piles.Num() > 0)
	{
		if ((StinkTime -= DeltaSeconds) <= 0.f && Riders.Num() > 0)
		{
			StinkTime = 14.f;
			const int32 i = FMath::RandRange(0, Riders.Num() - 1);
			if (Riders[i].Figure != Sepp && Riders[i].Figure != Thief)
			{
				Speak(i, TEXT("Das stinkt ja erbärmlich! Putz das weg!"), Bus);
				Annoy(i, 1, Bus);
			}
		}
	}
}

bool ASTBGameMode::HasCustomer() const
{
	return Riders.ContainsByPredicate([](const FSTBRider& R) { return R.Ticket == 1; });
}

void ASTBGameMode::Cash(int32 Cents)
{
	TillCents += Cents;
	Money += TillCents / 100;
	TillCents %= 100;
}

void ASTBGameMode::SetCursor(APlayerController* PC, bool bOn)
{
	if (bOn == bCursor)
	{
		return;
	}
	bCursor = bOn;
	PC->bShowMouseCursor = bOn;
	if (bOn)
	{
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(Mode);
	}
	else
	{
		PC->SetInputMode(FInputModeGameOnly());
	}
}

void ASTBGameMode::UpdateTickets(float DeltaSeconds, APlayerController* PC, ASTBBus* Bus, bool bAtWheel)
{
	const int32 Customer = Riders.IndexOfByPredicate([](const FSTBRider& R) { return R.Ticket == 1; });
	if (Customer == INDEX_NONE)
	{
		bSaleOpen = false;
		Till.bOpen = false;
	}
	else
	{
		Excused += DeltaSeconds;
		if (!bSaleOpen)
		{
			bSaleOpen = true;
			Till = FSTBTill();
			Till.Price = FMath::RandBool() ? 460 : 240;
			Till.bCard = FMath::FRand() < 0.35f;
			const float Note = FMath::FRand();
			Till.Given = Till.bCard ? 0 : Note < 0.55f ? 500 : Note < 0.9f ? 1000 : 2000;
			SaleTime = 0.f;
		}
		Till.bOpen = bAtWheel;
		if (bAtWheel)
		{
			SaleTime += DeltaSeconds;
			if (SaleTime > 30.f)
			{
				SaleTime = 0.f;
				Speak(Customer, TEXT("Geht's heut noch?"), Bus);
				Annoy(Customer, 1, Bus);
			}
			int32 Waiting = 0;
			for (const FSTBRider& R : Riders) { Waiting += R.Ticket == 1 ? 1 : 0; }
			Till.Title = FString::Printf(TEXT("%s: %s   (%d warten)"), Figures[Riders[Customer].Figure].Name, Till.Price == 460 ? TEXT("Tageskarte") : TEXT("Einzelfahrt"), Waiting);

			float MouseX = 0.f;
			float MouseY = 0.f;
			const ASTBHud* Hud = Cast<ASTBHud>(PC->GetHUD());
			const int32 Code = Hud && PC->WasInputKeyJustPressed(EKeys::LeftMouseButton) && PC->GetMousePosition(MouseX, MouseY) ? Hud->ButtonAt(MouseX, MouseY) : 0;
			bool bDone = false;
			if (Code == ASTBHud::CardButton && Till.bCard)
			{
				if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("piep"), 0.5f); }
				if (FMath::FRand() < 0.12f)
				{
					Till.bCard = false;
					Till.Given = 1000;
					Speak(Customer, TEXT("Abgelehnt? Na gut, dann bar."), Bus);
				}
				else
				{
					Cash(Till.Price);
					bDone = true;
					Tell(TEXT("PIEP. Karte bezahlt."), FColor::Green);
				}
			}
			else if (Code > 0 && !Till.bCard && Till.Coins.Num() < 14)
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
					Speak(Customer, TEXT("He, da fehlt was beim Rückgeld!"), Bus);
					AddRuf(-1);
					Annoy(Customer, 1, Bus);
				}
				else
				{
					Cash(Till.Price - Over);
					bDone = true;
					Tell(Over == 0 ? FString(TEXT("Stimmt genau. Gute Fahrt!")) : FString::Printf(TEXT("Zu viel zurückgegeben: %d,%02d Euro futsch."), Over / 100, Over % 100), Over == 0 ? FColor::Green : FColor::Red);
				}
			}
			if (bDone)
			{
				Riders[Customer].Ticket = 0;
				bSaleOpen = false;
				Till.bOpen = false;
				if ((Upgrades & 4) != 0 && FMath::RandBool())
				{
					Cash(100);
					Tell(TEXT("Ein Kaffee dazu: 1 Euro."), FColor::Green);
				}
			}
		}
	}
	const bool bNeedCursor = Till.bOpen || (bAtWheel && GetBusChoiceMode() != 0);
	SetCursor(PC, bNeedCursor);
	Bus->bNoLook = bNeedCursor;

	// Ortsgebiet: 50 (Moderner Reisebus: Toleranz 60 km/h).
	const float Kmh = FMath::Abs(Bus->GetSpeed()) * 0.036f;
	const float Limit = bModernBus ? 62.f : 52.f;
	if (FastTime < 0.f)
	{
		FastTime += DeltaSeconds;
	}
	else
	{
		FastTime = bAtWheel && Kmh > Limit ? FastTime + DeltaSeconds : 0.f;
	}
	if (FastTime > 3.f)
	{
		FastTime = -15.f;
		if (!bSpeedWarned)
		{
			bSpeedWarned = true;
			Tell(TEXT("Polizei: Du fährst zu schnell! Das war die Verwarnung."), FColor::Yellow);
		}
		else
		{
			Money -= 60;
			Tell(TEXT("Geblitzt! Zu schnell: 60 Euro Strafe."), FColor::Red);
		}
	}

	// O: Goaß zum Testen
	if (PC->WasInputKeyJustPressed(EKeys::O) && FindFigure(Sepp) == INDEX_NONE)
	{
		AddRider(Sepp, -1, Bus);
		bSeppSeen = true;
	}
}

void ASTBGameMode::UpdateTalk(float DeltaSeconds, APlayerController* PC, ASTBBus* Bus, bool bAtWheel)
{
	float MouseX = 0.f;
	float MouseY = 0.f;
	const ASTBHud* Hud = Cast<ASTBHud>(PC->GetHUD());
	const int32 Code = Hud && PC->WasInputKeyJustPressed(EKeys::LeftMouseButton) && PC->GetMousePosition(MouseX, MouseY) ? Hud->ButtonAt(MouseX, MouseY) : 0;

	int32 Key = PC->WasInputKeyJustPressed(EKeys::One) ? 1 : PC->WasInputKeyJustPressed(EKeys::Two) ? 2 : PC->WasInputKeyJustPressed(EKeys::Three) ? 3 : 0;
	if (Code >= ASTBHud::ChoiceButton && Code < ASTBHud::ChoiceButton + 3)
	{
		Key = Code - ASTBHud::ChoiceButton + 1;
	}

	if (DlgStep == 0)
	{
		if (!bAtWheel || Bus->IsBroken() || HasCustomer() || DrunkTime > 0.f || TaxiStage == 1 || FMath::Abs(Bus->GetSpeed()) < 150.f || (QuestionTime -= DeltaSeconds) > 0.f)
		{
			return;
		}
		QuestionTime = 5.f;
		TArray<int32> Open;
		int32 Possible = 0;
		for (int32 i = 0; i < STBDialog::TalkCount; ++i)
		{
			const int32 Who = FindFigure(STBDialog::Talks[i].Figure);
			if (Who != INDEX_NONE && Riders[Who].Ticket == 0 && !Riders[Who].bAsleep && !Riders[Who].bLeaving)
			{
				++Possible;
				if (DlgDone[i] == 0)
				{
					Open.Add(i);
				}
			}
		}
		if (Open.Num() == 0)
		{
			if (Possible > 0)
			{
				DlgDone.Init(0, STBDialog::TalkCount);
			}
			return;
		}
		DlgIndex = Open[FMath::RandRange(0, Open.Num() - 1)];
		const int32 Who = FindFigure(STBDialog::Talks[DlgIndex].Figure);
		DlgDone[DlgIndex] = 1;
		DlgId = Riders[Who].Id;
		DlgStep = 1;
		DlgTime = 18.f;
		Animate(Who, 4, 3.f);
		Speak(Who, STBDialog::Talks[DlgIndex].Open, Bus);
		return;
	}

	const STBDialog::FTalk& Talk = STBDialog::Talks[DlgIndex];
	const int32 Who = RiderById(DlgId);
	DlgTime -= DeltaSeconds;
	if (Who == INDEX_NONE || (DlgStep != 2 && DlgTime <= 0.f))
	{
		DlgStep = 0;
		QuestionTime = 30.f;
		return;
	}
	const TCHAR* Name = Figures[Riders[Who].Figure].Name;
	if (DlgStep == 1)
	{
		if (!bAtWheel)
		{
			return;
		}
		if (Key >= 1)
		{
			SayAsDriver(Talk.Mine[Key - 1]);
			Speak(Who, Talk.Back[Key - 1], Bus);
			if (Key == 1)
			{
				Riders[Who].Mood = FMath::Min(5, Riders[Who].Mood + 1);
			}
			Animate(Who, Key == 3 ? 2 : 1, 3.f);
			DlgStep = 2;
			DlgTime = 4.f;
		}
	}
	else if (DlgStep == 2)
	{
		if (DlgTime <= 0.f && !(Audio && Audio->IsSpeaking()))
		{
			Speak(Who, Talk.Then, Bus);
			Animate(Who, 4, 2.f);
			DlgStep = 3;
			DlgTime = 18.f;
		}
	}
	else if (bAtWheel)
	{
		if (Key == 1 || Key == 2)
		{
			SayAsDriver(Talk.Mine2[Key - 1]);
			Speak(Who, Talk.Back2[Key - 1], Bus);
			Animate(Who, 1, 3.f);
			const int32 Figure = Riders[Who].Figure;
			Hearts[Figure] = FMath::Min(5, Hearts[Figure] + 1);
			Tell(FString::Printf(TEXT("Freundschaft mit %s: %d/5"), Name, Hearts[Figure]), FColor::Green);
			DlgStep = 0;
			QuestionTime = FMath::FRandRange(30.f, 50.f);
		}
	}
}

void ASTBGameMode::Animate(int32 RiderIndex, int32 Anim, float Seconds)
{
	if (Riders.IsValidIndex(RiderIndex) && Anim != 0)
	{
		Riders[RiderIndex].Anim = Anim;
		Riders[RiderIndex].AnimTime = Seconds;
	}
}

void ASTBGameMode::Quiet()
{
	Convos[0].Chat = -1;
	Convos[1].Chat = -1;
	ChatTime = 30.f;
	for (FSTBRider& Rider : Riders)
	{
		Rider.Anim = 0;
		Rider.LookSeat = -1;
	}
}

float ASTBGameMode::Chatter(int32 RiderIndex, const FString& Text, int32 VoiceId, int32 Slot, ASTBBus* Bus)
{
	if (!Audio || !Riders.IsValidIndex(RiderIndex))
	{
		return 2.f;
	}
	const ASTBAudio::EChannel Channel = Slot == 0 ? ASTBAudio::Chat1 : ASTBAudio::Chat2;
	float Seconds = Audio->SayOn(Channel, VoiceId, Text, 1.1f);
	Seconds = Seconds > 0.f ? Seconds : 2.f;
	Bus->Speak(Riders[RiderIndex].Seat, Seconds);
	ShowSubtitle(Riders[RiderIndex].Figure, Text, Seconds + 1.2f);
	return Seconds;
}

void ASTBGameMode::UpdateCrowd(float DeltaSeconds, APlayerController* PC, ASTBBus* Bus, bool bAtWheel)
{
	const bool bKidsAboard = HasKids();
	TalkBonus = FMath::Max(0.f, TalkBonus - DeltaSeconds);
	for (FSTBRider& Rider : Riders)
	{
		if (Rider.AnimTime > 0.f && (Rider.AnimTime -= DeltaSeconds) <= 0.f)
		{
			Rider.Anim = 0;
			Rider.LookSeat = -1;
		}
	}

	if (Audio)
	{
		if (Riders.Num() == 0)
		{
			Audio->Stop(ASTBAudio::Murmur);
		}
		else
		{
			if (!Audio->IsPlaying(ASTBAudio::Murmur))
			{
				Audio->Play(ASTBAudio::Murmur, TEXT("gewirr"), 0.03f, true);
			}
			const float Loud = 0.02f + 0.006f * FMath::Min(Riders.Num(), 8);
			Audio->SetVolume(ASTBAudio::Murmur, ChoiceTime > 0.f ? 0.02f : Loud);
		}
	}

	if (BallTime > 0.f)
	{
		BallTime -= DeltaSeconds;
		const float Share = FMath::Clamp(1.f - BallTime / 0.9f, 0.f, 1.f);
		const FVector From = Bus->GetSeatOffset(BallFrom) + FVector(0.f, 0.f, 45.f);
		const FVector To = Bus->GetSeatOffset(BallTo) + FVector(0.f, 0.f, 45.f);
		Bus->SetBall(BallTime > 0.f, From + (To - From) * Share + FVector(0.f, 0.f, FMath::Sin(Share * PI) * 70.f));
		const int32 Hit = BallTime <= 0.f ? RiderAt(BallTo) : INDEX_NONE;
		if (Hit != INDEX_NONE)
		{
			Chatter(Hit, Pick(Mischief, 4), VoiceType[Riders[Hit].Figure], 1, Bus);
			Animate(Hit, 2, 2.5f);
			Bus->Upset(BallTo);
		}
	}

	UpdateTalk(DeltaSeconds, PC, Bus, bAtWheel);

	for (int32 Slot = 0; Slot < 2; ++Slot)
	{
		FSTBConvo& Convo = Convos[Slot];
		if (Convo.Chat < 0 || (Convo.Wait -= DeltaSeconds) > 0.f)
		{
			continue;
		}
		FChat Chat = Convo.bKids ? KidChats[Convo.bDuo ? 0 : Convo.Chat] : Chats[Convo.bDuo ? 0 : Convo.Chat];
		if (Convo.bDuo)
		{
			const STBDialog::FDuo& Duo = STBDialog::Duos[Convo.Chat];
			Chat.Kind = 0;
			Chat.Num = 4;
			for (int32 i = 0; i < 4; ++i) { Chat.Lines[i] = Duo.Lines[i]; }
		}
		const int32 A = RiderAt(Convo.SeatA);
		const int32 B = RiderAt(Convo.SeatB);
		if (A == INDEX_NONE || B == INDEX_NONE || Convo.Next >= Chat.Num)
		{
			if (Chat.Kind == 2)
			{
				Animate(A, 1, 2.5f);
				Animate(B, 1, 2.5f);
			}
			Convo.Chat = -1;
			continue;
		}
		const int32 Who = Convo.Next % 2 == 0 ? A : B;
		const int32 Other = Convo.Next % 2 == 0 ? B : A;
		Convo.Wait = Chatter(Who, Chat.Lines[Convo.Next], Convo.bDuo ? Riders[Who].Figure : VoiceType[Riders[Who].Figure], Slot, Bus) + 1.5f;
		Riders[Who].LookSeat = Riders[Other].Seat;
		Riders[Other].LookSeat = Riders[Who].Seat;
		if (Chat.Kind == 1)
		{
			Animate(Who, 2, Convo.Wait + 1.f);
			Animate(Other, 2, Convo.Wait + 1.f);
			Bus->Upset(Riders[Who].Seat);
		}
		else
		{
			Riders[Who].AnimTime = Riders[Other].AnimTime = Convo.Wait + 1.f;
		}
		++Convo.Next;
	}

	ChatTime -= DeltaSeconds;
	if (ChatTime > 0.f || ChoiceTime > 0.f || Riders.Num() == 0)
	{
		return;
	}
	const int32 Slot = 0;
	if (Convos[0].Chat >= 0 || DlgStep != 0 || HasCustomer() || (Audio && Audio->IsSpeaking()))
	{
		ChatTime = 5.f;
		return;
	}
	ChatTime = FMath::FRandRange(30.f, 55.f);
	auto Free = [&](int32 i)
	{
		const FSTBRider& R = Riders[i];
		return !R.bAsleep && !R.bLeaving && R.Figure != Thief
			&& !(Convos[0].Chat >= 0 && (Convos[0].SeatA == R.Seat || Convos[0].SeatB == R.Seat))
			&& !(Convos[1].Chat >= 0 && (Convos[1].SeatA == R.Seat || Convos[1].SeatB == R.Seat));
	};
	TArray<int32> Awake;
	for (int32 i = 0; i < Riders.Num(); ++i)
	{
		if (Free(i))
		{
			Awake.Add(i);
		}
	}
	if (Awake.Num() == 0)
	{
		return;
	}
	const int32 First = Awake[FMath::RandRange(0, Awake.Num() - 1)];
	const bool bChild = Figures[Riders[First].Figure].bChild;
	TArray<int32> Partners;
	for (const int32 i : Awake)
	{
		if (i != First && Figures[Riders[i].Figure].bChild == bChild)
		{
			Partners.Add(i);
		}
	}
	for (int32 i = 0; i < STBDialog::DuoCount; ++i)
	{
		const int32 A = FindFigure(STBDialog::Duos[i].A);
		const int32 B = FindFigure(STBDialog::Duos[i].B);
		if (DuoDone[i] == 0 && A != INDEX_NONE && B != INDEX_NONE && Free(A) && Free(B) && Riders[A].Ticket == 0 && Riders[B].Ticket == 0)
		{
			DuoDone[i] = 1;
			Convos[Slot].Chat = i;
			Convos[Slot].bDuo = true;
			Convos[Slot].bKids = false;
			Convos[Slot].Next = 0;
			Convos[Slot].SeatA = Riders[A].Seat;
			Convos[Slot].SeatB = Riders[B].Seat;
			Convos[Slot].Wait = 0.f;
			return;
		}
	}
	const float Dice = FMath::FRand();
	if (Dice < 0.55f && Partners.Num() > 0)
	{
		const int32 Second = Partners[FMath::RandRange(0, Partners.Num() - 1)];
		const int32 Count = bChild ? UE_ARRAY_COUNT(KidChats) : UE_ARRAY_COUNT(Chats);
		int32 Chat = FMath::RandRange(0, Count - 1);
		if (!bChild && Chats[Chat].bAdult && bKidsAboard)
		{
			Chat = 0;
		}
		Convos[Slot].Chat = Chat;
		Convos[Slot].bKids = bChild;
		Convos[Slot].bDuo = false;
		Convos[Slot].Next = 0;
		Convos[Slot].SeatA = Riders[First].Seat;
		Convos[Slot].SeatB = Riders[Second].Seat;
		Convos[Slot].Wait = 0.f;
	}
	else if (Dice < 0.72f)
	{
		Animate(First, FMath::RandBool() ? 3 : 4, 2.5f);
		Chatter(First, Pick(Shouts, 12), VoiceType[Riders[First].Figure], Slot, Bus);
	}
	else if (Dice < 0.85f && Riders.Num() > 1 && BallTime <= 0.f)
	{
		BallFrom = Riders[First].Seat;
		BallTo = Riders[(First + 1 + FMath::RandRange(0, Riders.Num() - 2)) % Riders.Num()].Seat;
		BallTime = 0.9f;
		Animate(First, 4, 1.f);
	}
	else
	{
		const int32 Figure = Riders[First].Figure;
		const FList& List = FMath::RandBool() ? Daily[Figure] : Gossip[Figure];
		Chatter(First, List.Lines[FMath::RandRange(0, List.Num - 1)], Figure, Slot, Bus);
		Animate(First, FMath::RandBool() ? 1 : 4, 2.f);
	}
}

void ASTBGameMode::UpdateSound(float DeltaSeconds, APlayerController* PC, ASTBBus* Bus)
{
	if (!Audio)
	{
		return;
	}
	const float Speed = FMath::Abs(Bus->GetSpeed());

	if (!Audio->IsPlaying(ASTBAudio::Engine))
	{
		Audio->Play(ASTBAudio::Engine, TEXT("motor"), 0.12f, true);
	}
	Audio->SetPitch(ASTBAudio::Engine, 0.8f + Speed / 1600.f);
	Audio->SetVolume(ASTBAudio::Engine, 0.1f + Speed / 12000.f);

	if (Bus->IsDoorOpen() != bPrevDoor)
	{
		bPrevDoor = Bus->IsDoorOpen();
		Audio->Play(ASTBAudio::Door, TEXT("tuer"), 0.5f);
	}

	HornCooldown = FMath::Max(0.f, HornCooldown - DeltaSeconds);
	if (PC->WasInputKeyJustPressed(EKeys::H) && HornCooldown <= 0.f)
	{
		HornCooldown = 1.f;
		Audio->Play(ASTBAudio::Horn, (Upgrades & 2) != 0 ? TEXT("hupe3") : TEXT("hupe"), 0.6f);
		const int32 MiaIndex = FindFigure(Mia);
		if (MiaIndex != INDEX_NONE)
		{
			Riders[MiaIndex].Mood = FMath::Min(5, Riders[MiaIndex].Mood + 1);
			Speak(MiaIndex, TEXT("Hihi, nochmal!"), Bus);
		}
	}

	if (bGoatLoose && (BleatTime -= DeltaSeconds) <= 0.f)
	{
		BleatTime = FMath::FRandRange(20.f, 35.f);
		Audio->Play(ASTBAudio::Goat, TEXT("goass"), 0.7f);
	}

	if (PC->WasInputKeyJustPressed(EKeys::V))
	{
		bFahrerin = !bFahrerin;
		GConfig->SetBool(TEXT("SmallTownBoss"), TEXT("Fahrerin"), bFahrerin, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
		Tell(bFahrerin ? TEXT("Du bist jetzt die Fahrerin.") : TEXT("Du bist jetzt der Fahrer."), FColor::White);
		SayAsDriver(STBLines::PlayerTalk[0]);
	}

	if (PC->WasInputKeyJustPressed(EKeys::K))
	{
		Station = (Station + 1) % 3;
		NewsTime = 8.f;
		if (Station == 0)
		{
			Audio->Stop(ASTBAudio::Radio);
			Tell(TEXT("Radio aus."), FColor::White);
		}
		else
		{
			Audio->Play(ASTBAudio::Radio, Station == 1 ? TEXT("radio_radau") : TEXT("welle_berg"), 0.1f, true);
			Tell(Station == 1 ? TEXT("Radio Radau: Musik und Ortsnachrichten.") : TEXT("Welle Berg: Volksmusik."), FColor::White);
		}
	}
	if (Station != 0)
	{
		Audio->SetVolume(ASTBAudio::Radio, Audio->IsPlaying(ASTBAudio::Voice) ? 0.03f : 0.1f);
	}
	if (Station == 1 && (NewsTime -= DeltaSeconds) <= 0.f && !Audio->IsSpeaking())
	{
		NewsTime = 120.f;
		const TCHAR* Text = bCaughtNews ? NewsCaught : bEscapedNews ? NewsEscaped : (Ruf >= 65 && FMath::RandBool()) ? NewsGood : (Ruf <= 35) ? NewsBad : Pick(News, 4);
		bCaughtNews = false;
		bEscapedNews = false;
		ShowSubtitle(RadioVoice, Text, 7.f);
		Audio->Say(RadioVoice, Text);
	}
}

void ASTBGameMode::UpdateGestures(float DeltaSeconds, APlayerController* PC, ASTBBus* Bus, ASTBWalker* Walker)
{
	const bool bKids = HasKids();
	const bool bInBus = !Walker || Walker->IsInside();

	int32 Target = INDEX_NONE;
	if (bInBus && Riders.Num() > 0)
	{
		if (Walker)
		{
			float Best = 220.f;
			for (int32 i = 0; i < Riders.Num(); ++i)
			{
				const FVector At = Bus->GetActorTransform().TransformPosition(Bus->GetSeatOffset(Riders[i].Seat));
				const float Distance = FVector::Dist2D(Walker->GetActorLocation() + Walker->GetActorForwardVector() * 80.f, At);
				if (Distance < Best)
				{
					Best = Distance;
					Target = i;
				}
			}
		}
		else
		{
			Target = FMath::RandRange(0, Riders.Num() - 1);
		}
	}

	auto Complaint = [bKids](const FFigure& Who)
	{
		return FString((!bKids && FMath::RandBool()) ? Pick(Who.Adult, 2) : Pick(Who.Angry, 3));
	};

	AnnounceCooldown = FMath::Max(0.f, AnnounceCooldown - DeltaSeconds);
	if (PC->WasInputKeyJustPressed(EKeys::B))
	{
		const TCHAR* Mild[] = { TEXT("Ruhe auf den billigen Plätzen!"), TEXT("Na servas, so ein Benehmen!"), TEXT("Jetzt reicht's aber!") };
		SayAsDriver(bKids ? Pick(Mild, 3) : Pick(Rough, 5));
		Quiet();
		if (Target != INDEX_NONE)
		{
			Bus->Upset(Riders[Target].Seat);
			Speak(Target, Complaint(Figures[Riders[Target].Figure]), Bus);
			AddRuf(-1);
			Annoy(Target, bKids ? 1 : 2, Bus);
		}
	}
	else if (PC->WasInputKeyJustPressed(EKeys::M) && FingerTime <= 0.f)
	{
		FingerTime = 2.f;
		bIndexFinger = bKids && bInBus;
		if (bIndexFinger)
		{
			SayAsDriver(TEXT("Du du du!"));
		}
		if (Target != INDEX_NONE)
		{
			Bus->Upset(Riders[Target].Seat);
			if (bIndexFinger)
			{
				Speak(Target, TEXT("Ja, ja, schon gut."), Bus);
			}
			else
			{
				Speak(Target, Complaint(Figures[Riders[Target].Figure]), Bus);
				AddRuf(-1);
				Annoy(Target, 2, Bus);
			}
		}
	}
	else if (PC->WasInputKeyJustPressed(EKeys::R) && SmokingTime <= 0.f)
	{
		if (bKids && bInBus)
		{
			SayAsDriver(TEXT("Nein, nicht vor den Kindern."));
		}
		else
		{
			SmokingTime = 6.f;
			if (bInBus && Riders.Num() > 0)
			{
				const int32 Cougher = Target != INDEX_NONE ? Target : 0;
				Bus->Upset(Riders[Cougher].Seat);
				Speak(Cougher, TEXT("Hust! Im Bus ist Rauchverbot!"), Bus);
				AddRuf(-1);
				for (int32 i = 0; i < Riders.Num(); ++i)
				{
					Annoy(i, 1, Bus);
				}
			}
		}
	}
	else if (PC->WasInputKeyJustPressed(EKeys::N) && bInBus && AnnounceCooldown <= 0.f)
	{
		AnnounceCooldown = 30.f;
		SayAsDriver(TEXT("Liebe Fahrgäste, bitte Ruhe bewahren. Wir sind gleich da."));
		Quiet();
		for (FSTBRider& Rider : Riders)
		{
			Rider.Mood = FMath::Min(5, Rider.Mood + 1);
		}
	}

	const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
	const FRotator View = PC->PlayerCameraManager->GetCameraRotation();
	const FRotationMatrix Axes(View);
	const FVector Ahead = Axes.GetUnitAxis(EAxis::X);
	const FVector Right = Axes.GetUnitAxis(EAxis::Y);
	const FVector Up = Axes.GetUnitAxis(EAxis::Z);

	FingerTime = FMath::Max(0.f, FingerTime - DeltaSeconds);
	const FVector Palm = Eye + Ahead * 45.f + Right * 14.f - Up * 9.f;
	const FVector Wag = bIndexFinger ? Right * FMath::Sin(FingerTime * 14.f) * 1.5f : FVector::ZeroVector;
	const FVector LongFinger = bIndexFinger ? Up * 7.f - Right * 2.5f + Wag : Up * 7.f;
	const FVector StubA = bIndexFinger ? Up * 4.f : Up * 4.f - Right * 2.5f;
	const FVector HandOffsets[] = { FVector::ZeroVector, LongFinger, StubA, Up * 4.f + Right * 2.5f };
	for (int32 i = 0; i < HandParts.Num(); ++i)
	{
		HandParts[i]->SetActorHiddenInGame(FingerTime <= 0.f);
		HandParts[i]->SetActorLocationAndRotation(Palm + HandOffsets[i], View);
	}

	SmokingTime = FMath::Max(0.f, SmokingTime - DeltaSeconds);
	const FVector Mouth = Eye + Ahead * 30.f + Right * 5.f - Up * 9.f;
	for (int32 i = 0; i < CigaretteParts.Num(); ++i)
	{
		CigaretteParts[i]->SetActorHiddenInGame(SmokingTime <= 0.f);
		FVector At = Mouth;
		if (i == 1)
		{
			At += Ahead * 4.f;
		}
		else if (i >= 2)
		{
			const float Age = FMath::Frac(SmokingTime * 0.5f + i / 3.f);
			At += Ahead * (6.f + (1.f - Age) * 8.f) + Up * (1.f - Age) * 12.f;
		}
		CigaretteParts[i]->SetActorLocationAndRotation(At, View);
	}
}

void ASTBGameMode::StandUp(APlayerController* PC, ASTBBus* Bus)
{
	FVector Spot = Bus->GetActorTransform().TransformPosition(FVector(230.f, 0.f, 0.f));
	Spot.Z = Bus->GetActorLocation().Z + 20.f;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ASTBWalker* Walker = GetWorld()->SpawnActor<ASTBWalker>(ASTBWalker::StaticClass(), Spot, FRotator(0.f, Bus->GetActorRotation().Yaw + 180.f, 0.f), Params);
	if (!Walker)
	{
		return;
	}
	Bus->SetInterior(true);
	ChoiceTime = 0.f;
	PC->Possess(Walker);
	Walker->SetInside(Bus);
}

void ASTBGameMode::UpdateInside(APlayerController* PC, ASTBWalker* Walker, ASTBBus* Bus)
{
	const FTransform BusTransform = Bus->GetActorTransform();
	const FVector Local = BusTransform.InverseTransformPosition(Walker->GetActorLocation());
	const FVector Ahead = Walker->GetActorLocation() + Walker->GetActorForwardVector() * 80.f;
	const bool bKids = HasKids();

	int32 Target = INDEX_NONE;
	float Best = 220.f;
	for (int32 i = 0; i < Riders.Num(); ++i)
	{
		const float Distance = FVector::Dist2D(Ahead, BusTransform.TransformPosition(Bus->GetSeatOffset(Riders[i].Seat)));
		if (Distance < Best)
		{
			Best = Distance;
			Target = i;
		}
	}
	auto Near = [&](float X, float Y)
	{
		return FVector::Dist2D(Ahead, BusTransform.TransformPosition(FVector(X, Y, 0.f))) < 100.f;
	};
	const bool bAtGoat = bGoatLoose && Near(GoatX, 0.f);
	int32 AtPile = INDEX_NONE;
	for (int32 i = 0; i < Piles.Num(); ++i)
	{
		if (Near(static_cast<float>(Piles[i].X), static_cast<float>(Piles[i].Y)))
		{
			AtPile = i;
		}
	}
	const bool bAtTeeth = TeethId >= 0 && Near(static_cast<float>(TeethAt.X), static_cast<float>(TeethAt.Y));
	const bool bAtHen = HenId >= 0 && Near(HenX, 0.f);
	const bool bAtStroller = StrollerState == 1 && Near(static_cast<float>(StrollerAt.X), static_cast<float>(StrollerAt.Y));
	const bool bAtSuitcase = SuitcaseState == 1 && Near(static_cast<float>(SuitcaseAt.X), static_cast<float>(SuitcaseAt.Y));

	FString Look = TEXT("Im Bus: W/S gehen, A/D drehen  |  Vorne G: wieder hinsetzen");
	if (bAtGoat)
	{
		Look = TEXT("Die Goaß!  E: einfangen");
	}
	else if (bAtHen)
	{
		Look = TEXT("Die Henne!  E: fangen");
	}
	else if (bAtTeeth)
	{
		Look = TEXT("Ein Gebiss im Gang.  E: aufheben");
	}
	else if (AtPile != INDEX_NONE)
	{
		Look = FString::Printf(TEXT("Der Haufen.  E: putzen (%d von 3)"), Wipes);
	}
	else if (bAtStroller)
	{
		Look = TEXT("Der Kinderwagen.  E: hinten sichern");
	}
	else if (bAtSuitcase)
	{
		Look = TEXT("Ein Koffer im Gang.  E: verstauen");
	}
	else if (Target != INDEX_NONE)
	{
		const FSTBRider& Seen = Riders[Target];
		Look = FString::Printf(TEXT("Vor dir: %s (%s).  E: reden"), Figures[Seen.Figure].Name, Seen.bAsleep ? TEXT("schläft") : Seen.bLeaving ? TEXT("will raus") : Seen.Mood >= 4 ? TEXT("gut drauf") : Seen.Mood >= 2 ? TEXT("geht so") : TEXT("grantig"));
		if (!Seen.bChecked && !Seen.bAsleep && !Seen.bLeaving)
		{
			Look = FString::Printf(TEXT("Vor dir: %s.  E: Fahrschein kontrollieren"), Figures[Seen.Figure].Name);
		}
	}
	SetPrompt(Look);

	if (PC->WasInputKeyJustPressed(EKeys::E))
	{
		if (bAtGoat)
		{
			bGoatLoose = false;
			const int32 SeppIndex = FindFigure(Sepp);
			Speak(SeppIndex, TEXT("Passt wie die Faust aufs Aug, im Guten."), Bus);
			AddRuf(3);
		}
		else if (bAtHen)
		{
			UseItem(1, Bus);
		}
		else if (bAtTeeth)
		{
			UseItem(0, Bus);
		}
		else if (AtPile != INDEX_NONE)
		{
			if (++Wipes >= 3)
			{
				Wipes = 0;
				Piles.RemoveAt(AtPile);
				Tell(TEXT("Sauber. Na ja, fast."), FColor::Green);
				AddRuf(2);
			}
		}
		else if (bAtStroller)
		{
			StrollerState = 2;
			StrollerAt = FVector2D(-385.f, 0.f);
			Speak(FindFigure(Nicole), TEXT("Danke, so steht er gut."), Bus);
			AddRuf(2);
		}
		else if (bAtSuitcase)
		{
			SuitcaseState = 2;
			SuitcaseAt = FVector2D(-400.f, -60.f);
			Speak(FindFigure(Gruber), TEXT("Na endlich. Danke."), Bus);
			AddRuf(1);
		}
		else if (Target != INDEX_NONE && Riders[Target].Figure == Thief && bStolen)
		{
			Riders.RemoveAt(Target);
			bStolen = false;
			bCaughtNews = true;
			Money += 5;
			ChoiceTime = 0.f;
			Tell(TEXT("Erwischt! Die Geldbörse ist wieder da, 5 Euro Finderlohn. Der Dieb fliegt raus."), FColor::Green);
			AddRuf(5);
			return;
		}
		else if (Target != INDEX_NONE && Riders[Target].bAsleep)
		{
			Riders[Target].bAsleep = false;
			Riders[Target].Awake = 40.f;
			Speak(Target, TEXT("Hä? Samma da?"), Bus);
			AddRuf(1);
		}
		else if (Target != INDEX_NONE && !Riders[Target].bLeaving && !Riders[Target].bChecked)
		{
			SayAsDriver(TEXT("Fahrschein bitte!"));
			ChoiceTime = 0.f;
			if (Riders[Target].Ticket == 0)
			{
				Riders[Target].bChecked = true;
				Speak(Target, TEXT("Da, bitte schön."), Bus);
			}
			else if (Riders[Target].Ticket == 1)
			{
				Speak(Target, TEXT("Ich will eh zahlen, setz dich ans Steuer."), Bus);
			}
			else
			{
				ControlSeat = Riders[Target].Seat;
				ControlTime = 20.f;
				Speak(Target, TEXT("Äh, den hab ich daheim liegen lassen."), Bus);
				Animate(Target, 4, 2.f);
			}
		}
		else if (Target != INDEX_NONE && !Riders[Target].bLeaving)
		{
			const int32 Figure = Riders[Target].Figure;
			ChoiceSeat = Riders[Target].Seat;
			ChoiceTime = 25.f;
			const FList& List = Greet[Figure];
			Speak(Target, List.Lines[FMath::RandRange(0, List.Num - 1)], Bus);
			Animate(Target, 4, 1.5f);
		}
	}

	float MouseX = 0.f;
	float MouseY = 0.f;
	const ASTBHud* Hud = Cast<ASTBHud>(PC->GetHUD());
	const int32 Code = Hud && PC->WasInputKeyJustPressed(EKeys::LeftMouseButton) && PC->GetMousePosition(MouseX, MouseY) ? Hud->ButtonAt(MouseX, MouseY) : 0;

	// Schwarzfahrer: was tun?
	ControlTime -= GetWorld()->GetDeltaSeconds();
	const int32 Caught = ControlTime > 0.f ? RiderAt(ControlSeat) : INDEX_NONE;
	if (Caught != INDEX_NONE && Riders[Caught].Ticket == 2)
	{
		SetCursor(PC, true);
		Walker->bNoLook = true;
		int32 Choice = PC->WasInputKeyJustPressed(EKeys::One) ? 1 : PC->WasInputKeyJustPressed(EKeys::Two) ? 2 : PC->WasInputKeyJustPressed(EKeys::Three) ? 3 : 0;
		if (Code >= ASTBHud::ChoiceButton && Code < ASTBHud::ChoiceButton + 3)
		{
			Choice = Code - ASTBHud::ChoiceButton + 1;
		}
		if (Choice != 0)
		{
			ControlTime = 0.f;
			SetCursor(PC, false);
			Walker->bNoLook = false;
			Riders[Caught].Ticket = 0;
			Riders[Caught].bChecked = true;
			if (Choice == 1)
			{
				Money += 20;
				Speak(Caught, TEXT("Zwanzig Euro? Das ist ja Wucher!"), Bus);
				Riders[Caught].Mood = FMath::Max(1, Riders[Caught].Mood - 2);
				AddRuf(1);
			}
			else if (Choice == 2)
			{
				SayAsDriver(TEXT("Raus mit dir!"));
				Riders[Caught].bLeaving = true;
				Speak(Caught, TEXT("Ist ja schon gut, ich geh."), Bus);
				Tell(TEXT("Geht beim nächsten Öffnen der Tür (oder sofort, wenn sie offen ist)."), FColor::Yellow);
				AddRuf(1);
			}
			else
			{
				Speak(Caught, TEXT("Danke, du bist ein Schatz."), Bus);
				Riders[Caught].Mood = 5;
			}
		}
		return;
	}

	// Small Talk: Thema wählen
	ChoiceTime -= GetWorld()->GetDeltaSeconds();
	int32 Partner = ChoiceTime > 0.f ? RiderAt(ChoiceSeat) : INDEX_NONE;
	if (Partner != INDEX_NONE && (Riders[Partner].bLeaving || FVector::Dist2D(Walker->GetActorLocation(), BusTransform.TransformPosition(Bus->GetSeatOffset(ChoiceSeat))) > 300.f))
	{
		ChoiceTime = 0.f;
		Partner = INDEX_NONE;
	}
	if (Partner != INDEX_NONE)
	{
		SetCursor(PC, true);
		Walker->bNoLook = true;
		const int32 Figure = Riders[Partner].Figure;
		const FFigure& Who = Figures[Figure];
		int32 Choice = PC->WasInputKeyJustPressed(EKeys::One) ? 1 : PC->WasInputKeyJustPressed(EKeys::Two) ? 2 : PC->WasInputKeyJustPressed(EKeys::Three) ? 3 : PC->WasInputKeyJustPressed(EKeys::Four) ? 4 : 0;
		if (Code >= ASTBHud::ChoiceButton && Code < ASTBHud::ChoiceButton + 4)
		{
			Choice = Code - ASTBHud::ChoiceButton + 1;
		}
		if (Choice >= 1 && Choice <= 3)
		{
			ChoiceTime = 25.f;
			SayAsDriver(PlayerTalk[Choice - 1]);
			if (Choice == 3 && Hearts[Figure] < 1)
			{
				const TCHAR* Text = Pick(NoDeal, 2);
				if (Audio) { Audio->Say(VoiceType[Figure], Text); }
				Bus->Speak(ChoiceSeat, 2.f);
				ShowSubtitle(Figure, Text, 4.f);
			}
			else
			{
				const FList& List = Choice == 1 ? Daily[Figure] : Choice == 2 ? Gossip[Figure] : Friend[Figure];
				const int32 Slot = Figure * 4 + Choice;
				Speak(Partner, List.Lines[LineCount[Slot]++ % List.Num], Bus);
				Animate(Partner, FMath::RandBool() ? 1 : 0, 1.5f);
				if (++Talks[Figure] % 2 == 0)
				{
					Hearts[Figure] = FMath::Min(5, Hearts[Figure] + 1);
				}
				if (TalkBonus <= 0.f)
				{
					TalkBonus = 8.f;
					Riders[Partner].Mood = FMath::Min(5, Riders[Partner].Mood + 1);
				}
			}
		}
		else if (Choice == 4 && Who.bChild)
		{
			ChoiceTime = 0.f;
			SetCursor(PC, false);
			Walker->bNoLook = false;
			SayAsDriver(TEXT("Ab in die erste Reihe!"));
			Speak(Partner, TEXT("Ja, ich darf ganz vorne sitzen!"), Bus);
			const int32 Front = RiderAt(0);
			if (Front != INDEX_NONE)
			{
				Riders[Front].Seat = Riders[Partner].Seat;
			}
			Riders[Partner].Seat = 0;
		}
		else if (Choice == 4)
		{
			SayAsDriver(TEXT("Beschwerden bitte in den Auspuff sprechen."));
			if (FMath::RandBool())
			{
				ChoiceTime = 25.f;
				Speak(Partner, TEXT("Ha! Der war gut."), Bus);
				Animate(Partner, 1, 2.5f);
				Riders[Partner].Mood = FMath::Min(5, Riders[Partner].Mood + 1);
			}
			else
			{
				Speak(Partner, (!bKids && FMath::RandBool()) ? Pick(Who.Adult, 2) : Pick(Who.Angry, 3), Bus);
				Animate(Partner, 2, 3.f);
				Annoy(Partner, 1, Bus);
			}
		}
	}
	else
	{
		SetCursor(PC, false);
		Walker->bNoLook = false;
	}

	if (PC->WasInputKeyJustPressed(EKeys::G) && Local.X > 150.f)
	{
		ChoiceTime = 0.f;
		SetCursor(PC, false);
		Walker->bNoLook = false;
		Bus->SetInterior(false);
		PC->Possess(Bus);
		Walker->Destroy();
	}
}

void ASTBGameMode::AddWaiting(int32 StopIndex, int32 Count)
{
	FSTBStop& Stop = Stops[StopIndex];
	const FVector Base = Stop.Location + (StopIndex % 2 == 0 ? FVector(150, 650, 90) : FVector(650, 150, 90));
	for (int32 i = 0; i < Count && Stop.Waiting.Num() < 5; ++i)
	{
		const FVector Offset = StopIndex % 2 == 0 ? FVector(Stop.Waiting.Num() * 90.f, 0, 0) : FVector(0, Stop.Waiting.Num() * 90.f, 0);
		Stop.Waiting.Add(STBShapes::Box(GetWorld(), Base + Offset, FVector(40, 50, 180), FLinearColor(0.1f, 0.2f, 0.6f), false));
	}
}

void ASTBGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (SubtitleTimer > 0.f)
	{
		SubtitleTimer = FMath::Max(0.f, SubtitleTimer - DeltaSeconds);
	}
	if (BannerTimer > 0.f)
	{
		BannerTimer = FMath::Max(0.f, BannerTimer - DeltaSeconds);
	}

	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC)
	{
		return;
	}
	if (GEngine)
	{
		GEngine->ClearOnScreenDebugMessages();
	}
	if (ASTBBus* Possessed = Cast<ASTBBus>(PC->GetPawn()))
	{
		BusRef = Possessed;
	}
	ASTBBus* Bus = BusRef.Get();
	if (!Bus)
	{
		return;
	}
	if (bStarted && UpdateMenu(PC, Bus))
	{
		return;
	}
	if (bStarted)
	{
		UpdateTutorial(PC);
	}
	if (bStarted && UpdateTree(PC))
	{
		return;
	}
	if (!bStarted)
	{
		bStarted = true;
		Bus->SetModernBus(bModernBus);
		EnterRoom(PC, Bus);
		if (bHaveSave && Day >= 2)
		{
			OpenMorning();
		}
		if (!bHaveSave)
		{
			Phase = 3; // Spielstart: Figur, Geschichte, Branche
			SetupStep = 0;
		}
		LoadSettings();
		OpenMenu(PC, true); // zuerst der Startbildschirm
		return;
	}
	MoveTown(DeltaSeconds);
	UpdateTraffic(DeltaSeconds, Bus);
	UpdateWeather(DeltaSeconds);
	AnimateMouths(DeltaSeconds);
	UpdateMatePlayer(PC);
	if (Phase != 1)
	{
		UpdateRoom(DeltaSeconds, PC, Bus);
		return;
	}
	UpdateShift(DeltaSeconds, PC, Bus);
	if (Phase != 1)
	{
		return; // Feierabend
	}
	ASTBWalker* OnFeet = Cast<ASTBWalker>(PC->GetPawn());
	const ASTBWalker* OnFeetNow = OnFeet;
	UpdateRiders(DeltaSeconds, PC, Bus);
	UpdateSound(DeltaSeconds, PC, Bus);
	UpdateCrowd(DeltaSeconds, PC, Bus, OnFeetNow == nullptr);
	UpdateTickets(DeltaSeconds, PC, Bus, OnFeetNow == nullptr);
	UpdateTaxi(DeltaSeconds, PC, Bus, OnFeetNow == nullptr);
	UpdateFun(DeltaSeconds, PC, Bus, OnFeetNow == nullptr);
	if (OnFeetNow && OnFeetNow->IsInside())
	{
		Excused += DeltaSeconds;
	}
	UpdateGestures(DeltaSeconds, PC, Bus, OnFeet);
	if (OnFeet)
	{
		if (OnFeet->IsInside())
		{
			UpdateInside(PC, OnFeet, Bus);
		}
		else
		{
			UpdateOnFoot(PC, OnFeet, Bus);
		}
		return;
	}
	if (FMath::Abs(Bus->GetSpeed()) < 5.f && PC->WasInputKeyJustPressed(EKeys::G))
	{
		StandUp(PC, Bus);
		return;
	}

	const bool bStanding = FMath::Abs(Bus->GetSpeed()) < 5.f;
	int32 AtStop = INDEX_NONE;
	for (int32 i = 0; i < Stops.Num(); ++i)
	{
		if (bStanding && FVector::Dist2D(Bus->GetActorLocation(), Stops[i].Location) < 900.f)
		{
			AtStop = i;
		}
	}

	FString Hint = TEXT("W/S Fahren  |  A/D Lenken  |  Leertaste Bremse  |  C Kamera  |  G Aufstehen  |  H Hupe  |  K Radio  |  N Durchsage");
	if (Bus->IsDoorOpen())
	{
		Hint = TEXT("Tür offen  —  E: Tür schließen");
	}
	else if (AtStop != INDEX_NONE)
	{
		Hint = FString::Printf(TEXT("Haltestelle %s  —  E: Tür öffnen"), *Stops[AtStop].Name);
	}
	SetPrompt(Hint);

	if (bStanding && PC->WasInputKeyJustPressed(EKeys::E))
	{
		if (Bus->IsDoorOpen() && HasCustomer())
		{
			Tell(TEXT("Erst alle Fahrscheine verkaufen, dann Tür zu."), FColor::Yellow);
		}
		else
		{
			Bus->ToggleDoor();
		}
		if (Bus->IsDoorOpen() && AtStop != INDEX_NONE && !HasCustomer())
		{
			Arrive(AtStop, Bus);
		}
	}

	UpdateBreakdown(DeltaSeconds, PC, Bus);
}
