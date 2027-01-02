// Der Spieltag: Kinderzimmer, Route wählen, Schicht fahren, Abrechnung, Opas Schulden, Speichern, Notizbuch, Dorf-Register.
#include "STBGameMode.h"
#include "STBRaum.h"
#include "Animation/AnimSequence.h"
#include "STBHud.h"
#include "STBAudio.h"
#include "STBDialog.h"
#include "STBLines.h"
#include "STBBus.h"
#include "STBShapes.h"
#include "STBProps.h"
#include "STBWalker.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/LightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/PointLight.h"
#include "Engine/SkyLight.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/Engine.h"
#include "Engine/TextRenderActor.h"
#include "Misc/ConfigCacheIni.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

using namespace STBLines;

namespace
{
	// Empfängt echte Tastaturzeichen inkl. Umlaute (Ä, Ö, Ü, ß) direkt von Windows/Slate beim Umbenennen
	class FSTBCharCatcher : public IInputProcessor
	{
	public:
		explicit FSTBCharCatcher(ASTBGameMode* InOwner) : Owner(InOwner) {}
		virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override {}
		virtual const TCHAR* GetDebugName() const override { return TEXT("STBCharCatcher"); }
		virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override
		{
			ASTBGameMode* Game = Owner.Get();
			if (!Game || !Game->IsRenamingCompany())
			{
				return false;
			}
			const FKey Key = InKeyEvent.GetKey();
			if (Key == EKeys::Enter || Key == EKeys::Escape || Key == EKeys::BackSpace)
			{
				return false;
			}
			const uint32 Raw = InKeyEvent.GetCharacter();
			if (Raw < 32 || Raw == 127)
			{
				return false;
			}
			const bool bShift = InKeyEvent.IsShiftDown();
			TCHAR Ch = static_cast<TCHAR>(Raw);
			if (bShift && Ch == TEXT('6')) { Ch = TEXT('&'); }
			else if (bShift && Ch == TEXT('1')) { Ch = TEXT('!'); }
			else if (Ch >= TEXT('A') && Ch <= TEXT('Z')) { Ch = bShift ? Ch : static_cast<TCHAR>(Ch - TEXT('A') + TEXT('a')); }
			else if (Ch >= TEXT('a') && Ch <= TEXT('z')) { Ch = bShift ? static_cast<TCHAR>(Ch - TEXT('a') + TEXT('A')) : Ch; }
			else if (Ch == 0x00C4 || Ch == 0x00E4) { Ch = bShift ? static_cast<TCHAR>(0x00C4) : static_cast<TCHAR>(0x00E4); }
			else if (Ch == 0x00D6 || Ch == 0x00F6) { Ch = bShift ? static_cast<TCHAR>(0x00D6) : static_cast<TCHAR>(0x00F6); }
			else if (Ch == 0x00DC || Ch == 0x00FC) { Ch = bShift ? static_cast<TCHAR>(0x00DC) : static_cast<TCHAR>(0x00FC); }
			Game->OnRenameChar(Ch);
			return true;
		}
	private:
		TWeakObjectPtr<ASTBGameMode> Owner;
	};
	struct FShiftRoute
	{
		const TCHAR* Name;
		const TCHAR* Info;
		int32 StartHour;
		int32 Pay;          // Gemeindeauftrag, wenn alle Halte geschafft sind
		int32 Count;
		int32 Stops[8];     // 0 Hauptplatz, 1 Wirtshaus, 2 Schule, 3 Gewerbegebiet
	};

	const FShiftRoute Routes[] =
	{
		{ TEXT("Dorfrunde"), TEXT("kurz und gemütlich"), 6, 1000, 5, { 0, 1, 2, 3, 0 } },
		{ TEXT("Schulfahrt"), TEXT("länger, Kinder bei der Schule"), 7, 1200, 7, { 0, 1, 2, 3, 0, 1, 2 } },
		{ TEXT("Nachtlinie"), TEXT("Nacht, Diebe und Franzi"), 20, 1400, 6, { 0, 1, 2, 3, 0, 1 } },
		{ TEXT("Bergstrecke"), TEXT("Walters legendäre Serpentine hoch zum Aussicht Bergpass"), 9, 1950, 6, { 0, 1, 4, 1, 2, 0 } },
		{ TEXT("Zeltfest-Shuttle"), TEXT("Abendkurs für Ferdl, voller Bus"), 18, 1550, 7, { 0, 1, 0, 2, 1, 3, 1 } },
	};
	constexpr int32 RouteCount = static_cast<int32>(UE_ARRAY_COUNT(Routes));

	constexpr float MinutesPerSecond = 0.5f; // Spieluhr: 1 Sekunde = eine halbe Minute

	// Fahrplan: so schnell muss man im Schnitt sein, dazu Zeit zum Halten (zum Nachstellen)
	constexpr float PlanSpeed = 700.f; // cm je Sekunde, etwa 25 km/h
	constexpr float PlanStop = 10.f;   // Sekunden je Halt
	const FVector RoomAt(-7000.f, -7000.f, 0.f);

	// Wochenrate für Opas Schulden (Tab "Zahlen")
	int32 WeekRate(int32 Week)
	{
		if (Week <= 2) { return 1000; }
		if (Week <= 4) { return 1500; }
		if (Week <= 8) { return 1750; }
		if (Week <= 16) { return 2500; }
		if (Week <= 24) { return 3000; }
		return 0;
	}

	const TCHAR* Story(int32 Id, int32 Day)
	{
		if (Id == 1)
		{
			if (Day == 1) { return TEXT("Du steigst im Regen aus dem Bus, und der Erste, der dich erkennt, lacht."); }
			if (Day <= 6) { return TEXT("Mama fragt, wie lange du bleibst. Das Bett ist zu kurz."); }
			if (Day <= 18) { return TEXT("Rudi Kranz bietet dir Arbeit an. Die Bedingungen sind mies."); }
			return TEXT("Im Dorf reden sie, was in der Großstadt wirklich passiert ist.");
		}
		if (Id == 2)
		{
			if (Day == 1) { return TEXT("Die Ziehung am PC im Kinderzimmer. Unten schreit Papa. 500.000 Euro!"); }
			if (Day <= 6) { return TEXT("Geheim halten? Am nächsten Morgen weiß es schon die Bäckerei."); }
			if (Day <= 18) { return TEXT("Vereine, Verwandte und Erfinder stehen Schlange. Alle wollen Geld."); }
			return TEXT("Ein charmanter Berater hat eine sichere Anlage. Schau genau hin.");
		}
		if (Day == 1) { return TEXT("Testamentseröffnung: Alle erwarten ein Sparbuch. Opa hinterlässt dir Schlüssel, einen alten Bus und 80.000 Euro Schulden."); }
		if (Day == 2) { return TEXT("Im Staub liegt Opas Notizbuch. Lauter Namen und Beträge. Wofür hat er so viel Geld gebraucht?"); }
		if (Day <= 4) { return TEXT("Oma Resi: Beim Opa hab ich immer anschreiben dürfen, gell?"); }
		if (Day <= 6) { return TEXT("Am Samstag will die Bank die erste Rate. Frau Pichler vergisst nichts."); }
		if (Day <= 12) { return TEXT("Rudi Kranz: Ich zahl alle deine Schulden. Du musst mir nur alles verkaufen."); }
		if (Day <= 24) { return TEXT("Frau Pichler: Bis zum Herbst will ich 5.000 Euro auf meinem Tisch sehen."); }
		if (Day <= 48) { return TEXT("Die Namen im Notizbuch: Leute, denen Opa heimlich geholfen hat."); }
		return TEXT("Die Stadt redet über dich. Diesmal gut, wenn dein Ruf passt.");
	}

	// Stadt zu Fuß
	// 6 attraktive, freie Baugründe in ganz Bad Radau (kaufbar & mit echten 3D-Gebäuden bebaubar!)
	struct FRealEstatePlot
	{
		const TCHAR* Name;
		const TCHAR* Desc;
		float X;
		float Y;
		float Yaw;
		int32 LandPrice;
	};

	const FRealEstatePlot RealEstatePlots[ASTBGameMode::PlotCount] =
	{
		{ TEXT("Baugrund Hauptstraße West"), TEXT("Direkt an der Hauptstraße nahe Daheim – top Einsteiger-Grund!"),  3580.f,  1520.f, -90.f, 2200 },
		{ TEXT("Seeblick-Grundstück West"),  TEXT("Traumlage direkt an der Seestraße mit Blick auf den See!"),      4800.f, 17520.f, -90.f, 4500 },
		{ TEXT("Seeblick-Grundstück Ost"),   TEXT("Sonniges Seegrundstück an der Seestraße!"),                       9600.f, 17520.f, -90.f, 4800 },
		{ TEXT("Baugrund Am Kirchweg"),      TEXT("Ruhige Zentrumslage zwischen Kirche und Seestraße."),             6800.f, 14450.f,  90.f, 3500 },
		{ TEXT("Thermen-Baugrund"),          TEXT("Bestlage an der Kirchstraße gleich bei der Therme Bad Radau!"),  17550.f, 11900.f, 180.f, 4200 },
		{ TEXT("Sonnenhang Kirchstraße"),    TEXT("Schöner Grund nahe See und Volksschule im Norden."),             14520.f, 27800.f,   0.f, 3800 },
	};

	struct FPlotBuildingType
	{
		const TCHAR* Name;
		const TCHAR* MeshKey;
		const TCHAR* SignText;
		int32 BuildPrice;
		int32 DailyRent;
		int32 RufBonus;
		float Depth;
		float Width;
		float Height;
	};

	const FPlotBuildingType PlotBuildings[3] =
	{
		{ TEXT("Alpen-Ferienhaus"),      TEXT("Wohnhaus_A"),  TEXT("DEIN FERIENHAUS"),   3500, 110,  4, 760.f,  960.f, 540.f },
		{ TEXT("Dorf-Pension Bad Radau"),TEXT("Wohnhaus_B"),  TEXT("DEINE PENSION"),     6500, 220,  7, 820.f, 1080.f, 610.f },
		{ TEXT("Alpen-Chalet & Café"),   TEXT("Berggasthof"), TEXT("DEIN CHALET-CAFE"), 10000, 360, 11, 900.f, 1220.f, 650.f },
	};

	FVector PlotSignPosition(int32 PlotIndex)
	{
		const FRealEstatePlot& P = RealEstatePlots[FMath::Clamp(PlotIndex, 0, ASTBGameMode::PlotCount - 1)];
		const FRotator Rot(0.f, P.Yaw, 0.f);
		return FVector(P.X, P.Y, 0.f) + Rot.RotateVector(FVector(520.f, 0.f, 0.f));
	}

	// 8 weitere vollwertig betretbare & eingerichtete Dorfgebäude (Store-Index 11..18 in STBStore.cpp!)
	struct FExtraDoor { int32 StoreIndex; const TCHAR* Name; float X; float Y; };
	const FExtraDoor ExtraDoors[] =
	{
		{ 11, TEXT("Pfarrkirche Bad Radau"),    8975.f,  8680.f },
		{ 12, TEXT("Gemeindeamt & Bauamt"),    11480.f,  7750.f },
		{ 13, TEXT("Ordination Dr. Amara"),    11800.f,  -900.f },
		{ 14, TEXT("Polizeiwache Bad Radau"),  10850.f,  1540.f },
		{ 15, TEXT("Feuerwehrhaus Bad Radau"), 13800.f,   940.f },
		{ 16, TEXT("Pfandleihe Ziegler"),       5800.f,  -900.f },
		{ 17, TEXT("Therme Bad Radau"),        20200.f,  8220.f },
		{ 18, TEXT("Volksschule Bad Radau"),   19600.f, 30080.f },
	};

	// Sofort bezugsfertiges Miet-Haus (Hauptstraße Süd direkt gegenüber von Daheim, 85 €/Tag!)
	const FVector RentHouseDoor(2680.f, -900.f, 90.f);
	const FVector OwnHouseAt(-7000.f, 2000.f, 0.f);

	struct FSelfBuildStage
	{
		const TCHAR* Name;
		int32 Price;
		int32 RufGain;
		const TCHAR* Note;
	};
	const FSelfBuildStage SelfBuildStages[5] =
	{
		{ TEXT("Stufe 1: Fundament & Bodenplatte"),       1500, 2, TEXT("Grundstein legen für dein eigenes Wohnhaus") },
		{ TEXT("Stufe 2: Rohbau, Wände & Dachstuhl"),     3500, 4, TEXT("Dein echtes 3D-Alpenhaus wächst in die Höhe!") },
		{ TEXT("Stufe 3: Wohnzimmer & Einbauküche"),      2500, 4, TEXT("Ab jetzt betretbar & bezugsfertig zum Wohnen!") },
		{ TEXT("Stufe 4: Schlafzimmer, Bad & Firmen-PC"), 2500, 5, TEXT("Vollwertiges Eigenheim inkl. eigenem Büro!") },
		{ TEXT("Stufe 5: Luxus-Kamin & Garten-Oase"),     3000, 8, TEXT("Traumhaus komplett (+50 €/Tag Lebensqualitäts-Bonus!)") },
	};

	const FVector HomeDoor(1100.f, 950.f, 90.f);
	const FVector BusSpot(-2600.f, 0.f, 90.f); // Vorplatz der blauen Busdepot-Halle abseits der Hauptstraße

	struct FTownPlace
	{
		const TCHAR* Sign;
		float CX;       // Gebäude-Mittelpunkt X
		float CY;       // Gebäude-Mittelpunkt Y
		float DoorX;    // Eingang / Interaktionspunkt X
		float DoorY;    // Eingang / Interaktionspunkt Y
		float FaceYaw;  // Richtung der Fassade (0 = +X, 90 = +Y, 180 = -X, -90 = -Y)
		float Depth;    // Tiefe senkrecht zur Fassade
		float Width;    // Breite entlang der Fassade
		FLinearColor Color;
		FLinearColor WallColor;
	};

	// Exakt nach dem Dorfplatz-Foto + sinnvoll aufgeteilt über die große 320 x 320 m Karte!
	const FTownPlace Places[] =
	{
		{ TEXT("BÄCKEREI"),     4850.f,  5650.f,  5420.f,  5650.f,   0.f, 840.f, 1120.f, FLinearColor(0.76f, 0.16f, 0.12f), FLinearColor(0.90f, 0.84f, 0.68f) },
		{ TEXT("WIRTSHAUS"),    4850.f,  3250.f,  5420.f,  3250.f,   0.f, 860.f, 1340.f, FLinearColor(0.44f, 0.24f, 0.10f), FLinearColor(0.92f, 0.90f, 0.84f) },
		{ TEXT("BANK"),        12250.f,  6200.f, 11680.f,  6200.f, 180.f, 820.f, 1220.f, FLinearColor(0.04f, 0.16f, 0.48f), FLinearColor(0.90f, 0.88f, 0.82f) },
		{ TEXT("TRAFIK"),       6200.f,  7950.f,  6200.f,  7380.f, -90.f, 820.f, 1160.f, FLinearColor(0.07f, 0.34f, 0.12f), FLinearColor(0.74f, 0.78f, 0.64f) },
		{ TEXT("FRISEUR"),      3600.f, -1450.f,  3600.f,  -920.f,  90.f, 760.f,  960.f, FLinearColor(0.64f, 0.08f, 0.34f), FLinearColor(0.91f, 0.84f, 0.85f) },
		{ TEXT("IMBISS"),       7350.f,  1750.f,  7350.f,  2320.f,  90.f, 840.f, 1320.f, FLinearColor(0.74f, 0.14f, 0.06f), FLinearColor(0.91f, 0.87f, 0.78f) },
		{ TEXT("LEBENSMITTEL"),12250.f,  4100.f, 11680.f,  4100.f, 180.f, 820.f, 1160.f, FLinearColor(0.04f, 0.32f, 0.24f), FLinearColor(0.84f, 0.68f, 0.38f) },
		{ TEXT("BAUMARKT"),    24200.f, 17500.f, 24200.f, 16920.f, -90.f, 860.f, 1300.f, FLinearColor(0.78f, 0.34f, 0.02f), FLinearColor(0.84f, 0.80f, 0.74f) },
		{ TEXT("TANKSTELLE"),  19600.f,  1560.f, 19600.f,   940.f, -90.f, 920.f, 1480.f, FLinearColor(0.04f, 0.22f, 0.62f), FLinearColor(0.92f, 0.93f, 0.95f) },
		{ TEXT("WERKSTATT"),   23200.f,  1500.f, 23200.f,   920.f, -90.f, 840.f, 1240.f, FLinearColor(0.14f, 0.16f, 0.20f), FLinearColor(0.80f, 0.81f, 0.83f) },
		{ TEXT("AUTOHAUS"),    23200.f, -1810.f, 23200.f, -1260.f,  90.f, 800.f, 1200.f, FLinearColor(0.03f, 0.28f, 0.38f), FLinearColor(0.86f, 0.89f, 0.92f) },
	};

	struct FTownPerson
	{
		int32 Figure;
		float X;
		float Y;
	};

	// Dorfbewohner beleben den großen Dorfplatz, Gastgärten, Hauptstraße, Therme & Geschäfte
	const FTownPerson Townsfolk[] =
	{
		{ Resi, 7550.f, 4950.f }, { Franzi, 7100.f, 3850.f }, { Gruber, 9650.f, 4950.f },
		{ Nicole, 3600.f, -720.f }, { Karl, 4900.f, -720.f }, { Sepp, 2400.f, 720.f },
		{ Leni, 5750.f, 5650.f }, { Hanni, 5750.f, 3250.f }, { Moser, 8600.f, 6450.f },
		{ Toni, 22600.f, 720.f }, { Benedikt, 8975.f, 7650.f }, { Kranz, 11100.f, 6200.f },
		{ Walter, 3600.f, 720.f }, { Gerti, 6400.f, 7050.f }, { Alex, 11400.f, 4100.f },
		{ Mehmet, 7350.f, 2650.f }, { Jessi, 19600.f, 720.f }, { Hubert, 11060.f, 1660.f },
		{ Kevin, 6900.f, 4500.f }, { Mia, 8150.f, 3500.f }, { Tobi, 9050.f, 3500.f },
		{ Pichler, 11050.f, 5650.f }, { Ziegler, 9850.f, 6100.f }, { Mario, 23200.f, -1220.f },
		{ Amara, 18200.f, 6200.f }, { Sabine, 19600.f, 28300.f }, { Ferdl, 24200.f, 16720.f },
		{ Lisa, 8100.f, 5750.f }, { Dominik, 21400.f, -720.f }, { Guest, 19800.f, 6000.f },
	};

	struct FNotebookNote
	{
		int32 Figure;
		int32 Amount;
		const TCHAR* Secret;
	};

	const FNotebookNote NotebookNotes[] =
	{
		{ Resi, 5000, TEXT("Opa hat Oma Resi jahrelang anschreiben lassen und ihr einen Brief hinterlassen.") },
		{ Karl, 8000, TEXT("Mappe 17 im Grundbuch: Opa hat für eine alte Dorfstraße gebürgt.") },
		{ Kranz, 25000, TEXT("Als Rudi Kranz noch Löcher in den Schuhen hatte, lieh ihm Opa das Startkapital.") },
		{ Benedikt, 7000, TEXT("Jedes Jahr eine anonyme Spende fürs Kirchendach – damit die Orgel trocken bleibt.") },
		{ Pichler, 6000, TEXT("Opa hat kleine Raten für andere Leute in der Bank stillschweigend ausgeglichen.") },
		{ Ziegler, 9000, TEXT("Im Tresor liegt Opas Taschenuhr mit dem Sprung im Glas als Pfand für einen Freund.") },
		{ Hanni, 8000, TEXT("Im Wirtshaus hat Opa am Stammtisch immer die Zeche für jene gezahlt, die nichts hatten.") },
		{ Sepp, 12000, TEXT("In zwei schlechten Erntejahren hat Opa dem Sepp heimlich das Futter vorgestreckt.") },
	};

	AActor* SpawnLabel(UWorld* World, const FVector& At, float Yaw, const TCHAR* Text, float Size)
	{
		ATextRenderActor* Label = World->SpawnActor<ATextRenderActor>(At, FRotator(0.f, Yaw, 0.f));
		if (Label)
		{
			UTextRenderComponent* Render = Label->GetTextRender();
			Render->SetText(FText::FromString(Text));
			Render->SetWorldSize(Size);
			Render->SetHorizontalAlignment(EHTA_Center);
			Render->SetTextRenderColor(FColor::White);
			Render->SetMobility(EComponentMobility::Movable); // Schilder gehen mit den Leuten mit
		}
		return Label;
	}

	// Edles, direkt an der Hausfassade/Gasse montiertes österreichisches Emaille-Wandschild (kein störender Pfosten in der Wiese!)
	AActor* SpawnShopPlaque(UWorld* World, const FVector& At, float FaceYaw, const TCHAR* Title, const FLinearColor& AccentColor)
	{
		// geschnitztes Holzschild wie in der Wirtsstube: helles Brett, dunkler Rahmen, dunkle Schrift
		const FRotator Rot(0.f, FaceYaw, 0.f);
		const int32 Len = FCString::Strlen(Title);
		const float BoardW = FMath::Clamp(70.f + Len * 15.f, 180.f, 340.f);
		const float TextSz = FMath::Min(34.f, (BoardW - 30.f) / (Len * 0.55f));
		auto Put = [&](const FVector& Off, const FVector& Sz, const FLinearColor& Col)
		{
			AActor* Part = STBShapes::BoxRot(World, At + Rot.RotateVector(Off), Sz, Rot, Col, false);
			STBShapes::ApplyMaterialColor(Part, TEXT("/Game/Umgebung/MI_STBFarbe_Maserung.MI_STBFarbe_Maserung"), Col);
		};
		Put(FVector(-17.f, 0.f, 256.f), FVector(8.f, BoardW + 14.f, 56.f), FLinearColor(0.09f, 0.035f, 0.01f));
		Put(FVector(-13.f, 0.f, 256.f), FVector(8.f, BoardW, 44.f), FLinearColor(0.50f, 0.27f, 0.075f));
		AActor* FrontLbl = SpawnLabel(World, At + Rot.RotateVector(FVector(-8.f, 0.f, 256.f - TextSz * 0.38f)), FaceYaw, Title, TextSz);
		if (ATextRenderActor* F = Cast<ATextRenderActor>(FrontLbl))
		{
			F->GetTextRender()->SetTextRenderColor(FColor(45, 20, 6));
		}
		return FrontLbl;
	}

	// Holz-Wegweiser: Pfosten mit Dach und zwei Pfeilbrettern, die Schrift sitzt direkt auf dem Brett
	void SpawnSignpost(UWorld* World, const FVector& At, const TCHAR* LeftText, const TCHAR* RightText)
	{
		const FLinearColor PostWood(0.22f, 0.12f, 0.04f);
		const FLinearColor BoardWood(0.46f, 0.27f, 0.10f);

		STBShapes::Box(World, At + FVector(0.f, 0.f, 140.f), FVector(18.f, 18.f, 280.f), PostWood, false);
		STBShapes::BoxRot(World, At + FVector(-22.f, 0.f, 289.f), FVector(58.f, 44.f, 7.f), FRotator(28.f, 0.f, 0.f), PostWood, false);
		STBShapes::BoxRot(World, At + FVector(22.f, 0.f, 289.f), FVector(58.f, 44.f, 7.f), FRotator(-28.f, 0.f, 0.f), PostWood, false);

		auto Board = [&](float Dir, float Z, const TCHAR* Text)
		{
			const FVector Center = At + FVector(Dir * 90.f, 0.f, Z);
			STBShapes::Box(World, Center, FVector(164.f, 8.f, 34.f), BoardWood, false);
			STBShapes::BoxRot(World, Center + FVector(Dir * 82.f, 0.f, 0.f), FVector(24.f, 7.9f, 24.f), FRotator(45.f, 0.f, 0.f), BoardWood, false);
			for (const float Face : { -1.f, 1.f })
			{
				if (ATextRenderActor* Label = Cast<ATextRenderActor>(SpawnLabel(World, Center + FVector(0.f, Face * 5.f, -9.f), Face * 90.f, Text, 17.f)))
				{
					Label->GetTextRender()->SetTextRenderColor(FColor(255, 244, 214));
				}
			}
		};
		Board(-1.f, 238.f, LeftText);
		Board(1.f, 196.f, RightText);
	}
}

// ------------------------------------------------------------------ Speicherplätze (3 Slots)

FString ASTBGameMode::SlotFile(int32 Slot) const
{
	return FPaths::Combine(FPaths::ProjectSavedDir(), FString::Printf(TEXT("Spielstand_%d.txt"), FMath::Clamp(Slot, 0, 2) + 1));
}

void ASTBGameMode::MigrateLegacySave()
{
	const FString LegacyPath = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Spielstand.txt"));
	const FString Slot1Path = SlotFile(0);
	FString Data;
	if (!FFileHelper::LoadFileToString(Data, *Slot1Path) && FFileHelper::LoadFileToString(Data, *LegacyPath))
	{
		FFileHelper::SaveStringToFile(Data, *Slot1Path);
		const TCHAR* Keys[] = {
			TEXT("Branche"), TEXT("Wochenmenue"), TEXT("MenueWoche"), TEXT("Anschaffungen"),
			TEXT("BusZustand"), TEXT("Szenen"), TEXT("Antworten"), TEXT("Ereignis"),
			TEXT("Gestern"), TEXT("Erfahrung"), TEXT("Faehigkeiten"), TEXT("NotizbuchBonus"),
			TEXT("Haus"), TEXT("HausWand"), TEXT("HausDach"), TEXT("Partner"),
			TEXT("Beziehung"), TEXT("LiebeTag"), TEXT("BabyTag"),
			TEXT("Delikte"), TEXT("DeliktTag"), TEXT("Bitte"), TEXT("BittenA"),
			TEXT("BittenB"), TEXT("Jahreszeitgewinn"), TEXT("Steuertag"), TEXT("Ausbau")
		};
		for (const TCHAR* Key : Keys)
		{
			int32 Val = 0;
			if (GConfig->GetInt(TEXT("SmallTownBoss"), Key, Val, GGameUserSettingsIni))
			{
				GConfig->SetInt(TEXT("SmallTownBoss_Slot0"), Key, Val, GGameUserSettingsIni);
			}
		}
		GConfig->Flush(false, GGameUserSettingsIni);
	}
}

void ASTBGameMode::GetSlotSummary(int32 Slot, bool& bOutExists, int32& OutDay, int32& OutStory, int32& OutAccount) const
{
	bOutExists = false;
	OutDay = 1;
	OutStory = 0;
	OutAccount = 0;
	FString Data;
	if (!FFileHelper::LoadFileToString(Data, *SlotFile(Slot)))
	{
		return;
	}
	TArray<FString> Fields;
	Data.ParseIntoArray(Fields, TEXT(";"), true);
	if (Fields.Num() < 7 || FCString::Atoi(*Fields[0]) != 2)
	{
		return;
	}
	bOutExists = true;
	OutDay = FMath::Max(1, FCString::Atoi(*Fields[1]));
	OutAccount = FCString::Atoi(*Fields[2]);
	OutStory = FMath::Clamp(FCString::Atoi(*Fields[6]), 0, 2);
}

// ------------------------------------------------------------------ HUD-Helfer & Status

FString ASTBGameMode::GetSeasonName() const
{
	const TCHAR* const Names[] = { TEXT("Sommer"), TEXT("Herbst"), TEXT("Winter"), TEXT("Frühling") };
	return Names[Season()];
}

FString ASTBGameMode::GetStatusLine() const
{
	if (Phase == 1)
	{
		const ASTBBus* Bus = BusRef.Get();
		const int32 Kmh = Bus ? FMath::RoundToInt(FMath::Abs(Bus->GetSpeed()) * 0.036f) : 0;
		const int32 MaxS = Bus ? Bus->ActiveSeatCount() : 10;
		return FString::Printf(TEXT("%s (%s)   |   Fahrgäste: %d/%d   |   Kassa: %d €   |   %d km/h"),
			Routes[Route].Name, *ClockText(ShiftSeconds), Riders.Num(), MaxS, Money, Kmh);
	}
	if (bInn)
	{
		if (bHanniRuns)
		{
			return TEXT("Wirtshaus   |   Hanni führt (8 bis 23 Uhr)");
		}
		return bInnOpen
			? FString::Printf(TEXT("Wirtshaus   |   Gäste: %d/%d (zufrieden %d)   |   Kassa: %d €"), GuestsCome, GuestsTotal, GuestsServed, Money)
			: TEXT("Wirtshaus (geschlossen)");
	}
	if (bGarage)
	{
		return bGarageOpen
			? FString::Printf(TEXT("Werkstatt   |   Autos: %d/%d (fertig %d)   |   Kassa: %d €"), JobsCome, JobsTotal, JobsDone, Money)
			: TEXT("Werkstatt (geschlossen)");
	}
	if (bDrivingPrivateCar)
	{
		const ASTBBus* Bus = BusRef.Get();
		const int32 Kmh = Bus ? FMath::RoundToInt(FMath::Abs(Bus->GetSpeed()) * 0.036f) : 0;
		return FString::Printf(TEXT("Privatauto: %s   |   %d km/h   |   E: Aussteigen"), *GetCarName(ActiveCarKind), Kmh);
	}
	const FString BusTag = bModernBus ? FString::Printf(TEXT("Reisebus (14 Sitze, %d %%)"), BusHealth) : FString::Printf(TEXT("Bus (%d %%)"), BusHealth);
	const FString SavTag = SavingsAccount > 0 ? FString::Printf(TEXT("   |   Sparbuch: %d €"), SavingsAccount) : FString();
	const int32 RentToday = DailyPlotIncome();
	const FString PlotTag = RentToday > 0 ? FString::Printf(TEXT("   |   Immobilien: +%d €/Tag"), RentToday) : FString();
	return FString::Printf(TEXT("Slot %d  |  %s  |  %s%s%s"),
		SaveSlot + 1, Branch == 1 ? TEXT("Wirt") : Branch == 2 ? TEXT("Werkstatt-Chef") : TEXT("Bus & Taxi"), *BusTag, *SavTag, *PlotTag);
}

bool ASTBGameMode::GetMinimapGoal(FVector2D& OutGoalPos) const
{
	if (Phase == 1 && (TaxiStage == 2 || TaxiStage == 3))
	{
		const int32 StopIdx = TaxiStage == 2 ? TaxiFromStop : TaxiToStop;
		if (Stops.IsValidIndex(StopIdx))
		{
			OutGoalPos = FVector2D(static_cast<float>(Stops[StopIdx].Location.X), static_cast<float>(Stops[StopIdx].Location.Y));
			return true;
		}
	}
	if (!bHasGoal)
	{
		return false;
	}
	OutGoalPos = FVector2D(static_cast<float>(ActiveGoal.X), static_cast<float>(ActiveGoal.Y));
	return true;
}

