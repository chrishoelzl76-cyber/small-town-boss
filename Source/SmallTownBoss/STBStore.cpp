// Die Läden, Bank & Autohaus Mario: hineingehen, im HUD einkaufen & reden.
#include "STBGameMode.h"
#include "STBAudio.h"
#include "STBBus.h"
#include "STBHud.h"
#include "STBLines.h"
#include "STBShapes.h"
#include "STBWalker.h"
#include "Components/TextRenderComponent.h"
#include "Engine/Engine.h"
#include "Engine/TextRenderActor.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Misc/ConfigCacheIni.h"

using namespace STBLines;

namespace
{
	enum EEffect { Nothing, Fit, Mum, Dad, Look, Scratch, Stove, Chairs, Tap, PayDebt, SaveDeposit, SaveWithdraw, TakeLoan, BuyModernBus, OverhaulBus, CabrioRide, BuyCarAuto, BuyCarVan, BuyCarTractor, BuyCarLimo };

	struct FWare
	{
		const TCHAR* Name;
		int32 Price; // Euro
		EEffect Effect;
		const TCHAR* Note;
	};

	struct FShop
	{
		const TCHAR* Name;
		int32 Keeper;
		float DoorX;
		float DoorY;
		float ExitYaw;
		FLinearColor Color;
		int32 Count;
		FWare Wares[6];
	};

	// Reihenfolge wie die Schilder in der Stadt (Platz 1 = Wirtshaus, Platz 9 = Werkstatt, Platz 10 = Autohaus Mario)
	const FShop Shops[] =
	{
		{ TEXT("Bäckerei"), Leni, 5480.f, 5650.f, 0.f, FLinearColor(0.8f, 0.45f, 0.1f), 3, {
			{ TEXT("Kipferl"), 2, Fit, TEXT("heute schneller zu Fuß") },
			{ TEXT("Häferlkaffee"), 3, Fit, TEXT("heute schneller zu Fuß") },
			{ TEXT("Torte für Mama"), 18, Mum, TEXT("Mama mag dich mehr") } } },
		{ TEXT("Wirtshaus"), Hanni, 5480.f, 3250.f, 0.f, FLinearColor::White, 0, {} },
		{ TEXT("Raiffeisen-Bank Bad Radau"), Pichler, 11620.f, 6200.f, 180.f, FLinearColor(0.02f, 0.1f, 0.4f), 5, {
			{ TEXT("Sondertilgung: 500 Euro zurückzahlen"), 500, PayDebt, TEXT("Restschuld direkt senken, Ruf +1") },
			{ TEXT("Große Sondertilgung: 2.500 Euro"), 2500, PayDebt, TEXT("oder komplette Restschuld tilgen, Ruf +3") },
			{ TEXT("Sparbuch: 1.000 Euro einzahlen"), 1000, SaveDeposit, TEXT("3 % Zinsen jeden Samstag") },
			{ TEXT("Sparbuch: Guthaben abheben"), 0, SaveWithdraw, TEXT("Sparbuch komplett aufs Konto auszahlen") },
			{ TEXT("Überbrückungskredit (+1.000 € bar)"), 0, TakeLoan, TEXT("Schuld +1.150 €, ab Ruf 35, 1x pro Woche") } } },
		{ TEXT("Trafik"), Gerti, 6200.f, 7320.f, -90.f, FLinearColor(0.05f, 0.3f, 0.08f), 2, {
			{ TEXT("Rubbellos"), 3, Scratch, TEXT("vielleicht gewinnst du") },
			{ TEXT("Große Lose, zehn Stück"), 30, Scratch, TEXT("zehnmal Glück") } } },
		{ TEXT("Friseur"), Nicole, 3600.f, -880.f, 90.f, FLinearColor(0.6f, 0.05f, 0.3f), 2, {
			{ TEXT("Haarschnitt"), 22, Look, TEXT("Ruf +3, einmal am Tag") },
			{ TEXT("Das volle Programm"), 60, Look, TEXT("Ruf +6, einmal am Tag") } } },
		{ TEXT("Imbiss"), Mehmet, 7350.f, 2380.f, 90.f, FLinearColor(0.7f, 0.1f, 0.02f), 2, {
			{ TEXT("Leberkässemmel"), 5, Fit, TEXT("heute schneller zu Fuß") },
			{ TEXT("Kebab mit allem"), 8, Fit, TEXT("heute schneller zu Fuß") } } },
		{ TEXT("Lebensmittel"), Alex, 11920.f, 4100.f, 180.f, FLinearColor(0.02f, 0.25f, 0.2f), 3, {
			{ TEXT("Jause"), 6, Fit, TEXT("heute schneller zu Fuß") },
			{ TEXT("Blumen für Mama"), 12, Mum, TEXT("Mama mag dich mehr") },
			{ TEXT("Speck für Papa"), 10, Dad, TEXT("Papa mag dich mehr") } } },
		{ TEXT("Baumarkt"), Ferdl, 24200.f, 16860.f, -90.f, FLinearColor(0.7f, 0.3f, 0.0f), 3, {
			{ TEXT("Großer Herd fürs Wirtshaus"), 400, Stove, TEXT("kocht ein Drittel schneller") },
			{ TEXT("Gepolsterte Sessel"), 300, Chairs, TEXT("Gäste warten länger") },
			{ TEXT("Neuer Zapfhahn"), 250, Tap, TEXT("Zapfen geht leichter") } } },
		{ TEXT("Tankstelle"), Jessi, 19600.f, 900.f, -90.f, FLinearColor(0.02f, 0.18f, 0.5f), 2, {
			{ TEXT("Energiedrink"), 4, Fit, TEXT("heute schneller zu Fuß") },
			{ TEXT("Mitternachts-Toast"), 6, Fit, TEXT("heute schneller zu Fuß") } } },
		{ TEXT("Werkstatt"), Toni, 23200.f, 880.f, -90.f, FLinearColor::White, 0, {} },
		{ TEXT("Autohaus Mario"), Mario, 23200.f, -860.f, 90.f, FLinearColor(0.02f, 0.25f, 0.3f), 6, {
			{ TEXT("Dorf-PKW (Privatauto zum Selberfahren)"), 2800, BuyCarAuto, TEXT("Wendig & flott durch Bad Radau, Ruf +3") },
			{ TEXT("Lieferwagen (Privat-Transporter)"), 4500, BuyCarVan, TEXT("Robust & geräumig, Ruf +4") },
			{ TEXT("Steyr-Traktor (Kult-Traktor)"), 6500, BuyCarTractor, TEXT("Wie Bauer Sepp – Dorf-Respekt +6 Ruf") },
			{ TEXT("Schwarze Chef-Limousine"), 9500, BuyCarLimo, TEXT("Wie die Bürgermeisterin – Top-Prestige, Ruf +10") },
			{ TEXT("Moderner Reisebus (14 Sitze)"), 15000, BuyModernBus, TEXT("14 Sitze, schneller, -30 % Diesel & Verschleiß") },
			{ TEXT("Generalüberholung & Rostschutz"), 800, OverhaulBus, TEXT("Bus-Zustand sofort auf 100 %, Ruf +1") } } },
	};

