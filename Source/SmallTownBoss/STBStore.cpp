// Die Läden: hineingehen, mit der Person hinter der Budel reden, einkaufen.
#include "STBGameMode.h"
#include "STBAudio.h"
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
	enum EEffect { Nothing, Fit, Mum, Dad, Look, Scratch, Stove, Chairs, Tap, PayDebt };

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
		float Side;  // Seite der Straße, wie das Schild draußen
		FLinearColor Color;
		int32 Count;
		FWare Wares[3];
	};

	// Reihenfolge wie die Schilder in der Stadt, Platz 1 ist das Wirtshaus
	const FShop Shops[] =
	{
		{ TEXT("Bäckerei"), Leni, 2000.f, 1.f, FLinearColor(0.8f, 0.45f, 0.1f), 3, {
			{ TEXT("Kipferl"), 2, Fit, TEXT("heute schneller zu Fuß") },
			{ TEXT("Häferlkaffee"), 3, Fit, TEXT("heute schneller zu Fuß") },
			{ TEXT("Torte für Mama"), 18, Mum, TEXT("Mama mag dich mehr") } } },
		{ TEXT("Wirtshaus"), Hanni, 3600.f, 1.f, FLinearColor::White, 0, {} },
		{ TEXT("Bank"), Pichler, 5200.f, 1.f, FLinearColor(0.02f, 0.1f, 0.4f), 2, {
			{ TEXT("500 Euro extra zurückzahlen"), 500, PayDebt, TEXT("weniger Schulden") },
			{ TEXT("5.000 Euro extra zurückzahlen"), 5000, PayDebt, TEXT("weniger Schulden") } } },
		{ TEXT("Trafik"), Gerti, 6800.f, 1.f, FLinearColor(0.05f, 0.3f, 0.08f), 2, {
			{ TEXT("Rubbellos"), 3, Scratch, TEXT("vielleicht gewinnst du") },
			{ TEXT("Große Lose, zehn Stück"), 30, Scratch, TEXT("zehnmal Glück") } } },
		{ TEXT("Friseur"), Nicole, 2000.f, -1.f, FLinearColor(0.6f, 0.05f, 0.3f), 2, {
			{ TEXT("Haarschnitt"), 22, Look, TEXT("Ruf +3, einmal am Tag") },
			{ TEXT("Das volle Programm"), 60, Look, TEXT("Ruf +6, einmal am Tag") } } },
		{ TEXT("Imbiss"), Mehmet, 3600.f, -1.f, FLinearColor(0.7f, 0.1f, 0.02f), 2, {
			{ TEXT("Leberkässemmel"), 5, Fit, TEXT("heute schneller zu Fuß") },
			{ TEXT("Kebab mit allem"), 8, Fit, TEXT("heute schneller zu Fuß") } } },
		{ TEXT("Lebensmittel"), Alex, 5200.f, -1.f, FLinearColor(0.02f, 0.25f, 0.2f), 3, {
			{ TEXT("Jause"), 6, Fit, TEXT("heute schneller zu Fuß") },
			{ TEXT("Blumen für Mama"), 12, Mum, TEXT("Mama mag dich mehr") },
			{ TEXT("Speck für Papa"), 10, Dad, TEXT("Papa mag dich mehr") } } },
		{ TEXT("Baumarkt"), Ferdl, 6800.f, -1.f, FLinearColor(0.7f, 0.3f, 0.0f), 3, {
			{ TEXT("Großer Herd fürs Wirtshaus"), 400, Stove, TEXT("kocht ein Drittel schneller") },
			{ TEXT("Gepolsterte Sessel"), 300, Chairs, TEXT("Gäste warten länger") },
			{ TEXT("Neuer Zapfhahn"), 250, Tap, TEXT("Zapfen geht leichter") } } },
		{ TEXT("Tankstelle"), Jessi, 8400.f, 1.f, FLinearColor(0.02f, 0.18f, 0.5f), 2, {
			{ TEXT("Energiedrink"), 4, Fit, TEXT("heute schneller zu Fuß") },
			{ TEXT("Mitternachts-Toast"), 6, Fit, TEXT("heute schneller zu Fuß") } } },
	};

	FVector StoreAt(int32 Which)
	{
		return FVector(-7000.f, 9000.f + Which * 1100.f, 0.f);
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
	Box(-348, 0, 110, FVector(6, 120, 220), FLinearColor(0.08f, 0.04f, 0.01f)); // Tür
	// Budel in der Farbe vom Schild
	Box(140, 0, 52, FVector(70, 340, 100), Shop.Color);
	Box(140, 0, 107, FVector(90, 360, 10), Wood);
	// Regale mit Ware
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
		FSTBRect{ Ox + 85.f, Oy - 200.f, Ox + 340.f, Oy + 200.f },  // Budel
		FSTBRect{ Ox - 240.f, Oy - 340.f, Ox + 120.f, Oy - 285.f },
		FSTBRect{ Ox - 240.f, Oy + 285.f, Ox + 120.f, Oy + 340.f },
	};
	Walker->SetHome(Floor, Furniture);
	Walker->WalkSpeed = 380.f;
	Walker->SetActorLocationAndRotation(At + FVector(-240.f, 0.f, 90.f), FRotator::ZeroRotator);
	GEngine->ClearOnScreenDebugMessages();
	const int32 Keeper = Shops[Which].Keeper;
	const TCHAR* Hello = Greet[Keeper].Lines[FMath::RandRange(0, Greet[Keeper].Num - 1)];
	GEngine->AddOnScreenDebugMessage(6, 8.f, FColor::Green, FString::Printf(TEXT("%s: %s"), Figures[Keeper].Name, Hello));
	if (Audio && !Audio->IsSpeaking())
	{
		Audio->Say(Keeper, Hello);
	}
}