void ASTBGameMode::SaveTutorial()
{
	GConfig->SetInt(*SlotSection(), TEXT("TutorialSchritt"), TutorialStep, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void ASTBGameMode::AdvanceTutorial(int32 MinNextStep)
{
	if (TutorialStep >= 7 || MinNextStep <= TutorialStep)
	{
		return;
	}
	TutorialStep = FMath::Clamp(MinNextStep, 0, 7);
	SaveTutorial();
	if (Audio)
	{
		Audio->Play(ASTBAudio::Door, TutorialStep >= 7 ? TEXT("muenze") : TEXT("piep"), 0.45f);
	}
	if (TutorialStep >= 7)
	{
		Account += 100;
		AddXP(50);
		SaveGame();
		Tell(TEXT("TUTORIAL ABGESCHLOSSEN! (+100 Euro Startbonus & +50 XP) — Viel Erfolg in Bad Radau!"), FColor::Green);
	}
}

void ASTBGameMode::UpdateTutorial(APlayerController* PC)
{
	if (!IsTutorialActive() || Phase == 3 || Phase == 6 || Phase == 7 || IsMenu() || IsRenamingCompany())
	{
		return;
	}
	if (PC && PC->WasInputKeyJustPressed(EKeys::F1))
	{
		bTutorialCollapsed = !bTutorialCollapsed;
	}
	if (TutorialStep == 0 && bAtPC)
	{
		AdvanceTutorial(1);
	}
	else if (TutorialStep == 1 && bOutside && (Branch != 0 || PlannedRoute >= 0))
	{
		AdvanceTutorial(2);
	}
	else if (TutorialStep == 2 && (Phase == 1 || bInn || bGarage))
	{
		AdvanceTutorial(3);
	}
	else if (TutorialStep == 3)
	{
		const bool bBusDone = (Phase == 1 && (Progress >= 1 || DayRides >= 1));
		const bool bInnDone = (bInn && GuestsServed >= 1);
		const bool bGarDone = (bGarage && JobsDone >= 1);
		if (bBusDone || bInnDone || bGarDone)
		{
			AdvanceTutorial(4);
		}
	}
	else if (TutorialStep == 4 && (Phase == 2 || Day >= 2))
	{
		AdvanceTutorial(5);
	}
	else if (TutorialStep == 5 && ChatWith >= 0)
	{
		AdvanceTutorial(6);
	}
	else if (TutorialStep == 6)
	{
		if (bSkillMenu)
		{
			bTutorialSawTree = true;
		}
		if (SkillSum() > 0 || (bTutorialSawTree && !bSkillMenu))
		{
			AdvanceTutorial(7);
		}
	}
}

void ASTBGameMode::GetTutorialHudInfo(FString& OutMentor, FString& OutTitle, FString& OutBody, int32& OutStep, int32& OutTotal) const
{
	OutStep = FMath::Clamp(TutorialStep + 1, 1, 7);
	OutTotal = 7;
	const FString BranchMentor = Branch == 1 ? TEXT("Wirtin Hanni") : Branch == 2 ? TEXT("Mechaniker Toni") : TEXT("Altfahrer Walter");
	const FString FirmName = GetCompanyName(Branch);

	switch (TutorialStep)
	{
	case 0:
		OutMentor = TEXT("Mama Monika");
		OutTitle = TEXT("1. An deinen PC gehen");
		OutBody = TEXT("Lauf im Kinderzimmer zum Schreibtisch und drücke E. Am PC planst du deinen Tag, siehst ins Dorf-Register und benennst unter 'I' deine Firmengebäude.");
		break;
	case 1:
		OutMentor = TEXT("Mama Monika");
		if (Branch == 0)
		{
			OutTitle = TEXT("2. Route wählen & hinausgehen");
			OutBody = TEXT("Wähle am PC deine erste Bus-Route (z. B. 1 Dorfrunde) und geh danach durch die Haustür auf die Straße. Tipp: Unter 'I' kannst du dein Busdepot umbenennen!");
		}
		else
		{
			OutTitle = TEXT("2. Hinaus nach Bad Radau");
			OutBody = FString::Printf(TEXT("Schau kurz unter 'I' (Firmennamen) oder verlass den PC mit E und geh durch die Haustür hinaus zu deinem Betrieb (%s)."), *FirmName);
		}
		break;
	case 2:
		OutMentor = BranchMentor;
		OutTitle = FString::Printf(TEXT("3. Zu %s gehen"), *FirmName);
		OutBody = Branch == 0
			? FString::Printf(TEXT("Folge den Holz-Wegweisern nach links (Westen) und dem Kompass oben zur blauen Halle (%s). Geh zum Bus und drücke E zum Einsteigen!"), *FirmName)
			: FString::Printf(TEXT("Folge den Holz-Wegweisern nach rechts (Osten) und dem Kompass oben zu %s und tritt mit E ein!"), *FirmName);
		break;
	case 3:
		OutMentor = BranchMentor;
		if (Branch == 0)
		{
			OutTitle = TEXT("4. Erste Haltestelle & Kassa");
			OutBody = TEXT("Fahren: W/S & A/D, Leertaste bremst. Fahr zur markierten Haltestelle, halte an und öffne die Tür mit E. Klicke in der Kassa das passende Rückgeld an!");
		}
		else if (Branch == 1)
		{
			OutTitle = TEXT("4. Ersten Gast bedienen");
			OutBody = TEXT("Wähle ein Wochenmenü, sperr mit ENTER auf! Zapfe an der Schank (1-3 halten), brate am Herd (1-2, mit E nehmen), bring's zum Tisch und kassiere per Maus.");
		}
		else
		{
			OutTitle = TEXT("4. Erstes Auto reparieren");
			OutBody = TEXT("Sperr mit ENTER auf! Geh zur Hebebühne, suche mit E den Schaden, hol das passende Ersatzteil im Lager (1-5), repariere und kassiere per Maus.");
		}
		break;
	case 4:
		OutMentor = BranchMentor;
		OutTitle = TEXT("5. Erste Schicht abschließen");
		OutBody = Branch == 0
			? TEXT("Fahre die übrigen Halte deiner Route ab (oder beende früh mit 2x ENTER) und schau dir deine erste Tagesabrechnung an.")
			: TEXT("Bedien die restlichen Kunden deiner ersten Schicht, bis abends automatisch deine erste Tagesabrechnung erscheint.");
		break;
	case 5:
		OutMentor = TEXT("Mama Monika");
		OutTitle = TEXT("6. Mit jemandem plaudern");
		OutBody = TEXT("Sprich draußen auf der Straße (oder daheim in der Küche) jemanden mit E an! Wer dich mag (ab 3 Herzen), verrät Geheimnisse und gibt dir Bitten.");
		break;
	default:
		OutMentor = BranchMentor;
		OutTitle = TEXT("7. Fähigkeitenbaum (Umschalt+F)");
		OutBody = TEXT("Drücke Umschalt + F! Du hast schon 1 freien Punkt zum Start — klicke auf ein weißes Feld für deinen ersten Bonus und hol dir +100 € Tutorial-Prämie!");
		break;
	}
}

bool ASTBGameMode::GetCompassInfo(FString& OutLabel, float& OutAngleDeg, int32& OutMeters) const
{
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn)
	{
		return false;
	}
	FVector TargetLoc = ActiveGoal;
	FString Label = ActiveGoalName;
	bool bActive = bHasGoal;

	// Während der Bus-Schicht: aktiver Taxi-Fahrgast (Abholung/Ziel) hat Vorrang, sobald Route fertig oder näher
	if (Phase == 1 && (TaxiStage == 2 || TaxiStage == 3))
	{
		const int32 StopIdx = TaxiStage == 2 ? TaxiFromStop : TaxiToStop;
		if (Stops.IsValidIndex(StopIdx))
		{
			if (!bActive || TaxiStage == 3)
			{
				TargetLoc = Stops[StopIdx].Location;
				Label = TaxiStage == 2
					? FString::Printf(TEXT("Taxi-Abholung: %s"), *Stops[StopIdx].Name)
					: FString::Printf(TEXT("Taxi-Ziel: %s"), *Stops[StopIdx].Name);
				bActive = true;
			}
		}
	}
	if (!bActive)
	{
		return false;
	}
	const FVector Delta = TargetLoc - Pawn->GetActorLocation();
	OutMeters = FMath::RoundToInt(static_cast<float>(Delta.Size2D()) / 100.f);
	const float TargetYaw = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X)));
	OutAngleDeg = FMath::UnwindDegrees(TargetYaw - static_cast<float>(Pawn->GetActorRotation().Yaw));
	OutLabel = Label;
	return true;
}

bool ASTBGameMode::IsBusOnFoot() const
{
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	return PC && Cast<ASTBWalker>(PC->GetPawn()) != nullptr;
}

FString ASTBGameMode::GetShiftHeader() const
{
	const FShiftRoute& Today = Routes[Route];
	const int32 Minutes = Today.StartHour * 60 + static_cast<int32>(ShiftSeconds * MinutesPerSecond);
	const int32 Hour = (Minutes / 60) % 24;
	return FString::Printf(TEXT("%s  —  Tag %d, %02d:%02d Uhr  (%d / %d Halte)"),
		Today.Name, Day, Hour, Minutes % 60, Progress, Today.Count);
}

FString ASTBGameMode::GetShiftNextStop(FLinearColor& OutColor) const
{
	const FShiftRoute& Today = Routes[Route];
	if (Progress >= Today.Count)
	{
		OutColor = FLinearColor(0.35f, 1.f, 0.45f);
		return TEXT("Alle Halte geschafft! Anhalten und ENTER für Feierabend drücken.");
	}
	const FSTBStop& Stop = Stops[Today.Stops[Progress]];
	const ASTBBus* Bus = BusRef.Get();
	const int32 Meters = Bus ? FMath::RoundToInt(static_cast<float>(FVector::Dist2D(Bus->GetActorLocation(), Stop.Location)) / 100.f) : 0;
	const float Left = Timetable.IsValidIndex(Progress) ? Timetable[Progress] + Excused - ShiftSeconds : 0.f;
	const FString Due = ClockText(Timetable.IsValidIndex(Progress) ? Timetable[Progress] + Excused : 0.f);
	const int32 Gap = FMath::RoundToInt(FMath::Abs(Left) * MinutesPerSecond);
	OutColor = Left < 0.f ? FLinearColor(1.f, 0.35f, 0.3f) : Left < 8.f ? FLinearColor(1.f, 0.85f, 0.2f) : FLinearColor(0.35f, 1.f, 0.45f);
	return FString::Printf(TEXT("Nächster Halt: %s (%d m)  |  Plan %s (%s %d min)"),
		*Stop.Name, Meters, *Due, Left < 0.f ? TEXT("zu spät seit") : TEXT("noch"), Gap);
}

FString ASTBGameMode::GetShiftAlert() const
{
	if (const ASTBBus* Bus = BusRef.Get())
	{
		if (Bus->IsBroken())
		{
			return TEXT("PANNE! Nur Notlauf — zur Werkstatt (-X) oder anhalten + T (Abschleppen, 30 €)");
		}
	}
	if (LateTime > 0.f)
	{
		return FString::Printf(TEXT("NACHZÜGLER läuft noch (%d s) — Tür offen lassen!"), FMath::CeilToInt(LateTime));
	}
	if (BellTime > 0.f)
	{
		const int32 Who = RiderById(BellId);
		const TCHAR* Name = Who != INDEX_NONE ? Figures[Riders[Who].Figure].Name : TEXT("Fahrgast");
		return FString::Printf(TEXT("HALTEWUNSCH: %s will raus! Anhalten & Tür öffnen (%d s)"), Name, FMath::CeilToInt(BellTime));
	}
	if (Piles.Num() > 0)
	{
		return FString::Printf(TEXT("GOASS-HAUFEN im Bus: %d! Anhalten, G (aufstehen), hingehen, 3x E putzen."), Piles.Num());
	}
	if (HenId >= 0)
	{
		return TEXT("DIE HENNE IST LOS! Anhalten, G (aufstehen) und fangen (E).");
	}
	if (TeethId >= 0)
	{
		return TEXT("GEBISS IM GANG! Anhalten, G (aufstehen) und aufheben (E).");
	}
	return FString();
}

int32 ASTBGameMode::GetBusChoiceMode() const
{
	if (DrunkTime > 0.f && RiderById(DrunkId) != INDEX_NONE)
	{
		return 1;
	}
	if (ControlTime > 0.f && RiderAt(ControlSeat) != INDEX_NONE && Riders[RiderAt(ControlSeat)].Ticket == 2)
	{
		return 2;
	}
	if ((DlgStep == 1 || DlgStep == 3) && RiderById(DlgId) != INDEX_NONE)
	{
		return 3;
	}
	if (ChoiceTime > 0.f && RiderAt(ChoiceSeat) != INDEX_NONE)
	{
		return 4;
	}
	return 0;
}

FString ASTBGameMode::GetBusChoiceTitle() const
{
	const int32 Mode = GetBusChoiceMode();
	if (Mode == 1)
	{
		const int32 Who = RiderById(DrunkId);
		return FString::Printf(TEXT("%s: \"Do wohn i! Lass mi raus!\""), Figures[Riders[Who].Figure].Name);
	}
	if (Mode == 2)
	{
		const int32 Caught = RiderAt(ControlSeat);
		return FString::Printf(TEXT("%s fährt ohne Fahrschein!"), Figures[Riders[Caught].Figure].Name);
	}
	if (Mode == 3)
	{
		const int32 Who = RiderById(DlgId);
		return FString::Printf(TEXT("%s wartet auf deine Antwort:"), Figures[Riders[Who].Figure].Name);
	}
	if (Mode == 4)
	{
		const int32 Partner = RiderAt(ChoiceSeat);
		const int32 Fig = Riders[Partner].Figure;
		return FString::Printf(TEXT("%s  (Freundschaft %d/5)"), Figures[Fig].Name, Hearts[Fig]);
	}
	return FString();
}

void ASTBGameMode::GetBusChoiceOptions(TArray<FString>& OutOptions) const
{
	const int32 Mode = GetBusChoiceMode();
	if (Mode == 1)
	{
		OutOptions.Add(TEXT("1   Rauslassen (anhalten und Tür öffnen)"));
		OutOptions.Add(TEXT("2   Gut zureden (weiterfahren)"));
	}
	else if (Mode == 2)
	{
		OutOptions.Add(TEXT("1   20 Euro Strafe kassieren"));
		OutOptions.Add(TEXT("2   An der nächsten Haltestelle rauswerfen"));
		OutOptions.Add(TEXT("3   Einmal durchgehen lassen"));
	}
	else if (Mode == 3)
	{
		const STBDialog::FTalk& Talk = STBDialog::Talks[DlgIndex];
		if (DlgStep == 1)
		{
			OutOptions.Add(FString::Printf(TEXT("1   %s"), Talk.Mine[0]));
			OutOptions.Add(FString::Printf(TEXT("2   %s"), Talk.Mine[1]));
			OutOptions.Add(FString::Printf(TEXT("3   %s"), Talk.Mine[2]));
		}
		else
		{
			OutOptions.Add(FString::Printf(TEXT("1   %s"), Talk.Mine2[0]));
			OutOptions.Add(FString::Printf(TEXT("2   %s"), Talk.Mine2[1]));
		}
	}
	else if (Mode == 4)
	{
		const int32 Partner = RiderAt(ChoiceSeat);
		const bool bChild = Figures[Riders[Partner].Figure].bChild;
		OutOptions.Add(TEXT("1   Wie geht's?"));
		OutOptions.Add(TEXT("2   Was gibt's Neues?"));
		OutOptions.Add(TEXT("3   Erzähl mir was von dir"));
		OutOptions.Add(bChild ? TEXT("4   Ab in die erste Reihe!") : TEXT("4   Frecher Spruch"));
	}
}

void ASTBGameMode::GetPCRoutes(TArray<FString>& OutNames, TArray<FString>& OutInfos, TArray<int32>& OutPays) const
{
	for (int32 i = 0; i < RouteCount; ++i)
	{
		OutNames.Add(Routes[i].Name);
		OutInfos.Add(Routes[i].Info);
		OutPays.Add(Routes[i].Pay);
	}
}

FString ASTBGameMode::GetNotebookText() const
{
	const bool bAllKnown = (StoryDone & (1 << 4)) != 0; // StorySecret
	int32 Unlocked = 0;
	FString Out = StoryId == 0
		? TEXT("OPAS NOTIZBUCH (80.000 Euro Schulden — wohin das Geld ging)\nSchließe Freundschaft mit den Leuten (ab 3 Herzen), um ihre Einträge zu entschlüsseln:\n\n")
		: TEXT("DORF-NOTIZBUCH & KONTAKTE\nDeine Bekanntschaften und was dir die Leute in Bad Radau anvertrauen:\n\n");

	for (const FNotebookNote& Note : NotebookNotes)
	{
		const int32 H = Hearts.IsValidIndex(Note.Figure) ? Hearts[Note.Figure] : 0;
		const bool bOpen = bAllKnown || H >= 3;
		if (bOpen)
		{
			++Unlocked;
			Out += FString::Printf(TEXT("[OK] %s (%d/5 Herzen) — %d Euro:\n     %s\n\n"),
				Figures[Note.Figure].Name, H, Note.Amount, Note.Secret);
		}
		else
		{
			Out += FString::Printf(TEXT("[ ? ] %s (%d/5 Herzen) — %d Euro  (noch verschlossen, ab 3 Herzen)\n\n"),
				Figures[Note.Figure].Name, H, Note.Amount);
		}
	}
	Out += FString::Printf(TEXT("Entschlüsselt: %d von %d Einträgen"), Unlocked, static_cast<int32>(UE_ARRAY_COUNT(NotebookNotes)));
	return Out;
}

void ASTBGameMode::GetRegisterEntries(TArray<FString>& OutNames, TArray<int32>& OutHearts, TArray<FString>& OutStatus, TArray<FString>& OutErrandStatus) const
{
	const TCHAR* const StageNames[] = { TEXT(""), TEXT("Date"), TEXT("Paar"), TEXT("Wohnt bei dir"), TEXT("Verheiratet") };
	for (int32 Fig = 0; Fig < FigureCount; ++Fig)
	{
		if (Fig == Guest || Fig == Thief)
		{
			continue;
		}
		OutNames.Add(Figures[Fig].Name);
		OutHearts.Add(Hearts.IsValidIndex(Fig) ? Hearts[Fig] : 0);

		FString Rel;
		if (LovePartner == Fig && LoveStage >= 1 && LoveStage <= 4)
		{
			Rel = StageNames[LoveStage];
			if (BabyDay > 0 && Day >= BabyDay)
			{
				Rel += TEXT(" + Baby");
			}
		}
		else if (Fig == Monika) { Rel = TEXT("Mama"); }
		else if (Fig == Josef) { Rel = TEXT("Papa"); }
		else if (Fig == Resi) { Rel = TEXT("Oma"); }
		else if (Figures[Fig].bChild) { Rel = TEXT("Kind"); }
		else { Rel = TEXT("Dorfbewohner"); }
		OutStatus.Add(Rel);

		FString Err;
		if (ErrandFrom == Fig)
		{
			Err = TEXT("Bitte aktiv!");
		}
		else
		{
			const bool bDone = Fig < 16 ? (ErrandDoneLow & (1 << Fig)) != 0 : (ErrandDoneHigh & (1 << (Fig - 16))) != 0;
			if (bDone)
			{
				Err = TEXT("Erledigt");
			}
			else if (!ErrandOption(Fig).IsEmpty())
			{
				Err = Hearts[Fig] >= 3 ? TEXT("Bitte bereit") : TEXT("Ab 3 Herzen");
			}
		}
		OutErrandStatus.Add(Err);
	}
}

// ------------------------------------------------------------------ Speichern & Laden

void ASTBGameMode::SaveGame() const
{
	FString Data = FString::Printf(TEXT("2;%d;%d;%d;%d;%d;%d"), Day, Account, Debt, Arrears, Ruf, StoryId);
	for (int32 i = 0; i < Hearts.Num(); ++i)
	{
		Data += FString::Printf(TEXT(";%d"), Hearts[i]);
	}
	FFileHelper::SaveStringToFile(Data, *SlotFile(SaveSlot));
	const FString Sec = SlotSection();
	GConfig->SetInt(TEXT("SmallTownBoss"), TEXT("LetzterSlot"), SaveSlot, GGameUserSettingsIni);
	GConfig->SetInt(*Sec, TEXT("BusZustand"), BusHealth, GGameUserSettingsIni);
	GConfig->SetInt(*Sec, TEXT("Szenen"), StoryDone, GGameUserSettingsIni);
	GConfig->SetInt(*Sec, TEXT("Antworten"), StoryChoice, GGameUserSettingsIni);
	GConfig->SetInt(*Sec, TEXT("Ereignis"), DayEvent, GGameUserSettingsIni);
	GConfig->SetInt(*Sec, TEXT("Gestern"), LastProfit, GGameUserSettingsIni);
	GConfig->SetBool(*Sec, TEXT("NotizbuchBonus"), bNotebookRewarded, GGameUserSettingsIni);
	GConfig->SetBool(*Sec, TEXT("ModernBus"), bModernBus, GGameUserSettingsIni);
	GConfig->SetInt(*Sec, TEXT("PrivatAutos"), OwnedCars, GGameUserSettingsIni);
	GConfig->SetInt(*Sec, TEXT("AktivesAuto"), ActiveCarKind, GGameUserSettingsIni);
	GConfig->SetInt(*Sec, TEXT("ZuhauseSlot"), HomeSlot, GGameUserSettingsIni);
	GConfig->SetBool(*Sec, TEXT("MietHaus"), bRentedHouse, GGameUserSettingsIni);
	GConfig->SetInt(*Sec, TEXT("CharOutfit"), CharOutfit, GGameUserSettingsIni);
	GConfig->SetInt(*Sec, TEXT("CharHair"), CharHair, GGameUserSettingsIni);
	GConfig->SetInt(*Sec, TEXT("CharHat"), CharHat, GGameUserSettingsIni);
	GConfig->SetBool(*Sec, TEXT("CharGlasses"), bCharGlasses, GGameUserSettingsIni);
	GConfig->SetInt(*Sec, TEXT("FriseurBonus"), HaircutBonusDays, GGameUserSettingsIni);
	GConfig->SetInt(*Sec, TEXT("Zigaretten"), Cigarettes, GGameUserSettingsIni);
	GConfig->SetBool(*Sec, TEXT("Zeitung"), bHasNewspaper, GGameUserSettingsIni);
	GConfig->SetInt(*Sec, TEXT("Kuehlschrank"), FridgeMeals, GGameUserSettingsIni);
	GConfig->SetBool(*Sec, TEXT("Kettensaege"), bHasChainsaw, GGameUserSettingsIni);
	GConfig->SetInt(*Sec, TEXT("Raritaeten"), PawnItems, GGameUserSettingsIni);
	for (int32 p = 0; p < PlotCount; ++p)
	{
		GConfig->SetInt(*Sec, *FString::Printf(TEXT("Baugrund%d"), p), PlotState[p], GGameUserSettingsIni);
	}
	GConfig->SetInt(*Sec, TEXT("Sparbuch"), SavingsAccount, GGameUserSettingsIni);
	GConfig->SetInt(*Sec, TEXT("KreditWoche"), LoanWeek, GGameUserSettingsIni);
	GConfig->SetInt(*Sec, TEXT("Imperium"), OwnedBranches, GGameUserSettingsIni);
	GConfig->SetInt(*Sec, TEXT("Personal"), HiredStaff, GGameUserSettingsIni);
	for (int32 i = 0; i < 3; ++i)
	{
		GConfig->SetString(*Sec, *FString::Printf(TEXT("FirmaName%d"), i), *CompanyNames[i], GGameUserSettingsIni);
	}
	GConfig->Flush(false, GGameUserSettingsIni);
}

FVector ASTBGameMode::BusParkingLocation() const
{
	return FVector(-2600.f, 0.f, 155.f);
}

float ASTBGameMode::BusParkingYaw() const
{
	return 0.f;
}

void ASTBGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopFilmMedia();
	if (RenameInput.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(RenameInput);
	}
	RenameInput.Reset();
	Super::EndPlay(EndPlayReason);
}

void ASTBGameMode::OnRenameChar(TCHAR Ch)
{
	if (RenamingCompany < 0 || Ch < 32 || Ch == 127 || RenameBuffer.Len() >= 22)
	{
		return;
	}
	RenameBuffer.AppendChar(Ch);
}

void ASTBGameMode::StartCompanyRename(int32 Index)
{
	RenamingCompany = FMath::Clamp(Index, 0, 2);
	RenameBuffer = GetCompanyName(RenamingCompany);
	if (!RenameInput.IsValid() && FSlateApplication::IsInitialized())
	{
		RenameInput = MakeShared<FSTBCharCatcher>(this);
		FSlateApplication::Get().RegisterInputPreProcessor(RenameInput, 0);
	}
}

FString ASTBGameMode::GetCompanyName(int32 Index) const
{
	const TCHAR* const Defaults[3] = { TEXT("BUSDEPOT"), TEXT("WIRTSHAUS"), TEXT("WERKSTATT") };
	const int32 SafeIdx = FMath::Clamp(Index, 0, 2);
	return CompanyNames[SafeIdx].IsEmpty() ? FString(Defaults[SafeIdx]) : CompanyNames[SafeIdx];
}

void ASTBGameMode::SetCompanyName(int32 Index, const FString& NewName)
{
	if (Index < 0 || Index > 2)
	{
		return;
	}
	const TCHAR* const Defaults[3] = { TEXT("BUSDEPOT"), TEXT("WIRTSHAUS"), TEXT("WERKSTATT") };
	FString Trimmed = NewName.TrimStartAndEnd();
	if (Trimmed.Len() > 22)
	{
		Trimmed = Trimmed.Left(22);
	}
	CompanyNames[Index] = Trimmed.IsEmpty() ? FString(Defaults[Index]) : Trimmed;
	GConfig->SetString(*SlotSection(), *FString::Printf(TEXT("FirmaName%d"), Index), *CompanyNames[Index], GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
	RefreshCompanySigns();
}

void ASTBGameMode::RefreshCompanySigns()
{
	for (int32 i = 0; i < 3; ++i)
	{
		if (ATextRenderActor* LabelActor = Cast<ATextRenderActor>(CompanySigns[i].Get()))
		{
			UTextRenderComponent* Render = LabelActor->GetTextRender();
			const FString Text = GetCompanyName(i);
			Render->SetText(FText::FromString(Text));
			const int32 Len = Text.Len();
			if (i == 0 || i == 2)
			{
				// Sauber mittig eingepasst ins gelbe Schildfeld über Busdepot & Werkstatt (dunkle Schrift auf Gelb!)
				const float SignSize = Len > 16 ? 26.f : Len > 12 ? 32.f : 38.f;
				Render->SetWorldSize(SignSize);
				Render->SetTextRenderColor(FColor(26, 22, 16));
				LabelActor->SetActorHiddenInGame(false);
			}
			else
			{
				// Wirtshaus: dunkle Schrift auf dem Holzschild über der Tür
				const float SignSize = FMath::Min(34.f, (FMath::Clamp(70.f + Len * 15.f, 180.f, 340.f) - 30.f) / (FMath::Max(1, Len) * 0.55f));
				Render->SetWorldSize(SignSize);
				Render->SetTextRenderColor(FColor(45, 20, 6));
				LabelActor->SetActorHiddenInGame(false);
			}
		}
	}
}

void ASTBGameMode::UpdateCompanyRename(APlayerController* PC, int32 Code)
{
	if (RenamingCompany < 0)
	{
		return;
	}
	if (PC->WasInputKeyJustPressed(EKeys::Escape) || Code == ASTBHud::RenameButton + 7 || Code == ASTBHud::BackButton)
	{
		RenamingCompany = -1;
		return;
	}
	if (PC->WasInputKeyJustPressed(EKeys::Enter) || Code == ASTBHud::RenameButton + 6)
	{
		const int32 TargetCompany = RenamingCompany;
		SetCompanyName(TargetCompany, RenameBuffer);
		RenamingCompany = -1;
		Tell(FString::Printf(TEXT("Neuer Firmenname gespeichert: %s"), *GetCompanyName(TargetCompany)), FColor::Green);
		return;
	}
	const bool bShift = PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift);
	if (Code == ASTBHud::RenameButton + 5)
	{
		RenameBuffer.Reset();
		return;
	}
	if (Code >= ASTBHud::RenameButton && Code < ASTBHud::RenameButton + 5)
	{
		const TCHAR* const UpperSpec[5] = { TEXT("Ä"), TEXT("Ö"), TEXT("Ü"), TEXT("ß"), TEXT("&") };
		const TCHAR* const LowerSpec[5] = { TEXT("ä"), TEXT("ö"), TEXT("ü"), TEXT("ß"), TEXT("&") };
		if (RenameBuffer.Len() < 22)
		{
			RenameBuffer += bShift ? UpperSpec[Code - ASTBHud::RenameButton] : LowerSpec[Code - ASTBHud::RenameButton];
		}
		return;
	}
	if (PC->WasInputKeyJustPressed(EKeys::BackSpace) && RenameBuffer.Len() > 0)
	{
		RenameBuffer.LeftChopInline(1);
	}
}

void ASTBGameMode::LoadGame()
{
	bHaveSave = false;
	for (int32 s = 0; s < 3; ++s)
	{
		bool bEx = false; int32 D = 0, St = 0, Ac = 0;
		GetSlotSummary(s, bEx, D, St, Ac);
		if (bEx) { bHaveSave = true; }
	}

	FString Data;
	if (!FFileHelper::LoadFileToString(Data, *SlotFile(SaveSlot)))
	{
		return;
	}
	TArray<FString> Fields;
	Data.ParseIntoArray(Fields, TEXT(";"), true);
	if (Fields.Num() < 7 || FCString::Atoi(*Fields[0]) != 2)
	{
		return;
	}
	const FString Sec = SlotSection();
	GConfig->GetInt(*Sec, TEXT("Branche"), Branch, GGameUserSettingsIni);
	GConfig->GetInt(*Sec, TEXT("Wochenmenue"), WeekMenuId, GGameUserSettingsIni);
	GConfig->GetInt(*Sec, TEXT("MenueWoche"), MenuWeek, GGameUserSettingsIni);
	WeekMenuId = FMath::Clamp(WeekMenuId, 0, 2);
	GConfig->GetInt(*Sec, TEXT("Anschaffungen"), Goods, GGameUserSettingsIni);
	GConfig->GetInt(*Sec, TEXT("BusZustand"), BusHealth, GGameUserSettingsIni);
	GConfig->GetInt(*Sec, TEXT("Szenen"), StoryDone, GGameUserSettingsIni);
	GConfig->GetInt(*Sec, TEXT("Antworten"), StoryChoice, GGameUserSettingsIni);
	GConfig->GetInt(*Sec, TEXT("Ereignis"), DayEvent, GGameUserSettingsIni);
	GConfig->GetInt(*Sec, TEXT("Gestern"), LastProfit, GGameUserSettingsIni);
	GConfig->GetInt(*Sec, TEXT("Erfahrung"), XP, GGameUserSettingsIni);
	GConfig->GetBool(*Sec, TEXT("NotizbuchBonus"), bNotebookRewarded, GGameUserSettingsIni);
	bModernBus = false;
	GConfig->GetBool(*Sec, TEXT("ModernBus"), bModernBus, GGameUserSettingsIni);
	OwnedCars = 0;
	ActiveCarKind = 0;
	GConfig->GetInt(*Sec, TEXT("PrivatAutos"), OwnedCars, GGameUserSettingsIni);
	GConfig->GetInt(*Sec, TEXT("AktivesAuto"), ActiveCarKind, GGameUserSettingsIni);
	if (OwnedCars > 0 && (ActiveCarKind <= 0 || (OwnedCars & (1 << (ActiveCarKind - 1))) == 0))
	{
		for (int32 k = 1; k <= 4; ++k)
		{
			if ((OwnedCars & (1 << (k - 1))) != 0) { ActiveCarKind = k; break; }
		}
	}
	HomeSlot = -1;
	bRentedHouse = false;
	GConfig->GetInt(*Sec, TEXT("ZuhauseSlot"), HomeSlot, GGameUserSettingsIni);
	GConfig->GetBool(*Sec, TEXT("MietHaus"), bRentedHouse, GGameUserSettingsIni);
	CharOutfit = 0; CharHair = 0; CharHat = 0; bCharGlasses = false; HaircutBonusDays = 0;
	Cigarettes = 0; bHasNewspaper = false; FridgeMeals = 2; bHasChainsaw = false; PawnItems = 0;
	GConfig->GetInt(*Sec, TEXT("CharOutfit"), CharOutfit, GGameUserSettingsIni);
	GConfig->GetInt(*Sec, TEXT("CharHair"), CharHair, GGameUserSettingsIni);
	GConfig->GetInt(*Sec, TEXT("CharHat"), CharHat, GGameUserSettingsIni);
	GConfig->GetBool(*Sec, TEXT("CharGlasses"), bCharGlasses, GGameUserSettingsIni);
	GConfig->GetInt(*Sec, TEXT("FriseurBonus"), HaircutBonusDays, GGameUserSettingsIni);
	GConfig->GetInt(*Sec, TEXT("Zigaretten"), Cigarettes, GGameUserSettingsIni);
	GConfig->GetBool(*Sec, TEXT("Zeitung"), bHasNewspaper, GGameUserSettingsIni);
	GConfig->GetInt(*Sec, TEXT("Kuehlschrank"), FridgeMeals, GGameUserSettingsIni);
	GConfig->GetBool(*Sec, TEXT("Kettensaege"), bHasChainsaw, GGameUserSettingsIni);
	GConfig->GetInt(*Sec, TEXT("Raritaeten"), PawnItems, GGameUserSettingsIni);
	PawnRatePct = FMath::RandRange(74, 136);
	for (int32 p = 0; p < PlotCount; ++p)
	{
		PlotState[p] = 0;
		GConfig->GetInt(*Sec, *FString::Printf(TEXT("Baugrund%d"), p), PlotState[p], GGameUserSettingsIni);
		if (PlotState[p] < 0 || (PlotState[p] > 4 && PlotState[p] < 10) || PlotState[p] > 14) { PlotState[p] = 0; }
	}
	if ((HomeSlot == 100 && !bRentedHouse) || (HomeSlot >= 0 && HomeSlot < PlotCount && PlotState[HomeSlot] < 2))
	{
		HomeSlot = -1;
	}
	SavingsAccount = 0;
	GConfig->GetInt(*Sec, TEXT("Sparbuch"), SavingsAccount, GGameUserSettingsIni);
	LoanWeek = 0;
	GConfig->GetInt(*Sec, TEXT("KreditWoche"), LoanWeek, GGameUserSettingsIni);
	GConfig->GetInt(*Sec, TEXT("Ausbau"), Upgrades, GGameUserSettingsIni);
	OwnedBranches = (1 << Branch);
	GConfig->GetInt(*Sec, TEXT("Imperium"), OwnedBranches, GGameUserSettingsIni);
	HiredStaff = 0;
	GConfig->GetInt(*Sec, TEXT("Personal"), HiredStaff, GGameUserSettingsIni);
	const TCHAR* const DefaultCompanyNames[3] = { TEXT("BUSDEPOT"), TEXT("WIRTSHAUS"), TEXT("WERKSTATT") };
	for (int32 i = 0; i < 3; ++i)
	{
		CompanyNames[i] = DefaultCompanyNames[i];
		GConfig->GetString(*Sec, *FString::Printf(TEXT("FirmaName%d"), i), CompanyNames[i], GGameUserSettingsIni);
	}
	RefreshCompanySigns();
	TutorialStep = Day >= 2 ? 7 : 0;
	GConfig->GetInt(*Sec, TEXT("TutorialSchritt"), TutorialStep, GGameUserSettingsIni);
	bTutorialCollapsed = false;
	bTutorialSawTree = false;

	int32 Packed = 0;
	GConfig->GetInt(*Sec, TEXT("Faehigkeiten"), Packed, GGameUserSettingsIni);
	SkillLevel[0] = FMath::Clamp(Packed % 10, 0, 5);
	SkillLevel[1] = FMath::Clamp(Packed / 10 % 10, 0, 5);
	SkillLevel[2] = FMath::Clamp(Packed / 100 % 10, 0, 5);
	SkillLevel[3] = FMath::Clamp(Packed / 1000 % 10, 0, 5);
	StoryId = FMath::Clamp(FCString::Atoi(*Fields[6]), 0, 2);
	Day = FMath::Max(1, FCString::Atoi(*Fields[1]));
	Account = FCString::Atoi(*Fields[2]);
	Debt = FCString::Atoi(*Fields[3]);
	Arrears = FCString::Atoi(*Fields[4]);
	Ruf = FMath::Clamp(FCString::Atoi(*Fields[5]), 0, 100);
	for (int32 i = 0; i < Hearts.Num() && i + 7 < Fields.Num(); ++i)
	{
		Hearts[i] = FCString::Atoi(*Fields[i + 7]);
	}
	if (ASTBBus* Bus = BusRef.Get())
	{
		Bus->SetModernBus(bModernBus);
	}
	LoadLife();
	LoadWorld();
	RefreshLife();
	ParkCarAtHome();
	RefreshAllPlots();
}