	FVector StoreAt(int32 Which)
	{
		return FVector(-7000.f, 9000.f + Which * 1100.f, 0.f);
	}
}

void ASTBGameMode::GetStoreHudInfo(FString& OutShopName, FString& OutKeeperName, FString& OutExtraInfo, TArray<FString>& OutItems, TArray<bool>& OutOwned) const
{
	if (Store < 0 || Store >= static_cast<int32>(UE_ARRAY_COUNT(Shops)))
	{
		return;
	}
	const FShop& Shop = Shops[Store];
	OutShopName = Shop.Name;
	OutKeeperName = Figures[Shop.Keeper].Name;
	if (Store == 2)
	{
		OutExtraInfo = FString::Printf(TEXT("Konto: %d €   |   Restschuld: %d €   |   Sparbuch: %d € (3 %%/Woche)"), Account, Debt, SavingsAccount);
	}
	else if (Store == 10)
	{
		const FString CarInfo = ActiveCarKind > 0 ? GetCarName(ActiveCarKind) : FString(TEXT("Noch keines"));
		OutExtraInfo = FString::Printf(TEXT("Konto: %d €   |   Privatauto: %s   |   Bus: %s (%d %%)"), Account, *CarInfo, bModernBus ? TEXT("Reisebus") : TEXT("Postbus"), BusHealth);
	}
	else
	{
		OutExtraInfo = FString::Printf(TEXT("Konto: %d €"), Account);
	}

	for (int32 i = 0; i < Shop.Count; ++i)
	{
		const FWare& W = Shop.Wares[i];
		const int32 Bit = W.Effect == Stove ? 1 : W.Effect == Chairs ? 2 : W.Effect == Tap ? 4 : 0;
		const int32 CarKind = W.Effect == BuyCarAuto ? 1 : W.Effect == BuyCarVan ? 2 : W.Effect == BuyCarTractor ? 3 : W.Effect == BuyCarLimo ? 4 : 0;
		const bool bCarOwned = CarKind > 0 && (OwnedCars & (1 << (CarKind - 1))) != 0;
		const bool bOwned = (Bit != 0 && (Goods & Bit) != 0) || (W.Effect == BuyModernBus && bModernBus) || bCarOwned;
		OutOwned.Add(bOwned);
		if (bCarOwned)
		{
			OutItems.Add(ActiveCarKind == CarKind
				? FString::Printf(TEXT("%d   %s  —  AKTIV VOR DER TÜR"), i + 1, W.Name)
				: FString::Printf(TEXT("%d   %s  —  IM FUHRPARK (Klick zum Auswählen)"), i + 1, W.Name));
		}
		else if (bOwned)
		{
			OutItems.Add(FString::Printf(TEXT("%d   %s  —  BEREITS VORHANDEN"), i + 1, W.Name));
		}
		else if (W.Price > 0)
		{
			OutItems.Add(FString::Printf(TEXT("%d   %s:  %d Euro  (%s)"), i + 1, W.Name, W.Price, W.Note));
		}
		else
		{
			OutItems.Add(FString::Printf(TEXT("%d   %s  (%s)"), i + 1, W.Name, W.Note));
		}
	}
}

