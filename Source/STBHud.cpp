#include "STBHud.h"
#include "STBGameMode.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"

int32 ASTBHud::ButtonAt(float X, float Y) const
{
	for (const FSTBButton& B : Buttons)
	{
		if (X >= B.X && X <= B.X + B.W && Y >= B.Y && Y <= B.Y + B.H)
		{
			return B.Code;
		}
	}
	return 0;
}

void ASTBHud::Label(const FString& Text, const FLinearColor& Color, float X, float Y, float Size)
{
	DrawText(Text, Color, X, Y, GEngine->GetMediumFont(), Size);
}

// Runde Münze aus Streifen, Scheine als Rechtecke
void ASTBHud::Coin(float CenterX, float CenterY, float Radius, int32 Value, float Scale)
{
	if (Value >= 500)
	{
		const FLinearColor Paper = Value == 500 ? FLinearColor(0.35f, 0.45f, 0.4f) : Value == 1000 ? FLinearColor(0.65f, 0.15f, 0.1f) : FLinearColor(0.1f, 0.25f, 0.65f);
		DrawRect(Paper, CenterX - Radius * 1.4f, CenterY - Radius * 0.8f, Radius * 2.8f, Radius * 1.6f);
		Label(FString::Printf(TEXT("%d Euro"), Value / 100), FLinearColor::White, CenterX - 30.f * Scale, CenterY - 10.f * Scale, 1.3f * Scale);
		return;
	}
	const FLinearColor Rim = Value == 200 ? FLinearColor(0.75f, 0.55f, 0.1f) : Value == 100 ? FLinearColor(0.6f, 0.62f, 0.65f) : FLinearColor(0.8f, 0.58f, 0.1f);
	const FLinearColor Core = Value == 200 ? FLinearColor(0.6f, 0.62f, 0.65f) : Value == 100 ? FLinearColor(0.75f, 0.55f, 0.1f) : FLinearColor(0.7f, 0.5f, 0.08f);
	auto Disc = [this, CenterX, CenterY](float R, const FLinearColor& Color)
	{
		for (int32 i = -12; i < 12; ++i)
		{
			const float Mid = (i + 0.5f) / 12.f;
			const float Half = R * FMath::Sqrt(FMath::Max(0.f, 1.f - Mid * Mid));
			DrawRect(Color, CenterX - Half, CenterY + i * R / 12.f, Half * 2.f, R / 12.f + 1.f);
		}
	};
	Disc(Radius, Rim);
	Disc(Radius * 0.68f, Core);
	const FString Text = Value >= 100 ? FString::Printf(TEXT("%d E"), Value / 100) : FString::Printf(TEXT("%d c"), Value);
	Label(Text, FLinearColor::Black, CenterX - 15.f * Scale, CenterY - 10.f * Scale, 1.2f * Scale);
}

void ASTBHud::Key(float X, float Y, float W, float H, int32 Code, const FString& Text, const FLinearColor& Color, float Scale)
{
	DrawRect(Color, X, Y, W, H);
	Label(Text, FLinearColor::White, X + 14.f * Scale, Y + H / 2.f - 11.f * Scale, 1.3f * Scale);
	Buttons.Add({ X, Y, W, H, Code });
}