int32 ASTBGameMode::StaffBonus() const
{
	int32 Total = 0;
	if ((HiredStaff & 1) != 0 && (OwnedBranches & 1) != 0) { Total += 240; } // Walter: Bus-Aushilfe
	if ((HiredStaff & 2) != 0 && (OwnedBranches & 2) != 0) { Total += 280; } // Hanni: Wirtshaus-Leitung
	if ((HiredStaff & 4) != 0 && (OwnedBranches & 4) != 0) { Total += 310; } // Toni: Werkstattleiter
	if ((HiredStaff & 8) != 0) { Total += 160; }                              // Alex: Disposition & Büro
	return Total;
}

void ASTBGameMode::HandleEmpireAction(int32 ActionIndex)
{
	// 0..2: Betriebe kaufen (Bus, Wirtshaus, Werkstatt)
	if (ActionIndex >= 0 && ActionIndex < 3)
	{
		const int32 Bit = (1 << ActionIndex);
		if ((OwnedBranches & Bit) != 0)
		{
			return;
		}
		const int32 Prices[3] = { 12000, 18000, 22000 };
		const TCHAR* Names[3] = { TEXT("Bus- & Taxiunternehmen"), TEXT("Wirtshaus Bad Radau"), TEXT("Kfz-Werkstatt & Abschleppdienst") };
		if (Account < Prices[ActionIndex])
		{
			Tell(TEXT("Dafür reicht dein Konto noch nicht."), FColor::Red);
			return;
		}
		Account -= Prices[ActionIndex];
		OwnedBranches |= Bit;
		if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("muenze"), 0.6f); }
		AddRuf(5);
		AddXP(120);
		SaveGame();
		Tell(FString::Printf(TEXT("Übernommen: %s gehört jetzt zu deinem Imperium!"), Names[ActionIndex]), FColor::Green);
		return;
	}
	// 3..6: Personal einstellen (Walter, Hanni, Toni, Alex)
	if (ActionIndex >= 3 && ActionIndex < 7)
	{
		const int32 StaffIdx = ActionIndex - 3;
		const int32 Bit = (1 << StaffIdx);
		if ((HiredStaff & Bit) != 0)
		{
			return;
		}
		const int32 ReqBranch[4] = { 1, 2, 4, 0 };
		if (ReqBranch[StaffIdx] != 0 && (OwnedBranches & ReqBranch[StaffIdx]) == 0)
		{
			Tell(TEXT("Kaufe zuerst den dazugehörigen Betrieb!"), FColor::Yellow);
			return;
		}
		const int32 Fees[4] = { 4500, 5000, 5500, 3500 };
		const TCHAR* Names[4] = { TEXT("Altfahrer Walter"), TEXT("Wirtin Hanni"), TEXT("Mechaniker Toni"), TEXT("Disponent Alex") };
		if (Account < Fees[StaffIdx])
		{
			Tell(TEXT("Dafür reicht dein Konto nicht."), FColor::Red);
			return;
		}
		Account -= Fees[StaffIdx];
		HiredStaff |= Bit;
		if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("muenze"), 0.6f); }
		AddRuf(3);
		AddXP(80);
		SaveGame();
		Tell(FString::Printf(TEXT("%s eingestellt! Bringt dir ab sofort täglichen Gewinn."), Names[StaffIdx]), FColor::Green);
	}
}

int32 ASTBGameMode::WeekDue(int32 Week) const
{
	// "Freund der Bank": kleinere Raten
	const int32 Rate = WeekRate(Week);
	return SkillLevel[2] >= 3 ? Rate * 80 / 100 : Rate;
}