void ASTBGameMode::BuildStore(int32 Which)
{
	const FShop& Shop = Shops[Which];
	const FVector At = StoreAt(Which);
	UWorld* World = GetWorld();
	auto Box = [World, &At](float X, float Y, float Z, const FVector& Size, const FLinearColor& Color)
	{
		STBShapes::Box(World, At + FVector(X, Y, Z), Size, Color, false);
	};
	const FLinearColor Wood(0.22f, 0.1f, 0.03f);
	const FLinearColor Wall(0.6f, 0.56f, 0.45f);

	Box(0, 0, 0, FVector(720, 720, 6), FLinearColor(0.25f, 0.22f, 0.18f));
	Box(355, 0, 160, FVector(10, 720, 320), Wall);
	Box(0, -355, 160, FVector(720, 10, 320), Wall);
	Box(0, 355, 160, FVector(720, 10, 320), Wall);
	Box(-355, 0, 160, FVector(10, 720, 320), Wall);
	Box(-348, 0, 110, FVector(6, 120, 220), FLinearColor(0.08f, 0.04f, 0.01f));
	Box(140, 0, 52, FVector(70, 340, 100), Shop.Color);
	Box(140, 0, 107, FVector(90, 360, 10), Wood);

	const FLinearColor Stuff[] = { Shop.Color, FLinearColor(0.7f, 0.55f, 0.2f), FLinearColor(0.75f, 0.75f, 0.72f), FLinearColor(0.1f, 0.25f, 0.5f) };
	for (const float Z : { 110.f, 180.f, 250.f })
	{
		Box(335, 0, Z, FVector(30, 600, 6), Wood);
		for (int32 i = 0; i < 9; ++i)
		{
			Box(332, -260 + i * 65.f, Z + 24, FVector(22, 36, 36), Stuff[(i + static_cast<int32>(Z)) % 4]);
		}
	}
	for (const float SideY : { -320.f, 320.f })
	{
		Box(-60, SideY, 80, FVector(340, 50, 8), Wood);
		for (int32 i = 0; i < 4; ++i)
		{
			Box(-180 + i * 80.f, SideY, 108, FVector(40, 36, 44), Stuff[(i + 1) % 4]);
		}
	}
	SpawnPuppet(At + FVector(230.f, 0.f, -3.f), 180.f, Shop.Keeper, false);
	ATextRenderActor* Label = World->SpawnActor<ATextRenderActor>(At + FVector(225.f, 0.f, 225.f), FRotator(0.f, 180.f, 0.f));
	if (Label)
	{
		UTextRenderComponent* Render = Label->GetTextRender();
		Render->SetText(FText::FromString(Figures[Shop.Keeper].Name));
		Render->SetWorldSize(26.f);
		Render->SetHorizontalAlignment(EHTA_Center);
		Render->SetTextRenderColor(FColor::White);
	}
}