void ASTBHud::DrawHUD()
{
	Super::DrawHUD();
	Buttons.Reset();
	const ASTBGameMode* Game = Cast<ASTBGameMode>(GetWorld()->GetAuthGameMode());
	if (!Game || !Canvas || GetOwningPlayerController() != GetWorld()->GetFirstPlayerController())
	{
		return;
	}
	if (Game->IsMenu())
	{
		DrawMenu(*Game);
		Fade(FString());
		return;
	}
	if (Game->IsFilm())
	{
		DrawFilm(*Game);
		Fade(FString::Printf(TEXT("film %s"), *Game->FilmPicture()));
		return;
	}
	if (Game->IsSkillScreen())
	{
		DrawTree(*Game);
		Fade(FString());
		return;
	}
	if (Game->IsSetup())
	{
		DrawSetup(*Game);
		Fade(FString::Printf(TEXT("auswahl %d"), Game->GetSetupStep()));
		return;
	}
	if (Game->IsMorning())
	{
		DrawMorning(*Game);
		return;
	}
	if (Game->IsReport())
	{
		DrawReport(*Game);
		return;
	}
	if (Game->IsAtPC())
	{
		DrawPC(*Game);
		return;
	}
	if (Game->IsBuilding())
	{
		DrawBuild(*Game);
		return;
	}

	// Dauerhafte Statusleiste & Kompass im aktiven Spiel
	DrawStatusBar(*Game);
	DrawCompass(*Game);
	DrawPrompt(*Game);

	if (!Game->GetTill().bOpen)
	{
		return;
	}
	const FSTBTill& Till = Game->GetTill();
	const float S = Canvas->SizeY / 900.f;
	const float W = 760.f * S;
	const float H = 380.f * S;
	const float X = (Canvas->SizeX - W) / 2.f;
	const float Y = Canvas->SizeY - H - 20.f * S;
	DrawRect(FLinearColor(0.02f, 0.02f, 0.025f, 0.93f), X, Y, W, H);
	DrawRect(FLinearColor(0.55f, 0.03f, 0.02f), X, Y, W, 8.f * S);
	Label(Till.Title, FLinearColor::White, X + 20.f * S, Y + 20.f * S, 1.4f * S);
	Label(FString::Printf(TEXT("Preis %d,%02d Euro"), Till.Price / 100, Till.Price % 100), FLinearColor(1.f, 0.8f, 0.2f), X + 20.f * S, Y + 56.f * S, 1.3f * S);

	if (Till.bCard)
	{
		Label(TEXT("Der Gast zahlt mit Karte."), FLinearColor::White, X + 20.f * S, Y + 130.f * S, 1.4f * S);
		Key(X + 220.f * S, Y + 200.f * S, 320.f * S, 90.f * S, CardButton, TEXT("Lesegerät hinhalten"), FLinearColor(0.02f, 0.35f, 0.12f), S);
		return;
	}

	const int32 Change = Till.Given - Till.Price;
	Label(TEXT("Gast gibt:"), FLinearColor::White, X + 300.f * S, Y + 56.f * S, 1.3f * S);
	Coin(X + 470.f * S, Y + 62.f * S, 30.f * S, Till.Given, S);
	Label(FString::Printf(TEXT("Rückgeld %d,%02d    hingelegt %d,%02d"), Change / 100, Change % 100, Till.Sum / 100, Till.Sum % 100), FLinearColor(0.4f, 1.f, 1.f), X + 20.f * S, Y + 100.f * S, 1.3f * S);

	// der Münzautomat: eine Säule je Sorte, anklicken wirft eine aus
	const int32 Values[] = { 500, 200, 100, 50, 20, 10 };
	const float Radius[] = { 30.f, 40.f, 36.f, 34.f, 31.f, 28.f };
	for (int32 i = 0; i < 6; ++i)
	{
		const float Cx = X + (80.f + i * 120.f) * S;
		DrawRect(FLinearColor(0.18f, 0.19f, 0.21f), Cx - 52.f * S, Y + 132.f * S, 104.f * S, 104.f * S);
		Coin(Cx, Y + 184.f * S, Radius[i] * S, Values[i], S);
		Buttons.Add({ Cx - 52.f * S, Y + 132.f * S, 104.f * S, 104.f * S, Values[i] });
	}

	// Zahlteller
	DrawRect(FLinearColor(0.09f, 0.05f, 0.02f), X + 20.f * S, Y + 248.f * S, W - 40.f * S, 56.f * S);
	for (int32 i = 0; i < Till.Coins.Num(); ++i)
	{
		Coin(X + (60.f + i * 50.f) * S, Y + 276.f * S, 22.f * S, Till.Coins[i], S * 0.7f);
	}
	Key(X + 20.f * S, Y + 316.f * S, 230.f * S, 50.f * S, BackButton, TEXT("Eine zurücknehmen"), FLinearColor(0.25f, 0.25f, 0.28f), S);
	Key(X + W - 250.f * S, Y + 316.f * S, 230.f * S, 50.f * S, GiveButton, TEXT("Rückgeld geben"), FLinearColor(0.02f, 0.35f, 0.12f), S);
}

void ASTBHud::DrawStatusBar(const ASTBGameMode& Game)
{
	const float W = Canvas->SizeX;
	const float S = FMath::Min(W / 1600.f, Canvas->SizeY / 900.f);
	const float BarH = 40.f * S;
	DrawRect(FLinearColor(0.02f, 0.02f, 0.03f, 0.82f), 0.f, 0.f, W, BarH);
	DrawRect(FLinearColor(0.95f, 0.65f, 0.05f, 0.85f), 0.f, BarH - 2.f * S, W, 2.f * S);

	const int32 Day = Game.GetDay();
	const int32 Week = (Day - 1) / 6 + 1;
	const FString LeftText = FString::Printf(TEXT("Tag %d  |  Woche %d  |  %s"), Day, Week, *Game.GetSeasonName());
	Label(LeftText, FLinearColor(0.95f, 0.65f, 0.05f), 18.f * S, 9.f * S, 1.15f * S);

	const FString MidText = Game.GetStatusLine();
	float MidW = 0.f;
	float MidH = 0.f;
	GetTextSize(MidText, MidW, MidH, GEngine->GetMediumFont(), 1.15f * S);
	Label(MidText, FLinearColor::White, (W - MidW) * 0.5f, 9.f * S, 1.15f * S);

	const FString RightText = Game.GetDebt() > 0
		? FString::Printf(TEXT("Konto: %d €  |  Schulden: %d €  |  Ruf: %d"), Game.GetAccount(), Game.GetDebt(), Game.GetRuf())
		: FString::Printf(TEXT("Konto: %d €  |  Ruf: %d/100"), Game.GetAccount(), Game.GetRuf());
	float RightW = 0.f;
	float RightH = 0.f;
	GetTextSize(RightText, RightW, RightH, GEngine->GetMediumFont(), 1.15f * S);
	Label(RightText, FLinearColor(0.4f, 1.f, 0.6f), W - RightW - 18.f * S, 9.f * S, 1.15f * S);
}