void ASTBGameMode::NewGame()
{
	SkillLevel[0] = SkillLevel[1] = SkillLevel[2] = SkillLevel[3] = 0;
	bSkillMenu = false;
	SaveSkills();
	XP = 0;
	const FString Sec = SlotSection();
	GConfig->SetInt(*Sec, TEXT("Erfahrung"), XP, GGameUserSettingsIni);
	Upgrades = 0;
	Goods = 0;
	bFit = false;
	bModernBus = false;
	OwnedCars = 0;
	ActiveCarKind = 0;
	bDrivingPrivateCar = false;
	ActivePlotMenu = -1;
	HomeSlot = -1;
	bRentedHouse = false;
	InsideOwnHouseSlot = -2;
	CharOutfit = 0; CharHair = 0; CharHat = 0; bCharGlasses = false; HaircutBonusDays = 0;
	NeedHunger = 92.f; NeedEnergy = 95.f; NeedBladder = 12.f;
	Cigarettes = 0; bHasNewspaper = false; FridgeMeals = 2; bHasChainsaw = false; PawnItems = 0;
	PawnRatePct = FMath::RandRange(78, 128);
	LastHeadline.Reset();
	ClearFireCall();
	for (int32 p = 0; p < PlotCount; ++p)
	{
		PlotState[p] = 0;
	}
	ParkCarAtHome();
	RefreshAllPlots();
	SavingsAccount = 0;
	LoanWeek = 0;
	bNotebook = false;
	bRegister = false;
	bEmpire = false;
	RenamingCompany = -1;
	OwnedBranches = (1 << Branch);
	HiredStaff = 0;
	RenamingCompany = -1;
	CompanyNames[0] = TEXT("BUSDEPOT");
	CompanyNames[1] = TEXT("WIRTSHAUS");
	CompanyNames[2] = TEXT("WERKSTATT");
	RefreshCompanySigns();
	TutorialStep = 0;
	bTutorialCollapsed = false;
	bTutorialSawTree = false;
	SaveTutorial();
	bNotebookRewarded = false;
	BoughtDay = 0;
	BusHealth = 100;
	StoryDone = 0;
	StoryChoice = 0;
	DayEvent = 0;
	LastProfit = 0;
	GConfig->SetInt(*Sec, TEXT("Anschaffungen"), Goods, GGameUserSettingsIni);
	MenuWeek = 0;
	GConfig->SetInt(*Sec, TEXT("MenueWoche"), MenuWeek, GGameUserSettingsIni);
	GConfig->SetInt(*Sec, TEXT("Ausbau"), Upgrades, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
	if (ASTBBus* Bus = BusRef.Get())
	{
		Bus->SetModernBus(false);
		ResetBus(Bus);
	}
	// Startwerte je Geschichte
	Day = 1;
	Account = StoryId == 0 ? 500 : StoryId == 1 ? 200 : 500000;
	Debt = StoryId == 0 ? 80000 : 0;
	Arrears = 0;
	Ruf = StoryId == 0 ? 50 : StoryId == 1 ? 20 : 60;
	Hearts.Init(0, FigureCount);
	Talks.Init(0, FigureCount);
	GiftDay.Init(0, FigureCount);
	ResetLife();
	ResetWorld();
	RefreshLife();
	bHaveSave = true;
	CloseDoor();
	SaveGame();
}

void ASTBGameMode::BuildStreetLife()
{
	UWorld* World = GetWorld();
	const FLinearColor PlinthCol(0.34f, 0.33f, 0.31f);
	const FLinearColor RoofRed(0.46f, 0.13f, 0.06f);
	const FLinearColor RoofSlate(0.18f, 0.19f, 0.23f);
	const FLinearColor WindowGlass(0.10f, 0.24f, 0.38f);
	const FLinearColor TrimWhite(0.93f, 0.91f, 0.87f);
	const FLinearColor TimberWood(0.34f, 0.18f, 0.06f);
	const FLinearColor DoorWood(0.14f, 0.06f, 0.02f);

	// Jedes Geschäft als individuelles 3D-Gebäude (zuerst echtes 3D-Modell aus /Game/Gebaeude/<Name>, sonst prozedural!)
	for (int32 i = 0; i < static_cast<int32>(UE_ARRAY_COUNT(Places)); ++i)
	{
		const FTownPlace& Place = Places[i];
		const FVector Base(Place.CX, Place.CY, 0.f);
		const FRotator Rot(0.f, Place.FaceYaw, 0.f);
		const float H = (i == 3) ? 640.f : (i == 1 || i == 2 || i == 5) ? 540.f : (i == 7 || i == 9) ? 450.f : 490.f;
		const float FrontX = Place.Depth * 0.5f;

		// Werkstatt (i == 9) nutzt dasselbe 3D-Gebäude-Motiv wie das Busdepot!
		// Bei Tankstelle Jessi (i == 8) keine Block-Kollision unterm Tankdach, damit Bus & Autos echt zum Tanken drunterfahren können!
		const TCHAR* MeshKey = (i == 9) ? TEXT("Busdepot") : Place.Sign;
		const bool bHasMesh = SpawnTownMesh(MeshKey, Base, Place.FaceYaw, Place.Depth, Place.Width, H + 260.f, i, i != 8);
		if (!bHasMesh)
		{
		auto Put = [&](const FVector& Off, const FVector& Sz, const FLinearColor& C, bool bSol = false, const FRotator& LocalRot = FRotator::ZeroRotator)
		{
			const FQuat WQ = Rot.Quaternion() * LocalRot.Quaternion();
			STBShapes::BoxRot(World, Base + Rot.RotateVector(Off), Sz, WQ.Rotator(), C, bSol);
		};

		// Grundkörper & Sockel
		Put(FVector(0.f, 0.f, 32.f), FVector(Place.Depth + 20.f, Place.Width + 20.f, 64.f), PlinthCol);
		Put(FVector(0.f, 0.f, H * 0.5f), FVector(Place.Depth, Place.Width, H), Place.WallColor, true);

		// Echtes Satteldach (braun wie am Foto für Wirtshaus/Bäckerei/Bank/Imbiss, Schiefer für Trafik/Werkstatt, Ziegel für Lebensmittel)
		if (i == 8 || i == 10 || i == 7)
		{
			Put(FVector(0.f, 0.f, H + 26.f), FVector(Place.Depth + 60.f, Place.Width + 60.f, 52.f), Place.Color);
			Put(FVector(0.f, 0.f, H + 56.f), FVector(Place.Depth + 80.f, Place.Width + 80.f, 16.f), TrimWhite);
		}
		else
		{
			const float Angle = 30.f;
			const float Rad = FMath::DegreesToRadians(Angle);
			const float HalfSpan = Place.Depth * 0.5f + 78.f;
			const float SlopeLen = HalfSpan / FMath::Cos(Rad);
			const float Rise = (Place.Depth * 0.5f) * FMath::Tan(Rad);
			const FLinearColor RoofCol = (i == 3 || i == 9) ? RoofSlate : (i == 6) ? RoofRed : FLinearColor(0.32f, 0.16f, 0.07f);
			Put(FVector(HalfSpan * 0.5f, 0.f, H + Rise * 0.5f - 8.f), FVector(SlopeLen, Place.Width + 165.f, 28.f), RoofCol, false, FRotator(-Angle, 0.f, 0.f));
			Put(FVector(-HalfSpan * 0.5f, 0.f, H + Rise * 0.5f - 8.f), FVector(SlopeLen, Place.Width + 165.f, 28.f), RoofCol, false, FRotator(Angle, 0.f, 0.f));
			Put(FVector(0.f, 0.f, H + Rise + 8.f), FVector(34.f, Place.Width + 175.f, 30.f), RoofCol * 0.85f);
			for (int32 g = 0; g < 3; ++g)
			{
				const float T = (g + 0.5f) / 3.f;
				Put(FVector(0.f, 0.f, H + Rise * T), FVector(Place.Depth * (1.f - T) * 0.94f, Place.Width - 10.f, Rise / 2.5f), Place.WallColor);
			}
			// Foto-Detail: 3 Dachgauben am Wirtshaus (i == 1) & zentraler Zwerchgiebel am Gasthof/Imbiss (i == 5)!
			if (i == 1)
			{
				for (const float DY : { -340.f, 0.f, 340.f })
				{
					Put(FVector(Place.Depth * 0.30f, DY, H + Rise * 0.42f), FVector(165.f, 150.f, 120.f), Place.WallColor);
					Put(FVector(Place.Depth * 0.30f, DY, H + Rise * 0.42f + 68.f), FVector(190.f, 180.f, 26.f), RoofCol);
					Put(FVector(Place.Depth * 0.39f, DY, H + Rise * 0.42f), FVector(10.f, 86.f, 78.f), WindowGlass);
				}
			}
			else if (i == 5)
			{
				Put(FVector(Place.Depth * 0.34f, 0.f, H + Rise * 0.46f), FVector(210.f, 310.f, 165.f), Place.WallColor);
				Put(FVector(Place.Depth * 0.34f, -95.f, H + Rise * 0.46f + 98.f), FVector(240.f, 220.f, 24.f), RoofCol, false, FRotator(0.f, 0.f, 28.f));
				Put(FVector(Place.Depth * 0.34f,  95.f, H + Rise * 0.46f + 98.f), FVector(240.f, 220.f, 24.f), RoofCol, false, FRotator(0.f, 0.f, -28.f));
				Put(FVector(Place.Depth * 0.45f, 0.f, H + Rise * 0.46f), FVector(10.f, 110.f, 95.f), WindowGlass);
			}
		}

		// Eingangstür, Schaufenster, schräge Markise & farbiges Firmenschild an der Vorderseite (+X lokal)
		Put(FVector(FrontX + 8.f, 0.f, 110.f), FVector(16.f, 140.f, 220.f), DoorWood);
		for (const float SY : { -Place.Width * 0.30f, Place.Width * 0.30f })
		{
			Put(FVector(FrontX + 6.f, SY, 130.f), FVector(12.f, 215.f, 165.f), TrimWhite);
			Put(FVector(FrontX + 10.f, SY, 130.f), FVector(10.f, 190.f, 142.f), WindowGlass);
		}
		for (const float SY : { -Place.Width * 0.30f, 0.f, Place.Width * 0.30f })
		{
			if (H >= 480.f)
			{
				Put(FVector(FrontX + 6.f, SY, H - 105.f), FVector(10.f, 114.f, 118.f), TrimWhite);
				Put(FVector(FrontX + 10.f, SY, H - 105.f), FVector(8.f, 92.f, 96.f), WindowGlass);
				// Grüne Fensterläden an den Dorfplatz-Häusern wie im Foto!
				if (i <= 3 || i == 5 || i == 6)
				{
					Put(FVector(FrontX + 8.f, SY - 72.f, H - 105.f), FVector(8.f, 32.f, 112.f), FLinearColor(0.08f, 0.25f, 0.11f));
					Put(FVector(FrontX + 8.f, SY + 72.f, H - 105.f), FVector(8.f, 32.f, 112.f), FLinearColor(0.08f, 0.25f, 0.11f));
				}
			}
			// 3. Stockwerk-Fenster beim hohen grünen Altstadthaus (Trafik, i == 3)
			if (i == 3)
			{
				Put(FVector(FrontX + 6.f, SY, 355.f), FVector(10.f, 112.f, 114.f), TrimWhite);
				Put(FVector(FrontX + 10.f, SY, 355.f), FVector(8.f, 90.f, 94.f), WindowGlass);
			}
		}
		// Farbiges Schildbrett + schräge Markise
		Put(FVector(FrontX + 12.f, 0.f, 330.f), FVector(22.f, 680.f, 116.f), Place.Color);
		Put(FVector(FrontX + 58.f, 0.f, 245.f), FVector(122.f, 760.f, 14.f), Place.Color, false, FRotator(-18.f, 0.f, 0.f));

		// Spezielle 3D-Architektur-Details je Betrieb (1:1 wie am Foto!)
		if (i == 0 || i == 6)
		{
			// Bäckerei & Lebensmittel (Ockerhaus rechts): 2 alpenländische Holzbalkone mit Blumenkästen!
			Put(FVector(FrontX + 58.f, 0.f, 385.f), FVector(115.f, Place.Width * 0.72f, 16.f), TimberWood);
			Put(FVector(FrontX + 112.f, 0.f, 426.f), FVector(12.f, Place.Width * 0.72f, 72.f), TimberWood);
			Put(FVector(FrontX + 118.f, 0.f, 464.f), FVector(22.f, Place.Width * 0.62f, 20.f), FLinearColor(0.84f, 0.12f, 0.14f));
		}
		else if (i == 1)
		{
			// Wirtshaus: großer Holzbalkon + eingezäunter Holz-Gastgarten direkt vor der Fassade (links im Foto!)
			Put(FVector(FrontX + 62.f, 0.f, 395.f), FVector(120.f, 820.f, 16.f), TimberWood);
			Put(FVector(FrontX + 116.f, 0.f, 438.f), FVector(14.f, 820.f, 74.f), TimberWood);
			Put(FVector(FrontX + 124.f, 0.f, 476.f), FVector(24.f, 720.f, 22.f), FLinearColor(0.84f, 0.12f, 0.14f));
			// Holzterrasse mit niedrigem Geländer rechts & links vom Eingang
			Put(FVector(FrontX + 170.f, -380.f, 10.f), FVector(320.f, 420.f, 20.f), TimberWood);
			Put(FVector(FrontX + 324.f, -380.f, 54.f), FVector(12.f, 420.f, 72.f), TimberWood);
			Put(FVector(FrontX + 170.f,  380.f, 10.f), FVector(320.f, 420.f, 20.f), TimberWood);
			Put(FVector(FrontX + 324.f,  380.f, 54.f), FVector(12.f, 420.f, 72.f), TimberWood);
		}
		else if (i == 2)
		{
			// Radauer Dorfbank (Alpenhaus rechts oben am Foto): langer Blumen-Holzbalkon + 4 Säulen
			Put(FVector(FrontX + 58.f, 0.f, 395.f), FVector(115.f, 920.f, 16.f), TimberWood);
			Put(FVector(FrontX + 112.f, 0.f, 436.f), FVector(12.f, 920.f, 72.f), TimberWood);
			Put(FVector(FrontX + 118.f, 0.f, 474.f), FVector(24.f, 820.f, 22.f), FLinearColor(0.84f, 0.12f, 0.14f));
			for (const float CY : { -380.f, -160.f, 160.f, 380.f })
			{
				STBShapes::Cylinder(World, Base + Rot.RotateVector(FVector(FrontX + 52.f, CY, 195.f)), FVector(44.f, 44.f, 390.f), TrimWhite, false);
			}
		}
		else if (i == 5)
		{
			// Vorderer Gasthof / Imbiss (Mitte unten am Foto): Holzbalkon + zusätzliche Süd-Fenster zur Hauptstraße!
			Put(FVector(FrontX + 58.f, 0.f, 395.f), FVector(115.f, 760.f, 16.f), TimberWood);
			Put(FVector(FrontX + 112.f, 0.f, 436.f), FVector(12.f, 760.f, 72.f), TimberWood);
			for (const float SY : { -360.f, 0.f, 360.f })
			{
				Put(FVector(-FrontX - 8.f, SY, 360.f), FVector(10.f, 114.f, 118.f), TrimWhite);
				Put(FVector(-FrontX - 12.f, SY, 360.f), FVector(8.f, 92.f, 96.f), WindowGlass);
				Put(FVector(-FrontX - 8.f, SY, 140.f), FVector(10.f, 180.f, 150.f), WindowGlass);
			}
		}
		else if (i == 8)
		{
			// Tankstelle: großes blau-weißes Tankdach auf 4 Säulen + 2 Zapfsäulen!
			const FVector CanopyC = Base + Rot.RotateVector(FVector(FrontX + 260.f, 0.f, 340.f));
			STBShapes::BoxRot(World, CanopyC, FVector(420.f, 960.f, 54.f), Rot, Place.Color, false);
			STBShapes::BoxRot(World, CanopyC + FVector(0.f, 0.f, 24.f), FVector(440.f, 980.f, 18.f), Rot, TrimWhite, false);
			for (const float PX : { FrontX + 130.f, FrontX + 380.f })
			{
				for (const float PY : { -360.f, 360.f })
				{
					STBShapes::Cylinder(World, Base + Rot.RotateVector(FVector(PX, PY, 165.f)), FVector(34.f, 34.f, 330.f), TrimWhite, false);
				}
			}
			for (const float PY : { -210.f, 210.f })
			{
				Put(FVector(FrontX + 255.f, PY, 75.f), FVector(65.f, 82.f, 150.f), Place.Color);
				Put(FVector(FrontX + 255.f, PY, 118.f), FVector(70.f, 62.f, 46.f), TrimWhite);
			}
		}
		else if (i == 9)
		{
			// Werkstatt: zwei große dunkle Rolltore für die Hebebühnen
			Put(FVector(FrontX + 12.f, -300.f, 145.f), FVector(18.f, 340.f, 290.f), FLinearColor(0.08f, 0.09f, 0.11f));
			Put(FVector(FrontX + 12.f,  300.f, 145.f), FVector(18.f, 340.f, 290.f), FLinearColor(0.08f, 0.09f, 0.11f));
		}
		else if (i == 10)
		{
			// Autohaus Mario: große Glasfront + zwei glänzende Ausstellungs-PKW davor!
			Put(FVector(FrontX + 12.f, 0.f, 175.f), FVector(14.f, 960.f, 260.f), FLinearColor(0.18f, 0.44f, 0.60f));
			for (const float CarY : { -290.f, 290.f })
			{
				const FLinearColor ShowCol = CarY < 0.f ? FLinearColor(0.84f, 0.10f, 0.10f) : FLinearColor(0.08f, 0.48f, 0.85f);
				Put(FVector(FrontX + 220.f, CarY, 44.f), FVector(135.f, 280.f, 44.f), ShowCol);
				Put(FVector(FrontX + 220.f, CarY, 82.f), FVector(116.f, 155.f, 38.f), ShowCol);
			}
		}
		}

		// Kollisions-Box exakt um das Gebäude (Eingangstür bleibt frei; bei Tankstelle Jessi NUR ums Kassenhäuschen rechts, Tankdach-Spur 100 % frei zum Durchfahren!)
		const bool bSwap = FMath::Abs(FMath::Sin(FMath::DegreesToRadians(Place.FaceYaw))) > 0.5f;
		const float HalfX = (bSwap ? Place.Width : Place.Depth) * 0.5f + 30.f;
		const float HalfY = (bSwap ? Place.Depth : Place.Width) * 0.5f + 30.f;
		if (i == 8)
		{
			// Nur Kassenhäuschen (Ost-Hälfte) blockieren; breite Durchfahrt zwischen Zapfsäulen & Shop für Bus & Autos 100 % frei!
			// Asphalt-Vorplatz schließt NAHTLOS direkt an die Hauptstraße (Y=450) an — KEIN grüner Grasstreifen mehr!
			Solids.Add(FSTBRect{ Place.CX + 180.f, Place.CY - HalfY, Place.CX + HalfX, Place.CY + HalfY });
			AActor* GasPad = STBShapes::Box(World, FVector(Place.CX, 1260.f, -1.6f), FVector(2160.f, 1740.f, 2.f), FLinearColor(0.038f, 0.040f, 0.046f), false);
			STBShapes::ApplyMaterial(GasPad, TEXT("/Game/Umgebung/M_STBAsphalt.M_STBAsphalt"));
		}
		else
		{
			Solids.Add(FSTBRect{ Place.CX - HalfX, Place.CY - HalfY, Place.CX + HalfX, Place.CY + HalfY });
			if (i == 9) // Sauberer Asphalt-Vorplatz vor der Werkstatt
			{
				AActor* WPad = STBShapes::Box(World, FVector(Place.CX, Place.CY - 460.f, -2.5f), FVector(1420.f, 1200.f, 2.f), FLinearColor(0.038f, 0.040f, 0.046f), false);
				STBShapes::ApplyMaterial(WPad, TEXT("/Game/Umgebung/M_STBAsphalt.M_STBAsphalt"));
			}
			else if (i == 10)
			{
				// Autohaus Mario hat bereits den großen 23 m Verkaufsplatz aus STBGameMode.cpp!
			}
			else if (i == 4 || i == 7)
			{
				// Salon Nicole (4) & Baumarkt Walter (7): eigener gepflasterter Vorplatz bis zur Straße (nie nackt in der Wiese!)
				AActor* YPad = STBShapes::BoxRot(World, Base + Rot.RotateVector(FVector(210.f, 0.f, -2.2f)), FVector(Place.Depth + 520.f, Place.Width + 240.f, 4.f), Rot, FLinearColor(0.54f, 0.51f, 0.45f), false);
				STBShapes::ApplyMaterial(YPad, TEXT("/Game/Umgebung/M_STBPflaster.M_STBPflaster"));
			}
		}

		// Edles österreichisches Wandschild direkt an der Hausfassade Richtung Straße/Gasse!
		static const TCHAR* const ShopTitles[11] = {
			TEXT("BÄCKEREI LENI"),
			TEXT("WIRTSHAUS"),
			TEXT("RADAUER DORFBANK"),
			TEXT("TRAFIK GERTI"),
			TEXT("SALON NICOLE"),
			TEXT("MEHMETS IMBISS"),
			TEXT("GREISSLEREI ALEX"),
			TEXT("BAUMARKT WALTER"),
			TEXT("TANKSTELLE JESSI"),
			TEXT("WERKSTATT"),
			TEXT("AUTOHAUS MARIO")
		};
		const float PlaqueSideY = (i == 8) ? -320.f : (i == 9) ? -320.f : 0.f;
		const FVector PlaqueAt = Base + Rot.RotateVector(FVector(FrontX + 26.f, PlaqueSideY, 0.f));
		AActor* PlaqueSign = SpawnShopPlaque(World, PlaqueAt, Place.FaceYaw, ShopTitles[i], Place.Color);
		if (i == 1)
		{
			CompanySigns[1] = PlaqueSign;
		}
		else if (i == 9)
		{
			// Werkstatt hat zusätzlich die große anpassbare Tafel exakt mittig über den Rolltoren
			const FVector SignPos = Base + Rot.RotateVector(FVector(FrontX + 22.f, 0.f, 332.f));
			CompanySigns[2] = SpawnLabel(World, SignPos, Place.FaceYaw, *GetCompanyName(2), 38.f);
		}
	}

	// Edle Fassaden-Wandschilder direkt an den übrigen Dorf-Gebäuden (Gemeindeamt jetzt prominent am Dorfplatz!)
	SpawnShopPlaque(World, FVector( 5800.f, -1120.f, 0.f),  90.f, TEXT("PFANDLEIHE ZIEGLER"),   FLinearColor(0.42f, 0.24f, 0.08f));
	SpawnShopPlaque(World, FVector(11620.f,  7750.f, 0.f), 180.f, TEXT("GEMEINDEAMT"),          FLinearColor(0.10f, 0.24f, 0.48f));
	SpawnShopPlaque(World, FVector(11800.f, -1120.f, 0.f),  90.f, TEXT("ORDINATION DR. AMARA"), FLinearColor(0.08f, 0.42f, 0.36f));
	SpawnShopPlaque(World, FVector(19600.f, 28880.f, 0.f), -90.f, TEXT("VOLKSSCHULE"),          FLinearColor(0.72f, 0.50f, 0.10f));
	SpawnShopPlaque(World, FVector(20200.f,  8220.f, 0.f), -90.f, TEXT("THERME BAD RADAU"),     FLinearColor(0.08f, 0.46f, 0.64f));
	SpawnShopPlaque(World, FVector(26520.f,  7820.f, 0.f), -90.f, TEXT("SÄGEWERK RADAU"),       FLinearColor(0.36f, 0.20f, 0.06f));
	SpawnShopPlaque(World, FVector( 1100.f,  1060.f, 0.f), -90.f, TEXT("DAHEIM"),               FLinearColor(0.16f, 0.42f, 0.18f));

	// Schild exakt mittig im gelben Rechteck-Schildrahmen über den beiden Toren des Busdepots (-4100, 0)
	CompanySigns[0] = SpawnLabel(World, FVector(-3628.f, 0.f, 330.f), 0.f, *GetCompanyName(0), 38.f);
	RefreshCompanySigns();

	// Echte 3D-Holz-Wegweiser (/Game/Deko/Wegweiser) an 9 wichtigen Kreuzungen in ganz Bad Radau mit gestochen scharfen Wegschildern!
	const FVector SignSpots[9] = {
		FVector(  560.f,   640.f, 0.f), // 0 Daheim / Hauptstraße West
		FVector( -540.f,   560.f, 0.f), // 1 Abzweigung Busdepot
		FVector( 5450.f,   640.f, 0.f), // 2 Dorfplatz West-Zugang
		FVector(12550.f,   640.f, 0.f), // 3 Dorfplatz Ost / Feuerwehr
		FVector(15420.f,   640.f, 0.f), // 4 Kreuzung Hauptstraße / Kirchstraße
		FVector(17200.f,   640.f, 0.f), // 5 Richtung Tankstelle / Werkstatt / Autohaus
		FVector(16560.f,  6800.f, 0.f), // 6 Abzweigung Therme Bad Radau
		FVector(15420.f, 16560.f, 0.f), // 7 Seestraße (Bad-Radau-See & Volksschule)
		FVector(31450.f, 17300.f, 0.f)  // 8 Abzweigung Bergpass-Serpentine
	};
	const TCHAR* SignLeft[9] = {
		TEXT("BUSDEPOT"),    TEXT("BUSDEPOT"),    TEXT("DAHEIM"),
		TEXT("DORFPLATZ"),   TEXT("DORFPLATZ"),   TEXT("DORFPLATZ"),
		TEXT("KIRCHE"),      TEXT("BAD-RADAU-SEE"), TEXT("SEE & SCHULE")
	};
	const TCHAR* SignRight[9] = {
		TEXT("DORFPLATZ"),   TEXT("DORFPLATZ"),   TEXT("KIRCHE"),
		TEXT("FEUERWEHR"),   TEXT("THERME"),      TEXT("WERKSTATT"),
		TEXT("THERME"),      TEXT("VOLKSSCHULE"), TEXT("BERGPASS")
	};
	for (int32 s = 0; s < 9; ++s)
	{
		SpawnSignpost(World, SignSpots[s], SignLeft[s], SignRight[s]);
	}

	// Das Elternhaus ("DAHEIM") als schmuckes 3D-Bauernhaus mit eigenem gepflasterten Hof & Zugangsweg bis zum Gehsteig!
	const FVector HomeBase(1100.f, 1450.f, 0.f);
	AActor* HomeYard = STBShapes::Box(World, FVector(1100.f, 1210.f, -2.2f), FVector(1140.f, 1260.f, 4.f), FLinearColor(0.54f, 0.51f, 0.45f), false);
	STBShapes::ApplyMaterial(HomeYard, TEXT("/Game/Umgebung/M_STBPflaster.M_STBPflaster"));
	const bool bHasHomeMesh = SpawnTownMesh(TEXT("Elternhaus"), HomeBase, -90.f, 740.f, 760.f, 700.f, 0, true);
	if (!bHasHomeMesh)
	{
		STBShapes::Box(World, HomeBase + FVector(0.f, 0.f, 34.f), FVector(740.f, 760.f, 68.f), PlinthCol, false);
		STBShapes::Box(World, HomeBase + FVector(0.f, 0.f, 230.f), FVector(700.f, 720.f, 460.f), FLinearColor(0.86f, 0.78f, 0.56f));
		STBShapes::BoxRot(World, HomeBase + FVector(0.f, -210.f, 555.f), FVector(840.f, 490.f, 28.f), FRotator(0.f, 0.f, 30.f), RoofRed, false);
		STBShapes::BoxRot(World, HomeBase + FVector(0.f,  210.f, 555.f), FVector(840.f, 490.f, 28.f), FRotator(0.f, 0.f, -30.f), RoofRed, false);
		STBShapes::Box(World, HomeBase + FVector(0.f, 0.f, 670.f), FVector(860.f, 36.f, 30.f), RoofRed, false);
		STBShapes::Box(World, HomeBase + FVector(0.f, -366.f, 110.f), FVector(135.f, 16.f, 220.f), DoorWood, false);
		STBShapes::Box(World, HomeBase + FVector(0.f, -412.f, 330.f), FVector(460.f, 95.f, 16.f), TimberWood, false);
		STBShapes::Box(World, HomeBase + FVector(0.f, -456.f, 370.f), FVector(460.f, 14.f, 72.f), TimberWood, false);
		SpawnLabel(World, HomeBase + FVector(0.f, -378.f, 265.f), -90.f, TEXT("DAHEIM"), 72.f);
	}
	Solids.Add(FSTBRect{ 720.f, 1060.f, 1480.f, 1840.f });
	Solids.Add(FSTBRect{ -4600.f, -1050.f, -3600.f, 1050.f }); // Busdepot-Halle

	for (const FTownPerson& Person : Townsfolk)
	{
		const float Facing = Person.Y > 0.f ? -1.f : 1.f;
		FSTBStroll Stroll;
		Stroll.Pos = FVector(Person.X, Person.Y + (TownStroll.Num() % 2) * Facing * 45.f, -5.f);
		Stroll.Target = Person.X;
		Stroll.Wait = FMath::FRandRange(0.f, 6.f);
		TownStroll.Add(Stroll);
		SpawnPuppet(Stroll.Pos, Facing * 90.f, Person.Figure, false);
		// Kompakte, saubere Namensschilder (nur sichtbar wenn man nahe an der Person steht — kein Text-Salat durch Hauswände!)
		AActor* NameLbl = SpawnLabel(World, FVector(Person.X, Person.Y, 204.f), Facing * 90.f, Figures[Person.Figure].Name, 14.f);
		if (NameLbl) { NameLbl->SetActorHiddenInGame(true); }
		TownNames.Add(NameLbl);
		TownAway.Add(false);
	}
}

void ASTBGameMode::RefreshPeople()
{
	for (int32 i = 0; i < TownAway.Num() && i < static_cast<int32>(UE_ARRAY_COUNT(Townsfolk)); ++i)
	{
		const FTownPerson& Person = Townsfolk[i];
		const bool bAway = (LoveStage >= 3 && LovePartner == Person.Figure) || IsFigureInTraffic(Person.Figure);
		if (bAway == TownAway[i])
		{
			continue;
		}
		TownAway[i] = bAway;
		if (bAway)
		{
			RemovePuppet(Person.Figure, TownStroll[i].Pos);
		}
		else
		{
			SpawnPuppet(TownStroll[i].Pos, Person.Y > 0.f ? -90.f : 90.f, Person.Figure, false);
		}
		if (TownNames.IsValidIndex(i) && TownNames[i].IsValid())
		{
			TownNames[i]->SetActorHiddenInGame(bAway);
		}
	}
}

void ASTBGameMode::MoveTown(float DeltaSeconds)
{
	if (GetWorld()->IsPaused() || (Phase == 0 && !bOutside))
	{
		return;
	}
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	const FVector Player = Pawn ? Pawn->GetActorLocation() : FVector(0.f, 0.f, -100000.f);
	const int32 Speaking = Audio ? Audio->Speaker() : -1;
	for (int32 i = 0; i < TownStroll.Num() && i < static_cast<int32>(UE_ARRAY_COUNT(Townsfolk)); ++i)
	{
		if (TownAway.IsValidIndex(i) && TownAway[i])
		{
			continue;
		}
		const FTownPerson& Person = Townsfolk[i];
		FSTBStroll& Stroll = TownStroll[i];
		if (FVector::Dist2D(Player, Stroll.Pos) > 4200.f)
		{
			continue; // weit weg: nicht jeden Frame berechnen
		}
		FSTBPuppet* Puppet = Puppets.FindByPredicate([&Person, &Stroll](const FSTBPuppet& P) { return P.Figure == Person.Figure && FVector::Dist2D(P.Base, Stroll.Pos) < 5.f; });
		if (!Puppet)
		{
			continue;
		}
		FVector Pos = Stroll.Pos;
		float Yaw = Puppet->Yaw;
		int32 Motion = 0;
		Stroll.Wave -= DeltaSeconds;
		Stroll.Angry -= DeltaSeconds;
		Stroll.Calm -= DeltaSeconds;
		Stroll.ActTime -= DeltaSeconds;
		TownSingCooldown = FMath::Max(0.f, TownSingCooldown - DeltaSeconds);
		if (Stroll.Calm <= 0.f && Stroll.Angry <= 0.f && FVector::Dist2D(Player, Pos) < 550.f)
		{
			Stroll.Wave = 2.5f;
			Stroll.Calm = 40.f;
			if (Person.Figure == Franzi && TownSingCooldown <= 0.f && ChatWith < 0 && FestSongLine < 0)
			{
				TownSingCooldown = 35.f;
				static const TCHAR* const StreetSongs[] = {
					TEXT("♪ Servus Chef von Bad Radau, die Sonne lacht und der Himmel ist blau! ♪"),
					TEXT("♪ Ob Bus, ob Wirtshaus, ob Werkstatt-Tor — der Franzi singt dir ein Ständchen vor! ♪"),
					TEXT("♪ In Bad Radau da kennt di jedes Kind, weil deine Betriebe die besten sind! ♪"),
				};
				if (Audio) { Audio->Play(ASTBAudio::Chat1, TEXT("franzi_lied"), 0.38f); }
				ShowSubtitle(Franzi, StreetSongs[FranziSongIndex++ % 3], 5.5f);
			}
		}
		const bool bNear = FVector::Dist2D(Player, Pos) < 320.f;
		if (Stroll.Angry > 0.f || Stroll.Wave > 0.f)
		{
			Motion = Stroll.Angry > 0.f ? 3 : 2;
			Yaw = static_cast<float>((Player - Pos).Rotation().Yaw);
		}
		else if (Stroll.ActTime > 0.f && (bNear || ChatWith == Person.Figure || Speaking == Person.Figure))
		{
			Motion = Stroll.Act;
			Yaw = static_cast<float>((Player - Pos).Rotation().Yaw);
		}
		else if (bNear || ChatWith == Person.Figure || Speaking == Person.Figure)
		{
			Yaw = static_cast<float>((Player - Pos).Rotation().Yaw);
		}
		else if (Stroll.Wait > 0.f)
		{
			Stroll.Wait -= DeltaSeconds;
			Yaw = Person.Y > 0.f ? -90.f : 90.f; // zur Straße
			Motion = Stroll.ActTime > 0.f ? Stroll.Act : 0;
		}
		else if (!Puppet->bModel || Puppet->Walk.IsValid())
		{
			const float Left = Stroll.Target - static_cast<float>(Pos.X);
			const float Step = 100.f * DeltaSeconds;
			if (FMath::Abs(Left) <= Step)
			{
				Stroll.Target = Person.X + FMath::FRandRange(-350.f, 350.f);
				Stroll.Wait = FMath::FRandRange(2.f, 8.f);
				// Beim Stehenbleiben sauber stehen bleiben (NIEMALS Rest/Hocken in der Luft!)
			}
			else
			{
				Pos.X += Left > 0.f ? Step : -Step;
				Yaw = Left > 0.f ? 0.f : 180.f;
				Motion = 1;
			}
		}
		Stroll.Pos = Pos;
		PosePuppet(*Puppet, Pos, Yaw, Motion);
		if (AActor* Arm = Puppet->Arm.Get())
		{
			const float Swing = FMath::Sin(Stroll.Calm * (Motion == 3 ? 18.f : 9.f));
			const FVector ArmAt = Motion == 2 ? FVector(0.f, 40.f + 8.f * Swing, 160.f) : Motion == 3 ? FVector(28.f + 10.f * Swing, 30.f, 140.f) : FVector(0.f, 35.f, 116.f);
			const FRotator Lean(Motion == 3 ? 65.f : 0.f, Yaw, Motion == 2 ? 20.f * Swing : 0.f);
			Arm->SetActorLocationAndRotation(Pos + FRotator(0.f, Yaw, 0.f).RotateVector(ArmAt), Lean);
		}
		if (TownNames.IsValidIndex(i) && TownNames[i].IsValid())
		{
			const bool bShowName = FVector::Dist2D(Player, Pos) < 720.f;
			TownNames[i]->SetActorHiddenInGame(!bShowName);
			if (bShowName)
			{
				TownNames[i]->SetActorLocationAndRotation(FVector(Pos.X, Pos.Y, 204.f), FRotator(0.f, static_cast<float>((Player - Pos).Rotation().Yaw), 0.f));
			}
		}
	}
}

void ASTBGameMode::Gesture(int32 Figure, int32 Motion)
{
	for (int32 i = 0; i < TownStroll.Num() && i < static_cast<int32>(UE_ARRAY_COUNT(Townsfolk)); ++i)
	{
		if (Townsfolk[i].Figure != Figure || Motion < 4 || Motion > 8)
		{
			continue;
		}
		FSTBStroll& Stroll = TownStroll[i];
		float Length = 2.5f;
		for (const FSTBPuppet& Puppet : Puppets)
		{
			if (Puppet.Figure == Figure && Puppet.Gestures[Motion - 4].IsValid() && FVector::Dist2D(Puppet.Base, Stroll.Pos) < 5.f)
			{
				Length = Puppet.Gestures[Motion - 4]->GetPlayLength();
			}
		}
		Stroll.Act = Motion;
		Stroll.ActTime = Length;
		Stroll.Wave = 0.f;
	}
}

void ASTBGameMode::UpsetPerson(int32 Figure)
{
	for (int32 i = 0; i < TownStroll.Num() && i < static_cast<int32>(UE_ARRAY_COUNT(Townsfolk)); ++i)
	{
		if (Townsfolk[i].Figure == Figure)
		{
			TownStroll[i].Angry = 4.f;
			TownStroll[i].Wave = 0.f;
			TownStroll[i].Calm = 60.f;
		}
	}
}

int32 ASTBGameMode::TownPersonNear(const FVector& Here, float Radius, int32 Figure) const
{
	for (int32 i = 0; i < static_cast<int32>(UE_ARRAY_COUNT(Townsfolk)); ++i)
	{
		const FTownPerson& Person = Townsfolk[i];
		if ((Figure < 0 || Person.Figure == Figure) && !(TownAway.IsValidIndex(i) && TownAway[i]) && FVector::Dist2D(Here, TownStroll.IsValidIndex(i) ? TownStroll[i].Pos : FVector(Person.X, Person.Y, 90.f)) < Radius)
		{
			return Person.Figure;
		}
	}
	return -1;
}

void ASTBGameMode::SetTownWalls(ASTBWalker* Walker)
{
	const TArray<FSTBRect> Ground = { FSTBRect{ -4800.f, -2600.f, 44500.f, 43200.f } };
	Walker->SetHome(Ground, Solids);
}

void ASTBGameMode::GoOutside(ASTBWalker* Walker)
{
	bOutside = true;
	bPlayerSeated = false;
	if (Walker)
	{
		Walker->StopRest();
	}
	bAtPC = false;
	bShop = false;
	bNotebook = false;
	bRegister = false;
	bEmpire = false;
	RenamingCompany = -1;
	ChatWith = -1;
	bBuildMenu = false;
	SetTownWalls(Walker);
	Walker->WalkSpeed = bFit || SkillLevel[3] >= 2 ? 620.f : 450.f;
	Walker->SetActorLocationAndRotation(HomeDoor, FRotator(0.f, -125.f, 0.f));
}

void ASTBGameMode::GoInside(APlayerController* PC, ASTBBus* Bus)
{
	const int32 Keep = PlannedRoute;
	EnterRoom(PC, Bus, true);
	PlannedRoute = Keep;
}

void ASTBGameMode::UpdateSetup(APlayerController* PC)
{
	SetCursor(PC, true);
	if (ASTBWalker* Walker = HomeWalker.Get())
	{
		Walker->bFrozen = true;
	}

	int32 Choice = PC->WasInputKeyJustPressed(EKeys::One) ? 0 : PC->WasInputKeyJustPressed(EKeys::Two) ? 1 : PC->WasInputKeyJustPressed(EKeys::Three) ? 2 : -1;
	float MouseX = 0.f;
	float MouseY = 0.f;
	const ASTBHud* Hud = Cast<ASTBHud>(PC->GetHUD());
	const int32 Code = Hud && PC->WasInputKeyJustPressed(EKeys::LeftMouseButton) && PC->GetMousePosition(MouseX, MouseY) ? Hud->ButtonAt(MouseX, MouseY) : 0;
	if (Code >= ASTBHud::SetupButton)
	{
		Choice = Code - ASTBHud::SetupButton;
	}
	if (Choice < 0)
	{
		return;
	}
	if (SetupStep == 0 && Choice < 2)
	{
		bFahrerin = Choice == 0;
		GConfig->SetBool(TEXT("SmallTownBoss"), TEXT("Fahrerin"), bFahrerin, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
		SetupStep = 1;
	}
	else if (SetupStep == 1)
	{
		StoryId = Choice;
		SetupStep = 2;
	}
	else if (SetupStep == 2)
	{
		Branch = Choice;
		GConfig->SetInt(*SlotSection(), TEXT("Branche"), Branch, GGameUserSettingsIni);
		NewGame();
		SetCursor(PC, false);
		StartFilm(PC);
	}
}

void ASTBGameMode::UpdateTown(APlayerController* PC, ASTBWalker* Walker, ASTBBus* Bus)
{
	if (ActivePlotMenu >= 0)
	{
		UpdatePlotMenu(PC, Walker);
		return;
	}

	const FVector Here = Walker->GetActorLocation();
	const bool bToWork = PlannedRoute >= 0;
	const FVector InnDoor(Places[1].DoorX, Places[1].DoorY, 90.f);
	const FVector GarageDoor(Places[9].DoorX, Places[9].DoorY, 90.f);
	const FVector Goal = ActiveFireCall >= 0 ? FireCallPos : Branch == 1 ? InnDoor : Branch == 2 ? GarageDoor : bToWork ? BusSpot : HomeDoor;
	bHasGoal = true;
	ActiveGoal = Goal;
	ActiveGoalName = ActiveFireCall >= 0 ? FString(TEXT("FEUERWEHR-EINSATZ!")) : Branch == 1 ? GetCompanyName(1) : Branch == 2 ? GetCompanyName(2) : bToWork ? GetCompanyName(0) : FString(TEXT("Daheim"));
	if (Marker)
	{
		Marker->SetActorLocation(FVector(Goal.X, Goal.Y, 3.f));
	}

	FString Prompt;
	int32 Person = INDEX_NONE;
	int32 Place = INDEX_NONE;
	int32 ExtraBuilding = INDEX_NONE;
	int32 NearPlot = INDEX_NONE;
	const bool bAtPrivateCar = ActiveCarKind > 0 && ParkedCarActor.IsValid() && FVector::Dist2D(Here, ParkedCarLoc) < 340.f;
	const bool bAtFireCall = ActiveFireCall >= 0 && FVector::Dist2D(Here, FireCallPos) < 420.f;
	const bool bAtRentHouse = FVector::Dist2D(Here, RentHouseDoor) < 260.f;
	// Voll nutzbarer Außen-Thermengarten: beide Außenbecken zum echten Schwimmen & alle Sonnenliegen benutzbar!
	const FVector PoolA(20200.f - 760.f, 7800.f - 480.f, 0.f);
	const FVector PoolB(20200.f + 960.f, 7800.f - 520.f, 0.f);
	const bool bInPoolA = FVector::Dist2D(Here, PoolA) < 760.f;
	const bool bInPoolB = FVector::Dist2D(Here, PoolB) < 520.f;
	// Nächste freie Sonnenliege (auf den anderen liegen die Wellness-Gäste)
	const float LoungerX[5] = { 20200.f - 1490.f, 20200.f - 1270.f, 20200.f - 630.f, 20200.f + 270.f, 20200.f + 1330.f };
	FVector Lounger = FVector::ZeroVector;
	float LoungerDist = 170.f;
	for (const float LX : LoungerX)
	{
		const FVector Spot(LX, 7800.f - 1315.f, 38.f);
		const float Dist = FVector::Dist2D(Here, Spot);
		if (Dist < LoungerDist)
		{
			LoungerDist = Dist;
			Lounger = Spot;
		}
	}
	const bool bAtOutdoorLounger = !bInPoolA && !bInPoolB && LoungerDist < 170.f;
	const bool bNearOutdoorPool = !bAtOutdoorLounger && (FVector::Dist2D(Here, PoolA) < 930.f || FVector::Dist2D(Here, PoolB) < 680.f);
	if (Walker->bSwimming && !bInPoolA && !bInPoolB)
	{
		Walker->bSwimming = false;
		Walker->SetActorLocation(FVector(Here.X, Here.Y, 90.f));
	}

	// Sitzbare Biertische & Dorfplatz-Bänke (Spieler kann sich mit E wirklich hinsetzen, ausruhen & mit E/WASD wieder aufstehen!)
	if (UpdateResting(PC, Walker))
	{
		return;
	}
	if (bPlayerSeated)
	{
		Walker->bFrozen = false;
		Walker->SetActorLocation(SeatedPos);
		NeedEnergy = FMath::Min(100.f, NeedEnergy + 12.f * GetWorld()->GetDeltaSeconds());
		SetPrompt(TEXT("Du sitzt gemütlich auf der Bank (Energie lädt auf!)  |  E oder Leertaste: Wieder aufstehen"));
		if (PC->WasInputKeyJustPressed(EKeys::E) || PC->WasInputKeyJustPressed(EKeys::SpaceBar) || PC->WasInputKeyJustPressed(EKeys::W) || PC->WasInputKeyJustPressed(EKeys::S))
		{
			bPlayerSeated = false;
			Walker->StopRest();
			Walker->SetActorLocation(SeatedReturnPos);
		}
		return;
	}
	struct FSeatSpot { FVector Pos; float Yaw; const TCHAR* Name; };
	const FSeatSpot SeatSpots[] = {
		{ FVector(6180.f, 2875.f, 52.f),   90.f, TEXT("Wirtshaus-Biertisch") },
		{ FVector(6180.f, 3005.f, 52.f),  -90.f, TEXT("Wirtshaus-Biertisch") },
		{ FVector(6180.f, 3495.f, 52.f),   90.f, TEXT("Wirtshaus-Biertisch") },
		{ FVector(6180.f, 3625.f, 52.f),  -90.f, TEXT("Wirtshaus-Biertisch") },
		{ FVector(7350.f, 5190.f, 52.f),   90.f, TEXT("Fest-Biertisch") },
		{ FVector(9750.f, 5090.f, 52.f),   90.f, TEXT("Fest-Biertisch") },
		{ FVector(8600.f, 5745.f, 52.f),  -90.f, TEXT("Dorfplatz-Bank") },
		{ FVector(7798.f, 4950.f, 52.f),    0.f, TEXT("Dorfplatz-Bank") },
		{ FVector(9402.f, 4950.f, 52.f),  180.f, TEXT("Dorfplatz-Bank") },
		{ FVector(8600.f, 4152.f, 52.f),   90.f, TEXT("Dorfplatz-Bank") },
	};
	int32 NearSeatIdx = INDEX_NONE;
	for (int32 si = 0; si < static_cast<int32>(UE_ARRAY_COUNT(SeatSpots)); ++si)
	{
		if (FVector::Dist2D(Here, SeatSpots[si].Pos) < 185.f)
		{
			NearSeatIdx = si;
			break;
		}
	}
	const bool bAtBus = FVector::Dist2D(Here, BusSpot) < 620.f;
	if (bAtBus != Bus->IsDoorOpen())
	{
		Bus->ToggleDoor();
		if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("tuer"), 0.6f); }
	}
	const bool bAtDoor = FVector::Dist2D(Here, HomeDoor) < 220.f;
	for (int32 i = 0; i < PlotCount; ++i)
	{
		if (FVector::Dist2D(Here, PlotSignPosition(i)) < 430.f)
		{
			NearPlot = i;
			break;
		}
	}
	for (int32 i = 0; i < static_cast<int32>(UE_ARRAY_COUNT(ExtraDoors)); ++i)
	{
		if (FVector::Dist2D(Here, FVector(ExtraDoors[i].X, ExtraDoors[i].Y, 90.f)) < 290.f)
		{
			ExtraBuilding = i;
			break;
		}
	}
	for (int32 i = 0; i < static_cast<int32>(UE_ARRAY_COUNT(Townsfolk)); ++i)
	{
		if (!(TownAway.IsValidIndex(i) && TownAway[i]) && TownStroll.IsValidIndex(i) && FVector::Dist2D(Here, TownStroll[i].Pos) < 200.f)
		{
			Person = i;
		}
	}
	for (int32 i = 0; i < static_cast<int32>(UE_ARRAY_COUNT(Places)); ++i)
	{
		if (FVector::Dist2D(Here, FVector(Places[i].DoorX, Places[i].DoorY, 90.f)) < 240.f)
		{
			Place = i;
		}
	}
	if (Person != INDEX_NONE && Place != INDEX_NONE && FVector::Dist2D(Here, FVector(Places[Place].DoorX, Places[Place].DoorY, 90.f)) < FVector::Dist2D(Here, TownStroll[Person].Pos))
	{
		Person = INDEX_NONE;
	}
	if (bAtFireCall)
	{
		static const TCHAR* FirePrompts[4] = {
			TEXT("E: FEUERWEHR-EINSATZ — Kommandant Ferdl beim Baum-Wegräumen helfen!"),
			TEXT("E: FEUERWEHR-EINSATZ — Brand gemeinsam mit Ferdl löschen!"),
			TEXT("E: FEUERWEHR-EINSATZ — Entlaufene Goaß sicher einfangen!"),
			TEXT("E: FEUERWEHR-EINSATZ — Pumpe aufstellen & Straße abpumpen!")
		};
		Prompt = FirePrompts[FMath::Clamp(ActiveFireCall, 0, 3)];
	}
	else if (bAtPrivateCar)
	{
		int32 CarCount = 0;
		for (int32 k = 0; k < 4; ++k) { if ((OwnedCars & (1 << k)) != 0) { ++CarCount; } }
		Prompt = CarCount > 1
			? FString::Printf(TEXT("E: In dein Privatauto (%s) einsteigen  |  Q: Anderes Auto wählen"), *GetCarName(ActiveCarKind))
			: FString::Printf(TEXT("E: In dein Privatauto (%s) einsteigen & selber fahren"), *GetCarName(ActiveCarKind));
	}
	else if (bAtBus)
	{
		Prompt = bToWork
			? FString::Printf(TEXT("E: einsteigen und Schicht starten (%s)"), *GetCompanyName(0))
			: (OwnedBranches & 1) == 0
				? FString::Printf(TEXT("%s: Der Bus parkt hier im Depot (andere Branche gewählt)."), *GetCompanyName(0))
				: FString::Printf(TEXT("%s: Wähle zuerst daheim am PC eine Route."), *GetCompanyName(0));
	}
	else if (bAtDoor)
	{
		Prompt = HomeSlot == -1 ? TEXT("E: ins Elternhaus (Daheim) hineingehen") : TEXT("E: Mama & Papa im Elternhaus besuchen");
	}
	else if (bAtRentHouse)
	{
		Prompt = bRentedHouse
			? TEXT("E: Dein Miet-Haus Hauptstraße (hineingehen / wohnen)")
			: TEXT("E: Miet-Haus Hauptstraße ansehen & mieten (85 €/Tag, sofort möbliert!)");
	}
	else if (NearPlot != INDEX_NONE)
	{
		const FRealEstatePlot& P = RealEstatePlots[NearPlot];
		const int32 St = PlotState[NearPlot];
		if (St == 0)       { Prompt = FString::Printf(TEXT("E: %s ansehen & kaufen (%d Euro)"), P.Name, P.LandPrice); }
		else if (St == 1)  { Prompt = FString::Printf(TEXT("E: Auf %s selbst bauen oder Immobilie errichten!"), P.Name); }
		else if (St >= 10) { Prompt = FString::Printf(TEXT("E: Dein Selbstbau-Wohnhaus auf %s (Stufe %d/5 — E: bauen / betreten)"), P.Name, St - 9); }
		else               { Prompt = FString::Printf(TEXT("E: Dein %s betreten / als Zuhause wählen"), PlotBuildings[FMath::Clamp(St - 2, 0, 2)].Name); }
	}
	else if (ExtraBuilding != INDEX_NONE)
	{
		Prompt = FString::Printf(TEXT("E: %s betreten"), ExtraDoors[ExtraBuilding].Name);
	}
	else if (Walker->bSwimming)
	{
		Prompt = TEXT("Du schwimmst im warmen Außen-Thermalbecken!  WASD: Schwimmen  |  E: Aus dem Wasser steigen");
	}
	else if (bNearOutdoorPool)
	{
		Prompt = TEXT("E: Ins warme Außen-Thermalbecken springen & schwimmen! (+100 % Energie & Ruf +2)");
	}
	else if (bAtOutdoorLounger)
	{
		Prompt = TEXT("E: Auf der Sonnenliege der Therme entspannen (+100 % Energie & Erholungs-Bonus!)");
	}
	else if (NearSeatIdx != INDEX_NONE)
	{
		Prompt = FString::Printf(TEXT("E: Auf %s hinsetzen & gemütlich verschnaufen"), SeatSpots[NearSeatIdx].Name);
	}
	else if (Person != INDEX_NONE)
	{
		Prompt = FString::Printf(TEXT("E: %s anreden"), Figures[Townsfolk[Person].Figure].Name);
	}
	else if (Place != INDEX_NONE)
	{
		Prompt = Place == 1 ? ((OwnedBranches & 2) != 0 ? FString::Printf(TEXT("E: in dein %s"), *GetCompanyName(1)) : FString::Printf(TEXT("E: ins %s (bei Hanni aushelfen)"), *GetCompanyName(1)))
			: Place == 9 ? ((OwnedBranches & 4) != 0 ? FString::Printf(TEXT("E: in deine %s"), *GetCompanyName(2)) : FString::Printf(TEXT("E: in die %s (beim Toni aushelfen)"), *GetCompanyName(2)))
			: FString::Printf(TEXT("E: %s betreten"), Places[Place].Sign);
		if (Place != 1 && Place != 9 && !IsStoreOpen(Place))
		{
			Prompt = FString::Printf(TEXT("%s: geschlossen (offen %s)"), Places[Place].Sign, *StoreHoursText(Place));
		}
	}

	UpdateFestSong(PC->GetWorld()->GetDeltaSeconds(), Here);
	if (ChatWith >= 0)
	{
		UpdateChat(PC, Here);
		if (StammProps.Num() > 0) // auch während wir reden, wird am Stammtisch weitergespielt
		{
			UpdateStammtisch(PC->GetWorld()->GetDeltaSeconds());
			UpdateSeatedArms();
		}
		return;
	}
	if (UpdateHome(PC, Walker, Here) || UpdateFest(PC, Walker, Here) || UpdatePolice(PC, Walker, Here))
	{
		return;
	}
	SetPrompt(Prompt);

	if (bAtPrivateCar && PC->WasInputKeyJustPressed(EKeys::Q))
	{
		CycleOwnedCar();
		return;
	}

	if (!PC->WasInputKeyJustPressed(EKeys::E))
	{
		return;
	}
	if (bAtFireCall)
	{
		CompleteFireCall();
	}
	else if (bAtPrivateCar)
	{
		EnterPrivateCar(PC, Walker, Bus);
	}
	else if (bAtBus && bToWork)
	{
		const int32 Route2 = PlannedRoute;
		PlannedRoute = -1;
		bOutside = false;
		StartShift(Route2, PC, Bus);
	}
	else if (bAtDoor)
	{
		GoInside(PC, Bus);
	}
	else if (bAtRentHouse)
	{
		ActivePlotMenu = 100;
		SetCursor(PC, true);
		Walker->bNoLook = true;
	}
	else if (NearPlot != INDEX_NONE)
	{
		ActivePlotMenu = NearPlot;
		SetCursor(PC, true);
		Walker->bNoLook = true;
	}
	else if (ExtraBuilding != INDEX_NONE)
	{
		Walker->bSwimming = false;
		EnterStore(ExtraDoors[ExtraBuilding].StoreIndex, PC, Walker);
	}
	else if (Walker->bSwimming)
	{
		Walker->bSwimming = false;
		Walker->SetActorLocation(FVector(20200.f, 7800.f - 1120.f, 90.f));
		if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("wasser"), 0.5f); }
		Tell(TEXT("Frisch erholt aus dem Außen-Thermalbecken gestiegen!"), FColor::Green);
	}
	else if (bNearOutdoorPool)
	{
		Walker->bSwimming = true;
		const FVector JumpTo = (FVector::Dist2D(Here, PoolA) <= FVector::Dist2D(Here, PoolB)) ? PoolA : PoolB;
		Walker->SetActorLocation(FVector(JumpTo.X, JumpTo.Y, 54.f));
		NeedEnergy = 100.f;
		bFit = true;
		Walker->WalkSpeed = 540.f;
		Walker->bFastRecovery = true;
		if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("wasser"), 0.65f); }
		Tell(TEXT("Platsch! Du schwimmst im dampfenden Außen-Thermalbecken von Bad Radau! (WASD schwimmen, E raus)"), FColor::Cyan);
	}
	else if (bAtOutdoorLounger)
	{
		NeedEnergy = 100.f;
		bFit = true;
		Walker->WalkSpeed = 540.f;
		Walker->bFastRecovery = true;
		Tell(TEXT("Herrliches Sonnenbaden auf der Therme-Liege! Energie 100 % & Ausdauer-Boost aktiv!"), FColor::Green);
		Walker->StartLie(Lounger, FVector(0.f, -1.f, 0.f));
	}
	else if (NearSeatIdx != INDEX_NONE)
	{
		bPlayerSeated = true;
		SeatedReturnPos = Here;
		SeatedPos = SeatSpots[NearSeatIdx].Pos;
		SeatedYaw = SeatSpots[NearSeatIdx].Yaw;
		Walker->SetActorLocationAndRotation(SeatedPos, FRotator(0.f, SeatedYaw, 0.f));
		// Bänke am Dorfplatz sind etwas höher als die Bierbänke
		Walker->StartSit(FVector(SeatedPos.X, SeatedPos.Y, NearSeatIdx >= 6 ? 18.f : 5.f), SeatedYaw);
		Tell(FString::Printf(TEXT("Du sitzt gemütlich auf der %s — Energie lädt auf!"), SeatSpots[NearSeatIdx].Name), FColor::Green);
	}
	else if (Person != INDEX_NONE)
	{
		StartChat(Townsfolk[Person].Figure, FVector(TownStroll[Person].Pos.X, TownStroll[Person].Pos.Y, 90.f));
	}
	else if (Place == 1)
	{
		EnterInn(PC, Walker);
	}
	else if (Place == 9)
	{
		EnterGarage(PC, Walker);
	}
	else if (Place != INDEX_NONE)
	{
		EnterStore(Place, PC, Walker);
	}
}