void ASTBGameMode::EnterStore(int32 Which, APlayerController* PC, ASTBWalker* Walker)
{
	if (Which < 0 || Which >= static_cast<int32>(UE_ARRAY_COUNT(Shops)))
	{
		return;
	}
	if (StoreBuilt.Num() < static_cast<int32>(UE_ARRAY_COUNT(Shops)))
	{
		StoreBuilt.Init(false, static_cast<int32>(UE_ARRAY_COUNT(Shops)));
	}
	if (!StoreBuilt[Which])
	{
		StoreBuilt[Which] = true;
		BuildStore(Which);
	}
	Store = Which;
	bOutside = false;
	ChatWith = -1;
	const FVector At = StoreAt(Which);
	const float Ox = static_cast<float>(At.X);
	const float Oy = static_cast<float>(At.Y);
	const TArray<FSTBRect> Floor = { FSTBRect{ Ox - 340.f, Oy - 340.f, Ox + 340.f, Oy + 340.f } };
	const TArray<FSTBRect> Furniture = {
		FSTBRect{ Ox + 85.f, Oy - 200.f, Ox + 340.f, Oy + 200.f },
		FSTBRect{ Ox - 240.f, Oy - 340.f, Ox + 120.f, Oy - 285.f },
		FSTBRect{ Ox - 240.f, Oy + 285.f, Ox + 120.f, Oy + 340.f },
	};
	Walker->SetHome(Floor, Furniture);
	Walker->WalkSpeed = bFit || SkillLevel[3] >= 2 ? 460.f : 380.f;
	Walker->SetActorLocationAndRotation(At + FVector(-240.f, 0.f, 90.f), FRotator::ZeroRotator);
	SetCursor(PC, true);
	Walker->bNoLook = true;

	const int32 Keeper = Shops[Which].Keeper;
	const TCHAR* Hello = Greet[Keeper].Lines[FMath::RandRange(0, Greet[Keeper].Num - 1)];
	ShowSubtitle(Keeper, Hello, 5.f);
	if (Audio && !Audio->IsSpeaking())
	{
		Audio->Say(Keeper, Hello);
	}
}