void ASTBHud::DrawCompass(const ASTBGameMode& Game)
{
	FString GoalLabel;
	float AngleDeg = 0.f;
	int32 Meters = 0;
	if (!Game.GetCompassInfo(GoalLabel, AngleDeg, Meters))
	{
		return;
	}
	const float W = Canvas->SizeX;
	const float S = FMath::Min(W / 1600.f, Canvas->SizeY / 900.f);
	const float BoxW = 460.f * S;
	const float BoxH = 38.f * S;
	const float BoxX = (W - BoxW) * 0.5f;
	const float BoxY = 46.f * S;

	DrawRect(FLinearColor(0.02f, 0.04f, 0.02f, 0.80f), BoxX, BoxY, BoxW, BoxH);
	DrawRect(FLinearColor(0.05f, 0.85f, 0.3f, 0.9f), BoxX, BoxY, 4.f * S, BoxH);
	DrawRect(FLinearColor(0.05f, 0.85f, 0.3f, 0.9f), BoxX + BoxW - 4.f * S, BoxY, 4.f * S, BoxH);

	const TCHAR* Arrow = FMath::Abs(AngleDeg) > 135.f ? TEXT("v HINTER DIR v")
		: AngleDeg > 25.f ? TEXT("RECHTS >>>")
		: AngleDeg < -25.f ? TEXT("<<< LINKS")
		: TEXT("^ GERADEAUS ^");

	const FString Text = FString::Printf(TEXT("ZIEL: %s   |   %d m   |   %s"), *GoalLabel, Meters, Arrow);
	float TextW = 0.f;
	float TextH = 0.f;
	GetTextSize(Text, TextW, TextH, GEngine->GetMediumFont(), 1.1f * S);
	Label(Text, FLinearColor(0.4f, 1.f, 0.5f), (W - TextW) * 0.5f, BoxY + 8.f * S, 1.1f * S);
}

void ASTBHud::DrawPrompt(const ASTBGameMode& Game)
{
	if (Game.GetTill().bOpen)
	{
		return;
	}
	const FString Prompt = Game.GetCurrentPrompt();
	if (Prompt.IsEmpty())
	{
		return;
	}
	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	const float S = FMath::Min(W / 1600.f, H / 900.f);
	float TextW = 0.f;
	float TextH = 0.f;
	GetTextSize(Prompt, TextW, TextH, GEngine->GetMediumFont(), 1.25f * S);
	const float BoxW = TextW + 44.f * S;
	const float BoxH = 42.f * S;
	const float BoxX = (W - BoxW) * 0.5f;
	const float BoxY = H - 64.f * S;

	DrawRect(FLinearColor(0.02f, 0.02f, 0.03f, 0.86f), BoxX, BoxY, BoxW, BoxH);
	DrawRect(FLinearColor(0.95f, 0.65f, 0.05f), BoxX, BoxY, BoxW, 3.f * S);
	Label(Prompt, FLinearColor::White, BoxX + 22.f * S, BoxY + 9.f * S, 1.25f * S);
}

void ASTBHud::DrawMorning(const ASTBGameMode& Game)
{
	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	const float S = FMath::Min(W / 1600.f, H / 900.f);
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.65f), 0.f, 0.f, W, H);

	const float BoxW = 860.f * S;
	const float BoxH = 620.f * S;
	const float X = (W - BoxW) * 0.5f;
	const float Y = (H - BoxH) * 0.5f;
	DrawRect(FLinearColor(0.03f, 0.03f, 0.04f, 0.95f), X, Y, BoxW, BoxH);
	DrawRect(FLinearColor(0.95f, 0.65f, 0.05f), X, Y, BoxW, 6.f * S);

	const TCHAR* Header = Game.GetMorningEnding() != 0 ? TEXT("MEILENSTEIN IN BAD RADAU") : TEXT("MORGENPOST");
	Label(Header, FLinearColor(0.95f, 0.65f, 0.05f), X + 30.f * S, Y + 22.f * S, 1.9f * S);
	WrappedLines(Game.GetMorningText(), FLinearColor::White, X + 30.f * S, Y + 78.f * S, BoxW - 60.f * S, 1.25f * S);

	Key(X + BoxW - 290.f * S, Y + BoxH - 72.f * S, 260.f * S, 50.f * S, ContinueButton, TEXT("Aufstehen (ENTER)"), FLinearColor(0.02f, 0.35f, 0.12f), S);
}

void ASTBHud::DrawReport(const ASTBGameMode& Game)
{
	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	const float S = FMath::Min(W / 1600.f, H / 900.f);
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.65f), 0.f, 0.f, W, H);

	const float BoxW = 820.f * S;
	const float BoxH = 650.f * S;
	const float X = (W - BoxW) * 0.5f;
	const float Y = (H - BoxH) * 0.5f;
	DrawRect(FLinearColor(0.03f, 0.03f, 0.04f, 0.95f), X, Y, BoxW, BoxH);
	DrawRect(FLinearColor(0.55f, 0.03f, 0.02f), X, Y, BoxW, 6.f * S);

	Label(TEXT("TAGESABRECHNUNG"), FLinearColor(0.95f, 0.65f, 0.05f), X + 30.f * S, Y + 22.f * S, 1.9f * S);
	WrappedLines(Game.GetReportText(), FLinearColor::White, X + 30.f * S, Y + 76.f * S, BoxW - 60.f * S, 1.25f * S);

	Key(X + BoxW - 330.f * S, Y + BoxH - 72.f * S, 300.f * S, 50.f * S, ContinueButton, TEXT("Schlafen gehen (ENTER)"), FLinearColor(0.02f, 0.35f, 0.12f), S);
}