void ASTBGameMode::BuildRoom()
{
	UWorld* World = GetWorld();
	FSTBRaum Raum(RoomAt);
	auto Box = [&Raum](float X, float Y, float Z, const FVector& Size, const FLinearColor& Color)
	{
		Raum.Box(X, Y, Z, Size, Color);
	};	const FLinearColor Wood(0.22f, 0.1f, 0.03f);
	const FLinearColor Wall(0.55f, 0.42f, 0.2f);
	const FLinearColor Black(0.01f, 0.01f, 0.01f);

	Raum.Shell(-900.f, 300.f, 320.f, 300.f, FLinearColor(0.20f, 0.085f, 0.028f), FLinearColor(0.58f, 0.43f, 0.22f), true);	// Zwei warme gemütliche Deckenlampen (PointLights!) im Schlafzimmer & Wohnzimmer — damit Mama & Papa warm & sauber ausgeleuchtet sind!
	for (const FVector& LampOff : { FVector(20.f, 0.f, 278.f), FVector(-610.f, 0.f, 278.f) })
	{
		if (APointLight* RoomLamp = World->SpawnActor<APointLight>(RoomAt + LampOff, FRotator::ZeroRotator))
		{
			RoomLamp->PointLightComponent->SetMobility(EComponentMobility::Movable);
			RoomLamp->PointLightComponent->SetIntensity(7200.f);
			RoomLamp->PointLightComponent->SetAttenuationRadius(1150.f);
			RoomLamp->PointLightComponent->SetLightColor(FLinearColor(1.0f, 0.93f, 0.80f));
			RoomLamp->PointLightComponent->SetCastShadows(false);
		}
		Box(LampOff.X, LampOff.Y, 294.f, FVector(58, 58, 10), FLinearColor(1.0f, 0.94f, 0.72f));
	}
	for (const TPair<FVector, FVector>& RW : { // Zwischenwand zum Wohnzimmer
		TPair<FVector, FVector>(FVector(-300, -90, 150), FVector(10, 460, 300)),
		TPair<FVector, FVector>(FVector(-300, 290, 150), FVector(10, 60, 300)),
		TPair<FVector, FVector>(FVector(-300, 200, 265), FVector(10, 120, 70)) })
	{
		Box(RW.Key.X, RW.Key.Y, RW.Key.Z, RW.Value, Wall);
	}
	// Schreibtisch mit PC
	Box(255, -20, 75, FVector(75, 190, 6), Wood);
	Box(255, -105, 37, FVector(70, 8, 72), Wood);
	Box(255, 65, 37, FVector(70, 8, 72), Wood);
	Box(272, -20, 82, FVector(20, 30, 8), Black);
	Box(275, -20, 112, FVector(6, 82, 54), Black);
	Box(271, -20, 112, FVector(2, 74, 46), FLinearColor(0.05f, 0.35f, 0.8f));
	Box(240, -20, 80, FVector(20, 55, 3), Black);
	Box(240, 30, 80, FVector(12, 8, 4), Black);
	Box(180, -20, 48, FVector(50, 50, 8), FLinearColor(0.3f, 0.02f, 0.02f));
	Box(157, -20, 82, FVector(8, 50, 60), FLinearColor(0.3f, 0.02f, 0.02f));

	// Bett mit Kopfteil, Decke, Polster und Teddy
	Box(110, 240, 30, FVector(240, 130, 34), Wood);
	Box(236, 240, 68, FVector(12, 138, 100), Wood);
	Box(-14, 240, 46, FVector(12, 138, 56), Wood);
	Raum.In(TEXT("Stoff"), FLinearColor(0.72f, 0.70f, 0.64f), 0.95f).RoundBox(FVector(110, 240, 54), FVector(228, 120, 18), 7.f);
	Raum.In(TEXT("Stoff"), FLinearColor(0.02f, 0.10f, 0.34f), 0.95f).RoundBox(FVector(62, 238, 66), FVector(138, 128, 12), 5.f);
	Raum.In(TEXT("Stoff"), FLinearColor(0.80f, 0.78f, 0.74f), 0.95f).Blob(FVector(196, 240, 70), FVector(24, 44, 11));
	for (const FVector& Fell : { FVector(160, 212, 82), FVector(160, 212, 103), FVector(160, 202, 114), FVector(160, 222, 114) })
	{
		const float R = Fell.Z < 90 ? 13.f : Fell.Z < 110 ? 10.f : 4.5f;
		Raum.In(TEXT("Stoff"), FLinearColor(0.30f, 0.14f, 0.04f), 0.95f).Blob(Fell, FVector(R, R, R));
	}

	// Bilder und Regal
	Raum.Picture(FVector(292.f, -200.f, 178.f), 180.f, 100.f, 120.f, FLinearColor(0.45f, 0.05f, 0.03f));
	Raum.Picture(FVector(292.f, 130.f, 178.f), 180.f, 130.f, 95.f, FLinearColor(0.30f, 0.52f, 0.72f));
	// Küche und Wohnzimmer
	const FLinearColor White(0.75f, 0.75f, 0.72f);
	const FLinearColor Red(0.35f, 0.03f, 0.02f);
	Box(-600, -60, 76, FVector(160, 110, 8), Wood);
	for (const float LegX : { -670.f, -530.f })
	{
		Box(LegX, -105, 38, FVector(10, 10, 72), Wood);
		Box(LegX, -15, 38, FVector(10, 10, 72), Wood);
	}
	Box(-600, -60, 84, FVector(34, 34, 8), White);
	// Küchenzeile mit Holzfronten und Arbeitsplatte, Herd, Kühlschrank
	Box(-625, -292, 44, FVector(350, 55, 84), FLinearColor(0.20f, 0.085f, 0.028f));
	for (int32 i = 0; i < 5; ++i)
	{
		Box(-765.f + i * 70.f, -262.f, 44, FVector(60, 5, 66), FLinearColor(0.36f, 0.17f, 0.05f));
		Raum.In(TEXT("Putz"), FLinearColor(0.45f, 0.27f, 0.06f), 0.25f).Blob(FVector(-745.f + i * 70.f, -257.f, 52.f), FVector(4, 4, 4));
	}
	Box(-625, -288, 91, FVector(362, 66, 9), FLinearColor(0.48f, 0.27f, 0.07f));
	Box(-560, -290, 98, FVector(80, 48, 5), Black);
	Box(-560, -290, 112, FVector(34, 34, 24), Red);
	Raum.In(TEXT("Putz"), White, 0.2f).RoundBox(FVector(-850, -272, 92), FVector(70, 68, 180), 9.f);
	Raum.In(TEXT("Putz"), FLinearColor(0.20f, 0.22f, 0.25f), 0.2f).Tube({ { -822.f, -235.f, 100.f }, { -822.f, -235.f, 150.f } }, 3.f);
	// Sofa
	Raum.In(TEXT("Stoff"), Red, 0.95f).RoundBox(FVector(-795, 230, 32), FVector(100, 130, 40), 14.f);
	Raum.In(TEXT("Stoff"), Red, 0.95f).RoundBox(FVector(-842, 230, 76), FVector(28, 130, 78), 12.f);
	for (const float E : { -68.f, 68.f }) { Raum.In(TEXT("Stoff"), Red, 0.95f).RoundBox(FVector(-795, 230.f + E, 52), FVector(104, 22, 46), 10.f); }
	Raum.In(TEXT("Stoff"), FLinearColor(0.75f, 0.52f, 0.05f), 0.95f).Blob(FVector(-815, 196, 66), FVector(12, 22, 20));
	// Fertig eingerichtet: Bücher, Teppiche, Pflanzen, Bilder, Geschirr, Stühle, Nachtlicht
	Raum.Shelf(FVector(20.f, -292.f, 0.f), 90.f, 130.f, 128.f, FSTBRaum::Buecher, 31);
	Raum.Shelf(FVector(-870.f, -150.f, 0.f), 0.f, 110.f, 200.f, FSTBRaum::Glaeser, 32);
	Raum.Shelf(FVector(-420.f, -292.f, 0.f), 90.f, 90.f, 90.f, FSTBRaum::Dosen, 33);
	Raum.Rug(40.f, 40.f, 230.f, 190.f, FLinearColor(0.03f, 0.08f, 0.24f));
	Raum.Rug(-650.f, 160.f, 220.f, 210.f, FLinearColor(0.28f, 0.02f, 0.015f));
	Raum.Plant(255.f, -280.f);
	Raum.Plant(-355.f, 285.f);
	Raum.Plant(-850.f, 85.f);
	Raum.Picture(FVector(-306.f, -130.f, 185.f), 180.f, 130.f, 90.f, FLinearColor(0.30f, 0.52f, 0.72f));
	Raum.Picture(FVector(-294.f, -130.f, 185.f), 0.f, 110.f, 80.f, FLinearColor(0.72f, 0.50f, 0.24f));
	Raum.Clock(FVector(-890.f, 150.f, 225.f), 0.f);
	Raum.Chair(-600.f, -145.f, 90.f, FLinearColor(0.30f, 0.02f, 0.015f));
	Raum.Chair(-600.f, 25.f, -90.f, FLinearColor(0.30f, 0.02f, 0.015f));
	for (const float DY : { -90.f, -30.f })
	{
		Raum.In(TEXT("Putz"), FLinearColor(0.72f, 0.68f, 0.56f), 0.15f).Lathe(FVector(-640.f, DY, 80.f), { {0, 0}, {12, 0}, {19, 4}, {0, 3} }, 16);
		Raum.In(TEXT("Putz"), FLinearColor(0.28f, 0.09f, 0.035f), 0.4f).Lathe(FVector(-560.f, DY, 80.f), { {0, 0}, {8, 0}, {9, 18}, {0, 17} }, 12);
	}
	Raum.In(TEXT("Putz"), FLinearColor(0.20f, 0.22f, 0.25f), 0.2f).Lathe(FVector(-650.f, -290.f, 96.f), { {0, 0}, {22, 0}, {24, 24}, {26, 26}, {4, 32}, {0, 36} }, 16);
	Raum.Box(262.f, 270.f, 50.f, FVector(50, 44, 96), FLinearColor(0.20f, 0.085f, 0.028f));
	Raum.In(TEXT("Putz"), FLinearColor(1.f, 0.65f, 0.28f), 0.4f, 2.5f).Lathe(FVector(262.f, 270.f, 100.f), { {0, 0}, {18, 0}, {11, 24}, {0, 25} }, 14);
	Raum.Spawn(this);
	RoomBlocks = Raum.Blockers();

	SpawnPuppet(RoomAt + FVector(-520.f, -200.f, -3.f), 180.f, Monika, false);
	SpawnPuppet(RoomAt + FVector(-690.f, 230.f, -3.f), 0.f, Josef, false);

	Marker = STBShapes::Box(World, FVector(0.f, 0.f, -500.f), FVector(260, 260, 6), FLinearColor(0.95f, 0.72f, 0.08f), false);
}

void ASTBGameMode::ResetBus(ASTBBus* Bus)
{
	Riders.Reset();
	Quiet();
	Money = 0;
	Boarded = 0;
	bSeppSeen = false;
	bGoatDay = FMath::FRand() < 0.3f;
	GoatAt = FMath::RandRange(2, 6);
	SeppStops = 0;
	Piles.Reset();
	Wipes = 0;
	bSaleOpen = false;
	TillCents = 0;
	ResetFun(Bus);
	TaxiStage = 0;
	TaxiFigure = -1;
	NextTaxiTime = 40.f;
	ControlTime = 0.f;
	FastTime = 0.f;
	bSpeedWarned = false;
	bThiefSeen = false;
	bGoatLoose = false;
	bStolen = false;
	SuitcaseState = 0;
	StrollerState = 0;
	ChoiceTime = 0.f;
	ChoiceSeat = -1;
	QuestionOpen = 0.f;
	QuestionTime = 12.f;
	DlgStep = 0;
	ChatTime = 25.f;
	TheftTime = 0.f;
	BallTime = 0.f;
	Turns = 0;
	BoltsDone = 0;
	FingerTime = 0.f;
	SmokingTime = 0.f;
	for (AActor* Part : HandParts) { Part->SetActorHiddenInGame(true); }
	for (AActor* Part : CigaretteParts) { Part->SetActorHiddenInGame(true); }

	TArray<FSTBSeat> Empty;
	Empty.SetNum(ASTBBus::SeatCount);
	Bus->SetPassengers(Empty);
	Bus->SetModernBus(bModernBus);
	Bus->SetGoat(false, 0.f, 0.f, 0.f);
	for (int32 i = 0; i < ASTBBus::PileCount; ++i)
	{
		Bus->SetPile(i, false, 0.f, 0.f);
	}
	Bus->SetSuitcase(false, 0.f, 0.f);
	Bus->SetStroller(false, 0.f, 0.f);
	Bus->SetBall(false, FVector::ZeroVector);
	Bus->SetBroken(false);
	if (Bus->IsDoorOpen())
	{
		Bus->ToggleDoor();
	}
	Bus->TowTo(BusParkingLocation(), BusParkingYaw());
	PrevSpeed = 0.f;

	for (int32 i = 0; i < Stops.Num(); ++i)
	{
		for (const TWeakObjectPtr<AActor>& Person : Stops[i].Waiting)
		{
			if (Person.IsValid())
			{
				Person->Destroy();
			}
		}
		Stops[i].Waiting.Reset();
		AddWaiting(i, Ruf >= 70 ? 3 : 2);
	}
}

void ASTBGameMode::SetNightTime(bool bNewNight, ASTBBus* Bus)
{
	bNight = bNewNight;
	WorldClockHours = bNewNight ? 22.0f : 10.5f;
	CurrentNightFactor = bNewNight ? 1.0f : 0.0f;
	LastSkyRecaptureHour = -10.f;
	for (int32 i = 0; i < Lights.Num(); ++i)
	{
		if (ADirectionalLight* Light = Lights[i].Get())
		{
			Light->GetLightComponent()->SetIntensity(i == 0 ? (bNight ? 0.55f : 3.6f) : (bNight ? 0.14f : 0.35f));
			const FLinearColor DayCol = i == 0 ? FLinearColor(1.0f, 0.92f, 0.80f) : FLinearColor(0.68f, 0.82f, 1.0f);
			Light->GetLightComponent()->SetLightColor(bNight ? FLinearColor(0.35f, 0.48f, 1.0f) : DayCol);
		}
	}
	if (AExponentialHeightFog* Fog = FogRef.Get())
	{
		if (UExponentialHeightFogComponent* FogComp = Fog->GetComponent())
		{
			FogComp->SetFogInscatteringColor(bNight ? FLinearColor(0.05f, 0.08f, 0.18f) : FLinearColor(0.56f, 0.72f, 0.92f));
			FogComp->SetFogDensity(bNight ? 0.0032f : 0.0022f);
		}
	}
	for (const TWeakObjectPtr<AActor>& Bulb : StreetLampBulbs)
	{
		if (AStaticMeshActor* LampActor = Cast<AStaticMeshActor>(Bulb.Get()))
		{
			STBShapes::Paint(LampActor->GetStaticMeshComponent(), bNight ? FLinearColor(1.0f, 0.85f, 0.30f) : FLinearColor(0.45f, 0.45f, 0.42f));
		}
	}
	Bus->SetNight(bNight);
	if (SkyLightRef.IsValid())
	{
		SkyLightRef->GetLightComponent()->RecaptureSky();
	}
}

