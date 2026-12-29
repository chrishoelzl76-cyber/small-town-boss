// Der Spieltag: Kinderzimmer, Route wählen, Schicht fahren, Abrechnung, Opas Schulden, Speichern, Notizbuch.
#include "STBGameMode.h"
#include "STBHud.h"
#include "STBAudio.h"
#include "STBLines.h"
#include "STBBus.h"
#include "STBShapes.h"
#include "STBWalker.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/LightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Components/TextRenderComponent.h"
#include "Engine/Engine.h"
#include "Engine/TextRenderActor.h"
#include "Misc/ConfigCacheIni.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

using namespace STBLines;

namespace
{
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
		{ TEXT("Bergstrecke"), TEXT("Walters alte Linie, strammer Takt"), 9, 1650, 8, { 0, 3, 2, 1, 3, 0, 2, 0 } },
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
	const FVector HomeDoor(800.f, 1000.f, 90.f);
	const FVector BusSpot(0.f, 200.f, 90.f);

	struct FTownPlace
	{
		const TCHAR* Sign;
		float X;
		float Side; // +1 Nordseite, -1 Südseite
		FLinearColor Color;
	};

	const FTownPlace Places[] =
	{
		{ TEXT("BÄCKEREI"), 2000.f, 1.f, FLinearColor(0.8f, 0.45f, 0.1f) },
		{ TEXT("WIRTSHAUS"), 3600.f, 1.f, FLinearColor(0.3f, 0.05f, 0.02f) },
		{ TEXT("BANK"), 5200.f, 1.f, FLinearColor(0.02f, 0.1f, 0.4f) },
		{ TEXT("TRAFIK"), 6800.f, 1.f, FLinearColor(0.05f, 0.3f, 0.08f) },
		{ TEXT("FRISEUR"), 2000.f, -1.f, FLinearColor(0.6f, 0.05f, 0.3f) },
		{ TEXT("IMBISS"), 3600.f, -1.f, FLinearColor(0.7f, 0.1f, 0.02f) },
		{ TEXT("LEBENSMITTEL"), 5200.f, -1.f, FLinearColor(0.02f, 0.25f, 0.2f) },
		{ TEXT("BAUMARKT"), 6800.f, -1.f, FLinearColor(0.7f, 0.3f, 0.0f) },
		{ TEXT("TANKSTELLE"), 8400.f, 1.f, FLinearColor(0.02f, 0.18f, 0.5f) },
		{ TEXT("WERKSTATT"), 10000.f, 1.f, FLinearColor(0.12f, 0.12f, 0.14f) },
	};

	struct FTownPerson
	{
		int32 Figure;
		float X;
		float Y;
	};

	const FTownPerson Townsfolk[] =
	{
		{ Resi, 2250.f, 780.f }, { Franzi, 3850.f, 780.f }, { Gruber, 5000.f, 780.f },
		{ Nicole, 2250.f, -780.f }, { Karl, 3100.f, -780.f }, { Sepp, 4600.f, -780.f },
		{ Leni, 1750.f, 780.f }, { Hanni, 3350.f, 780.f }, { Moser, 5600.f, 780.f },
		{ Toni, 1500.f, -780.f }, { Benedikt, 4000.f, -780.f }, { Kranz, 5500.f, -780.f },
		{ Walter, 2800.f, 780.f }, { Gerti, 4400.f, 780.f }, { Alex, 1300.f, 780.f },
		{ Mehmet, 2650.f, -780.f }, { Jessi, 3550.f, -780.f }, { Hubert, 5050.f, -780.f },
		{ Kevin, 6100.f, 780.f }, { Mia, 6600.f, 780.f }, { Tobi, 7100.f, 780.f },
		{ Pichler, 7600.f, 780.f }, { Ziegler, 8100.f, 780.f }, { Mario, 8600.f, 780.f },
		{ Amara, 6000.f, -780.f }, { Sabine, 6500.f, -780.f }, { Ferdl, 7000.f, -780.f },
		{ Lisa, 7500.f, -780.f }, { Dominik, 8000.f, -780.f }, { Guest, 8500.f, -780.f },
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
}

// ------------------------------------------------------------------ HUD-Helfer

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
		return FString::Printf(TEXT("%s (%s)   |   Fahrgäste: %d/10   |   Kassa: %d €   |   %d km/h"),
			Routes[Route].Name, *ClockText(ShiftSeconds), Riders.Num(), Money, Kmh);
	}
	if (bInn)
	{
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
	return FString::Printf(TEXT("Bad Radau   |   %s   |   Bus-Zustand: %d %%"),
		Branch == 1 ? TEXT("Wirt") : Branch == 2 ? TEXT("Werkstatt-Chef") : TEXT("Bus-Unternehmer"), BusHealth);
}

bool ASTBGameMode::GetCompassInfo(FString& OutLabel, float& OutAngleDeg, int32& OutMeters) const
{
	if (!bHasGoal)
	{
		return false;
	}
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn)
	{
		return false;
	}
	const FVector Delta = ActiveGoal - Pawn->GetActorLocation();
	OutMeters = FMath::RoundToInt(static_cast<float>(Delta.Size2D()) / 100.f);
	const float TargetYaw = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X)));
	OutAngleDeg = FMath::UnwindDegrees(TargetYaw - static_cast<float>(Pawn->GetActorRotation().Yaw));
	OutLabel = ActiveGoalName;
	return true;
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