void ASTBHud::DrawPC(const ASTBGameMode& Game)
{
	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	const float S = FMath::Min(W / 1600.f, H / 900.f);
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.68f), 0.f, 0.f, W, H);

	const float BoxW = 920.f * S;
	const float BoxH = 720.f * S;
	const float X = (W - BoxW) * 0.5f;
	const float Y = (H - BoxH) * 0.5f;
	DrawRect(FLinearColor(0.02f, 0.03f, 0.05f, 0.96f), X, Y, BoxW, BoxH);
	DrawRect(FLinearColor(0.08f, 0.45f, 0.85f), X, Y, BoxW, 6.f * S);

	const int32 Day = Game.GetDay();
	const int32 Week = (Day - 1) / 6 + 1;
	const int32 ToSaturday = (6 - (Day - 1) % 6) - 1;
	Label(FString::Printf(TEXT("DEIN PC  —  Tag %d (Woche %d)"), Day, Week), FLinearColor(0.4f, 0.8f, 1.f), X + 28.f * S, Y + 20.f * S, 1.8f * S);
	Label(FString::Printf(TEXT("Konto: %d €   |   Schulden: %d €   |   Ruf: %d   |   Samstag in %d Tagen"), Game.GetAccount(), Game.GetDebt(), Game.GetRuf(), ToSaturday),
		FLinearColor::White, X + 28.f * S, Y + 64.f * S, 1.2f * S);

	float MouseX = 0.f;
	float MouseY = 0.f;
	const bool bMouse = GetOwningPlayerController()->GetMousePosition(MouseX, MouseY);

	if (Game.IsPCNotebook())
	{
		WrappedLines(Game.GetNotebookText(), FLinearColor::White, X + 28.f * S, Y + 106.f * S, BoxW - 56.f * S, 1.12f * S);
		Key(X + BoxW - 260.f * S, Y + BoxH - 68.f * S, 230.f * S, 48.f * S, BackButton, TEXT("Zurück (E)"), FLinearColor(0.25f, 0.25f, 0.28f), S);
		return;
	}

	if (Game.IsPCShop())
	{
		Label(TEXT("BUS AUSBAUEN"), FLinearColor(0.95f, 0.65f, 0.05f), X + 28.f * S, Y + 110.f * S, 1.5f * S);
		const TCHAR* Names[] = { TEXT("1   Wackeldackel (Gäste besser gelaunt)"), TEXT("2   Dreiklanghupe (Taste H)"), TEXT("3   Kaffeemaschine (Kaffee zum Fahrschein)") };
		const int32 Prices[] = { 60, 40, 200 };
		const int32 Upgrades = Game.GetUpgrades();
		float RowY = Y + 160.f * S;
		for (int32 i = 0; i < 3; ++i)
		{
			const bool bOwned = (Upgrades & (1 << i)) != 0;
			const FString BtnText = bOwned ? FString::Printf(TEXT("%s  —  EINGEBAUT"), Names[i]) : FString::Printf(TEXT("%s  —  %d Euro"), Names[i], Prices[i]);
			const float BtnW = BoxW - 56.f * S;
			const float BtnH = 54.f * S;
			const bool bOver = bMouse && MouseX >= X + 28.f * S && MouseX <= X + 28.f * S + BtnW && MouseY >= RowY && MouseY <= RowY + BtnH;
			const FLinearColor Col = bOwned ? FLinearColor(0.05f, 0.25f, 0.1f) : bOver ? FLinearColor(0.55f, 0.03f, 0.02f) : FLinearColor(0.14f, 0.15f, 0.18f);
			Key(X + 28.f * S, RowY, BtnW, BtnH, PCButton + i, BtnText, Col, S);
			RowY += 68.f * S;
		}
		Key(X + BoxW - 260.f * S, Y + BoxH - 68.f * S, 230.f * S, 48.f * S, BackButton, TEXT("Zurück (E)"), FLinearColor(0.25f, 0.25f, 0.28f), S);
		return;
	}

	const int32 Branch = Game.GetBranch();
	if (Branch != 0)
	{
		const FString Info = FString::Printf(TEXT("%s wartet auf dich!\n\nGeh durch die Haustür auf die Straße und folge dem grünen Turm zum Schild %s.\n\nDort kannst du aufsperren und die Schicht starten."),
			Branch == 1 ? TEXT("Dein Wirtshaus") : TEXT("Deine Werkstatt"),
			Branch == 1 ? TEXT("WIRTSHAUS") : TEXT("WERKSTATT"));
		WrappedLines(Info, FLinearColor::White, X + 28.f * S, Y + 120.f * S, BoxW - 56.f * S, 1.35f * S);
	}
	else
	{
		Label(TEXT("ROUTE FÜR HEUTE WÄHLEN:"), FLinearColor(0.95f, 0.65f, 0.05f), X + 28.f * S, Y + 104.f * S, 1.35f * S);
		TArray<FString> RouteNames;
		TArray<FString> RouteInfos;
		TArray<int32> RoutePays;
		Game.GetPCRoutes(RouteNames, RouteInfos, RoutePays);

		float RowY = Y + 142.f * S;
		const float BtnW = BoxW - 56.f * S;
		const float BtnH = 48.f * S;
		for (int32 i = 0; i < RouteNames.Num(); ++i)
		{
			const FString BtnText = FString::Printf(TEXT("%d   %s: %s  (%d Euro)"), i + 1, *RouteNames[i], *RouteInfos[i], RoutePays[i]);
			const bool bOver = bMouse && MouseX >= X + 28.f * S && MouseX <= X + 28.f * S + BtnW && MouseY >= RowY && MouseY <= RowY + BtnH;
			Key(X + 28.f * S, RowY, BtnW, BtnH, PCButton + i, BtnText, bOver ? FLinearColor(0.55f, 0.03f, 0.02f) : FLinearColor(0.14f, 0.15f, 0.18f), S);
			RowY += 56.f * S;
		}

		RowY += 10.f * S;
		const bool bOverShop = bMouse && MouseX >= X + 28.f * S && MouseX <= X + 28.f * S + BtnW && MouseY >= RowY && MouseY <= RowY + BtnH;
		Key(X + 28.f * S, RowY, BtnW, BtnH, PCButton + 5, TEXT("6   Bus ausbauen (Wackeldackel, Hupe, Kaffeemaschine)"), bOverShop ? FLinearColor(0.55f, 0.03f, 0.02f) : FLinearColor(0.12f, 0.22f, 0.32f), S);
		RowY += 56.f * S;

		const int32 Cost = Game.GetRepairCost();
		const FString RepText = FString::Printf(TEXT("7   Toni richtet den Bus (Zustand %d %%, kostet %d Euro)"), Game.GetBusHealth(), Cost);
		const bool bOverRep = bMouse && MouseX >= X + 28.f * S && MouseX <= X + 28.f * S + BtnW && MouseY >= RowY && MouseY <= RowY + BtnH;
		Key(X + 28.f * S, RowY, BtnW, BtnH, PCButton + 6, RepText, bOverRep ? FLinearColor(0.55f, 0.03f, 0.02f) : FLinearColor(0.12f, 0.22f, 0.32f), S);
	}

	const float FootY = Y + BoxH - 68.f * S;
	const FString BookLabel = Game.GetStoryId() == 0 ? TEXT("N   Opas Notizbuch") : TEXT("N   Dorf-Notizbuch");
	Key(X + 28.f * S, FootY, 280.f * S, 48.f * S, PCButton + 7, BookLabel, FLinearColor(0.42f, 0.26f, 0.05f), S);
	Label(TEXT("Umschalt+F: Fähigkeiten   |   Tab: Menü"), FLinearColor(0.75f, 0.75f, 0.75f), X + 330.f * S, FootY + 13.f * S, 1.15f * S);
	Key(X + BoxW - 240.f * S, FootY, 212.f * S, 48.f * S, PCButton + 8, TEXT("Zurück (E)"), FLinearColor(0.25f, 0.25f, 0.28f), S);
}