void ASTBGameMode::EnterRoom(APlayerController* PC, ASTBBus* Bus, bool bGreet)
{
	StopFilmMedia();
	if (WakeCamera.IsValid())
	{
		WakeCamera->Destroy();
		WakeCamera = nullptr;
	}
	bShop = false;
	bNotebook = false;
	bRegister = false;
	bEmpire = false;
	RenamingCompany = -1;
	bBuildMenu = false;
	bJail = false;
	ActivePlotMenu = -1;
	InsideOwnHouseSlot = -2;
	bStoreBrowse = false;
	bPlayerSeated = false;
	bDrivingPrivateCar = false;
	Bus->SetPrivateCarMode(0);
	Bus->SetActorLocationAndRotation(BusParkingLocation(), FRotator(0.f, BusParkingYaw(), 0.f));
	SetCursor(PC, false);
	Till.bOpen = false;
	bSaleOpen = false;
	Bus->bNoLook = false;
	Phase = 0;
	bNewGameArmed = false;
	bOutside = false;
	ClearInn();
	ClearGarage();
	Store = -1;
	PlannedRoute = -1;
	ChatWith = -1;
	ResetBus(Bus);
	Bus->bParked = true;
	SetNightTime(false, Bus);
	if (Audio)
	{
		Audio->Stop(ASTBAudio::Engine);
		Audio->Stop(ASTBAudio::Radio);
		Audio->Stop(ASTBAudio::Murmur);
		Audio->Stop(ASTBAudio::Chat1);
		Audio->Stop(ASTBAudio::Song);
		Audio->Stop(ASTBAudio::Chat2);
		Audio->Stop(ASTBAudio::Goat);
		Audio->StopVoice();
		if (bGreet && Visit < 0 && MenuPage < 0)
		{
			Audio->Say(Monika, Figures[Monika].Talk[3]);
		}
	}
	Station = 0;
	if (Marker)
	{
		Marker->SetActorLocation(FVector(0.f, 0.f, -500.f));
	}

	bAtPC = false;
	if (HomeWalker.IsValid())
	{
		HomeWalker->Destroy();
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ASTBWalker* Walker = GetWorld()->SpawnActor<ASTBWalker>(ASTBWalker::StaticClass(), RoomAt + FVector(-120.f, 0.f, 90.f), FRotator::ZeroRotator, Params);
	if (!Walker)
	{
		return;
	}
	HomeWalker = Walker;
	PC->Possess(Walker);
	SyncPlayerAppearance();
	auto Rect = [](float X0, float Y0, float X1, float Y1)
	{
		const float Ox = static_cast<float>(RoomAt.X);
		const float Oy = static_cast<float>(RoomAt.Y);
		return FSTBRect{ Ox + X0, Oy + Y0, Ox + X1, Oy + Y1 };
	};
	const TArray<FSTBRect> Floor = { Rect(-280, -295, 275, 295), Rect(-340, 160, -260, 240), Rect(-870, -295, -320, 295) };
	const TArray<FSTBRect> Furniture = {
		Rect(195, -130, 300, 90),
		Rect(-25, 160, 245, 300),
		Rect(-700, -135, -500, 15),
		Rect(-820, -300, -430, -240),
		Rect(-900, -300, -790, -215),
		Rect(-870, 150, -690, 300),
		Rect(-550, -235, -490, -165)
	};
	TArray<FSTBRect> Alles = Furniture;
	Alles.Append(RoomBlocks);
	Walker->SetHome(Floor, Alles);
	// Wer ausgezogen ist (Miet-Haus oder selbst gebautes Eigenheim), wacht morgens direkt im eigenen Haus auf!
	if (!bGreet && (HomeSlot == 100 || (HomeSlot >= 0 && HomeSlot < PlotCount)))
	{
		EnterOwnHouse(HomeSlot, PC, Walker);
	}
}

void ASTBGameMode::StartShift(int32 NewRoute, APlayerController* PC, ASTBBus* Bus)
{
	bDrivingPrivateCar = false;
	ActivePlotMenu = -1;
	Bus->SetPrivateCarMode(0);
	Bus->SetActorLocationAndRotation(BusParkingLocation(), FRotator(0.f, BusParkingYaw(), 0.f));
	Route = FMath::Clamp(NewRoute, 0, RouteCount - 1);
	Progress = 0;
	DayRides = 0;
	ShiftSeconds = 0.f;
	EndArmed = 0.f;
	bNightOverride = false;
	Phase = 1;
	Excused = 0.f;
	OnTime = 0;
	const float EffectiveSpeed = Route == 3 ? PlanSpeed * 1.12f : PlanSpeed;
	Timetable.Reset();
	FVector From = Bus->GetActorLocation();
	float Time = 0.f;
	for (int32 i = 0; i < Routes[Route].Count; ++i)
	{
		const FVector To = Stops[Routes[Route].Stops[i]].Location;
		Time += static_cast<float>(FMath::Abs(To.X - From.X) + FMath::Abs(To.Y - From.Y)) / EffectiveSpeed + PlanStop;
		Timetable.Add(Time);
		From = To;
	}
	NextBreakdown = Bus->GetDrivenDistance() + (Day == 1 ? 20000.f : FMath::FRandRange(30000.f, 160000.f));
	if (Day != 1 && (bModernBus || BusHealth > (Craft(0, 2) ? 30 : 60)))
	{
		NextBreakdown = Bus->GetDrivenDistance() + 1000000000.f;
	}
	else if (BusHealth <= 30)
	{
		NextBreakdown = Bus->GetDrivenDistance() + FMath::FRandRange(10000.f, 30000.f);
	}
	Bus->bParked = false;
	if (Bus->IsDoorOpen())
	{
		Bus->ToggleDoor();
	}
	PC->Possess(Bus);
	Bus->SetDriverView(true);
	if (HomeWalker.IsValid())
	{
		HomeWalker->Destroy();
	}
	HomeWalker = nullptr;
	SetNightTime(Routes[Route].StartHour >= 20, Bus);
	Bus->SetIcyRoad(IsIcyWeather());

	if (Route == 3)
	{
		if (FindFigure(Walter) == INDEX_NONE && AddRider(Walter, -1, Bus))
		{
			Speak(FindFigure(Walter), TEXT("Zeig, was du auf der Bergstrecke draufhast, Bub!"), Bus);
		}
	}
	else if (Route == 4)
	{
		for (int32 i = 0; i < Stops.Num(); ++i)
		{
			AddWaiting(i, 2);
		}
		if (FindFigure(Ferdl) == INDEX_NONE && AddRider(Ferdl, -1, Bus))
		{
			Speak(FindFigure(Ferdl), TEXT("Auf geht's zum Zeltfest! Die Leute warten schon."), Bus);
		}
	}

	Tell(FString::Printf(TEXT("%s gestartet! Halt die Zeiten ein — zwischendurch kommen auch Taxi-Funksprüche."), Routes[Route].Name), FColor::Green);
}

FString ASTBGameMode::ClockText(float Seconds) const
{
	const int32 Minutes = Routes[Route].StartHour * 60 + static_cast<int32>(Seconds * MinutesPerSecond);
	return FString::Printf(TEXT("%02d:%02d"), (Minutes / 60) % 24, Minutes % 60);
}

int32 ASTBGameMode::NextStopIndex() const
{
	return Progress < Routes[Route].Count ? Routes[Route].Stops[Progress] : -1;
}

void ASTBGameMode::CountStop(int32 StopIndex, ASTBBus* Bus)
{
	if (Phase != 1 || Progress >= Routes[Route].Count || Routes[Route].Stops[Progress] != StopIndex || !Timetable.IsValidIndex(Progress))
	{
		return;
	}
	const float Late = ShiftSeconds - Excused - Timetable[Progress];
	++Progress;
	AddXP(Route == 3 ? 15 : 10);
	if (Late <= 0.f)
	{
		++OnTime;
		AddXP(5);
		const int32 Each = (Craft(0, 3) ? 3 : 2) + (Route == 4 ? 1 : 0);
		Money += Riders.Num() * Each;
		AddRuf(1);
		Tell(FString::Printf(TEXT("Pünktlich! Trinkgeld: %d Euro"), Riders.Num() * Each), FColor::Green);
	}
	else if (Late <= 8.f)
	{
		Tell(TEXT("Knapp. Gerade noch ohne Ärger."), FColor::Yellow);
	}
	else
	{
		AddRuf(-2);
		Tell(FString::Printf(TEXT("%d Minuten zu spät!"), FMath::RoundToInt(Late * MinutesPerSecond)), FColor::Red);
		if (Riders.Num() > 0)
		{
			const int32 Grumpy = FMath::RandRange(0, Riders.Num() - 1);
			Speak(Grumpy, Figures[Riders[Grumpy].Figure].Angry[FMath::RandRange(0, 2)], Bus);
		}
		for (int32 i = 0; i < Riders.Num(); ++i)
		{
			Annoy(i, 1, Bus);
		}
	}
}

void ASTBGameMode::UpdateShift(float DeltaSeconds, APlayerController* PC, ASTBBus* Bus)
{
	HudPrompt.Reset();
	bHasGoal = false;
	const FShiftRoute& Today = Routes[Route];
	ShiftSeconds += DeltaSeconds;
	const int32 Minutes = Today.StartHour * 60 + static_cast<int32>(ShiftSeconds * MinutesPerSecond);
	const int32 Hour = (Minutes / 60) % 24;
	if (Bus->IsBroken())
	{
		Excused += DeltaSeconds;
	}

	if (PC->WasInputKeyJustPressed(EKeys::Z))
	{
		bNightOverride = !bNightOverride;
	}
	const bool bWantNight = (Hour >= 20 || Hour < 6) != bNightOverride;
	if (bWantNight != bNight)
	{
		SetNightTime(bWantNight, Bus);
	}

	if (Progress < Today.Count)
	{
		const FSTBStop& Stop = Stops[Today.Stops[Progress]];
		bHasGoal = true;
		ActiveGoal = Stop.Location;
		ActiveGoalName = Stop.Name;
		if (Marker)
		{
			Marker->SetActorLocation(Stop.Location + FVector(0.f, 0.f, 3.f));
		}
	}
	else if (Marker)
	{
		if (TaxiStage == 2 || TaxiStage == 3)
		{
			const int32 TStop = TaxiStage == 2 ? TaxiFromStop : TaxiToStop;
			Marker->SetActorLocation(Stops[TStop].Location + FVector(0.f, 0.f, 3.f));
		}
		else
		{
			Marker->SetActorLocation(FVector(0.f, 0.f, -500.f));
		}
	}

	EndArmed = FMath::Max(0.f, EndArmed - DeltaSeconds);
	if (PC->GetPawn() == Bus && PC->WasInputKeyJustPressed(EKeys::Enter))
	{
		if (Progress >= Today.Count || EndArmed > 0.f)
		{
			EndDay(PC, Bus);
		}
		else
		{
			EndArmed = 4.f;
			Tell(TEXT("Schon Feierabend? Dann gibt es weniger Geld. Drück nochmal ENTER."), FColor::Yellow);
		}
	}
}

void ASTBGameMode::EndDay(APlayerController* PC, ASTBBus* Bus)
{
	const FShiftRoute& Today = Routes[Route];
	const int32 BasePay = Today.Pay * FMath::Min(Progress, Today.Count) / Today.Count;
	const int32 Contract = Branch == 0 && SkillLevel[2] >= 2 ? BasePay * 120 / 100 : BasePay;
	const int32 Tickets = DayTrade(DayRides * 30);
	const int32 WearDiv = (Craft(0, 1) ? 2 : 1) * (bModernBus ? 2 : 1);
	BusHealth = FMath::Max(0, BusHealth - FMath::Max(3, (DayEvent == 4 ? 25 : 15) / WearDiv));
	const int32 Cleaning = 20 * Piles.Num();
	const int32 Cash = Money - Cleaning;
	const int32 Punctual = 200 * OnTime / Today.Count;
	const int32 Income = Contract + Tickets + Cash + Punctual;
	int32 Diesel = Craft(0, 4) ? 75 : 150;
	if (bModernBus)
	{
		Diesel = Diesel * 70 / 100;
	}
	const int32 Fixed = SkillLevel[2] >= 4 ? 190 : 250;
	const int32 Taxes = FMath::Max(0, Income) / (SkillLevel[3] >= 4 ? 20 : 10);
	const int32 Profit = Income - Diesel - Fixed - Taxes + DayBonus();
	Account += Profit;
	AddXP(30);
	if (Route == 3 && Progress >= Today.Count)
	{
		AddRuf(2);
	}
	LastProfit = Profit;
	const FString Dirt = Cleaning > 0 ? FString::Printf(TEXT("\n(Darin Reinigung wegen der Goaß: -%d Euro)"), Cleaning) : FString();

	Report = FString::Printf(TEXT("FEIERABEND, Tag %d (%s)\n\nGemeindeauftrag (%d von %d Halten):  %d Euro\nFahrkarten den Tag über:  %d Euro\nPünktlichkeit (%d von %d):  %d Euro\nKassa, Taxi & Trinkgeld:  %d Euro\nDiesel:  -%d Euro\nAushilfe und Fixkosten:  -%d Euro\nAbgaben (vereinfacht):  -%d Euro\n\nHeute verdient:  %d Euro"),
		Day, Today.Name, FMath::Min(Progress, Today.Count), Today.Count, Contract, Tickets, OnTime, Today.Count, Punctual, Cash, Diesel, Fixed, Taxes, Profit);

	Report += Dirt;
	if (DayBonus() > 0)
	{
		Report += FString::Printf(TEXT("\nDazu durch deine Fähigkeiten:  %d Euro"), DayBonus());
	}
	Report += FString::Printf(TEXT("\nZustand vom Bus: %d %%"), BusHealth);

	FinishDay(PC, Bus);
}

void ASTBGameMode::FinishDay(APlayerController* PC, ASTBBus* Bus)
{
	const int32 PlotRent = DailyPlotIncome();
	if (PlotRent > 0)
	{
		Account += PlotRent;
		LastProfit += PlotRent;
		Report += FString::Printf(TEXT("\nImmobilien-Einnahmen (%d Gebäude):  +%d Euro"), BuiltPlotCount(), PlotRent);
	}
	if (bRentedHouse)
	{
		Account -= 85;
		LastProfit -= 85;
		Report += TEXT("\nMiete für dein Dorf-Haus:  -85 Euro");
	}
	SeasonProfit += FMath::Max(0, LastProfit);
	SaveWorld();

	// Samstag: Kostgeld, Sparbuch-Zinsen und Bankrate
	if (Day % 6 == 0)
	{
		const int32 Week = Day / 6;
		if (SavingsAccount > 0)
		{
			const int32 Interest = FMath::Max(1, SavingsAccount * 3 / 100);
			SavingsAccount += Interest;
			Report += FString::Printf(TEXT("\n\nSPARBUCH-ZINSEN (+3 %%):  +%d Euro (Guthaben jetzt %d Euro)"), Interest, SavingsAccount);
		}
		const int32 Allowance = FMath::Min(50, FMath::Max(0, Account));
		Account -= Allowance;
		int32 Due = FMath::Min(Debt, Arrears + WeekDue(Week));
		if (Week == 24 && Debt > 0)
		{
			const int32 Help = FMath::Min(Debt, FMath::Min(10000, Ruf * 100));
			Debt -= Help;
			Due = Debt;
			Report += FString::Printf(TEXT("\n\nZAHLTAG. Die Stadt legt für dich zusammen: %d Euro."), Help);
		}
		const int32 Paid = FMath::Min(Due, FMath::Max(0, Account));
		Account -= Paid;
		Debt -= Paid;
		Arrears = Due - Paid;
		Report += FString::Printf(TEXT("\n\nSAMSTAG, Woche %d\nKostgeld an die Eltern:  -%d Euro\nAn die Bank:  -%d Euro von %d Euro"), Week, Allowance, Paid, Due);
		if (Arrears > 0)
		{
			Ruf = FMath::Max(0, Ruf - 5);
			Report += FString::Printf(TEXT("\nFrau Pichler: Da fehlen %d Euro. Nächste Woche, ja? (Ruf -5)"), Arrears);
		}
		if (Week == 4 && StoryId == 0)
		{
			if (80000 - Debt >= 5000)
			{
				Ruf = FMath::Min(100, Ruf + 5);
				Report += TEXT("\n\nHERBSTFRIST GESCHAFFT. Frau Pichler nickt beinahe freundlich. (Ruf +5)");
			}
			else
			{
				Ruf = FMath::Max(0, Ruf - 15);
				Debt += 500;
				Report += TEXT("\n\nHERBSTFRIST VERPASST. Der Kuckuck klebt auf Mamas Kredenz. (Ruf -15, 500 Euro Gebühren)");
			}
		}
		if (Debt <= 0 && StoryId == 0)
		{
			Report += TEXT("\n\nDIE SCHULDEN SIND WEG. Der Betrieb gehört dir!");
		}
	}
	Report += FString::Printf(TEXT("\n\nKonto:  %d Euro      Restschuld:  %d Euro      Ruf:  %d"), Account, Debt, Ruf);

	++Day;
	bFit = false;
	if (HaircutBonusDays > 0) { --HaircutBonusDays; }
	NeedEnergy = 100.f;
	NeedHunger = FMath::Max(NeedHunger, 75.f);
	NeedBladder = 15.f;
	bProbealarmDoneToday = false;
	bMassDoneToday = false;
	LastBellSlot = -1;
	PawnRatePct = FMath::RandRange(72, 138);
	ClearFireCall();
	RollDayEvent();
	ParkCarAtHome();
	SaveGame();
	EnterRoom(PC, Bus);
	Phase = 2;
}

void ASTBGameMode::UpdateRoom(float DeltaSeconds, APlayerController* PC, ASTBBus* Bus)
{
	HudPrompt.Reset();
	bHasGoal = false;
	if (Phase == 0 && bDrivingPrivateCar)
	{
		UpdatePrivateCarDrive(DeltaSeconds, PC, Bus);
		return;
	}
	ASTBWalker* Walker = HomeWalker.Get();
	if (!Walker)
	{
		return;
	}
	if (Phase == 3)
	{
		UpdateSetup(PC);
		return;
	}
	if (Phase == 6)
	{
		UpdateFilm(DeltaSeconds, PC);
		return;
	}
	if (Phase == 7)
	{
		UpdateWake(DeltaSeconds, PC);
		return;
	}
	if (Phase == 0 && bJail)
	{
		UpdateJail(PC, Walker, Bus);
		return;
	}
	if (Phase == 0 && Store >= 0)
	{
		UpdateStore(PC, Walker);
		return;
	}
	if (Phase == 0 && bGarage)
	{
		UpdateGarage(DeltaSeconds, PC, Walker, Bus);
		return;
	}
	if (Phase == 0 && bInn)
	{
		UpdateInn(DeltaSeconds, PC, Walker, Bus);
		return;
	}
	if (Phase == 0 && bOutside)
	{
		UpdateTown(PC, Walker, Bus);
		return;
	}
	if (Phase == 0 && InsideOwnHouseSlot >= 0 && !bAtPC)
	{
		UpdateOwnHouse(PC, Walker, Bus);
		return;
	}
	if (Phase == 2)
	{
		SetCursor(PC, true);
		Walker->bNoLook = true;
		float MouseX = 0.f;
		float MouseY = 0.f;
		const ASTBHud* Hud = Cast<ASTBHud>(PC->GetHUD());
		const bool bClicked = Hud && PC->WasInputKeyJustPressed(EKeys::LeftMouseButton) && PC->GetMousePosition(MouseX, MouseY) && Hud->ButtonAt(MouseX, MouseY) == ASTBHud::ContinueButton;
		if (PC->WasInputKeyJustPressed(EKeys::Enter) || bClicked)
		{
			SetCursor(PC, false);
			Walker->bNoLook = false;
			OpenMorning();
		}
		return;
	}
	if (Phase == 4 || Phase == 5)
	{
		UpdateMorning(PC);
		return;
	}

	const FVector Here = Walker->GetActorLocation() - RoomAt;
	const FVector Forward = Walker->GetActorForwardVector();
	const FVector2D Spots[] = { FVector2D(240.f, -20.f), FVector2D(-520.f, -200.f), FVector2D(-690.f, 230.f), FVector2D(110.f, 200.f), FVector2D(-890.f, 0.f) };
	const TCHAR* Prompts[] = { TEXT("E: an den PC (Route, Notizbuch & Dorf-Register)"), TEXT("E: mit Mama reden"), TEXT("E: mit Papa reden"), TEXT("E: ins Bett (nachdenken)"), TEXT("E: Haustür") };
	int32 Target = INDEX_NONE;
	float Best = 190.f;
	for (int32 i = 0; i < 5; ++i)
	{
		const float Dx = static_cast<float>(Spots[i].X - Here.X);
		const float Dy = static_cast<float>(Spots[i].Y - Here.Y);
		const float Distance = FMath::Sqrt(Dx * Dx + Dy * Dy);
		if (Distance < Best && Dx * static_cast<float>(Forward.X) + Dy * static_cast<float>(Forward.Y) > 0.4f * Distance)
		{
			Best = Distance;
			Target = i;
		}
	}
	if (bAtPC && InsideOwnHouseSlot < 0 && Target != 0)
	{
		bAtPC = false;
		bShop = false;
		bNotebook = false;
		bRegister = false;
		bEmpire = false;
		SetCursor(PC, false);
		Walker->bNoLook = false;
	}

	if (bAtPC)
	{
		SetCursor(PC, true);
		Walker->bNoLook = true;
		float MouseX = 0.f;
		float MouseY = 0.f;
		const ASTBHud* Hud = Cast<ASTBHud>(PC->GetHUD());
		const int32 Code = Hud && PC->WasInputKeyJustPressed(EKeys::LeftMouseButton) && PC->GetMousePosition(MouseX, MouseY) ? Hud->ButtonAt(MouseX, MouseY) : 0;

		if (bShop)
		{
			UpdateShop(PC);
			return;
		}
		if (bNotebook)
		{
			if (!bNotebookRewarded)
			{
				const bool bAllKnown = (StoryDone & (1 << 4)) != 0;
				int32 Unlocked = 0;
				for (const FNotebookNote& Note : NotebookNotes)
				{
					if (bAllKnown || (Hearts.IsValidIndex(Note.Figure) && Hearts[Note.Figure] >= 3))
					{
						++Unlocked;
					}
				}
				if (Unlocked >= 5)
				{
					bNotebookRewarded = true;
					AddRuf(5);
					AddXP(100);
					SaveGame();
					Tell(TEXT("Du hast Opas Geheimnis durchschaut! (Ruf +5, +100 XP)"), FColor::Green);
				}
			}
			if (PC->WasInputKeyJustPressed(EKeys::E) || Code == ASTBHud::BackButton)
			{
				bNotebook = false;
			}
			return;
		}
		if (bRegister)
		{
			if (PC->WasInputKeyJustPressed(EKeys::E) || Code == ASTBHud::BackButton)
			{
				bRegister = false;
			}
			return;
		}
		if (bEmpire)
		{
			if (RenamingCompany >= 0)
			{
				UpdateCompanyRename(PC, Code);
				return;
			}
			if (PC->WasInputKeyJustPressed(EKeys::E) || Code == ASTBHud::BackButton)
			{
				bEmpire = false;
				return;
			}
			if (Code >= ASTBHud::EmpireButton + 10 && Code < ASTBHud::EmpireButton + 13)
			{
				StartCompanyRename(Code - (ASTBHud::EmpireButton + 10));
				return;
			}
			if (PC->WasInputKeyJustPressed(EKeys::Eight) || PC->WasInputKeyJustPressed(EKeys::Nine) || PC->WasInputKeyJustPressed(EKeys::Zero))
			{
				StartCompanyRename(PC->WasInputKeyJustPressed(EKeys::Eight) ? 0 : PC->WasInputKeyJustPressed(EKeys::Nine) ? 1 : 2);
				return;
			}
			int32 EmpChoice = PC->WasInputKeyJustPressed(EKeys::One) ? 0 : PC->WasInputKeyJustPressed(EKeys::Two) ? 1 : PC->WasInputKeyJustPressed(EKeys::Three) ? 2 : PC->WasInputKeyJustPressed(EKeys::Four) ? 3 : PC->WasInputKeyJustPressed(EKeys::Five) ? 4 : PC->WasInputKeyJustPressed(EKeys::Six) ? 5 : PC->WasInputKeyJustPressed(EKeys::Seven) ? 6 : -1;
			if (Code >= ASTBHud::EmpireButton && Code < ASTBHud::EmpireButton + 7)
			{
				EmpChoice = Code - ASTBHud::EmpireButton;
			}
			if (EmpChoice >= 0)
			{
				HandleEmpireAction(EmpChoice);
			}
			return;
		}

		if (PC->WasInputKeyJustPressed(EKeys::E) || Code == ASTBHud::PCButton + 8)
		{
			bAtPC = false;
			SetCursor(PC, false);
			Walker->bNoLook = false;
			return;
		}
		if (PC->WasInputKeyJustPressed(EKeys::N) || Code == ASTBHud::PCButton + 7)
		{
			bNotebook = true;
			return;
		}
		if (PC->WasInputKeyJustPressed(EKeys::R) || Code == ASTBHud::PCButton + 9)
		{
			bRegister = true;
			return;
		}
		if (PC->WasInputKeyJustPressed(EKeys::I) || Code == ASTBHud::PCButton + 10)
		{
			bEmpire = true;
			return;
		}
		const bool bOwnsBus = (OwnedBranches & 1) != 0;
		if (bOwnsBus && (PC->WasInputKeyJustPressed(EKeys::Seven) || Code == ASTBHud::PCButton + 6))
		{
			const int32 Cost = GetRepairCost();
			if (Account < Cost)
			{
				Tell(TEXT("Dafür reicht dein Konto nicht."), FColor::Red);
			}
			else if (Cost > 0)
			{
				Account -= Cost;
				BusHealth = 100;
				SaveGame();
				Tell(TEXT("Toni hat den Bus gerichtet."), FColor::Green);
			}
			return;
		}
		if (bOwnsBus && (PC->WasInputKeyJustPressed(EKeys::Six) || Code == ASTBHud::PCButton + 5))
		{
			bShop = true;
			return;
		}
		int32 Choice = PC->WasInputKeyJustPressed(EKeys::One) ? 0 : PC->WasInputKeyJustPressed(EKeys::Two) ? 1 : PC->WasInputKeyJustPressed(EKeys::Three) ? 2 : PC->WasInputKeyJustPressed(EKeys::Four) ? 3 : PC->WasInputKeyJustPressed(EKeys::Five) ? 4 : -1;
		if (Code >= ASTBHud::PCButton && Code < ASTBHud::PCButton + RouteCount)
		{
			Choice = Code - ASTBHud::PCButton;
		}
		if (bOwnsBus && Choice >= 0 && Choice < RouteCount)
		{
			PlannedRoute = Choice;
			bAtPC = false;
			SetCursor(PC, false);
			Walker->bNoLook = false;
			Tell(FString::Printf(TEXT("%s gewählt. Geh durch die Haustür zum Bus."), Routes[Choice].Name), FColor::Green);
		}
		return;
	}

	if (bVisitOpen)
	{
		UpdateVisit(PC);
		return;
	}
	if (Visit >= 0)
	{
		SetPrompt(TEXT("KLOPF KLOPF! Jemand steht vor der Tür. Geh zur Haustür und drück E."));
	}
	if (ChatWith >= 0)
	{
		UpdateChat(PC, Walker->GetActorLocation());
		return;
	}
	if (Target != INDEX_NONE)
	{
		SetPrompt(Prompts[Target]);
	}
	if (Target == INDEX_NONE || !PC->WasInputKeyJustPressed(EKeys::E))
	{
		return;
	}
	if (Target == 0)
	{
		bAtPC = true;
		bShop = false;
		bNotebook = false;
		bRegister = false;
		SetCursor(PC, true);
		Walker->bNoLook = true;
	}
	else if (Target == 1 || Target == 2)
	{
		StartChat(Target == 1 ? Monika : Josef, RoomAt + FVector(Spots[Target].X, Spots[Target].Y, 90.f));
	}
	else if (Target == 3)
	{
		SleepToNextDay(PC, Bus);
	}
	else if (Visit >= 0)
	{
		OpenDoor();
	}
	else
	{
		GoOutside(Walker);
	}
}

// ------------------------------------------------------------------ Privat-Autos (Autohaus Mario) & Selber-Fahren

FString ASTBGameMode::GetCarName(int32 CarKind) const
{
	switch (CarKind)
	{
	case 1:  return TEXT("Dorf-PKW");
	case 2:  return TEXT("Lieferwagen");
	case 3:  return TEXT("Alpen-Traktor");
	case 4:  return TEXT("Schwarze Chef-Limousine");
	default: return TEXT("Keines");
	}
}

void ASTBGameMode::ParkCarAtHome()
{
	if (HomeSlot == 100 && bRentedHouse)
	{
		ParkedCarLoc = FVector(2140.f, -680.f, 0.f);
		ParkedCarYaw = 0.f;
	}
	else if (HomeSlot >= 0 && HomeSlot < PlotCount)
	{
		const FRealEstatePlot& P = RealEstatePlots[HomeSlot];
		const FRotator Rot(0.f, P.Yaw, 0.f);
		ParkedCarLoc = FVector(P.X, P.Y, 0.f) + Rot.RotateVector(FVector(740.f, 260.f, 0.f));
		ParkedCarYaw = P.Yaw + 90.f;
	}
	else
	{
		ParkedCarLoc = FVector(1860.f, 760.f, 0.f);
		ParkedCarYaw = 0.f;
	}
	RefreshParkedPrivateCar();
}

void ASTBGameMode::RefreshParkedPrivateCar()
{
	if (ParkedCarActor.IsValid())
	{
		ParkedCarActor->Destroy();
	}
	ParkedCarActor = nullptr;
	if (ActiveCarKind <= 0 || bDrivingPrivateCar || !GetWorld())
	{
		return;
	}
	ASTBBus* Bus = BusRef.Get();
	UStaticMesh* Mesh = Bus ? Bus->GetPrivateCarMesh(ActiveCarKind) : nullptr;
	if (!Mesh)
	{
		return;
	}
	const FBoxSphereBounds Bounds = Mesh->GetBounds();
	const float SizeX = FMath::Max(1.f, static_cast<float>(Bounds.BoxExtent.X * 2.0));
	const float SizeY = FMath::Max(1.f, static_cast<float>(Bounds.BoxExtent.Y * 2.0));
	const float SizeZ = FMath::Max(1.f, static_cast<float>(Bounds.BoxExtent.Z * 2.0));

	const bool bLongIsY = SizeY > SizeX * 1.05f;
	const float YawOffset = bLongIsY ? 90.f : 180.f;
	const float LongAxis = bLongIsY ? SizeY : SizeX;
	const float ShortAxis = bLongIsY ? SizeX : SizeY;

	float TargetL = 365.f, TargetW = 165.f, TargetH = 152.f;
	if (ActiveCarKind == 2)      { TargetL = 465.f; TargetW = 190.f; TargetH = 215.f; }
	else if (ActiveCarKind == 3) { TargetL = 325.f; TargetW = 180.f; TargetH = 215.f; }
	else if (ActiveCarKind == 4) { TargetL = 425.f; TargetW = 172.f; TargetH = 152.f; }

	const float UniformScale = FMath::Min(TargetL / LongAxis, FMath::Min((TargetW / ShortAxis) * 1.15f, (TargetH / SizeZ) * 1.15f));
	const float MinZ = static_cast<float>(Bounds.Origin.Z - Bounds.BoxExtent.Z);
	const FRotator WorldRot(0.f, ParkedCarYaw + YawOffset, 0.f);
	const FVector SpawnLoc = ParkedCarLoc
		+ WorldRot.RotateVector(FVector(-Bounds.Origin.X, -Bounds.Origin.Y, 0.0) * UniformScale)
		+ FVector(0.f, 0.f, -MinZ * UniformScale);

	AStaticMeshActor* Actor = GetWorld()->SpawnActor<AStaticMeshActor>(SpawnLoc, WorldRot);
	if (!Actor)
	{
		return;
	}
	UStaticMeshComponent* Comp = Actor->GetStaticMeshComponent();
	Comp->SetMobility(EComponentMobility::Movable);
	Comp->SetStaticMesh(Mesh);
	Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Actor->SetActorScale3D(FVector(UniformScale));
	ParkedCarActor = Actor;
}

void ASTBGameMode::CycleOwnedCar()
{
	if (OwnedCars <= 0)
	{
		return;
	}
	for (int32 Step = 1; Step <= 4; ++Step)
	{
		const int32 Candidate = ((ActiveCarKind - 1 + Step) % 4) + 1;
		if ((OwnedCars & (1 << (Candidate - 1))) != 0)
		{
			ActiveCarKind = Candidate;
			RefreshParkedPrivateCar();
			SaveGame();
			Tell(FString::Printf(TEXT("Fahrzeug gewechselt: %s steht bereit!"), *GetCarName(ActiveCarKind)), FColor::Cyan);
			return;
		}
	}
}

void ASTBGameMode::EnterPrivateCar(APlayerController* PC, ASTBWalker* Walker, ASTBBus* Bus)
{
	if (!PC || !Bus || ActiveCarKind <= 0)
	{
		return;
	}
	bDrivingPrivateCar = true;
	ActivePlotMenu = -1;
	SetCursor(PC, false);
	if (ParkedCarActor.IsValid())
	{
		ParkedCarActor->Destroy();
	}
	ParkedCarActor = nullptr;

	Bus->SetPrivateCarMode(ActiveCarKind);
	Bus->SetActorLocationAndRotation(FVector(ParkedCarLoc.X, ParkedCarLoc.Y, ParkedCarLoc.Z + 155.f), FRotator(0.f, ParkedCarYaw, 0.f));
	Bus->bParked = false;
	Bus->SetDriverView(false);
	Bus->SetIcyRoad(IsIcyWeather());
	PC->Possess(Bus);
	if (Walker)
	{
		Walker->Destroy();
	}
	HomeWalker = nullptr;
	if (Audio)
	{
		Audio->Play(ASTBAudio::Door, TEXT("tuer"), 0.55f);
	}
	Tell(FString::Printf(TEXT("Eingestiegen: %s! Gute Fahrt durch Bad Radau (E: wieder aussteigen)."), *GetCarName(ActiveCarKind)), FColor::Green);
}

void ASTBGameMode::ExitPrivateCar(APlayerController* PC, ASTBBus* Bus)
{
	if (!PC || !Bus)
	{
		return;
	}
	const FVector CarPos = Bus->GetActorLocation();
	const float CarYaw = static_cast<float>(Bus->GetActorRotation().Yaw);
	const FVector Side = Bus->GetActorRightVector();

	ParkedCarLoc = FVector(CarPos.X, CarPos.Y, FMath::Max(0.f, static_cast<float>(CarPos.Z) - 155.f));
	ParkedCarYaw = CarYaw;
	bDrivingPrivateCar = false;

	Bus->bParked = true;
	Bus->SetPrivateCarMode(0);
	Bus->SetActorLocationAndRotation(BusParkingLocation(), FRotator(0.f, BusParkingYaw(), 0.f));

	const FVector ExitPos = FVector(CarPos.X + Side.X * 195.f, CarPos.Y + Side.Y * 195.f, ParkedCarLoc.Z + 90.f);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ASTBWalker* Walker = GetWorld()->SpawnActor<ASTBWalker>(ASTBWalker::StaticClass(), ExitPos, FRotator(0.f, CarYaw, 0.f), Params);
	if (Walker)
	{
		HomeWalker = Walker;
		bOutside = true;
		SetTownWalls(Walker);
		Walker->WalkSpeed = bFit || SkillLevel[3] >= 2 ? 620.f : 450.f;
		PC->Possess(Walker);
		SyncPlayerAppearance();
	}
	RefreshParkedPrivateCar();
	if (Audio)
	{
		Audio->Play(ASTBAudio::Door, TEXT("tuer"), 0.55f);
	}
}

void ASTBGameMode::UpdatePrivateCarDrive(float DeltaSeconds, APlayerController* PC, ASTBBus* Bus)
{
	if (!PC || !Bus)
	{
		return;
	}
	const int32 Kmh = FMath::RoundToInt(FMath::Abs(Bus->GetSpeed()) * 0.036f);
	const bool bAtFuelPump = FVector::Dist2D(Bus->GetActorLocation(), FVector(19450.f, 1480.f, 0.f)) < 540.f && FMath::Abs(Bus->GetSpeed()) < 260.f;
	if (bAtFuelPump)
	{
		SetPrompt(FString::Printf(TEXT("TANKSTELLE JESSI (%s)  |  T: Volltanken (20 €)  |  E: Aussteigen  |  C: Kamera"), *GetCarName(ActiveCarKind)));
		if (PC->WasInputKeyJustPressed(EKeys::T))
		{
			if (Account >= 20)
			{
				Account -= 20;
				BusHealth = 100;
				if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("muenze"), 0.6f); }
				SaveGame();
				Tell(FString::Printf(TEXT("%s bei Tankstelle Jessi vollgetankt! (-20 €, Top-Zustand!)"), *GetCarName(ActiveCarKind)), FColor::Green);
			}
			else
			{
				Tell(TEXT("Nicht genug Geld zum Tanken (20 €)!"), FColor::Red);
			}
		}
	}
	else
	{
		SetPrompt(FString::Printf(TEXT("%s (%d km/h)  |  W/S Fahren  |  A/D Lenken  |  Leertaste Bremse  |  C Kamera  |  H Hupe  |  E Aussteigen"),
			*GetCarName(ActiveCarKind), Kmh));
	}

	if (PC->WasInputKeyJustPressed(EKeys::H) && Audio)
	{
		Audio->Play(ASTBAudio::Horn, TEXT("hupe"), 0.55f);
	}
	if (PC->WasInputKeyJustPressed(EKeys::E))
	{
		if (FMath::Abs(Bus->GetSpeed()) < 340.f)
		{
			ExitPrivateCar(PC, Bus);
		}
		else
		{
			Tell(TEXT("Erst kurz abbremsen (Leertaste), dann mit E aussteigen!"), FColor::Yellow);
		}
	}
}

// ------------------------------------------------------------------ 6 Baugründe, Selbstbau-Wohnhaus, Miet-Haus & vollwertig eingerichtetes Eigenheim!

FString ASTBGameMode::GetActiveHomeName() const
{
	if (HomeSlot == 100 && bRentedHouse)
	{
		return TEXT("Miet-Haus Hauptstraße");
	}
	if (HomeSlot >= 0 && HomeSlot < PlotCount)
	{
		return RealEstatePlots[HomeSlot].Name;
	}
	return TEXT("Elternhaus (Daheim)");
}

FVector ASTBGameMode::GetPlotDoorPos(int32 Slot) const
{
	if (Slot == 100)
	{
		return RentHouseDoor;
	}
	if (Slot >= 0 && Slot < PlotCount)
	{
		const FVector S = PlotSignPosition(Slot);
		return FVector(S.X, S.Y, 90.f);
	}
	return HomeDoor;
}

float ASTBGameMode::GetPlotExitYaw(int32 Slot) const
{
	if (Slot == 100) { return 90.f; }
	if (Slot >= 0 && Slot < PlotCount) { return RealEstatePlots[Slot].Yaw; }
	return -125.f;
}

FVector ASTBGameMode::GetActiveHomeDoor() const
{
	return GetPlotDoorPos(HomeSlot);
}

void ASTBGameMode::ToggleRentHouse()
{
	if (bRentedHouse)
	{
		bRentedHouse = false;
		if (HomeSlot == 100) { HomeSlot = -1; }
		ParkCarAtHome();
		SaveGame();
		Tell(TEXT("Miet-Haus gekündigt — keine 85 €/Tag Miete mehr. Du wohnst wieder im Elternhaus."), FColor::Yellow);
	}
	else
	{
		bRentedHouse = true;
		HomeSlot = 100;
		AddRuf(3);
		ParkCarAtHome();
		SaveGame();
		Tell(TEXT("Miet-Haus Hauptstraße gemietet (85 €/Tag)! Sofort voll möbliert — du wachst ab sofort hier auf!"), FColor::Green);
	}
}

int32 ASTBGameMode::DailyPlotIncome() const
{
	int32 Total = 0;
	for (int32 i = 0; i < PlotCount; ++i)
	{
		if (PlotState[i] >= 2 && PlotState[i] <= 4 && HomeSlot != i)
		{
			Total += PlotBuildings[PlotState[i] - 2].DailyRent;
		}
		else if (PlotState[i] == 14)
		{
			Total += 50; // Luxus-Eigenheim Lebensqualitäts-Bonus
		}
	}
	return Total;
}

int32 ASTBGameMode::OwnedPlotCount() const
{
	int32 Count = 0;
	for (int32 i = 0; i < PlotCount; ++i)
	{
		if (PlotState[i] >= 1) { ++Count; }
	}
	return Count;
}

int32 ASTBGameMode::BuiltPlotCount() const
{
	int32 Count = 0;
	for (int32 i = 0; i < PlotCount; ++i)
	{
		if ((PlotState[i] >= 2 && PlotState[i] <= 4) || PlotState[i] >= 12) { ++Count; }
	}
	return Count;
}

void ASTBGameMode::GetMinimapPlots(TArray<FVector2D>& OutPositions, TArray<int32>& OutStates) const
{
	for (int32 i = 0; i < PlotCount; ++i)
	{
		OutPositions.Add(FVector2D(RealEstatePlots[i].X, RealEstatePlots[i].Y));
		OutStates.Add(PlotState[i]);
	}
}

void ASTBGameMode::RefreshAllPlots()
{
	for (int32 i = 0; i < PlotCount; ++i)
	{
		RebuildPlotVisual(i);
	}
	// Kleines Miet-Haus-Schild direkt vor dem Miet-Haus Hauptstraße (gegenüber von Daheim!)
	static TWeakObjectPtr<AActor> RentSignRef;
	if (!RentSignRef.IsValid() && GetWorld())
	{
		UWorld* World = GetWorld();
		const FVector SPos(2680.f, -960.f, 0.f);
		const FRotator SRot(0.f, 90.f, 0.f);
		RentSignRef = STBShapes::BoxRot(World, SPos + FVector(0.f, 0.f, 95.f), FVector(14.f, 14.f, 190.f), SRot, FLinearColor(0.24f, 0.13f, 0.05f), false);
		STBShapes::BoxRot(World, SPos + FVector(0.f, 0.f, 170.f), FVector(16.f, 260.f, 92.f), SRot, FLinearColor(0.10f, 0.42f, 0.62f), false);
		if (ATextRenderActor* Label = World->SpawnActor<ATextRenderActor>(SPos + SRot.RotateVector(FVector(12.f, 0.f, 172.f)), SRot))
		{
			UTextRenderComponent* R = Label->GetTextRender();
			R->SetText(FText::FromString(TEXT("MIET-HAUS\n85 €/Tag (E)")));
			R->SetWorldSize(22.f);
			R->SetHorizontalAlignment(EHTA_Center);
			R->SetVerticalAlignment(EVRTA_TextCenter);
			R->SetTextRenderColor(FColor::White);
		}
	}
}

