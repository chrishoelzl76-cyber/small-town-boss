#include "STBGameMode.h"
#include "ProceduralMeshComponent.h"
#include "STBSongs.h"
#include "STBHud.h"
#include "STBDialog.h"
#include "STBAudio.h"
#include "STBLines.h"
#include "STBBus.h"
#include "STBWalker.h"
#include "STBShapes.h"
#include "STBProps.h"
#include "Animation/AnimSequence.h"
#include "Animation/SkeletalMeshActor.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TextRenderActor.h"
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

// Senkrechte Steinmauer entlang einer Linie: UV.x = Länge in cm, das Material setzt die Steine
static void SpawnStoneWall(UWorld* World, const TArray<FVector>& Top, float BottomZ)
{
	AActor* Holder = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (!Holder)
	{
		return;
	}
	UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(Holder);
	Holder->SetRootComponent(Mesh);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->RegisterComponent();

	TArray<FVector> Verts;
	TArray<int32> Tris;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	float Length = 0.f;
	for (int32 i = 0; i < Top.Num(); ++i)
	{
		if (i > 0)
		{
			Length += FVector::Dist2D(Top[i - 1], Top[i]);
		}
		const FVector Along = (Top[FMath::Min(i + 1, Top.Num() - 1)] - Top[FMath::Max(i - 1, 0)]).GetSafeNormal2D();
		const FVector Normal(-Along.Y, Along.X, 0.f);
		for (const float Z : { float(Top[i].Z), BottomZ })
		{
			Verts.Add(FVector(Top[i].X, Top[i].Y, Z));
			Normals.Add(Normal);
			UVs.Add(FVector2D(Length, Z));
		}
		if (i > 0)
		{
			const int32 V = i * 2 - 2;
			Tris.Append({ V, V + 1, V + 3, V, V + 3, V + 2 });
		}
	}
	Mesh->CreateMeshSection(0, Verts, Tris, Normals, UVs, TArray<FColor>(), TArray<FProcMeshTangent>(), false);
	if (UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Umgebung/M_STBStuetzmauer.M_STBStuetzmauer")))
	{
		Mesh->SetMaterial(0, Mat);
	}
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
	SpawnExtraCrowd();
	LoadGame();
	SpawnTraffic();
	BuildVegetation();
	BuildAmbientSteam();
	GConfig->GetInt(*SlotSection(), TEXT("Ausbau"), Upgrades, GGameUserSettingsIni);
	Super::StartPlay();
}

void ASTBGameMode::SpawnLight()
{
	UWorld* World = GetWorld();

	// Warmes, märchenhaftes Tavern-Legends-Sonnenlicht (goldene Nachmittagssonne, weiche Schatten, null Schatten-Flecken auf Gesichtern!)
	ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>();
	Sun->GetLightComponent()->SetMobility(EComponentMobility::Movable);
	Sun->SetActorRotation(FRotator(-36.f, 42.f, 0.f));
	if (UDirectionalLightComponent* SunLight = Cast<UDirectionalLightComponent>(Sun->GetLightComponent()))
	{
		SunLight->SetIntensity(3.8f);
		SunLight->SetLightColor(FLinearColor(1.0f, 0.90f, 0.72f));
		SunLight->LightSourceAngle = 4.0f;
		SunLight->DynamicShadowDistanceMovableLight = 18000.f;
		SunLight->DynamicShadowCascades = 4;
		SunLight->ShadowBias = 0.60f;
		SunLight->ContactShadowLength = 0.03f;
		SunLight->ForwardShadingPriority = 1;
		// Sanfte Sonnenstrahlen, wenn man Richtung Sonne schaut
		SunLight->bEnableLightShaftBloom = true;
		SunLight->BloomScale = 0.09f;
		SunLight->BloomThreshold = 0.12f;
		SunLight->BloomTint = FColor(255, 214, 150);
		SunLight->bEnableLightShaftOcclusion = true;
		SunLight->OcclusionMaskDarkness = 0.55f;
		SunLight->MarkRenderStateDirty();
	}

	Lights.Add(Sun);

	// Sanftes, warm-blaues Himmels-Gegenlicht für weiche, farbstarke Schatten wie in Tavern Legends (keine harten schwarzen Gesichtsschatten!)
	ADirectionalLight* Fill = World->SpawnActor<ADirectionalLight>();
	Fill->GetLightComponent()->SetMobility(EComponentMobility::Movable);
	Fill->SetActorRotation(FRotator(-28.f, 222.f, 0.f));
	Fill->GetLightComponent()->SetCastShadows(false);
	Fill->GetLightComponent()->SetIntensity(0.95f);
	Fill->GetLightComponent()->SetLightColor(FLinearColor(0.84f, 0.90f, 1.0f));
	Lights.Add(Fill);

	World->SpawnActor<ASkyAtmosphere>();
	World->SpawnActor<AVolumetricCloud>(); // Echte weiche 3D-Alpenwolken am Himmel!

	// Märchenhafter gold-blauer Alpen-Horizontdunst (Tavern-Legends-Tiefenwirkung!)
	if (AExponentialHeightFog* Fog = World->SpawnActor<AExponentialHeightFog>(FVector(0.f, 0.f, 120.f), FRotator::ZeroRotator))
	{
		if (UExponentialHeightFogComponent* FogComp = Fog->GetComponent())
		{
			FogComp->SetFogDensity(0.0024f);
			FogComp->SetFogHeightFalloff(0.16f);
			FogComp->SetFogInscatteringColor(FLinearColor(0.62f, 0.76f, 0.94f));
			FogComp->SetStartDistance(5200.f);
			FogComp->SetFogMaxOpacity(0.58f);
		}
		FogRef = Fog;
	}

	// Tavern-Legends-Post-Processing: warme goldene Farben, saubere Belichtung, weiche Kontaktschatten & dezenter Sonnenglanz!
	if (APostProcessVolume* PPV = World->SpawnActor<APostProcessVolume>())
	{
		PPV->bUnbound = true;
		FPostProcessSettings& PP = PPV->Settings;
		PP.bOverride_AutoExposureBias = true;
		PP.AutoExposureBias = -0.18f;
		PP.bOverride_AmbientOcclusionIntensity = true;
		PP.AmbientOcclusionIntensity = 0.66f;
		PP.bOverride_AmbientOcclusionRadius = true;
		PP.AmbientOcclusionRadius = 110.f;
		PP.bOverride_AmbientOcclusionQuality = true;
		PP.AmbientOcclusionQuality = 75.f;
		PP.bOverride_FilmSlope = true;
		PP.FilmSlope = 0.86f;
		PP.bOverride_FilmToe = true;
		PP.FilmToe = 0.52f;
		PP.bOverride_FilmShoulder = true;
		PP.FilmShoulder = 0.24f;
		PP.bOverride_ColorSaturation = true;
		PP.ColorSaturation = FVector4(1.14f, 1.14f, 1.12f, 1.0f);
		PP.bOverride_ColorContrast = true;
		PP.ColorContrast = FVector4(1.03f, 1.03f, 1.03f, 1.0f);
		PP.bOverride_ColorGain = true;
		PP.ColorGain = FVector4(1.04f, 1.01f, 0.95f, 1.0f);
		PP.bOverride_BloomIntensity = true;
		PP.BloomIntensity = 0.26f;
		PP.bOverride_VignetteIntensity = true;
		PP.VignetteIntensity = 0.16f;
	}

	ASkyLight* Sky = World->SpawnActor<ASkyLight>();
	Sky->GetLightComponent()->SetMobility(EComponentMobility::Movable);
	SkyLightRef = Sky;
	Sky->GetLightComponent()->SetIntensity(1.48f);
	Sky->GetLightComponent()->bLowerHemisphereIsBlack = false;
	Sky->GetLightComponent()->LowerHemisphereColor = FLinearColor(0.48f, 0.43f, 0.34f);
	Sky->GetLightComponent()->bRealTimeCapture = false;
	Sky->GetLightComponent()->MarkRenderStateDirty();
	Sky->GetLightComponent()->RecaptureSky();
}

void ASTBGameMode::BuildTown()
{
	UWorld* World = GetWorld();
	const FLinearColor Grass(0.06f, 0.21f, 0.04f);
	const FLinearColor Road(0.038f, 0.040f, 0.046f);
	const FLinearColor Sidewalk(0.44f, 0.42f, 0.39f);
	const FLinearColor StripeCol(0.90f, 0.90f, 0.86f);
	const FLinearColor CurbCol(0.58f, 0.56f, 0.52f);

	// Riesige 320 x 320 m Karte (32.000 x 32.000 cm) + weitläufiges Alpen-Umland mit echter gemalter Tavern-Legends-Alpenwiese!
	const float Side = 32000.f;
	const float Mid = Side * 0.5f;
	const TCHAR* MatGras     = TEXT("/Game/Umgebung/M_STBGras.M_STBGras");
	const TCHAR* MatAsphalt  = TEXT("/Game/Umgebung/M_STBAsphalt.M_STBAsphalt");
	const TCHAR* MatPflaster = TEXT("/Game/Umgebung/M_STBPflaster.M_STBPflaster");
	const TCHAR* MatWasser   = TEXT("/Game/Umgebung/M_STBWasser.M_STBWasser");
	GroundActor = STBShapes::Box(World, FVector(Mid, Mid, -55.f), FVector(220000.f, 220000.f, 100.f), Grass);
	STBShapes::ApplyMaterial(GroundActor.Get(), MatGras);

	// 6 saubere Asphaltstraßen mit realistischer Asphalt-Struktur (Außenring + Mittelkreuz: Kirchstraße X=16000 & Seestraße Y=16000)
	STBShapes::ApplyMaterial(STBShapes::Box(World, FVector(Mid, 0.f, -3.f), FVector(Side + 900.f, 900.f, 2.f), Road, false), MatAsphalt);
	STBShapes::ApplyMaterial(STBShapes::Box(World, FVector(Mid, Side, -3.f), FVector(Side + 900.f, 900.f, 2.f), Road, false), MatAsphalt);
	STBShapes::ApplyMaterial(STBShapes::Box(World, FVector(0.f, Mid, -2.f), FVector(900.f, Side + 900.f, 2.f), Road, false), MatAsphalt);
	STBShapes::ApplyMaterial(STBShapes::Box(World, FVector(Side, Mid, -2.f), FVector(900.f, Side + 900.f, 2.f), Road, false), MatAsphalt);
	STBShapes::ApplyMaterial(STBShapes::Box(World, FVector(Mid, Mid, -3.f), FVector(820.f, Side + 820.f, 2.f), Road, false), MatAsphalt);
	STBShapes::ApplyMaterial(STBShapes::Box(World, FVector(Mid, Mid, -2.f), FVector(Side + 820.f, 820.f, 2.f), Road, false), MatAsphalt);

	// Gehsteige entlang der Hauptstraße (mit echtem Kopfsteinpflaster & Randstein!)
	auto LaySidewalk = [&](float X0, float X1, float SY)
	{
		const float CX = (X0 + X1) * 0.5f;
		const float Len = X1 - X0;
		const float CurbY = SY > 0.f ? (SY - 84.f) : (SY + 84.f);
		STBShapes::ApplyMaterial(STBShapes::Box(World, FVector(CX, SY, -1.6f), FVector(Len, 180.f, 3.2f), Sidewalk, false), MatPflaster);
		STBShapes::Box(World, FVector(CX, CurbY, -1.2f), FVector(Len, 16.f, 3.8f), CurbCol, false);
	};
	// Süd-Gehsteig (-540), sauber unterbrochen am großen Verkaufsplatz von Autohaus Mario (22050..24350)
	LaySidewalk(450.f, 15590.f, -540.f);
	LaySidewalk(16410.f, 22050.f, -540.f);
	LaySidewalk(24350.f, 31550.f, -540.f);
	// Nord-Gehsteig (+540), sauber unterbrochen an Feuerwehr (13280..14320), Tankstelle Jessi (18760..20440) & Werkstatt (22490..23910)
	LaySidewalk(450.f, 13280.f, 540.f);
	LaySidewalk(14320.f, 15590.f, 540.f);
	LaySidewalk(16410.f, 18760.f, 540.f);
	LaySidewalk(20440.f, 22490.f, 540.f);
	LaySidewalk(23910.f, 31550.f, 540.f);
	// Gehsteige an allen übrigen Straßen (flach, Plätze und Einfahrten liegen darüber; Kreuzungen bleiben frei)
	{
		const float Cross[3] = { 0.f, Mid, Side };
		auto Walk = [&](bool bAlongY, float Line, float Offset)
		{
			for (int32 k = 0; k < 2; ++k)
			{
				const float A = Cross[k] + 650.f;
				const float B = Cross[k + 1] - 650.f;
				const FVector At = bAlongY ? FVector(Line + Offset, (A + B) * 0.5f, -1.9f) : FVector((A + B) * 0.5f, Line + Offset, -1.9f);
				const FVector Size = bAlongY ? FVector(180.f, B - A, 3.2f) : FVector(B - A, 180.f, 3.2f);
				STBShapes::ApplyMaterial(STBShapes::Box(World, At, Size, Sidewalk, false), MatPflaster);
				const FVector CurbAt = At + (bAlongY ? FVector(Offset > 0.f ? -84.f : 84.f, 0.f, 0.5f) : FVector(0.f, Offset > 0.f ? -84.f : 84.f, 0.5f));
				STBShapes::Box(World, CurbAt, bAlongY ? FVector(16.f, B - A, 3.4f) : FVector(B - A, 16.f, 3.4f), CurbCol, false);
			}
		};
		for (const float Off : { -540.f, 540.f })
		{
			Walk(true, 0.f, Off);
			Walk(true, Side, Off);
			Walk(false, Side, Off);
		}
		for (const float Off : { -500.f, 500.f })
		{
			Walk(true, Mid, Off);
			Walk(false, Mid, Off);
		}
	}
	// Weiße Leitlinien (Kreuzungen bei 0, 16000, 32000 frei lassen)
	for (float M = 900.f; M <= Side - 900.f; M += 820.f)
	{
		if (FMath::Abs(M - Mid) < 720.f)
		{
			continue;
		}
		STBShapes::Box(World, FVector(M, 0.f, -1.f), FVector(340.f, 18.f, 2.f), StripeCol, false);
		STBShapes::Box(World, FVector(M, Side, -1.f), FVector(340.f, 18.f, 2.f), StripeCol, false);
		STBShapes::Box(World, FVector(M, Mid, -1.f), FVector(320.f, 16.f, 2.f), StripeCol, false);
		STBShapes::Box(World, FVector(0.f, M, -1.f), FVector(18.f, 340.f, 2.f), StripeCol, false);
		STBShapes::Box(World, FVector(Side, M, -1.f), FVector(18.f, 340.f, 2.f), StripeCol, false);
		STBShapes::Box(World, FVector(Mid, M, -1.f), FVector(16.f, 320.f, 2.f), StripeCol, false);
	}
	// Zwei Zebrastreifen direkt am Dorfplatz (Südwest-Durchgang X=5900 & Haupt-Zugang X=8850 wie im Foto!)
	for (const float ZX : { 5900.f, 8850.f })
	{
		for (int32 z = -3; z <= 3; ++z)
		{
			STBShapes::Box(World, FVector(ZX, z * 110.f, -0.5f), FVector(290.f, 52.f, 2.f), StripeCol, false);
		}
	}

	auto AddSolid = [&](const FVector& C, float MinDx, float MinDy, float MaxDx, float MaxDy)
	{
		Solids.Add(FSTBRect{
			static_cast<float>(C.X) + MinDx, static_cast<float>(C.Y) + MinDy,
			static_cast<float>(C.X) + MaxDx, static_cast<float>(C.Y) + MaxDy
		});
	};

	auto SpawnTownSign = [World](const FVector& Pos, float Yaw, const TCHAR* Text, float Size, const FColor& Col)
	{
		if (ATextRenderActor* Lbl = World->SpawnActor<ATextRenderActor>(Pos, FRotator(0.f, Yaw, 0.f)))
		{
			UTextRenderComponent* Comp = Lbl->GetTextRender();
			Comp->SetText(FText::FromString(Text));
			Comp->SetWorldSize(Size);
			Comp->SetHorizontalAlignment(EHTA_Center);
			Comp->SetTextRenderColor(Col);
		}
	};

	// Echte 3D-Bäume im handgemalten Tavern-Legends-Look (echte Baumrinde M_STBBark + gemaltes Blätterdach M_STBLaub + Stamm-Kollision!)
	int32 TreeVariantIdx = 0;
	const TCHAR* MatBark   = TEXT("/Game/Umgebung/M_STBBark.M_STBBark");
	const TCHAR* MatLeaves = TEXT("/Game/Umgebung/M_STBLaub.M_STBLaub");
	auto SpawnTree = [&](const FVector& Base, float Scale, int32 ColorKind)
	{
		const float TrunkR = FMath::Clamp(46.f * Scale, 38.f, 72.f);
		AddSolid(Base, -TrunkR, -TrunkR, TrunkR, TrunkR);
		const int32 VarIdx = TreeVariantIdx++;
		const FLinearColor Bark(0.24f, 0.14f, 0.06f);
		// Natürliche, warme Tavern-Legends-Waldfarben mit gemalter Blatt-Textur (NIEMALS glatte Plastik-Kugeln!)
		const FLinearColor Leaves[4] = {
			FLinearColor(0.08f, 0.30f, 0.10f), // Tiefes Alpin-Tannengrün
			FLinearColor(0.18f, 0.44f, 0.11f), // Sattes Tavern-Legends-Laubgrün
			FLinearColor(0.62f, 0.34f, 0.08f), // Warmes Kupfer-Herbstlaub
			FLinearColor(0.46f, 0.18f, 0.07f)  // Edles Herbst-Weinrot
		};
		const FLinearColor Col = Leaves[FMath::Clamp(ColorKind, 0, 3)];
		// Natürlicher Stamm: Wurzelanlauf, Verjüngung und Äste, die in die Krone greifen (statt Klotz-Modell)
		{
			FRandomStream Zufall(300 + VarIdx);
			FSTBShape Holz;
			Holz.Lathe(FVector::ZeroVector, { {0, 0}, {30, 0}, {20, 16}, {16, 60}, {13, 170}, {8, 300}, {0, 330} }, 12, FVector(Scale));
			const float Dreh = Zufall.FRandRange(0.f, 360.f);
			for (int32 i = 0; i < 5; ++i)
			{
				const FVector Richtung = FRotator(0.f, Dreh + i * 72.f + Zufall.FRandRange(-20.f, 20.f), 0.f).Vector();
				const float H = 150.f + i * 24.f;
				Holz.Tube({ FVector(0, 0, H) * Scale, (Richtung * 34.f + FVector(0, 0, H + 38.f)) * Scale, (Richtung * 68.f + FVector(0, 0, H + 100.f)) * Scale }, 5.f * Scale, 6);
			}
			Holz.Spawn(World, Base, LoadObject<UMaterialInterface>(nullptr, MatBark));
		}
		const bool bFichte = ColorKind == 0 || (ColorKind == 1 && VarIdx % 3 == 0);
		if (AddLeafCrown(Base, Scale, ColorKind, bFichte))
		{
			return;
		}
		if (ColorKind == 0 || (VarIdx % 3 == 0))
		{
			// 4-stufige handgemalte Alpin-Fichte mit rauer Blatt-Struktur
			STBShapes::ApplyMaterialColor(STBShapes::Cone(World, Base + FVector(0.f, 0.f, 195.f * Scale), FVector(215.f * Scale, 215.f * Scale, 178.f * Scale), Col * 0.88f, false), MatLeaves, Col * 0.88f);
			STBShapes::ApplyMaterialColor(STBShapes::Cone(World, Base + FVector(0.f, 0.f, 290.f * Scale), FVector(176.f * Scale, 176.f * Scale, 165.f * Scale), Col, false), MatLeaves, Col);
			STBShapes::ApplyMaterialColor(STBShapes::Cone(World, Base + FVector(0.f, 0.f, 380.f * Scale), FVector(134.f * Scale, 134.f * Scale, 150.f * Scale), Col * 1.10f, false), MatLeaves, Col * 1.10f);
			STBShapes::ApplyMaterialColor(STBShapes::Cone(World, Base + FVector(0.f, 0.f, 460.f * Scale), FVector( 88.f * Scale,  88.f * Scale, 130.f * Scale), Col * 1.20f, false), MatLeaves, Col * 1.20f);
		}
		else
		{
			// Organisch geschichtete Tavern-Legends-Laubkrone mit handgemalter Blätter-Textur!
			STBShapes::ApplyMaterialColor(STBShapes::Sphere(World, Base + FVector(  0.f,   0.f, 278.f * Scale), FVector(190.f * Scale, 185.f * Scale, 148.f * Scale), Col, false), MatLeaves, Col);
			STBShapes::ApplyMaterialColor(STBShapes::Sphere(World, Base + FVector( 68.f * Scale,  42.f * Scale, 256.f * Scale), FVector(138.f * Scale, 126.f * Scale, 114.f * Scale), Col * 1.15f, false), MatLeaves, Col * 1.15f);
			STBShapes::ApplyMaterialColor(STBShapes::Sphere(World, Base + FVector(-62.f * Scale,  38.f * Scale, 262.f * Scale), FVector(134.f * Scale, 130.f * Scale, 112.f * Scale), Col * 0.90f, false), MatLeaves, Col * 0.90f);
			STBShapes::ApplyMaterialColor(STBShapes::Sphere(World, Base + FVector( 26.f * Scale, -60.f * Scale, 268.f * Scale), FVector(132.f * Scale, 124.f * Scale, 114.f * Scale), Col * 1.08f, false), MatLeaves, Col * 1.08f);
			STBShapes::ApplyMaterialColor(STBShapes::Sphere(World, Base + FVector(-46.f * Scale, -44.f * Scale, 298.f * Scale), FVector(122.f * Scale, 120.f * Scale, 108.f * Scale), Col * 0.96f, false), MatLeaves, Col * 0.96f);
			STBShapes::ApplyMaterialColor(STBShapes::Sphere(World, Base + FVector( 10.f * Scale,  10.f * Scale, 344.f * Scale), FVector(118.f * Scale, 112.f * Scale, 100.f * Scale), Col * 1.22f, false), MatLeaves, Col * 1.22f);
		}
	};

	auto SpawnBench = [&](const FVector& Base, float Yaw)
	{
		const bool bSwap = FMath::Abs(FMath::Sin(FMath::DegreesToRadians(Yaw))) > 0.5f;
		AddSolid(Base, -(bSwap ? 45.f : 95.f), -(bSwap ? 95.f : 45.f), bSwap ? 45.f : 95.f, bSwap ? 95.f : 45.f);
		if (SpawnPropMesh(TEXT("Sitzbank"), Base, Yaw, 95.f, 0))
		{
			return;
		}
		// Parkbank aus gerundeten Latten mit geschwungenen Gusseisen-Füßen, Sitzhöhe 46
		const FRotator Rot(0.f, Yaw, 0.f);
		auto P = [&](float X, float Y, float Z) { return Base + Rot.RotateVector(FVector(X, Y, Z)); };
		FSTBShape Wood, Iron;
		for (int32 i = 0; i < 4; ++i)
		{
			Wood.RoundBox(P(0.f, -17.f + i * 11.8f, 44.f), FVector(172.f, 10.5f, 4.f), 1.8f, Rot);
		}
		for (int32 i = 0; i < 3; ++i)
		{
			Wood.RoundBox(P(0.f, -24.f - i * 2.6f, 58.f + i * 13.f), FVector(172.f, 3.6f, 10.5f), 1.6f, Rot);
		}
		for (const float X : { -74.f, 0.f, 74.f })
		{
			Iron.Tube({ P(X, -30.f, 0.f), P(X, -22.f, 12.f), P(X, -18.f, 30.f), P(X, -20.f, 41.f), P(X, -26.f, 55.f), P(X, -31.f, 88.f) }, 2.6f);
			Iron.Tube({ P(X, 24.f, 0.f), P(X, 19.f, 12.f), P(X, 17.f, 28.f), P(X, 21.f, 41.f) }, 2.6f);
			Iron.Tube({ P(X, -20.f, 40.f), P(X, 0.f, 40.f), P(X, 24.f, 40.f) }, 2.2f);
		}
		for (const float X : { -80.f, 80.f }) // Armlehnen
		{
			Iron.Tube({ P(X, 20.f, 44.f), P(X, 24.f, 58.f), P(X, 18.f, 66.f), P(X, -2.f, 67.f), P(X, -27.f, 66.f) }, 2.2f);
			Wood.RoundBox(P(X, 0.f, 69.f), FVector(6.f, 44.f, 3.4f), 1.4f, Rot);
		}
		Wood.Spawn(World, FVector::ZeroVector, FarbMat(TEXT("Maserung"), FLinearColor(0.30f, 0.15f, 0.05f), 0.55f, 0.f));
		Iron.Spawn(World, FVector::ZeroVector, FarbMat(TEXT("Putz"), FLinearColor(0.02f, 0.025f, 0.03f), 0.35f, 0.f));
	};

	auto SpawnParasol = [&](const FVector& Base, const FLinearColor& CanopyCol, bool bWithTable)
	{
		if (SpawnPropMesh(TEXT("Sonnenschirm"), Base, 0.f, 255.f, 0))
		{
			return;
		}
		const FLinearColor WoodCol(0.36f, 0.20f, 0.07f);
		const FLinearColor MetalCol(0.72f, 0.72f, 0.70f);
		STBShapes::Cylinder(World, Base + FVector(0.f, 0.f, 115.f), FVector(10.f, 10.f, 230.f), MetalCol, false);
		STBShapes::Cone(World, Base + FVector(0.f, 0.f, 235.f), FVector(225.f, 225.f, 54.f), CanopyCol, false);
		if (bWithTable)
		{
			STBShapes::Cylinder(World, Base + FVector(0.f, 0.f, 38.f), FVector(18.f, 18.f, 76.f), WoodCol, false);
			STBShapes::Cylinder(World, Base + FVector(0.f, 0.f, 78.f), FVector(118.f, 118.f, 10.f), WoodCol, false);
		}
	};

	// 3D-Österreichische Dorfhäuser mit echtem schrägem Satteldach, Fensterläden, Holzbalkon & Kamin
	FRandomStream Random(1961);
	const FLinearColor Walls[] = {
		FLinearColor(0.88f, 0.83f, 0.70f), // Warmes Creme
		FLinearColor(0.84f, 0.66f, 0.36f), // Schönbrunner Ocker
		FLinearColor(0.76f, 0.45f, 0.31f), // Sanftes Terrakotta
		FLinearColor(0.72f, 0.77f, 0.68f), // Salbeigrün
		FLinearColor(0.90f, 0.88f, 0.84f)  // Alpin-Weiß
	};
	const FLinearColor Roofs[] = {
		FLinearColor(0.46f, 0.14f, 0.06f), // Ziegelrot
		FLinearColor(0.28f, 0.13f, 0.06f), // Alpinbraun
		FLinearColor(0.18f, 0.19f, 0.23f)  // Schiefergrau
	};
	const FLinearColor PlinthCol(0.35f, 0.34f, 0.32f);
	const FLinearColor WindowCol(0.08f, 0.17f, 0.28f);
	const FLinearColor ShutterCol(0.09f, 0.25f, 0.11f);
	const FLinearColor TrimCol(0.93f, 0.91f, 0.87f);
	const FLinearColor TimberCol(0.34f, 0.18f, 0.06f);
	const FLinearColor FlowerRed(0.82f, 0.10f, 0.12f);

	int32 HouseVariantIdx = 0;
	auto BuildAlpineHouse = [&](float CX, float CY, float Depth, float Width, float H, float FaceYaw,
		const FLinearColor& WallC, const FLinearColor& RoofC, bool bBalcony, bool bAddSolid = true, const TCHAR* MeshKey = TEXT("Wohnhaus"))
	{
		const FVector Base(CX, CY, 0.f);
		const int32 VarIdx = HouseVariantIdx++;
		AActor* HouseActor = nullptr;
		if (MeshKey && SpawnTownMesh(MeshKey, Base, FaceYaw, Depth, Width, H + 260.f, VarIdx, bAddSolid, &HouseActor))
		{
			if (HouseActor && VarIdx % 4 == 1 && ChimneyTops.Num() < 24)
			{
				const FBox Roof = HouseActor->GetComponentsBoundingBox(true);
				ChimneyTops.Add(FVector(CX + Roof.GetExtent().X * 0.25f, CY, Roof.Max.Z - 40.f));
			}
			if (bAddSolid)
			{
				const bool bSwap = FMath::Abs(FMath::Sin(FMath::DegreesToRadians(FaceYaw))) > 0.5f;
				const float HalfX = (bSwap ? Width : Depth) * 0.5f + 35.f;
				const float HalfY = (bSwap ? Depth : Width) * 0.5f + 35.f;
				AddSolid(Base, -HalfX, -HalfY, HalfX, HalfY);
			}
			return;
		}
		const FRotator Rot(0.f, FaceYaw, 0.f);
		auto Put = [&](const FVector& Off, const FVector& Sz, const FLinearColor& C, bool bSol = false, const FRotator& LocalRot = FRotator::ZeroRotator)
		{
			const FQuat WorldQ = Rot.Quaternion() * LocalRot.Quaternion();
			STBShapes::BoxRot(World, Base + Rot.RotateVector(Off), Sz, WorldQ.Rotator(), C, bSol);
		};

		Put(FVector(0.f, 0.f, 34.f), FVector(Depth + 20.f, Width + 20.f, 68.f), PlinthCol);
		Put(FVector(0.f, 0.f, H * 0.5f), FVector(Depth, Width, H), WallC, bAddSolid);

		const float RoofAngle = 31.f;
		const float Rad = FMath::DegreesToRadians(RoofAngle);
		const float HalfSpanX = Depth * 0.5f + 78.f;
		const float SlopeLen = HalfSpanX / FMath::Cos(Rad);
		const float Rise = (Depth * 0.5f) * FMath::Tan(Rad);
		const float CenterZ = H + (Rise * 0.5f) - 8.f;
		Put(FVector(HalfSpanX * 0.5f, 0.f, CenterZ), FVector(SlopeLen, Width + 170.f, 28.f), RoofC, false, FRotator(-RoofAngle, 0.f, 0.f));
		Put(FVector(-HalfSpanX * 0.5f, 0.f, CenterZ), FVector(SlopeLen, Width + 170.f, 28.f), RoofC, false, FRotator(RoofAngle, 0.f, 0.f));
		Put(FVector(0.f, 0.f, H + Rise + 8.f), FVector(34.f, Width + 182.f, 30.f), RoofC * 0.85f);
		for (int32 g = 0; g < 3; ++g)
		{
			const float T = (g + 0.5f) / 3.f;
			Put(FVector(0.f, 0.f, H + Rise * T), FVector(Depth * (1.f - T) * 0.94f, Width - 8.f, Rise / 2.6f), WallC);
		}
		Put(FVector(-Depth * 0.18f, Width * 0.28f, H + Rise * 0.72f + 75.f), FVector(62.f, 62.f, 155.f), PlinthCol);
		Put(FVector(-Depth * 0.18f, Width * 0.28f, H + Rise * 0.72f + 158.f), FVector(78.f, 78.f, 18.f), RoofC);

		const float WinZ = FMath::Clamp(H - 130.f, 260.f, 430.f);
		const int32 WinCount = Width >= 800.f ? 3 : 2;
		const float WinStep = Width / static_cast<float>(WinCount + 1);
		for (int32 w = 0; w < WinCount; ++w)
		{
			const float WY = -Width * 0.5f + WinStep * (w + 1);
			const float FX = Depth * 0.5f + 4.f;
			Put(FVector(FX, WY, WinZ), FVector(10.f, 114.f, 122.f), TrimCol);
			Put(FVector(FX + 4.f, WY, WinZ), FVector(8.f, 92.f, 100.f), WindowCol);
			Put(FVector(FX + 2.f, WY - 72.f, WinZ), FVector(8.f, 34.f, 114.f), ShutterCol);
			Put(FVector(FX + 2.f, WY + 72.f, WinZ), FVector(8.f, 34.f, 114.f), ShutterCol);
			Put(FVector(FX + 14.f, WY, WinZ - 66.f), FVector(22.f, 108.f, 20.f), TimberCol);
			Put(FVector(FX + 15.f, WY, WinZ - 50.f), FVector(24.f, 96.f, 18.f), FlowerRed);
		}
		if (bBalcony && H >= 460.f)
		{
			const float BZ = WinZ - 95.f;
			const float BW = Width * 0.58f;
			Put(FVector(Depth * 0.5f + 56.f, 0.f, BZ), FVector(115.f, BW, 16.f), TimberCol);
			Put(FVector(Depth * 0.5f + 108.f, 0.f, BZ + 42.f), FVector(12.f, BW, 74.f), TimberCol);
			Put(FVector(Depth * 0.5f + 114.f, 0.f, BZ + 82.f), FVector(24.f, BW * 0.85f, 22.f), FlowerRed);
		}

		if (bAddSolid)
		{
			const bool bSwap = FMath::Abs(FMath::Sin(FMath::DegreesToRadians(FaceYaw))) > 0.5f;
			const float HalfX = (bSwap ? Width : Depth) * 0.5f + 35.f;
			const float HalfY = (bSwap ? Depth : Width) * 0.5f + 35.f;
			AddSolid(Base, -HalfX, -HalfY, HalfX, HalfY);
		}
	};

	// ------------------------------------------------------------------ 1. GROSSER GEPFLASTERTER DORFPLATZ (1:1 NACH DEM FOTO — PLATZ FÜR STADTFESTE!)
	const FLinearColor PlazaBase(0.56f, 0.54f, 0.49f);
	const FLinearColor PlazaLight(0.66f, 0.64f, 0.58f);
	const FLinearColor PlazaBand(0.45f, 0.43f, 0.39f);
	const FLinearColor ChurchWhite(0.94f, 0.92f, 0.87f);
	const FLinearColor OnionGreen(0.07f, 0.19f, 0.13f);
	const FLinearColor GoldMetal(0.96f, 0.76f, 0.12f);
	const FLinearColor WaterBlue(0.07f, 0.48f, 0.76f);
	const FLinearColor WaterBright(0.30f, 0.82f, 0.95f);
	const FLinearColor HedgeGreen(0.07f, 0.28f, 0.07f);
	const FLinearColor StoneWallCol(0.66f, 0.63f, 0.57f);

	// Riesiges echtes Kopfsteinpflaster (76 x 68 m!) mit Tavern-Legends-Pflaster-Textur!
	const FVector PlazaCenter(8600.f, 4950.f, 0.f);
	STBShapes::ApplyMaterial(STBShapes::Box(World, FVector(8600.f, 4950.f, -2.5f), FVector(7800.f, 6900.f, 5.f), PlazaBase, false), MatPflaster);
	// Südwest-Durchgang (endet millimetergenau an der Hauptstraße Y=450 — ragt nie in die Straße!)
	STBShapes::ApplyMaterial(STBShapes::Box(World, FVector(5900.f, 1080.f, -2.5f), FVector(1550.f, 1260.f, 5.f), PlazaBase, false), MatPflaster);
	// Süd-Durchgang (endet millimetergenau an der Hauptstraße Y=450 — ragt nie in die Straße!)
	STBShapes::ApplyMaterial(STBShapes::Box(World, FVector(8900.f, 1080.f, -2.5f), FVector(1750.f, 1260.f, 5.f), PlazaBase, false), MatPflaster);

	// Gepflasterte Linien & konzentrische Kreise um den großen Dorfbrunnen (genau wie am Foto!)
	for (float PX = 5400.f; PX <= 11800.f; PX += 1060.f)
	{
		STBShapes::Box(World, FVector(PX, 4950.f, -1.5f), FVector(85.f, 6500.f, 4.f), PlazaBand, false);
	}
	for (float PY = 2100.f; PY <= 7800.f; PY += 950.f)
	{
		STBShapes::Box(World, FVector(8600.f, PY, -1.5f), FVector(7400.f, 85.f, 4.f), PlazaBand, false);
	}
	STBShapes::Cylinder(World, PlazaCenter + FVector(0.f, 0.f, -0.8f), FVector(2100.f, 2100.f, 4.f), PlazaLight, false);
	STBShapes::Cylinder(World, PlazaCenter + FVector(0.f, 0.f, -0.2f), FVector(1650.f, 1650.f, 4.f), PlazaBase, false);
	STBShapes::Cylinder(World, PlazaCenter + FVector(0.f, 0.f, 0.4f), FVector(1220.f, 1220.f, 4.f), PlazaLight, false);

	// Großer 3-stufiger Barock-Dorfbrunnen in der Mitte (zuerst 3D-Modell /Game/Gebaeude/Brunnen, sonst prozedural!)
	if (!SpawnTownMesh(TEXT("Brunnen"), PlazaCenter, 0.f, 920.f, 920.f, 540.f, 0, true))
	{
		STBShapes::Cylinder(World, PlazaCenter + FVector(0.f, 0.f, 14.f), FVector(920.f, 920.f, 28.f), CurbCol, false);
		STBShapes::Cylinder(World, PlazaCenter + FVector(0.f, 0.f, 38.f), FVector(780.f, 780.f, 28.f), PlazaLight, false);
		STBShapes::Cylinder(World, PlazaCenter + FVector(0.f, 0.f, 78.f), FVector(620.f, 620.f, 76.f), PlinthCol, false);
		STBShapes::Cylinder(World, PlazaCenter + FVector(0.f, 0.f, 96.f), FVector(540.f, 540.f, 46.f), WaterBlue, false);
		STBShapes::Cylinder(World, PlazaCenter + FVector(0.f, 0.f, 190.f), FVector(105.f, 105.f, 210.f), CurbCol, false);
		STBShapes::Cylinder(World, PlazaCenter + FVector(0.f, 0.f, 265.f), FVector(280.f, 280.f, 32.f), PlazaLight, false);
		STBShapes::Cylinder(World, PlazaCenter + FVector(0.f, 0.f, 278.f), FVector(235.f, 235.f, 16.f), WaterBright, false);
		STBShapes::Cylinder(World, PlazaCenter + FVector(0.f, 0.f, 345.f), FVector(68.f, 68.f, 130.f), CurbCol, false);
		STBShapes::Cylinder(World, PlazaCenter + FVector(0.f, 0.f, 398.f), FVector(175.f, 175.f, 26.f), PlazaLight, false);
		STBShapes::Cylinder(World, PlazaCenter + FVector(0.f, 0.f, 458.f), FVector(34.f, 34.f, 115.f), WaterBright, false);
		STBShapes::Sphere(World, PlazaCenter + FVector(0.f, 0.f, 515.f), FVector(78.f, 78.f, 56.f), FLinearColor(0.76f, 0.95f, 1.0f), false);
	}
	AddSolid(PlazaCenter, -460.f, -460.f, 460.f, 460.f);

	// Maße aus dem 3D-Modell: Wasserspiegel 87, Beckenrand ab Radius 270, Schalen bei Höhe 258 und 400.
	// Alle Strahlen starten und landen innerhalb des Beckens.
	for (int32 i = 0; i < 12; ++i)
	{
		const FVector Out = FRotator(0.f, i * 30.f + 15.f, 0.f).Vector();
		AddJet(PlazaCenter + Out * 250.f + FVector(0.f, 0.f, 90.f), PlazaCenter + Out * 200.f + FVector(0.f, 0.f, 86.f), 95.f);
		const FVector Drip = FRotator(0.f, i * 30.f, 0.f).Vector(); // Überlauf der großen Schale
		AddJet(PlazaCenter + Drip * 180.f + FVector(0.f, 0.f, 254.f), PlazaCenter + Drip * 222.f + FVector(0.f, 0.f, 86.f), 6.f);
	}
	for (int32 i = 0; i < 8; ++i)
	{
		const FVector Out = FRotator(0.f, i * 45.f, 0.f).Vector();
		AddJet(PlazaCenter + Out * 102.f + FVector(0.f, 0.f, 396.f), PlazaCenter + Out * 142.f + FVector(0.f, 0.f, 256.f), 5.f);
		AddJet(PlazaCenter + FVector(0.f, 0.f, 535.f), PlazaCenter + Out * 68.f + FVector(0.f, 0.f, 402.f), 45.f);
	}
	// 4 Holzbänke rund um den großen Brunnen (alle 4 schauen EXAKT NACH INNEN zum Brunnen!) + 3 echte Dorfbewohner sitzen sauber AUF der Sitzfläche (Rückenlehne immer HINTER dem Rücken!)
	SpawnBench(PlazaCenter + FVector(-820.f, 0.f, 0.f), -90.f); // Rückenlehne links (-X), Sitz schaut nach Osten (+X) zum Brunnen!
	SpawnBench(PlazaCenter + FVector( 820.f, 0.f, 0.f),  90.f); // Rückenlehne rechts (+X), Sitz schaut nach Westen (-X) zum Brunnen!
	SpawnBench(PlazaCenter + FVector(0.f, -820.f, 0.f),   0.f); // Rückenlehne südlich (-Y), Sitz schaut nach Norden (+Y) zum Brunnen!
	SpawnBench(PlazaCenter + FVector(0.f,  820.f, 0.f), 180.f); // Rückenlehne nördlich (+Y), Sitz schaut nach Süden (-Y) zum Brunnen!
	SitDown(SpawnExtraCharacter(TEXT("fahrgast"), PlazaCenter + FVector(-798.f, 0.f, 18.f),   0.f, 172.f, TEXT("Sit")), PlazaCenter + FVector(-820.f, 0.f, 46.f));
	SitDown(SpawnExtraCharacter(TEXT("charakterer"), PlazaCenter + FVector( 798.f, 0.f, 18.f), 180.f, 175.f, TEXT("Sit")), PlazaCenter + FVector( 820.f, 0.f, 46.f));
	SitDown(SpawnExtraCharacter(TEXT("charaktersie"), PlazaCenter + FVector(   0.f, -798.f, 18.f), 90.f, 168.f, TEXT("Sit")), PlazaCenter + FVector(0.f, -820.f, 46.f));

	// 2 gemütliche Wirtshaus-Biertische in echter Tischhöhe (76 cm, Bankhöhe 46 cm — genau passend für Personen & zum Hinsetzen mit E!)
	Maibaum = SpawnPropActor(TEXT("Maibaum"), FVector(7550.f, 6650.f, 0.f), 0.f, 1450.f, 0);
	STBShapes::Cylinder(World, FVector(7550.f, 6650.f, 20.f), FVector(70.f, 70.f, 40.f), FLinearColor(0.24f, 0.13f, 0.04f), false);
	AddSolid(FVector(7550.f, 6650.f, 0.f), -65.f, -65.f, 65.f, 65.f);
	SpawnPropMesh(TEXT("Biertisch"), FVector(6180.f, 2940.f, 0.f), 0.f, 64.f, 0); // niedriger, damit Sitzende die Fuesse am Boden haben
	AddSolid(FVector(6180.f, 2940.f, 0.f), -105.f, -75.f, 105.f, 75.f);
	SpawnPropMesh(TEXT("Biertisch"), FVector(6180.f, 3560.f, 0.f), 0.f, 64.f, 0); // niedriger, damit Sitzende die Fuesse am Boden haben
	AddSolid(FVector(6180.f, 3560.f, 0.f), -105.f, -75.f, 105.f, 75.f);
	// Zwei gemütliche Stammgäste sitzen ordentlich auf den Bierbänken am Wirtshaus!
	SitDown(SpawnExtraCharacter(TEXT("charakterer"),  FVector(6160.f, 2882.f, 5.f),  90.f, 174.f, TEXT("Sit")), FVector(6160.f, 2893.f, 38.f));
	SitDown(SpawnExtraCharacter(TEXT("charaktersie"), FVector(6160.f, 3618.f, 5.f), -90.f, 168.f, TEXT("Sit")), FVector(6160.f, 3607.f, 38.f));

	// Winter-Highlights am Dorfplatz (ein einziger großer Christbaum + 2 Schneemänner — nur im Winter / bei Schneefall mit F6!)
	if (AActor* XmasTree = SpawnPropActor(TEXT("Weihnachtsbaum"), FVector(8600.f, 6450.f, 0.f), -90.f, 980.f, 0))
	{
		WinterProps.Add(XmasTree);
	}
	for (const FVector& SnowPos : { FVector(7820.f, 4250.f, 0.f), FVector(9380.f, 4250.f, 0.f) })
	{
		if (AActor* SnowMan = SpawnPropActor(TEXT("Schneemann"), SnowPos, -90.f, 195.f, 0))
		{
			WinterProps.Add(SnowMan);
		}
	}
	RefreshWinterProps();

	// Niedrige Blumenbeete am Süd-Zugang (der kleine Brunnen vor der Haltestelle ist weg)
	for (const float BedX : { 8240.f, 9460.f })
	{
		FSTBShape Rim;
		for (int32 i = 0; i < 7; ++i)
		{
			Rim.RoundBox(FVector(BedX - 147.f + i * 49.f, 1036.f, 16.f), FVector(46.f, 20.f, 32.f), 9.f);
			Rim.RoundBox(FVector(BedX - 147.f + i * 49.f, 1124.f, 16.f), FVector(46.f, 20.f, 32.f), 9.f);
		}
		for (const float EndX : { -164.f, 164.f })
		{
			Rim.RoundBox(FVector(BedX + EndX, 1080.f, 16.f), FVector(20.f, 86.f, 32.f), 9.f);
		}
		Rim.Spawn(World, FVector::ZeroVector, FarbMat(TEXT("Stein"), FLinearColor(0.4f, 0.36f, 0.3f), 0.85f, 0.f));
		STBShapes::ApplyMaterialColor(STBShapes::Sphere(World, FVector(BedX - 90.f, 1080.f, 48.f), FVector(110.f, 88.f, 56.f), HedgeGreen, false), MatLeaves, FLinearColor(0.14f, 0.42f, 0.12f));
		STBShapes::ApplyMaterialColor(STBShapes::Sphere(World, FVector(BedX,        1080.f, 52.f), FVector(118.f, 92.f, 62.f), HedgeGreen, false), MatLeaves, FLinearColor(0.18f, 0.48f, 0.14f));
		STBShapes::ApplyMaterialColor(STBShapes::Sphere(World, FVector(BedX + 90.f, 1080.f, 48.f), FVector(110.f, 88.f, 56.f), HedgeGreen, false), MatLeaves, FLinearColor(0.14f, 0.42f, 0.12f));
		AddSolid(FVector(BedX, 1080.f, 0.f), -175.f, -52.f, 175.f, 52.f);
	}

	// Weiße Café-Sonnenschirme vor Wirtshaus & Bäckerei (links am Platz) + 2 orange Schirme bei der Polizei (rechts wie im Foto!)
	SpawnParasol(FVector(5850.f, 3850.f, 0.f), FLinearColor(0.95f, 0.93f, 0.86f), true);
	SpawnParasol(FVector(6200.f, 4150.f, 0.f), FLinearColor(0.95f, 0.93f, 0.86f), true);
	SpawnParasol(FVector(6450.f, 3800.f, 0.f), FLinearColor(0.95f, 0.93f, 0.86f), true);
	SpawnParasol(FVector(5960.f, 5060.f, 0.f), FLinearColor(0.94f, 0.90f, 0.78f), true);
	SpawnParasol(FVector(5960.f, 6240.f, 0.f), FLinearColor(0.94f, 0.90f, 0.78f), true);
	SpawnParasol(FVector(10250.f, 3450.f, 0.f), FLinearColor(0.86f, 0.36f, 0.06f), true);
	SpawnParasol(FVector(10620.f, 3550.f, 0.f), FLinearColor(0.86f, 0.36f, 0.06f), true);

	// ------------------------------------------------------------------ 2. POLIZEIPOSTEN BAD RADAU + DOPPELGARAGE + 3 STREIFENWAGEN (unten rechts am Foto!)
	const FVector PolBase(10850.f, 2100.f, 0.f);
	const FLinearColor PolWhite(0.88f, 0.89f, 0.90f);
	const FLinearColor PolBlue(0.05f, 0.22f, 0.56f);
	const FLinearColor PolRoof(0.24f, 0.26f, 0.30f);
	if (!SpawnTownMesh(TEXT("Polizei"), PolBase + FVector(-440.f, 0.f, 0.f), -90.f, 820.f, 1920.f, 740.f, 0, true))
	{
		// Zweistöckiges Hauptgebäude der Polizei (rechts) mit blauem Band, Schild & Schieferdach
		STBShapes::Box(World, PolBase + FVector(0.f, 0.f, 250.f), FVector(980.f, 760.f, 500.f), PolWhite);
		STBShapes::Box(World, PolBase + FVector(0.f, -384.f, 240.f), FVector(990.f, 12.f, 70.f), PolBlue, false);
		STBShapes::BoxRot(World, PolBase + FVector(0.f, -215.f, 590.f), FVector(1080.f, 520.f, 28.f), FRotator(0.f, 0.f, 29.f), PolRoof, false);
		STBShapes::BoxRot(World, PolBase + FVector(0.f,  215.f, 590.f), FVector(1080.f, 520.f, 28.f), FRotator(0.f, 0.f, -29.f), PolRoof, false);
		STBShapes::Box(World, PolBase + FVector(0.f, 0.f, 700.f), FVector(1090.f, 36.f, 30.f), PolRoof, false);
		for (const float WX : { -280.f, 0.f, 280.f })
		{
			STBShapes::Box(World, PolBase + FVector(WX, -386.f, 365.f), FVector(110.f, 10.f, 118.f), WindowCol, false);
			STBShapes::Box(World, PolBase + FVector(WX, -386.f, 118.f), FVector(110.f, 10.f, 120.f), WindowCol, false);
		}
		SpawnTownSign(PolBase + FVector(0.f, -396.f, 215.f), -90.f, TEXT("POLIZEI"), 64.f, FColor::White);
		// Angebaute weiße Doppelgarage links mit 2 dunklen Rolltoren & Satteldach (wie im Foto!)
		const FVector PolGar = PolBase + FVector(-940.f, -40.f, 0.f);
		STBShapes::Box(World, PolGar + FVector(0.f, 0.f, 165.f), FVector(900.f, 680.f, 330.f), PolWhite);
		STBShapes::BoxRot(World, PolGar + FVector(0.f, -195.f, 415.f), FVector(960.f, 470.f, 26.f), FRotator(0.f, 0.f, 26.f), PolRoof, false);
		STBShapes::BoxRot(World, PolGar + FVector(0.f,  195.f, 415.f), FVector(960.f, 470.f, 26.f), FRotator(0.f, 0.f, -26.f), PolRoof, false);
		STBShapes::Box(World, PolGar + FVector(-200.f, -346.f, 125.f), FVector(280.f, 14.f, 240.f), FLinearColor(0.08f, 0.14f, 0.22f), false);
		STBShapes::Box(World, PolGar + FVector( 200.f, -346.f, 125.f), FVector(280.f, 14.f, 240.f), FLinearColor(0.08f, 0.14f, 0.22f), false);
	}
	AddSolid(PolBase, -1420.f, -410.f, 520.f, 410.f);
	// Asphalt-Parkplatz & 3 geparkte silber-blaue Polizeiautos vor der Wache (exakt wie im Foto!)
	STBShapes::ApplyMaterial(STBShapes::Box(World, FVector(10700.f, 1180.f, -1.5f), FVector(1650.f, 920.f, 4.f), Road, false), MatAsphalt);
	for (const float CX : { 10180.f, 10680.f, 11180.f })
	{
		const FVector CarAt(CX, 1180.f, 0.f);
		TArray<TWeakObjectPtr<AActor>> ParkParts;
		TArray<FVector> ParkOffs;
		TArray<float> ParkYaws;
		if (SpawnVehicleMesh(TEXT("Polizei"), ParkParts, ParkOffs, ParkYaws, 320.f, 145.f, 148.f, 0) && ParkParts.Num() > 0 && ParkParts[0].IsValid())
		{
			AddVehicleInterior(ParkParts, ParkOffs, ParkYaws, 3);
			const FRotator ParkRot(0.f, -90.f, 0.f);
			for (int32 p = 0; p < ParkParts.Num(); ++p)
			{
				if (ParkParts[p].IsValid())
				{
					ParkParts[p]->SetActorLocationAndRotation(CarAt + ParkRot.RotateVector(ParkOffs[p]), FRotator(0.f, -90.f + ParkYaws[p], 0.f));
				}
			}
		}
		else
		{
			STBShapes::Box(World, CarAt + FVector(0.f, 0.f, 48.f), FVector(142.f, 300.f, 46.f), FLinearColor(0.84f, 0.86f, 0.89f), false);
			STBShapes::Box(World, CarAt + FVector(0.f, 0.f, 92.f), FVector(126.f, 165.f, 44.f), FLinearColor(0.84f, 0.86f, 0.89f), false);
			STBShapes::Box(World, CarAt + FVector(0.f, 0.f, 54.f), FVector(146.f, 260.f, 14.f), PolBlue, false);
			STBShapes::Box(World, CarAt + FVector(0.f, 0.f, 120.f), FVector(56.f, 22.f, 14.f), FLinearColor(0.06f, 0.35f, 0.98f), false);
		}
		AddSolid(CarAt, -85.f, -165.f, 85.f, 165.f);
	}

	// ------------------------------------------------------------------ 3. WEISSE BAROCK-DORFKIRCHE MIT KIRCHHOFMAUER, TREPPE & FRIEDHOF (oben am Foto!)
	const FVector ChurchBase(9400.f, 9850.f, 0.f);
	// Umfassende niedrige Kirchhof-Steinmauer mit breiter Steintreppe & echter Mauer-Kollision (Eingangstor X=8600..9350 bleibt offen!)
	{
		// Bruchsteinmauer: jeder Stein einzeln, gerundet, mit Deckplatten
		FSTBShape Light, Dark, Cap;
		FRandomStream Rnd(1809);
		auto Wall = [&](const FVector& From, const FVector& To)
		{
			const FVector Dir = (To - From).GetSafeNormal();
			const float Length = static_cast<float>(FVector::Dist(From, To));
			const FRotator Rot = Dir.Rotation();
			for (int32 Row = 0; Row < 4; ++Row)
			{
				for (float D = 0.f; D < Length - 5.f;)
				{
					const float W = FMath::Min(Rnd.FRandRange(38.f, 78.f), Length - D);
					FSTBShape& S = Rnd.FRand() < 0.6f ? Light : Dark;
					S.RoundBox(From + Dir * (D + W * 0.5f) + FVector(0.f, 0.f, 15.f + Row * 30.f), FVector(W - 2.f, Rnd.FRandRange(46.f, 56.f), 28.f), 8.f, Rot);
					D += W;
				}
			}
			for (float D = 0.f; D < Length - 5.f;)
			{
				const float W = FMath::Min(110.f, Length - D);
				Cap.RoundBox(From + Dir * (D + W * 0.5f) + FVector(0.f, 0.f, 128.f), FVector(W - 3.f, 70.f, 16.f), 7.f, Rot);
				D += W;
			}
		};
		Wall(FVector(7040.f, 8250.f, 0.f), FVector(8600.f, 8250.f, 0.f));
		Wall(FVector(9350.f, 8250.f, 0.f), FVector(11610.f, 8250.f, 0.f));
		Wall(FVector(7060.f, 8225.f, 0.f), FVector(7060.f, 11575.f, 0.f));
		Wall(FVector(11600.f, 8225.f, 0.f), FVector(11600.f, 11575.f, 0.f));
		for (const float PX : { 8600.f, 9350.f }) // gemauerte Torpfeiler mit Kugel
		{
			for (int32 Row = 0; Row < 7; ++Row)
			{
				(Row % 2 ? Dark : Light).RoundBox(FVector(PX, 8250.f, 16.f + Row * 31.f), FVector(104.f - Row % 2 * 8.f, 104.f - Row % 2 * 8.f, 29.f), 9.f);
			}
			Cap.RoundBox(FVector(PX, 8250.f, 228.f), FVector(126.f, 126.f, 22.f), 9.f);
			Cap.Blob(FVector(PX, 8250.f, 262.f), FVector(30.f, 30.f, 30.f));
		}
		AddSolid(FVector(7820.f, 8250.f, 0.f), -785.f, -35.f, 785.f, 35.f);
		AddSolid(FVector(10480.f, 8250.f, 0.f), -1135.f, -35.f, 1135.f, 35.f);
		AddSolid(FVector(7060.f, 9900.f, 0.f), -35.f, -1680.f, 35.f, 1680.f);
		AddSolid(FVector(11600.f, 9900.f, 0.f), -35.f, -1680.f, 35.f, 1680.f);
		Light.Spawn(World, FVector::ZeroVector, FarbMat(TEXT("Stein"), FLinearColor(0.42f, 0.38f, 0.32f), 0.9f, 0.f));
		Dark.Spawn(World, FVector::ZeroVector, FarbMat(TEXT("Stein"), FLinearColor(0.27f, 0.25f, 0.22f), 0.9f, 0.f));
		Cap.Spawn(World, FVector::ZeroVector, FarbMat(TEXT("Stein"), FLinearColor(0.5f, 0.46f, 0.4f), 0.85f, 0.f));
	}
	for (int32 st = 0; st < 3; ++st)
	{
		STBShapes::Box(World, FVector(8975.f, 8040.f + st * 95.f, 12.f + st * 14.f), FVector(720.f, 110.f, 24.f), PlazaLight, false);
	}
	if (!SpawnTownMesh(TEXT("Kirche"), ChurchBase + FVector(220.f, 120.f, 0.f), -90.f, 1150.f, 2350.f, 2600.f, 0, true))
	{
		// Kirchenschiff (West-Ost ausgerichtet wie am Foto, mit steilem dunklem Schieferdach & Sakristei rechts!)
		STBShapes::Box(World, ChurchBase + FVector(280.f, 160.f, 370.f), FVector(1680.f, 960.f, 740.f), ChurchWhite);
		STBShapes::BoxRot(World, ChurchBase + FVector(280.f, -275.f, 905.f), FVector(1780.f, 680.f, 34.f), FRotator(0.f, 0.f, 38.f), Roofs[2], false);
		STBShapes::BoxRot(World, ChurchBase + FVector(280.f,  595.f, 905.f), FVector(1780.f, 680.f, 34.f), FRotator(0.f, 0.f, -38.f), Roofs[2], false);
		STBShapes::Box(World, ChurchBase + FVector(280.f, 160.f, 1105.f), FVector(1800.f, 48.f, 36.f), Roofs[2], false);
		for (int32 g = 0; g < 3; ++g)
		{
			const float T = (g + 0.5f) / 3.f;
			STBShapes::Box(World, ChurchBase + FVector(280.f, 160.f, 740.f + 350.f * T), FVector(1640.f, 920.f * (1.f - T), 130.f), ChurchWhite, false);
		}
		// Kleine Sakristei rechts an der Ostseite der Kirche
		STBShapes::Box(World, ChurchBase + FVector(1220.f, 60.f, 185.f), FVector(460.f, 420.f, 370.f), ChurchWhite);
		STBShapes::BoxRot(World, ChurchBase + FVector(1220.f, -65.f, 430.f), FVector(520.f, 290.f, 24.f), FRotator(0.f, 0.f, 30.f), Roofs[2], false);
		STBShapes::BoxRot(World, ChurchBase + FVector(1220.f,  185.f, 430.f), FVector(520.f, 290.f, 24.f), FRotator(0.f, 0.f, -30.f), Roofs[2], false);
		// Hohe Kirchenfenster & Holzportal
		for (const float WX : { -220.f, 140.f, 500.f, 840.f })
		{
			STBShapes::Box(World, ChurchBase + FVector(WX, -326.f, 390.f), FVector(104.f, 16.f, 290.f), WindowCol, false);
			STBShapes::Box(World, ChurchBase + FVector(WX,  646.f, 390.f), FVector(104.f, 16.f, 290.f), WindowCol, false);
		}
		// Hoher weißer Kirchturm links + 4 runde goldene Turmuhren + barocker Zwiebelturm (Kugel + Kegel!)
		const FVector TowerBase = ChurchBase + FVector(-680.f, -120.f, 0.f);
		STBShapes::Box(World, TowerBase + FVector(0.f, 0.f, 860.f), FVector(460.f, 460.f, 1720.f), ChurchWhite);
		STBShapes::Box(World, TowerBase + FVector(0.f, -236.f, 175.f), FVector(190.f, 22.f, 350.f), TimberCol, false);
		STBShapes::Cylinder(World, TowerBase + FVector(0.f, -234.f, 1380.f), FVector(175.f, 175.f, 16.f), GoldMetal, false, FRotator(0.f, 0.f, 90.f));
		STBShapes::Cylinder(World, TowerBase + FVector(0.f,  234.f, 1380.f), FVector(175.f, 175.f, 16.f), GoldMetal, false, FRotator(0.f, 0.f, 90.f));
		STBShapes::Cylinder(World, TowerBase + FVector(-234.f, 0.f, 1380.f), FVector(175.f, 175.f, 16.f), GoldMetal, false, FRotator(90.f, 0.f, 0.f));
		STBShapes::Cylinder(World, TowerBase + FVector( 234.f, 0.f, 1380.f), FVector(175.f, 175.f, 16.f), GoldMetal, false, FRotator(90.f, 0.f, 0.f));
		STBShapes::Box(World, TowerBase + FVector(0.f, 0.f, 1740.f), FVector(505.f, 505.f, 56.f), OnionGreen, false);
		STBShapes::Sphere(World, TowerBase + FVector(0.f, 0.f, 1920.f), FVector(560.f, 560.f, 385.f), OnionGreen, false);
		STBShapes::Cylinder(World, TowerBase + FVector(0.f, 0.f, 2140.f), FVector(235.f, 235.f, 150.f), OnionGreen, false);
		STBShapes::Cone(World, TowerBase + FVector(0.f, 0.f, 2390.f), FVector(255.f, 255.f, 420.f), OnionGreen, false);
		STBShapes::Sphere(World, TowerBase + FVector(0.f, 0.f, 2600.f), FVector(78.f, 78.f, 78.f), GoldMetal, false);
		STBShapes::Box(World, TowerBase + FVector(0.f, 0.f, 2725.f), FVector(28.f, 28.f, 210.f), GoldMetal, false);
		STBShapes::Box(World, TowerBase + FVector(0.f, 0.f, 2770.f), FVector(135.f, 26.f, 26.f), GoldMetal, false);
	}
	// Kleiner Dorffriedhof mit Grabsteinen neben der Kirche (rechts im Kirchhof wie am Foto!)
	{
		FSTBShape Stone, Earth, Leaves, Red, White;
		for (int32 gx = 0; gx < 3; ++gx)
		{
			for (int32 gy = 0; gy < 3; ++gy)
			{
				const FVector G(10050.f + gx * 420.f, 8650.f + gy * 440.f, 0.f);
				if (G.X < 10750.f && G.Y > 9300.f) { continue; }
				Stone.RoundBox(G + FVector(0.f, 0.f, 8.f), FVector(80.f, 34.f, 16.f), 5.f);
				if ((gx + gy) % 3 == 2) // Steinkreuz
				{
					Stone.RoundBox(G + FVector(0.f, 0.f, 62.f), FVector(16.f, 14.f, 100.f), 6.f);
					Stone.RoundBox(G + FVector(0.f, 0.f, 88.f), FVector(58.f, 14.f, 15.f), 6.f);
				}
				else
				{
					Stone.RoundBox(G + FVector(0.f, 0.f, 50.f), FVector(62.f, 16.f, 74.f), 7.f);
					Stone.Blob(G + FVector(0.f, 0.f, 86.f), FVector(31.f, 8.f, 22.f));
				}
				Earth.Blob(G + FVector(0.f, -68.f, 0.f), FVector(36.f, 56.f, 13.f));
				FRandomStream Rnd(gx * 31 + gy);
				for (int32 i = 0; i < 12; ++i)
				{
					const FVector At = G + FVector(Rnd.FRandRange(-22.f, 22.f), -68.f + Rnd.FRandRange(-36.f, 36.f), 13.f);
					Leaves.Blob(At, FVector(8.f, 8.f, 5.f));
					(i % 2 ? Red : White).Blob(At + FVector(0.f, 0.f, 6.f), FVector(3.5f, 3.5f, 3.f));
				}
			}
		}
		Stone.Spawn(World, FVector::ZeroVector, FarbMat(TEXT("Stein"), FLinearColor(0.34f, 0.33f, 0.31f), 0.75f, 0.f));
		Earth.Spawn(World, FVector::ZeroVector, FarbMat(TEXT("Putz"), FLinearColor(0.07f, 0.035f, 0.015f), 1.f, 0.f));
		Leaves.Spawn(World, FVector::ZeroVector, FarbMat(TEXT("Putz"), FLinearColor(0.04f, 0.14f, 0.02f), 0.8f, 0.f));
		Red.Spawn(World, FVector::ZeroVector, FarbMat(TEXT("Putz"), FLinearColor(0.45f, 0.01f, 0.02f), 0.6f, 0.f));
		White.Spawn(World, FVector::ZeroVector, FarbMat(TEXT("Putz"), FLinearColor(0.8f, 0.72f, 0.5f), 0.6f, 0.f));
	}
	AddSolid(ChurchBase, -940.f, -380.f, 1480.f, 700.f);

	// ------------------------------------------------------------------ 4. THERME BAD RADAU (großzügiges Alpen-Thermen-Hauptgebäude + VOLL NUTZBARER AUSSEN-THERMENGARTEN!)
	const FVector ThermeAt(20200.f, 7800.f, 0.f);
	const TCHAR* MatTilePool = TEXT("/Game/Umgebung/M_STBTilePool.M_STBTilePool");
	const TCHAR* MatWoodTL   = TEXT("/Game/Umgebung/M_STBHolz.M_STBHolz");
	STBShapes::ApplyMaterial(STBShapes::Box(World, ThermeAt + FVector(0.f, 400.f, -2.f), FVector(5000.f, 4600.f, 5.f), FLinearColor(0.76f, 0.72f, 0.62f), false), MatPflaster);
	if (!SpawnTownMesh(TEXT("Therme"), ThermeAt + FVector(0.f, 1550.f, 0.f), -90.f, 2200.f, 3800.f, 1350.f, 0, true))
	{
		STBShapes::Box(World, ThermeAt + FVector(0.f, 1550.f, 350.f), FVector(3400.f, 1400.f, 700.f), FLinearColor(0.89f, 0.86f, 0.80f));
		STBShapes::Box(World, ThermeAt + FVector(0.f, 845.f, 260.f), FVector(2850.f, 20.f, 430.f), FLinearColor(0.16f, 0.56f, 0.74f), false);
		STBShapes::BoxRot(World, ThermeAt + FVector(0.f, 1550.f, 760.f), FVector(3600.f, 1600.f, 48.f), FRotator(0.f, 0.f, 10.f), TimberCol, false);
		SpawnTownSign(ThermeAt + FVector(0.f, 830.f, 560.f), -90.f, TEXT("THERME BAD RADAU"), 84.f, FColor::White);
	}
	// Großes Außen-Thermalbecken (links) mit Mosaik-Fliesenrand, Einstiegstufen, funkelndem animiertem Wasser & warmen Dampfwölkchen!
	STBShapes::ApplyMaterial(STBShapes::Cylinder(World, ThermeAt + FVector(-760.f, -480.f, 10.f), FVector(1680.f, 1210.f, 22.f), CurbCol, false), MatTilePool);
	STBShapes::ApplyMaterial(STBShapes::Cylinder(World, ThermeAt + FVector(-760.f, -480.f, 20.f), FVector(1520.f, 1050.f, 16.f), WaterBright, false), MatWasser);
	for (int32 st = 0; st < 3; ++st)
	{
		STBShapes::ApplyMaterial(STBShapes::Box(World, ThermeAt + FVector(-760.f, -960.f + st * 34.f, 20.f - st * 4.f), FVector(240.f, 36.f, 14.f), CurbCol, false), MatTilePool);
	}
	// Rundes Sprudel-Außenbecken (rechts) mit Mosaikrand & eleganter Wasserfontäne!
	STBShapes::ApplyMaterial(STBShapes::Cylinder(World, ThermeAt + FVector(960.f, -520.f, 10.f), FVector(1180.f, 1180.f, 22.f), CurbCol, false), MatTilePool);
	STBShapes::ApplyMaterial(STBShapes::Cylinder(World, ThermeAt + FVector(960.f, -520.f, 20.f), FVector(1030.f, 1030.f, 16.f), WaterBright, false), MatWasser);
	STBShapes::ApplyMaterial(STBShapes::Cylinder(World, ThermeAt + FVector(960.f, -520.f, 38.f), FVector(95.f, 95.f, 34.f), CurbCol, false), MatTilePool);
	STBShapes::ApplyMaterial(STBShapes::Cylinder(World, ThermeAt + FVector(960.f, -520.f, 76.f), FVector(28.f, 28.f, 72.f), WaterBright, false), MatWasser);
	for (int32 i = 0; i < 10; ++i)
	{
		const FVector Out = FRotator(0.f, i * 36.f, 0.f).Vector();
		const FVector Top = ThermeAt + FVector(960.f, -520.f, 114.f);
		AddJet(Top, Top + Out * 210.f - FVector(0.f, 0.f, 88.f), 95.f);
	}
	AddJet(ThermeAt + FVector(960.f, -520.f, 114.f), ThermeAt + FVector(962.f, -520.f, 112.f), 190.f);
	// Sonnenschirme + gemütliche Holz-Sonnenliegen (benutzbar mit E!) & Wellness-Gäste im Thermengarten!
	for (const FVector& Umb : { FVector(-1380.f, -1380.f, 0.f), FVector(-520.f, -1380.f, 0.f), FVector(380.f, -1380.f, 0.f), FVector(1220.f, -1380.f, 0.f) })
	{
		SpawnParasol(ThermeAt + Umb, FLinearColor(0.90f, 0.28f, 0.12f), false);
		for (const float SideX : { -110.f, 110.f })
		{
			const FVector Lounger = ThermeAt + Umb + FVector(SideX, 65.f, 0.f);
			{
				// Holzliege mit Latten, schräger Lehne und weicher Auflage
				FSTBShape Wood, Soft;
				for (const float LY : { -80.f, 60.f })
				{
					for (const float LX : { -32.f, 32.f })
					{
						Wood.Lathe(Lounger + FVector(LX, LY, 0.f), { {4.5f, 0}, {4.f, 20} }, 8);
					}
				}
				for (const float LX : { -36.f, 36.f })
				{
					Wood.RoundBox(Lounger + FVector(LX, -10.f, 22.f), FVector(8.f, 192.f, 8.f), 3.f);
				}
				for (int32 i = 0; i < 9; ++i)
				{
					Wood.RoundBox(Lounger + FVector(0.f, -98.f + i * 20.f, 26.f), FVector(74.f, 15.f, 5.f), 2.f);
				}
				Soft.RoundBox(Lounger + FVector(0.f, -22.f, 33.f), FVector(68.f, 150.f, 12.f), 6.f);
				Soft.RoundBox(Lounger + FVector(0.f, 74.f, 51.f), FVector(68.f, 62.f, 12.f), 6.f, FRotator(0.f, 0.f, 35.f));
				Soft.Blob(Lounger + FVector(0.f, 88.f, 68.f), FVector(26.f, 13.f, 9.f), FRotator(0.f, 0.f, 35.f));
				Wood.Spawn(World, FVector::ZeroVector, FarbMat(TEXT("Maserung"), FLinearColor(0.24f, 0.12f, 0.04f), 0.7f, 0.f));
				Soft.Spawn(World, FVector::ZeroVector, FarbMat(TEXT("Putz"), SideX < 0.f ? FLinearColor(0.85f, 0.82f, 0.72f) : FLinearColor(0.04f, 0.36f, 0.42f), 0.95f, 0.f));
			}
		}
	}
	// Wellness-Gäste liegen entspannt auf dem Rücken, Kopf am Kissen, Füße zum Becken
	SpawnLyingCharacter(TEXT("charaktersie"), ThermeAt + FVector(-410.f, -1315.f, 38.f), FVector(0.f, -1.f, 0.f), 168.f);
	SpawnLyingCharacter(TEXT("charakterer"),  ThermeAt + FVector( 490.f, -1315.f, 38.f), FVector(0.f, -1.f, 0.f), 174.f);
	SpawnLyingCharacter(TEXT("fahrgast"),     ThermeAt + FVector(1110.f, -1315.f, 38.f), FVector(0.f, -1.f, 0.f), 170.f);
	AddSolid(ThermeAt, -1850.f, 550.f, 1850.f, 2550.f);

	// ------------------------------------------------------------------ 5. SÄGEWERK RADAU + LANGES EISENBAHNGLEIS (ganz rechts im Südost-Quadranten!)
	const FVector MillAt(27200.f, 7800.f, 0.f);
	const FLinearColor LogBark(0.32f, 0.17f, 0.05f);
	const FLinearColor CutWood(0.78f, 0.58f, 0.26f);
	STBShapes::Box(World, MillAt + FVector(0.f, 0.f, -2.f), FVector(4200.f, 5200.f, 5.f), FLinearColor(0.30f, 0.26f, 0.20f), false);
	if (!SpawnTownMesh(TEXT("Saegewerk"), MillAt + FVector(-680.f, 650.f, 0.f), -90.f, 1150.f, 1550.f, 650.f, 0, true))
	{
		STBShapes::Box(World, MillAt + FVector(-680.f, 650.f, 240.f), FVector(1520.f, 1120.f, 480.f), FLinearColor(0.38f, 0.22f, 0.08f));
		STBShapes::BoxRot(World, MillAt + FVector(-680.f, 320.f, 575.f), FVector(1650.f, 740.f, 30.f), FRotator(0.f, 0.f, 24.f), Roofs[1], false);
		STBShapes::BoxRot(World, MillAt + FVector(-680.f, 980.f, 575.f), FVector(1650.f, 740.f, 30.f), FRotator(0.f, 0.f, -24.f), Roofs[1], false);
		SpawnTownSign(MillAt + FVector(-680.f, 75.f, 380.f), -90.f, TEXT("SÄGEWERK RADAU"), 84.f, FColor::White);
	}
	for (int32 Pile = 0; Pile < 4; ++Pile)
	{
		const float PY = -1650.f + Pile * 490.f;
		for (int32 Row = 0; Row < 3; ++Row)
		{
			const int32 Count = 3 - Row;
			for (int32 c = 0; c < Count; ++c)
			{
				const float OffsetY = (c - (Count - 1) * 0.5f) * 78.f;
				const FVector LogAt = MillAt + FVector(-480.f, PY + OffsetY, 40.f + Row * 68.f);
				STBShapes::ApplyMaterial(STBShapes::Cylinder(World, LogAt, FVector(72.f, 72.f, 780.f), LogBark, false, FRotator(90.f, 0.f, 0.f)), TEXT("/Game/Umgebung/M_STBBark.M_STBBark"));
				for (const float End : { -391.f, 391.f })
				{
					STBShapes::Cylinder(World, LogAt + FVector(End, 0.f, 0.f), FVector(60.f, 60.f, 4.f), CutWood, false, FRotator(90.f, 0.f, 0.f));
					STBShapes::Cylinder(World, LogAt + FVector(End * 1.004f, 0.f, 0.f), FVector(20.f, 20.f, 4.f), CutWood * 0.6f, false, FRotator(90.f, 0.f, 0.f));
				}
			}
		}
	}
	const float RailX = 29400.f;
	for (float RY = 1800.f; RY <= 12800.f; RY += 130.f)
	{
		STBShapes::Box(World, FVector(RailX, RY, 4.f), FVector(220.f, 28.f, 10.f), TimberCol, false);
	}
	STBShapes::Box(World, FVector(RailX - 70.f, 7300.f, 12.f), FVector(12.f, 11100.f, 12.f), FLinearColor(0.42f, 0.44f, 0.48f), false);
	STBShapes::Box(World, FVector(RailX + 70.f, 7300.f, 12.f), FVector(12.f, 11100.f, 12.f), FLinearColor(0.42f, 0.44f, 0.48f), false);
	for (const float WY : { 5600.f, 6750.f, 7900.f })
	{
		STBShapes::Box(World, FVector(RailX, WY, 72.f), FVector(190.f, 840.f, 56.f), FLinearColor(0.32f, 0.12f, 0.05f), false);
		STBShapes::ApplyMaterial(STBShapes::Cylinder(World, FVector(RailX - 44.f, WY, 134.f), FVector(64.f, 64.f, 760.f), LogBark, false, FRotator(0.f, 0.f, 90.f)), TEXT("/Game/Umgebung/M_STBBark.M_STBBark"));
		STBShapes::Cylinder(World, FVector(RailX + 44.f, WY, 134.f), FVector(64.f, 64.f, 760.f), CutWood, false, FRotator(0.f, 0.f, 90.f));
	}
	AddSolid(MillAt, -1480.f, 60.f, 120.f, 1240.f);

	// ------------------------------------------------------------------ 6. RIESIGER BAD-RADAU-SEE (Nordwest-Quadrant: 110 x 95 m!)
	const FVector LakeAt(7600.f, 24000.f, 0.f);
	STBShapes::Cylinder(World, LakeAt + FVector(0.f, 0.f, -5.f), FVector(11400.f, 9800.f, 5.f), FLinearColor(0.70f, 0.63f, 0.45f), false);
	STBShapes::ApplyMaterial(STBShapes::Cylinder(World, LakeAt + FVector(0.f, 0.f, -2.f), FVector(10600.f, 9000.f, 5.f), WaterBlue, false), MatWasser);
	STBShapes::ApplyMaterial(STBShapes::Cylinder(World, LakeAt + FVector(-500.f, 300.f, 0.5f), FVector(7800.f, 6600.f, 4.f), FLinearColor(0.05f, 0.34f, 0.60f), false), MatWasser);
	// Zwei lange Holz-Bootsstege auf runden Pfählen + Bootshaus + 3 Ruderboote
	for (const float PierY : { 22600.f, 25400.f })
	{
		const FVector PierAt(12500.f, PierY, 0.f);
		STBShapes::Box(World, PierAt + FVector(0.f, 0.f, 28.f), FVector(960.f, 195.f, 14.f), TimberCol, false);
		for (const float PX : { -400.f, -130.f, 140.f, 400.f })
		{
			STBShapes::Cylinder(World, PierAt + FVector(PX, -84.f, 18.f), FVector(22.f, 22.f, 58.f), LogBark, false);
			STBShapes::Cylinder(World, PierAt + FVector(PX,  84.f, 18.f), FVector(22.f, 22.f, 58.f), LogBark, false);
		}
		if (AActor* Boat = SpawnPropActor(TEXT("Ruderboot"), PierAt + FVector(-620.f, 220.f, 4.f), 12.f, 95.f, 0))
		{
			FSTBAnimal FloatBoat;
			FloatBoat.Actor = Boat;
			FloatBoat.Home = Boat->GetActorLocation();
			FloatBoat.Pos = FloatBoat.Home;
			FloatBoat.BaseZ = static_cast<float>(FloatBoat.Home.Z);
			FloatBoat.Yaw = 12.f;
			FloatBoat.Phase = PierY * 0.001f;
			FloatBoat.Kind = 2;
			TownAnimals.Add(FloatBoat);
		}
		else
		{
			STBShapes::Box(World, PierAt + FVector(-620.f, 220.f, 18.f), FVector(245.f, 102.f, 34.f), FLinearColor(0.42f, 0.22f, 0.07f), false);
			STBShapes::Box(World, PierAt + FVector(-620.f, 220.f, 30.f), FVector(190.f, 70.f, 18.f), CutWood, false);
		}
	}
	BuildAlpineHouse(13450.f, 24000.f, 560.f, 760.f, 350.f, 180.f, FLinearColor(0.42f, 0.24f, 0.09f), Roofs[1], false, true, TEXT("Bootshaus"));
	AddSolid(LakeAt, -5100.f, -4300.f, 5100.f, 4300.f);

	// ------------------------------------------------------------------ 7. VOLKSSCHULE (Nordost) & BAUER SEPPS HOF MIT SEPARATEN STALLUNGEN & KOPPELN!
	// Volksschule schaut exakt nach SÜDEN (-90°) zum gepflasterten Schulhof, Eingang & den Schulkindern Lukas & Lina!
	STBShapes::ApplyMaterial(STBShapes::Box(World, FVector(19600.f, 29050.f, -2.2f), FVector(2250.f, 1950.f, 4.f), FLinearColor(0.56f, 0.54f, 0.49f), false), MatPflaster);
	BuildAlpineHouse(19600.f, 29400.f, 960.f, 1680.f, 580.f, -90.f, FLinearColor(0.90f, 0.84f, 0.60f), Roofs[0], false, true, TEXT("Schule"));

	// Bauer Sepps Hof im Südwesten + 4 separate eingezäunte Tier-Stallungen & Koppeln (Kuhstall, Schafkoppel, Ziegengehege, Hühnerstall)!
	STBShapes::ApplyMaterial(STBShapes::Box(World, FVector(-2200.f, -2450.f, -2.2f), FVector(2600.f, 1300.f, 4.f), FLinearColor(0.46f, 0.41f, 0.34f), false), MatPflaster);
	BuildAlpineHouse(-2500.f, -2500.f, 860.f, 1280.f, 480.f, 90.f, FLinearColor(0.44f, 0.24f, 0.09f), Roofs[0], false, true, TEXT("Bauernhof"));
	const FLinearColor HayGold(0.84f, 0.68f, 0.24f);
	for (const FVector& HayPos : { FVector(-1200.f, -2300.f, 55.f), FVector(-1020.f, -2480.f, 55.f), FVector(-1110.f, -2390.f, 152.f) })
	{
		STBShapes::Cylinder(World, HayPos, FVector(114.f, 114.f, 130.f), HayGold, false, FRotator(90.f, 25.f, 0.f));
		if (HayPos.Z < 100.f) { AddSolid(HayPos, -72.f, -72.f, 72.f, 72.f); }
	}
	// Hilfsfunktion: baut einen eingezäunten Holz-Koppelzaun + kleinen offenen Holz-Unterstand / Stall!
	auto BuildPaddock = [&](float X0, float Y0, float X1, float Y1, bool bWithBarn, const FLinearColor& BarnRoof)
	{
		const FLinearColor FenceW(0.36f, 0.20f, 0.08f);
		const float CX = 0.5f * (X0 + X1), CY = 0.5f * (Y0 + Y1);
		const float W = X1 - X0, D = Y1 - Y0;
		// 4 Zaunseiten mit 2 Querbalken + Eck- & Zwischenpfosten + Kollision
		{
			FSTBShape Posts, Rails;
			FRandomStream Rnd(static_cast<int32>(X0 + Y0));
			auto Run = [&](const FVector& From, const FVector& To)
			{
				const int32 Fields = FMath::Max(1, FMath::RoundToInt(static_cast<float>(FVector::Dist(From, To)) / 220.f));
				for (int32 i = 0; i <= Fields; ++i)
				{
					const FVector At = FMath::Lerp(From, To, static_cast<float>(i) / Fields);
					const float H = 112.f + Rnd.FRandRange(-5.f, 7.f);
					Posts.Lathe(At, { {8.5f, 0}, {8.f, H - 6.f}, {6.f, H}, {0, H + 3.f} }, 10);
					if (i == Fields) { break; }
					const FVector Next = FMath::Lerp(From, To, static_cast<float>(i + 1) / Fields);
					for (const float Z : { 52.f, 90.f })
					{
						Rails.Tube({ At + FVector(0.f, 0.f, Z + Rnd.FRandRange(-3.f, 3.f)), (At + Next) * 0.5f + FVector(0.f, 0.f, Z + Rnd.FRandRange(-5.f, 2.f)), Next + FVector(0.f, 0.f, Z + Rnd.FRandRange(-3.f, 3.f)) }, 5.f, 8);
					}
				}
			};
			Run(FVector(X0, Y0, 0.f), FVector(X1, Y0, 0.f));
			Run(FVector(X0, Y1, 0.f), FVector(X1, Y1, 0.f));
			Run(FVector(X0, Y0, 0.f), FVector(X0, Y1, 0.f));
			Run(FVector(X1, Y0, 0.f), FVector(X1, Y1, 0.f));
			Posts.Spawn(World, FVector::ZeroVector, FarbMat(TEXT("Maserung"), FLinearColor(0.2f, 0.1f, 0.035f), 0.8f, 0.f));
			Rails.Spawn(World, FVector::ZeroVector, FarbMat(TEXT("Maserung"), FLinearColor(0.3f, 0.16f, 0.06f), 0.8f, 0.f));
		}
		AddSolid(FVector(CX, Y0, 0.f), -W * 0.5f, -18.f, W * 0.5f, 18.f);
		AddSolid(FVector(CX, Y1, 0.f), -W * 0.5f, -18.f, W * 0.5f, 18.f);
		AddSolid(FVector(X0, CY, 0.f), -18.f, -D * 0.5f, 18.f, D * 0.5f);
		AddSolid(FVector(X1, CY, 0.f), -18.f, -D * 0.5f, 18.f, D * 0.5f);
		if (bWithBarn)
		{
			// Kleiner gemütlicher Holz-Unterstand & Futtertrog an der Rückseite der Koppel!
			const float BY = Y0 + 170.f;
			// Bretterstall: einzelne Bretter, runde Eckpfosten, Schindeldach und Heu
			FSTBShape Plank, Dark, Shingle, Hay;
			FRandomStream Rnd(static_cast<int32>(X1 - Y1));
			const float Half = W * 0.32f;
			for (float BX = -Half + 16.f; BX < Half - 8.f; BX += 32.f)
			{
				(Rnd.FRand() < 0.6f ? Plank : Dark).RoundBox(FVector(CX + BX, BY - 135.f, 128.f + Rnd.FRandRange(-4.f, 4.f)), FVector(30.f, 14.f, 256.f), 5.f);
			}
			for (const float Side : { -1.f, 1.f })
			{
				for (float PY = -120.f; PY < 130.f; PY += 32.f)
				{
					(Rnd.FRand() < 0.6f ? Plank : Dark).RoundBox(FVector(CX + Side * Half, BY + PY, 118.f - PY * 0.1f), FVector(14.f, 30.f, 236.f - PY * 0.2f), 5.f);
				}
				for (const float PY : { -138.f, 140.f })
				{
					Dark.Lathe(FVector(CX + Side * Half, BY + PY, 0.f), { {14, 0}, {12, PY < 0.f ? 280.f : 240.f}, {0, PY < 0.f ? 284.f : 244.f} }, 10);
				}
			}
			const FRotator Slope(0.f, 0.f, -12.f);
			for (int32 Row = 0; Row < 7; ++Row)
			{
				const FVector Step = Slope.RotateVector(FVector(0.f, -150.f + Row * 50.f, 8.f + (Row % 2) * 1.5f));
				for (float SX = -W * 0.36f + (Row % 2) * 20.f; SX < W * 0.36f - 30.f; SX += 42.f)
				{
					Shingle.RoundBox(FVector(CX + SX + 20.f, BY, 268.f) + Step, FVector(40.f, 62.f, 9.f), 3.f, Slope);
				}
			}
			Shingle.RoundBox(FVector(CX, BY, 268.f), FVector(W * 0.71f, 350.f, 10.f), 3.f, Slope);
			for (int32 i = 0; i < 40; ++i)
			{
				Hay.Blob(FVector(CX + Rnd.FRandRange(-W * 0.2f, W * 0.2f), BY - 72.f + Rnd.FRandRange(-16.f, 16.f), 40.f + Rnd.FRandRange(-4.f, 14.f)), FVector(24.f, 14.f, 11.f), FRotator(Rnd.FRandRange(-20.f, 20.f), Rnd.FRandRange(0.f, 360.f), 0.f));
			}
			for (const float TY : { -100.f, -42.f })
			{
				Dark.RoundBox(FVector(CX, BY + TY, 22.f), FVector(W * 0.46f, 10.f, 34.f), 4.f);
			}
			Plank.Spawn(World, FVector::ZeroVector, FarbMat(TEXT("Maserung"), FLinearColor(0.26f, 0.13f, 0.045f), 0.85f, 0.f));
			Dark.Spawn(World, FVector::ZeroVector, FarbMat(TEXT("Maserung"), FLinearColor(0.15f, 0.07f, 0.025f), 0.85f, 0.f));
			Shingle.Spawn(World, FVector::ZeroVector, FarbMat(TEXT("Maserung"), BarnRoof, 0.75f, 0.f));
			Hay.Spawn(World, FVector::ZeroVector, FarbMat(TEXT("Maserung"), FLinearColor(0.62f, 0.42f, 0.08f), 0.9f, 0.f));
		}
	};
	// 1) Kuhstall & Kuhweide (Südwest)
	BuildPaddock(-3950.f, -4450.f, -2350.f, -3200.f, true, Roofs[0]);
	// 2) Schaf-Koppel (Südost neben Kuhweide)
	BuildPaddock(-2150.f, -4450.f,  -850.f, -3200.f, true, Roofs[1]);
	// 3) Ziegen-Gehege (Nordwest neben Bauer Sepps Hof)
	BuildPaddock(-3950.f, -1850.f, -2650.f,  -950.f, true, Roofs[0]);
	// 4) Hühnerstall & Hühnerhof (Nordost neben Bauer Sepps Hof)
	BuildPaddock(-2350.f, -1850.f, -1100.f,  -950.f, true, FLinearColor(0.62f, 0.12f, 0.08f));

	// ------------------------------------------------------------------ 7B. FEUERWEHRHAUS, GEMEINDEAMT (AM DORFPLATZ!), ARZTPRAXIS & PFANDLEIHE
	// Quadratische Zielmaße (1120x1120), damit die beiden roten Feuerwehrtore exakt nach Süden (-Y) zur Hauptstraße zeigen!
	BuildAlpineHouse(13800.f,  1560.f, 1120.f, 1120.f, 600.f, -90.f, FLinearColor(0.92f, 0.90f, 0.86f), Roofs[0], false, true, TEXT("Feuerwehrhaus"));
	// Sauberer Asphalt-Vorplatz direkt von den 2 roten Feuerwehrtoren bis zur Hauptstraße!
	STBShapes::ApplyMaterial(STBShapes::Box(World, FVector(13800.f, 840.f, -2.5f), FVector(1040.f, 820.f, 2.f), Road, false), MatAsphalt);
	// Geparkte 3D-Fahrzeuge inkl. echtem 3D-Innenraum & Kollision (kein hohler Durchblick, kein Durchlaufen!)
	auto SpawnParkedVehicle = [&](const TCHAR* Key, const FVector& At, float Yaw, float Len, float Wid, float Hgt, int32 IntKind = 0)
	{
		TArray<TWeakObjectPtr<AActor>> PParts;
		TArray<FVector> POffs;
		TArray<float> PYaws;
		if (SpawnVehicleMesh(Key, PParts, POffs, PYaws, Len, Wid, Hgt, 0) && PParts.Num() > 0 && PParts[0].IsValid())
		{
			AddVehicleInterior(PParts, POffs, PYaws, IntKind);
			const FRotator PRot(0.f, Yaw, 0.f);
			for (int32 p = 0; p < PParts.Num(); ++p)
			{
				if (PParts[p].IsValid())
				{
					PParts[p]->SetActorLocationAndRotation(At + PRot.RotateVector(POffs[p]), FRotator(0.f, Yaw + PYaws[p], 0.f));
				}
			}
		}
		const float Rad = FMath::DegreesToRadians(Yaw);
		const float CA = FMath::Abs(FMath::Cos(Rad));
		const float SA = FMath::Abs(FMath::Sin(Rad));
		const float HX = (Len * 0.5f) * CA + (Wid * 0.5f) * SA + 20.f;
		const float HY = (Len * 0.5f) * SA + (Wid * 0.5f) * CA + 20.f;
		AddSolid(At, -HX, -HY, HX, HY);
	};
	SpawnParkedVehicle(TEXT("Feuerwehr"),      FVector(14080.f,   690.f, 0.f), -90.f, 520.f, 190.f, 235.f, 8);
	SpawnParkedVehicle(TEXT("Abschleppwagen"), FVector(23480.f,   820.f, 0.f), -90.f, 460.f, 180.f, 215.f, 9);

	// ------------------------------------------------------------------ SCHICKER VERKAUFSPLATZ VOR AUTOHAUS MARIO!
	// Großer Asphalt-Ausstellungsplatz (22050..24350, 17 m tief bis hinter das Gebäude) mit weißen Parkbox-Linien, bunten Fähnchen & allen 4 kaufbaren 3D-Fahrzeugen!
	STBShapes::ApplyMaterial(STBShapes::Box(World, FVector(23200.f, -1330.f, -2.5f), FVector(2300.f, 1760.f, 2.f), Road, false), MatAsphalt);
	STBShapes::Box(World, FVector(23200.f, -2200.f, -1.5f), FVector(2300.f, 26.f, 4.f), CurbCol, false);
	STBShapes::Box(World, FVector(22060.f, -1330.f, -1.5f), FVector(26.f, 1760.f, 4.f), CurbCol, false);
	STBShapes::Box(World, FVector(24340.f, -1330.f, -1.5f), FVector(26.f, 1760.f, 4.f), CurbCol, false);
	// Weiße Stellplatz-Markierungen für die 4 Ausstellungsfahrzeuge
	for (const float LineX : { 22160.f, 22680.f, 23200.f, 23720.f, 24240.f })
	{
		STBShapes::Box(World, FVector(LineX, -860.f, -1.0f), FVector(12.f, 440.f, 1.5f), StripeCol, false);
	}
	// Schlanke Autohändler-Masten & bunte Wimpelkette entlang der Verkaufsplatz-Front
	const FLinearColor PoleCol(0.76f, 0.78f, 0.80f);
	const FLinearColor FlagCols[4] = {
		FLinearColor(0.86f, 0.10f, 0.08f), FLinearColor(0.96f, 0.96f, 0.94f),
		FLinearColor(0.08f, 0.36f, 0.84f), FLinearColor(0.94f, 0.78f, 0.08f)
	};
	for (const float MastX : { 22100.f, 22830.f, 23570.f, 24300.f })
	{
		STBShapes::Cylinder(World, FVector(MastX, -480.f, 185.f), FVector(8.f, 8.f, 370.f), PoleCol, false);
	}
	STBShapes::Box(World, FVector(23200.f, -480.f, 355.f), FVector(2210.f, 3.f, 3.f), PoleCol, false);
	for (int32 f = 0; f < 20; ++f)
	{
		STBShapes::Box(World, FVector(22180.f + f * 107.f, -480.f, 336.f), FVector(34.f, 4.f, 30.f), FlagCols[f % 4], false);
	}
	// Alle 4 kaufbaren 3D-Fahrzeuge stolz, schnurgerade in ihren weißen Parkboxen mit der Front zur Hauptstraße (+Y) + 3D-Innenraum ausgestellt!
	SpawnParkedVehicle(TEXT("Auto"),        FVector(22420.f, -860.f, 0.f),  90.f, 345.f, 158.f, 150.f, 0);
	SpawnParkedVehicle(TEXT("Lieferwagen"), FVector(22940.f, -880.f, 0.f),  90.f, 395.f, 168.f, 200.f, 2);
	SpawnParkedVehicle(TEXT("Traktor"),     FVector(23460.f, -860.f, 0.f),  90.f, 275.f, 160.f, 215.f, 1);
	SpawnParkedVehicle(TEXT("Limo"),        FVector(23980.f, -880.f, 0.f),  90.f, 390.f, 162.f, 148.f, 7);

	// Eigene gepflasterte Vorplätze für Pfandleihe & Arztpraxis; GEMEINDEAMT steht jetzt repräsentativ direkt AM DORFPLATZ (12180, 7750)!
	const FLinearColor CivicYard(0.54f, 0.51f, 0.45f);
	STBShapes::ApplyMaterial(STBShapes::Box(World, FVector( 5800.f, -1310.f, -2.2f), FVector(1360.f, 1360.f, 4.f), CivicYard, false), MatPflaster);
	STBShapes::ApplyMaterial(STBShapes::Box(World, FVector( 8800.f, -1310.f, -2.2f), FVector(1360.f, 1360.f, 4.f), CivicYard, false), MatPflaster);
	STBShapes::ApplyMaterial(STBShapes::Box(World, FVector(11800.f, -1310.f, -2.2f), FVector(1400.f, 1360.f, 4.f), CivicYard, false), MatPflaster);
	STBShapes::ApplyMaterial(STBShapes::Box(World, FVector(12050.f,  7750.f, -2.2f), FVector(1450.f, 1550.f, 4.f), CivicYard, false), MatPflaster);
	BuildAlpineHouse( 5800.f, -1550.f, 820.f, 1120.f, 520.f,  90.f, FLinearColor(0.84f, 0.72f, 0.56f), Roofs[0], false, true, TEXT("Pfandleihe"));
	BuildAlpineHouse( 8800.f, -1550.f, 780.f, 1020.f, 540.f,  90.f, FLinearColor(0.90f, 0.85f, 0.74f), Roofs[0], true,  true, TEXT("Wohnhaus"));
	BuildAlpineHouse(11800.f, -1550.f, 820.f, 1160.f, 520.f,  90.f, FLinearColor(0.93f, 0.93f, 0.91f), Roofs[0], false, true, TEXT("Arztpraxis"));
	BuildAlpineHouse(12180.f,  7750.f, 860.f, 1340.f, 580.f, 180.f, FLinearColor(0.92f, 0.88f, 0.78f), Roofs[0], false, true, TEXT("Gemeindeamt"));

	// Zusätzliche animierte Dorf-Charaktere: Inspektor Hannes (Streifenpartner neben Hubert vor der Wache!) & Schulkinder Lukas & Lina vor der Volksschule!
	SpawnExtraCharacter(TEXT("hannes"), FVector(10620.f, 1660.f, 0.f), -90.f, 180.f, TEXT("Idle"));
	SpawnExtraCharacter(TEXT("lukas"),  FVector(19350.f, 28650.f, 0.f), -90.f, 125.f, TEXT("Happy"));
	SpawnExtraCharacter(TEXT("lina"),   FVector(19850.f, 28650.f, 0.f), -90.f, 122.f, TEXT("Talk"));

	// Lebendige Tiere mit echtem Skelett — sauber getrennt in ihren eigenen Stallungen, Koppeln, am See & am Waldrand!
	// Hennen (Kind 0) im eingezäunten Hühnerhof (-2350..-1100, -1850..-950)
	SpawnTownAnimal(0, FVector(-1950.f, -1300.f, 0.f), 220.f, TEXT("Huhn"));
	SpawnTownAnimal(0, FVector(-1650.f, -1420.f, 0.f), 220.f, TEXT("Huhn"));
	SpawnTownAnimal(0, FVector(-1400.f, -1250.f, 0.f), 200.f, TEXT("Huhn"));
	// Katzen (Kind 1) streifen gemütlich am Feuerwehrhaus, Wirtshaus & Bäckerei
	SpawnTownAnimal(1, FVector(13350.f,   920.f, 0.f), 260.f, TEXT("Katze"));
	SpawnTownAnimal(1, FVector( 6150.f,  3550.f, 0.f), 280.f, TEXT("Katze"));
	SpawnTownAnimal(1, FVector( 6150.f,  5650.f, 0.f), 280.f, TEXT("Katze"));
	// Goaß (Kind 3) im eigenen Ziegen-Gehege (-3950..-2650, -1850..-950)
	SpawnTownAnimal(3, FVector(-3450.f, -1320.f, 0.f), 260.f, TEXT("Goass"));
	SpawnTownAnimal(3, FVector(-3050.f, -1260.f, 0.f), 240.f, TEXT("Goass"));
	// Alpenkühe (Kind 4) in der eingezäunten Kuhweide mit Kuhstall (-3950..-2350, -4450..-3200) + Bergalm
	SpawnTownAnimal(4, FVector(-3450.f, -3650.f, 0.f), 320.f, TEXT("Kuh"));
	SpawnTownAnimal(4, FVector(-2850.f, -3720.f, 0.f), 320.f, TEXT("Kuh"));
	SpawnTownAnimal(4, FVector(34500.f, 15200.f, 0.f), 420.f, TEXT("Kuh"));
	SpawnTownAnimal(4, FVector(35200.f, 16800.f, 0.f), 420.f, TEXT("Kuh"));
	// Alpenschafe (Kind 5) in der eigenen Schaf-Koppel (-2150..-850, -4450..-3200) + Alm
	SpawnTownAnimal(5, FVector(-1700.f, -3650.f, 0.f), 280.f, TEXT("Schaf"));
	SpawnTownAnimal(5, FVector(-1250.f, -3720.f, 0.f), 280.f, TEXT("Schaf"));
	SpawnTownAnimal(5, FVector(36500.f, 13400.f, 0.f), 380.f, TEXT("Schaf"));
	SpawnTownAnimal(5, FVector(37200.f, 12600.f, 0.f), 380.f, TEXT("Schaf"));
	// Rehe (Kind 6) scheu am Waldrand entlang der Berg-Serpentine
	SpawnTownAnimal(6, FVector(34200.f, 18800.f, 0.f), 420.f, TEXT("Reh"));
	SpawnTownAnimal(6, FVector(35500.f, 24500.f, 0.f), 420.f, TEXT("Reh"));
	SpawnTownAnimal(6, FVector(24500.f, 12200.f, 0.f), 380.f, TEXT("Reh"));
	// Ente & Enterich (Kind 7) schwimmen ausschließlich AUF dem Wasser des Bad-Radau-Sees!
	SpawnTownAnimal(7, FVector(10200.f, 23200.f, 0.f), 420.f, TEXT("Ente"));
	SpawnTownAnimal(7, FVector(10600.f, 22800.f, 0.f), 420.f, TEXT("Enterich"));
	SpawnTownAnimal(7, FVector(10200.f, 24800.f, 0.f), 420.f, TEXT("Ente"));
	SpawnTownAnimal(7, FVector(10600.f, 25200.f, 0.f), 420.f, TEXT("Enterich"));

	// ------------------------------------------------------------------ 8. ECHTES DICHTES ALPENDORF: ÜBER 105 HÄUSER — JEDES HAUS AN EINER STRASSE/DORFGASSE & RICHTIG ZUR STRASSE AUSGERICHTET!
	// Vier gepflasterte Dorfgassen verbinden alle Wohnreihen sauber mit Haupt-, West-, Kirch- & Seestraße (kein Haus steht einfach in der Wiese!)
	const FLinearColor LaneCobble(0.46f, 0.44f, 0.40f);
	const FLinearColor YardStone(0.54f, 0.51f, 0.45f);
	// 1) Süd-Gasse (hinter 1. Reihe Hauptstraße Süd) + 3 Stichwege (enden exakt bei Y=-450 — ragen NIEMALS in die Hauptstraße!)
	STBShapes::Box(World, FVector(15800.f, -2420.f, -2.5f), FVector(29600.f, 480.f, 5.f), LaneCobble, false);
	STBShapes::Box(World, FVector( 4150.f, -1435.f, -2.5f), FVector(380.f, 1970.f, 5.f), LaneCobble, false);
	STBShapes::Box(World, FVector(15280.f, -1435.f, -2.5f), FVector(380.f, 1970.f, 5.f), LaneCobble, false);
	STBShapes::Box(World, FVector(24620.f, -1435.f, -2.5f), FVector(380.f, 1970.f, 5.f), LaneCobble, false);
	// 2) West-Dorfgasse (endet exakt zwischen Y=450 Hauptstraße & Y=15590 Seestraße!)
	STBShapes::Box(World, FVector( 2450.f,  8020.f, -2.5f), FVector(480.f, 15140.f, 5.f), LaneCobble, false);
	// 3) Kirchweg (hinter Kirche & Trafik, angebunden an West-Dorfgasse)
	STBShapes::Box(World, FVector( 6900.f, 11850.f, -2.5f), FVector(9200.f, 460.f, 5.f), LaneCobble, false);
	// 4) Nordost-Dorfgasse (Wohnviertel zwischen Kirchstraße & Baumarkt/Schule)
	STBShapes::Box(World, FVector(22900.f, 21900.f, -2.5f), FVector(13200.f, 480.f, 5.f), LaneCobble, false);
	// 5) Gewerbegasse (hinter Tankstelle & Werkstatt, angebunden an Kirchstraße)
	STBShapes::Box(World, FVector(21000.f,  2550.f, -2.5f), FVector(9800.f, 440.f, 5.f), LaneCobble, false);

	struct FHouseLot { float X; float Y; float Yaw; bool bBalcony; };
	const FHouseLot ResidentialLots[] = {
		// Südseite Hauptstraße — 1. Reihe schaut nach NORDEN (+90) zur Hauptstraße!
		{  1330.f, -1480.f,  90.f, true },
		{  2460.f, -1480.f,  90.f, false },
		{  4660.f, -1480.f,  90.f, true },
		{  7320.f, -1480.f,  90.f, false },
		{ 10320.f, -1480.f,  90.f, true },
		{ 13350.f, -1480.f,  90.f, true },
		{ 14650.f, -1480.f,  90.f, false },
		{ 17450.f, -1480.f,  90.f, true },
		{ 18800.f, -1480.f,  90.f, false },
		{ 20150.f, -1480.f,  90.f, true },
		{ 21500.f, -1480.f,  90.f, false },
		{ 25100.f, -1480.f,  90.f, true },
		{ 26500.f, -1480.f,  90.f, false },
		{ 27900.f, -1480.f,  90.f, true },
		{ 29300.f, -1480.f,  90.f, true },
		{ 30550.f, -1480.f,  90.f, false },

		// Süd-Gasse (Y = -2420) — 2. Reihe steht direkt an der gepflasterten Süd-Gasse und schaut nach NORDEN (+90)!
		{  1850.f, -3380.f,  90.f, true },
		{  3450.f, -3380.f,  90.f, false },
		{  5050.f, -3380.f,  90.f, true },
		{  6650.f, -3380.f,  90.f, false },
		{  8250.f, -3380.f,  90.f, true },
		{  9850.f, -3380.f,  90.f, false },
		{ 11450.f, -3380.f,  90.f, true },
		{ 13050.f, -3380.f,  90.f, false },
		{ 14650.f, -3380.f,  90.f, true },
		{ 17800.f, -3380.f,  90.f, false },
		{ 19500.f, -3380.f,  90.f, true },
		{ 21200.f, -3380.f,  90.f, false },
		{ 23000.f, -3380.f,  90.f, true },
		{ 24800.f, -3380.f,  90.f, false },
		{ 26600.f, -3380.f,  90.f, true },
		{ 28400.f, -3380.f,  90.f, false },

		// West-Dorfgasse (X = 2450): Ostseite schaut nach WESTEN (180) auf die Gasse, Westseite nach OSTEN (0) auf die Gasse!
		{  3420.f,  3850.f, 180.f, true },
		{  3420.f,  5250.f, 180.f, false },
		{  3420.f,  6650.f, 180.f, true },
		{  3420.f,  8050.f, 180.f, false },
		{  3420.f,  9450.f, 180.f, true },
		{  3420.f, 10850.f, 180.f, false },
		{  3420.f, 13450.f, 180.f, true },
		{  1480.f,  3850.f,   0.f, false },
		{  1480.f,  5250.f,   0.f, true },
		{  1480.f,  6650.f,   0.f, false },
		{  1480.f,  8050.f,   0.f, true },
		{  1480.f,  9450.f,   0.f, false },
		{  1480.f, 10850.f,   0.f, true },
		{  1480.f, 12250.f,   0.f, false },
		{  1480.f, 13850.f,   0.f, true },

		// Kirchweg (Y = 11850) — Nordseite schaut nach SÜDEN (-90) auf den gepflasterten Kirchweg!
		{  4750.f, 12850.f, -90.f, true },
		{  6250.f, 12850.f, -90.f, false },
		{  7750.f, 12850.f, -90.f, true },
		{  9250.f, 12850.f, -90.f, false },
		{ 10750.f, 12850.f, -90.f, true },

		// Westseite Kirchstraße (X = 16000) — schaut sauber nach OSTEN (0) direkt zur Kirchstraße!
		{ 14520.f,  3350.f,   0.f, true },
		{ 14520.f,  4750.f,   0.f, false },
		{ 14520.f,  6150.f,   0.f, true },
		{ 14520.f,  7550.f,   0.f, false },
		{ 14520.f,  8950.f,   0.f, true },
		{ 14520.f, 10350.f,   0.f, false },
		{ 14520.f, 11750.f,   0.f, true },

		// Nordseite Hauptstraße Ost (Y = 0 -> schauen nach SÜDEN -90) + Gewerbegasse (Y = 2550 -> schauen nach SÜDEN -90)!
		{ 17850.f,  1480.f, -90.f, true },
		{ 21400.f,  1480.f, -90.f, false },
		{ 25350.f,  1480.f, -90.f, true },
		{ 26850.f,  1480.f, -90.f, false },
		{ 28350.f,  1480.f, -90.f, true },
		{ 29850.f,  1480.f, -90.f, false },
		{ 17850.f,  3520.f, -90.f, false },
		{ 19650.f,  3520.f, -90.f, true },
		{ 21450.f,  3520.f, -90.f, false },
		{ 23250.f,  3520.f, -90.f, true },
		{ 25050.f,  3520.f, -90.f, false },

		// Westseite Weststraße (X = 0 -> schauen nach OSTEN 0 auf die Weststraße!)
		{ -1480.f,  2300.f,   0.f, true },
		{ -1480.f,  4050.f,   0.f, false },
		{ -1480.f,  5800.f,   0.f, true },
		{ -1480.f,  7550.f,   0.f, false },
		{ -1480.f,  9300.f,   0.f, true },
		{ -1480.f, 11050.f,   0.f, false },
		{ -1480.f, 12800.f,   0.f, true },
		{ -1480.f, 14450.f,   0.f, false },
		{ -1480.f, 18200.f,   0.f, true },
		{ -1480.f, 20000.f,   0.f, false },
		{ -1480.f, 21800.f,   0.f, true },
		{ -1480.f, 23600.f,   0.f, false },
		{ -1480.f, 25400.f,   0.f, true },
		{ -1480.f, 27200.f,   0.f, false },
		{ -1480.f, 29000.f,   0.f, true },
		{ -1480.f, 30550.f,   0.f, false },

		// Nordseite Nordstraße (Y = 32000 -> schauen nach SÜDEN -90 auf die Nordstraße!)
		{  2000.f, 33480.f, -90.f, true },
		{  3850.f, 33480.f, -90.f, false },
		{  5700.f, 33480.f, -90.f, true },
		{  7550.f, 33480.f, -90.f, false },
		{  9400.f, 33480.f, -90.f, true },
		{ 11250.f, 33480.f, -90.f, false },
		{ 13100.f, 33480.f, -90.f, true },
		{ 14600.f, 33480.f, -90.f, false },
		{ 17850.f, 33480.f, -90.f, true },
		{ 19700.f, 33480.f, -90.f, false },
		{ 21550.f, 33480.f, -90.f, true },
		{ 23400.f, 33480.f, -90.f, false },
		{ 25250.f, 33480.f, -90.f, true },
		{ 27100.f, 33480.f, -90.f, false },
		{ 28950.f, 33480.f, -90.f, true },
		{ 30500.f, 33480.f, -90.f, false },

		// Ostseite Oststraße (X = 32000 -> schauen nach WESTEN 180 auf die Oststraße!)
		{ 33480.f,  2100.f, 180.f, true },
		{ 33480.f,  3900.f, 180.f, false },
		{ 33480.f,  5700.f, 180.f, true },
		{ 33480.f,  7500.f, 180.f, false },
		{ 33480.f,  9300.f, 180.f, true },
		{ 33480.f, 11100.f, 180.f, false },

		// Wohnviertel Nordost: alle Häuser direkt an Seestraße (Y=16000), Nordost-Dorfgasse (Y=21900) oder Nordstraße (Y=32000)!
		{ 17850.f, 17520.f, -90.f, true },
		{ 19650.f, 17520.f, -90.f, false },
		{ 21450.f, 17520.f, -90.f, true },
		{ 26600.f, 17520.f, -90.f, false },
		{ 28400.f, 17520.f, -90.f, true },
		// Südseite Nordost-Dorfgasse (schauen nach NORDEN +90 auf die Gasse!)
		{ 18200.f, 20880.f,  90.f, true },
		{ 20200.f, 20880.f,  90.f, false },
		{ 22200.f, 20880.f,  90.f, true },
		{ 24200.f, 20880.f,  90.f, false },
		{ 26200.f, 20880.f,  90.f, true },
		{ 28200.f, 20880.f,  90.f, false },
		// Nordseite Nordost-Dorfgasse (schauen nach SÜDEN -90 auf die Gasse!)
		{ 18200.f, 22920.f, -90.f, false },
		{ 20200.f, 22920.f, -90.f, true },
		{ 22200.f, 22920.f, -90.f, false },
		{ 24200.f, 22920.f, -90.f, true },
		{ 26200.f, 22920.f, -90.f, false },
		{ 28200.f, 22920.f, -90.f, true },
		// Südseite Nordstraße Ost (schauen nach NORDEN +90 auf die Nordstraße!)
		{ 23800.f, 30480.f,  90.f, true },
		{ 26000.f, 30480.f,  90.f, false },
		{ 28200.f, 30480.f,  90.f, true },
	};
	for (const FHouseLot& Lot : ResidentialLots)
	{
		const float H = Random.FRandRange(450.f, 640.f);
		const FLinearColor WCol = Walls[Random.RandRange(0, 4)];
		const FLinearColor RCol = Roofs[Random.RandRange(0, 2)];
		// Gepflasterter Hof & Zugangsweg bis zur Straße mit echtem Kopfsteinpflaster!
		const FRotator LotRot(0.f, Lot.Yaw, 0.f);
		STBShapes::ApplyMaterial(STBShapes::BoxRot(World, FVector(Lot.X, Lot.Y, -2.f) + LotRot.RotateVector(FVector(150.f, 0.f, 0.f)), FVector(1080.f, 1060.f, 4.f), LotRot, YardStone, false), MatPflaster);
		BuildAlpineHouse(Lot.X, Lot.Y, 740.f, Lot.X == 4660.f ? 820.f : 940.f, H, Lot.Yaw, WCol, RCol, Lot.bBalcony);
	}

	// ------------------------------------------------------------------ 9. BÄUME SAUBER AM DORFRAND, AN DER KIRCHE & IM GRÜNEN (KEIN BAUM MEHR MITTEN AM GEPFLASTERTEN DORFPLATZ!)
	SpawnTree(FVector( 7450.f,  9200.f, 0.f), 1.35f, 2); // Goldener Herbstbaum links im grünen Kirchhof neben dem Kirchturm
	SpawnTree(FVector(11450.f, 10850.f, 0.f), 1.30f, 1); // Herbstbaum hinter dem Friedhof
	SpawnTree(FVector(11950.f,  9200.f, 0.f), 1.22f, 2); // Baum hinter dem Gemeindeamt außerhalb des Dorfplatzes
	SpawnTree(FVector( 4550.f,  7350.f, 0.f), 1.15f, 1); // Baum hinter der Bäckerei im Grünen
	SpawnTree(FVector( 4550.f,  2050.f, 0.f), 1.15f, 2); // Baum hinter dem Wirtshaus im Grünen

	// Steht hinter dem Baum eine Haustür?
	auto BlocksDoor = [&](float X, float RowY)
	{
		for (const FHouseLot& Lot : ResidentialLots)
		{
			if (FMath::Abs(Lot.Y - RowY) < 100.f && FMath::Abs(Lot.X - X) < 380.f)
			{
				return true;
			}
		}
		return false;
	};
	for (float TX = 2000.f; TX <= 30000.f; TX += 2800.f)
	{
		if (FMath::Abs(TX - Mid) < 1100.f || (TX >= 5200.f && TX <= 11800.f))
		{
			continue;
		}
		// Nord-Bäume: Feuerwehr-, Tankstellen- & Werkstatt-Vorplätze 100 % frei lassen!
		if (!(TX >= 13000.f && TX <= 14600.f) && !(TX >= 18400.f && TX <= 20700.f) && !(TX >= 22200.f && TX <= 24200.f))
		{
			if (!BlocksDoor(TX, 1480.f)) SpawnTree(FVector(TX, 740.f, 0.f), 0.98f, static_cast<int32>(TX / 2800.f) % 4);
		}
		// Süd-Bäume: Salon Nicole, Pfandleihe/Gemeindeamt/Arzt & Autohaus-Verkaufsplatz 100 % frei lassen!
		const float SX = TX + 700.f;
		if (!(SX >= 3000.f && SX <= 4300.f) && !(SX >= 5100.f && SX <= 12500.f) && !(SX >= 21800.f && SX <= 24600.f))
		{
			if (!BlocksDoor(SX, -1480.f)) SpawnTree(FVector(SX, -760.f, 0.f), 1.02f, (static_cast<int32>(TX / 2800.f) + 2) % 4);
		}
	}
	const FVector ParkTrees[] = {
		// Uferkranz um den riesigen Bad-Radau-See
		FVector(1400.f, 19400.f, 0.f), FVector(1250.f, 24000.f, 0.f), FVector(1650.f, 28800.f, 0.f),
		FVector(4600.f, 29800.f, 0.f), FVector(8600.f, 29900.f, 0.f), FVector(12400.f, 28800.f, 0.f),
		FVector(14000.f, 20600.f, 0.f), FVector(9400.f, 18200.f, 0.f), FVector(4400.f, 18400.f, 0.f),
		// Rund um Therme, Sägewerk, Schule & Wiesen
		FVector(17200.f, 5200.f, 0.f), FVector(17400.f, 10200.f, 0.f), FVector(22600.f, 10400.f, 0.f),
		FVector(25200.f, 12800.f, 0.f), FVector(17400.f, 26800.f, 0.f), FVector(21600.f, 26800.f, 0.f),
		FVector(29800.f, 18400.f, 0.f), FVector(29600.f, 26200.f, 0.f),
		FVector(-1200.f, -1200.f, 0.f), FVector(-3500.f, -2600.f, 0.f), FVector(-3200.f, 2400.f, 0.f),
	};
	for (int32 t = 0; t < static_cast<int32>(UE_ARRAY_COUNT(ParkTrees)); ++t)
	{
		SpawnTree(ParkTrees[t], 1.25f + (t % 3) * 0.22f, t % 4);
	}

	// ------------------------------------------------------------------ 9B. ALPENFLUSS, 3 STEIN-BOGENBRÜCKEN & BEFAHRBARE BERG-SERPENTINE (EXAKT WIE AM INTRO-BILD!)
	{
		const FLinearColor RiverBank(0.58f, 0.54f, 0.42f);
		const FLinearColor BridgeStone(0.68f, 0.65f, 0.58f);
		const FLinearColor BridgeDark(0.42f, 0.40f, 0.36f);
		const FLinearColor GuardWhite(0.92f, 0.92f, 0.90f);
		const FLinearColor GuardRed(0.84f, 0.12f, 0.08f);

		// Funkelnder Fluss-Abfluss vom Bad-Radau-See (NW) unter den Steinbrücken hindurch Richtung Bergtal (Ost)
		// 1) Zulauf vom See-Südostufer (12400, 19800) südwärts unter Seebrücke (Y=16000) zum Flusslauf (Y=14200)
		STBShapes::Box(World, FVector(13200.f, 17000.f, -9.f), FVector(2150.f, 5800.f, 6.f), RiverBank, false);
		STBShapes::ApplyMaterial(STBShapes::Box(World, FVector(13200.f, 17000.f, -6.f), FVector(1750.f, 5800.f, 6.f), WaterBlue, false), MatWasser);
		// 2) Hauptfluss ostwärts entlang Y=14200 (hinter Kirche & Therme, unter Kirchbrücke X=16000 & Bergbrücke X=32000!)
		STBShapes::Box(World, FVector(25400.f, 14200.f, -9.f), FVector(26200.f, 2150.f, 6.f), RiverBank, false);
		STBShapes::ApplyMaterial(STBShapes::Box(World, FVector(25400.f, 14200.f, -6.f), FVector(26200.f, 1750.f, 6.f), WaterBlue, false), MatWasser);
		STBShapes::ApplyMaterial(STBShapes::Box(World, FVector(25400.f, 14200.f, -5.f), FVector(25800.f, 1020.f, 4.f), FLinearColor(0.05f, 0.36f, 0.64f), false), MatWasser);

		// Hilfsfunktion: echte 3D-Stein-Bogenbrücke über den Fluss (wie im Intro-Foto!)
		auto SpawnStoneBridge = [&](const FVector& Center, float Length, float Width, float Yaw)
		{
			const FRotator Rot(0.f, Yaw, 0.f);
			auto Put = [&](const FVector& Off, const FVector& Sz, const FLinearColor& C)
			{
				STBShapes::BoxRot(World, Center + Rot.RotateVector(Off), Sz, Rot, C, false);
			};
			// Brücken-Fahrbahn + seitliche Steinbrüstungen + Pfeiler
			Put(FVector(0.f, 0.f, 2.f), FVector(Length, Width + 90.f, 12.f), Road);
			for (const float SideY : { -(Width * 0.5f + 38.f), (Width * 0.5f + 38.f) })
			{
				Put(FVector(0.f, SideY, 58.f), FVector(Length + 120.f, 52.f, 112.f), BridgeStone);
				Put(FVector(0.f, SideY, 118.f), FVector(Length + 140.f, 68.f, 18.f), CurbCol);
				// Brücken-Steinpfosten & Laternen + Bogenpfeiler im Wasser
				for (const float PX : { -Length * 0.45f, -Length * 0.16f, Length * 0.16f, Length * 0.45f })
				{
					Put(FVector(PX, SideY, 72.f), FVector(84.f, 84.f, 152.f), BridgeDark);
				}
			}
			// Brückenbögen / Widerlager an beiden Ufern
			Put(FVector(-Length * 0.46f, 0.f, -24.f), FVector(220.f, Width + 140.f, 58.f), BridgeDark);
			Put(FVector( Length * 0.46f, 0.f, -24.f), FVector(220.f, Width + 140.f, 58.f), BridgeDark);
		};

		// Die 3 Steinbrücken: Seebrücke (Seestraße), Kirchbrücke (Kirchstraße) & Bergbrücke (Oststraße vor der Serpentine!)
		SpawnStoneBridge(FVector(13200.f, 16000.f, 0.f), 2200.f, 840.f, 0.f);
		SpawnStoneBridge(FVector(16000.f, 14200.f, 0.f), 2200.f, 840.f, 90.f);
		SpawnStoneBridge(FVector(32000.f, 14200.f, 0.f), 2200.f, 920.f, 90.f);

		// DIE ECHTE BEFAHRBARE ALPEN-SERPENTINE (3D-Passstraße mit Stützmauern, Leitplanken & Kehren wie am Foto!)
		const TArray<FVector>& RoadPts = STBShapes::GetMountainRoadPoints();
		const float RoadWidth = 1240.f;
		// Natursteinmauern unter beiden Straßenrändern: eine durchgehende Fläche, Oberkante folgt der Steigung
		for (const float SideS : { -1.f, 1.f })
		{
			TArray<FVector> Edge;
			for (int32 i = 0; i < RoadPts.Num(); ++i)
			{
				const FVector Along = RoadPts[FMath::Min(i + 1, RoadPts.Num() - 1)] - RoadPts[FMath::Max(i - 1, 0)];
				const FVector Right = FRotationMatrix(FRotator(0.f, Along.Rotation().Yaw, 0.f)).GetUnitAxis(EAxis::Y);
				Edge.Add(RoadPts[i] + Right * (SideS * (RoadWidth * 0.5f + 45.f)) - FVector(0.f, 0.f, 14.f));
			}
			SpawnStoneWall(World, Edge, -220.f);
		}
		for (int32 i = 0; i < RoadPts.Num() - 1; ++i)
		{
			const FVector& A = RoadPts[i];
			const FVector& B = RoadPts[i + 1];
			const FVector Dir = B - A;
			const float SegLen = static_cast<float>(Dir.Size());
			if (SegLen < 5.f)
			{
				continue;
			}
			const FVector MidPt = (A + B) * 0.5f;
			const FRotator SegRot = Dir.Rotation();
			const FVector RightVec = FRotationMatrix(SegRot).GetUnitAxis(EAxis::Y);

			// Schräge Asphalt-Fahrbahn (mit leichtem Überlapp für nahtlose Kurven!)
			STBShapes::BoxRot(World, MidPt - FVector(0.f, 0.f, 16.f), FVector(SegLen + 120.f, RoadWidth, 32.f), SegRot, Road, false);
			// Weiße Randlinien & gestrichelte Mittellinie
			STBShapes::BoxRot(World, MidPt + RightVec * (RoadWidth * 0.44f) + FVector(0.f, 0.f, 1.f), FVector(SegLen + 40.f, 18.f, 4.f), SegRot, StripeCol, false);
			STBShapes::BoxRot(World, MidPt - RightVec * (RoadWidth * 0.44f) + FVector(0.f, 0.f, 1.f), FVector(SegLen + 40.f, 18.f, 4.f), SegRot, StripeCol, false);
			if (i % 2 == 0)
			{
				STBShapes::BoxRot(World, MidPt + FVector(0.f, 0.f, 1.5f), FVector(SegLen * 0.55f, 20.f, 4.f), SegRot, StripeCol, false);
			}
			// Alpen-Leitplanken & rot-weiße Begrenzungspfosten an beiden Seiten der Serpentine
			if (i >= 4)
			{
				for (const float SideS : { -1.f, 1.f })
				{
					const FVector EdgePt = MidPt + RightVec * (SideS * (RoadWidth * 0.5f + 22.f));
					STBShapes::BoxRot(World, EdgePt + FVector(0.f, 0.f, 52.f), FVector(SegLen + 60.f, 18.f, 22.f), SegRot, GuardWhite, false);
					if (i % 3 == 0)
					{
						STBShapes::Box(World, EdgePt + FVector(0.f, 0.f, 44.f), FVector(22.f, 22.f, 92.f), (i % 6 == 0) ? GuardRed : GuardWhite, false);
					}
				}
			}
		}

		// GIPFEL-PANORAMAPLATZ, WENDESCHLEIFE & BERGGASTHOF RADAU AUF Z = 2400 (Aussicht über ganz Bad Radau!)
		const FVector Summit = STBShapes::GetMountainSummit();
		const float SummitDia = STBShapes::GetMountainSummitRadius() * 2.f;
		// Massiver sanft gerundeter Alpen-Bergsockel unter dem Gipfelplateau (keine spitzen Kegel!)
		AddMound(FVector2D(Summit.X + 400.f, Summit.Y + 400.f), 11500.f, 3400.f, false);
		STBShapes::Cylinder(World, FVector(Summit.X, Summit.Y, Summit.Z * 0.5f - 20.f), FVector(SummitDia + 340.f, SummitDia + 340.f, Summit.Z), BridgeDark, false);
		TArray<FVector> Ring;
		for (int32 i = 0; i <= 96; ++i)
		{
			const float Angle = (i % 96) / 96.f * 2.f * PI;
			Ring.Add(FVector(Summit.X, Summit.Y, Summit.Z - 24.f) + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * (SummitDia * 0.5f + 182.f));
		}
		SpawnStoneWall(World, Ring, -220.f);
		STBShapes::Cylinder(World, Summit - FVector(0.f, 0.f, 16.f), FVector(SummitDia, SummitDia, 32.f), Road, false);
		STBShapes::Cylinder(World, Summit - FVector(0.f, 0.f, 12.f), FVector(SummitDia - 420.f, SummitDia - 420.f, 26.f), PlazaBase, false);

		// Hölzerne Aussichtsplattform Richtung Dorfplatz & See (Südwest-Kante des Plateaus)
		const FVector DeckAt = Summit + FVector(-1500.f, -1350.f, 0.f);
		STBShapes::BoxRot(World, DeckAt + FVector(0.f, 0.f, 10.f), FVector(920.f, 480.f, 20.f), FRotator(0.f, 45.f, 0.f), TimberCol, false);
		SpawnBench(DeckAt + FVector(120.f, 120.f, 20.f), 225.f);
		// Großes hölzernes Gipfelkreuz neben der Aussichtsplattform!
		const FVector CrossAt = Summit + FVector(-1850.f, 650.f, 0.f);
		STBShapes::Box(World, CrossAt + FVector(0.f, 0.f, 280.f), FVector(42.f, 42.f, 560.f), TimberCol, false);
		STBShapes::Box(World, CrossAt + FVector(0.f, 0.f, 440.f), FVector(42.f, 240.f, 38.f), TimberCol, false);

		// Gemütlicher Berggasthof oben am Bergpass (Nordost-Seite des Gipfelplateaus, freie Wendeschleife davor!)
		const FVector HutAt = Summit + FVector(1450.f, 1450.f, 0.f);
		if (!SpawnTownMesh(TEXT("Berggasthof"), HutAt, -135.f, 980.f, 1420.f, 620.f, 0, true))
		{
			STBShapes::BoxRot(World, HutAt + FVector(0.f, 0.f, 220.f), FVector(960.f, 1380.f, 440.f), FRotator(0.f, -135.f, 0.f), FLinearColor(0.46f, 0.25f, 0.09f), false);
			STBShapes::BoxRot(World, HutAt + FVector(-220.f, 220.f, 520.f), FVector(760.f, 1540.f, 32.f), FRotator(-28.f, -135.f, 0.f), Roofs[0], false);
			STBShapes::BoxRot(World, HutAt + FVector( 220.f, -220.f, 520.f), FVector(760.f, 1540.f, 32.f), FRotator(28.f, -135.f, 0.f), Roofs[0], false);
			SpawnTownSign(HutAt + FVector(-360.f, -360.f, 360.f), -135.f, TEXT("BERGGASTHOF RADAU"), 76.f, FColor::White);
		}
		SpawnParasol(HutAt + FVector(-680.f, -450.f, 0.f), FLinearColor(0.86f, 0.20f, 0.10f), true);
		SpawnParasol(HutAt + FVector(-450.f, -680.f, 0.f), FLinearColor(0.94f, 0.88f, 0.72f), true);

		// Hoch aufragender bewaldeter & felsiger Alpen-Berghang unterhalb und hinter der 48m-Serpentine!
		struct FSlopeMound { float X; float Y; float Base; float H; bool bRock; };
		const FSlopeMound Mounds[] = {
			{ 38200.f, 19800.f,  7200.f,  680.f, false },
			{ 37600.f, 24400.f,  8400.f, 1680.f, false },
			{ 38600.f, 29400.f,  9800.f, 2850.f, false },
			{ 38000.f, 34200.f, 11200.f, 3950.f, false },
			{ 45800.f, 22500.f, 12800.f, 6400.f, true  },
			{ 46500.f, 30500.f, 14600.f, 8800.f, true  },
			{ 45500.f, 39800.f, 16200.f, 11200.f, true },
		};
		for (const FSlopeMound& M : Mounds)
		{
			AddMound(FVector2D(M.X, M.Y), M.Base * 0.82f, M.H * (M.bRock ? 0.95f : 0.8f), M.bRock);
		}

		// Herbst- & Nadelwald eng entlang der Serpentinen-Kehren (immer sauber abseits der Asphalt-Fahrbahn!)
		for (int32 i = 6; i < RoadPts.Num() - 6; i += 4)
		{
			const FVector& P = RoadPts[i];
			const FVector Dir = (RoadPts[i + 1] - RoadPts[i - 1]).GetSafeNormal();
			const FVector RightV = FRotationMatrix(Dir.Rotation()).GetUnitAxis(EAxis::Y);
			for (const float SideS : { -1.f, 1.f })
			{
				const FVector TreeBase = P + RightV * (SideS * 1050.f);
				float CheckZ = 0.f;
				if (!STBShapes::SampleRoadElevation(FVector2D(static_cast<float>(TreeBase.X), static_cast<float>(TreeBase.Y)), CheckZ, 180.f))
				{
					SpawnTree(FVector(TreeBase.X, TreeBase.Y, FMath::Max(0.f, static_cast<float>(P.Z) - 90.f)), 1.30f + (i % 3) * 0.22f, (i + (SideS > 0.f ? 1 : 0)) % 4);
				}
			}
		}
	}

	// ------------------------------------------------------------------ 10. GEZACKTE, GESCHICHTETE ALPEN-BERGKETTEN RUND UMS TAL
	BuildMountains();

	// ------------------------------------------------------------------ 11. BUSHALTESTELLEN (INKL. AUSSICHT BERGPASS OBEN AUF DER SERPENTINE!) & STRASSENLATERNEN
	Stops = {
		{ TEXT("Hauptplatz"), FVector(8850.f, 0.f, 0.f) },
		{ TEXT("Wirtshaus"), FVector(Side, Mid, 0.f) },
		{ TEXT("Schule"), FVector(Mid, Side, 0.f) },
		{ TEXT("Gewerbegebiet"), FVector(0.f, Mid, 0.f) },
		{ TEXT("Aussicht Bergpass"), STBShapes::GetMountainSummit() },
	};
	// Alle 5 Bushaltestellen stehen exakt am Straßenrand mit der offenen Warteseite STRAIGHT ZUR STRASSE gewandt!
	for (int32 i = 0; i < Stops.Num(); ++i)
	{
		const FVector ShelterOff[5] = {
			FVector(0.f,  620.f, 0.f), // 0 Hauptplatz (Nordseite Y=0 -> schaut nach Süden -Y zur Straße!)
			FVector(620.f,  0.f, 0.f), // 1 Wirtshaus  (Ostseite X=32000 -> schaut nach Westen -X zur Straße!)
			FVector(0.f,  620.f, 0.f), // 2 Schule     (Nordseite Y=32000 -> schaut nach Süden -Y zur Straße!)
			FVector(-620.f, 0.f, 0.f), // 3 Gewerbe    (Westseite X=0 -> schaut nach Osten +X zur Straße!)
			FVector(0.f,  620.f, 0.f)  // 4 Bergpass   (Nordseite Gipfel -> schaut nach Süden -Y zur Wendeschleife!)
		};
		// 3D-Haltestelle (167x190) hat ihre offene Wartebank auf -X -> +90° = -Y (Süd), 0° = -X (West), 180° = +X (Ost) -> IMMER offen zur Straße!
		const float ShelterYaws[5] = { 90.f, 0.f, 90.f, 180.f, 90.f };
		const FVector ShelterBase = Stops[i].Location + ShelterOff[i];
		const float ShelterYaw = ShelterYaws[i];
		if (!SpawnPropMesh(TEXT("Haltestelle"), ShelterBase, ShelterYaw, 290.f, i))
		{
			const FVector Sign = ShelterBase + FVector(0.f, 0.f, 150.f);
			STBShapes::Cylinder(World, Sign, FVector(16.f, 16.f, 300.f), FLinearColor(0.3f, 0.3f, 0.32f), false);
			STBShapes::Box(World, Sign + FVector(0.f, 0.f, 170.f), FVector(84.f, 84.f, 62.f), FLinearColor(0.95f, 0.72f, 0.04f), false);
		}
		AddSolid(ShelterBase, -120.f, -120.f, 120.f, 120.f);
		AddWaiting(i, 2);
	}

	const FLinearColor PoleColor(0.14f, 0.15f, 0.17f);
	const FLinearColor BulbOff(0.45f, 0.45f, 0.42f);
	for (float P = 2400.f; P <= Side - 2400.f; P += 3600.f)
	{
		if (FMath::Abs(P - Mid) < 1000.f)
		{
			continue;
		}
		const FVector LampSpots[4] = {
			FVector(P, 500.f, 0.f),
			FVector(P, Side - 500.f, 0.f),
			FVector(500.f, P, 0.f),
			FVector(Side - 500.f, P, 0.f)
		};
		for (const FVector& Base : LampSpots)
		{
			STBShapes::Cylinder(World, Base + FVector(0.f, 0.f, 210.f), FVector(16.f, 16.f, 420.f), PoleColor, false);
			StreetLampBulbs.Add(STBShapes::Sphere(World, Base + FVector(0.f, 0.f, 430.f), FVector(46.f, 46.f, 34.f), BulbOff, false));
		}
	}
	// Altstadt-Laternen auf dem großen Dorfplatz (mit echtem warmen Abend-Lichtkegel ohne Schatten-Last!)
	for (const FVector& PLamp : {
		FVector(6850.f, 3250.f, 0.f), FVector(10350.f, 3250.f, 0.f),
		FVector(6850.f, 6550.f, 0.f), FVector(10350.f, 6550.f, 0.f),
		FVector(8420.f, 7750.f, 0.f), FVector(5900.f, 1750.f, 0.f),
		FVector(11520.f, 1500.f, 0.f) })
	{
		STBShapes::Cylinder(World, PLamp + FVector(0.f, 0.f, 195.f), FVector(16.f, 16.f, 390.f), PoleColor, false);
		// Altstadt-Laterne: Sockel, Ringe, Glaskasten mit Streben und spitzes Dach
		STBShapes::Cylinder(World, PLamp + FVector(0.f, 0.f, 30.f), FVector(44.f, 44.f, 60.f), PoleColor, false);
		STBShapes::Cylinder(World, PLamp + FVector(0.f, 0.f, 68.f), FVector(32.f, 32.f, 16.f), PoleColor, false);
		STBShapes::Cylinder(World, PLamp + FVector(0.f, 0.f, 372.f), FVector(54.f, 54.f, 8.f), PoleColor, false);
		AActor* BulbActor = STBShapes::Box(World, PLamp + FVector(0.f, 0.f, 400.f), FVector(34.f, 34.f, 48.f), BulbOff, false);
		for (const FVector& Corner : { FVector(-19.f, -19.f, 400.f), FVector(19.f, -19.f, 400.f), FVector(-19.f, 19.f, 400.f), FVector(19.f, 19.f, 400.f) })
		{
			STBShapes::Box(World, PLamp + Corner, FVector(4.f, 4.f, 50.f), PoleColor, false);
		}
		STBShapes::Cone(World, PLamp + FVector(0.f, 0.f, 440.f), FVector(72.f, 72.f, 34.f), PoleColor, false);
		STBShapes::Sphere(World, PLamp + FVector(0.f, 0.f, 462.f), FVector(10.f, 10.f, 14.f), PoleColor, false);
		StreetLampBulbs.Add(BulbActor);
		if (BulbActor)
		{
			if (UPointLightComponent* LampLight = NewObject<UPointLightComponent>(BulbActor))
			{
				LampLight->SetupAttachment(BulbActor->GetRootComponent());
				LampLight->SetRelativeLocation(FVector(0.f, 0.f, -25.f));
				LampLight->SetLightColor(FLinearColor(1.0f, 0.78f, 0.38f));
				LampLight->SetAttenuationRadius(2400.f);
				LampLight->SetIntensity(0.f);
				LampLight->SetCastShadows(false);
				LampLight->RegisterComponent();
				TownLampLights.Add(LampLight);
			}
		}
	}
}

// ------------------------------------------------------------------ Komplett ausgestalteter 3D-Fahrzeug-Innenraum (Boden, Spritzwand, Armaturenbrett, Tacho, Lenkrad, Sitze, Rückbank, Dachhimmel & klares Glas!)
void ASTBGameMode::AddVehicleInterior(TArray<TWeakObjectPtr<AActor>>& OutParts, TArray<FVector>& OutOffsets, TArray<float>& OutYawOffsets, int32 Kind)
{
	UWorld* World = GetWorld();
	if (!World || Kind == 1) // Offener Traktor hat schon seinen echten 3D-Sitz & 3D-Lenkrad im Modell!
	{
		return;
	}
	const FLinearColor FloorDark(0.04f, 0.04f, 0.045f);
	const FLinearColor DashCharcoal(0.07f, 0.075f, 0.085f);
	const FLinearColor TrimMid(0.11f, 0.11f, 0.12f);
	const FLinearColor RoofLiner(0.24f, 0.23f, 0.21f);
	const FLinearColor SeatLeather = (Kind == 7) ? FLinearColor(0.14f, 0.09f, 0.06f) : (Kind == 6) ? FLinearColor(0.32f, 0.08f, 0.08f) : FLinearColor(0.22f, 0.13f, 0.08f);
	const FLinearColor GaugeGlow(0.08f, 0.34f, 0.42f);
	const FLinearColor SteerBlack(0.02f, 0.02f, 0.025f);
	const TCHAR* GlassMat = TEXT("/Game/Umgebung/M_STBCarGlass.M_STBCarGlass");

	auto PutBox = [&](const FVector& Off, const FVector& Sz, const FLinearColor& Col, const FRotator& LocalR = FRotator::ZeroRotator, const TCHAR* MatP = nullptr)
	{
		AActor* A = STBShapes::BoxRot(World, FVector(0.f, 0.f, -3000.f), Sz, LocalR, Col, false);
		if (MatP && A) { STBShapes::ApplyMaterial(A, MatP); }
		OutParts.Add(A);
		OutOffsets.Add(Off);
		OutYawOffsets.Add(static_cast<float>(LocalR.Yaw));
	};
	auto PutCyl = [&](const FVector& Off, const FVector& Sz, const FLinearColor& Col, const FRotator& LocalR = FRotator::ZeroRotator)
	{
		AActor* A = STBShapes::Cylinder(World, FVector(0.f, 0.f, -3000.f), Sz, Col, false, LocalR);
		OutParts.Add(A);
		OutOffsets.Add(Off);
		OutYawOffsets.Add(static_cast<float>(LocalR.Yaw));
	};

	// Exakte, garantiert im Innenraum versenkte Kabinen-Geometrie je Fahrzeugtyp (ragt NIEMALS durch Dach, Türen oder Fenster nach außen!)
	const bool bIsSedan = (Kind == 0 || Kind == 3 || Kind == 4 || Kind == 7);
	float CabMinX = -46.f, CabMaxX = 44.f, CabW = 86.f, FloorZ = 34.f, DashZ = 64.f, RoofZ = 98.f, SeatX = 2.f, SeatY = -24.f, SeatZ = 54.f;
	if (Kind == 7) // Schwarze Chef-Limousine (flach & schmal — alles strikt unter Dachhöhe 112 cm!)
	{
		CabMinX = -56.f; CabMaxX = 46.f; CabW = 90.f; FloorZ = 28.f; DashZ = 56.f; RoofZ = 90.f; SeatX = 4.f; SeatY = -24.f; SeatZ = 48.f;
	}
	else if (Kind == 2) // Lieferwagen (geräumige Frontkabine + Laderaum-Trennwand sauber im Innenraum!)
	{
		CabMinX = -60.f; CabMaxX = 122.f; CabW = 122.f; FloorZ = 56.f; DashZ = 102.f; RoofZ = 164.f; SeatX = 76.f; SeatY = -34.f; SeatZ = 92.f;
	}
	else if (Kind == 5 || Kind == 8) // LKW / Feuerwehr (hohes Fahrerhaus vorne)
	{
		CabMinX = 82.f; CabMaxX = 198.f; CabW = 136.f; FloorZ = 82.f; DashZ = 134.f; RoofZ = 204.f; SeatX = 138.f; SeatY = -36.f; SeatZ = 124.f;
	}
	else if (Kind == 9) // Abschleppwagen
	{
		CabMinX = 32.f; CabMaxX = 152.f; CabW = 132.f; FloorZ = 84.f; DashZ = 136.f; RoofZ = 206.f; SeatX = 88.f; SeatY = -34.f; SeatZ = 126.f;
	}
	else if (Kind == 6) // Bus / Reisebus (langer Fahrgastraum mit Sitzreihen!)
	{
		CabMinX = -245.f; CabMaxX = 265.f; CabW = 156.f; FloorZ = 82.f; DashZ = 132.f; RoofZ = 208.f; SeatX = 204.f; SeatY = -44.f; SeatZ = 120.f;
	}

	const float CabMidX = 0.5f * (CabMinX + CabMaxX);
	const float CabLen  = CabMaxX - CabMinX;
	const float CabH    = RoofZ - FloorZ;

	// 1) Blickdichte dunkle Bodenwanne, Spritzwand vorne & niedrige Seitenwangen (versperrt jeden Blick auf die Straße, ragt niemals außen raus!)
	PutBox(FVector(CabMidX, 0.f, FloorZ),                                 FVector(CabLen, CabW, 8.f),                 FloorDark);
	PutBox(FVector(CabMaxX - 4.f, 0.f, FloorZ + (DashZ - FloorZ) * 0.5f), FVector(8.f, CabW - 4.f, DashZ - FloorZ),   FloorDark);
	PutBox(FVector(CabMidX, -CabW * 0.46f, FloorZ + (DashZ - FloorZ) * 0.42f), FVector(CabLen - 10.f, 5.f, (DashZ - FloorZ) * 0.85f), TrimMid);
	PutBox(FVector(CabMidX,  CabW * 0.46f, FloorZ + (DashZ - FloorZ) * 0.42f), FVector(CabLen - 10.f, 5.f, (DashZ - FloorZ) * 0.85f), TrimMid);
	if (!bIsSedan)
	{
		PutBox(FVector(CabMinX + 4.f, 0.f, FloorZ + CabH * 0.48f),        FVector(8.f, CabW - 6.f, CabH * 0.92f),     TrimMid);
	}

	// 2) Armaturenbrett, Tacho-Einheit, Mittelkonsole & echtes 3D-Lenkrad + Lenksäule!
	const float DashX = CabMaxX - 14.f;
	PutBox(FVector(DashX, 0.f, DashZ),                  FVector(24.f, CabW - 8.f, 18.f),          DashCharcoal);
	PutBox(FVector(DashX - 10.f, SeatY, DashZ + 9.f),   FVector(8.f, 28.f, 9.f),                  GaugeGlow);
	PutBox(FVector(SeatX + 26.f, SeatY, DashZ + 3.f),   FVector(18.f, 5.f, 5.f),                  SteerBlack); // Lenksäule
	PutCyl(FVector(SeatX + 18.f, SeatY, DashZ + 9.f),   FVector(26.f, 26.f, 4.f),                 SteerBlack, FRotator(65.f, 0.f, 0.f));

	// 3) Gepolsterter Fahrer- & Beifahrersitz (inkl. niedriger Rückbank bei PKW/Limo/Polizei & Sitzreihen im Bus!)
	const float SeatW = bIsSedan ? 32.f : 38.f;
	const float BackH = bIsSedan ? 34.f : 44.f;
	for (const float SY : { SeatY, -SeatY })
	{
		PutBox(FVector(SeatX,       SY, SeatZ - 5.f),             FVector(36.f, SeatW, 12.f), SeatLeather);
		PutBox(FVector(SeatX - 16.f, SY, SeatZ + BackH * 0.45f),  FVector(10.f, SeatW, BackH), SeatLeather);
	}
	if (bIsSedan)
	{
		PutBox(FVector(CabMinX + 22.f, 0.f, SeatZ - 5.f),         FVector(34.f, CabW - 14.f, 12.f), SeatLeather);
		PutBox(FVector(CabMinX + 8.f,  0.f, SeatZ + 14.f),        FVector(10.f, CabW - 14.f, 34.f), SeatLeather);
	}
	else if (Kind == 2)
	{
		PutBox(FVector(SeatX - 34.f, 0.f, FloorZ + CabH * 0.48f), FVector(8.f, CabW - 8.f, CabH * 0.90f), TrimMid);
	}
	else if (Kind == 6)
	{
		for (int32 r = 0; r < 4; ++r)
		{
			const float RX = 110.f - r * 102.f;
			PutBox(FVector(RX, -48.f, SeatZ + 16.f), FVector(10.f, 46.f, 48.f), SeatLeather);
			PutBox(FVector(RX,  48.f, SeatZ + 16.f), FVector(10.f, 46.f, 48.f), SeatLeather);
		}
	}
	(void)RoofLiner;
	(void)GlassMat;
}

// ------------------------------------------------------------------ KI-Gegenverkehr (40 lebendige Fahrzeuge mit echten Innenräumen & klar sichtbaren Fahrern!)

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

		// JEDES EINZELNE KI-Fahrzeug bekommt IMMER einen echten 3D-Fahrer in realistischer Erwachsenen-Sitzhöhe (NIEMALS zu klein oder zu tief!)
		const int32 DriverFig = (Car.Figure != Guest) ? Car.Figure : ((SeatY == 0.f) ? Sepp : Walter);
		if (SpawnDriverModel(DriverFig, Car.Parts, Car.Offsets, Car.YawOffsets, FVector(SeatX, SeatY, SeatZ), ModelHeight))
		{
			return;
		}
		AddPart(FVector(SeatX + 26.f, SeatY, SeatZ + 12.f), FVector(6.f, 26.f, 26.f), Dark);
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

	// Kind: 0 PKW, 1 Traktor, 2 Lieferwagen, 3 Polizei, 4 Arzt-Kombi, 5 Langholz-LKW, 6 Überlandbus, 7 Schwarze Limousine, 8 Feuerwehrauto, 9 Abschleppwagen
	int32 VehicleVarIdx = 0;
	auto MakeTrafficVehicle = [&](FSTBTrafficCar& Car, int32 Kind)
	{
		const int32 VarIdx = VehicleVarIdx++;
		// Zuerst echtes 3D-Fahrzeug aus /Game/Fahrzeuge/ suchen; falls vorhanden, ersetzt es den Klotz automatisch!
		const TCHAR* VehKey = Kind == 1 ? TEXT("Traktor")
			: Kind == 2 ? TEXT("Lieferwagen")
			: Kind == 3 ? TEXT("Polizei")
			: Kind == 5 ? TEXT("LKW")
			: Kind == 6 ? ((VarIdx % 2 == 0) ? TEXT("Bus") : TEXT("Reisebus"))
			: Kind == 7 ? TEXT("Limo")
			: Kind == 8 ? TEXT("Feuerwehr")
			: Kind == 9 ? TEXT("Abschleppwagen")
			: TEXT("Auto");
		const float VLen = Kind == 1 ? 275.f : Kind == 2 ? 400.f : Kind == 5 ? 550.f : Kind == 6 ? 670.f : Kind == 7 ? 390.f : Kind == 8 ? 540.f : Kind == 9 ? 490.f : 345.f;
		const float VWid = Kind == 1 ? 160.f : Kind == 2 ? 170.f : Kind == 5 ? 190.f : Kind == 6 ? 210.f : Kind == 7 ? 162.f : Kind == 8 ? 195.f : Kind == 9 ? 185.f : 158.f;
		const float VHgt = Kind == 1 ? 220.f : Kind == 2 ? 205.f : Kind == 5 ? 235.f : Kind == 6 ? 250.f : Kind == 7 ? 148.f : Kind == 8 ? 245.f : Kind == 9 ? 225.f : 152.f;
		bool bLoaded3D = SpawnVehicleMesh(VehKey, Car.Parts, Car.Offsets, Car.YawOffsets, VLen, VWid, VHgt, VarIdx);
		if (!bLoaded3D && (Kind == 4 || Kind == 7))
		{
			bLoaded3D = SpawnVehicleMesh(TEXT("Auto"), Car.Parts, Car.Offsets, Car.YawOffsets, VLen, VWid, VHgt, VarIdx);
		}
		if (bLoaded3D)
		{
			// 1) Vollständigen 3D-Innenraum (Boden, Armaturenbrett, Tacho, Lenkrad, Sitze, Rückbank, Dachhimmel & klares Glas) ins Fahrzeug bauen!
			AddVehicleInterior(Car.Parts, Car.Offsets, Car.YawOffsets, Kind);

			// 2) Echten 3D-Fahrer exakt IM Innenraum auf Augenhöhe hinter der Windschutzscheibe platzieren (Kopf schaut NIEMALS oben aus dem Dach raus!)
			if (Kind == 1)
			{
				// Bauer Sepp sitzt ordentlich AUF dem grünen Traktor-Sitz (Rückenlehne sauber HINTER dem Rücken, Hut sicher unter dem Dach!)
				AddDriverToCar(Car, -30.f, 0.f, 78.f, 148.f);
				// Bauer Sepps Goaß fährt stolz vorne auf der grünen Motorhaube mit (Blick nach vorne +X!)
				if (Car.Figure == Sepp)
				{
					if (USkeletalMesh* GoatMesh = FindAnimalMesh(TEXT("Goass")))
					{
						const FBoxSphereBounds GB = GoatMesh->GetBounds();
						const float GScale = 72.f / FMath::Max(1.f, static_cast<float>(GB.BoxExtent.Z * 2.0));
						const float GMinZ = static_cast<float>(GB.Origin.Z - GB.BoxExtent.Z);
						if (AActor* RideGoat = GetWorld()->SpawnActor<AActor>(AActor::StaticClass(), FVector(0.f, 0.f, -3000.f), FRotator::ZeroRotator))
						{
							UPoseableMeshComponent* GComp = NewObject<UPoseableMeshComponent>(RideGoat);
							GComp->SetMobility(EComponentMobility::Movable);
							GComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
							GComp->SetSkinnedAssetAndUpdate(GoatMesh);
							GComp->SetWorldScale3D(FVector(GScale));
							RideGoat->SetRootComponent(GComp);
							GComp->RegisterComponent();
							Car.Parts.Add(RideGoat);
							Car.Offsets.Add(FVector(78.f, 0.f, 102.f - GMinZ * GScale));
							Car.YawOffsets.Add(-90.f);
						}
					}
				}
			}
			else if (Kind == 6) { AddDriverToCar(Car, 204.f, -44.f, 94.f, 158.f); }
			else if (Kind == 8) { AddDriverToCar(Car, 138.f, -36.f, 94.f, 156.f); }
			else if (Kind == 5) { AddDriverToCar(Car, 138.f, -36.f, 92.f, 156.f); }
			else if (Kind == 9) { AddDriverToCar(Car,  88.f, -34.f, 90.f, 154.f); }
			else if (Kind == 2) { AddDriverToCar(Car,  76.f, -34.f, 54.f, 150.f); }
			else if (Kind == 7) { AddDriverToCar(Car,   4.f, -24.f, 14.f, 132.f); }
			else                { AddDriverToCar(Car,   2.f, -24.f, 22.f, 138.f); }
			return;
		}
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

	// 4 komplett konfliktfreie Rechtsverkehr-Rundkurse auf der 320 x 320 m Karte (Side = 32000, Mid = 16000):
	struct FLoopBounds { float MinX, MaxX, MinY, MaxY; bool bCW; };
	const FLoopBounds Loops[4] = {
		{   210.f, 31790.f,   210.f, 31790.f, false },
		{  -210.f, 32210.f,  -210.f, 32210.f, true  },
		{   210.f, 15790.f,   210.f, 15790.f, false },
		{ 16210.f, 31790.f, 16210.f, 31790.f, false },
	};

	// Sepp fährt immer fest auf Slot 0 mit Traktor + Goaß, Bürgermeisterin Moser fest auf Slot 9 in ihrer schwarzen Limousine!
	struct FVillagerDriver { int32 Fig; const TCHAR* Name; FLinearColor Col; float Spd; int32 Kind; };
	const FVillagerDriver DriverPool[15] = {
		{ Moser,   TEXT("Bürgermeisterin Mosers Limo"), FLinearColor(0.02f, 0.02f, 0.03f), 710.f, 7 },
		{ Hubert,  TEXT("Polizei Hubert"),              FLinearColor(0.82f, 0.84f, 0.88f), 690.f, 3 },
		{ Ferdl,   TEXT("Feuerwehr Bad Radau"),         FLinearColor(0.78f, 0.08f, 0.06f), 660.f, 8 },
		{ Toni,    TEXT("Tonis Abschleppwagen"),        FLinearColor(0.82f, 0.42f, 0.02f), 650.f, 9 },
		{ Kranz,   TEXT("Kranz Limousine"),             FLinearColor(0.02f, 0.02f, 0.03f), 760.f, 7 },
		{ Mario,   TEXT("Marios Flitzer"),              FLinearColor(0.03f, 0.35f, 0.42f), 800.f, 0 },
		{ Leni,    TEXT("Lenis Bäckerbus"),             FLinearColor(0.86f, 0.72f, 0.42f), 640.f, 2 },
		{ Amara,   TEXT("Arzt-Wagen Dr. Amara"),        FLinearColor(0.90f, 0.91f, 0.93f), 740.f, 4 },
		{ Karl,    TEXT("Postler Karls Lieferwagen"),   FLinearColor(0.92f, 0.72f, 0.04f), 610.f, 2 },
		{ Franzi,  TEXT("Franzis Tour-Bus"),            FLinearColor(0.52f, 0.08f, 0.42f), 650.f, 2 },
		{ Walter,  TEXT("Walters Oldtimer"),            FLinearColor(0.55f, 0.42f, 0.25f), 580.f, 0 },
		{ Dominik, TEXT("Dominiks Coupé"),              FLinearColor(0.78f, 0.08f, 0.08f), 820.f, 0 },
		{ Nicole,  TEXT("Nicoles Stadtflitzer"),        FLinearColor(0.65f, 0.08f, 0.35f), 640.f, 0 },
		{ Mehmet,  TEXT("Mehmets Lieferwagen"),         FLinearColor(0.72f, 0.12f, 0.04f), 610.f, 2 },
		{ Pichler, TEXT("Frau Pichlers Kombi"),         FLinearColor(0.22f, 0.24f, 0.28f), 650.f, 0 },
	};

	// 40 lebendige Fahrzeuge auf allen 4 Rechtsverkehr-Rundkursen (ständig reges, gemütliches Dorf-Getümmel auf Haupt-, Kirch- & Seestraße!)
	struct FSlotDef { int32 Loop; int32 Leg; FVector Start; float Yaw; bool bVillagerSlot; FLinearColor FallbackCol; float FallbackSpd; int32 FallbackKind; const TCHAR* FallbackName; };
	const FSlotDef Slots[40] = {
		// Loop 0: Innerer Außenring CCW (Hauptstraße Richtung Osten + Ost/Nord/West)
		{ 0, 0, FVector( 2200.f,   210.f, 0.f),   0.f, true,  FLinearColor(0.06f, 0.34f, 0.06f), 440.f, 1, TEXT("Sepps Traktor") },
		{ 0, 0, FVector( 7400.f,   210.f, 0.f),   0.f, false, FLinearColor(0.14f, 0.34f, 0.56f), 640.f, 0, TEXT("Dorf-PKW") },
		{ 0, 0, FVector(13200.f,   210.f, 0.f),   0.f, false, FLinearColor(0.86f, 0.72f, 0.42f), 610.f, 2, TEXT("Lieferwagen") },
		{ 0, 0, FVector(21200.f,   210.f, 0.f),   0.f, false, FLinearColor(0.18f, 0.34f, 0.16f), 560.f, 5, TEXT("Holz-LKW Sägewerk") },
		{ 0, 0, FVector(27800.f,   210.f, 0.f),   0.f, false, FLinearColor(0.68f, 0.14f, 0.12f), 650.f, 0, TEXT("Alpen-PKW") },
		{ 0, 1, FVector(31790.f,  6400.f, 0.f),  90.f, true,  FLinearColor::Black, 680.f, 0, TEXT("PKW") },
		{ 0, 1, FVector(31790.f, 14600.f, 0.f),  90.f, false, FLinearColor(0.18f, 0.44f, 0.28f), 630.f, 2, TEXT("Handwerker-Bus") },
		{ 0, 1, FVector(31790.f, 22400.f, 0.f),  90.f, false, FLinearColor(0.92f, 0.74f, 0.05f), 620.f, 6, TEXT("Überlandbus Bad Radau") },
		{ 0, 2, FVector(24800.f, 31790.f, 0.f), 180.f, true,  FLinearColor::Black, 680.f, 0, TEXT("PKW") },
		{ 0, 2, FVector(16800.f, 31790.f, 0.f), 180.f, false, FLinearColor(0.32f, 0.34f, 0.38f), 640.f, 0, TEXT("Pendler-PKW") },
		{ 0, 2, FVector( 8400.f, 31790.f, 0.f), 180.f, false, FLinearColor(0.12f, 0.22f, 0.45f), 710.f, 0, TEXT("Kurgast-Limousine") },
		{ 0, 3, FVector(  210.f, 24600.f, 0.f), -90.f, true,  FLinearColor::Black, 680.f, 0, TEXT("PKW") },
		{ 0, 3, FVector(  210.f, 16600.f, 0.f), -90.f, false, FLinearColor(0.84f, 0.48f, 0.12f), 610.f, 2, TEXT("Bäckerei-Lieferant") },
		{ 0, 3, FVector(  210.f,  8600.f, 0.f), -90.f, false, FLinearColor(0.65f, 0.12f, 0.05f), 430.f, 1, TEXT("Bauern-Traktor") },

		// Loop 1: Äußerer Außenring CW (Hauptstraße Richtung Westen + West/Nord/Ost)
		{ 1, 0, FVector(29400.f,  -210.f, 0.f), 180.f, false, FLinearColor(0.22f, 0.36f, 0.52f), 650.f, 0, TEXT("Besucher-PKW") },
		{ 1, 0, FVector(23600.f,  -210.f, 0.f), 180.f, true,  FLinearColor::Black, 690.f, 0, TEXT("PKW") },
		{ 1, 0, FVector(17200.f,  -210.f, 0.f), 180.f, false, FLinearColor(0.08f, 0.44f, 0.52f), 620.f, 6, TEXT("Thermen-Express") },
		{ 1, 0, FVector(10400.f,  -210.f, 0.f), 180.f, true,  FLinearColor::Black, 690.f, 0, TEXT("PKW") }, // Slot 17 = Bürgermeisterin Moser!
		{ 1, 0, FVector( 4200.f,  -210.f, 0.f), 180.f, false, FLinearColor(0.76f, 0.22f, 0.12f), 640.f, 2, TEXT("Dorf-Kurier") },
		{ 1, 3, FVector( -210.f,  5800.f, 0.f),  90.f, true,  FLinearColor::Black, 690.f, 0, TEXT("PKW") },
		{ 1, 3, FVector( -210.f, 13800.f, 0.f),  90.f, false, FLinearColor(0.18f, 0.46f, 0.22f), 630.f, 0, TEXT("Seegast-PKW") },
		{ 1, 3, FVector( -210.f, 21800.f, 0.f),  90.f, true,  FLinearColor::Black, 690.f, 0, TEXT("PKW") },
		{ 1, 2, FVector( 6800.f, 32210.f, 0.f),   0.f, true,  FLinearColor::Black, 690.f, 0, TEXT("PKW") },
		{ 1, 2, FVector(14800.f, 32210.f, 0.f),   0.f, false, FLinearColor(0.55f, 0.42f, 0.24f), 640.f, 0, TEXT("Alpen-Kombi") },
		{ 1, 2, FVector(22800.f, 32210.f, 0.f),   0.f, false, FLinearColor(0.08f, 0.48f, 0.55f), 630.f, 6, TEXT("Therme-Shuttlebus") },
		{ 1, 1, FVector(32210.f, 26400.f, 0.f), -90.f, true,  FLinearColor::Black, 690.f, 0, TEXT("PKW") },
		{ 1, 1, FVector(32210.f, 18200.f, 0.f), -90.f, false, FLinearColor(0.28f, 0.28f, 0.32f), 660.f, 7, TEXT("Kurgast-Limo") },
		{ 1, 1, FVector(32210.f,  9800.f, 0.f), -90.f, false, FLinearColor(0.45f, 0.22f, 0.05f), 550.f, 5, TEXT("Sägewerk-Holztransp.") },

		// Loop 2: Südwest-Stadtviertel CCW (Dorfplatz-, Kirch- & Seestraßen-Runde!)
		{ 2, 0, FVector( 5200.f,   210.f, 0.f),   0.f, false, FLinearColor(0.18f, 0.36f, 0.58f), 620.f, 0, TEXT("Dorfplatz-PKW") },
		{ 2, 0, FVector(10800.f,   210.f, 0.f),   0.f, true,  FLinearColor::Black, 640.f, 0, TEXT("PKW") },
		{ 2, 1, FVector(15790.f,  4600.f, 0.f),  90.f, false, FLinearColor(0.82f, 0.64f, 0.14f), 610.f, 2, TEXT("Markt-Lieferwagen") },
		{ 2, 1, FVector(15790.f, 10800.f, 0.f),  90.f, false, FLinearColor(0.08f, 0.28f, 0.48f), 430.f, 1, TEXT("Landwirt-Traktor") },
		{ 2, 2, FVector(11400.f, 15790.f, 0.f), 180.f, true,  FLinearColor::Black, 640.f, 0, TEXT("PKW") },
		{ 2, 2, FVector( 4800.f, 15790.f, 0.f), 180.f, false, FLinearColor(0.14f, 0.42f, 0.28f), 630.f, 0, TEXT("See-Ausflügler") },
		{ 2, 3, FVector(  210.f, 12400.f, 0.f), -90.f, false, FLinearColor(0.25f, 0.45f, 0.65f), 630.f, 2, TEXT("Lieferdienst") },
		{ 2, 3, FVector(  210.f,  4800.f, 0.f), -90.f, false, FLinearColor(0.62f, 0.16f, 0.14f), 640.f, 0, TEXT("Dorf-Flitzer") },

		// Loop 3: Nordost-Stadtviertel CCW (Therme, Sägewerk, Baumarkt & Schule!)
		{ 3, 0, FVector(22600.f, 16210.f, 0.f),   0.f, true,  FLinearColor::Black, 650.f, 0, TEXT("PKW") },
		{ 3, 1, FVector(31790.f, 27400.f, 0.f),  90.f, false, FLinearColor(0.35f, 0.35f, 0.38f), 650.f, 0, TEXT("Kurgast-Kombi") },
		{ 3, 2, FVector(20400.f, 31790.f, 0.f), 180.f, true,  FLinearColor::Black, 650.f, 0, TEXT("PKW") },
		{ 3, 3, FVector(16210.f, 24200.f, 0.f), -90.f, false, FLinearColor(0.16f, 0.32f, 0.14f), 430.f, 1, TEXT("Forst-Traktor") },
	};

	int32 PoolCursor = (Day * 3) % 15;
	for (int32 s = 0; s < 40; ++s)
	{
		const FSlotDef& S = Slots[s];
		FSTBTrafficCar Car;
		Car.Leg = S.Leg;
		Car.bClockwise = Loops[S.Loop].bCW;
		Car.MinX = Loops[S.Loop].MinX;
		Car.MaxX = Loops[S.Loop].MaxX;
		Car.MinY = Loops[S.Loop].MinY;
		Car.MaxY = Loops[S.Loop].MaxY;
		Car.Pos = S.Start;
		Car.Yaw = S.Yaw;
		Car.VisualYaw = S.Yaw;

		int32 Kind = S.FallbackKind;
		if (s == 0)
		{
			Car.Figure = Sepp;
			Car.Name = TEXT("Sepps Traktor");
			Car.Color = FLinearColor(0.06f, 0.34f, 0.06f);
			Car.BaseSpeed = 440.f;
			Kind = 1;
		}
		else if (s == 17)
		{
			// Bürgermeisterin Moser fährt immer prominent in ihrer schwarzen Limousine die Hauptstraße am Dorfplatz entlang!
			Car.Figure = Moser;
			Car.Name = TEXT("Bürgermeisterin Mosers Limo");
			Car.Color = FLinearColor(0.02f, 0.02f, 0.03f);
			Car.BaseSpeed = 690.f;
			Kind = 7;
		}
		else if (S.bVillagerSlot)
		{
			const FVillagerDriver* PickV = nullptr;
			for (int32 tries = 0; tries < 15; ++tries)
			{
				const FVillagerDriver& Cand = DriverPool[PoolCursor % 15];
				++PoolCursor;
				if (Cand.Fig != Moser)
				{
					PickV = &Cand;
					break;
				}
			}
			const FVillagerDriver& V = PickV ? *PickV : DriverPool[1];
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
		Car.HalfLen = (Kind == 6) ? 340.f : (Kind == 5 || Kind == 8) ? 280.f : (Kind == 9) ? 250.f : (Kind == 2 || Kind == 7) ? 205.f : (Kind == 1) ? 165.f : 175.f;
		Car.Speed = Car.BaseSpeed;
		MakeTrafficVehicle(Car, Kind);
		// Sofort ab Frame 1 sichtbar auf der Fahrbahn platzieren (nicht erst unter der Erde versteckt!)
		const FRotator InitRot(0.f, Car.VisualYaw, 0.f);
		for (int32 p = 0; p < Car.Parts.Num(); ++p)
		{
			if (Car.Parts[p].IsValid())
			{
				const float YawOff = Car.YawOffsets.IsValidIndex(p) ? Car.YawOffsets[p] : 0.f;
				Car.Parts[p]->SetActorLocationAndRotation(Car.Pos + InitRot.RotateVector(Car.Offsets[p]), FRotator(0.f, Car.VisualYaw + YawOff, 0.f));
			}
		}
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

		// Distanz zur nächsten Ecke berechnen, um vor Kurven realistisch abzubremsen
		float DistToCorner = 9999.f;
		if (!Car.bClockwise)
		{
			if (Car.Leg == 0) { DistToCorner = Car.MaxX - static_cast<float>(Car.Pos.X); }
			else if (Car.Leg == 1) { DistToCorner = Car.MaxY - static_cast<float>(Car.Pos.Y); }
			else if (Car.Leg == 2) { DistToCorner = static_cast<float>(Car.Pos.X) - Car.MinX; }
			else { DistToCorner = static_cast<float>(Car.Pos.Y) - Car.MinY; }
		}
		else
		{
			if (Car.Leg == 0) { DistToCorner = static_cast<float>(Car.Pos.X) - Car.MinX; }
			else if (Car.Leg == 3) { DistToCorner = Car.MaxY - static_cast<float>(Car.Pos.Y); }
			else if (Car.Leg == 2) { DistToCorner = Car.MaxX - static_cast<float>(Car.Pos.X); }
			else { DistToCorner = static_cast<float>(Car.Pos.Y) - Car.MinY; }
		}
		float TargetSpeed = Car.BaseSpeed;
		if (DistToCorner < 520.f)
		{
			TargetSpeed = FMath::Min(TargetSpeed, Car.BaseSpeed * 0.48f);
		}

		// Spieler-Fahrzeug/Fußgänger sicher beachten (nie hindurchfahren!)
		const FVector ToPlayer = PlayerLoc - Car.Pos;
		const float DistPlayer = static_cast<float>(ToPlayer.Size2D());
		const float AheadPlayer = static_cast<float>(FVector::DotProduct(ToPlayer, Fwd));
		const float SidePlayer = FMath::Abs(static_cast<float>(FVector::DotProduct(ToPlayer, Right)));
		const float PlayerStopDist = Car.HalfLen + (Phase == 1 ? 370.f : 190.f);
		if (AheadPlayer > 0.f && AheadPlayer < PlayerStopDist + 520.f && SidePlayer < 240.f)
		{
			TargetSpeed = AheadPlayer < PlayerStopDist ? 0.f : FMath::Min(TargetSpeed, Car.BaseSpeed * 0.35f);
			if (AheadPlayer < PlayerStopDist + 140.f && Car.HonkCooldown <= 0.f && Phase == 1)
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

		// Echter Sicherheitsabstand + Kreuzungs-Vorfahrt (niemals ineinander durchfahren!)
		bool bHardBlocked = false;
		for (int32 j = 0; j < TrafficCars.Num(); ++j)
		{
			if (i == j)
			{
				continue;
			}
			const FSTBTrafficCar& Other = TrafficCars[j];
			const FVector ToOther = Other.Pos - Car.Pos;
			const float Dist2D = static_cast<float>(ToOther.Size2D());
			const float MinSep = Car.HalfLen + Other.HalfLen + 190.f;
			if (Dist2D > MinSep + 900.f)
			{
				continue;
			}

			const FVector OtherFwd = FRotator(0.f, Other.Yaw, 0.f).Vector();
			const float DirDot = static_cast<float>(FVector::DotProduct(Fwd, OtherFwd));
			const float AheadOther = static_cast<float>(FVector::DotProduct(ToOther, Fwd));
			const float SideOther = FMath::Abs(static_cast<float>(FVector::DotProduct(ToOther, Right)));

			if (DirDot > 0.65f)
			{
				// Gleiche Fahrtrichtung auf derselben Spur: exakten Folgeabstand halten!
				if (AheadOther > 0.f && SideOther < 200.f)
				{
					if (AheadOther <= MinSep)
					{
						TargetSpeed = 0.f;
						bHardBlocked = true;
					}
					else if (AheadOther < MinSep + 520.f)
					{
						const float Ratio = (AheadOther - MinSep) / 520.f;
						TargetSpeed = FMath::Min(TargetSpeed, FMath::Lerp(0.f, FMath::Min(Car.BaseSpeed, Other.Speed * 0.94f), Ratio));
					}
				}
			}
			else if (FMath::Abs(DirDot) < 0.55f)
			{
				// Kreuzungs- & Einbiegeverkehr: wer näher am Schnittpunkt ist (oder kleinerer Index bei Gleichstand), fährt zuerst!
				const float CrossZone = Car.HalfLen + Other.HalfLen + 460.f;
				if (AheadOther > -80.f && AheadOther < CrossZone && SideOther < Other.HalfLen + 360.f)
				{
					const float OtherAheadMe = static_cast<float>(FVector::DotProduct(-ToOther, OtherFwd));
					const bool bOtherCloser = (OtherAheadMe < AheadOther - 40.f) || (FMath::Abs(OtherAheadMe - AheadOther) <= 40.f && j < i);
					if (bOtherCloser && (Other.Speed > 40.f || Dist2D < MinSep + 120.f))
					{
						TargetSpeed = 0.f;
						if (Dist2D < MinSep + 80.f)
						{
							bHardBlocked = true;
						}
					}
				}
			}
		}

		// Zusammenstoß während der Busfahrt
		if (Phase == 1 && DistPlayer < (Car.HalfLen + 195.f) && Car.HitCooldown <= 0.f && Bus && FMath::Abs(Bus->GetSpeed()) > 160.f)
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

		if (bHardBlocked)
		{
			Car.Speed = 0.f;
		}
		else
		{
			const float Accel = TargetSpeed < Car.Speed ? 1150.f : 560.f;
			Car.Speed = FMath::FInterpConstantTo(Car.Speed, TargetSpeed, Dt, Accel);
		}

		// Finale Anti-Durchfahr-Sicherung: NUR für Fahrzeuge auf derselben Fahrspur (nie Gegenverkehr auf der Nachbarspur 420 cm daneben blockieren!)
		FVector NextPos = Car.Pos + Fwd * Car.Speed * Dt;
		if (Car.Speed > 0.f)
		{
			for (int32 j = 0; j < TrafficCars.Num(); ++j)
			{
				if (i == j) { continue; }
				const FVector DiffJ = TrafficCars[j].Pos - Car.Pos;
				const float AheadJ = static_cast<float>(FVector::DotProduct(DiffJ, Fwd));
				const float SideJ  = FMath::Abs(static_cast<float>(FVector::DotProduct(DiffJ, Right)));
				if (AheadJ <= -40.f || SideJ > 185.f) { continue; }
				const float NowD = static_cast<float>(FVector::Dist2D(Car.Pos, TrafficCars[j].Pos));
				const float NextD = static_cast<float>(FVector::Dist2D(NextPos, TrafficCars[j].Pos));
				const float HardMin = Car.HalfLen + TrafficCars[j].HalfLen + 55.f;
				if (NextD < HardMin && NextD < NowD)
				{
					Car.Speed = 0.f;
					NextPos = Car.Pos;
					break;
				}
			}
		}
		// Anti-Stau-Sicherung: falls ein Auto an einer Kreuzung länger als 4s steht (ohne Spieler davor), sauber anfahren!
		if (Car.Speed < 15.f && !(AheadPlayer > 0.f && AheadPlayer < PlayerStopDist + 100.f && SidePlayer < 240.f))
		{
			Car.StuckTime += Dt;
			if (Car.StuckTime > 4.0f)
			{
				Car.Speed = Car.BaseSpeed * 0.65f;
				NextPos = Car.Pos + Fwd * Car.Speed * Dt;
				Car.StuckTime = 0.f;
			}
		}
		else
		{
			Car.StuckTime = 0.f;
		}
		Car.Pos = NextPos;

		// Fußgänger-Kollision gegen fahrende KI-Autos: Spieler kann niemals durch ein Auto durchlaufen!
		if (ASTBWalker* W = HomeWalker.Get(); W && Phase == 0 && bOutside && !bDrivingPrivateCar)
		{
			const FVector WRel = W->GetActorLocation() - Car.Pos;
			const float WAlong = static_cast<float>(FVector::DotProduct(WRel, Fwd));
			const float WSide  = static_cast<float>(FVector::DotProduct(WRel, Right));
			if (FMath::Abs(WAlong) < Car.HalfLen + 45.f && FMath::Abs(WSide) < 125.f)
			{
				const float PushDir = WSide >= 0.f ? 1.f : -1.f;
				W->SetActorLocation(W->GetActorLocation() + Right * (PushDir * (130.f - FMath::Abs(WSide))));
			}
		}

		// Wegpunkte entlang des jeweiligen Rechtsverkehr-Rundkurses
		if (!Car.bClockwise)
		{
			// CCW: +X (Leg 0) -> +Y (Leg 1) -> -X (Leg 2) -> -Y (Leg 3)
			if (Car.Leg == 0 && Car.Pos.X >= Car.MaxX) { Car.Pos.X = Car.MaxX; Car.Leg = 1; Car.Yaw = 90.f; }
			else if (Car.Leg == 1 && Car.Pos.Y >= Car.MaxY) { Car.Pos.Y = Car.MaxY; Car.Leg = 2; Car.Yaw = 180.f; }
			else if (Car.Leg == 2 && Car.Pos.X <= Car.MinX) { Car.Pos.X = Car.MinX; Car.Leg = 3; Car.Yaw = -90.f; }
			else if (Car.Leg == 3 && Car.Pos.Y <= Car.MinY) { Car.Pos.Y = Car.MinY; Car.Leg = 0; Car.Yaw = 0.f; }
		}
		else
		{
			// CW: -X (Leg 0) -> +Y (Leg 3) -> +X (Leg 2) -> -Y (Leg 1)
			if (Car.Leg == 0 && Car.Pos.X <= Car.MinX) { Car.Pos.X = Car.MinX; Car.Leg = 3; Car.Yaw = 90.f; }
			else if (Car.Leg == 3 && Car.Pos.Y >= Car.MaxY) { Car.Pos.Y = Car.MaxY; Car.Leg = 2; Car.Yaw = 0.f; }
			else if (Car.Leg == 2 && Car.Pos.X >= Car.MaxX) { Car.Pos.X = Car.MaxX; Car.Leg = 1; Car.Yaw = -90.f; }
			else if (Car.Leg == 1 && Car.Pos.Y <= Car.MinY) { Car.Pos.Y = Car.MinY; Car.Leg = 0; Car.Yaw = 180.f; }
		}

		// Sanftes Lenken um Kurven (kein ruckartiges 90-Grad-Umklappen!)
		Car.VisualYaw = FMath::FixedTurn(Car.VisualYaw, Car.Yaw, 230.f * Dt);

		const FRotator NowRot(0.f, Car.VisualYaw, 0.f);
		for (int32 p = 0; p < Car.Parts.Num(); ++p)
		{
			if (Car.Parts[p].IsValid())
			{
				const float PartYaw = Car.VisualYaw + (Car.YawOffsets.IsValidIndex(p) ? Car.YawOffsets[p] : 0.f);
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

// ------------------------------------------------------------------ Fließender Tag-Nacht-Zyklus, warmes Fenster-Abendlicht & Wetter

void ASTBGameMode::UpdateDayNight(float DeltaSeconds, APlayerController* PC, ASTBBus* Bus)
{
	// Schnell-Testtasten im Spiel: F7 spult +2 Stunden vor, F6 wechselt das Wetter sofort! (F8 ist in Unreal Editor für Kamera-Ausstieg belegt)
	if (PC && !IsMenu())
	{
		if (PC->WasInputKeyJustPressed(EKeys::F7))
		{
			WorldClockHours = FMath::Fmod(WorldClockHours + 2.0f, 24.0f);
			const int32 H = FMath::FloorToInt(WorldClockHours);
			const int32 M = FMath::FloorToInt((WorldClockHours - H) * 60.f);
			Tell(FString::Printf(TEXT("Uhrzeit: %02d:%02d Uhr  (F7: +2 Std. | F6: Wetter)"), H, M), FColor::Cyan);
		}
		if (PC->WasInputKeyJustPressed(EKeys::F6))
		{
			DailyWeather = (DailyWeather + 1) % 4;
			RefreshWinterProps();
			Tell(FString::Printf(TEXT("Wetter gewechselt: %s  (F6 zum Wechseln)"), WeatherName()), FColor::Cyan);
		}
	}

	// Sanfter Zeitfluss während des Spielens (~1 Spielstunde in 45 Sekunden)
	if (!IsMenu())
	{
		WorldClockHours = FMath::Fmod(WorldClockHours + DeltaSeconds / 45.f, 24.f);
	}

	// Sonnenhöhe & Richtung (06:00 Aufgang im Osten -> 13:00 Höchststand -> 20:00 Untergang im Westen)
	const float DayPhase = FMath::Clamp((WorldClockHours - 6.0f) / 14.0f, 0.f, 1.f);
	const float SunArc = FMath::Sin(DayPhase * PI);
	const bool bSunUp = (WorldClockHours >= 5.75f && WorldClockHours <= 20.25f);
	const float SunPitch = bSunUp ? FMath::Lerp(-6.f, -56.f, SunArc) : -38.f;
	const float SunYaw = bSunUp ? FMath::Lerp(-70.f, 125.f, DayPhase) : 40.f;

	// Sanfter Nacht-Faktor (0 = voller Tag, 1 = tiefe Nacht; fließender Übergang bei Dämmerung 18:15..20:30 und 05:30..07:15)
	float TargetNight = 0.f;
	if (WorldClockHours >= 20.5f || WorldClockHours < 5.5f)
	{
		TargetNight = 1.f;
	}
	else if (WorldClockHours >= 18.0f)
	{
		TargetNight = FMath::SmoothStep(18.0f, 20.5f, WorldClockHours);
	}
	else if (WorldClockHours < 7.5f)
	{
		TargetNight = 1.f - FMath::SmoothStep(5.5f, 7.5f, WorldClockHours);
	}
	CurrentNightFactor = FMath::FInterpTo(CurrentNightFactor, TargetNight, DeltaSeconds, 3.0f);

	// Goldene Stunde (Morgen & Sonnenuntergang)
	const float GoldenHour = bSunUp ? FMath::Clamp(1.f - FMath::Abs(SunArc - 0.25f) * 2.6f, 0.f, 1.f) * (1.f - CurrentNightFactor * 0.7f) : 0.f;
	const float WeatherDim = (DailyWeather == 2) ? 0.58f : (DailyWeather == 1) ? 0.78f : (DailyWeather == 3) ? 0.72f : 1.0f;

	// Sonnenfarbe & Intensität
	const FLinearColor NoonCol(1.0f, 0.90f, 0.74f); // warme, goldene Nachmittagssonne
	const FLinearColor SunsetCol(1.0f, 0.58f, 0.28f);
	const FLinearColor MoonCol(0.32f, 0.46f, 0.95f);
	FLinearColor SunCol = FMath::Lerp(NoonCol, SunsetCol, GoldenHour);
	SunCol = FMath::Lerp(SunCol, MoonCol, CurrentNightFactor);

	const float DayIntensity = FMath::Lerp(2.1f, 3.8f, SunArc) * WeatherDim;
	const float SunIntensity = FMath::Lerp(DayIntensity, 0.52f, CurrentNightFactor);

	if (Lights.Num() > 0 && Lights[0].IsValid())
	{
		ADirectionalLight* Sun = Lights[0].Get();
		Sun->SetActorRotation(FRotator(SunPitch, SunYaw, 0.f));
		Sun->GetLightComponent()->SetIntensity(SunIntensity);
		Sun->GetLightComponent()->SetLightColor(SunCol);
	}
	if (Lights.Num() > 1 && Lights[1].IsValid())
	{
		ADirectionalLight* Fill = Lights[1].Get();
		Fill->GetLightComponent()->SetIntensity(FMath::Lerp(0.38f * WeatherDim, 0.14f, CurrentNightFactor));
		Fill->GetLightComponent()->SetLightColor(FMath::Lerp(FLinearColor(0.68f, 0.82f, 1.0f), FLinearColor(0.24f, 0.36f, 0.75f), CurrentNightFactor));
	}

	if (ASkyLight* Sky = SkyLightRef.Get())
	{
		Sky->GetLightComponent()->SetIntensity(FMath::Lerp(1.18f * WeatherDim, 0.42f, CurrentNightFactor));
		if (FMath::Abs(WorldClockHours - LastSkyRecaptureHour) > 0.75f)
		{
			LastSkyRecaptureHour = WorldClockHours;
			Sky->GetLightComponent()->RecaptureSky();
		}
	}

	// Alpen-Nebel & Wetter-Atmosphäre
	if (AExponentialHeightFog* Fog = FogRef.Get())
	{
		if (UExponentialHeightFogComponent* FogComp = Fog->GetComponent())
		{
			const float BaseFog = (DailyWeather == 1) ? 0.0085f : (DailyWeather == 2) ? 0.0048f : (DailyWeather == 3) ? 0.0055f : 0.0018f;
			FogComp->SetFogDensity(BaseFog + CurrentNightFactor * 0.0012f);
			FogComp->SetStartDistance((DailyWeather == 1) ? 1400.f : (DailyWeather == 2 || DailyWeather == 3) ? 2800.f : 6500.f);
			FLinearColor FogCol = (DailyWeather == 2) ? FLinearColor(0.36f, 0.42f, 0.50f)
				: (DailyWeather == 3) ? FLinearColor(0.76f, 0.80f, 0.88f)
				: (DailyWeather == 1) ? FLinearColor(0.72f, 0.78f, 0.84f)
				: FMath::Lerp(FLinearColor(0.56f, 0.72f, 0.92f), FLinearColor(0.92f, 0.62f, 0.42f), GoldenHour * 0.75f);
			FogCol = FMath::Lerp(FogCol, FLinearColor(0.04f, 0.07f, 0.16f), CurrentNightFactor);
			FogComp->SetFogInscatteringColor(FogCol);
		}
	}

	// Straßenlaternen & Busscheinwerfer abends automatisch einschalten
	const bool bLightsOn = CurrentNightFactor > 0.35f;
	if (bLightsOn != bNight)
	{
		bNight = bLightsOn;
		for (const TWeakObjectPtr<AActor>& Bulb : StreetLampBulbs)
		{
			if (AStaticMeshActor* LampActor = Cast<AStaticMeshActor>(Bulb.Get()))
			{
				STBShapes::PaintGlow(LampActor->GetStaticMeshComponent(), bNight ? FLinearColor(1.0f, 0.78f, 0.32f) : FLinearColor(0.45f, 0.45f, 0.42f), bNight ? 3.5f : 0.f);
			}
		}
		if (Bus)
		{
			Bus->SetNight(bNight);
		}
	}
	const float LampPower = FMath::Clamp((CurrentNightFactor - 0.25f) / 0.55f, 0.f, 1.f);
	for (const TWeakObjectPtr<UPointLightComponent>& Lamp : TownLampLights)
	{
		if (Lamp.IsValid())
		{
			Lamp->SetIntensity(LampPower * 38000.f);
		}
	}

	for (const TWeakObjectPtr<UMaterialInstanceDynamic>& Window : HouseGlow) // Fenster und Laternen der Häuser
	{
		if (Window.IsValid()) { Window->SetScalarParameterValue(TEXT("Glow"), 0.6f + LampPower * 3.5f); }
	}
	// Warmes Abend-Fensterlicht + Regen-Glanz auf allen 3D-Gebäuden aktualisieren!
	const float WetVal = (DailyWeather == 2) ? 1.f : 0.f;
	for (const TWeakObjectPtr<UMaterialInstanceDynamic>& MidPtr : BuildingWindowMIDs)
	{
		if (UMaterialInstanceDynamic* Mid = MidPtr.Get())
		{
			Mid->SetScalarParameterValue(TEXT("NightGlow"), LampPower);
			Mid->SetScalarParameterValue(TEXT("Wetness"), WetVal);
		}
	}
}

void ASTBGameMode::UpdateWeather(float DeltaSeconds)
{
	const int32 DesiredKind = (DailyWeather == 3 || Season() == 2 || DayEvent == 4) ? 2 : (DailyWeather == 2 || DayEvent == 2) ? 1 : 0;
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	if (DesiredKind != ActiveWeatherKind)
	{
		ActiveWeatherKind = DesiredKind;
		RefreshWinterProps();
		for (const TWeakObjectPtr<AActor>& Drop : WeatherDrops)
		{
			if (Drop.IsValid()) { Drop->Destroy(); }
		}
		WeatherDrops.Reset();
		WeatherOffsets.Reset();

		if (ActiveWeatherKind != 0)
		{
			const bool bSnow = (ActiveWeatherKind == 2);
			const FVector Size = bSnow ? FVector(10.f, 10.f, 10.f) : FVector(3.f, 3.f, 44.f);
			const FLinearColor Col = bSnow ? FLinearColor(0.95f, 0.97f, 1.0f) : FLinearColor(0.55f, 0.72f, 0.96f);
			for (int32 i = 0; i < 85; ++i)
			{
				WeatherOffsets.Add(FVector(FMath::FRandRange(-1300.f, 1300.f), FMath::FRandRange(-1300.f, 1300.f), FMath::FRandRange(40.f, 950.f)));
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
	const float FallSpeed = bSnow ? 200.f : 1080.f;

	for (int32 i = 0; i < WeatherDrops.Num(); ++i)
	{
		FVector& Off = WeatherOffsets[i];
		Off.Z -= FallSpeed * DeltaSeconds;
		if (bSnow)
		{
			Off.X += FMath::Sin(MouthClock * 2.f + i) * 42.f * DeltaSeconds;
		}
		if (Off.Z < -40.f)
		{
			Off.Z = 950.f;
			Off.X = FMath::FRandRange(-1300.f, 1300.f);
			Off.Y = FMath::FRandRange(-1300.f, 1300.f);
		}
		if (WeatherDrops[i].IsValid())
		{
			WeatherDrops[i]->SetActorLocation(FVector(Center.X + Off.X, Center.Y + Off.Y, Center.Z + Off.Z));
		}
	}
}

void ASTBGameMode::RefreshWinterProps()
{
	const bool bShowWinter = (DailyWeather == 3 || Season() == 2 || DayEvent == 4);
	for (const TWeakObjectPtr<AActor>& PropPtr : WinterProps)
	{
		if (AActor* Prop = PropPtr.Get())
		{
			Prop->SetActorHiddenInGame(!bShowWinter);
		}
	}
	if (AActor* Pole = Maibaum.Get())
	{
		Pole->SetActorHiddenInGame(bShowWinter);
	}
	// Bei Schnee sind Gras und Blumen zugedeckt
	if (AActor* Plants = Vegetation.Get())
	{
		Plants->SetActorHiddenInGame(bShowWinter);
	}
}

void ASTBGameMode::SpawnTownAnimal(int32 Kind, const FVector& Home, float Radius, const TCHAR* CustomKey)
{
	const TCHAR* Key = CustomKey ? CustomKey
		: (Kind == 0) ? TEXT("Huhn")
		: (Kind == 1) ? TEXT("Katze")
		: (Kind == 3) ? TEXT("Goass")
		: (Kind == 4) ? TEXT("Kuh")
		: (Kind == 5) ? TEXT("Schaf")
		: (Kind == 6) ? TEXT("Reh")
		: TEXT("Ente");
	const float Height = (Kind == 4) ? 148.f  // Alpenkuh
		: (Kind == 6) ? 112.f                 // Reh
		: (Kind == 3) ? 88.f                  // Goaß
		: (Kind == 5) ? 86.f                  // Alpenschaf
		: (Kind == 1) ? 44.f                  // Katze
		: (Kind == 0) ? 46.f                  // Huhn
		: 40.f;                               // Ente / Enterich

	FSTBAnimal Animal;
	Animal.Kind = Kind;
	Animal.Radius = Radius;
	Animal.Phase = FMath::FRandRange(0.f, 6.28f);
	Animal.Wait = FMath::FRandRange(0.5f, 3.0f);

	// 1) Bevorzugt geriggtes 3D-Tiermodell aus /Game/Tiere/ mit echtem Skelett (UPoseableMeshComponent!)
	if (USkeletalMesh* SkelMesh = FindAnimalMesh(Key))
	{
		const FBoxSphereBounds Bounds = SkelMesh->GetBounds();
		const float SizeX = FMath::Max(1.f, static_cast<float>(Bounds.BoxExtent.X * 2.0));
		const float SizeY = FMath::Max(1.f, static_cast<float>(Bounds.BoxExtent.Y * 2.0));
		const float SizeZ = FMath::Max(1.f, static_cast<float>(Bounds.BoxExtent.Z * 2.0));
		const float UniformScale = Height / SizeZ;
		const float MinZ = static_cast<float>(Bounds.Origin.Z - Bounds.BoxExtent.Z);
		const float WaterOffset = (Kind == 7) ? -10.f : 0.f;
		const float StartYaw = FMath::FRandRange(0.f, 360.f);

		const FVector SpawnLoc = Home + FVector(0.f, 0.f, -MinZ * UniformScale + WaterOffset);
		AActor* Actor = GetWorld()->SpawnActor<AActor>(AActor::StaticClass(), SpawnLoc, FRotator(0.f, StartYaw, 0.f));
		if (!Actor)
		{
			return;
		}
		UPoseableMeshComponent* PoseComp = NewObject<UPoseableMeshComponent>(Actor);
		PoseComp->SetMobility(EComponentMobility::Movable);
		PoseComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		PoseComp->SetSkinnedAssetAndUpdate(SkelMesh);
		PoseComp->SetWorldScale3D(FVector(UniformScale));
		Actor->SetRootComponent(PoseComp);
		PoseComp->RegisterComponent();
		// KRITISCH: Nach SetRootComponent explizit an SpawnLoc setzen (sonst landen alle Tiere auf 0,0,0 mitten auf der Straße!)
		Actor->SetActorLocationAndRotation(SpawnLoc, FRotator(0.f, StartYaw, 0.f));

		// Skelett automatisch anhand der 3D-Knochenpositionen klassifizieren (Beine, Hals/Kopf, Schwanz!)
		const FReferenceSkeleton& RefSkel = SkelMesh->GetRefSkeleton();
		const int32 NumBones = RefSkel.GetNum();
		Animal.RefLocal = RefSkel.GetRefBonePose();
		Animal.ParentIdx.SetNum(NumBones);
		Animal.BoneNames.SetNum(NumBones);
		TArray<FTransform> CompRef;
		CompRef.SetNum(NumBones);
		TArray<float> MinDescZ;
		MinDescZ.SetNum(NumBones);

		float BMinX = 1e9f, BMaxX = -1e9f, BMinY = 1e9f, BMaxY = -1e9f, BMinZ = 1e9f, BMaxZ = -1e9f;
		for (int32 b = 0; b < NumBones; ++b)
		{
			const int32 P = RefSkel.GetParentIndex(b);
			Animal.ParentIdx[b] = P;
			Animal.BoneNames[b] = RefSkel.GetBoneName(b);
			CompRef[b] = (P >= 0) ? (Animal.RefLocal[b] * CompRef[P]) : Animal.RefLocal[b];
			const FVector Loc = CompRef[b].GetLocation();
			MinDescZ[b] = static_cast<float>(Loc.Z);
			BMinX = FMath::Min(BMinX, static_cast<float>(Loc.X));
			BMaxX = FMath::Max(BMaxX, static_cast<float>(Loc.X));
			BMinY = FMath::Min(BMinY, static_cast<float>(Loc.Y));
			BMaxY = FMath::Max(BMaxY, static_cast<float>(Loc.Y));
			BMinZ = FMath::Min(BMinZ, static_cast<float>(Loc.Z));
			BMaxZ = FMath::Max(BMaxZ, static_cast<float>(Loc.Z));
		}
		for (int32 b = NumBones - 1; b >= 0; --b)
		{
			const int32 P = Animal.ParentIdx[b];
			if (P >= 0)
			{
				MinDescZ[P] = FMath::Min(MinDescZ[P], MinDescZ[b]);
			}
		}

		const float SpanX = FMath::Max(1.f, BMaxX - BMinX);
		const float SpanY = FMath::Max(1.f, BMaxY - BMinY);
		const float SpanZ = FMath::Max(1.f, BMaxZ - BMinZ);
		const float MidX = 0.5f * (BMinX + BMaxX);
		const float MidY = 0.5f * (BMinY + BMaxY);

		// Vorwärtsachse erkennen: längere horizontale Achse, Seite mit höchstem Kopf-Knochen = vorne!
		const bool bLongIsY = SizeY >= SizeX;
		int32 HighBone = INDEX_NONE;
		float BestTopScore = -1e9f;
		for (int32 b = 1; b < NumBones; ++b)
		{
			const FVector Loc = CompRef[b].GetLocation();
			const float Along = bLongIsY ? static_cast<float>(Loc.Y - MidY) : static_cast<float>(Loc.X - MidX);
			const float Score = static_cast<float>(Loc.Z - BMinZ) + FMath::Abs(Along) * 0.25f;
			if (Score > BestTopScore)
			{
				BestTopScore = Score;
				HighBone = b;
			}
		}
		float FwdSign = 1.f;
		if (HighBone != INDEX_NONE)
		{
			const FVector HLoc = CompRef[HighBone].GetLocation();
			const float HAlong = bLongIsY ? static_cast<float>(HLoc.Y - MidY) : static_cast<float>(HLoc.X - MidX);
			if (HAlong < 0.f) { FwdSign = -1.f; }
		}
		// FwdVec in Component Space & SideAxis (rechts) + YawOffset damit das Tier immer vorwärts geht!
		const FVector FwdVec = bLongIsY ? FVector(0.f, FwdSign, 0.f) : FVector(FwdSign, 0.f, 0.f);
		Animal.SideAxis = FVector::CrossProduct(FVector::UpVector, FwdVec).GetSafeNormal();
		Animal.MeshYawOffset = -static_cast<float>(FwdVec.Rotation().Yaw);

		// Kopf/Hals-Knochen (vorne oben) & Schwanz-Knochen (ganz hinten mittig)
		float BestNeck = -1e9f;
		float BestTail = -1e9f;
		for (int32 b = 1; b < NumBones; ++b)
		{
			const FVector Loc = CompRef[b].GetLocation();
			const float NormZ = (static_cast<float>(Loc.Z) - BMinZ) / SpanZ;
			const float FwdCoord = static_cast<float>(FVector::DotProduct(Loc - FVector(MidX, MidY, BMinZ), FwdVec));
			const float SideCoord = static_cast<float>(FVector::DotProduct(Loc - FVector(MidX, MidY, BMinZ), Animal.SideAxis));


			if (NormZ > 0.56f && FwdCoord > 0.f && FMath::Abs(SideCoord) < FMath::Min(SpanX, SpanY) * 0.25f)
			{
				const float NeckScore = NormZ * 100.f + FwdCoord;
				if (NeckScore > BestNeck)
				{
					BestNeck = NeckScore;
					Animal.NeckBone = b;
				}
			}
			if ((MinDescZ[b] - BMinZ) >= SpanZ * 0.25f && FwdCoord < -FMath::Max(SpanX, SpanY) * 0.18f && FMath::Abs(SideCoord) < FMath::Min(SpanX, SpanY) * 0.22f)
			{
				const float TailScore = -FwdCoord;
				if (TailScore > BestTail)
				{
					BestTail = TailScore;
					Animal.TailBone = b;
				}
			}
		}

		{
			const float GroundZ = BMinZ + SpanZ * 0.15f;
			TArray<TArray<int32>> Kids;
			Kids.SetNum(NumBones);
			for (int32 b = 1; b < NumBones; ++b)
			{
				if (MinDescZ[b] < GroundZ) { Kids[Animal.ParentIdx[b]].Add(b); }
			}
			// Gabelungen weit über dem Boden gehören zum Rumpf, darunter sind es Zehen
			TArray<bool> Body;
			Body.Init(false, NumBones);
			for (int32 b = NumBones - 1; b >= 0; --b)
			{
				Body[b] = Body[b] || b == 0 || (Kids[b].Num() > 1 && CompRef[b].GetLocation().Z > BMinZ + SpanZ * 0.3f);
				if (Body[b] && b > 0) { Body[Animal.ParentIdx[b]] = true; }
			}
			TArray<FVector> Feet;
			for (int32 b = 1; b < NumBones; ++b)
			{
				if (Body[b] || !Body[Animal.ParentIdx[b]] || MinDescZ[b] >= GroundZ) { continue; }
				TArray<int32> Chain = { b };
				while (Kids[Chain.Last()].Num() > 0) { Chain.Add(Kids[Chain.Last()][0]); }
				const float Mid = 0.48f * static_cast<float>(CompRef[b].GetLocation().Z - BMinZ) + BMinZ;
				int32 Knee = Chain.Last();
				float Best = 1e9f;
				for (int32 i = 1; i < Chain.Num(); ++i)
				{
					const float Off = FMath::Abs(static_cast<float>(CompRef[Chain[i]].GetLocation().Z) - Mid);
					if (Off < Best) { Best = Off; Knee = Chain[i]; }
				}
				Animal.Legs.Add(b);
				Animal.Knees.Add(Knee);
				Feet.Add(CompRef[Chain.Last()].GetLocation());
				Animal.LegLength = static_cast<float>(CompRef[b].GetLocation().Z - BMinZ) * UniformScale;
			}
			// Schrittfolge: Vierbeiner hinten links, vorne links, hinten rechts, vorne rechts; Vögel abwechselnd
			FVector Center = FVector::ZeroVector;
			for (const FVector& F : Feet) { Center += F / Feet.Num(); }
			for (int32 i = 0; i < Feet.Num(); ++i)
			{
				const bool bFront = FVector::DotProduct(Feet[i] - Center, FwdVec) > 0.f;
				float OtherSide = 0.f;
				int32 Count = 0;
				for (const FVector& F : Feet)
				{
					if (Feet.Num() < 3 || (FVector::DotProduct(F - Center, FwdVec) > 0.f) == bFront) { OtherSide += static_cast<float>(FVector::DotProduct(F, Animal.SideAxis)); ++Count; }
				}
				const bool bRight = FVector::DotProduct(Feet[i], Animal.SideAxis) > OtherSide / FMath::Max(1, Count);
				Animal.LegShift.Add(Feet.Num() < 3 ? (bRight ? 0.5f : 0.f) : (bRight ? 0.5f : 0.f) + (bFront ? 0.25f : 0.f));
			}
			Animal.BoneLeg.Init(-1, NumBones);
			for (int32 i = 0; i < Animal.Legs.Num(); ++i)
			{
				Animal.BoneLeg[Animal.Legs[i]] = static_cast<int8>(i * 2);
				Animal.BoneLeg[Animal.Knees[i]] = static_cast<int8>(i * 2 + 1);
			}
		}
		Animal.Actor = Actor;
		Animal.PoseComp = PoseComp;
		Animal.Home = Actor->GetActorLocation();
		Animal.Pos = Animal.Home;
		Animal.Target = Animal.Home;
		Animal.BaseZ = static_cast<float>(Animal.Home.Z);
		Animal.Yaw = StartYaw;
		TownAnimals.Add(Animal);
		UE_LOG(LogTemp, Display, TEXT("STB: Animiertes 3D-Tier [%s] (%d Knochen, %d Beine, Neck=%d Tail=%d)"),
			Key, NumBones, Animal.Legs.Num(), Animal.NeckBone, Animal.TailBone);
		return;
	}

	// 2) Fallback: statisches Prop aus /Game/Deko/
	const TCHAR* FallbackKey = (Kind == 0) ? TEXT("Henne") : Key;
	AActor* Actor = SpawnPropActor(FallbackKey, Home, FMath::FRandRange(0.f, 360.f), Height, TownAnimals.Num());
	if (!Actor)
	{
		return;
	}
	Animal.Actor = Actor;
	Animal.Home = Actor->GetActorLocation();
	Animal.Pos = Animal.Home;
	Animal.Target = Animal.Home;
	Animal.BaseZ = static_cast<float>(Animal.Home.Z);
	Animal.Yaw = static_cast<float>(Actor->GetActorRotation().Yaw);
	TownAnimals.Add(Animal);
}

void ASTBGameMode::UpdateAnimals(float DeltaSeconds)
{
	UWorld* World = GetWorld();
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	const APawn* PlayerPawn = PC ? PC->GetPawn() : nullptr;
	const FVector PlayerPos = PlayerPawn ? PlayerPawn->GetActorLocation() : FVector(999999.f, 999999.f, 0.f);

	for (FSTBAnimal& A : TownAnimals)
	{
		AActor* Actor = A.Actor.Get();
		if (!Actor)
		{
			continue;
		}
		A.Phase += DeltaSeconds;

		// Kind 2: Ruderboot schaukelt sanft auf den Wellen des Bad-Radau-Sees
		if (A.Kind == 2)
		{
			const float BobZ = FMath::Sin(A.Phase * 1.55f) * 4.5f;
			const float Pitch = FMath::Sin(A.Phase * 1.2f) * 2.1f;
			const float Roll = FMath::Cos(A.Phase * 1.7f) * 2.6f;
			Actor->SetActorLocationAndRotation(
				FVector(A.Home.X, A.Home.Y, A.BaseZ + BobZ),
				FRotator(Pitch, A.Yaw, Roll));
			continue;
		}

		// Kind 8: Feuerwehr-Blasmusikanten schunkeln fröhlich im Takt auf der Dorffest-Bühne!
		if (A.Kind == 8)
		{
			const float Sway = FMath::Sin(A.Phase * 4.2f) * 4.5f;
			const float Bob = FMath::Abs(FMath::Sin(A.Phase * 4.2f)) * 2.2f;
			Actor->SetActorLocationAndRotation(
				FVector(A.Home.X, A.Home.Y, A.BaseZ + Bob),
				FRotator(0.f, A.Yaw, Sway));
			continue;
		}

		// Bewegung & echte Knochen-Animation für alle 8 Tierarten!
		const bool bDuck = (A.Kind == 7);
		const bool bHen  = (A.Kind == 0);
		const bool bCat  = (A.Kind == 1);
		const bool bGrazingAnimal = (A.Kind == 3 || A.Kind == 4 || A.Kind == 5 || A.Kind == 6); // Goaß, Kuh, Schaf, Reh
		const bool bHasSkeleton = A.PoseComp.IsValid() && A.RefLocal.Num() > 0;

		float WalkBlend = 0.f;
		float HeadDipDeg = 0.f;
		float HeadTurnDeg = 0.f;
		float TailWagDeg = FMath::Sin(A.Phase * (bCat ? 3.5f : 5.5f)) * (bCat ? 16.f : 12.f);
		float BodyBounceZ = 0.f;
		float BodyRoll = 0.f;
		float BodyPitch = 0.f;

		if (A.Wait > 0.f)
		{
			A.Wait -= DeltaSeconds;
			if (bHen)
			{
				// Rhythmisches Picken am Boden!
				const float PeckCycle = FMath::Fmod(A.Phase * 1.35f, 1.0f);
				if (PeckCycle < 0.22f) { HeadDipDeg = 32.f * FMath::Sin((PeckCycle / 0.22f) * PI); }
				else if (PeckCycle > 0.30f && PeckCycle < 0.48f) { HeadDipDeg = 26.f * FMath::Sin(((PeckCycle - 0.30f) / 0.18f) * PI); }
			}
			else if (bGrazingAnimal)
			{
				// Gemütliches Grasen (Kopf senkt sich zur Wiese & kaut!)
				const float GrazeWave = 0.5f + 0.5f * FMath::Sin(A.Phase * 0.7f);
				HeadDipDeg = GrazeWave * 28.f + FMath::Sin(A.Phase * 5.0f) * 3.5f;
				HeadTurnDeg = FMath::Sin(A.Phase * 0.55f) * 12.f;
			}
			else if (bCat)
			{
				// Katze schaut neugierig zum Spieler, wenn er nahe vorbeikommt!
				const float DistToPlayer = FVector::Dist2D(A.Pos, PlayerPos);
				if (DistToPlayer < 850.f)
				{
					const float LookYaw = static_cast<float>((PlayerPos - A.Pos).Rotation().Yaw) + A.MeshYawOffset;
					A.Yaw = FMath::FixedTurn(A.Yaw, LookYaw, 120.f * DeltaSeconds);
					HeadTurnDeg = FMath::Sin(A.Phase * 1.6f) * 10.f;
				}
			}
			else if (bDuck)
			{
				BodyBounceZ = FMath::Sin(A.Phase * 2.1f) * 2.0f;
				HeadTurnDeg = FMath::Sin(A.Phase * 1.2f) * 18.f;
			}

			if (A.Wait <= 0.f)
			{
				const float Angle = FMath::FRandRange(0.f, 2.f * PI);
				const float Dist = FMath::FRandRange(A.Radius * 0.25f, A.Radius);
				A.Target = A.Home + FVector(FMath::Cos(Angle) * Dist, FMath::Sin(Angle) * Dist, 0.f);
			}
		}
		else
		{
			const FVector Delta = FVector(A.Target.X - A.Pos.X, A.Target.Y - A.Pos.Y, 0.f);
			const float Dist = static_cast<float>(Delta.Size2D());
			const float Speed = (A.Kind == 4) ? 55.f   // Kuh gemütlich
				: (A.Kind == 5) ? 62.f                 // Schaf
				: (A.Kind == 6) ? 105.f                // Reh elegant
				: (A.Kind == 3) ? 75.f                 // Goaß flink
				: (A.Kind == 1) ? 88.f                 // Katze geschmeidig
				: (A.Kind == 7) ? 52.f                 // Ente schwimmend
				: 58.f;                                // Huhn

			if (Dist < 20.f)
			{
				A.Wait = bGrazingAnimal ? FMath::FRandRange(3.5f, 7.5f) : FMath::FRandRange(2.0f, 4.8f);
			}
			else
			{
				WalkBlend = 1.f;
				const FVector Step = Delta / Dist;
				A.Pos += Step * FMath::Min(Dist, Speed * DeltaSeconds);
				const float WalkYaw = static_cast<float>(Delta.Rotation().Yaw) + A.MeshYawOffset;
				A.Yaw = FMath::FixedTurn(A.Yaw, WalkYaw, (bCat || bHen ? 210.f : 120.f) * DeltaSeconds);

				const float GaitFreq = (A.Kind == 4 || A.Kind == 5) ? 4.8f : (bHen ? 9.0f : 6.8f);
				if (bDuck)
				{
					BodyBounceZ = FMath::Sin(A.Phase * 2.4f) * 2.2f;
					BodyRoll = FMath::Sin(A.Phase * 3.0f) * 3.5f;
				}
				else
				{
					BodyBounceZ = bHasSkeleton ? 0.f : FMath::Abs(FMath::Sin(A.Phase * GaitFreq)) * 1.5f;
					BodyRoll = bHasSkeleton ? 0.f : FMath::Sin(A.Phase * GaitFreq) * 4.2f;
				}
			}
		}

		if (!bHasSkeleton)
		{
			BodyPitch = -HeadDipDeg * 0.7f;
		}
		Actor->SetActorLocationAndRotation(
			FVector(A.Pos.X, A.Pos.Y, A.BaseZ + BodyBounceZ),
			FRotator(BodyPitch, A.Yaw, BodyRoll));

		// ECHTE KNOCHEN-ANIMATION: Beine schwingen im Vierbeiner-/Zweibeiner-Takt, Hals/Kopf pickt & grast, Schwanz wedelt!
		if (bHasSkeleton)
		{
			UPoseableMeshComponent* PoseComp = A.PoseComp.Get();
			const int32 NumBones = A.RefLocal.Num();
			const float GaitFreq = (A.Kind == 4 || A.Kind == 5) ? 4.8f : (bHen ? 9.0f : 6.8f);
			// Schritt passend zum Tempo: Fuß bleibt 65 % der Zeit am Boden, dann schwingt er mit gebeugtem Knie nach vorn
			const float Amp = FMath::DegreesToRadians(bHen ? 24.f : 19.f);
			const float Pace = (A.Kind == 4) ? 55.f : (A.Kind == 5) ? 62.f : (A.Kind == 6) ? 105.f : (A.Kind == 3) ? 75.f : (A.Kind == 1) ? 88.f : (A.Kind == 7) ? 52.f : 58.f;
			A.Stride = FMath::FInterpConstantTo(A.Stride, WalkBlend, DeltaSeconds, 3.f);
			if (A.Stride > 0.f) { A.Gait = FMath::Frac(A.Gait + DeltaSeconds * Pace * 0.65f / FMath::Max(8.f, 2.f * A.LegLength * FMath::Sin(Amp))); }
			const FVector Fwd = FVector::CrossProduct(A.SideAxis, FVector::UpVector);
			const float Forward = FVector::DotProduct(FQuat(A.SideAxis, 0.2f).RotateVector(-FVector::UpVector), Fwd) > 0.f ? 1.f : -1.f;

			TArray<FTransform> CompPose;
			CompPose.SetNum(NumBones);
			for (int32 b = 0; b < NumBones; ++b)
			{
				const int32 P = A.ParentIdx[b];
				FTransform T = (P >= 0) ? (A.RefLocal[b] * CompPose[P]) : A.RefLocal[b];

				const int32 Leg = A.BoneLeg.IsValidIndex(b) ? A.BoneLeg[b] : -1;
				if (Leg >= 0 && A.Stride > 0.01f)
				{
					const float U = FMath::Frac(A.Gait + A.LegShift[Leg / 2]);
					const bool bLifted = U >= 0.65f;
					const float S = bLifted ? (U - 0.65f) / 0.35f : U / 0.65f;
					const float Angle = (Leg % 2 == 0)
						? (bLifted ? -Amp * FMath::Cos(S * PI) : Amp * (1.f - 2.f * S))           // positiv = Fuß vorne
						: (bLifted ? -FMath::DegreesToRadians(34.f) * FMath::Sin(S * PI) : 0.f); // Knie beugt: Fuß nach hinten oben
					T.SetRotation(FQuat(A.SideAxis, Forward * Angle * A.Stride) * T.GetRotation());
				}
				if (b == A.NeckBone)
				{
					const float DipRad = FMath::DegreesToRadians(HeadDipDeg + FMath::Sin(A.Phase * GaitFreq * 2.f) * 3.f * WalkBlend);
					const float TurnRad = FMath::DegreesToRadians(HeadTurnDeg);
					T.SetRotation(FQuat(FVector::UpVector, TurnRad) * FQuat(A.SideAxis, DipRad) * T.GetRotation());
				}
				else if (b == A.TailBone)
				{
					const float WagRad = FMath::DegreesToRadians(TailWagDeg);
					T.SetRotation(FQuat(FVector::UpVector, WagRad) * T.GetRotation());
				}

				CompPose[b] = T;
				PoseComp->SetBoneTransformByName(A.BoneNames[b], T, EBoneSpaces::ComponentSpace);
			}
		}
	}
}

static const FVector WorkshopYard(-2400.f, 0.f, 0.f);

void ASTBGameMode::BuildWorkshop()
{
	UWorld* World = GetWorld();
	const FLinearColor Road(0.038f, 0.040f, 0.046f);
	const FLinearColor Blue(0.04f, 0.16f, 0.44f);
	const FLinearColor RoofGrey(0.18f, 0.20f, 0.24f);
	const FLinearColor Yellow(0.92f, 0.66f, 0.04f);

	STBShapes::Box(World, FVector(-600, 0, -2), FVector(1400, 900, 2), Road, false);
	STBShapes::Box(World, WorkshopYard + FVector(0, 0, -1), FVector(2400, 2400, 2), FLinearColor(0.09f, 0.09f, 0.10f), false);
	if (!SpawnTownMesh(TEXT("Busdepot"), FVector(-4100.f, 0.f, 0.f), 0.f, 920.f, 2020.f, 760.f, 0, true))
	{
		STBShapes::Box(World, FVector(-4100, 0, 300), FVector(900, 2000, 600), Blue);
		// Echtes Satteldach auf der Busdepot-Halle + gelbes Firmenbanner + großes Rolltor
		STBShapes::BoxRot(World, FVector(-4340, 0, 685), FVector(560, 2120, 28), FRotator(22.f, 0.f, 0.f), RoofGrey, false);
		STBShapes::BoxRot(World, FVector(-3860, 0, 685), FVector(560, 2120, 28), FRotator(-22.f, 0.f, 0.f), RoofGrey, false);
		STBShapes::Box(World, FVector(-3640, 0, 190), FVector(20, 700, 380), FLinearColor(0.02f, 0.02f, 0.03f), false);
		STBShapes::Box(World, FVector(-3630, 0, 480), FVector(20, 1260, 124), Yellow, false);
	}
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
	SetTownWalls(Walker);
	HomeWalker = Walker;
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
	SyncPlayerAppearance();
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
	if (bHanniRuns)
	{
		return; // Hannis Wirtschaft, nicht dein Ruf
	}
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
	if (BusSongLine < 0 && !bBusAsked)
	{
		const TCHAR* const Call = TEXT("Franzi, sing moi!");
		const auto HasVoice = [Call](int32 Figure)
		{
			return FPaths::FileExists(FPaths::ProjectDir() / TEXT("Audio") / (ASTBAudio::FileName(Figure, Call) + TEXT(".wav")));
		};
		int32 Caller = INDEX_NONE;
		for (int32 i = 0; i < Riders.Num(); ++i)
		{
			if (i != FranziIndex && !Riders[i].bAsleep && !Riders[i].bLeaving && Riders[i].Figure != Thief && (Caller == INDEX_NONE || HasVoice(Riders[i].Figure)))
			{
				Caller = i;
				if (HasVoice(Riders[i].Figure)) { break; }
			}
		}
		if (Caller != INDEX_NONE)
		{
			Speak(Caller, Call, Bus);
			if (Audio && !HasVoice(Riders[Caller].Figure)) { Audio->Say(80, Call); } // Stimme aus der Menge
			bBusAsked = true;
			Riders[FranziIndex].Chatter = 3.5f;
			return;
		}
		Riders[FranziIndex].Chatter = 20.f; // keiner da, der ihn bittet
		return;
	}
	bBusAsked = false;
	// Ein ganzes Lied Zeile für Zeile, abwechselnd aus Wirtshaus- und Dorffest-Liedern
	const bool bStart = BusSongLine < 0 || (BusSongLine > 0 && BusSongLine < STBSongs::SungLines && Audio && !Audio->IsPlaying(ASTBAudio::Song));
	if (bStart)
	{
		BusSongLine = 0;
		const int32 Next = FranziSongIndex++;
		BusSongNo = (Next / 2) % 12 + (Next % 2) * 12;
		if (Audio)
		{
			Audio->Play(ASTBAudio::Song, FString::Printf(TEXT("lied_%s%02d"), BusSongNo < 12 ? TEXT("w") : TEXT("d"), BusSongNo % 12 + 1), 0.42f);
		}
		SongStep = STBSongs::Step(Audio ? Audio->Remaining(ASTBAudio::Song) : 120.f);
	}
	if (!bStart)
	{
		if (BusSongLine >= STBSongs::SungLines) // Lied aus, eine Weile Ruhe
		{
			BusSongLine = -1;
			Riders[FranziIndex].Chatter = FMath::FRandRange(150.f, 250.f);
			return;
		}
		const STBSongs::FSong& Song = BusSongNo < 12 ? STBSongs::Inn[BusSongNo] : STBSongs::Fest[BusSongNo - 12];
		ShowSubtitle(Franzi, STBSongs::Line(Song, BusSongLine), SongStep - 0.1f);
		++BusSongLine;
	}
	// bis zur nächsten Zeile (am Anfang: Vorspiel)
	Riders[FranziIndex].Chatter = bStart ? STBSongs::IntroSeconds : SongStep;
	Animate(FranziIndex, 1, 4.5f);
	if (Bus)
	{
		Bus->Speak(Riders[FranziIndex].Seat, 3.5f);
	}
	if (!bStart)
	{
		return;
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
			SingFranziInBus(FranziIndex, Bus);
		}
	}

	// Steigt Franzi aus oder schläft er ein, ist das Lied vorbei
	if (BusSongLine >= 0 && (FranziIndex == INDEX_NONE || Riders[FranziIndex].bAsleep))
	{
		BusSongLine = -1;
		if (Audio) { Audio->Stop(ASTBAudio::Song); }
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
	// Sauber NEBEN bzw. VOR der offenen Seite des Wartehäuschens (NIEMALS in den Holzpfosten clippen!)
	const FVector Offs[5] = {
		FVector(-220.f,  530.f, 0.f), FVector( 530.f, -220.f, 0.f),
		FVector(-220.f,  530.f, 0.f), FVector(-530.f, -220.f, 0.f), FVector(-220.f,  530.f, 0.f)
	};
	const float FaceYaws[5] = { -90.f, 180.f, -90.f, 0.f, -90.f };
	const FVector Base = Stop.Location + Offs[FMath::Clamp(StopIndex, 0, 4)];
	static const TCHAR* Waiters[4] = { TEXT("fahrgast"), TEXT("charaktersie"), TEXT("charakterer"), TEXT("fahrgast") };
	for (int32 i = 0; i < Count && Stop.Waiting.Num() < 5; ++i)
	{
		const int32 Slot = Stop.Waiting.Num();
		const float Shift = (Slot == 0) ? 0.f : (Slot == 1) ? -105.f : (Slot == 2) ? 430.f : (Slot == 3) ? 535.f : -210.f;
		const FVector Offset = (StopIndex == 1 || StopIndex == 3) ? FVector(0.f, Shift, 0.f) : FVector(Shift, 0.f, 0.f);
		AActor* Person = SpawnExtraCharacter(Waiters[(StopIndex + Slot) % 4], Base + Offset, FaceYaws[FMath::Clamp(StopIndex, 0, 4)], 172.f, TEXT("Idle"));
		if (Person)
		{
			Stop.Waiting.Add(Person);
		}
	}
}

// ------------------------------------------------------------------ 36 lebendige Spaziergänger, Touristen & Dorf-Einkäufer für echtes Getümmel in ganz Bad Radau!
void ASTBGameMode::SpawnExtraCrowd()
{
	ExtraWalkers.Reset();
	struct FCrowdPath { const TCHAR* Token; float X0; float Y0; float X1; float Y1; float Height; float Speed; };
	const FCrowdPath Paths[] = {
		// Hauptstraße Nord- & Süd-Gehsteig (reges Kommen & Gehen von Daheim bis Autohaus!)
		{ TEXT("fahrgast"),     1600.f,  545.f,  4900.f,  545.f, 174.f, 115.f },
		{ TEXT("charaktersie"), 2100.f, -545.f,  5600.f, -545.f, 168.f, 108.f },
		{ TEXT("charakterer"),  4400.f,  545.f,  8200.f,  545.f, 178.f, 122.f },
		{ TEXT("mia"),          5400.f, -545.f,  9400.f, -545.f, 166.f, 112.f },
		{ TEXT("tobi"),         6800.f,  545.f, 11200.f,  545.f, 174.f, 126.f },
		{ TEXT("kevin"),        9200.f, -545.f, 13400.f, -545.f, 175.f, 118.f },
		{ TEXT("gruber"),      11400.f,  545.f, 14900.f,  545.f, 167.f,  95.f },
		{ TEXT("resi"),        12600.f, -545.f, 15200.f, -545.f, 164.f,  88.f },
		{ TEXT("fahrgast"),    16600.f,  545.f, 18600.f,  545.f, 176.f, 116.f },
		{ TEXT("charaktersie"),16900.f, -545.f, 21400.f, -545.f, 169.f, 112.f },
		{ TEXT("charakterer"), 20600.f,  545.f, 22400.f,  545.f, 177.f, 120.f },
		{ TEXT("dominik"),     24400.f, -545.f, 28600.f, -545.f, 178.f, 124.f },
		{ TEXT("lisa"),        24200.f,  545.f, 28400.f,  545.f, 168.f, 114.f },

		// Großer gepflasterter Dorfplatz (Flanieren rund um Brunnen, Bäckerei, Wirtshaus, Bank, Gemeindeamt & Kirche!)
		{ TEXT("charaktersie"), 6300.f, 3400.f,  6300.f, 6500.f, 169.f, 102.f },
		{ TEXT("charakterer"),  7100.f, 2900.f, 10200.f, 2900.f, 178.f, 110.f },
		{ TEXT("fahrgast"),    10700.f, 3400.f, 10700.f, 6800.f, 175.f, 108.f },
		{ TEXT("leni"),         6100.f, 4400.f,  7400.f, 6200.f, 168.f, 100.f },
		{ TEXT("kevin"),        7200.f, 6800.f, 10400.f, 6800.f, 176.f, 116.f },
		{ TEXT("mia"),          6800.f, 3800.f,  7600.f, 5900.f, 167.f, 110.f },
		{ TEXT("tobi"),         9500.f, 3800.f, 10400.f, 5800.f, 174.f, 118.f },
		{ TEXT("gerti"),        6500.f, 7100.f,  8600.f, 7400.f, 167.f,  96.f },
		{ TEXT("karl"),         8400.f, 1900.f,  8400.f, 3800.f, 176.f, 115.f },
		{ TEXT("nicole"),       6900.f, 4950.f,  7500.f, 6600.f, 169.f, 106.f },
		{ TEXT("walter"),       9600.f, 4950.f, 11000.f, 4950.f, 175.f,  98.f },
		{ TEXT("lukas"),        7600.f, 5800.f,  9400.f, 6200.f, 126.f, 134.f },
		{ TEXT("lina"),         7800.f, 4200.f,  9400.f, 3900.f, 123.f, 130.f },

		// Therme Bad Radau, Kirchstraße, See & Volksschule (Urlauber & Spaziergänger!)
		{ TEXT("charaktersie"),18400.f, 6200.f, 21800.f, 6200.f, 169.f, 104.f },
		{ TEXT("charakterer"), 18600.f, 8300.f, 21800.f, 8300.f, 177.f, 108.f },
		{ TEXT("fahrgast"),    15460.f, 2200.f, 15460.f, 7600.f, 174.f, 112.f },
		{ TEXT("alex"),        15460.f, 7800.f, 15460.f, 13200.f,175.f, 116.f },
		{ TEXT("amara"),       16540.f, 3200.f, 16540.f, 9200.f, 169.f, 108.f },
		{ TEXT("charaktersie"),13600.f, 21500.f,13600.f, 26500.f,168.f, 102.f },
		{ TEXT("charakterer"),  4200.f, 16540.f,10200.f, 16540.f,176.f, 112.f },
		{ TEXT("lukas"),       18800.f, 28350.f,20600.f, 28350.f,126.f, 128.f },
		{ TEXT("lina"),        19000.f, 28750.f,20400.f, 28750.f,123.f, 124.f },
		{ TEXT("fahrgast"),     2450.f,  3200.f,  2450.f,  9800.f,174.f, 108.f },
	};
	for (const FCrowdPath& P : Paths)
	{
		// Namentliche Leute gibt es schon einmal im Dorf, hier laufen nur Unbekannte und die Schulkinder
		const FString Who(P.Token);
		if (Who != TEXT("fahrgast") && Who != TEXT("charakterer") && Who != TEXT("charaktersie") && Who != TEXT("lukas") && Who != TEXT("lina"))
		{
			continue;
		}
		FSTBExtraWalker W;
		if (SpawnStrollingVillager(P.Token, FVector(P.X0, P.Y0, 0.f), FVector(P.X1, P.Y1, 0.f), P.Height, P.Speed, W))
		{
			ExtraWalkers.Add(W);
		}
	}
}

void ASTBGameMode::UpdateExtraCrowd(float DeltaSeconds)
{
	if (GetWorld()->IsPaused() || ExtraWalkers.Num() == 0)
	{
		return;
	}
	const float Dt = FMath::Min(DeltaSeconds, 0.05f);
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const APawn* PlayerPawn = PC ? PC->GetPawn() : nullptr;
	const FVector PlayerPos = PlayerPawn ? PlayerPawn->GetActorLocation() : FVector(999999.f, 999999.f, 0.f);

	for (FSTBExtraWalker& W : ExtraWalkers)
	{
		ASkeletalMeshActor* Actor = Cast<ASkeletalMeshActor>(W.Actor.Get());
		if (!Actor)
		{
			continue;
		}
		if (FVector::Dist2D(PlayerPos, W.Pos) > 7800.f)
		{
			continue;
		}
		if (W.Wait > 0.f)
		{
			W.Wait -= Dt;
			if (W.bWalking)
			{
				W.bWalking = false;
				if (W.IdleAnim.IsValid()) { Actor->GetSkeletalMeshComponent()->PlayAnimation(W.IdleAnim.Get(), true); }
			}
			KeepFeetOnFloor(Actor, 1.5f);
			continue;
		}
		const FVector Goal = W.bToEnd ? W.End : W.Start;
		const FVector Delta = FVector(Goal.X - W.Pos.X, Goal.Y - W.Pos.Y, 0.f);
		const float Dist = static_cast<float>(Delta.Size2D());
		if (Dist <= W.Speed * Dt + 10.f)
		{
			W.Pos = Goal;
			W.bToEnd = !W.bToEnd;
			W.Wait = FMath::FRandRange(1.5f, 4.5f);
			continue;
		}
		if (!W.bWalking)
		{
			W.bWalking = true;
			if (W.WalkAnim.IsValid()) { Actor->GetSkeletalMeshComponent()->PlayAnimation(W.WalkAnim.Get(), true); }
		}
		W.Pos += (Delta / Dist) * (W.Speed * Dt);
		const float TargetYaw = static_cast<float>(Delta.Rotation().Yaw);
		W.Yaw = FMath::FixedTurn(W.Yaw, TargetYaw, 260.f * Dt);
		Actor->SetActorLocationAndRotation(W.Pos, FRotator(0.f, W.Yaw - 90.f, 0.f));
		KeepFeetOnFloor(Actor, 1.5f);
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
		RefreshParkedPrivateCar();
		RefreshAllPlots();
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
	UpdateExtraCrowd(DeltaSeconds);
	UpdateFountains(DeltaSeconds);
	UpdateBeacons(DeltaSeconds);
	UpdateAnimals(DeltaSeconds);
	UpdateTraffic(DeltaSeconds, Bus);
	UpdateDayNight(DeltaSeconds, PC, Bus);
	UpdateWeather(DeltaSeconds);
	UpdatePuffs(DeltaSeconds);
	for (FSTBWheels& Wheel : Wheels)
	{
		STBShapes::RollWheels(Wheel.Mesh.Get(), Wheel.Last, Wheel.Way);
	}
	UpdateClockEventsAndFire(DeltaSeconds, PC);
	UpdateNeedsAndLife(DeltaSeconds, PC, Cast<ASTBWalker>(PC->GetPawn()));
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

	const bool bAtFuelStation = bStanding && FVector::Dist2D(Bus->GetActorLocation(), FVector(19450.f, 1480.f, 0.f)) < 580.f;
	FString Hint = TEXT("W/S Fahren  |  A/D Lenken  |  Leertaste Bremse  |  C Kamera  |  G Aufstehen  |  H Hupe  |  K Radio  |  N Durchsage");
	if (Bus->IsDoorOpen())
	{
		Hint = TEXT("Tür offen  —  E: Tür schließen");
	}
	else if (bAtFuelStation)
	{
		Hint = TEXT("TANKSTELLE JESSI  —  T: Bus volltanken (25 €, Zustand +15 %)");
		if (PC->WasInputKeyJustPressed(EKeys::T))
		{
			if (Account >= 25)
			{
				Account -= 25;
				BusHealth = FMath::Min(100, BusHealth + 15);
				if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("muenze"), 0.6f); }
				Tell(TEXT("Bus bei Tankstelle Jessi vollgetankt! (-25 €, Zustand +15 %)"), FColor::Green);
			}
			else
			{
				Tell(TEXT("Nicht genug Geld zum Tanken (25 €)!"), FColor::Red);
			}
		}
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

// Ein Wasserstrahl als Wurfbahn von From nach To, Scheitel Rise über dem Start
void ASTBGameMode::AddJet(const FVector& From, const FVector& To, float Rise)
{
	const float Gravity = 980.f;
	const float Up = FMath::Sqrt(2.f * Rise / Gravity);
	const float Down = FMath::Sqrt(2.f * FMath::Max(1.f, static_cast<float>(From.Z - To.Z) + Rise) / Gravity);
	FSTBJet Jet;
	Jet.From = From;
	Jet.Time = Up + Down;
	Jet.Velocity = FVector((To.X - From.X) / Jet.Time, (To.Y - From.Y) / Jet.Time, Gravity * Up);
	Jets.Add(Jet);
}

void ASTBGameMode::UpdateFountains(float DeltaSeconds)
{
	const int32 Drops = 60;
	if (Jets.Num() == 0 || GetWorld()->IsPaused())
	{
		return;
	}
	if (!Spray.IsValid())
	{
		AActor* Holder = GetWorld()->SpawnActor<AActor>();
		UInstancedStaticMeshComponent* Comp = NewObject<UInstancedStaticMeshComponent>(Holder);
		Holder->SetRootComponent(Comp);
		Comp->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
		UMaterialInterface* Water = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Umgebung/M_STBStrahl.M_STBStrahl"));
		Comp->SetMaterial(0, Water ? Water : FarbMat(TEXT("Putz"), FLinearColor(0.55f, 0.75f, 0.85f), 0.08f, 0.12f));
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetCastShadow(false);
		Comp->RegisterComponent();
		TArray<FTransform> Start;
		Start.Init(FTransform(FQuat::Identity, FVector(0.f, 0.f, -5000.f), FVector(0.01f)), Jets.Num() * Drops);
		Comp->AddInstances(Start, false, true);
		Spray = Comp;
	}
	SprayClock = FMath::Fmod(SprayClock + DeltaSeconds, 3600.f);
	TArray<FTransform> Now;
	Now.Reserve(Jets.Num() * Drops);
	for (int32 j = 0; j < Jets.Num(); ++j)
	{
		const FSTBJet& Jet = Jets[j];
		for (int32 i = 0; i < Drops; ++i)
		{
			const float Wobble = FMath::Frac(i * 0.618f + j * 0.37f);
			const float T = FMath::Fmod(SprayClock + (i + Wobble * 0.6f) * Jet.Time / Drops, Jet.Time);
			const FVector Speed = Jet.Velocity - FVector(0.f, 0.f, 980.f * T);
			const FVector At = Jet.From + Jet.Velocity * T - FVector(0.f, 0.f, 490.f * T * T)
				+ FVector(Wobble - 0.5f, FMath::Frac(Wobble * 7.f) - 0.5f, 0.f) * 4.f * (T / Jet.Time);
			const float Size = 0.022f + 0.012f * Wobble;
			Now.Emplace(FRotationMatrix::MakeFromZ(Speed).ToQuat(), At, FVector(Size, Size, Size * 4.5f));
		}
	}
	Spray->BatchUpdateInstancesTransforms(0, Now, true, true, true);
}