// Der Film am Anfang: Bilder, die langsam näher kommen, darunter der erzählte Text
void ASTBHud::DrawFilm(const ASTBGameMode& Game)
{
	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	DrawRect(FLinearColor::Black, 0.f, 0.f, W, H);

	const FString Name = Game.FilmPicture();
	if (Name != FilmLoaded)
	{
		FilmLoaded = Name;
		FilmImage = FImageUtils::ImportFileAsTexture2D(FPaths::Combine(FPaths::ProjectDir(), TEXT("Intro"), Name + TEXT(".jpg")));
		if (!FilmImage)
		{
			UE_LOG(LogTemp, Warning, TEXT("STB: Filmbild fehlt: Intro/%s.jpg"), *Name);
		}
	}
	const float Progress = FMath::Clamp(Game.FilmProgress(), 0.f, 1.f);
	if (FilmImage)
	{
		// Ausschnitt passend zum Fenster, dazu eine langsame Kamerafahrt
		const float Zoom = 1.f + 0.12f * Progress;
		const float Screen = W / H;
		const float Picture = 16.f / 9.f;
		const float Wide = FMath::Min(1.f, Screen / Picture) / Zoom;
		const float High = FMath::Min(1.f, Picture / Screen) / Zoom;
		const float Fade = FMath::Clamp(FMath::Min(Progress, 1.f - Progress) * 12.f, 0.f, 1.f);
		DrawTexture(FilmImage, 0.f, 0.f, W, H, (1.f - Wide) * 0.5f, (1.f - High) * 0.5f, Wide, High, FLinearColor(Fade, Fade, Fade, 1.f), BLEND_Opaque);
	}

	if (!FilmImage)
	{
		DrawText(FString::Printf(TEXT("Bild fehlt: Ordner Intro neben der .uproject, Datei %s.jpg"), *Name), FLinearColor(1.f, 0.3f, 0.2f), W * 0.1f, H * 0.3f, GEngine->GetMediumFont(), 1.4f);
	}

	// Text umbrechen, höchstens so breit wie das Bild
	UFont* Font = GEngine->GetMediumFont();
	const float Size = FMath::Max(1.f, H / 520.f);
	TArray<FString> Words;
	Game.FilmText().ParseIntoArray(Words, TEXT(" "), true);
	TArray<FString> Lines;
	FString Line;
	for (const FString& Word : Words)
	{
		const FString Longer = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;
		float TextW = 0.f;
		float TextH = 0.f;
		GetTextSize(Longer, TextW, TextH, Font, Size);
		if (TextW > W * 0.8f && !Line.IsEmpty())
		{
			Lines.Add(Line);
			Line = Word;
		}
		else
		{
			Line = Longer;
		}
	}
	Lines.Add(Line);
	const float Row = 22.f * Size;
	const float Top = H - Row * (Lines.Num() + 2);
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.7f), 0.f, Top - Row * 0.5f, W, H - Top + Row * 0.5f);
	for (int32 i = 0; i < Lines.Num(); ++i)
	{
		float TextW = 0.f;
		float TextH = 0.f;
		GetTextSize(Lines[i], TextW, TextH, Font, Size);
		DrawText(Lines[i], FLinearColor::White, (W - TextW) * 0.5f, Top + Row * i, Font, Size);
	}
	DrawText(TEXT("LEERTASTE: weiter     ENTER: überspringen"), FLinearColor(0.6f, 0.6f, 0.6f), W * 0.02f, H - Row, Font, Size * 0.75f);
}