void ASTBGameMode::RebuildPlotVisual(int32 PlotIndex)
{
	if (PlotIndex < 0 || PlotIndex >= PlotCount || !GetWorld())
	{
		return;
	}
	for (const TWeakObjectPtr<AActor>& Old : PlotVisuals[PlotIndex])
	{
		if (Old.IsValid())
		{
			Old->Destroy();
		}
	}
	PlotVisuals[PlotIndex].Reset();

	UWorld* World = GetWorld();
	const FRealEstatePlot& P = RealEstatePlots[PlotIndex];
	const FVector Center(P.X, P.Y, 0.f);
	const FRotator LotRot(0.f, P.Yaw, 0.f);
	const int32 State = PlotState[PlotIndex];

	auto Track = [&](AActor* A)
	{
		if (A) { PlotVisuals[PlotIndex].Add(A); }
	};

	const FLinearColor WoodPost(0.24f, 0.13f, 0.05f);
	const FLinearColor YardStone(0.55f, 0.52f, 0.46f);
	const FVector SignPos = PlotSignPosition(PlotIndex);

	if (State == 0 || State == 1 || State == 10)
	{
		const FLinearColor PadCol = State == 10 ? FLinearColor(0.45f, 0.46f, 0.48f) : State == 1 ? FLinearColor(0.46f, 0.42f, 0.34f) : FLinearColor(0.22f, 0.34f, 0.14f);
		const FLinearColor TapeCol = State == 0 ? FLinearColor(0.95f, 0.72f, 0.08f) : FLinearColor(0.15f, 0.75f, 0.35f);
		AActor* Pad = STBShapes::BoxRot(World, Center + FVector(0.f, 0.f, State == 10 ? 12.f : -2.f), FVector(920.f, 1080.f, State == 10 ? 28.f : 5.f), LotRot, PadCol, false);
		if (State == 0)
		{
			STBShapes::ApplyMaterial(Pad, TEXT("/Game/Umgebung/M_STBGras.M_STBGras")); // freier Baugrund ist Wiese, kein grüner Klotz
		}
		Track(Pad);
		if (State == 10)
		{
			// Baustelle Stufe 1: Beton-Fundament + frische Holzstapel!
			Track(STBShapes::BoxRot(World, Center + LotRot.RotateVector(FVector(-120.f, -240.f, 52.f)), FVector(280.f, 140.f, 70.f), LotRot, FLinearColor(0.68f, 0.48f, 0.20f), false));
			Track(STBShapes::BoxRot(World, Center + LotRot.RotateVector(FVector(120.f, 220.f, 48.f)), FVector(220.f, 160.f, 62.f), LotRot, FLinearColor(0.74f, 0.24f, 0.14f), false));
		}

		const FVector Corners[4] = {
			FVector(-430.f, -510.f, 50.f), FVector(430.f, -510.f, 50.f),
			FVector( 430.f,  510.f, 50.f), FVector(-430.f,  510.f, 50.f)
		};
		{
			auto OnLot = [&](float X, float Y, float Z) { return Center + LotRot.RotateVector(FVector(X, Y, Z)); };
			FSTBShape Wood, Tape, Board, Frame;
			for (int32 c = 0; c < 4; ++c)
			{
				const FVector Foot = OnLot(static_cast<float>(Corners[c].X), static_cast<float>(Corners[c].Y), 0.f);
				Wood.Lathe(Foot, { {9, 0}, {8.5f, 98}, {6, 104}, {0, 107} }, 10);
				const FVector& N = Corners[(c + 1) % 4];
				if (c == 1) { continue; } // Zufahrt bleibt offen
				const FVector From = Foot + FVector(0.f, 0.f, 82.f);
				const FVector To = OnLot(static_cast<float>(N.X), static_cast<float>(N.Y), 82.f);
				Tape.Tube({ From, FMath::Lerp(From, To, 0.25f) - FVector(0, 0, 9), (From + To) * 0.5f - FVector(0, 0, 13), FMath::Lerp(From, To, 0.75f) - FVector(0, 0, 9), To }, 2.6f, 6);
			}
			const FVector Sign = SignPos;
			for (const float Y : { -128.f, 128.f })
			{
				Wood.Lathe(Sign + LotRot.RotateVector(FVector(0.f, Y, 0.f)), { {10, 0}, {9, 236}, {12, 242}, {0, 256} }, 10);
			}
			for (int32 i = 0; i < 4; ++i) // Tafel aus vier Brettern
			{
				Board.RoundBox(Sign + FVector(0.f, 0.f, 119.f + i * 33.f), FVector(12.f, 250.f, 32.f), 4.f, LotRot);
			}
			Frame.RoundBox(Sign + FVector(0.f, 0.f, 100.f), FVector(20.f, 272.f, 10.f), 4.f, LotRot);
			Frame.RoundBox(Sign + FVector(0.f, 0.f, 237.f), FVector(20.f, 272.f, 10.f), 4.f, LotRot);
			Track(Wood.Spawn(World, FVector::ZeroVector, FarbMat(TEXT("Maserung"), FLinearColor(0.16f, 0.08f, 0.028f), 0.8f, 0.f)));
			Track(Frame.Spawn(World, FVector::ZeroVector, FarbMat(TEXT("Maserung"), FLinearColor(0.12f, 0.055f, 0.018f), 0.7f, 0.f)));
			Track(Board.Spawn(World, FVector::ZeroVector, FarbMat(TEXT("Maserung"), State == 0 ? FLinearColor(0.62f, 0.4f, 0.14f) : FLinearColor(0.07f, 0.2f, 0.09f), 0.65f, 0.f)));
			Track(Tape.Spawn(World, FVector::ZeroVector, FarbMat(TEXT("Putz"), TapeCol, 0.5f, 0.f)));
		}
		if (ATextRenderActor* Label = World->SpawnActor<ATextRenderActor>(SignPos + LotRot.RotateVector(FVector(14.f, 0.f, 174.f)), LotRot))
		{
			UTextRenderComponent* R = Label->GetTextRender();
			R->SetText(FText::FromString(State == 0
				? FString::Printf(TEXT("BAUGRUND\nZU VERKAUFEN\n%d Euro (E)"), P.LandPrice)
				: State == 10
					? TEXT("BAUSTELLE STUFE 1\nFUNDAMENT FERTIG\nE: WEITERBAUEN!")
					: TEXT("DEIN BAUGRUND\nE: HAUS BAUEN!")));
			R->SetWorldSize(24.f);
			R->SetHorizontalAlignment(EHTA_Center);
			R->SetVerticalAlignment(EVRTA_TextCenter);
			R->SetTextRenderColor(State == 0 ? FColor(18, 16, 12) : FColor::White);
			Track(Label);
		}
	}
	else
	{
		// Bebaut (entweder Vermiet-Haus 2..4 ODER Selbstbau-Wohnhaus 11..14!)
		const bool bSelfBuilt = State >= 11;
		const TCHAR* MeshKey = bSelfBuilt ? (State >= 14 ? TEXT("Berggasthof") : TEXT("Wohnhaus_B")) : PlotBuildings[FMath::Clamp(State - 2, 0, 2)].MeshKey;
		const float BDepth = bSelfBuilt ? 840.f : PlotBuildings[FMath::Clamp(State - 2, 0, 2)].Depth;
		const float BWidth = bSelfBuilt ? 1100.f : PlotBuildings[FMath::Clamp(State - 2, 0, 2)].Width;
		const float BHeight = bSelfBuilt ? 610.f : PlotBuildings[FMath::Clamp(State - 2, 0, 2)].Height;
		Track(STBShapes::BoxRot(World, Center + LotRot.RotateVector(FVector(140.f, 0.f, -2.f)), FVector(1140.f, 1260.f, 5.f), LotRot, YardStone, false));
		AActor* BuiltActor = nullptr;
		if (SpawnTownMesh(MeshKey, Center, P.Yaw, BDepth, BWidth, BHeight, PlotIndex, true, &BuiltActor))
		{
			Track(BuiltActor);
		}
		else
		{
			Track(STBShapes::BoxRot(World, Center + FVector(0.f, 0.f, 240.f), FVector(BDepth, BWidth, 480.f), LotRot, FLinearColor(0.92f, 0.88f, 0.78f), true));
		}
		// Luxus-Gartenzaun & Blumenbeete bei Stufe 5!
		if (State == 14)
		{
			for (const float BY : { -420.f, 420.f })
			{
				Track(STBShapes::BoxRot(World, Center + LotRot.RotateVector(FVector(510.f, BY, 24.f)), FVector(90.f, 220.f, 46.f), LotRot, FLinearColor(0.14f, 0.48f, 0.14f), false));
				Track(STBShapes::BoxRot(World, Center + LotRot.RotateVector(FVector(510.f, BY, 52.f)), FVector(75.f, 195.f, 18.f), LotRot, FLinearColor(0.92f, 0.22f, 0.28f), false));
			}
		}

		const FVector PlaquePos = SignPos + LotRot.RotateVector(FVector(45.f, 340.f, 0.f));
		Track(STBShapes::BoxRot(World, PlaquePos + FVector(0.f, 0.f, 95.f), FVector(14.f, 14.f, 190.f), LotRot, WoodPost, false));
		Track(STBShapes::BoxRot(World, PlaquePos + FVector(0.f, 0.f, 168.f), FVector(16.f, 260.f, 82.f), LotRot, HomeSlot == PlotIndex ? FLinearColor(0.68f, 0.42f, 0.06f) : FLinearColor(0.08f, 0.34f, 0.16f), false));
		if (ATextRenderActor* Label = World->SpawnActor<ATextRenderActor>(PlaquePos + LotRot.RotateVector(FVector(12.f, 0.f, 170.f)), LotRot))
		{
			UTextRenderComponent* R = Label->GetTextRender();
			FString SignStr;
			if (HomeSlot == PlotIndex)
			{
				SignStr = TEXT("DEIN ZUHAUSE\nE: Hineingehen");
			}
			else if (bSelfBuilt)
			{
				SignStr = FString::Printf(TEXT("EIGENHEIM (%d/5)\nE: Bauen / Rein"), State - 9);
			}
			else
			{
				const FPlotBuildingType& B = PlotBuildings[FMath::Clamp(State - 2, 0, 2)];
				SignStr = FString::Printf(TEXT("%s\n+%d €/Tag (E)"), B.SignText, B.DailyRent);
			}
			R->SetText(FText::FromString(SignStr));
			R->SetWorldSize(20.f);
			R->SetHorizontalAlignment(EHTA_Center);
			R->SetVerticalAlignment(EVRTA_TextCenter);
			R->SetTextRenderColor(FColor::White);
			Track(Label);
		}
	}
}

void ASTBGameMode::RebuildOwnHouseInterior(int32 StageLevel, const FString& Title)
{
	for (const TWeakObjectPtr<AActor>& Old : OwnHouseVisuals)
	{
		if (Old.IsValid()) { Old->Destroy(); }
	}
	OwnHouseVisuals.Reset();
	UWorld* World = GetWorld();
	if (!World) { return; }

	FSTBRaum Raum(OwnHouseAt);
	auto Box = [&](float X, float Y, float Z, const FVector& Size, const FLinearColor& Color)
	{
		Raum.Box(X, Y, Z, Size, Color);
	};
	const FLinearColor OakFloor(0.46f, 0.31f, 0.16f);
	const FLinearColor TileFloor(0.76f, 0.80f, 0.82f);
	const FLinearColor CreamWall(0.88f, 0.84f, 0.76f);
	const FLinearColor DarkWood(0.24f, 0.12f, 0.05f);
	const FLinearColor LightWood(0.60f, 0.42f, 0.22f);
	const FLinearColor SofaCol(0.12f, 0.30f, 0.22f);
	const FLinearColor White(0.92f, 0.92f, 0.90f);
	const FLinearColor Glass(0.48f, 0.76f, 0.94f);
	const FLinearColor Black(0.03f, 0.03f, 0.04f);

	// Großzügiges Alpen-Wohnhaus (1400 x 960 cm) im Stil der Wirtsstube: Dielen, Vertäfelung, Balken, Fenster mit Vorhängen
	Raum.Shell(-695.f, 695.f, 475.f, 340.f, FLinearColor(0.20f, 0.085f, 0.028f), CreamWall * 0.8f, true);	// 2 warme helle Deckenlampen
	for (const float LX : { -240.f, 260.f })
	{
		if (APointLight* Lamp = World->SpawnActor<APointLight>(OwnHouseAt + FVector(LX, 0.f, 300.f), FRotator::ZeroRotator))
		{
			Lamp->PointLightComponent->SetMobility(EComponentMobility::Movable);
			Lamp->PointLightComponent->SetIntensity(7200.f);
			Lamp->PointLightComponent->SetAttenuationRadius(1500.f);
			Lamp->PointLightComponent->SetLightColor(FLinearColor(1.f, 0.94f, 0.80f));
			Lamp->PointLightComponent->SetCastShadows(false);
			OwnHouseVisuals.Add(Lamp);
		}
		Box(LX, 0, 330, FVector(75, 75, 12), FLinearColor(1.f, 0.95f, 0.75f));
	}

	// STUFE >= 3 (Wohnzimmer & Einbauküche — bei Miet-Haus & fertigen Häusern immer Stufe 5!)
	if (StageLevel >= 3)
	{
		// WOHNZIMMER: Eckcouch, Couchtisch, Teppich, TV und Bücherregal
		Raum.Rug(-260.f, -250.f, 400.f, 300.f, FLinearColor(0.28f, 0.02f, 0.015f));
		Raum.In(TEXT("Stoff"), SofaCol, 0.95f).RoundBox(FVector(-320, -372, 34), FVector(300, 95, 48), 16.f);
		Raum.In(TEXT("Stoff"), SofaCol, 0.95f).RoundBox(FVector(-320, -420, 82), FVector(300, 30, 66), 14.f);
		Raum.In(TEXT("Stoff"), SofaCol, 0.95f).RoundBox(FVector(-445, -280, 34), FVector(95, 200, 48), 16.f);
		for (const float X : { -370.f, -250.f }) { Raum.In(TEXT("Stoff"), FLinearColor(0.75f, 0.52f, 0.05f), 0.95f).Blob(FVector(X, -392, 76), FVector(26, 13, 24)); }
		Raum.Table(-240.f, -240.f, 58.f, 50.f);
		Box(-110, -440, 36, FVector(210, 52, 64), DarkWood);
		Box(-110, -458, 122, FVector(165, 10, 96), Black);
		Raum.In(TEXT("Putz"), FLinearColor(0.05f, 0.20f, 0.40f), 0.1f, 0.6f).RoundBox(FVector(-110, -451, 122), FVector(150, 4, 82), 1.f);
		Raum.Shelf(FVector(-620.f, -440.f, 0.f), 90.f, 120.f, 200.f, FSTBRaum::Buecher, 51);

		// KÜCHE & ESSPLATZ
		Box(-260, 425, 44, FVector(460, 88, 84), DarkWood);
		for (int32 i = 0; i < 6; ++i)
		{
			Box(-449.f + i * 75.f, 379.f, 44, FVector(64, 5, 66), LightWood * 0.6f);
			Raum.In(TEXT("Putz"), FLinearColor(0.45f, 0.27f, 0.06f), 0.25f).Blob(FVector(-428.f + i * 75.f, 374.f, 54.f), FVector(4, 4, 4));
		}
		Box(-260, 422, 91, FVector(472, 100, 9), LightWood * 0.8f);
		Box(-330, 425, 98, FVector(85, 68, 5), Black);
		Raum.In(TEXT("Putz"), FLinearColor(0.20f, 0.22f, 0.25f), 0.2f).Lathe(FVector(-330, 425, 101), { {0, 0}, {24, 0}, {26, 26}, {28, 28}, {4, 34}, {0, 38} }, 16);
		Raum.In(TEXT("Putz"), FLinearColor(0.55f, 0.04f, 0.03f), 0.2f).RoundBox(FVector(-170, 425, 116), FVector(40, 40, 40), 9.f);
		Raum.In(TEXT("Putz"), White, 0.2f).RoundBox(FVector(-545, 422, 105), FVector(92, 90, 204), 10.f);
		Raum.Shelf(FVector(40.f, 445.f, 0.f), -90.f, 100.f, 190.f, FSTBRaum::Glaeser, 52);
		Box(-220, 215, 76, FVector(195, 120, 9), LightWood);
		for (const float X : { -302.f, -138.f }) { for (const float Y : { 170.f, 260.f }) { Box(X, Y, 37, FVector(11, 11, 70), DarkWood); } }
		for (const float SX : { -270.f, -170.f })
		{
			Raum.Chair(SX, 122.f, 90.f, FLinearColor(0.30f, 0.02f, 0.015f));
			Raum.Chair(SX, 308.f, -90.f, FLinearColor(0.30f, 0.02f, 0.015f));
			Raum.In(TEXT("Putz"), FLinearColor(0.72f, 0.68f, 0.56f), 0.15f).Lathe(FVector(SX, 190.f, 80.f), { {0, 0}, {12, 0}, {19, 4}, {0, 3} }, 16);
		}
		Raum.Picture(FVector(-686.f, -250.f, 190.f), 0.f, 130.f, 90.f, FLinearColor(0.30f, 0.52f, 0.72f));
		Raum.Clock(FVector(-686.f, 200.f, 230.f), 0.f);
	}
	// STUFE >= 4 (Schlafzimmer, Badezimmer & eigenes Büro mit Firmen-PC!)
	if (StageLevel >= 4)
	{
		// Raumtrenner-Wand zwischen Wohnbereich und Schlaf-/Bürobereich
		Box(105, -270, 170, FVector(16, 410, 340), CreamWall * 0.8f);
		Box(105,  295, 170, FVector(16, 360, 340), CreamWall * 0.8f);

		// SCHLAFZIMMER: Doppelbett mit Kopfteil, Kleiderschrank
		Box(440, 250, 30, FVector(240, 210, 36), DarkWood);
		Box(566, 250, 72, FVector(12, 220, 110), DarkWood);
		Raum.In(TEXT("Stoff"), FLinearColor(0.72f, 0.70f, 0.64f), 0.95f).RoundBox(FVector(440, 250, 58), FVector(226, 198, 22), 9.f);
		Raum.In(TEXT("Stoff"), FLinearColor(0.03f, 0.12f, 0.30f), 0.95f).RoundBox(FVector(395, 250, 70), FVector(140, 204, 14), 6.f);
		for (const float Y : { 198.f, 302.f }) { Raum.In(TEXT("Stoff"), FLinearColor(0.80f, 0.78f, 0.74f), 0.95f).Blob(FVector(522, Y, 78), FVector(26, 42, 12)); }
		Box(660, 250, 115, FVector(62, 240, 225), LightWood * 0.7f);
		for (const float Y : { 188.f, 312.f }) { Box(626, Y, 115, FVector(6, 112, 205), LightWood * 0.9f); }

		// BADEZIMMER: Fliesen, Glasdusche, WC, Waschbecken mit Spiegel
		for (int32 i = 0; i < 6; ++i)
		{
			for (int32 k = 0; k < 3; ++k)
			{
				Raum.In(TEXT("Stein"), (i + k) % 2 ? TileFloor * 0.6f : TileFloor * 0.8f, 0.3f).RoundBox(FVector(193.f + i * 87.f, -432.f + k * 77.f, 5.f), FVector(84, 74, 4), 1.f);
			}
		}
		for (const float Z : { 20.f, 220.f }) { Raum.In(TEXT("Putz"), FLinearColor(0.25f, 0.27f, 0.30f), 0.2f).Tube({ { 528.f, -462.f, Z }, { 528.f, -322.f, Z }, { 668.f, -322.f, Z } }, 4.f); }
		for (const FVector2D P : { FVector2D(528, -322), FVector2D(528, -462), FVector2D(668, -322) }) { Raum.In(TEXT("Putz"), FLinearColor(0.25f, 0.27f, 0.30f), 0.2f).Tube({ { static_cast<float>(P.X), static_cast<float>(P.Y), 8.f }, { static_cast<float>(P.X), static_cast<float>(P.Y), 220.f } }, 4.f); }
		Raum.In(TEXT("Putz"), White, 0.12f).Lathe(FVector(460, -420, 6), { {0, 0}, {20, 0}, {18, 26}, {32, 40}, {32, 46}, {0, 44} }, 18);
		Raum.In(TEXT("Putz"), White, 0.12f).RoundBox(FVector(460, -456, 68), FVector(60, 24, 48), 8.f);
		Box(350, -436, 38, FVector(90, 56, 68), DarkWood);
		Raum.In(TEXT("Putz"), White, 0.12f).RoundBox(FVector(350, -434, 80), FVector(96, 60, 16), 7.f);
		Raum.In(TEXT("Maserung"), DarkWood).Blob(FVector(350, -466, 155), FVector(44, 4, 52));
		Raum.In(TEXT("Putz"), FLinearColor(0.35f, 0.52f, 0.62f), 0.04f).Blob(FVector(350, -463, 155), FVector(38, 4, 46));

		// HOME-OFFICE: Schreibtisch, Firmen-PC, Stuhl
		Box(460, -80, 76, FVector(95, 210, 8), DarkWood);
		for (const float Y : { -175.f, 15.f }) { Box(460, Y, 37, FVector(80, 10, 70), DarkWood); }
		Box(495, -80, 115, FVector(10, 92, 58), Black);
		Raum.In(TEXT("Putz"), FLinearColor(0.08f, 0.42f, 0.85f), 0.1f, 0.8f).RoundBox(FVector(488, -80, 115), FVector(3, 84, 50), 1.f);
		Box(495, -80, 84, FVector(14, 20, 10), Black);
		Box(445, -80, 82, FVector(22, 62, 4), Black);
		Raum.Chair(380.f, -80.f, 0.f, FLinearColor(0.28f, 0.04f, 0.04f));
		Raum.Shelf(FVector(680.f, -210.f, 0.f), 180.f, 110.f, 220.f, FSTBRaum::Buecher, 53);
	}
	// STUFE >= 5 (Kachelofen mit Feuer & Zimmerpflanzen)
	if (StageLevel >= 5)
	{
		for (int32 r = 0; r < 5; ++r)
		{
			for (int32 k = 0; k < 3; ++k)
			{
				Raum.In(TEXT("Putz"), FLinearColor(0.03f, 0.20f, 0.09f) * (0.85f + (r + k) % 2 * 0.3f), 0.15f).RoundBox(FVector(35, -436.f + k * 42.f, 20.f + r * 38.f), FVector(112, 40, 36), 8.f);
			}
		}
		Raum.In(TEXT("Putz"), Black, 0.9f).RoundBox(FVector(-22, -394, 58), FVector(6, 62, 56), 3.f);
		Raum.In(TEXT("Putz"), FLinearColor(1.f, 0.36f, 0.04f), 0.5f, 5.f).Blob(FVector(-27, -394, 48), FVector(4, 22, 16));
		Raum.Plant(-640.f, -300.f);
		Raum.Plant(640.f, -185.f);
		Raum.Plant(-640.f, 420.f);
	}
	Raum.Spawn(this, &OwnHouseVisuals);
	OwnHouseBlocks = Raum.Blockers();
	if (ATextRenderActor* Label = World->SpawnActor<ATextRenderActor>(OwnHouseAt + FVector(680.f, 0.f, 265.f), FRotator(0.f, 180.f, 0.f)))
	{
		UTextRenderComponent* R = Label->GetTextRender();
		R->SetText(FText::FromString(Title));
		R->SetWorldSize(28.f);
		R->SetHorizontalAlignment(EHTA_Center);
		R->SetTextRenderColor(FColor(245, 215, 110));
		OwnHouseVisuals.Add(Label);
	}
}

void ASTBGameMode::EnterOwnHouse(int32 Slot, APlayerController* PC, ASTBWalker* Walker)
{
	if (!PC || !Walker) { return; }
	int32 StageLevel = 5;
	FString Title = TEXT("DEIN MIET-HAUS BAD RADAU");
	if (Slot >= 0 && Slot < PlotCount)
	{
		const int32 St = PlotState[Slot];
		StageLevel = (St >= 10) ? (St - 9) : 5;
		Title = FString::Printf(TEXT("%s  (Stufe %d/5)"), RealEstatePlots[Slot].Name, StageLevel);
	}
	RebuildOwnHouseInterior(StageLevel, Title);
	InsideOwnHouseSlot = Slot;
	ActivePlotMenu = -1;
	bOutside = false;
	bAtPC = false;
	SetCursor(PC, false);
	Walker->bNoLook = false;

	const float Ox = static_cast<float>(OwnHouseAt.X);
	const float Oy = static_cast<float>(OwnHouseAt.Y);
	const TArray<FSTBRect> Floor = { FSTBRect{ Ox - 670.f, Oy - 455.f, Ox + 665.f, Oy + 455.f } };
	Walker->SetHome(Floor, OwnHouseBlocks);
	Walker->WalkSpeed = bFit || SkillLevel[3] >= 2 ? 480.f : 390.f;
	Walker->SetActorLocationAndRotation(OwnHouseAt + FVector(-560.f, 0.f, 90.f), FRotator::ZeroRotator);
}

void ASTBGameMode::LeaveOwnHouse(APlayerController* PC, ASTBWalker* Walker)
{
	const int32 FromSlot = InsideOwnHouseSlot;
	InsideOwnHouseSlot = -2;
	bAtPC = false;
	SetCursor(PC, false);
	Walker->bNoLook = false;
	GoOutside(Walker);
	Walker->SetActorLocationAndRotation(GetPlotDoorPos(FromSlot), FRotator(0.f, GetPlotExitYaw(FromSlot), 0.f));
}

void ASTBGameMode::UpdateOwnHouse(APlayerController* PC, ASTBWalker* Walker, ASTBBus* Bus)
{
	const FVector Here = Walker->GetActorLocation() - OwnHouseAt;
	const bool bHasPCAndBed = (InsideOwnHouseSlot == 100) || (InsideOwnHouseSlot >= 0 && InsideOwnHouseSlot < PlotCount && (PlotState[InsideOwnHouseSlot] <= 4 || PlotState[InsideOwnHouseSlot] >= 13));

	FString Prompt = TEXT("Dein eigenes Haus  |  WASD (Shift Sprint, V Third-Person)  |  H: Nach draußen");
	int32 Action = 0; // 1 = Tür, 2 = PC, 3 = Küche/Kühlschrank, 4 = Bett, 5 = Bad-WC
	if (FVector::Dist2D(Here, FVector(-640.f, 0.f, 0.f)) < 210.f)
	{
		Prompt = TEXT("E: Haustür öffnen (hinaus nach Bad Radau)");
		Action = 1;
	}
	else if (bHasPCAndBed && FVector::Dist2D(Here, FVector(430.f, -80.f, 0.f)) < 210.f)
	{
		Prompt = TEXT("E: An deinen eigenen Firmen-PC (Routen, Notizbuch, Dorf-Register & Imperium)");
		Action = 2;
	}
	else if (FVector::Dist2D(Here, FVector(-260.f, 380.f, 0.f)) < 260.f)
	{
		Prompt = FString::Printf(TEXT("Küche:  E: Aus Kühlschrank essen (Vorrat: %d)  |  G: Frischen Kaffee kochen"), FridgeMeals);
		Action = 3;
	}
	else if (bHasPCAndBed && FVector::Dist2D(Here, FVector(440.f, 250.f, 0.f)) < 230.f)
	{
		Prompt = TEXT("E: Im eigenen Bett schlafen (neuer Tag, Energie 100 %!)  |  G: Nachdenken");
		Action = 4;
	}
	else if (bHasPCAndBed && FVector::Dist2D(Here, FVector(460.f, -380.f, 0.f)) < 220.f)
	{
		Prompt = TEXT("Eigenes Bad-WC:  E: Pinkeln  |  G: Kacken (+ Radauer Dorfbote lesen!)");
		Action = 5;
	}
	SetPrompt(Prompt);

	if (PC->WasInputKeyJustPressed(EKeys::H) || (Action == 1 && PC->WasInputKeyJustPressed(EKeys::E)))
	{
		LeaveOwnHouse(PC, Walker);
		return;
	}
	if (Action == 3 && PC->WasInputKeyJustPressed(EKeys::G))
	{
		bFit = true;
		NeedEnergy = FMath::Min(100.f, NeedEnergy + 30.f);
		NeedBladder = FMath::Min(100.f, NeedBladder + 12.f);
		Walker->WalkSpeed = 520.f;
		Walker->bFastRecovery = true;
		Tell(TEXT("Frischer Kaffee aus deiner eigenen Küche! +30 Energie & schneller zu Fuß."), FColor::Green);
		return;
	}
	if (Action == 4 && PC->WasInputKeyJustPressed(EKeys::G))
	{
		Tell(Story(StoryId, Day), FColor::Cyan);
		return;
	}
	if (Action == 5 && PC->WasInputKeyJustPressed(EKeys::G))
	{
		UseToilet(true, Walker);
		return;
	}
	if (!PC->WasInputKeyJustPressed(EKeys::E))
	{
		return;
	}
	if (Action == 2)
	{
		bAtPC = true;
		bShop = false;
		bNotebook = false;
		bRegister = false;
		bEmpire = false;
		SetCursor(PC, true);
		Walker->bNoLook = true;
	}
	else if (Action == 3)
	{
		if (FridgeMeals > 0)
		{
			--FridgeMeals;
			NeedHunger = 100.f;
			NeedEnergy = FMath::Min(100.f, NeedEnergy + 15.f);
			SaveGame();
			Tell(FString::Printf(TEXT("Lecker aus dem eigenen Kühlschrank gegessen! Hunger 100 %% voll (noch %d Mahlzeiten übrig)."), FridgeMeals), FColor::Green);
		}
		else
		{
			Tell(TEXT("Dein Kühlschrank ist leer! Hol dir bei Greißlerei Alex einen neuen Wocheneinkauf (35 €)."), FColor::Yellow);
		}
	}
	else if (Action == 4)
	{
		SleepToNextDay(PC, Bus);
	}
	else if (Action == 5)
	{
		UseToilet(false, Walker);
	}
}

void ASTBGameMode::GetPlotHudInfo(FString& OutTitle, FString& OutStatus, FString& OutExtra, TArray<FString>& OutOptions, TArray<bool>& OutOwned) const
{
	if (ActivePlotMenu == 100)
	{
		OutTitle = TEXT("Miet-Haus Hauptstraße (voll möbliert zum Selber-Wohnen!)");
		OutStatus = TEXT("Gemütliches Alpenhaus direkt gegenüber von Mama & Papa — mit Küche, Wohnzimmer, Bad, Bett & eigenem Firmen-PC.");
		OutExtra = FString::Printf(TEXT("Konto: %d €   |   Aktuelles Zuhause: %s"), Account, *GetActiveHomeName());
		if (!bRentedHouse)
		{
			OutOptions.Add(TEXT("1   Haus jetzt mieten (85 €/Tag) & sofort einziehen!"));
			OutOwned.Add(false);
		}
		else
		{
			OutOptions.Add(TEXT("1   Hineingehen (dein voll eingerichtetes Miet-Haus betreten)"));
			OutOwned.Add(false);
			OutOptions.Add(HomeSlot == 100 ? TEXT("2   Hier wohnst du bereits (Morgens hier aufwachen)") : TEXT("2   Als mein Zuhause festlegen (morgens hier aufwachen)"));
			OutOwned.Add(HomeSlot == 100);
			OutOptions.Add(TEXT("3   Mietvertrag kündigen (zurück ins Elternhaus)"));
			OutOwned.Add(false);
		}
		return;
	}
	if (ActivePlotMenu < 0 || ActivePlotMenu >= PlotCount)
	{
		return;
	}
	const FRealEstatePlot& P = RealEstatePlots[ActivePlotMenu];
	const int32 State = PlotState[ActivePlotMenu];
	OutTitle = FString::Printf(TEXT("%s  (%d/%d Baugründe dir)"), P.Name, OwnedPlotCount(), PlotCount);
	OutStatus = P.Desc;
	OutExtra = FString::Printf(TEXT("Konto: %d €   |   Zuhause: %s   |   Immobilien-Miete: +%d €/Tag"), Account, *GetActiveHomeName(), DailyPlotIncome());

	if (State == 0)
	{
		OutOptions.Add(FString::Printf(TEXT("1   Baugrund kaufen:  %d Euro  (Grundstück sichern, Ruf +2)"), P.LandPrice));
		OutOwned.Add(false);
	}
	else if (State == 1)
	{
		OutOptions.Add(FString::Printf(TEXT("1   Eigenes Wohnhaus SELBER BAUEN starten (%s: %d €)"), SelfBuildStages[0].Name, SelfBuildStages[0].Price));
		OutOwned.Add(false);
		for (int32 b = 0; b < 3; ++b)
		{
			const FPlotBuildingType& B = PlotBuildings[b];
			OutOptions.Add(FString::Printf(TEXT("%d   Schlüsselfertig: %s (%d €, +%d €/Tag Miete, betretbar!)"), b + 2, B.Name, B.BuildPrice, B.DailyRent));
			OutOwned.Add(false);
		}
	}
	else if (State >= 10 && State <= 14)
	{
		const int32 NextStage = State - 9; // 1..4 (nächste Stufe im Array 0..4), 5 = fertig!
		if (NextStage < 5)
		{
			const FSelfBuildStage& S = SelfBuildStages[NextStage];
			OutOptions.Add(FString::Printf(TEXT("1   Weiterbauen — %s: %d Euro (%s)"), S.Name, S.Price, S.Note));
			OutOwned.Add(false);
		}
		else
		{
			OutOptions.Add(TEXT("1   TRAUMHAUS KOMPLETT (5/5) — +50 €/Tag Lebensqualitäts-Bonus!"));
			OutOwned.Add(true);
		}
		if (State >= 12)
		{
			OutOptions.Add(TEXT("2   Hineingehen (dein selbst gebautes Haus betreten!)"));
			OutOwned.Add(false);
			OutOptions.Add(HomeSlot == ActivePlotMenu
				? TEXT("3   HIER WOHNST DU BEREITS (morgens hier aufwachen & Auto vor der Tür)")
				: TEXT("3   Hier einziehen (als dein Zuhause festlegen!)"));
			OutOwned.Add(HomeSlot == ActivePlotMenu);
		}
	}
	else
	{
		const FPlotBuildingType& B = PlotBuildings[FMath::Clamp(State - 2, 0, 2)];
		OutOptions.Add(FString::Printf(TEXT("1   Hineingehen (dein voll eingerichtetes %s betreten!)"), B.Name));
		OutOwned.Add(false);
		OutOptions.Add(HomeSlot == ActivePlotMenu
			? TEXT("2   HIER WOHNST DU SELBST (mietfrei — Klick zum Vermieten & Zurückziehen)")
			: FString::Printf(TEXT("2   Selbst hier einziehen (statt +%d €/Tag Vermietung)"), B.DailyRent));
		OutOwned.Add(HomeSlot == ActivePlotMenu);
	}
}