// ------------------------------------------------------------------ Speichern & Laden

void ASTBGameMode::SaveGame() const
{
	FString Data = FString::Printf(TEXT("2;%d;%d;%d;%d;%d;%d"), Day, Account, Debt, Arrears, Ruf, StoryId);
	for (int32 i = 0; i < Hearts.Num(); ++i)
	{
		Data += FString::Printf(TEXT(";%d"), Hearts[i]);
	}
	FFileHelper::SaveStringToFile(Data, *FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Spielstand.txt")));
	GConfig->SetInt(TEXT("SmallTownBoss"), TEXT("BusZustand"), BusHealth, GGameUserSettingsIni);
	GConfig->SetInt(TEXT("SmallTownBoss"), TEXT("Szenen"), StoryDone, GGameUserSettingsIni);
	GConfig->SetInt(TEXT("SmallTownBoss"), TEXT("Antworten"), StoryChoice, GGameUserSettingsIni);
	GConfig->SetInt(TEXT("SmallTownBoss"), TEXT("Ereignis"), DayEvent, GGameUserSettingsIni);
	GConfig->SetInt(TEXT("SmallTownBoss"), TEXT("Gestern"), LastProfit, GGameUserSettingsIni);
	GConfig->SetBool(TEXT("SmallTownBoss"), TEXT("NotizbuchBonus"), bNotebookRewarded, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void ASTBGameMode::LoadGame()
{
	FString Data;
	if (!FFileHelper::LoadFileToString(Data, *FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Spielstand.txt"))))
	{
		return;
	}
	TArray<FString> Fields;
	Data.ParseIntoArray(Fields, TEXT(";"), true);
	if (Fields.Num() < 7 || FCString::Atoi(*Fields[0]) != 2)
	{
		return; // alter Teststand: neu beginnen
	}
	bHaveSave = true;
	GConfig->GetInt(TEXT("SmallTownBoss"), TEXT("Branche"), Branch, GGameUserSettingsIni);
	GConfig->GetInt(TEXT("SmallTownBoss"), TEXT("Wochenmenue"), WeekMenuId, GGameUserSettingsIni);
	GConfig->GetInt(TEXT("SmallTownBoss"), TEXT("MenueWoche"), MenuWeek, GGameUserSettingsIni);
	WeekMenuId = FMath::Clamp(WeekMenuId, 0, 2);
	GConfig->GetInt(TEXT("SmallTownBoss"), TEXT("Anschaffungen"), Goods, GGameUserSettingsIni);
	GConfig->GetInt(TEXT("SmallTownBoss"), TEXT("BusZustand"), BusHealth, GGameUserSettingsIni);
	GConfig->GetInt(TEXT("SmallTownBoss"), TEXT("Szenen"), StoryDone, GGameUserSettingsIni);
	GConfig->GetInt(TEXT("SmallTownBoss"), TEXT("Antworten"), StoryChoice, GGameUserSettingsIni);
	GConfig->GetInt(TEXT("SmallTownBoss"), TEXT("Ereignis"), DayEvent, GGameUserSettingsIni);
	GConfig->GetInt(TEXT("SmallTownBoss"), TEXT("Gestern"), LastProfit, GGameUserSettingsIni);
	GConfig->GetInt(TEXT("SmallTownBoss"), TEXT("Erfahrung"), XP, GGameUserSettingsIni);
	GConfig->GetBool(TEXT("SmallTownBoss"), TEXT("NotizbuchBonus"), bNotebookRewarded, GGameUserSettingsIni);
	int32 Packed = 0;
	GConfig->GetInt(TEXT("SmallTownBoss"), TEXT("Faehigkeiten"), Packed, GGameUserSettingsIni);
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
	LoadLife();
	LoadWorld();
	RefreshLife();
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
	GConfig->SetInt(TEXT("SmallTownBoss"), TEXT("Erfahrung"), XP, GGameUserSettingsIni);
	Upgrades = 0;
	Goods = 0;
	bFit = false;
	bNotebook = false;
	bNotebookRewarded = false;
	BoughtDay = 0;
	BusHealth = 100;
	StoryDone = 0;
	StoryChoice = 0;
	DayEvent = 0;
	LastProfit = 0;
	GConfig->SetInt(TEXT("SmallTownBoss"), TEXT("Anschaffungen"), Goods, GGameUserSettingsIni);
	MenuWeek = 0;
	GConfig->SetInt(TEXT("SmallTownBoss"), TEXT("MenueWoche"), MenuWeek, GGameUserSettingsIni);
	GConfig->SetInt(TEXT("SmallTownBoss"), TEXT("Ausbau"), Upgrades, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
	// Startwerte je Geschichte (Tab "Zahlen")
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
	for (const FTownPlace& Place : Places)
	{
		// Tafel und Vordach am Haus, Schrift zur Straße
		const float Y = Place.Side * 1040.f;
		STBShapes::Box(World, FVector(Place.X, Y, 330.f), FVector(620, 20, 130), Place.Color, false);
		STBShapes::Box(World, FVector(Place.X, Y - Place.Side * 40.f, 240.f), FVector(700, 90, 14), Place.Color, false);
		STBShapes::Box(World, FVector(Place.X, Y, 110.f), FVector(130, 12, 220), FLinearColor(0.08f, 0.04f, 0.01f), false);
		SpawnLabel(World, FVector(Place.X, Y - Place.Side * 14.f, 300.f), Place.Side > 0.f ? -90.f : 90.f, Place.Sign, 90.f);
	}

	SpawnLabel(World, FVector(2680.f, 2428.f, 200.f), -90.f, TEXT("BAUGRUND"), 50.f);

	// Das Elternhaus
	STBShapes::Box(World, FVector(800, 1420, 220), FVector(620, 700, 440), FLinearColor(0.75f, 0.6f, 0.3f));
	STBShapes::Box(World, FVector(800, 1420, 470), FVector(680, 760, 60), FLinearColor(0.35f, 0.05f, 0.02f), false);
	STBShapes::Box(World, FVector(800, 1066, 110), FVector(130, 12, 220), FLinearColor(0.1f, 0.04f, 0.01f), false);
	SpawnLabel(World, FVector(800, 1055, 280), -90.f, TEXT("DAHEIM"), 70.f);
	Solids.Add(FSTBRect{ 450.f, 1030.f, 1150.f, 1800.f });
	Solids.Add(FSTBRect{ -4600.f, -1050.f, -3600.f, 1050.f }); // Werkstatt
	// Der geparkte Bus
	Solids.Add(FSTBRect{ -500.f, 40.f, 500.f, 360.f });

	for (const FTownPerson& Person : Townsfolk)
	{
		const float Facing = Person.Y > 0.f ? -1.f : 1.f;
		// jeder Zweite geht ein Stück weiter vorne, damit sie aneinander vorbeikommen
		FSTBStroll Stroll;
		Stroll.Pos = FVector(Person.X, Person.Y + (TownStroll.Num() % 2) * Facing * 90.f, -5.f);
		Stroll.Target = Person.X;
		Stroll.Wait = FMath::FRandRange(0.f, 6.f);
		TownStroll.Add(Stroll);
		SpawnPuppet(Stroll.Pos, Facing * 90.f, Person.Figure, false);
		TownNames.Add(SpawnLabel(World, FVector(Person.X, Person.Y, 215.f), Facing * 90.f, Figures[Person.Figure].Name, 28.f));
		TownAway.Add(false);
	}
}

// Wer bei dir eingezogen ist, steht nicht mehr auf der Straße
void ASTBGameMode::RefreshPeople()
{
	for (int32 i = 0; i < TownAway.Num() && i < static_cast<int32>(UE_ARRAY_COUNT(Townsfolk)); ++i)
	{
		const FTownPerson& Person = Townsfolk[i];
		const bool bAway = LoveStage >= 3 && LovePartner == Person.Figure;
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

// Die Leute gehen auf ihrem Gehsteig auf und ab. Kommst du näher oder reden sie, bleiben sie stehen.
void ASTBGameMode::MoveTown(float DeltaSeconds)
{
	if (GetWorld()->IsPaused())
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
		// wer dich kommen sieht, winkt (nicht dauernd)
		if (Stroll.Calm <= 0.f && Stroll.Angry <= 0.f && FVector::Dist2D(Player, Pos) < 550.f)
		{
			Stroll.Wave = 2.5f;
			Stroll.Calm = 40.f;
		}
		const bool bNear = FVector::Dist2D(Player, Pos) < 320.f;
		if (Stroll.Angry > 0.f || Stroll.Wave > 0.f)
		{
			Motion = Stroll.Angry > 0.f ? 3 : 2;
			Yaw = static_cast<float>((Player - Pos).Rotation().Yaw);
		}
		else if (bNear || ChatWith == Person.Figure || Speaking == Person.Figure)
		{
			Yaw = static_cast<float>((Player - Pos).Rotation().Yaw); // schaut dich an
		}
		else if (Stroll.Wait > 0.f)
		{
			Stroll.Wait -= DeltaSeconds;
			Yaw = Person.Y > 0.f ? -90.f : 90.f; // zur Straße
		}
		else if (!Puppet->bModel || Puppet->Walk.IsValid()) // ein Modell ohne Gehbewegung würde nur rutschen
		{
			const float Left = Stroll.Target - static_cast<float>(Pos.X);
			const float Step = 100.f * DeltaSeconds;
			if (FMath::Abs(Left) <= Step)
			{
				Stroll.Target = Person.X + FMath::FRandRange(-350.f, 350.f);
				Stroll.Wait = FMath::FRandRange(2.f, 8.f);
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
			// Klotzfiguren heben den Arm: winken seitlich, schimpfen mit der Faust nach vorne
			const float Swing = FMath::Sin(Stroll.Calm * (Motion == 3 ? 18.f : 9.f));
			const FVector ArmAt = Motion == 2 ? FVector(0.f, 40.f + 8.f * Swing, 160.f) : Motion == 3 ? FVector(28.f + 10.f * Swing, 30.f, 140.f) : FVector(0.f, 35.f, 116.f);
			const FRotator Lean(Motion == 3 ? 65.f : 0.f, Yaw, Motion == 2 ? 20.f * Swing : 0.f);
			Arm->SetActorLocationAndRotation(Pos + FRotator(0.f, Yaw, 0.f).RotateVector(ArmAt), Lean);
		}
		if (TownNames.IsValidIndex(i) && TownNames[i].IsValid())
		{
			// das Schild dreht sich zu dir
			TownNames[i]->SetActorLocationAndRotation(FVector(Pos.X, Pos.Y, 215.f), FRotator(0.f, static_cast<float>((Player - Pos).Rotation().Yaw), 0.f));
		}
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
			TownStroll[i].Calm = 60.f; // Beleidigte winken eine Weile nicht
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
	const TArray<FSTBRect> Ground = { FSTBRect{ -4500.f, -2200.f, 13800.f, 14200.f } };
	Walker->SetHome(Ground, Solids);
}

void ASTBGameMode::GoOutside(ASTBWalker* Walker)
{
	bOutside = true;
	bAtPC = false;
	bShop = false;
	bNotebook = false;
	ChatWith = -1;
	GEngine->ClearOnScreenDebugMessages();
	bBuildMenu = false;
	SetTownWalls(Walker);
	Walker->WalkSpeed = bFit || SkillLevel[3] >= 2 ? 620.f : 450.f;
	Walker->SetActorLocationAndRotation(HomeDoor, FRotator(0.f, -125.f, 0.f));
}

void ASTBGameMode::GoInside(APlayerController* PC, ASTBBus* Bus)
{
	// Neu aufstellen wie beim Aufwachen, die gewählte Route bleibt
	const int32 Keep = PlannedRoute;
	EnterRoom(PC, Bus);
	PlannedRoute = Keep;
}

void ASTBGameMode::UpdateSetup(APlayerController* PC)
{
	// Während der Auswahl bleibt die Figur stehen, die Maus ist sichtbar
	SetCursor(PC, true);
	if (ASTBWalker* Walker = HomeWalker.Get())
	{
		Walker->bFrozen = true;
	}
	GEngine->ClearOnScreenDebugMessages();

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
	UE_LOG(LogTemp, Display, TEXT("STB: Auswahl Schritt %d, Antwort %d"), SetupStep, Choice);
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
		GConfig->SetInt(TEXT("SmallTownBoss"), TEXT("Branche"), Branch, GGameUserSettingsIni);
		NewGame();
		// Gleich weiter zum Film; den ersten Punkt vergibt man später mit Umschalt+F
		SetCursor(PC, false);
		GEngine->ClearOnScreenDebugMessages();
		StartFilm(PC);
	}
}

void ASTBGameMode::UpdateTown(APlayerController* PC, ASTBWalker* Walker, ASTBBus* Bus)
{
	const FVector Here = Walker->GetActorLocation();
	const bool bToWork = PlannedRoute >= 0;
	const FVector InnDoor(3600.f, 960.f, 90.f);
	const FVector GarageDoor(10000.f, 960.f, 90.f);
	const FVector Goal = Branch == 1 ? InnDoor : Branch == 2 ? GarageDoor : bToWork ? BusSpot : HomeDoor;
	bHasGoal = true;
	ActiveGoal = Goal;
	ActiveGoalName = Branch == 1 ? TEXT("Wirtshaus") : Branch == 2 ? TEXT("Werkstatt") : bToWork ? TEXT("Bus") : TEXT("Daheim");
	if (Marker)
	{
		Marker->SetActorLocation(FVector(Goal.X, Goal.Y, 900.f));
	}

	// Was ist in Reichweite?
	FString Prompt;
	int32 Person = INDEX_NONE;
	int32 Place = INDEX_NONE;
	const bool bAtBus = FVector::Dist2D(Here, BusSpot) < 600.f;
	if (bAtBus != Bus->IsDoorOpen())
	{
		Bus->ToggleDoor(); // die Tür schwingt auf, wenn du davorstehst
		if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("tuer"), 0.6f); }
	}
	const bool bAtDoor = FVector::Dist2D(Here, HomeDoor) < 220.f;
	for (int32 i = 0; i < static_cast<int32>(UE_ARRAY_COUNT(Townsfolk)); ++i)
	{
		if (!(TownAway.IsValidIndex(i) && TownAway[i]) && TownStroll.IsValidIndex(i) && FVector::Dist2D(Here, TownStroll[i].Pos) < 200.f)
		{
			Person = i;
		}
	}
	for (int32 i = 0; i < static_cast<int32>(UE_ARRAY_COUNT(Places)); ++i)
	{
		if (FVector::Dist2D(Here, FVector(Places[i].X, Places[i].Side * 960.f, 90.f)) < 220.f)
		{
			Place = i;
		}
	}
	// näher an der Ladentür als an der Person? Dann gilt die Tür.
	if (Person != INDEX_NONE && Place != INDEX_NONE && FVector::Dist2D(Here, FVector(Places[Place].X, Places[Place].Side * 960.f, 90.f)) < FVector::Dist2D(Here, TownStroll[Person].Pos))
	{
		Person = INDEX_NONE;
	}
	if (bAtBus)
	{
		Prompt = bToWork ? TEXT("E: einsteigen und die Schicht beginnen") : Branch != 0 ? TEXT("Opas alter Bus. Du hast jetzt ein anderes Geschäft.") : TEXT("Dein Bus. Wähle zuerst daheim am PC eine Route.");
	}
	else if (bAtDoor)
	{
		Prompt = TEXT("E: hineingehen");
	}
	else if (Person != INDEX_NONE)
	{
		Prompt = FString::Printf(TEXT("E: %s anreden"), Figures[Townsfolk[Person].Figure].Name);
	}
	else if (Place != INDEX_NONE)
	{
		Prompt = Place == 1 ? FString(Branch == 1 ? TEXT("E: in dein Wirtshaus") : TEXT("E: ins Wirtshaus (bei Hanni aushelfen)"))
			: Place == 9 ? FString(Branch == 2 ? TEXT("E: in deine Werkstatt") : TEXT("E: in die Werkstatt (beim Toni aushelfen)"))
			: FString::Printf(TEXT("E: %s betreten"), Places[Place].Sign);
	}

	if (ChatWith >= 0)
	{
		UpdateChat(PC, Here);
		return;
	}
	if (UpdateHome(PC, Walker, Here) || UpdateFest(PC, Walker, Here) || UpdatePolice(PC, Walker, Here))
	{
		return;
	}
	SetPrompt(Prompt);

	if (!PC->WasInputKeyJustPressed(EKeys::E))
	{
		return;
	}
	if (bAtBus && bToWork)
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
	auto Box = [World](float X, float Y, float Z, const FVector& Size, const FLinearColor& Color)
	{
		STBShapes::Box(World, RoomAt + FVector(X, Y, Z), Size, Color, false);
	};
	const FLinearColor Wood(0.22f, 0.1f, 0.03f);
	const FLinearColor Wall(0.55f, 0.42f, 0.2f);
	const FLinearColor Black(0.01f, 0.01f, 0.01f);

	Box(-300, 0, 0, FVector(1200, 640, 6), Wood);                                    // Boden
	Box(300, 0, 150, FVector(10, 640, 300), Wall);                                   // Wand vorne
	Box(-300, -320, 150, FVector(1200, 10, 300), Wall);                              // Wand links
	Box(-300, 320, 150, FVector(1200, 10, 300), Wall);                               // Wand rechts
	Box(-900, 0, 150, FVector(10, 640, 300), Wall);                                  // Wand mit Haustür
	// Wand zwischen Kinderzimmer und Küche, mit Durchgang
	Box(-300, -90, 150, FVector(10, 460, 300), Wall);
	Box(-300, 290, 150, FVector(10, 60, 300), Wall);
	Box(-300, 200, 265, FVector(10, 120, 70), Wall);

	// Schreibtisch mit PC
	Box(255, -20, 75, FVector(75, 190, 6), Wood);
	Box(255, -105, 37, FVector(70, 8, 72), Wood);
	Box(255, 65, 37, FVector(70, 8, 72), Wood);
	Box(272, -20, 82, FVector(20, 30, 8), Black);
	Box(275, -20, 112, FVector(6, 82, 54), Black);
	Box(271, -20, 112, FVector(2, 74, 46), FLinearColor(0.05f, 0.35f, 0.8f));        // Bildschirm
	Box(240, -20, 80, FVector(20, 55, 3), Black);                                    // Tastatur
	Box(240, 30, 80, FVector(12, 8, 4), Black);                                      // Maus
	Box(180, -20, 48, FVector(50, 50, 8), FLinearColor(0.3f, 0.02f, 0.02f));         // Sessel
	Box(157, -20, 82, FVector(8, 50, 60), FLinearColor(0.3f, 0.02f, 0.02f));

	// Bett, zu kurz
	Box(110, 240, 28, FVector(240, 130, 40), Wood);
	Box(110, 240, 55, FVector(230, 120, 18), FLinearColor(0.75f, 0.75f, 0.7f));
	Box(70, 238, 68, FVector(150, 126, 10), FLinearColor(0.02f, 0.12f, 0.4f));
	Box(195, 240, 72, FVector(40, 80, 16), FLinearColor(0.8f, 0.8f, 0.8f));
	// Teddy
	Box(160, 215, 85, FVector(18, 22, 24), FLinearColor(0.35f, 0.17f, 0.05f));
	Box(160, 215, 105, FVector(16, 18, 16), FLinearColor(0.35f, 0.17f, 0.05f));

	// Poster, Fenster, Regal
	Box(293, -200, 175, FVector(3, 90, 120), FLinearColor(0.6f, 0.03f, 0.03f));
	Box(291, -200, 180, FVector(2, 55, 35), FLinearColor(0.9f, 0.7f, 0.0f));
	Box(293, 130, 175, FVector(3, 130, 100), Wood);
	Box(291, 130, 175, FVector(2, 116, 86), FLinearColor(0.35f, 0.6f, 0.9f));
	Box(290, 130, 175, FVector(2, 6, 86), Wood);
	Box(150, -300, 170, FVector(150, 30, 6), Wood);
	Box(110, -300, 190, FVector(14, 20, 34), FLinearColor(0.05f, 0.3f, 0.08f));
	Box(130, -300, 188, FVector(12, 20, 30), FLinearColor(0.4f, 0.05f, 0.3f));
	Box(185, -300, 185, FVector(40, 22, 24), FLinearColor(0.9f, 0.5f, 0.0f));       // Modellbus

	// Küche und Wohnzimmer
	const FLinearColor White(0.75f, 0.75f, 0.72f);
	const FLinearColor Red(0.35f, 0.03f, 0.02f);
	Box(-600, -60, 76, FVector(160, 110, 8), Wood);                                  // Esstisch
	for (const float LegX : { -670.f, -530.f })
	{
		Box(LegX, -105, 38, FVector(10, 10, 72), Wood);
		Box(LegX, -15, 38, FVector(10, 10, 72), Wood);
	}
	Box(-600, -60, 84, FVector(34, 34, 8), White);                                   // Schüssel
	Box(-625, -290, 45, FVector(350, 55, 90), White);                                // Küchenzeile
	Box(-560, -290, 93, FVector(80, 45, 6), Black);                                  // Herd
	Box(-560, -290, 108, FVector(34, 34, 24), Red);                                  // Topf
	Box(-850, -270, 90, FVector(70, 70, 180), White);                                // Kühlschrank
	Box(-790, 230, 30, FVector(110, 110, 50), Red);                                  // Papas Sessel
	Box(-840, 230, 80, FVector(20, 110, 70), Red);
	Box(-893, 0, 108, FVector(6, 110, 210), FLinearColor(0.1f, 0.04f, 0.01f));       // Haustür
	Box(-888, 40, 105, FVector(6, 10, 10), FLinearColor(0.8f, 0.6f, 0.1f));

	// Mama und Papa
	SpawnPuppet(RoomAt + FVector(-520.f, -200.f, -3.f), 180.f, Monika, false);
	SpawnPuppet(RoomAt + FVector(-730.f, 230.f, -3.f), 0.f, Josef, false);

	// Zeiger über der nächsten Haltestelle
	Marker = STBShapes::Box(World, FVector(0.f, 0.f, -500.f), FVector(70, 70, 900), FLinearColor(0.05f, 0.9f, 0.3f), false);
}

// Alles im Bus auf Anfang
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
	Bus->TowTo(FVector(0.f, 200.f, 155.f), 0.f);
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
	for (int32 i = 0; i < Lights.Num(); ++i)
	{
		if (ADirectionalLight* Light = Lights[i].Get())
		{
			Light->GetLightComponent()->SetIntensity(i == 0 ? (bNight ? 0.6f : 10.f) : (bNight ? 0.25f : 2.f));
			Light->GetLightComponent()->SetLightColor(bNight ? FLinearColor(0.35f, 0.45f, 1.0f) : FLinearColor::White);
		}
	}
	Bus->SetNight(bNight);
}

void ASTBGameMode::EnterRoom(APlayerController* PC, ASTBBus* Bus)
{
	bShop = false;
	bNotebook = false;
	bBuildMenu = false;
	bJail = false;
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
		Audio->Stop(ASTBAudio::Chat2);
		Audio->Stop(ASTBAudio::Goat);
		Audio->Say(Monika, Figures[Monika].Talk[3]); // "Hast du was gegessen?"
	}
	Station = 0;
	if (Marker)
	{
		Marker->SetActorLocation(FVector(0.f, 0.f, -500.f));
	}
	GEngine->ClearOnScreenDebugMessages();

	// Du stehst im Kinderzimmer und kannst herumgehen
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
	auto Rect = [](float X0, float Y0, float X1, float Y1)
	{
		const float Ox = static_cast<float>(RoomAt.X);
		const float Oy = static_cast<float>(RoomAt.Y);
		return FSTBRect{ Ox + X0, Oy + Y0, Ox + X1, Oy + Y1 };
	};
	const TArray<FSTBRect> Floor = { Rect(-280, -295, 275, 295), Rect(-340, 160, -260, 240), Rect(-870, -295, -320, 295) };
	const TArray<FSTBRect> Furniture = {
		Rect(195, -130, 300, 90),    // Schreibtisch
		Rect(-25, 160, 245, 300),    // Bett
		Rect(-700, -135, -500, 15),  // Esstisch
		Rect(-820, -300, -430, -240),// Küchenzeile
		Rect(-900, -300, -790, -215),// Kühlschrank
		Rect(-870, 150, -690, 300),  // Sessel mit Papa
		Rect(-550, -235, -490, -165) // Mama
	};
	Walker->SetHome(Floor, Furniture);
}

void ASTBGameMode::StartShift(int32 NewRoute, APlayerController* PC, ASTBBus* Bus)
{
	Route = FMath::Clamp(NewRoute, 0, RouteCount - 1);
	Progress = 0;
	DayRides = 0;
	ShiftSeconds = 0.f;
	EndArmed = 0.f;
	bNightOverride = false;
	Phase = 1;
	Excused = 0.f;
	OnTime = 0;
	// Fahrplan aus den Wegen entlang der Straßen berechnen (Bergstrecke hat strammeren Takt)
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
	// Am ersten Tag kommt die Panne früh, sonst zufällig oder gar nicht.
	NextBreakdown = Bus->GetDrivenDistance() + (Day == 1 ? 20000.f : FMath::FRandRange(30000.f, 160000.f));
	// Ein gepflegter Bus bleibt nicht liegen, ein vergammelter fast sicher.
	if (Day != 1 && BusHealth > (Craft(0, 2) ? 30 : 60))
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
		Bus->ToggleDoor(); // Tür zu, sonst fährt der Bus nicht
	}
	PC->Possess(Bus);
	Bus->SetDriverView(true); // wie im Bus-Simulator am Steuer, C wechselt die Sicht
	if (HomeWalker.IsValid())
	{
		HomeWalker->Destroy();
	}
	HomeWalker = nullptr;
	GEngine->ClearOnScreenDebugMessages();
	SetNightTime(Routes[Route].StartHour >= 20, Bus);

	// Besonderheiten der neuen Routen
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

	Tell(FString::Printf(TEXT("%s: Fahr die Halte der Reihe nach und halte den Fahrplan ein. Der grüne Turm zeigt den nächsten."), Routes[Route].Name), FColor::Green);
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
	AddXP(Route == 3 ? 15 : 10); // jeder Halt (Bergstrecke gibt mehr Erfahrung)
	if (Late <= 0.f)
	{
		// Pünktlich: jeder im Bus gibt 2 Euro (Zeltfest-Shuttle: +1 Euro Festzuschlag)
		++OnTime;
		AddXP(5); // pünktlich gibt extra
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

	// Z schaltet Tag und Nacht zum Ausprobieren um.
	if (PC->WasInputKeyJustPressed(EKeys::Z))
	{
		bNightOverride = !bNightOverride;
	}
	const bool bWantNight = (Hour >= 20 || Hour < 6) != bNightOverride;
	if (bWantNight != bNight)
	{
		SetNightTime(bWantNight, Bus);
	}

	FString Next = TEXT("Alle Halte geschafft. Bleib stehen und drück ENTER für Feierabend.");
	FColor Color = FColor::Green;
	if (Progress < Today.Count)
	{
		const FSTBStop& Stop = Stops[Today.Stops[Progress]];
		bHasGoal = true;
		ActiveGoal = Stop.Location;
		ActiveGoalName = Stop.Name;
		if (Marker)
		{
			Marker->SetActorLocation(Stop.Location + (Today.Stops[Progress] % 2 == 0 ? FVector(0.f, 750.f, 900.f) : FVector(750.f, 0.f, 900.f)));
		}
		const FVector Local = Bus->GetActorTransform().InverseTransformPosition(Stop.Location);
		const TCHAR* Way = Local.X < -600.f ? TEXT("hinter dir") : Local.Y > FMath::Abs(Local.X) * 0.4f ? TEXT("rechts") : Local.Y < -FMath::Abs(Local.X) * 0.4f ? TEXT("links") : TEXT("geradeaus");
		const float Left = Timetable.IsValidIndex(Progress) ? Timetable[Progress] + Excused - ShiftSeconds : 0.f;
		const FString Due = ClockText(Timetable.IsValidIndex(Progress) ? Timetable[Progress] + Excused : 0.f);
		const int32 Gap = FMath::RoundToInt(FMath::Abs(Left) * MinutesPerSecond);
		Color = Left < 0.f ? FColor::Red : Left < 8.f ? FColor::Yellow : FColor::Green;
		Next = FString::Printf(TEXT("Nächster Halt: %s, %d m %s.  Plan %s, %s %d min  (%d von %d geschafft)"), *Stop.Name, FMath::RoundToInt(static_cast<float>(FVector::Dist2D(Bus->GetActorLocation(), Stop.Location)) / 100.f), Way, *Due, Left < 0.f ? TEXT("zu spät seit") : TEXT("noch"), Gap, Progress, Today.Count);
	}
	else if (Marker)
	{
		Marker->SetActorLocation(FVector(0.f, 0.f, -500.f));
	}
	GEngine->AddOnScreenDebugMessage(8, 0.f, Color, FString::Printf(TEXT("Tag %d, %02d:%02d Uhr.  %s"), Day, Hour, Minutes % 60, *Next));

	// ENTER: Feierabend. Vor dem letzten Halt nur nach zweimal Drücken.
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
	const int32 Tickets = DayTrade(DayRides * 30); // jeder Fahrgast steht für viele über den ganzen Tag
	BusHealth = FMath::Max(0, BusHealth - (DayEvent == 4 ? 25 : 15) / (Craft(0, 1) ? 2 : 1));
	const int32 Cleaning = 20 * Piles.Num(); // nicht geputzt: Reinigung
	const int32 Cash = Money - Cleaning;     // Kassa samt Trinkgeld, abzüglich Ersatzteile und Strafen
	const int32 Punctual = 200 * OnTime / Today.Count;
	const int32 Income = Contract + Tickets + Cash + Punctual;
	const int32 Diesel = Craft(0, 4) ? 75 : 150;
	const int32 Fixed = SkillLevel[2] >= 4 ? 190 : 250;
	const int32 Taxes = FMath::Max(0, Income) / (SkillLevel[3] >= 4 ? 20 : 10);
	const int32 Profit = Income - Diesel - Fixed - Taxes + DayBonus();
	Account += Profit;
	AddXP(30); // Tag geschafft
	if (Route == 3 && Progress >= Today.Count)
	{
		AddRuf(2); // Bergstrecke komplett gemeistert
	}
	LastProfit = Profit;
	const FString Dirt = Cleaning > 0 ? FString::Printf(TEXT("\n(Darin Reinigung wegen der Goaß: -%d Euro)"), Cleaning) : FString();

	Report = FString::Printf(TEXT("FEIERABEND, Tag %d (%s)\n\nGemeindeauftrag (%d von %d Halten):  %d Euro\nFahrkarten den Tag über:  %d Euro\nPünktlichkeit (%d von %d):  %d Euro\nKassa und Trinkgeld:  %d Euro\nDiesel:  -%d Euro\nAushilfe und Fixkosten:  -%d Euro\nAbgaben (vereinfacht):  -%d Euro\n\nHeute verdient:  %d Euro"),
		Day, Today.Name, FMath::Min(Progress, Today.Count), Today.Count, Contract, Tickets, OnTime, Today.Count, Punctual, Cash, Diesel, Fixed, Taxes, Profit);

	Report += Dirt;
	if (DayBonus() > 0)
	{
		Report += FString::Printf(TEXT("\nDazu durch deine Fähigkeiten:  %d Euro"), DayBonus());
	}
	Report += FString::Printf(TEXT("\nZustand vom Bus: %d %%"), BusHealth);

	FinishDay(PC, Bus);
}

// Samstag, Kontostand, speichern, heimgehen: für Bus und Wirtshaus gleich
void ASTBGameMode::FinishDay(APlayerController* PC, ASTBBus* Bus)
{
	SeasonProfit += FMath::Max(0, LastProfit); // fürs Finanzamt
	SaveWorld();

	// Samstag: Kostgeld und Bankrate
	if (Day % 6 == 0)
	{
		const int32 Week = Day / 6;
		const int32 Allowance = FMath::Min(50, FMath::Max(0, Account));
		Account -= Allowance;
		int32 Due = FMath::Min(Debt, Arrears + WeekDue(Week));
		if (Week == 24 && Debt > 0)
		{
			// Zahltag: Die Stadt hilft, wenn der Ruf passt.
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
		// Herbstfrist: bis Ende Woche 4 müssen 5.000 Euro bei der Bank sein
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
	RollDayEvent();
	SaveGame();
	EnterRoom(PC, Bus);
	Phase = 2;
}

void ASTBGameMode::UpdateRoom(float DeltaSeconds, APlayerController* PC, ASTBBus* Bus)
{
	HudPrompt.Reset();
	bHasGoal = false;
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
			GEngine->ClearOnScreenDebugMessages();
			OpenMorning();
		}
		return;
	}
	if (Phase == 4 || Phase == 5)
	{
		UpdateMorning(PC);
		return;
	}

	// Was ist vor mir?
	const FVector Here = Walker->GetActorLocation() - RoomAt;
	const FVector Forward = Walker->GetActorForwardVector();
	const FVector2D Spots[] = { FVector2D(240.f, -20.f), FVector2D(-520.f, -200.f), FVector2D(-730.f, 230.f), FVector2D(110.f, 200.f), FVector2D(-890.f, 0.f) };
	const TCHAR* Prompts[] = { TEXT("E: an den PC (Route & Notizbuch)"), TEXT("E: mit Mama reden"), TEXT("E: mit Papa reden"), TEXT("E: ins Bett (nachdenken)"), TEXT("E: Haustür") };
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
	if (bAtPC && Target != 0)
	{
		bAtPC = false; // weggegangen
		bShop = false;
		bNotebook = false;
		SetCursor(PC, false);
		Walker->bNoLook = false;
		GEngine->ClearOnScreenDebugMessages();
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
			// Prüfen, ob schon mindestens 5 Einträge entschlüsselt wurden -> einmaliger Bonus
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

		if (PC->WasInputKeyJustPressed(EKeys::E) || Code == ASTBHud::PCButton + 8)
		{
			bAtPC = false;
			SetCursor(PC, false);
			Walker->bNoLook = false;
			GEngine->ClearOnScreenDebugMessages();
			return;
		}
		if (PC->WasInputKeyJustPressed(EKeys::N) || Code == ASTBHud::PCButton + 7)
		{
			bNotebook = true;
			return;
		}
		if (Branch == 0 && (PC->WasInputKeyJustPressed(EKeys::Seven) || Code == ASTBHud::PCButton + 6))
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
		if (Branch == 0 && (PC->WasInputKeyJustPressed(EKeys::Six) || Code == ASTBHud::PCButton + 5))
		{
			bShop = true;
			return;
		}
		int32 Choice = PC->WasInputKeyJustPressed(EKeys::One) ? 0 : PC->WasInputKeyJustPressed(EKeys::Two) ? 1 : PC->WasInputKeyJustPressed(EKeys::Three) ? 2 : PC->WasInputKeyJustPressed(EKeys::Four) ? 3 : PC->WasInputKeyJustPressed(EKeys::Five) ? 4 : -1;
		if (Code >= ASTBHud::PCButton && Code < ASTBHud::PCButton + RouteCount)
		{
			Choice = Code - ASTBHud::PCButton;
		}
		if (Branch == 0 && Choice >= 0 && Choice < RouteCount)
		{
			PlannedRoute = Choice;
			bAtPC = false;
			SetCursor(PC, false);
			Walker->bNoLook = false;
			GEngine->ClearOnScreenDebugMessages();
			Tell(FString::Printf(TEXT("%s gewählt. Geh durch die Haustür zum Bus."), Routes[Choice].Name), FColor::Green);
		}
		return;
	}

	// Besuch an der Haustür: zuerst aufmachen, dann entscheiden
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
		SetCursor(PC, true);
		Walker->bNoLook = true;
		GEngine->ClearOnScreenDebugMessages();
	}
	else if (Target == 1 || Target == 2)
	{
		StartChat(Target == 1 ? Monika : Josef, RoomAt + FVector(Spots[Target].X, Spots[Target].Y, 90.f));
	}
	else if (Target == 3)
	{
		Tell(Story(StoryId, Day), FColor::Cyan);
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