float ASTBHud::Wrapped(const FString& Text, const FLinearColor& Color, float X, float Y, float MaxWidth, float Size)
{
	UFont* Font = GEngine->GetMediumFont();
	TArray<FString> Words;
	Text.ParseIntoArray(Words, TEXT(" "), true);
	FString Line;
	float Down = 0.f;
	const float Row = 18.f * Size;
	for (const FString& Word : Words)
	{
		const FString Longer = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;
		float TextW = 0.f;
		float TextH = 0.f;
		GetTextSize(Longer, TextW, TextH, Font, Size);
		if (TextW > MaxWidth && !Line.IsEmpty())
		{
			DrawText(Line, Color, X, Y + Down, Font, Size);
			Down += Row;
			Line = Word;
		}
		else
		{
			Line = Longer;
		}
	}
	DrawText(Line, Color, X, Y + Down, Font, Size);
	return Down + Row;
}

float ASTBHud::WrappedLines(const FString& Text, const FLinearColor& Color, float X, float Y, float MaxWidth, float Size)
{
	TArray<FString> Paragraphs;
	Text.ParseIntoArray(Paragraphs, TEXT("\n"), false);
	float Down = 0.f;
	const float Row = 18.f * Size;
	for (const FString& Para : Paragraphs)
	{
		if (Para.IsEmpty())
		{
			Down += Row * 0.65f;
		}
		else
		{
			Down += Wrapped(Para, Color, X, Y + Down, MaxWidth, Size);
		}
	}
	return Down;
}

// Der Fähigkeitenbaum: vier Äste nebeneinander, von unten nach oben wachsend
void ASTBHud::DrawTree(const ASTBGameMode& Game)
{
	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	const float S = FMath::Min(W / 1600.f, H / 900.f);
	const float Left = (W - 1600.f * S) * 0.5f;
	const float Up = (H - 900.f * S) * 0.5f;
	DrawRect(FLinearColor(0.015f, 0.02f, 0.015f, 0.96f), 0.f, 0.f, W, H);

	UFont* Font = GEngine->GetMediumFont();
	const FLinearColor Gold(0.95f, 0.65f, 0.05f);
	const FLinearColor Grey(0.45f, 0.45f, 0.45f);
	DrawText(TEXT("FÄHIGKEITENBAUM"), Gold, Left + 40.f * S, Up + 20.f * S, Font, 2.4f * S);
	DrawText(FString::Printf(TEXT("Freie Punkte: %d     Erfahrung: %d     Nächster Punkt bei %d"), Game.SkillPoints(), Game.GetXP(), Game.NextPointAt()),
		FLinearColor::White, Left + 640.f * S, Up + 30.f * S, Font, 1.4f * S);

	const float Column = 390.f * S;
	const float Box = 370.f * S;
	const float Tall = 112.f * S;
	const float Gap = 22.f * S;
	const float Bottom = Up + 760.f * S;
	for (int32 Which = 0; Which < ASTBGameMode::SkillBranches; ++Which)
	{
		const float X = Left + 25.f * S + Column * Which;
		const int32 Have = Game.GetSkill(Which);
		for (int32 Step = 0; Step < ASTBGameMode::SkillSteps; ++Step)
		{
			const float Y = Bottom - Tall - (Tall + Gap) * Step;
			const bool bGot = Step < Have;
			const bool bNext = Step == Have && Game.SkillPoints() > 0;
			Buttons.Add(FSTBButton{ X, Y, Box, Tall, SkillButton + Which * 10 + Step });
			// Ast nach oben
			if (Step > 0)
			{
				DrawRect(bGot ? Gold : FLinearColor(0.15f, 0.15f, 0.15f), X + Box * 0.5f - 4.f * S, Y + Tall, 8.f * S, Gap);
			}
			DrawRect(bNext ? FLinearColor::White : bGot ? Gold : FLinearColor(0.18f, 0.18f, 0.18f), X, Y, Box, Tall);
			const float Rim = 4.f * S;
			DrawRect(bGot ? FLinearColor(0.2f, 0.12f, 0.01f) : FLinearColor(0.04f, 0.05f, 0.04f), X + Rim, Y + Rim, Box - 2.f * Rim, Tall - 2.f * Rim);
			Wrapped(Game.SkillText(Which, Step), bGot || bNext ? FLinearColor::White : Grey, X + 14.f * S, Y + 14.f * S, Box - 28.f * S, 1.15f * S);
		}
		DrawText(FString::Printf(TEXT("%d  %s   %d/5"), Which + 1, Game.SkillName(Which), Have), Have > 0 ? Gold : FLinearColor::White, X + 14.f * S, Bottom + 20.f * S, Font, 1.6f * S);
	}
	DrawText(TEXT("Klick auf ein weißes Feld zum Lernen.      Umschalt+F oder E: schließen"),
		FLinearColor::White, Left + 40.f * S, Up + 840.f * S, Font, 1.4f * S);
	const float CloseX = Left + 1340.f * S;
	const float CloseY = Up + 825.f * S;
	DrawRect(FLinearColor(0.35f, 0.04f, 0.02f), CloseX, CloseY, 220.f * S, 55.f * S);
	DrawText(TEXT("SCHLIESSEN"), FLinearColor::White, CloseX + 40.f * S, CloseY + 14.f * S, Font, 1.4f * S);
	Buttons.Add(FSTBButton{ CloseX, CloseY, 220.f * S, 55.f * S, BackButton });
}