void ASTBGameMode::BuyItem(int32 Item, ASTBWalker* Walker)
{
	const FWare& Ware = Shops[Store].Wares[Item];
	const int32 Keeper = Shops[Store].Keeper;
	const int32 Id = Store * 5 + Item;
	if (BoughtDay != Day)
	{
		BoughtDay = Day;
		BoughtToday.Reset();
	}
	const int32 Bit = Ware.Effect == Stove ? 1 : Ware.Effect == Chairs ? 2 : Ware.Effect == Tap ? 4 : 0;
	const int32 Once = Ware.Effect == Look ? 100 : Ware.Effect == Mum ? 101 : Ware.Effect == Dad ? 102 : Ware.Effect == CabrioRide ? 103 : -1;
	const int32 CarKind = Ware.Effect == BuyCarAuto ? 1 : Ware.Effect == BuyCarVan ? 2 : Ware.Effect == BuyCarTractor ? 3 : Ware.Effect == BuyCarLimo ? 4 : 0;
	if (CarKind > 0 && (OwnedCars & (1 << (CarKind - 1))) != 0)
	{
		ActiveCarKind = CarKind;
		ParkedCarLoc = FVector(22380.f, -680.f, 0.f);
		ParkedCarYaw = 180.f;
		RefreshParkedPrivateCar();
		SaveGame();
		Tell(FString::Printf(TEXT("Ausgewählt: Dein %s steht draußen vor Autohaus Mario bereit — einfach mit E einsteigen!"), *GetCarName(CarKind)), FColor::Green);
		return;
	}
	if ((Bit != 0 && (Goods & Bit) != 0) || (Ware.Effect == BuyModernBus && bModernBus))
	{
		Tell(TEXT("Das besitzt du bereits."), FColor::Yellow);
		return;
	}
	if (Once >= 0 && BoughtToday.IndexOfByPredicate([Once](int32 Had) { return Had == Once; }) != INDEX_NONE)
	{
		Tell(TEXT("Heute schon erledigt. Morgen wieder."), FColor::Yellow);
		return;
	}
	if (Ware.Effect == PayDebt && Debt <= 0)
	{
		Tell(TEXT("Du hast keine Schulden mehr."), FColor::Green);
		return;
	}
	if (Ware.Effect == SaveWithdraw && SavingsAccount <= 0)
	{
		Tell(TEXT("Auf deinem Sparbuch liegt aktuell kein Geld."), FColor::Yellow);
		return;
	}
	if (Ware.Effect == TakeLoan)
	{
		const int32 Week = (Day - 1) / 6 + 1;
		if (Ruf < 35)
		{
			Tell(TEXT("Frau Pichler: Ohne mindestens 35 Ruf gibt es keinen Kredit!"), FColor::Red);
			return;
		}
		if (LoanWeek == Week)
		{
			Tell(TEXT("Frau Pichler: Diese Woche haben Sie schon einen Kredit aufgenommen."), FColor::Yellow);
			return;
		}
		LoanWeek = Week;
		Account += 1000;
		Debt += 1150;
		if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("muenze"), 0.6f); }
		SaveGame();
		Tell(TEXT("Überbrückungskredit genehmigt: +1.000 Euro aufs Konto (Schuld +1.150 Euro)."), FColor::Green);
		return;
	}

	const int32 Price = Ware.Effect == PayDebt ? FMath::Min(Ware.Price, Debt) : Ware.Price;
	if (Price > 0 && Account < Price)
	{
		Tell(TEXT("Dafür reicht dein Konto nicht."), FColor::Red);
		return;
	}
	Account -= Price;
	BoughtToday.Add(Once >= 0 ? Once : Id);
	if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("muenze"), 0.6f); }
	FString Done = Price > 0 ? FString::Printf(TEXT("Erledigt: %s (-%d Euro)"), Ware.Name, Price) : FString::Printf(TEXT("Erledigt: %s"), Ware.Name);

	switch (Ware.Effect)
	{
	case Fit:
		bFit = true;
		Walker->WalkSpeed = 520.f;
		break;
	case Mum:
		Hearts[Monika] = FMath::Min(5, Hearts[Monika] + 1);
		break;
	case Dad:
		Hearts[Josef] = FMath::Min(5, Hearts[Josef] + 1);
		break;
	case Look:
		AddRuf(Ware.Price > 30 ? 6 : 3);
		break;
	case Scratch:
	{
		int32 Win = 0;
		for (int32 i = 0; i < (Ware.Price > 3 ? 10 : 1); ++i)
		{
			const float Luck = FMath::FRand();
			Win += Luck < 0.01f ? 100 : Luck < 0.06f ? 20 : Luck < 0.25f ? 3 : 0;
		}
		Account += Win;
		Done += Win > 0 ? FString::Printf(TEXT("   Gewonnen: %d Euro!"), Win) : FString(TEXT("   Niete."));
		break;
	}
	case Stove:
	case Chairs:
	case Tap:
		Goods |= Bit;
		GConfig->SetInt(*SlotSection(), TEXT("Anschaffungen"), Goods, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
		break;
	case PayDebt:
		Debt -= Price;
		AddRuf(Price >= 2500 ? 3 : 1);
		Done = FString::Printf(TEXT("Sondertilgung: -%d Euro Schulden (Restschuld: %d Euro)"), Price, Debt);
		break;
	case SaveDeposit:
		SavingsAccount += Price;
		Done = FString::Printf(TEXT("1.000 Euro aufs Sparbuch eingezahlt (Guthaben: %d Euro)"), SavingsAccount);
		break;
	case SaveWithdraw:
	{
		const int32 Out = SavingsAccount;
		Account += Out;
		SavingsAccount = 0;
		Done = FString::Printf(TEXT("Sparbuch abgehoben: +%d Euro aufs Konto"), Out);
		break;
	}
	case BuyCarAuto:
	case BuyCarVan:
	case BuyCarTractor:
	case BuyCarLimo:
	{
		const int32 BoughtKind = Ware.Effect == BuyCarAuto ? 1 : Ware.Effect == BuyCarVan ? 2 : Ware.Effect == BuyCarTractor ? 3 : 4;
		const int32 RufGain = BoughtKind == 1 ? 3 : BoughtKind == 2 ? 4 : BoughtKind == 3 ? 6 : 10;
		OwnedCars |= (1 << (BoughtKind - 1));
		ActiveCarKind = BoughtKind;
		ParkedCarLoc = FVector(22380.f, -680.f, 0.f);
		ParkedCarYaw = 180.f;
		RefreshParkedPrivateCar();
		Hearts[Mario] = FMath::Min(5, Hearts[Mario] + 1);
		AddRuf(RufGain);
		AddXP(80);
		Done = FString::Printf(TEXT("Gekauft: %s! Steht draußen vor Autohaus Mario bereit (E: einsteigen & selber fahren)!"), *GetCarName(BoughtKind));
		break;
	}
	case BuyModernBus:
		bModernBus = true;
		BusHealth = 100;
		if (ASTBBus* Bus = BusRef.Get())
		{
			Bus->SetModernBus(true);
		}
		Hearts[Mario] = FMath::Min(5, Hearts[Mario] + 1);
		AddRuf(5);
		AddXP(100);
		Done = TEXT("Moderner Reisebus (14 Sitze) gekauft! Steht bereit vor dem Haus.");
		break;
	case OverhaulBus:
		BusHealth = 100;
		AddRuf(1);
		Done = TEXT("Generalüberholung abgeschlossen: Bus-Zustand 100 %!");
		break;
	case CabrioRide:
		bFit = true;
		Hearts[Mario] = FMath::Min(5, Hearts[Mario] + 1);
		AddRuf(2);
		break;
	default:
		break;
	}
	SaveGame();
	Tell(Done, FColor::Green);
	const TCHAR* Thanks = Figures[Keeper].Happy[FMath::RandRange(0, 1)];
	ShowSubtitle(Keeper, Thanks, 5.f);
	if (Audio && !Audio->IsSpeaking())
	{
		Audio->Say(Keeper, Thanks);
	}
}