void ASTBGameMode::HandlePlotAction(int32 ActionIndex, ASTBWalker* Walker)
{
	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (ActivePlotMenu == 100)
	{
		if (!bRentedHouse && ActionIndex == 0)
		{
			ToggleRentHouse();
		}
		else if (bRentedHouse && ActionIndex == 0 && PC && Walker)
		{
			EnterOwnHouse(100, PC, Walker);
		}
		else if (bRentedHouse && ActionIndex == 1)
		{
			HomeSlot = 100;
			ParkCarAtHome();
			SaveGame();
			Tell(TEXT("Eingezogen! Du wachst ab sofort jeden Morgen im Miet-Haus Hauptstraße auf!"), FColor::Green);
		}
		else if (bRentedHouse && ActionIndex == 2)
		{
			ToggleRentHouse();
		}
		return;
	}
	if (ActivePlotMenu < 0 || ActivePlotMenu >= PlotCount)
	{
		return;
	}
	const FRealEstatePlot& P = RealEstatePlots[ActivePlotMenu];
	const int32 State = PlotState[ActivePlotMenu];

	if (State == 0 && ActionIndex == 0)
	{
		if (Account < P.LandPrice) { Tell(TEXT("Dafür reicht dein Konto noch nicht!"), FColor::Red); return; }
		Account -= P.LandPrice;
		PlotState[ActivePlotMenu] = 1;
		AddRuf(2);
		AddXP(50);
		if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("muenze"), 0.6f); }
		RebuildPlotVisual(ActivePlotMenu);
		SaveGame();
		Tell(FString::Printf(TEXT("Glückwunsch! %s gehört dir — baue dein eigenes Wohnhaus oder eine Vermiet-Immobilie!"), P.Name), FColor::Green);
		return;
	}
	if (State == 1)
	{
		if (ActionIndex == 0)
		{
			const FSelfBuildStage& S = SelfBuildStages[0];
			if (Account < S.Price) { Tell(TEXT("Dafür reicht dein Konto noch nicht!"), FColor::Red); return; }
			Account -= S.Price;
			PlotState[ActivePlotMenu] = 10;
			AddRuf(S.RufGain);
			AddXP(70);
			if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("muenze"), 0.6f); }
			RebuildPlotVisual(ActivePlotMenu);
			SaveGame();
			Tell(FString::Printf(TEXT("%s fertig auf %s! Du kannst sofort weiterbauen."), S.Name, P.Name), FColor::Green);
		}
		else if (ActionIndex >= 1 && ActionIndex <= 3)
		{
			const FPlotBuildingType& B = PlotBuildings[ActionIndex - 1];
			if (Account < B.BuildPrice) { Tell(TEXT("Dafür reicht dein Konto noch nicht!"), FColor::Red); return; }
			Account -= B.BuildPrice;
			PlotState[ActivePlotMenu] = 2 + (ActionIndex - 1);
			AddRuf(B.RufBonus);
			AddXP(120);
			if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("muenze"), 0.7f); }
			RebuildPlotVisual(ActivePlotMenu);
			SaveGame();
			Tell(FString::Printf(TEXT("Gebaut: %s steht auf %s — voll betretbar & +%d €/Tag Miete!"), B.Name, P.Name, B.DailyRent), FColor::Green);
		}
		return;
	}
	if (State >= 10 && State <= 14)
	{
		const int32 NextStage = State - 9;
		if (ActionIndex == 0 && NextStage < 5)
		{
			const FSelfBuildStage& S = SelfBuildStages[NextStage];
			if (Account < S.Price) { Tell(TEXT("Dafür reicht dein Konto noch nicht!"), FColor::Red); return; }
			Account -= S.Price;
			PlotState[ActivePlotMenu] = 10 + NextStage;
			AddRuf(S.RufGain);
			AddXP(90);
			if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("muenze"), 0.7f); }
			RebuildPlotVisual(ActivePlotMenu);
			SaveGame();
			Tell(FString::Printf(TEXT("Gebaut: %s!"), S.Name), FColor::Green);
		}
		else if (ActionIndex == 1 && State >= 12 && PC && Walker)
		{
			EnterOwnHouse(ActivePlotMenu, PC, Walker);
		}
		else if (ActionIndex == 2 && State >= 12)
		{
			HomeSlot = ActivePlotMenu;
			ParkCarAtHome();
			RefreshAllPlots();
			SaveGame();
			Tell(FString::Printf(TEXT("Eingezogen! Dein neues Zuhause ist %s — dein Auto parkt ab sofort hier!"), P.Name), FColor::Green);
		}
		return;
	}
	if (State >= 2 && State <= 4)
	{
		if (ActionIndex == 0 && PC && Walker)
		{
			EnterOwnHouse(ActivePlotMenu, PC, Walker);
		}
		else if (ActionIndex == 1)
		{
			HomeSlot = (HomeSlot == ActivePlotMenu) ? -1 : ActivePlotMenu;
			ParkCarAtHome();
			RefreshAllPlots();
			SaveGame();
			Tell(HomeSlot == ActivePlotMenu
				? FString::Printf(TEXT("Eingezogen! Du wohnst ab sofort selbst in deinem Haus auf %s!"), P.Name)
				: FString::Printf(TEXT("Wieder vermietet! Du wohnst wieder im Elternhaus und kassierst Miete für %s."), P.Name), FColor::Green);
		}
	}
}

void ASTBGameMode::UpdatePlotMenu(APlayerController* PC, ASTBWalker* Walker)
{
	if (!PC || !Walker || ActivePlotMenu < 0)
	{
		return;
	}
	SetCursor(PC, true);
	Walker->bNoLook = true;
	float MouseX = 0.f;
	float MouseY = 0.f;
	const ASTBHud* Hud = Cast<ASTBHud>(PC->GetHUD());
	const int32 Code = Hud && PC->WasInputKeyJustPressed(EKeys::LeftMouseButton) && PC->GetMousePosition(MouseX, MouseY) ? Hud->ButtonAt(MouseX, MouseY) : 0;

	if (Code == ASTBHud::BackButton || PC->WasInputKeyJustPressed(EKeys::Escape))
	{
		ActivePlotMenu = -1;
		SetCursor(PC, false);
		Walker->bNoLook = false;
		return;
	}

	int32 Action = PC->WasInputKeyJustPressed(EKeys::One) ? 0
		: PC->WasInputKeyJustPressed(EKeys::Two) ? 1
		: PC->WasInputKeyJustPressed(EKeys::Three) ? 2
		: PC->WasInputKeyJustPressed(EKeys::Four) ? 3 : -1;
	if (Code >= ASTBHud::PlotButton && Code < ASTBHud::PlotButton + 4)
	{
		Action = Code - ASTBHud::PlotButton;
	}
	if (Action >= 0)
	{
		HandlePlotAction(Action, Walker);
	}
}

// ------------------------------------------------------------------ Etappe 1: Charakter-Editor, Bedürfnisse (Hunger/Schlaf/WC), Zigaretten, Kirchenglocken, Probealarm & 4 Feuerwehr-Einsätze!

void ASTBGameMode::SyncPlayerAppearance()
{
	if (ASTBWalker* W = HomeWalker.Get())
	{
		W->ApplyAppearance(bFahrerin ? 0 : 1, CharOutfit, CharHair, CharHat, bCharGlasses);
	}
}

FString ASTBGameMode::GetAppearanceSummary() const
{
	static const TCHAR* Outfits[5] = { TEXT("Alltag"), TEXT("Bus-Uniform"), TEXT("Trachten-Janker"), TEXT("Feuerwehr-Jacke"), TEXT("Boss-Anzug") };
	static const TCHAR* Hairs[5]   = { TEXT("Braun"), TEXT("Blond"), TEXT("Schwarz"), TEXT("Rotbraun"), TEXT("Grau") };
	static const TCHAR* Hats[5]    = { TEXT("Kein Hut"), TEXT("Bus-Kappe"), TEXT("Bauernhut"), TEXT("Trachtenhut"), TEXT("Feuerwehr-Helm") };
	return FString::Printf(TEXT("%s | %s | Haare: %s | %s%s"),
		bFahrerin ? TEXT("Weiblich") : TEXT("Männlich"),
		Outfits[FMath::Clamp(CharOutfit, 0, 4)],
		Hairs[FMath::Clamp(CharHair, 0, 4)],
		Hats[FMath::Clamp(CharHat, 0, 4)],
		bCharGlasses ? TEXT(" | Sonnenbrille") : TEXT(""));
}

FString ASTBGameMode::GetDorfboteHeadline() const
{
	if (!LastHeadline.IsEmpty())
	{
		return LastHeadline;
	}
	if ((OwnedCars & 8) != 0)
	{
		return TEXT("SENSATION: Buschef fährt jetzt schwarze Limousine — Bürgermeisterin Moser schaut neidisch!");
	}
	if (BuiltPlotCount() >= 2)
	{
		return TEXT("IMMOBILIEN-BOOM: Neue Alpenhäuser prägen das Ortsbild von Bad Radau!");
	}
	if (Day % 6 == 0)
	{
		return TEXT("SAMSTAG 12:00 UHR: Vergessen Sie nicht auf den Zivilschutz-Sirenenprobealarm!");
	}
	return TEXT("RADAUER DORFBOTE: Bauer Sepps Goaß erneut am Dorfplatz gesichtet — Feuerwehr in Bereitschaft!");
}

void ASTBGameMode::GetNeedsHudInfo(float& OutHunger, float& OutEnergy, float& OutBladder, float& OutStamina, bool& bOutShowStamina, int32& OutCigs, int32& OutFridge, int32& OutPawn) const
{
	OutHunger = NeedHunger;
	OutEnergy = NeedEnergy;
	OutBladder = NeedBladder;
	OutCigs = Cigarettes;
	OutFridge = FridgeMeals;
	OutPawn = PawnItems;
	OutStamina = 100.f;
	bOutShowStamina = false;
	if (const ASTBWalker* W = HomeWalker.Get())
	{
		OutStamina = W->GetStamina();
		bOutShowStamina = W->IsSprinting() || OutStamina < 98.f;
	}
}

bool ASTBGameMode::GetActiveFireCallHud(FString& OutTitle, FVector2D& OutPos) const
{
	if (ActiveFireCall < 0)
	{
		return false;
	}
	static const TCHAR* Titles[4] = {
		TEXT("FEUERWEHR: Umgestürzter Baum!"),
		TEXT("FEUERWEHR: Heuballen-Brand!"),
		TEXT("FEUERWEHR: Entlaufene Goaß!"),
		TEXT("FEUERWEHR: Straße überschwemmt!")
	};
	OutTitle = Titles[FMath::Clamp(ActiveFireCall, 0, 3)];
	OutPos = FVector2D(static_cast<float>(FireCallPos.X), static_cast<float>(FireCallPos.Y));
	return true;
}

bool ASTBGameMode::GetPendingFireCallHud(FString& OutTitle, int32& OutSecondsLeft) const
{
	if (PendingFireCall < 0)
	{
		return false;
	}
	static const TCHAR* Names[4] = {
		TEXT("Umgestürzter Baum auf der Hauptstraße"),
		TEXT("Heuballen-Brand an der Kirchstraße"),
		TEXT("Entlaufene Goaß am Dorfplatz"),
		TEXT("Überschwemmte Seestraße auspumpen")
	};
	OutTitle = Names[FMath::Clamp(PendingFireCall, 0, 3)];
	OutSecondsLeft = FMath::Max(1, FMath::CeilToInt(PendingFireTimer));
	return true;
}

void ASTBGameMode::UseToilet(bool bPoop, ASTBWalker* Walker)
{
	NeedBladder = 0.f;
	if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("klo"), 0.55f); }
	if (bPoop)
	{
		NeedEnergy = FMath::Min(100.f, NeedEnergy + 12.f);
		if (bHasNewspaper)
		{
			NeedEnergy = FMath::Min(100.f, NeedEnergy + 10.f);
			Tell(FString::Printf(TEXT("Erleichtert am Häusl mit dem Radauer Dorfboten: \"%s\" (+22 Energie!)"), *GetDorfboteHeadline()), FColor::Green);
		}
		else
		{
			Tell(TEXT("Großes Geschäft erledigt — herrlich erleichtert! (Tipp: Kauf dir bei Trafik Gerti die Zeitung fürs WC!)"), FColor::Green);
		}
	}
	else
	{
		Tell(TEXT("Kurz gepinkelt — Blase wieder komplett leer!"), FColor::Green);
	}
}

void ASTBGameMode::UpdatePeeStream(float DeltaSeconds)
{
	if (PeeStreamTimer <= 0.f)
	{
		if (PeeStreamParts.Num() > 0)
		{
			for (const TWeakObjectPtr<AActor>& A : PeeStreamParts) { if (A.IsValid()) { A->Destroy(); } }
			PeeStreamParts.Reset();
		}
		if (PeePuddle.IsValid()) { PeePuddle->Destroy(); PeePuddle = nullptr; }
		return;
	}
	PeeStreamTimer -= DeltaSeconds;
	if (const ASTBWalker* W = HomeWalker.Get())
	{
		PeeOrigin = W->GetActorLocation() + FVector(0.f, 0.f, -8.f);
		PeeForward = W->GetActorForwardVector();
		PeeForward.Z = 0.f;
		PeeForward.Normalize();
	}
	const float Elapsed = 3.2f - PeeStreamTimer;
	const float Power = FMath::Clamp(PeeStreamTimer / 0.6f, 0.2f, 1.f);
	for (int32 i = 0; i < PeeStreamParts.Num(); ++i)
	{
		if (AActor* Drop = PeeStreamParts[i].Get())
		{
			// Fließende Parabel-Kurve von der Hüfte vorwärts zum Boden (echte animierte Strahl-Bewegung!)
			const float T = FMath::Frac((static_cast<float>(i) / static_cast<float>(PeeStreamParts.Num())) + Elapsed * 2.4f);
			const float Dist = (18.f + T * 98.f) * Power;
			const float ArcZ = 14.f * T - 96.f * T * T;
			Drop->SetActorLocation(PeeOrigin + PeeForward * Dist + FVector(0.f, 0.f, ArcZ));
			Drop->SetActorScale3D(FVector(0.055f + 0.025f * T));
		}
	}
	if (AActor* Pud = PeePuddle.Get())
	{
		const float Grow = FMath::Clamp(Elapsed * 0.45f, 0.15f, 1.15f);
		Pud->SetActorLocation(FVector(PeeOrigin.X + PeeForward.X * 104.f, PeeOrigin.Y + PeeForward.Y * 104.f, 1.5f));
		Pud->SetActorScale3D(FVector(0.55f * Grow, 0.55f * Grow, 0.02f));
	}
	if (PeeStreamTimer <= 0.f)
	{
		for (const TWeakObjectPtr<AActor>& A : PeeStreamParts) { if (A.IsValid()) { A->Destroy(); } }
		PeeStreamParts.Reset();
		if (PeePuddle.IsValid()) { PeePuddle->Destroy(); PeePuddle = nullptr; }
	}
}

void ASTBGameMode::TryWildPee(ASTBWalker* Walker)
{
	if (!Walker || bDrivingPrivateCar)
	{
		return;
	}
	// Pinkeln geht ab sofort ÜBERALL jederzeit mit lustiger 3D-Strahl-Animation!
	NeedBladder = 0.f;
	if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("wasser"), 0.55f); }

	for (const TWeakObjectPtr<AActor>& A : PeeStreamParts) { if (A.IsValid()) { A->Destroy(); } }
	PeeStreamParts.Reset();
	if (PeePuddle.IsValid()) { PeePuddle->Destroy(); PeePuddle = nullptr; }

	UWorld* World = GetWorld();
	PeeOrigin = Walker->GetActorLocation() + FVector(0.f, 0.f, -8.f);
	PeeForward = Walker->GetActorForwardVector();
	PeeForward.Z = 0.f;
	PeeForward.Normalize();
	PeeStreamTimer = 3.2f;
	if (World)
	{
		const FLinearColor StreamCol(0.95f, 0.84f, 0.16f);
		for (int32 i = 0; i < 14; ++i)
		{
			PeeStreamParts.Add(STBShapes::Sphere(World, PeeOrigin, FVector(7, 7, 7), StreamCol, false));
		}
		PeePuddle = STBShapes::Cylinder(World, FVector(PeeOrigin.X + PeeForward.X * 100.f, PeeOrigin.Y + PeeForward.Y * 100.f, 1.5f), FVector(48, 48, 2), FLinearColor(0.75f, 0.65f, 0.12f), false);
	}

	if (!bOutside)
	{
		Tell(TEXT("Erleichtert! (Tipp: Im Haus gibt's zwar auch ein WC, aber wenn's drückt, dann drückt's!)"), FColor::Green);
		return;
	}
	const FVector Pos = Walker->GetActorLocation();
	bool bCaught = FVector::Dist2D(Pos, FVector(10850.f, 1520.f, 0.f)) < 2600.f; // Nähe Polizeiwache / Hubert!
	for (const FSTBTrafficCar& Car : TrafficCars)
	{
		if (Car.Figure == Hubert && FVector::Dist2D(Pos, Car.Pos) < 2400.f)
		{
			bCaught = true;
			break;
		}
	}
	if (bCaught)
	{
		Account = FMath::Max(0, Account - 35);
		Ruf = FMath::Max(0, Ruf - 3);
		++Offences;
		LastHeadline = TEXT("SKANDAL AM DORFPLATZ: Wildpinkler von Inspektor Hubert & Hannes auf frischer Tat ertappt!");
		CallPolice(Pos);
		SaveGame();
		Tell(TEXT("ERWISCHT! Inspektor Hubert & Hannes haben dich beim Wildpinkeln gesehen! (-35 € Strafe, Ruf -3)"), FColor::Red);
	}
	else
	{
		Tell(TEXT("Herrlich erleichtert – zum Glück hat dich niemand gesehen!"), FColor::Green);
	}
}

void ASTBGameMode::SmokeCigarette(ASTBWalker* Walker)
{
	if (Cigarettes <= 0)
	{
		Tell(TEXT("Keine Zigaretten mehr! Hol dir ein Packerl bei Trafik Gerti (8 €)."), FColor::Yellow);
		return;
	}
	--Cigarettes;
	PlayerSmokeLeft = 8.f;
	NeedEnergy = FMath::Min(100.f, NeedEnergy + 8.f);
	if (Phase == 1 && Riders.Num() > 0)
	{
		Ruf = FMath::Max(0, Ruf - 2);
		Tell(FString::Printf(TEXT("Im vollen Bus geraucht! Die Fahrgäste husten & meckern! (Ruf -2, noch %d Zigaretten)"), Cigarettes), FColor::Orange);
	}
	else
	{
		Tell(FString::Printf(TEXT("Gemütliche Zigarettenpause! (noch %d Zigaretten im Packerl)"), Cigarettes), FColor::Cyan);
	}
	SaveGame();
}

void ASTBGameMode::SleepToNextDay(APlayerController* PC, ASTBBus* Bus)
{
	if (!PC || !Bus) { return; }
	NeedEnergy = 100.f;
	NeedBladder = 15.f;
	LastProfit = 0;
	Report = FString::Printf(TEXT("GUT GESCHLAFEN, Tag %d (%s)\n\nDu hast dich in deinem Bett richtig ausgeschlafen (Energie 100 %%)."), Day, *GetActiveHomeName());
	FinishDay(PC, Bus);
}

void ASTBGameMode::UpdateNeedsAndLife(float DeltaSeconds, APlayerController* PC, ASTBWalker* Walker)
{
	UpdatePeeStream(DeltaSeconds);
	if (!PC || MenuPage >= 0 || Phase == 3 || Phase == 6 || Phase == 7 || Phase == 2)
	{
		return;
	}
	// Z = Zigarette rauchen (jederzeit!), U = Pinkeln mit 3D-Strahl-Animation (überall zu Fuß!)
	if (PC->WasInputKeyJustPressed(EKeys::Z))
	{
		SmokeCigarette(Walker);
	}
	if (PC->WasInputKeyJustPressed(EKeys::U) && Phase == 0 && !bDrivingPrivateCar && ActivePlotMenu < 0 && !bStoreBrowse)
	{
		TryWildPee(Walker);
	}

	// Zigaretten-Rauchwölkchen in 3D
	if (PlayerSmokeLeft > 0.f)
	{
		PlayerSmokeLeft -= DeltaSeconds;
		SmokePuffCooldown -= DeltaSeconds;
		if (SmokePuffCooldown <= 0.f && GetWorld())
		{
			SmokePuffCooldown = 0.7f;
			if (const APawn* P = PC->GetPawn())
			{
				const FVector PuffAt = P->GetActorLocation() + P->GetActorForwardVector() * 55.f + FVector(0.f, 0.f, 65.f);
				if (AActor* Puff = STBShapes::Sphere(GetWorld(), PuffAt, FVector(16.f, 16.f, 16.f), FLinearColor(0.75f, 0.77f, 0.80f), false))
				{
					Puff->SetLifeSpan(1.4f);
				}
			}
		}
	}

	if (!bNeedsEnabled)
	{
		return;
	}

	// Angenehm langsamer, realistischer Ablauf (nie nervig!)
	NeedHunger  = FMath::Max(0.f, NeedHunger  - 0.24f * DeltaSeconds);
	NeedEnergy  = FMath::Max(0.f, NeedEnergy  - 0.18f * DeltaSeconds);
	NeedBladder = FMath::Min(100.f, NeedBladder + 0.28f * DeltaSeconds);

	if (Walker)
	{
		Walker->bFastRecovery = bFit || NeedEnergy > 75.f;
		if (NeedHunger < 15.f || NeedEnergy < 15.f)
		{
			Walker->WalkSpeed = FMath::Min(Walker->WalkSpeed, 340.f);
		}
	}
}

void ASTBGameMode::CallPolice(const FVector& At)
{
	for (const TWeakObjectPtr<AActor>& Part : PoliceVisuals)
	{
		if (Part.IsValid()) { Part->Destroy(); }
	}
	PoliceVisuals.Reset();
	PoliceTimer = 12.f;
	const FVector CarAt(At.X + 520.f, At.Y + 160.f, 0.f);
	TArray<TWeakObjectPtr<AActor>> Parts;
	TArray<FVector> Offs;
	TArray<float> Yaws;
	if (SpawnVehicleMesh(TEXT("Polizei"), Parts, Offs, Yaws, 320.f, 145.f, 148.f, 0) && Parts.Num() > 0)
	{
		for (int32 p = 0; p < Parts.Num(); ++p)
		{
			if (Parts[p].IsValid())
			{
				Parts[p]->SetActorLocationAndRotation(CarAt + Offs[p], FRotator(0.f, Yaws[p], 0.f));
				PoliceVisuals.Add(Parts[p]);
			}
		}
	}
	PoliceVisuals.Add(SpawnBeacon(CarAt + FVector(0.f, 0.f, 150.f), 0.f));
	if (Audio) { Audio->Play(ASTBAudio::Horn, TEXT("martinshorn_polizei"), 0.6f); }
}

void ASTBGameMode::OfferFireCall(int32 Kind)
{
	if (ActiveFireCall >= 0) { return; }
	PendingFireCall = FMath::Clamp(Kind, 0, 3);
	PendingFireTimer = 25.f;
	if (Audio) { Audio->Play(ASTBAudio::Horn, TEXT("martinshorn"), 0.45f); }
}

void ASTBGameMode::ClearFireCall()
{
	for (const TWeakObjectPtr<AActor>& A : FireCallVisuals)
	{
		if (A.IsValid()) { A->Destroy(); }
	}
	FireCallVisuals.Reset();
	ActiveFireCall = -1;
	PendingFireCall = -1;
	PendingFireTimer = 0.f;
}

void ASTBGameMode::TriggerFireCall(int32 Kind)
{
	ClearFireCall();
	UWorld* World = GetWorld();
	if (!World) { return; }

	ActiveFireCall = FMath::Clamp(Kind, 0, 3);
	const FVector Spots[4] = {
		FVector( 6400.f,   420.f, 0.f), // 0 Umgestürzter Baum auf Hauptstraße West
		FVector(16420.f,  5200.f, 0.f), // 1 Heuballen-Brand an Kirchstraße
		FVector( 8600.f,  2600.f, 0.f), // 2 Entlaufene Goaß am Dorfplatz!
		FVector(19200.f, 15580.f, 0.f), // 3 Überschwemmte Seestraße bei der Brücke!
	};
	FireCallPos = Spots[ActiveFireCall];
	FireSirenTimer = 2.f;

	auto Track = [&](AActor* A) { if (A) { FireCallVisuals.Add(A); } };

	// Kommandant Ferdl + echtes 3D-Feuerwehrauto mit Blaulicht direkt am Einsatzort!
	TArray<TWeakObjectPtr<AActor>> FParts;
	TArray<FVector> FOffs;
	TArray<float> FYaws;
	if (SpawnVehicleMesh(TEXT("Feuerwehr"), FParts, FOffs, FYaws, 520.f, 190.f, 235.f, 0) && FParts.Num() > 0 && FParts[0].IsValid())
	{
		const FVector TruckAt = FireCallPos + FVector(-460.f, 120.f, 0.f);
		FParts[0]->SetActorLocationAndRotation(TruckAt + FOffs[0], FRotator(0.f, FYaws[0], 0.f));
		Track(FParts[0].Get());
		// Leuchtendes Blaulicht auf dem Dach!
		Track(SpawnBeacon(TruckAt + FVector(178.f, 0.f, 226.f), 0.f));
	}
	Track(SpawnExtraCharacter(TEXT("Ferdl"), FireCallPos + FVector(-220.f, 180.f, 0.f), -25.f, 178.f, TEXT("Wave")));

	// 3D-Gefahrenstelle je nach Einsatzart!
	if (ActiveFireCall == 0) // Umgestürzter Baum quer über die Straße
	{
		Track(STBShapes::Cylinder(World, FireCallPos + FVector(0.f, 0.f, 38.f), FVector(78, 78, 620), FLinearColor(0.28f, 0.14f, 0.05f), false, FRotator(0.f, 15.f, 90.f)));
		Track(STBShapes::Sphere(World, FireCallPos + FVector(80.f, 220.f, 95.f), FVector(240, 240, 175), FLinearColor(0.08f, 0.34f, 0.08f), false));
	}
	else if (ActiveFireCall == 1) // Brennender Heuballen mit Flammen & Rauch
	{
		Track(STBShapes::Cylinder(World, FireCallPos + FVector(0.f, 0.f, 65.f), FVector(145, 145, 150), FLinearColor(0.76f, 0.58f, 0.18f), false, FRotator(90.f, 0.f, 0.f)));
		Track(STBShapes::Sphere(World, FireCallPos + FVector(0.f, 0.f, 155.f), FVector(110, 110, 155), FLinearColor(0.98f, 0.36f, 0.04f), false));
		Track(STBShapes::Sphere(World, FireCallPos + FVector(20.f, 0.f, 275.f), FVector(145, 145, 125), FLinearColor(0.18f, 0.18f, 0.20f), false));
	}
	else if (ActiveFireCall == 2) // Entlaufene Goaß!
	{
		Track(SpawnPropActor(TEXT("Goass"), FireCallPos, 40.f, 96.f, 0));
		Track(STBShapes::Box(World, FireCallPos + FVector(0.f, 0.f, 120.f), FVector(18, 18, 18), FLinearColor(1.f, 0.85f, 0.05f), false));
	}
	else // Überschwemmte Straße + orangene Feuerwehr-Pumpe!
	{
		Track(STBShapes::Cylinder(World, FireCallPos + FVector(0.f, 0.f, 4.f), FVector(580, 420, 8), FLinearColor(0.10f, 0.48f, 0.82f), false));
		Track(STBShapes::Box(World, FireCallPos + FVector(-140.f, -150.f, 45.f), FVector(85, 65, 85), FLinearColor(0.92f, 0.34f, 0.04f), false));
	}

	if (Audio)
	{
		Audio->Play(ASTBAudio::Horn, TEXT("martinshorn"), 0.65f);
	}
	static const TCHAR* Alerts[4] = {
		TEXT("FEUERWEHR-EINSATZ! Umgestürzter Baum auf der Hauptstraße — hilf Kommandant Ferdl (Roter Blinkpunkt)!"),
		TEXT("FEUERWEHR-EINSATZ! Heuballen-Brand an der Kirchstraße — hilf Kommandant Ferdl beim Löschen!"),
		TEXT("FEUERWEHR-EINSATZ! Bauer Sepps Goaß ist am Dorfplatz ausgebüxt — hilf beim Einfangen!"),
		TEXT("FEUERWEHR-EINSATZ! Seestraße überschwemmt — hilf Ferdl beim Abpumpen!")
	};
	Tell(Alerts[ActiveFireCall], FColor::Red);
}

void ASTBGameMode::CompleteFireCall()
{
	if (ActiveFireCall < 0) { return; }
	const int32 Kind = ActiveFireCall;
	int32 Pay = (Kind == 0 && bHasChainsaw) ? 95 : 55 + Kind * 6;
	const int32 RufAdd = (Kind == 0 && bHasChainsaw) ? 5 : 4;
	Account += Pay;
	AddRuf(RufAdd);
	AddXP(65);
	Hearts[Ferdl] = FMath::Min(5, Hearts[Ferdl] + 1);
	LastHeadline = Kind == 0 ? TEXT("HELD VON BAD RADAU: Buschef räumt mit Kommandant Ferdl Sturm-Baum von der Straße!")
		: Kind == 1 ? TEXT("FEUER GELÖSCHT: Mutige Hilfe bei Brand an der Kirchstraße!")
		: Kind == 2 ? TEXT("GOASS GERETTET: Entlaufene Ziege sicher vom Dorfplatz eingefangen!")
		: TEXT("PUMP-EINSATZ GEGLÜCKT: Seestraße wieder frei dank tatkräftiger Dorf-Hilfe!");
	if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("muenze"), 0.65f); }
	ClearFireCall();
	FireAutoCooldown = 140.f;
	SaveGame();
	Tell(FString::Printf(TEXT("EINSATZ ERFOLGREICH! Kommandant Ferdl dankt dir: +%d € Einsatz-Dank, Ruf +%d & Ferdl +1 Herz!"), Pay, RufAdd), FColor::Green);
}

void ASTBGameMode::UpdateClockEventsAndFire(float DeltaSeconds, APlayerController* PC)
{
	if (MenuPage >= 0 || Phase == 3 || Phase == 6 || Phase == 7 || Phase == 2)
	{
		return;
	}

	// Schnell-Testtaste F5: Löst sofort den Samstag-12-Uhr-Probealarm & eine freiwillige Feuerwehr-Anfrage (J/N) aus!
	if (PC && PC->WasInputKeyJustPressed(EKeys::F5))
	{
		if (Audio) { Audio->Play(ASTBAudio::Horn, TEXT("sirene"), 0.65f); }
		Tell(TEXT("SAMSTAG 12:00 UHR — ZIVILSCHUTZ-SIRENENPROBEALARM IN BAD RADAU!"), FColor::Orange);
		if (ActiveFireCall < 0 && PendingFireCall < 0)
		{
			OfferFireCall(FMath::RandRange(0, 3));
		}
		return;
	}

	// Offene Feuerwehr-Anfrage: Spieler entscheidet völlig frei mit [J] Annehmen oder [N] Ablehnen!
	if (PendingFireCall >= 0)
	{
		PendingFireTimer -= DeltaSeconds;
		if (PC && PC->WasInputKeyJustPressed(EKeys::J))
		{
			const int32 Accepted = PendingFireCall;
			PendingFireCall = -1;
			PendingFireTimer = 0.f;
			TriggerFireCall(Accepted);
			return;
		}
		if ((PC && PC->WasInputKeyJustPressed(EKeys::N)) || PendingFireTimer <= 0.f)
		{
			PendingFireCall = -1;
			PendingFireTimer = 0.f;
			FireAutoCooldown = 180.f;
			Tell(TEXT("Kommandant Ferdl: \"Kein Problem, die Feuerwehr erledigt das allein – gute Fahrt!\""), FColor::Silver);
			return;
		}
	}

	// Tägliche Kirchenglocken um 08:00, 12:00 & 18:00 Uhr!
	const int32 BellSlot = (WorldClockHours >= 18.f && WorldClockHours < 18.4f) ? 2
		: (WorldClockHours >= 12.f && WorldClockHours < 12.4f) ? 1
		: (WorldClockHours >= 8.f  && WorldClockHours < 8.4f)  ? 0 : -1;
	if (BellSlot >= 0 && BellSlot != LastBellSlot)
	{
		LastBellSlot = BellSlot;
		if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("glocken"), 0.45f); }
		if (BellSlot == 1 && (Day % 6 == 0) && !bProbealarmDoneToday)
		{
			bProbealarmDoneToday = true;
			if (Audio) { Audio->Play(ASTBAudio::Horn, TEXT("sirene"), 0.65f); }
			Tell(TEXT("SAMSTAG 12:00 UHR — ZIVILSCHUTZ-SIRENENPROBEALARM IN BAD RADAU!"), FColor::Orange);
		}
		else if (BellSlot == 0 && IsSundayMassDay() && !bMassDoneToday)
		{
			Tell(TEXT("Die Kirchenglocken läuten! Heute findet in der Pfarrkirche die festliche Messe statt (+5 Ruf)!"), FColor::Cyan);
		}
	}

	// Automatische freiwillige Feuerwehr-Anfrage (Spieler wählt mit J/N ob er mitmachen will!)
	if (Phase == 0 && bOutside && ActiveFireCall < 0 && PendingFireCall < 0)
	{
		FireAutoCooldown -= DeltaSeconds;
		if (FireAutoCooldown <= 0.f)
		{
			FireAutoCooldown = 200.f;
			OfferFireCall(FMath::RandRange(0, 3));
		}
	}
}