void ASTBHud::DrawBackdrop()
{
	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	DrawRect(FLinearColor(0.01f, 0.015f, 0.02f, 1.f), 0.f, 0.f, W, H);
	if (FilmLoaded != TEXT("titel"))
	{
		FilmLoaded = TEXT("titel");
		FilmImage = FImageUtils::ImportFileAsTexture2D(FPaths::Combine(FPaths::ProjectDir(), TEXT("Intro"), TEXT("titel.jpg")));
	}
	if (FilmImage)
	{
		const float Screen = W / H;
		const float Picture = 16.f / 9.f;
		const float Wide = FMath::Min(1.f, Screen / Picture);
		const float High = FMath::Min(1.f, Picture / Screen);
		DrawTexture(FilmImage, 0.f, 0.f, W, H, (1.f - Wide) * 0.5f, (1.f - High) * 0.5f, Wide, High, FLinearColor::White, BLEND_Opaque);
	}
}

void ASTBHud::Fade(const FString& Screen)
{
	const float Now = static_cast<float>(GetWorld()->GetRealTimeSeconds());
	if (Screen != FadeScreen)
	{
		FadeScreen = Screen;
		FadeStart = Now;
	}
	const float Dark = 1.f - (Now - FadeStart) / 0.9f;
	if (Dark > 0.f && !Screen.IsEmpty())
	{
		DrawRect(FLinearColor(0.f, 0.f, 0.f, Dark), 0.f, 0.f, Canvas->SizeX, Canvas->SizeY);
	}
}

void ASTBHud::DrawMenu(const ASTBGameMode& Game)
{
	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	const float S = FMath::Min(W / 1600.f, H / 900.f);
	DrawBackdrop();

	UFont* Font = GEngine->GetMediumFont();
	const float Left = 90.f * S;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.72f), Left - 40.f * S, 0.f, 600.f * S, H);
	DrawText(TEXT("SMALL TOWN BOSS"), FLinearColor(0.95f, 0.65f, 0.05f), Left, 60.f * S, Font, 3.2f * S);

	float Y = 150.f * S;
	// Der Hinweis kann mehrere Zeilen haben
	TArray<FString> Note;
	Game.MenuNote().ParseIntoArray(Note, TEXT("\n"), true);
	for (const FString& Line : Note)
	{
		Y += Wrapped(Line, FLinearColor::White, Left, Y, 500.f * S, 1.3f * S);
	}
	Y += 25.f * S;

	TArray<int32> Actions;
	TArray<FString> Labels;
	Game.MenuEntries(Actions, Labels);
	float MouseX = 0.f;
	float MouseY = 0.f;
	const bool bMouse = GetOwningPlayerController()->GetMousePosition(MouseX, MouseY);
	for (int32 i = 0; i < Actions.Num(); ++i)
	{
		const float Tall = 52.f * S;
		const float Box = 480.f * S;
		const bool bOver = bMouse && MouseX >= Left && MouseX <= Left + Box && MouseY >= Y && MouseY <= Y + Tall;
		DrawRect(bOver ? FLinearColor(0.55f, 0.03f, 0.02f, 0.95f) : FLinearColor(0.12f, 0.12f, 0.12f, 0.9f), Left, Y, Box, Tall);
		DrawText(Labels[i], FLinearColor::White, Left + 20.f * S, Y + 13.f * S, Font, 1.5f * S);
		Buttons.Add(FSTBButton{ Left, Y, Box, Tall, MenuButton + Actions[i] });
		Y += Tall + 12.f * S;
	}
}

