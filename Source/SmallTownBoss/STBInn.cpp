// Das Wirtshaus: Wochenmenü, ausschenken, kochen, servieren, kassieren, Stammtisch, Raufbolde.
// Dazu die Figuren aus Klötzen, deren Mund sich beim Sprechen bewegt.
#include "STBGameMode.h"
#include "STBAudio.h"
#include "STBDialog.h"
#include "STBHud.h"
#include "STBLines.h"
#include "STBShapes.h"
#include "STBWalker.h"
#include "Components/PointLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/Engine.h"
#include "Engine/PointLight.h"
#include "Engine/TextRenderActor.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Misc/ConfigCacheIni.h"

using namespace STBLines;

namespace
{
	const FVector InnAt(-7000.f, 7000.f, 0.f);
	const FVector2D TableAt[3] = { FVector2D(-60.f, -250.f), FVector2D(-60.f, 250.f), FVector2D(-360.f, 260.f) };
	const FVector2D RoundAt(-350.f, -270.f);     // Stammtisch
	const FVector2D TapAt(270.f, -230.f);        // Schank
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
	if (!bSitting && SpawnModel(Puppet, Base, Yaw, Figure))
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

void ASTBGameMode::BuildInn()
{
	bInnBuilt = true;
	UWorld* World = GetWorld();
	auto Box = [World](float X, float Y, float Z, const FVector& Size, const FLinearColor& Color)
	{
		STBShapes::Box(World, InnAt + FVector(X, Y, Z), Size, Color, false);
	};
	const FLinearColor Wood(0.22f, 0.1f, 0.03f);
	const FLinearColor DarkWood(0.08f, 0.03f, 0.01f);
	const FLinearColor Wall(0.6f, 0.48f, 0.26f);
	const FLinearColor Green(0.03f, 0.14f, 0.06f);
	const FLinearColor Steel(0.3f, 0.32f, 0.35f);
	const FLinearColor White(0.75f, 0.75f, 0.72f);

	// Gemütliche Tavern-Legends-Wirtshausstube: Eichendielen, handverputzte Wände, Holz-Deckenbalken & warmes Kronleuchter-Licht!
	const TCHAR* MatHolz = TEXT("/Game/Umgebung/M_STBHolz.M_STBHolz");
	const TCHAR* MatWand = TEXT("/Game/Umgebung/M_STBWand.M_STBWand");
	STBShapes::ApplyMaterial(STBShapes::Box(World, InnAt + FVector(-100, 0, 0), FVector(1020, 1020, 6), Wood, false), MatHolz);
	Box(-100, 0, 322, FVector(1030, 1030, 8), FLinearColor(0.86f, 0.80f, 0.68f));
	for (const float BX : { -420.f, -180.f, 60.f, 300.f })
	{
		STBShapes::ApplyMaterial(STBShapes::Box(World, InnAt + FVector(BX, 0, 308), FVector(22, 1010, 22), DarkWood, false), MatHolz);
	}
	for (const FVector& Lp : { FVector(-220.f, -200.f, 285.f), FVector(-220.f, 200.f, 285.f), FVector(210.f, 0.f, 285.f) })
	{
		if (APointLight* L = World->SpawnActor<APointLight>(InnAt + Lp, FRotator::ZeroRotator))
		{
			L->PointLightComponent->SetMobility(EComponentMobility::Movable);
			L->PointLightComponent->SetIntensity(6800.f);
			L->PointLightComponent->SetAttenuationRadius(1350.f);
			L->PointLightComponent->SetLightColor(FLinearColor(1.0f, 0.88f, 0.66f));
			L->PointLightComponent->SetCastShadows(false);
		}
		Box(Lp.X, Lp.Y, 314.f, FVector(60, 60, 10), FLinearColor(1.0f, 0.90f, 0.55f));
	}
	for (const TPair<FVector, FVector>& IW : {
		TPair<FVector, FVector>(FVector( 405,    0, 160), FVector(10, 1020, 320)),
		TPair<FVector, FVector>(FVector(-100, -505, 160), FVector(1020, 10, 320)),
		TPair<FVector, FVector>(FVector(-100,  505, 160), FVector(1020, 10, 320)),
		TPair<FVector, FVector>(FVector(-605,    0, 160), FVector(10, 1020, 320)) })
	{
		STBShapes::ApplyMaterial(STBShapes::Box(World, InnAt + IW.Key, IW.Value, Wall, false), MatWand);
	}
	// Holzvertäfelung
	STBShapes::ApplyMaterial(STBShapes::Box(World, InnAt + FVector(-100, -498, 60), FVector(1000, 6, 120), DarkWood, false), MatHolz);
	STBShapes::ApplyMaterial(STBShapes::Box(World, InnAt + FVector(-100,  498, 60), FVector(1000, 6, 120), DarkWood, false), MatHolz);
	Box(-597, 0, 110, FVector(6, 120, 220), DarkWood);              // Tür
	Box(-593, 40, 105, FVector(6, 10, 10), FLinearColor(0.8f, 0.6f, 0.1f));

	// Schank mit Zapfhahn und Flaschenregal
	Box(270, -240, 52, FVector(75, 470, 100), DarkWood);
	Box(270, -240, 107, FVector(95, 490, 10), Wood);
	Box(265, -230, 140, FVector(14, 14, 56), Steel);
	Box(245, -230, 160, FVector(30, 8, 8), Steel);
	Box(245, -330, 124, FVector(16, 16, 26), FLinearColor(0.85f, 0.55f, 0.02f));
	Box(245, -330, 141, FVector(18, 18, 8), White);
	Box(395, -250, 175, FVector(14, 420, 8), Wood);
	for (int32 i = 0; i < 9; ++i)
	{
		Box(392, -430 + i * 45.f, 200, FVector(12, 14, 40), i % 3 == 0 ? Green : i % 3 == 1 ? FLinearColor(0.35f, 0.03f, 0.02f) : FLinearColor(0.6f, 0.35f, 0.02f));
	}
	// Küche: Herd mit zwei Pfannen
	Box(270, 285, 52, FVector(75, 390, 100), White);
	Box(270, 290, 107, FVector(70, 180, 8), DarkWood);
	Box(270, 250, 118, FVector(44, 44, 12), Steel);
	Box(270, 335, 118, FVector(44, 44, 12), Steel);
	Box(390, 290, 250, FVector(30, 200, 40), Steel);

	// Tische, Sessel
	auto Table = [&Box, &Wood, &DarkWood, &White](float X, float Y, float Size, const FLinearColor& Cloth)
	{
		Box(X, Y, 74, FVector(Size, Size, 8), Wood);
		Box(X, Y, 37, FVector(16, 16, 68), DarkWood);
		Box(X, Y, 79, FVector(Size * 0.6f, Size * 0.6f, 2), Cloth);
		Box(X + 14, Y - 14, 90, FVector(10, 10, 22), White);
	};
	for (const FVector2D& At : TableAt)
	{
		Table(At.X, At.Y, 100.f, FLinearColor(0.45f, 0.04f, 0.03f));
		Box(At.X + 72, At.Y, 40, FVector(44, 44, 8), DarkWood);
		Box(At.X + 94, At.Y, 80, FVector(8, 44, 80), DarkWood);
	}
	Table(RoundAt.X, RoundAt.Y, 150.f, Green);
	InnLabel(World, OnFloor(RoundAt, 118.f), TEXT("STAMMTISCH"), 22.f);
	SpawnPuppet(OnFloor(RoundAt + FVector2D(100.f, 0.f), -3.f), 180.f, Regulars[0], true);
	SpawnPuppet(OnFloor(RoundAt + FVector2D(0.f, -100.f), -3.f), 90.f, Regulars[1], true);
	SpawnPuppet(OnFloor(RoundAt + FVector2D(0.f, 100.f), -3.f), -90.f, Regulars[2], true);
	InnLabel(World, OnFloor(RoundAt + FVector2D(100.f, 0.f), 190.f), Figures[Regulars[0]].Name, 22.f);
	InnLabel(World, OnFloor(RoundAt + FVector2D(0.f, -100.f), 190.f), Figures[Regulars[1]].Name, 22.f);
	InnLabel(World, OnFloor(RoundAt + FVector2D(0.f, 100.f), 190.f), Figures[Regulars[2]].Name, 22.f);

	// Wirtin hinter der Theke
	SpawnPuppet(OnFloor(FVector2D(350.f, 40.f), 0.f), 180.f, Hanni, false);
	InnLabel(World, OnFloor(FVector2D(350.f, 40.f), 225.f), Figures[Hanni].Name, 24.f);
	InnLabel(World, OnFloor(FVector2D(260.f, -230.f), 210.f), TEXT("SCHANK"), 36.f);
	InnLabel(World, OnFloor(FVector2D(260.f, 290.f), 210.f), TEXT("KÜCHE"), 36.f);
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
	bInn = false;
	bInnOpen = false;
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
		RemovePuppet(Tables[Index].Figure, OnFloor(TableAt[Index] + FVector2D(72.f, 0.f), 130.f));
	}
	Tables[Index] = FSTBTable();
	if (PayTable == Index)
	{
		PayTable = -1;
		Till.bOpen = false;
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

void ASTBGameMode::StartInnShift()
{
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
	InnSingTime = 15.f;
	GEngine->ClearOnScreenDebugMessages();
	Tell(FString::Printf(TEXT("Aufgesperrt! %s. Heute kommen etwa %d Gäste."), WeekMenus[WeekMenuId].Name, GuestsTotal), FColor::Green);
}

// ------------------------------------------------------------------ Tische

void ASTBGameMode::UpdateTables(float DeltaSeconds, APlayerController* PC)
{
	// Neuer Gast auf einen freien Tisch
	NextGuest -= DeltaSeconds;
	if (NextGuest <= 0.f && GuestsCome < GuestsTotal)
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
			const FVector2D Seat = TableAt[i] + FVector2D(72.f, 0.f);
			SpawnPuppet(OnFloor(Seat, -3.f), 180.f, Figure, true);
			Puppets.Last().Label = InnLabel(GetWorld(), OnFloor(Seat, 190.f), Figures[Figure].Name, 24.f);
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
		// "Geduldige Gäste": beim Warten läuft die Zeit langsamer
		const bool bWaits = T.State == 1 || T.State == 2 || T.State == 4;
		T.Left -= DeltaSeconds * (bWaits && ((OwnedBranches & 2) != 0) && SkillLevel[2] >= 2 ? 0.7f : 1.f);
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
		AddXP(8); // Gast bedient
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
	const FVector2D Spots[] = { TableAt[0], TableAt[1], TableAt[2], TapAt, StoveAt, RoundAt, HostAt, ExitAt };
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

		// Sänger Franzi singt regelmäßig am Stammtisch und hebt die Stimmung der Gäste!
		InnSingTime -= DeltaSeconds;
		if (InnSingTime <= 0.f && ChatWith < 0)
		{
			InnSingTime = 26.f;
			static const TCHAR* const InnSongs[] = {
				TEXT("♪ Ein Prosit, ein Prosit der Gemütlichkeit in Bad Radau! ♪"),
				TEXT("♪ Schnitzel, Gulasch, frisches Bier — beim Wirten da bleiben wir! ♪"),
				TEXT("♪ Hanni zapft das Beste ein, da muss der Franzi lustig sein! ♪"),
				TEXT("♪ Hoch die Krüge, alle Mann, heute fangt die Gaudi an! ♪"),
			};
			if (Audio) { Audio->Play(ASTBAudio::Chat1, TEXT("franzi_lied"), 0.42f); }
			ShowSubtitle(Franzi, InnSongs[FranziSongIndex++ % 4], 5.5f);
			for (FSTBTable& T : Tables)
			{
				if (T.State == 1 || T.State == 2 || T.State == 4)
				{
					T.Left += 6.f; // Gäste warten durch die Musik länger
				}
			}
			Money += 2; // Musik-Spende in die Kassa
		}

		// Am Stammtisch wird geredet
		BanterTime -= DeltaSeconds;
		if (BanterTime <= 0.f && ChatWith < 0 && Audio && !Audio->IsSpeaking())
		{
			BanterTime = 22.f;
			const int32 Who = Regulars[BanterNext % 3];
			const int32 Line = BanterNext / 3;
			++BanterNext;
			if (FVector::Dist2D(Walker->GetActorLocation(), OnFloor(RoundAt, 90.f)) < 600.f)
			{
				GuestSays(Who, Gossip[Who].Lines[Line % Gossip[Who].Num]);
			}
		}

		// Tafel: was ist offen?
		FString Carry;
		for (const int32 Item : Tray)
		{
			Carry += Carry.IsEmpty() ? TEXT("") : TEXT(" und ");
			Carry += ItemName(Item, WeekMenuId);
		}
		GEngine->AddOnScreenDebugMessage(1, 0.f, FColor::Yellow, FString::Printf(TEXT("Wirtshaus, Tag %d.  Gäste %d von %d, zufrieden %d, verloren %d.  Kassa %d Euro, Ruf %d.  Tablett: %s"), Day, GuestsCome, GuestsTotal, GuestsServed, GuestsLost, Money, Ruf, Carry.IsEmpty() ? TEXT("leer") : *Carry));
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
	if (bInnOpen)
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
		Prompt = T.State == 1 ? TEXT("E: Bestellung aufnehmen") : T.State == 2 ? TEXT("E: servieren") : T.State == 4 ? TEXT("E: kassieren (dann mit der Maus)") : T.State == 5 ? TEXT("E E E: am Kragen packen und hinauswerfen") : TEXT("");
	}
	else if (Target == 5)
	{
		Prompt = bInnOpen && RoundOrder >= 0 && Tray.Contains(RoundOrder) ? TEXT("E: Stammtisch bedienen") : TEXT("E: zum Stammtisch setzen und reden");
	}
	else if (Target == 6)
	{
		Prompt = TEXT("E: mit Hanni reden");
	}
	else if (Target == 7)
	{
		Prompt = bInnOpen ? TEXT("Erst zusperren: zweimal ENTER.") : TEXT("E: hinausgehen");
	}
	SetPrompt(Prompt);
	if (Target == INDEX_NONE || !PC->WasInputKeyJustPressed(EKeys::E))
	{
		return;
	}

	if (Target < 3 && bInnOpen)
	{
		FSTBTable& T = Tables[Target];
		if (T.State == 1)
		{
			T.State = 2;
			T.Left = (T.Order < 3 ? 60.f : 80.f) + ((Goods & 2) != 0 ? 20.f : 0.f);
			GuestSays(T.Figure, Greet[T.Figure].Lines[FMath::RandRange(0, Greet[T.Figure].Num - 1)]);
			Tell(FString::Printf(TEXT("Tisch %d bestellt: %s"), Target + 1, ItemName(T.Order, WeekMenuId)), FColor::Yellow);
		}
		else if (T.State == 2)
		{
			if (!Tray.Contains(T.Order))
			{
				Tell(FString::Printf(TEXT("Am Tablett fehlt: %s"), ItemName(T.Order, WeekMenuId)), FColor::Yellow);
				return;
			}
			Tray.RemoveSingle(T.Order);
			T.Price += T.Order < 3 ? DrinkPrice[T.Order] : WeekMenus[WeekMenuId].Price[T.Order - 3];
			T.State = 3;
			T.Left = FMath::FRandRange(8.f, 14.f);
			GuestSays(T.Figure, Figures[T.Figure].Happy[FMath::RandRange(0, 1)]);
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
	else if (Target == 7 && !bInnOpen)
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