void ASTBGameMode::BuyItem(int32 Item, ASTBWalker* Walker)
{
	const FWare& Ware = Shops[Store].Wares[Item];
	const int32 Keeper = Shops[Store].Keeper;
	const int32 Id = Store * 3 + Item;
	if (BoughtDay != Day)
	{
		BoughtDay = Day;
		BoughtToday.Reset();
	}
	const int32 Bit = Ware.Effect == Stove ? 1 : Ware.Effect == Chairs ? 2 : Ware.Effect == Tap ? 4 : 0;
	// Ein Friseurbesuch und ein Geschenk für dieselbe Person zählen nur einmal am Tag
	const int32 Once = Ware.Effect == Look ? 100 : Ware.Effect == Mum ? 101 : Ware.Effect == Dad ? 102 : -1;
	if (Bit != 0 && (Goods & Bit) != 0)
	{
		Tell(TEXT("Das hast du schon."), FColor::Yellow);
		return;
	}
	if (Once >= 0 && BoughtToday.IndexOfByPredicate([Once](int32 Had) { return Had == Once; }) != INDEX_NONE)
	{
		Tell(TEXT("Heute schon erledigt. Morgen wieder."), FColor::Yellow);
		return;
	}
	const int32 Price = Ware.Effect == PayDebt ? FMath::Min(Ware.Price, Debt) : Ware.Price;
	if (Ware.Effect == PayDebt && Debt <= 0)
	{
		Tell(TEXT("Du hast keine Schulden mehr."), FColor::Green);
		return;
	}
	if (Account < Price)
	{
		Tell(TEXT("Dafür reicht dein Konto nicht."), FColor::Red);
		return;
	}
	Account -= Price;
	BoughtToday.Add(Once >= 0 ? Once : Id);
	if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("muenze"), 0.6f); }
	FString Done = FString::Printf(TEXT("Gekauft: %s (-%d Euro)"), Ware.Name, Price);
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
		GConfig->SetInt(TEXT("SmallTownBoss"), TEXT("Anschaffungen"), Goods, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
		break;
	case PayDebt:
		Debt -= Price;
		break;
	default:
		break;
	}
	SaveGame();
	Tell(Done, FColor::Green);
	const TCHAR* Thanks = Figures[Keeper].Happy[FMath::RandRange(0, 1)];
	GEngine->AddOnScreenDebugMessage(6, 8.f, FColor::Green, FString::Printf(TEXT("%s: %s"), Figures[Keeper].Name, Thanks));
	if (Audio && !Audio->IsSpeaking())
	{
		Audio->Say(Keeper, Thanks);
	}
}

void ASTBGameMode::UpdateStore(APlayerController* PC, ASTBWalker* Walker)
{
	const FShop& Shop = Shops[Store];
	const FVector Here = Walker->GetActorLocation() - StoreAt(Store);
	const bool bAtCounter = Here.X > -40.f && FMath::Abs(Here.Y) < 230.f;
	const bool bAtDoor = Here.X < -250.f && FMath::Abs(Here.Y) < 130.f;

	GEngine->AddOnScreenDebugMessage(1, 0.f, FColor::Yellow, FString::Printf(TEXT("%s, Tag %d.   Konto: %d Euro%s"), Shop.Name, Day, Account, Store == 2 ? *FString::Printf(TEXT("   Schulden: %d Euro"), Debt) : TEXT("")));
	if (ChatWith >= 0)
	{
		GEngine->AddOnScreenDebugMessage(3, 0.f, FColor::White, TEXT(""));
		UpdateChat(PC, Walker->GetActorLocation());
		return;
	}
	FString Prompt;
	if (bAtCounter)
	{
		for (int32 i = 0; i < Shop.Count; ++i)
		{
			Prompt += FString::Printf(TEXT("%d: %s, %d Euro (%s)\n"), i + 1, Shop.Wares[i].Name, Shop.Wares[i].Price, Shop.Wares[i].Note);
		}
		Prompt += FString::Printf(TEXT("E: mit %s reden"), Figures[Shop.Keeper].Name);
		const int32 Item = PC->WasInputKeyJustPressed(EKeys::One) ? 0 : PC->WasInputKeyJustPressed(EKeys::Two) ? 1 : PC->WasInputKeyJustPressed(EKeys::Three) ? 2 : -1;
		if (Item >= 0 && Item < Shop.Count)
		{
			BuyItem(Item, Walker);
		}
	}
	else
	{
		Prompt = bAtDoor ? TEXT("E: hinausgehen") : TEXT("Geh zur Budel zum Einkaufen. Hinaus geht es bei der Tür hinter dir.");
	}
	GEngine->AddOnScreenDebugMessage(3, 0.f, FColor::White, Prompt);

	if (!PC->WasInputKeyJustPressed(EKeys::E))
	{
		return;
	}
	if (bAtCounter)
	{
		StartChat(Shop.Keeper, Walker->GetActorLocation());
	}
	else if (bAtDoor)
	{
		const float Side = Shop.Side;
		const float DoorX = Shop.DoorX;
		Store = -1;
		GoOutside(Walker);
		Walker->SetActorLocationAndRotation(FVector(DoorX, Side * 900.f, 90.f), FRotator(0.f, -Side * 90.f, 0.f));
	}
}