// Die Auswahl beim neuen Spiel: groß in der Mitte, mit Maus oder Zifferntaste
void ASTBHud::DrawSetup(const ASTBGameMode& Game)
{
	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	const float S = FMath::Min(W / 1600.f, H / 900.f);
	DrawBackdrop();

	const int32 Step = Game.GetSetupStep();
	const TCHAR* Title = Step == 0 ? TEXT("Wer bist du?") : Step == 1 ? TEXT("Deine Geschichte") : TEXT("Womit fängst du an?");
	TArray<FString> Choices;
	if (Step == 0)
	{
		Choices.Add(TEXT("Frau"));
		Choices.Add(TEXT("Mann"));
	}
	else if (Step == 1)
	{
		Choices.Add(TEXT("Das Erbe: Opas Betrieb und 80.000 Euro Schulden (Start: 500 Euro)"));
		Choices.Add(TEXT("Der Heimkehrer: pleite aus der Großstadt, schlechter Ruf (Start: 200 Euro)"));
		Choices.Add(TEXT("Der Lottogewinn: 500.000 Euro, und alle wissen es"));
	}
	else
	{
		Choices.Add(TEXT("Bus und Taxi"));
		Choices.Add(TEXT("Wirtshaus"));
		Choices.Add(TEXT("Werkstatt und Abschleppdienst"));
	}

	UFont* Font = GEngine->GetMediumFont();
	const float Left = 90.f * S;
	const float Box = 640.f * S;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.72f), Left - 40.f * S, 0.f, 760.f * S, H);
	DrawText(TEXT("SMALL TOWN BOSS"), FLinearColor(0.95f, 0.65f, 0.05f), Left, 60.f * S, Font, 3.2f * S);
	DrawText(Title, FLinearColor::White, Left, 160.f * S, Font, 2.f * S);
	float MouseX = 0.f;
	float MouseY = 0.f;
	const bool bMouse = GetOwningPlayerController()->GetMousePosition(MouseX, MouseY);
	float Y = 240.f * S;
	for (int32 i = 0; i < Choices.Num(); ++i)
	{
		const float Tall = (Step == 1 ? 110.f : 60.f) * S;
		const bool bOver = bMouse && MouseX >= Left && MouseX <= Left + Box && MouseY >= Y && MouseY <= Y + Tall;
		DrawRect(bOver ? FLinearColor(0.55f, 0.03f, 0.02f, 0.95f) : FLinearColor(0.12f, 0.12f, 0.12f, 0.9f), Left, Y, Box, Tall);
		Wrapped(FString::Printf(TEXT("%d   %s"), i + 1, *Choices[i]), FLinearColor::White, Left + 20.f * S, Y + 15.f * S, Box - 40.f * S, 1.5f * S);
		Buttons.Add(FSTBButton{ Left, Y, Box, Tall, SetupButton + i });
		Y += Tall + 14.f * S;
	}
	DrawText(TEXT("Anklicken oder Zifferntaste drücken"), FLinearColor(0.6f, 0.6f, 0.6f), Left, Y + 16.f * S, Font, 1.2f * S);
}

// Baumenü links, damit man rechts sieht, was entsteht
void ASTBHud::DrawBuild(const ASTBGameMode& Game)
{
	const float H = Canvas->SizeY;
	const float S = FMath::Min(Canvas->SizeX / 1600.f, H / 900.f);
	UFont* Font = GEngine->GetMediumFont();
	const float Left = 30.f * S;
	const float Box = 470.f * S;
	const float Tall = 48.f * S;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.75f), 10.f * S, 10.f * S, Box + 40.f * S, H - 20.f * S);
	DrawText(TEXT("DEIN HAUS"), FLinearColor(0.95f, 0.65f, 0.05f), Left, 30.f * S, Font, 2.4f * S);
	DrawText(FString::Printf(TEXT("Konto: %d Euro"), Game.GetAccount()), FLinearColor::White, Left, 90.f * S, Font, 1.4f * S);

	float MouseX = 0.f;
	float MouseY = 0.f;
	const bool bMouse = GetOwningPlayerController()->GetMousePosition(MouseX, MouseY);
	float Y = 130.f * S;
	for (int32 i = 0; i < 13; ++i)
	{
		const FString Text = i < 10 ? Game.BuildLabel(i) : FString(i == 10 ? TEXT("Wandfarbe wechseln") : i == 11 ? TEXT("Dachfarbe wechseln") : TEXT("Fertig (E)"));
		const bool bOver = bMouse && MouseX >= Left && MouseX <= Left + Box && MouseY >= Y && MouseY <= Y + Tall;
		DrawRect(bOver ? FLinearColor(0.55f, 0.03f, 0.02f, 0.95f) : FLinearColor(0.12f, 0.12f, 0.12f, 0.9f), Left, Y, Box, Tall);
		DrawText(Text, FLinearColor::White, Left + 16.f * S, Y + 12.f * S, Font, 1.3f * S);
		Buttons.Add(FSTBButton{ Left, Y, Box, Tall, BuildButton + i });
		Y += Tall + 8.f * S;
	}
}