void ASTBGameMode::UpdateStore(APlayerController* PC, ASTBWalker* Walker)
{
	const FShop& Shop = Shops[Store];
	if (ChatWith >= 0)
	{
		UpdateChat(PC, Walker->GetActorLocation());
		return;
	}

	SetCursor(PC, true);
	Walker->bNoLook = true;
	float MouseX = 0.f;
	float MouseY = 0.f;
	const ASTBHud* Hud = Cast<ASTBHud>(PC->GetHUD());
	const int32 Code = Hud && PC->WasInputKeyJustPressed(EKeys::LeftMouseButton) && PC->GetMousePosition(MouseX, MouseY) ? Hud->ButtonAt(MouseX, MouseY) : 0;

	int32 Item = PC->WasInputKeyJustPressed(EKeys::One) ? 0 : PC->WasInputKeyJustPressed(EKeys::Two) ? 1 : PC->WasInputKeyJustPressed(EKeys::Three) ? 2 : PC->WasInputKeyJustPressed(EKeys::Four) ? 3 : PC->WasInputKeyJustPressed(EKeys::Five) ? 4 : PC->WasInputKeyJustPressed(EKeys::Six) ? 5 : -1;
	if (Code >= ASTBHud::StoreButton && Code < ASTBHud::StoreButton + Shop.Count)
	{
		Item = Code - ASTBHud::StoreButton;
	}
	if (Item >= 0 && Item < Shop.Count)
	{
		BuyItem(Item, Walker);
		return;
	}

	if (PC->WasInputKeyJustPressed(EKeys::E) || Code == ASTBHud::StoreButton + 10)
	{
		StartChat(Shop.Keeper, Walker->GetActorLocation());
		return;
	}

	const FVector Here = Walker->GetActorLocation() - StoreAt(Store);
	const bool bAtDoor = Here.X < -250.f && FMath::Abs(Here.Y) < 130.f;
	if (bAtDoor || Code == ASTBHud::BackButton || PC->WasInputKeyJustPressed(EKeys::Escape))
	{
		const float DoorX = Shop.DoorX;
		const float DoorY = Shop.DoorY;
		const float ExitYaw = Shop.ExitYaw;
		Store = -1;
		SetCursor(PC, false);
		Walker->bNoLook = false;
		GoOutside(Walker);
		Walker->SetActorLocationAndRotation(FVector(DoorX, DoorY, 90.f), FRotator(0.f, ExitYaw, 0.f));
	}
}
