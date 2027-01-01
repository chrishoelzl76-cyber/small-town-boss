#include "STBHud.h"
#include "STBGameMode.h"
#include "STBShapes.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "ImageUtils.h"
#include "MediaTexture.h"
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
	Label(Text, FLinearColor::White, X + 14.f * Scale, Y + H / 2.f - 11.f * Scale, 1.25f * Scale);
	if (Code != 0)
	{
		Buttons.Add({ X, Y, W, H, Code });
	}
}

void ASTBHud::DrawBar(float X, float Y, float W, float H, float Pct, float ZoneStart, const FLinearColor& FillColor, const FString& Text, float Scale)
{
	DrawRect(FLinearColor(0.08f, 0.09f, 0.11f, 0.92f), X, Y, W, H);
	if (ZoneStart > 0.f && ZoneStart < 1.f)
	{
		DrawRect(FLinearColor(0.1f, 0.45f, 0.15f, 0.45f), X + W * ZoneStart, Y, W * (1.f - ZoneStart), H);
	}
	const float Clamped = FMath::Clamp(Pct, 0.f, 1.f);
	if (Clamped > 0.f)
	{
		DrawRect(FillColor, X + 2.f * Scale, Y + 2.f * Scale, (W - 4.f * Scale) * Clamped, H - 4.f * Scale);
	}
	Label(Text, FLinearColor::White, X + 10.f * Scale, Y + (H - 18.f * Scale) * 0.5f, 1.05f * Scale);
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
		if (Game->GetMenuPage() == 5)
		{
			DrawRegister(*Game, true);
		}
		else
		{
			DrawMenu(*Game);
		}
		Fade(FString());
		return;
	}
	if (Game->IsFilm())
	{
		DrawFilm(*Game);
		Fade(Game->IsFilmVideo() ? FString(TEXT("film video")) : FString::Printf(TEXT("film3d %d"), Game->FilmShotIndex()));
		return;
	}
	if (Game->IsWake())
	{
		DrawWake(*Game);
		Fade(FString());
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
		if (Game->IsPCRegister())
		{
			DrawRegister(*Game, false);
		}
		else if (Game->IsPCEmpire())
		{
			DrawEmpire(*Game);
		}
		else
		{
			DrawPC(*Game);
		}
		DrawTutorial(*Game);
		DrawBanner(*Game);
		return;
	}
	if (Game->IsBuilding())
	{
		DrawBuild(*Game);
		DrawBanner(*Game);
		return;
	}

	// Dauerhafte Statusleiste, Kompass, Minimap & Bedürfnisse/Ausdauer im aktiven Spiel
	DrawStatusBar(*Game);
	DrawCompass(*Game);
	DrawMinimap(*Game);
	DrawNeedsAndStamina(*Game);
	DrawBanner(*Game);

	if (Game->IsBusShift())
	{
		DrawBusShift(*Game);
	}
	else if (Game->IsInnMenu() || Game->IsInnOpen())
	{
		DrawInn(*Game);
	}
	else if (Game->IsGarageMenu() || Game->IsGarageOpen())
	{
		DrawGarage(*Game);
	}
	else if (Game->IsInStore() && !Game->IsStoreBrowsing())
	{
		DrawStore(*Game);
	}
	else if (Game->IsPlotMenuOpen())
	{
		DrawPlotMenu(*Game);
	}
	else if (Game->IsVisitOpen())
	{
		DrawVisit(*Game);
	}
	else if (Game->IsInJail())
	{
		DrawJail(*Game);
	}

	if (Game->IsChatting())
	{
		DrawDialogue(*Game);
	}
	else
	{
		DrawPrompt(*Game);
	}

	DrawSubtitles(*Game);
	DrawTutorial(*Game);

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

	const int32 Values[] = { 500, 200, 100, 50, 20, 10 };
	const float Radius[] = { 30.f, 40.f, 36.f, 34.f, 31.f, 28.f };
	for (int32 i = 0; i < 6; ++i)
	{
		const float Cx = X + (80.f + i * 120.f) * S;
		DrawRect(FLinearColor(0.18f, 0.19f, 0.21f), Cx - 52.f * S, Y + 132.f * S, 104.f * S, 104.f * S);
		Coin(Cx, Y + 184.f * S, Radius[i] * S, Values[i], S);
		Buttons.Add({ Cx - 52.f * S, Y + 132.f * S, 104.f * S, 104.f * S, Values[i] });
	}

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
	DrawRect(FLinearColor(0.02f, 0.02f, 0.03f, 0.85f), 0.f, 0.f, W, BarH);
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
	const float BoxW = 480.f * S;
	const float BoxH = 38.f * S;
	const float BoxX = (W - BoxW) * 0.5f;
	const float BoxY = 46.f * S;

	DrawRect(FLinearColor(0.02f, 0.04f, 0.02f, 0.82f), BoxX, BoxY, BoxW, BoxH);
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

void ASTBHud::DrawBanner(const ASTBGameMode& Game)
{
	FString Text;
	FLinearColor Color;
	if (!Game.GetBanner(Text, Color))
	{
		return;
	}
	const float W = Canvas->SizeX;
	const float S = FMath::Min(W / 1600.f, Canvas->SizeY / 900.f);
	float TextW = 0.f;
	float TextH = 0.f;
	GetTextSize(Text, TextW, TextH, GEngine->GetMediumFont(), 1.2f * S);
	const float BoxW = TextW + 40.f * S;
	const float BoxH = 38.f * S;
	const float BoxX = (W - BoxW) * 0.5f;
	const float BoxY = 92.f * S;

	DrawRect(FLinearColor(0.03f, 0.03f, 0.04f, 0.90f), BoxX, BoxY, BoxW, BoxH);
	DrawRect(Color, BoxX, BoxY, 5.f * S, BoxH);
	Label(Text, Color, BoxX + 20.f * S, BoxY + 8.f * S, 1.2f * S);
}

void ASTBHud::DrawSubtitles(const ASTBGameMode& Game)
{
	if (Game.GetTill().bOpen)
	{
		return;
	}
	FString Speaker;
	FString Text;
	FLinearColor Color;
	if (!Game.GetSubtitle(Speaker, Text, Color))
	{
		return;
	}
	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	const float S = FMath::Min(W / 1600.f, H / 900.f);
	const FString Full = FString::Printf(TEXT("%s: \"%s\""), *Speaker, *Text);
	float TextW = 0.f;
	float TextH = 0.f;
	GetTextSize(Full, TextW, TextH, GEngine->GetMediumFont(), 1.2f * S);
	const float BoxW = FMath::Min(W - 80.f * S, TextW + 48.f * S);
	const float BoxH = 44.f * S;
	const float BoxX = (W - BoxW) * 0.5f;
	const float BoxY = H - 118.f * S;

	DrawRect(FLinearColor(0.015f, 0.015f, 0.02f, 0.88f), BoxX, BoxY, BoxW, BoxH);
	DrawRect(Color, BoxX, BoxY, 5.f * S, BoxH);
	Label(Full, Color, BoxX + 20.f * S, BoxY + 10.f * S, 1.2f * S);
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
	GetTextSize(Prompt, TextW, TextH, GEngine->GetMediumFont(), 1.2f * S);
	const float BoxW = TextW + 44.f * S;
	const float BoxH = 40.f * S;
	const float BoxX = (W - BoxW) * 0.5f;
	const float BoxY = H - 62.f * S;

	DrawRect(FLinearColor(0.02f, 0.02f, 0.03f, 0.86f), BoxX, BoxY, BoxW, BoxH);
	DrawRect(FLinearColor(0.95f, 0.65f, 0.05f), BoxX, BoxY, BoxW, 3.f * S);
	Label(Prompt, FLinearColor::White, BoxX + 22.f * S, BoxY + 8.f * S, 1.2f * S);
}

void ASTBHud::DrawNeedsAndStamina(const ASTBGameMode& Game)
{
	if (Game.GetTill().bOpen || Game.IsInStore() && !Game.IsStoreBrowsing())
	{
		return;
	}
	float Hunger = 100.f, Energy = 100.f, Bladder = 0.f, Stamina = 100.f;
	bool bShowStamina = false;
	int32 Cigs = 0, Fridge = 0, Pawn = 0;
	Game.GetNeedsHudInfo(Hunger, Energy, Bladder, Stamina, bShowStamina, Cigs, Fridge, Pawn);

	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	const float S = FMath::Min(W / 1600.f, H / 900.f);
	const bool bShowNeeds = Game.AreNeedsEnabled();

	// Ausdauer-Balken direkt über dem Prompt wenn gesprintet wird
	if (bShowStamina)
	{
		const float SW = 260.f * S;
		const float SH = 18.f * S;
		const float SX = (W - SW) * 0.5f;
		const float SY = H - 90.f * S;
		DrawRect(FLinearColor(0.02f, 0.03f, 0.04f, 0.85f), SX - 4.f * S, SY - 4.f * S, SW + 8.f * S, SH + 8.f * S);
		DrawRect(FLinearColor(0.12f, 0.14f, 0.18f, 0.9f), SX, SY, SW, SH);
		const FLinearColor SCol = Stamina < 25.f ? FLinearColor(0.95f, 0.35f, 0.1f) : FLinearColor(0.25f, 0.88f, 0.95f);
		DrawRect(SCol, SX, SY, SW * FMath::Clamp(Stamina / 100.f, 0.f, 1.f), SH);
		Label(FString::Printf(TEXT("AUSDAUER  %d %%"), FMath::RoundToInt(Stamina)), FLinearColor::White, SX + 8.f * S, SY + 1.f * S, 0.82f * S);
	}

	if (!bShowNeeds && Cigs <= 0 && Pawn <= 0)
	{
		return;
	}

	// Dezente kompakte Lebens-Box links unten (Hunger, Schlaf/Energie, WC + Zigaretten/Raritäten)
	const float BX = 18.f * S;
	const float BW = 232.f * S;
	const float BH = (bShowNeeds ? 116.f : 36.f) * S;
	const float BY = H - BH - 18.f * S;
	DrawRect(FLinearColor(0.02f, 0.025f, 0.035f, 0.84f), BX, BY, BW, BH);
	DrawRect(FLinearColor(0.95f, 0.65f, 0.05f, 0.85f), BX, BY, 4.f * S, BH);

	float Y = BY + 8.f * S;
	auto MiniBar = [&](const TCHAR* Name, float Val, const FLinearColor& Col)
	{
		Label(FString::Printf(TEXT("%s %d%%"), Name, FMath::RoundToInt(Val)), FLinearColor::White, BX + 12.f * S, Y, 0.82f * S);
		const float BarX = BX + 102.f * S;
		const float BarW = 118.f * S;
		DrawRect(FLinearColor(0.14f, 0.15f, 0.18f, 0.9f), BarX, Y + 4.f * S, BarW, 10.f * S);
		DrawRect(Col, BarX, Y + 4.f * S, BarW * FMath::Clamp(Val / 100.f, 0.f, 1.f), 10.f * S);
		Y += 24.f * S;
	};
	if (bShowNeeds)
	{
		MiniBar(TEXT("Hunger"), Hunger, Hunger < 25.f ? FLinearColor(0.95f, 0.2f, 0.1f) : FLinearColor(0.30f, 0.82f, 0.22f));
		MiniBar(TEXT("Schlaf"), Energy, Energy < 25.f ? FLinearColor(0.95f, 0.25f, 0.1f) : FLinearColor(0.25f, 0.68f, 0.96f));
		MiniBar(TEXT("WC"),     Bladder, Bladder > 75.f ? FLinearColor(0.96f, 0.18f, 0.12f) : FLinearColor(0.92f, 0.78f, 0.18f));
	}
	const FString Pocket = FString::Printf(TEXT("Z: %d Zig. | K: %d | R: %d"), Cigs, Fridge, Pawn);
	Label(Pocket, FLinearColor(0.82f, 0.85f, 0.90f), BX + 12.f * S, Y + 4.f * S, 0.82f * S);

	// Freiwillige Nebenmission: Feuerwehr-Anfrage mit klarer Auswahl [J] Annehmen | [N] Ablehnen!
	FString OfferTitle;
	int32 OfferSecs = 0;
	if (Game.GetPendingFireCallHud(OfferTitle, OfferSecs))
	{
		const float OW = 620.f * S;
		const float OH = 88.f * S;
		const float OX = (W - OW) * 0.5f;
		const float OY = 64.f * S;
		DrawRect(FLinearColor(0.08f, 0.02f, 0.02f, 0.93f), OX, OY, OW, OH);
		DrawRect(FLinearColor(0.95f, 0.22f, 0.12f, 1.0f), OX, OY, OW, 4.f * S);
		Label(FString::Printf(TEXT("FEUERWEHR-ANFRAGE (%ds): %s"), OfferSecs, *OfferTitle), FLinearColor(1.f, 0.92f, 0.45f), OX + 18.f * S, OY + 14.f * S, 1.08f * S);
		Label(TEXT("[J] Mithelfen (Annehmen)    |    [N] Ablehnen (FF übernimmt allein)"), FLinearColor::White, OX + 18.f * S, OY + 48.f * S, 0.98f * S);
	}
}

void ASTBHud::DrawTutorial(const ASTBGameMode& Game)
{
	if (!Game.IsTutorialActive() || Game.GetTill().bOpen || Game.IsRenamingCompany())
	{
		return;
	}
	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	const float S = FMath::Min(W / 1600.f, H / 900.f);
	const bool bHasShiftCard = Game.IsBusShift() || Game.IsInnOpen() || Game.IsGarageOpen() || Game.IsInJail();
	const float BoxX = 18.f * S;
	const float BoxY = (bHasShiftCard ? 196.f : 52.f) * S;

	if (Game.IsTutorialCollapsed())
	{
		const float MiniW = 240.f * S;
		const float MiniH = 34.f * S;
		DrawRect(FLinearColor(0.02f, 0.025f, 0.04f, 0.85f), BoxX, BoxY, MiniW, MiniH);
		DrawRect(FLinearColor(0.95f, 0.65f, 0.05f), BoxX, BoxY, 4.f * S, MiniH);
		Label(TEXT("F1: Mentor-Tutorial zeigen"), FLinearColor(0.95f, 0.78f, 0.25f), BoxX + 12.f * S, BoxY + 7.f * S, 0.95f * S);
		return;
	}

	FString Mentor, Title, Body;
	int32 StepNum = 1, TotalSteps = 7;
	Game.GetTutorialHudInfo(Mentor, Title, Body, StepNum, TotalSteps);

	const float BoxW = 430.f * S;
	const float BoxH = 186.f * S;
	DrawRect(FLinearColor(0.018f, 0.024f, 0.038f, 0.92f), BoxX, BoxY, BoxW, BoxH);
	DrawRect(FLinearColor(0.95f, 0.65f, 0.05f), BoxX, BoxY, BoxW, 4.f * S);
	DrawRect(FLinearColor(0.95f, 0.65f, 0.05f), BoxX, BoxY, 4.f * S, BoxH);

	Label(FString::Printf(TEXT("MENTOR: %s  (%d/%d)"), *Mentor.ToUpper(), StepNum, TotalSteps), FLinearColor(0.95f, 0.72f, 0.15f), BoxX + 14.f * S, BoxY + 10.f * S, 0.95f * S);
	Label(Title, FLinearColor::White, BoxX + 14.f * S, BoxY + 32.f * S, 1.15f * S);

	// Kleiner Fortschrittsbalken
	const float ProgW = BoxW - 28.f * S;
	const float ProgY = BoxY + 58.f * S;
	DrawRect(FLinearColor(0.15f, 0.17f, 0.22f, 0.9f), BoxX + 14.f * S, ProgY, ProgW, 5.f * S);
	DrawRect(FLinearColor(0.2f, 0.85f, 0.4f), BoxX + 14.f * S, ProgY, ProgW * (static_cast<float>(StepNum - 1) / static_cast<float>(TotalSteps)), 5.f * S);

	Wrapped(Body, FLinearColor(0.88f, 0.91f, 0.96f), BoxX + 14.f * S, BoxY + 70.f * S, BoxW - 28.f * S, 0.96f * S);
	Label(TEXT("F1: einklappen   |   Tab: Handbuch / überspringen"), FLinearColor(0.58f, 0.62f, 0.68f), BoxX + 14.f * S, BoxY + BoxH - 22.f * S, 0.82f * S);
}

void ASTBHud::DrawBusShift(const ASTBGameMode& Game)
{
	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	const float S = FMath::Min(W / 1600.f, H / 900.f);

	// Fahrplan-Karte links oben
	const float BoxX = 18.f * S;
	const float BoxY = 50.f * S;
	const float BoxW = 540.f * S;
	const FString Alert = Game.GetShiftAlert();
	const float BoxH = (Alert.IsEmpty() ? 78.f : 112.f) * S;

	DrawRect(FLinearColor(0.02f, 0.025f, 0.035f, 0.86f), BoxX, BoxY, BoxW, BoxH);
	DrawRect(FLinearColor(0.08f, 0.55f, 0.95f), BoxX, BoxY, 4.f * S, BoxH);
	Label(Game.GetShiftHeader(), FLinearColor(0.5f, 0.85f, 1.f), BoxX + 14.f * S, BoxY + 10.f * S, 1.15f * S);

	FLinearColor StopColor;
	const FString StopLine = Game.GetShiftNextStop(StopColor);
	Label(StopLine, StopColor, BoxX + 14.f * S, BoxY + 40.f * S, 1.1f * S);

	if (!Alert.IsEmpty())
	{
		Label(Alert, FLinearColor(1.f, 0.55f, 0.15f), BoxX + 14.f * S, BoxY + 74.f * S, 1.05f * S);
	}
	else if (Game.IsIcyWeather())
	{
		Label(TEXT("GLATTEIS / WINTER: Verlängerter Bremsweg — vorsichtig fahren!"), FLinearColor(0.55f, 0.85f, 1.f), BoxX + 14.f * S, BoxY + 74.f * S, 1.0f * S);
	}

	// Taxi-Funk Karte rechts oben
	int32 TaxiStage = 0;
	FString TaxiTitle, TaxiDetail;
	int32 TaxiSec = 0;
	if (Game.GetTaxiHudInfo(TaxiStage, TaxiTitle, TaxiDetail, TaxiSec))
	{
		const float TW = 460.f * S;
		const float TH = (TaxiStage == 1 ? 116.f : 78.f) * S;
		const float TX = W - TW - 18.f * S;
		const float TY = 50.f * S;
		DrawRect(FLinearColor(0.04f, 0.03f, 0.01f, 0.90f), TX, TY, TW, TH);
		DrawRect(FLinearColor(0.95f, 0.75f, 0.05f), TX, TY, 5.f * S, TH);
		Label(FString::Printf(TEXT("%s  (%d s)"), *TaxiTitle, TaxiSec), FLinearColor(1.f, 0.85f, 0.2f), TX + 14.f * S, TY + 10.f * S, 1.15f * S);
		Label(TaxiDetail, FLinearColor::White, TX + 14.f * S, TY + 40.f * S, 1.05f * S);
		if (TaxiStage == 1)
		{
			Key(TX + 14.f * S, TY + 70.f * S, 200.f * S, 36.f * S, TaxiButton, TEXT("1  Annehmen"), FLinearColor(0.02f, 0.4f, 0.15f), S * 0.9f);
			Key(TX + 230.f * S, TY + 70.f * S, 200.f * S, 36.f * S, TaxiButton + 1, TEXT("2  Ablehnen"), FLinearColor(0.35f, 0.1f, 0.1f), S * 0.9f);
		}
	}

	// Interaktive Auswahl (Betrunkener, Schwarzfahrer, Fahrgast-Frage, Small Talk)
	const int32 ChoiceMode = Game.GetBusChoiceMode();
	if (ChoiceMode != 0 && !Game.GetTill().bOpen)
	{
		TArray<FString> Opts;
		Game.GetBusChoiceOptions(Opts);
		const float CW = 660.f * S;
		const float CH = (68.f + Opts.Num() * 48.f) * S;
		const float CX = (W - CW) * 0.5f;
		const float CY = H - CH - 130.f * S;

		DrawRect(FLinearColor(0.02f, 0.03f, 0.05f, 0.94f), CX, CY, CW, CH);
		DrawRect(FLinearColor(0.2f, 0.75f, 1.f), CX, CY, CW, 4.f * S);
		Label(Game.GetBusChoiceTitle(), FLinearColor(0.45f, 0.88f, 1.f), CX + 18.f * S, CY + 12.f * S, 1.25f * S);

		float MouseX = 0.f;
		float MouseY = 0.f;
		const bool bMouse = GetOwningPlayerController()->GetMousePosition(MouseX, MouseY);
		float OY = CY + 48.f * S;
		for (int32 i = 0; i < Opts.Num(); ++i)
		{
			const float BW = CW - 36.f * S;
			const float BH = 40.f * S;
			const bool bOver = bMouse && MouseX >= CX + 18.f * S && MouseX <= CX + 18.f * S + BW && MouseY >= OY && MouseY <= OY + BH;
			Key(CX + 18.f * S, OY, BW, BH, ChoiceButton + i, Opts[i], bOver ? FLinearColor(0.55f, 0.03f, 0.02f) : FLinearColor(0.14f, 0.16f, 0.20f), S * 0.95f);
			OY += 46.f * S;
		}
	}
}

void ASTBHud::DrawInn(const ASTBGameMode& Game)
{
	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	const float S = FMath::Min(W / 1600.f, H / 900.f);

	if (Game.IsInnMenu() && !Game.IsChatting())
	{
		const float BoxW = 780.f * S;
		const float BoxH = 440.f * S;
		const float X = (W - BoxW) * 0.5f;
		const float Y = (H - BoxH) * 0.5f;
		DrawRect(FLinearColor(0.03f, 0.02f, 0.02f, 0.95f), X, Y, BoxW, BoxH);
		DrawRect(FLinearColor(0.8f, 0.45f, 0.05f), X, Y, BoxW, 6.f * S);

		const int32 Week = (Game.GetDay() - 1) / 6 + 1;
		Label(FString::Printf(TEXT("%s  —  Woche %d"), *Game.GetCompanyName(1), Week), FLinearColor(0.95f, 0.65f, 0.05f), X + 28.f * S, Y + 22.f * S, 1.8f * S);

		float MouseX = 0.f;
		float MouseY = 0.f;
		const bool bMouse = GetOwningPlayerController()->GetMousePosition(MouseX, MouseY);

		if (Game.NeedsWeekMenuChoice())
		{
			Label(TEXT("Wochenmenü festlegen:"), FLinearColor::White, X + 28.f * S, Y + 74.f * S, 1.3f * S);
			const TCHAR* Menus[3] = {
				TEXT("1   Hausmannskost: Schnitzel & Gulasch (normaler Andrang)"),
				TEXT("2   Sparwoche: Würstel & Knödel (viele Gäste, schnell gekocht)"),
				TEXT("3   Feine Woche: Forelle & Tafelspitz (wenige Gäste, hoher Umsatz)")
			};
			float RY = Y + 118.f * S;
			for (int32 i = 0; i < 3; ++i)
			{
				const float BW = BoxW - 56.f * S;
				const float BH = 52.f * S;
				const bool bOver = bMouse && MouseX >= X + 28.f * S && MouseX <= X + 28.f * S + BW && MouseY >= RY && MouseY <= RY + BH;
				Key(X + 28.f * S, RY, BW, BH, PCButton + i, Menus[i], bOver ? FLinearColor(0.55f, 0.03f, 0.02f) : FLinearColor(0.15f, 0.14f, 0.14f), S);
				RY += 64.f * S;
			}
		}
		else
		{
			const TCHAR* Names[3] = { TEXT("Hausmannskost (Schnitzel, Gulasch)"), TEXT("Sparwoche (Würstel, Knödel)"), TEXT("Feine Woche (Forelle, Tafelspitz)") };
			WrappedLines(FString::Printf(TEXT("Aktuelles Wochenmenü: %s\n\nZapfe an der Schank (1-3 gedrückt halten), brate am Herd (1-2, mit E abnehmen), bediene die Tische und kassiere per Maus."), Names[Game.GetWeekMenuId()]),
				FLinearColor::White, X + 28.f * S, Y + 82.f * S, BoxW - 56.f * S, 1.25f * S);
			Key(X + 28.f * S, Y + BoxH - 72.f * S, 310.f * S, 50.f * S, ContinueButton, TEXT("Aufsperren (ENTER)"), FLinearColor(0.02f, 0.38f, 0.14f), S);
		}
		Key(X + BoxW - 250.f * S, Y + BoxH - 72.f * S, 222.f * S, 50.f * S, BackButton, TEXT("Hinausgehen"), FLinearColor(0.25f, 0.25f, 0.28f), S);
		return;
	}

	if (Game.IsInnOpen())
	{
		FString Summary, Tables, PourName, Pan0Name, Pan1Name;
		float PourPct = -1.f, Pan0Pct = -1.f, Pan1Pct = -1.f;
		Game.GetInnHudInfo(Summary, Tables, PourPct, PourName, Pan0Pct, Pan0Name, Pan1Pct, Pan1Name);

		const float BoxX = 18.f * S;
		const float BoxY = 50.f * S;
		const float BoxW = 760.f * S;
		const float BoxH = 82.f * S;
		DrawRect(FLinearColor(0.02f, 0.02f, 0.03f, 0.86f), BoxX, BoxY, BoxW, BoxH);
		DrawRect(FLinearColor(0.85f, 0.5f, 0.05f), BoxX, BoxY, 4.f * S, BoxH);
		Label(Summary, FLinearColor(1.f, 0.85f, 0.25f), BoxX + 14.f * S, BoxY + 10.f * S, 1.1f * S);
		Label(Tables, FLinearColor::White, BoxX + 14.f * S, BoxY + 42.f * S, 1.05f * S);

		// Grafische Balken für Zapfhahn und Pfannen
		float BarY = BoxY + BoxH + 10.f * S;
		if (PourPct >= 0.f)
		{
			DrawBar(BoxX, BarY, 360.f * S, 32.f * S, PourPct, 0.75f, FLinearColor(0.9f, 0.65f, 0.05f), FString::Printf(TEXT("Zapfhahn: %s (%d %%)"), *PourName, FMath::RoundToInt(PourPct * 100.f)), S);
			BarY += 38.f * S;
		}
		if (Pan0Pct >= 0.f)
		{
			const FLinearColor Col = Pan0Pct > 1.1f ? FLinearColor(0.85f, 0.1f, 0.1f) : Pan0Pct >= 1.f ? FLinearColor(0.1f, 0.75f, 0.2f) : FLinearColor(0.9f, 0.45f, 0.05f);
			DrawBar(BoxX, BarY, 360.f * S, 32.f * S, FMath::Min(1.f, Pan0Pct), 0.f, Col, FString::Printf(TEXT("Pfanne 1: %s"), *Pan0Name), S);
			BarY += 38.f * S;
		}
		if (Pan1Pct >= 0.f)
		{
			const FLinearColor Col = Pan1Pct > 1.1f ? FLinearColor(0.85f, 0.1f, 0.1f) : Pan1Pct >= 1.f ? FLinearColor(0.1f, 0.75f, 0.2f) : FLinearColor(0.9f, 0.45f, 0.05f);
			DrawBar(BoxX, BarY, 360.f * S, 32.f * S, FMath::Min(1.f, Pan1Pct), 0.f, Col, FString::Printf(TEXT("Pfanne 2: %s"), *Pan1Name), S);
		}
	}
}

void ASTBHud::DrawGarage(const ASTBGameMode& Game)
{
	if (Game.IsGarageTruck())
	{
		return;
	}
	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	const float S = FMath::Min(W / 1600.f, H / 900.f);

	if (Game.IsGarageMenu() && !Game.IsChatting())
	{
		const float BoxW = 780.f * S;
		const float BoxH = 420.f * S;
		const float X = (W - BoxW) * 0.5f;
		const float Y = (H - BoxH) * 0.5f;
		DrawRect(FLinearColor(0.025f, 0.03f, 0.035f, 0.95f), X, Y, BoxW, BoxH);
		DrawRect(FLinearColor(0.15f, 0.55f, 0.9f), X, Y, BoxW, 6.f * S);

		Label(FString::Printf(TEXT("%s  —  ABSCHLEPPDIENST"), *Game.GetCompanyName(2)), FLinearColor(0.45f, 0.85f, 1.f), X + 28.f * S, Y + 22.f * S, 1.8f * S);
		WrappedLines(TEXT("Auto kommt auf die Bühne -> Fehler suchen (E vorne, seitlich, hinten) -> Ersatzteil aus dem Lager holen (1-5) -> reparieren und per Maus kassieren.\n\nWenn das Telefon läutet: Schlüssel beim Tor nehmen und mit dem Abschleppwagen ausrücken!"),
			FLinearColor::White, X + 28.f * S, Y + 76.f * S, BoxW - 56.f * S, 1.25f * S);

		Key(X + 28.f * S, Y + BoxH - 72.f * S, 240.f * S, 50.f * S, ContinueButton, TEXT("Aufsperren (ENTER)"), FLinearColor(0.02f, 0.38f, 0.14f), S);
		Key(X + 284.f * S, Y + BoxH - 72.f * S, 250.f * S, 50.f * S, PCButton, TEXT("Eigenen Bus warten (B)"), FLinearColor(0.15f, 0.3f, 0.55f), S);
		Key(X + BoxW - 220.f * S, Y + BoxH - 72.f * S, 192.f * S, 50.f * S, BackButton, TEXT("Hinausgehen"), FLinearColor(0.25f, 0.25f, 0.28f), S);
		return;
	}

	if (Game.IsGarageOpen())
	{
		FString Summary, Lifts, WorkName;
		float WorkPct = -1.f;
		int32 TowSec = 0;
		Game.GetGarageHudInfo(Summary, Lifts, WorkPct, WorkName, TowSec);

		const float BoxX = 18.f * S;
		const float BoxY = 50.f * S;
		const float BoxW = 760.f * S;
		const float BoxH = 82.f * S;
		DrawRect(FLinearColor(0.02f, 0.025f, 0.03f, 0.86f), BoxX, BoxY, BoxW, BoxH);
		DrawRect(FLinearColor(0.15f, 0.55f, 0.9f), BoxX, BoxY, 4.f * S, BoxH);
		Label(Summary, FLinearColor(0.5f, 0.85f, 1.f), BoxX + 14.f * S, BoxY + 10.f * S, 1.1f * S);
		Label(Lifts, FLinearColor::White, BoxX + 14.f * S, BoxY + 42.f * S, 1.05f * S);

		float ExtraY = BoxY + BoxH + 10.f * S;
		if (TowSec > 0)
		{
			DrawRect(FLinearColor(0.45f, 0.04f, 0.04f, 0.92f), BoxX, ExtraY, 460.f * S, 36.f * S);
			Label(FString::Printf(TEXT("TELEFON: Abschlepp-Notruf! Schlüssel beim Tor (%d s)"), TowSec), FLinearColor::White, BoxX + 12.f * S, ExtraY + 8.f * S, 1.1f * S);
			ExtraY += 42.f * S;
		}
		if (WorkPct >= 0.f)
		{
			DrawBar(BoxX, ExtraY, 360.f * S, 32.f * S, WorkPct, 0.75f, FLinearColor(0.15f, 0.75f, 0.25f), FString::Printf(TEXT("%s (%d %%)"), *WorkName, FMath::RoundToInt(WorkPct * 100.f)), S);
		}
	}
}

void ASTBHud::DrawStore(const ASTBGameMode& Game)
{
	if (Game.IsChatting())
	{
		return;
	}
	FString ShopName, KeeperName, ExtraInfo;
	TArray<FString> Items;
	TArray<bool> Owned;
	Game.GetStoreHudInfo(ShopName, KeeperName, ExtraInfo, Items, Owned);

	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	const float S = FMath::Min(W / 1600.f, H / 900.f);
	const float BoxW = 840.f * S;
	const float BoxH = (220.f + Items.Num() * 62.f) * S;
	const float X = (W - BoxW) * 0.5f;
	const float Y = (H - BoxH) * 0.5f;

	DrawRect(FLinearColor(0.02f, 0.025f, 0.035f, 0.95f), X, Y, BoxW, BoxH);
	DrawRect(FLinearColor(0.95f, 0.65f, 0.05f), X, Y, BoxW, 6.f * S);

	Label(FString::Printf(TEXT("%s  —  %s"), *ShopName, *KeeperName), FLinearColor(0.95f, 0.65f, 0.05f), X + 28.f * S, Y + 20.f * S, 1.75f * S);
	Label(ExtraInfo, FLinearColor(0.45f, 1.f, 0.65f), X + 28.f * S, Y + 64.f * S, 1.2f * S);

	float MouseX = 0.f;
	float MouseY = 0.f;
	const bool bMouse = GetOwningPlayerController()->GetMousePosition(MouseX, MouseY);
	float RY = Y + 108.f * S;
	for (int32 i = 0; i < Items.Num(); ++i)
	{
		const float BW = BoxW - 56.f * S;
		const float BH = 50.f * S;
		const bool bOver = bMouse && MouseX >= X + 28.f * S && MouseX <= X + 28.f * S + BW && MouseY >= RY && MouseY <= RY + BH;
		const FLinearColor Col = Owned[i] ? FLinearColor(0.06f, 0.25f, 0.1f) : bOver ? FLinearColor(0.55f, 0.03f, 0.02f) : FLinearColor(0.14f, 0.15f, 0.18f);
		Key(X + 28.f * S, RY, BW, BH, StoreButton + i, Items[i], Col, S);
		RY += 60.f * S;
	}

	const float FootY = Y + BoxH - 68.f * S;
	Key(X + 28.f * S, FootY, 270.f * S, 48.f * S, StoreButton + 10, FString::Printf(TEXT("E   Mit %s reden"), *KeeperName), FLinearColor(0.14f, 0.28f, 0.45f), S);
	Key(X + BoxW - 310.f * S, FootY, 282.f * S, 48.f * S, BackButton, TEXT("Zurück in den Raum (ESC)"), FLinearColor(0.14f, 0.34f, 0.22f), S);
}

void ASTBHud::DrawPlotMenu(const ASTBGameMode& Game)
{
	FString Title, Status, Extra;
	TArray<FString> Options;
	TArray<bool> Owned;
	Game.GetPlotHudInfo(Title, Status, Extra, Options, Owned);

	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	const float S = FMath::Min(W / 1600.f, H / 900.f);
	const float BoxW = 860.f * S;
	const float BoxH = (240.f + FMath::Max(1, Options.Num()) * 62.f) * S;
	const float X = (W - BoxW) * 0.5f;
	const float Y = (H - BoxH) * 0.5f;

	DrawRect(FLinearColor(0.02f, 0.03f, 0.025f, 0.95f), X, Y, BoxW, BoxH);
	DrawRect(FLinearColor(0.95f, 0.72f, 0.08f), X, Y, BoxW, 6.f * S);

	Label(Title, FLinearColor(0.98f, 0.78f, 0.15f), X + 28.f * S, Y + 20.f * S, 1.7f * S);
	Label(Status, FLinearColor::White, X + 28.f * S, Y + 60.f * S, 1.15f * S);
	Label(Extra, FLinearColor(0.45f, 1.f, 0.65f), X + 28.f * S, Y + 92.f * S, 1.1f * S);

	float MouseX = 0.f;
	float MouseY = 0.f;
	const bool bMouse = GetOwningPlayerController()->GetMousePosition(MouseX, MouseY);
	float RY = Y + 132.f * S;
	for (int32 i = 0; i < Options.Num(); ++i)
	{
		const float BW = BoxW - 56.f * S;
		const float BH = 50.f * S;
		const bool bOver = bMouse && MouseX >= X + 28.f * S && MouseX <= X + 28.f * S + BW && MouseY >= RY && MouseY <= RY + BH;
		const FLinearColor Col = Owned[i] ? FLinearColor(0.06f, 0.28f, 0.12f) : bOver ? FLinearColor(0.55f, 0.03f, 0.02f) : FLinearColor(0.14f, 0.16f, 0.19f);
		Key(X + 28.f * S, RY, BW, BH, PlotButton + i, Options[i], Col, S);
		RY += 60.f * S;
	}

	const float FootY = Y + BoxH - 68.f * S;
	Key(X + BoxW - 250.f * S, FootY, 222.f * S, 48.f * S, BackButton, TEXT("Schließen (ESC)"), FLinearColor(0.25f, 0.25f, 0.28f), S);
}

void ASTBHud::DrawVisit(const ASTBGameMode& Game)
{
	FString VisitorName, Text, YesText, NoText;
	bool bChoice = false;
	Game.GetVisitHudInfo(VisitorName, Text, bChoice, YesText, NoText);

	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	const float S = FMath::Min(W / 1600.f, H / 900.f);
	const float BoxW = 820.f * S;
	const float BoxH = 400.f * S;
	const float X = (W - BoxW) * 0.5f;
	const float Y = (H - BoxH) * 0.5f;

	DrawRect(FLinearColor(0.025f, 0.02f, 0.03f, 0.95f), X, Y, BoxW, BoxH);
	DrawRect(FLinearColor(0.95f, 0.65f, 0.05f), X, Y, BoxW, 6.f * S);
	Label(FString::Printf(TEXT("BESUCH AN DER HAUSTÜR: %s"), *VisitorName), FLinearColor(0.95f, 0.65f, 0.05f), X + 28.f * S, Y + 22.f * S, 1.65f * S);
	WrappedLines(Text, FLinearColor::White, X + 28.f * S, Y + 74.f * S, BoxW - 56.f * S, 1.25f * S);

	if (bChoice)
	{
		Key(X + 28.f * S, Y + BoxH - 126.f * S, BoxW - 56.f * S, 46.f * S, ChoiceButton, FString::Printf(TEXT("J   %s"), *YesText), FLinearColor(0.05f, 0.35f, 0.14f), S);
		Key(X + 28.f * S, Y + BoxH - 68.f * S, BoxW - 56.f * S, 46.f * S, ChoiceButton + 1, FString::Printf(TEXT("N   %s"), *NoText), FLinearColor(0.38f, 0.1f, 0.1f), S);
	}
	else
	{
		Key(X + BoxW - 290.f * S, Y + BoxH - 68.f * S, 262.f * S, 48.f * S, ContinueButton, TEXT("Tür schließen (ENTER)"), FLinearColor(0.15f, 0.3f, 0.45f), S);
	}
}

void ASTBHud::DrawDialogue(const ASTBGameMode& Game)
{
	FString Name;
	int32 Hearts = 0;
	int32 Step = 0;
	TArray<FString> Options;
	TArray<int32> Codes;
	Game.GetChatHudInfo(Name, Hearts, Step, Options, Codes);

	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	const float S = FMath::Min(W / 1600.f, H / 900.f);
	const float BoxW = 740.f * S;
	const float BoxH = (74.f + Options.Num() * 46.f) * S;
	const float X = (W - BoxW) * 0.5f;
	const float Y = H - BoxH - 135.f * S;

	DrawRect(FLinearColor(0.02f, 0.025f, 0.035f, 0.94f), X, Y, BoxW, BoxH);
	DrawRect(FLinearColor(0.25f, 0.8f, 0.45f), X, Y, BoxW, 4.f * S);

	FString HeartBar;
	for (int32 i = 0; i < 5; ++i)
	{
		HeartBar += i < Hearts ? TEXT("[+]") : TEXT("[ ]");
	}
	Label(FString::Printf(TEXT("%s   |   Freundschaft: %s (%d/5)"), *Name, *HeartBar, Hearts), FLinearColor(0.45f, 1.f, 0.65f), X + 20.f * S, Y + 14.f * S, 1.3f * S);

	float MouseX = 0.f;
	float MouseY = 0.f;
	const bool bMouse = GetOwningPlayerController()->GetMousePosition(MouseX, MouseY);
	float RY = Y + 52.f * S;
	for (int32 i = 0; i < Options.Num(); ++i)
	{
		const float BW = BoxW - 40.f * S;
		const float BH = 38.f * S;
		const bool bOver = Codes[i] != 0 && bMouse && MouseX >= X + 20.f * S && MouseX <= X + 20.f * S + BW && MouseY >= RY && MouseY <= RY + BH;
		const FLinearColor Col = Codes[i] == 0 ? FLinearColor(0.1f, 0.1f, 0.12f) : bOver ? FLinearColor(0.55f, 0.03f, 0.02f) : FLinearColor(0.14f, 0.16f, 0.19f);
		Key(X + 20.f * S, RY, BW, BH, Codes[i], Options[i], Col, S * 0.95f);
		RY += 44.f * S;
	}
}

void ASTBHud::DrawRegister(const ASTBGameMode& Game, bool bFromPauseMenu)
{
	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	const float S = FMath::Min(W / 1600.f, H / 900.f);
	DrawRect(FLinearColor(0.01f, 0.015f, 0.02f, 0.96f), 0.f, 0.f, W, H);

	const float BoxW = 1440.f * S;
	const float BoxH = 820.f * S;
	const float X = (W - BoxW) * 0.5f;
	const float Y = (H - BoxH) * 0.5f;
	DrawRect(FLinearColor(0.025f, 0.03f, 0.04f, 0.98f), X, Y, BoxW, BoxH);
	DrawRect(FLinearColor(0.95f, 0.65f, 0.05f), X, Y, BoxW, 6.f * S);

	Label(TEXT("DORF-REGISTER BAD RADAU  —  Einwohner, Freundschaft & Bitten"), FLinearColor(0.95f, 0.65f, 0.05f), X + 28.f * S, Y + 18.f * S, 1.75f * S);

	TArray<FString> Names, Status, Errands;
	TArray<int32> Hearts;
	Game.GetRegisterEntries(Names, Hearts, Status, Errands);

	const int32 Cols = 3;
	const int32 Rows = (Names.Num() + Cols - 1) / Cols;
	const float ColW = (BoxW - 56.f * S) / Cols;
	const float RowH = 54.f * S;
	const float StartY = Y + 66.f * S;

	for (int32 i = 0; i < Names.Num(); ++i)
	{
		const int32 c = i / Rows;
		const int32 r = i % Rows;
		const float CX = X + 28.f * S + c * ColW;
		const float CY = StartY + r * RowH;
		DrawRect(FLinearColor(0.08f, 0.09f, 0.11f, 0.9f), CX, CY, ColW - 14.f * S, RowH - 6.f * S);

		FString HB;
		for (int32 h = 0; h < 5; ++h) { HB += h < Hearts[i] ? TEXT("*") : TEXT("-"); }
		Label(FString::Printf(TEXT("%s  [%s %d/5]"), *Names[i], *HB, Hearts[i]), FLinearColor::White, CX + 10.f * S, CY + 5.f * S, 1.0f * S);
		const FString Sub = Errands[i].IsEmpty() ? Status[i] : FString::Printf(TEXT("%s  |  %s"), *Status[i], *Errands[i]);
		const FLinearColor SubCol = Errands[i].Contains(TEXT("aktiv")) ? FLinearColor(1.f, 0.75f, 0.2f) : Errands[i].Contains(TEXT("Erledigt")) ? FLinearColor(0.4f, 1.f, 0.5f) : FLinearColor(0.7f, 0.75f, 0.8f);
		Label(Sub, SubCol, CX + 10.f * S, CY + 25.f * S, 0.9f * S);
	}

	Key(X + BoxW - 260.f * S, Y + BoxH - 62.f * S, 232.f * S, 46.f * S, BackButton, bFromPauseMenu ? TEXT("Zurück (TAB)") : TEXT("Zurück (E)"), FLinearColor(0.35f, 0.05f, 0.04f), S);
}

void ASTBHud::DrawJail(const ASTBGameMode& Game)
{
	const float W = Canvas->SizeX;
	const float S = FMath::Min(W / 1600.f, Canvas->SizeY / 900.f);
	const float BoxX = 18.f * S;
	const float BoxY = 50.f * S;
	const float BoxW = 680.f * S;
	const float BoxH = 74.f * S;
	DrawRect(FLinearColor(0.05f, 0.02f, 0.02f, 0.88f), BoxX, BoxY, BoxW, BoxH);
	DrawRect(FLinearColor(0.85f, 0.15f, 0.15f), BoxX, BoxY, 4.f * S, BoxH);
	Label(FString::Printf(TEXT("ARRESTZELLE — Noch %d Tage (Pritsche: schlafen | Tisch: falten | Gitter: freikaufen 2.000 €)"), Game.GetJailDays()),
		FLinearColor(1.f, 0.45f, 0.45f), BoxX + 14.f * S, BoxY + 24.f * S, 1.05f * S);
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

	const float BoxW = 940.f * S;
	const float BoxH = 720.f * S;
	const float X = (W - BoxW) * 0.5f;
	const float Y = (H - BoxH) * 0.5f;
	DrawRect(FLinearColor(0.02f, 0.03f, 0.05f, 0.96f), X, Y, BoxW, BoxH);
	DrawRect(FLinearColor(0.08f, 0.45f, 0.85f), X, Y, BoxW, 6.f * S);

	const int32 Day = Game.GetDay();
	const int32 Week = (Day - 1) / 6 + 1;
	const int32 ToSaturday = (6 - (Day - 1) % 6) - 1;
	Label(FString::Printf(TEXT("DEIN PC (Slot %d)  —  Tag %d (Woche %d)"), Game.GetSaveSlot() + 1, Day, Week), FLinearColor(0.4f, 0.8f, 1.f), X + 28.f * S, Y + 20.f * S, 1.8f * S);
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

	const bool bOwnsBus = (Game.GetOwnedBranches() & 1) != 0;
	if (!bOwnsBus)
	{
		const int32 Branch = Game.GetBranch();
		const FString Firm = Game.GetCompanyName(Branch);
		const FString Info = FString::Printf(TEXT("Dein Betrieb \"%s\" wartet auf dich!\n\nGeh durch die Haustür auf die Straße und folge dem grünen Wegweiser zum Schild %s.\n\nTipp: Unter 'I  Imperium & Namen' kannst du alle Firmengebäude individuell benennen und später weitere Betriebe dazukaufen!"),
			*Firm, *Firm);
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
	const FString BookLabel = Game.GetStoryId() == 0 ? TEXT("N   Notizbuch") : TEXT("N   Kontakte");
	Key(X + 28.f * S, FootY, 200.f * S, 48.f * S, PCButton + 7, BookLabel, FLinearColor(0.42f, 0.26f, 0.05f), S * 0.95f);
	Key(X + 240.f * S, FootY, 220.f * S, 48.f * S, PCButton + 9, TEXT("R   Dorf-Register"), FLinearColor(0.12f, 0.32f, 0.24f), S * 0.95f);
	Key(X + 472.f * S, FootY, 240.f * S, 48.f * S, PCButton + 10, TEXT("I   Imperium & Namen"), FLinearColor(0.45f, 0.14f, 0.35f), S * 0.95f);
	Key(X + BoxW - 210.f * S, FootY, 182.f * S, 48.f * S, PCButton + 8, TEXT("Zurück (E)"), FLinearColor(0.25f, 0.25f, 0.28f), S * 0.95f);
}

void ASTBHud::DrawEmpire(const ASTBGameMode& Game)
{
	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	const float S = FMath::Min(W / 1600.f, H / 900.f);
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.68f), 0.f, 0.f, W, H);

	const float BoxW = 980.f * S;
	const float BoxH = 740.f * S;
	const float X = (W - BoxW) * 0.5f;
	const float Y = (H - BoxH) * 0.5f;
	DrawRect(FLinearColor(0.025f, 0.02f, 0.035f, 0.96f), X, Y, BoxW, BoxH);
	DrawRect(FLinearColor(0.75f, 0.22f, 0.55f), X, Y, BoxW, 6.f * S);

	Label(TEXT("SMALL TOWN BOSS  —  IMPERIUM, FIRMENNAMEN & PERSONAL"), FLinearColor(0.95f, 0.65f, 0.05f), X + 28.f * S, Y + 18.f * S, 1.65f * S);
	Label(FString::Printf(TEXT("Konto: %d €   |   Benenne jedes Firmengebäude um oder übernimm weitere Betriebe & Personal!"), Game.GetAccount()),
		FLinearColor(0.45f, 1.f, 0.65f), X + 28.f * S, Y + 60.f * S, 1.15f * S);

	float MouseX = 0.f;
	float MouseY = 0.f;
	const bool bMouse = GetOwningPlayerController()->GetMousePosition(MouseX, MouseY);
	const int32 Owned = Game.GetOwnedBranches();
	const int32 Staff = Game.GetHiredStaff();

	Label(TEXT("FIRMENGEBÄUDE IN BAD RADAU (klicken zum Kaufen  |  rechts: Namen für das Gebäudeschild ändern):"), FLinearColor(0.5f, 0.85f, 1.f), X + 28.f * S, Y + 100.f * S, 1.15f * S);
	const TCHAR* BTypes[3] = { TEXT("Bus & Taxi"), TEXT("Wirtshaus"), TEXT("Werkstatt") };
	const int32 BPrices[3] = { 12000, 18000, 22000 };
	const TCHAR* RenKeys[3] = { TEXT("8"), TEXT("9"), TEXT("0") };
	float RY = Y + 134.f * S;
	const float BW = BoxW - 56.f * S;
	const float RenameW = 210.f * S;
	const float MainW = BW - RenameW - 12.f * S;
	const float BH = 46.f * S;
	for (int32 i = 0; i < 3; ++i)
	{
		const bool bHas = (Owned & (1 << i)) != 0;
		const FString FirmName = Game.GetCompanyName(i);
		const FString Txt = bHas
			? FString::Printf(TEXT("%d   %s (%s)  —  IN DEINEM BESITZ"), i + 1, *FirmName, BTypes[i])
			: FString::Printf(TEXT("%d   %s (%s)  —  Kaufen: %d €"), i + 1, *FirmName, BTypes[i], BPrices[i]);
		const bool bOver = !Game.IsRenamingCompany() && bMouse && MouseX >= X + 28.f * S && MouseX <= X + 28.f * S + MainW && MouseY >= RY && MouseY <= RY + BH;
		Key(X + 28.f * S, RY, MainW, BH, EmpireButton + i, Txt, bHas ? FLinearColor(0.06f, 0.28f, 0.12f) : bOver ? FLinearColor(0.55f, 0.03f, 0.02f) : FLinearColor(0.14f, 0.15f, 0.18f), S * 0.92f);

		const float RenBtnX = X + 28.f * S + MainW + 12.f * S;
		const bool bOverRen = !Game.IsRenamingCompany() && bMouse && MouseX >= RenBtnX && MouseX <= RenBtnX + RenameW && MouseY >= RY && MouseY <= RY + BH;
		Key(RenBtnX, RY, RenameW, BH, EmpireButton + 10 + i, FString::Printf(TEXT("%s  Umbenennen"), RenKeys[i]), bOverRen ? FLinearColor(0.65f, 0.42f, 0.04f) : FLinearColor(0.16f, 0.24f, 0.36f), S * 0.92f);
		RY += 54.f * S;
	}

	RY += 14.f * S;
	Label(TEXT("PERSONAL EINSTELLEN (bringt jeden Tag automatisch Gewinn aufs Konto):"), FLinearColor(0.95f, 0.65f, 0.05f), X + 28.f * S, RY, 1.2f * S);
	RY += 34.f * S;
	const TCHAR* SNames[4] = {
		TEXT("4   Altfahrer Walter (Bus-Aushilfe: +240 €/Tag, braucht Busbetrieb)"),
		TEXT("5   Wirtin Hanni (Wirtshaus-Leitung: +280 €/Tag, braucht Wirtshaus)"),
		TEXT("6   Mechaniker Toni (Werkstattleiter: +310 €/Tag, braucht Werkstatt)"),
		TEXT("7   Disponent Alex (Büro & Kassa: +160 €/Tag & +1 Ruf jeden Morgen)")
	};
	const int32 SFees[4] = { 4500, 5000, 5500, 3500 };
	for (int32 i = 0; i < 4; ++i)
	{
		const bool bHired = (Staff & (1 << i)) != 0;
		const FString Txt = bHired ? FString::Printf(TEXT("%s  —  EINGESTELLT"), SNames[i]) : FString::Printf(TEXT("%s  —  Anwerben: %d Euro"), SNames[i], SFees[i]);
		const bool bOver = !Game.IsRenamingCompany() && bMouse && MouseX >= X + 28.f * S && MouseX <= X + 28.f * S + BW && MouseY >= RY && MouseY <= RY + BH;
		Key(X + 28.f * S, RY, BW, BH, EmpireButton + 3 + i, Txt, bHired ? FLinearColor(0.06f, 0.28f, 0.12f) : bOver ? FLinearColor(0.55f, 0.03f, 0.02f) : FLinearColor(0.14f, 0.15f, 0.18f), S * 0.95f);
		RY += 54.f * S;
	}

	Key(X + BoxW - 240.f * S, Y + BoxH - 64.f * S, 212.f * S, 46.f * S, BackButton, TEXT("Zurück (E)"), FLinearColor(0.25f, 0.25f, 0.28f), S);

	// Eingabefenster zum Umbenennen eines Firmengebäudes
	if (Game.IsRenamingCompany())
	{
		Buttons.Reset();
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.72f), 0.f, 0.f, W, H);
		const float PopW = 680.f * S;
		const float PopH = 310.f * S;
		const float PX = (W - PopW) * 0.5f;
		const float PY = (H - PopH) * 0.5f;
		DrawRect(FLinearColor(0.03f, 0.035f, 0.05f, 0.98f), PX, PY, PopW, PopH);
		DrawRect(FLinearColor(0.95f, 0.65f, 0.05f), PX, PY, PopW, 6.f * S);

		const int32 TargetIdx = FMath::Clamp(Game.GetRenamingCompany(), 0, 2);
		Label(FString::Printf(TEXT("FIRMENNAME ÄNDERN: %s"), BTypes[TargetIdx]), FLinearColor(0.95f, 0.65f, 0.05f), PX + 26.f * S, PY + 22.f * S, 1.55f * S);
		Label(TEXT("Tippe den neuen Namen einfach auf der Tastatur ein (inkl. Ä, Ö, Ü, ß):"), FLinearColor(0.85f, 0.85f, 0.9f), PX + 26.f * S, PY + 60.f * S, 1.1f * S);

		// Eingabefeld mit blinkendem Cursor
		const bool bBlink = FMath::Fmod(static_cast<float>(GetWorld()->GetRealTimeSeconds()), 1.f) < 0.55f;
		const FString DisplayBuf = Game.GetRenameBuffer() + (bBlink ? TEXT("_") : TEXT(" "));
		DrawRect(FLinearColor(0.95f, 0.65f, 0.05f), PX + 26.f * S, PY + 94.f * S, PopW - 52.f * S, 54.f * S);
		DrawRect(FLinearColor(0.08f, 0.09f, 0.12f), PX + 29.f * S, PY + 97.f * S, PopW - 58.f * S, 48.f * S);
		Label(DisplayBuf, FLinearColor::White, PX + 44.f * S, PY + 109.f * S, 1.55f * S);

		// Sonderzeichen-Buttons (für Umlaute & Löschen per Mausklick)
		const TCHAR* SpecLabels[6] = { TEXT("Ä"), TEXT("Ö"), TEXT("Ü"), TEXT("ß"), TEXT("&"), TEXT("Leeren") };
		float SpecX = PX + 26.f * S;
		for (int32 s = 0; s < 6; ++s)
		{
			const float SW = (s == 5 ? 120.f : 62.f) * S;
			Key(SpecX, PY + 164.f * S, SW, 40.f * S, RenameButton + s, SpecLabels[s], s == 5 ? FLinearColor(0.35f, 0.12f, 0.12f) : FLinearColor(0.16f, 0.2f, 0.28f), S * 0.95f);
			SpecX += SW + 10.f * S;
		}

		Key(PX + 26.f * S, PY + PopH - 68.f * S, 270.f * S, 48.f * S, RenameButton + 6, TEXT("Speichern (ENTER)"), FLinearColor(0.04f, 0.42f, 0.16f), S);
		Key(PX + PopW - 256.f * S, PY + PopH - 68.f * S, 230.f * S, 48.f * S, RenameButton + 7, TEXT("Abbrechen (ESC)"), FLinearColor(0.28f, 0.28f, 0.32f), S);
	}
}

void ASTBHud::DrawMinimap(const ASTBGameMode& Game)
{
	FVector2D PlayerPos;
	float PlayerYaw = 0.f;
	TArray<FVector2D> TrafficPos;
	TArray<FLinearColor> TrafficCols;
	Game.GetMinimapData(PlayerPos, PlayerYaw, TrafficPos, TrafficCols);

	// Minimap nur anzeigen, wenn man draußen in Bad Radau oder auf Bus-Schicht ist
	if (PlayerPos.X < -4600.f)
	{
		return;
	}
	const float W = Canvas->SizeX;
	const float S = FMath::Min(W / 1600.f, Canvas->SizeY / 900.f);

	int32 TaxiStage = 0; FString T1, T2; int32 T3 = 0;
	const bool bHasTaxi = Game.IsBusShift() && Game.GetTaxiHudInfo(TaxiStage, T1, T2, T3);

	const float MapSize = 185.f * S;
	const float MapX = W - MapSize - 18.f * S;
	const float MapY = (bHasTaxi ? 178.f : 50.f) * S;

	DrawRect(FLinearColor(0.02f, 0.035f, 0.02f, 0.85f), MapX, MapY, MapSize, MapSize);
	DrawRect(FLinearColor(0.95f, 0.65f, 0.05f, 0.8f), MapX, MapY, MapSize, 2.f * S);

	// Weltbereich [-4600..44200] x [-2600..43200] -> [0..1] (inkl. hoher 48m Alpen-Serpentine & Gipfel!)
	auto ToMap = [&](float WX, float WY) -> FVector2D
	{
		const float U = FMath::Clamp((WX + 4600.f) / 48800.f, 0.04f, 0.96f);
		const float V = FMath::Clamp((WY + 2600.f) / 45800.f, 0.04f, 0.96f);
		return FVector2D(MapX + U * MapSize, MapY + V * MapSize);
	};

	// Großer Bad-Radau-See + Alpenfluss (blau), riesiger gepflasterter Dorfplatz (Sandgrau), Therme (türkis) & Sägewerk (braun)
	const FVector2D LakeMin = ToMap(2300.f, 19500.f);
	const FVector2D LakeMax = ToMap(12900.f, 28500.f);
	DrawRect(FLinearColor(0.08f, 0.48f, 0.78f, 0.85f), LakeMin.X, LakeMin.Y, LakeMax.X - LakeMin.X, LakeMax.Y - LakeMin.Y);
	const FVector2D RivMin = ToMap(12500.f, 13400.f);
	const FVector2D RivMax = ToMap(36000.f, 15000.f);
	DrawRect(FLinearColor(0.08f, 0.50f, 0.80f, 0.85f), RivMin.X, RivMin.Y, RivMax.X - RivMin.X, RivMax.Y - RivMin.Y);
	const FVector2D PlazaMin = ToMap(4700.f, 1500.f);
	const FVector2D PlazaMax = ToMap(12500.f, 8400.f);
	DrawRect(FLinearColor(0.68f, 0.65f, 0.58f, 0.80f), PlazaMin.X, PlazaMin.Y, PlazaMax.X - PlazaMin.X, PlazaMax.Y - PlazaMin.Y);
	const FVector2D ThermeP = ToMap(19800.f, 7600.f);
	DrawRect(FLinearColor(0.25f, 0.82f, 0.92f, 0.88f), ThermeP.X - 4.5f * S, ThermeP.Y - 4.5f * S, 9.f * S, 9.f * S);
	const FVector2D MillP = ToMap(27200.f, 7800.f);
	DrawRect(FLinearColor(0.55f, 0.34f, 0.14f, 0.85f), MillP.X - 4.f * S, MillP.Y - 4.5f * S, 8.f * S, 9.f * S);

	// Hauptstraßen-Quadrat (0..32000) + Mittelkreuz (16000)
	const FVector2D P00 = ToMap(0.f, 0.f);
	const FVector2D P11 = ToMap(32000.f, 32000.f);
	const float RoadT = 3.2f * S;
	const FLinearColor RoadCol(0.28f, 0.30f, 0.33f, 0.95f);
	DrawRect(RoadCol, P00.X, P00.Y - RoadT * 0.5f, P11.X - P00.X, RoadT);
	DrawRect(RoadCol, P00.X, P11.Y - RoadT * 0.5f, P11.X - P00.X, RoadT);
	DrawRect(RoadCol, P00.X - RoadT * 0.5f, P00.Y, RoadT, P11.Y - P00.Y);
	DrawRect(RoadCol, P11.X - RoadT * 0.5f, P00.Y, RoadT, P11.Y - P00.Y);
	const FVector2D PMid = ToMap(16000.f, 16000.f);
	DrawRect(RoadCol, P00.X, PMid.Y - RoadT * 0.4f, P11.X - P00.X, RoadT * 0.8f);
	DrawRect(RoadCol, PMid.X - RoadT * 0.4f, P00.Y, RoadT * 0.8f, P11.Y - P00.Y);

	// Alpen-Serpentine im Nordosten auf der Minimap zeichnen!
	const TArray<FVector>& SerpPts = STBShapes::GetMountainRoadPoints();
	for (int32 i = 0; i < SerpPts.Num(); i += 2)
	{
		const FVector2D SP = ToMap(static_cast<float>(SerpPts[i].X), static_cast<float>(SerpPts[i].Y));
		DrawRect(FLinearColor(0.46f, 0.48f, 0.52f, 0.95f), SP.X - 1.8f * S, SP.Y - 1.8f * S, 3.6f * S, 3.6f * S);
	}

	// Alle 5 Haltestellen (gelbe Punkte, inkl. Aussicht Bergpass oben am 48m Gipfel!)
	const FVector2D StopPts[5] = {
		ToMap(8850.f, 0.f), ToMap(32000.f, 16000.f), ToMap(16000.f, 32000.f), ToMap(0.f, 16000.f), ToMap(38200.f, 39200.f)
	};
	for (const FVector2D& SP : StopPts)
	{
		DrawRect(FLinearColor(0.95f, 0.78f, 0.1f), SP.X - 3.f * S, SP.Y - 3.f * S, 6.f * S, 6.f * S);
	}

	// Daheim (grün), Busdepot (cyan), Wirtshaus am Dorfplatz (orange), Werkstatt (blau)
	const FVector2D HomeP = ToMap(1100.f, 1450.f);
	DrawRect(FLinearColor(0.15f, 0.9f, 0.35f), HomeP.X - 3.5f * S, HomeP.Y - 3.5f * S, 7.f * S, 7.f * S);
	const FVector2D DepotP = ToMap(-3600.f, 0.f);
	DrawRect(FLinearColor(0.2f, 0.85f, 1.f), DepotP.X - 3.5f * S, DepotP.Y - 3.5f * S, 7.f * S, 7.f * S);
	const FVector2D InnP = ToMap(4850.f, 3250.f);
	DrawRect(FLinearColor(0.95f, 0.45f, 0.1f), InnP.X - 3.f * S, InnP.Y - 3.f * S, 6.f * S, 6.f * S);
	const FVector2D GarP = ToMap(23200.f, 1500.f);
	DrawRect(FLinearColor(0.25f, 0.65f, 1.f), GarP.X - 3.f * S, GarP.Y - 3.f * S, 6.f * S, 6.f * S);

	// Baugründe auf der Minimap: Gold = zu verkaufen, Hellgrün = dir gehörend / bebaut!
	TArray<FVector2D> PlotPts;
	TArray<int32> PlotStates;
	Game.GetMinimapPlots(PlotPts, PlotStates);
	for (int32 i = 0; i < PlotPts.Num(); ++i)
	{
		const FVector2D PP = ToMap(PlotPts[i].X, PlotPts[i].Y);
		const FLinearColor PCol = PlotStates[i] >= 2 ? FLinearColor(0.2f, 1.f, 0.45f)
			: PlotStates[i] == 1 ? FLinearColor(0.45f, 0.95f, 1.f)
			: FLinearColor(1.f, 0.85f, 0.15f);
		DrawRect(PCol, PP.X - 3.5f * S, PP.Y - 3.5f * S, 7.f * S, 7.f * S);
	}

	// Aktiver Feuerwehr-Einsatz als blinkender Rot/Blau-Punkt auf der Minimap!
	FString FireTitle;
	FVector2D FirePos;
	if (Game.GetActiveFireCallHud(FireTitle, FirePos))
	{
		const FVector2D FP = ToMap(FirePos.X, FirePos.Y);
		const bool bBlink = FMath::Fmod(GetWorld()->GetTimeSeconds() * 4.f, 2.f) < 1.f;
		DrawRect(bBlink ? FLinearColor(1.f, 0.12f, 0.08f) : FLinearColor(0.12f, 0.45f, 1.f), FP.X - 5.5f * S, FP.Y - 5.5f * S, 11.f * S, 11.f * S);
	}

	// KI-Gegenverkehr
	for (int32 i = 0; i < TrafficPos.Num(); ++i)
	{
		const FVector2D TP = ToMap(TrafficPos[i].X, TrafficPos[i].Y);
		DrawRect(TrafficCols[i], TP.X - 3.f * S, TP.Y - 3.f * S, 6.f * S, 6.f * S);
	}

	// Aktives Ziel als sanft blinkender goldener Punkt auf der Minimap
	FVector2D GoalPos;
	if (Game.GetMinimapGoal(GoalPos))
	{
		const FVector2D GP = ToMap(GoalPos.X, GoalPos.Y);
		const float Pulse = 0.5f + 0.5f * FMath::Sin(static_cast<float>(GetWorld()->GetRealTimeSeconds()) * 5.f);
		const float Ring = (5.f + 3.5f * Pulse) * S;
		DrawRect(FLinearColor(1.f, 0.85f, 0.1f, 0.45f + 0.5f * Pulse), GP.X - Ring, GP.Y - Ring, Ring * 2.f, Ring * 2.f);
		DrawRect(FLinearColor(1.f, 0.95f, 0.35f, 1.f), GP.X - 3.f * S, GP.Y - 3.f * S, 6.f * S, 6.f * S);
	}

	// Spieler-Position + Blickrichtung
	const FVector2D Me = ToMap(PlayerPos.X, PlayerPos.Y);
	const float Rad = FMath::DegreesToRadians(PlayerYaw);
	const FVector2D Nose(Me.X + FMath::Cos(Rad) * 9.f * S, Me.Y + FMath::Sin(Rad) * 9.f * S);
	DrawRect(FLinearColor::White, Me.X - 4.f * S, Me.Y - 4.f * S, 8.f * S, 8.f * S);
	DrawRect(FLinearColor(1.f, 0.2f, 0.2f), Nose.X - 2.5f * S, Nose.Y - 2.5f * S, 5.f * S, 5.f * S);
	Label(TEXT("BAD RADAU"), FLinearColor(0.8f, 0.85f, 0.8f), MapX + 8.f * S, MapY + MapSize - 20.f * S, 0.85f * S);
}

void ASTBHud::DrawFilm(const ASTBGameMode& Game)
{
	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	const float S = FMath::Min(W / 1600.f, H / 900.f);
	UFont* Font = GEngine->GetMediumFont();
	const FLinearColor Gold(0.95f, 0.65f, 0.05f);

	// 1. Echte MP4-Videodatei aus dem Ordner Intro abspielen, falls vorhanden
	if (Game.IsFilmVideo())
	{
		DrawRect(FLinearColor::Black, 0.f, 0.f, W, H);
		if (UMediaTexture* VideoTex = Game.GetFilmVideoTexture())
		{
			DrawTexture(VideoTex, 0.f, 0.f, W, H, 0.f, 0.f, 1.f, 1.f, FLinearColor::White, BLEND_Opaque);
		}
		const FString VideoHint = TEXT("LEERTASTE / ENTER: überspringen");
		float VHintW = 0.f;
		float VHintH = 0.f;
		GetTextSize(VideoHint, VHintW, VHintH, Font, 1.05f * S);
		DrawRect(FLinearColor(0.01f, 0.01f, 0.015f, 0.65f), (W - VHintW) * 0.5f - 20.f * S, H - 44.f * S, VHintW + 40.f * S, 32.f * S);
		DrawText(VideoHint, FLinearColor(0.85f, 0.85f, 0.88f), (W - VHintW) * 0.5f, H - 38.f * S, Font, 1.05f * S);
		return;
	}

	// 2. Lebendige 3D-Kamerafahrt direkt über Bad Radau: weiches Ein-/Ausblenden pro Szene
	const int32 ShotIdx = FMath::Clamp(Game.FilmShotIndex(), 0, 3);
	const float ShotProg = FMath::Clamp(Game.FilmProgress(), 0.f, 1.f);
	const float ShotAlpha = FMath::Clamp(FMath::Min(ShotProg, 1.f - ShotProg) * 10.f, 0.f, 1.f);
	if (ShotAlpha < 0.99f)
	{
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 1.f - ShotAlpha), 0.f, 0.f, W, H);
	}

	// Kino-Balken oben mit Kapitelname und Szenen-Fortschritt
	const float TopBarH = 62.f * S;
	DrawRect(FLinearColor(0.01f, 0.01f, 0.015f, 0.88f), 0.f, 0.f, W, TopBarH);
	DrawRect(FLinearColor(0.95f, 0.65f, 0.05f, 0.8f), 0.f, TopBarH - 2.f * S, W, 2.f * S);
	DrawText(FString::Printf(TEXT("SMALL TOWN BOSS   —   %s"), *Game.FilmTitle()), Gold, 28.f * S, 18.f * S, Font, 1.45f * S);

	const float SegW = 54.f * S;
	const float SegH = 7.f * S;
	const float SegGap = 8.f * S;
	const float BarStartX = W - 28.f * S - (4 * SegW + 3 * SegGap);
	const float BarY = 27.f * S;
	const FString ShotLabel = FString::Printf(TEXT("Szene %d / 4"), ShotIdx + 1);
	float ShotLabelW = 0.f;
	float ShotLabelH = 0.f;
	GetTextSize(ShotLabel, ShotLabelW, ShotLabelH, Font, 1.05f * S);
	DrawText(ShotLabel, FLinearColor(0.8f, 0.8f, 0.8f), BarStartX - ShotLabelW - 18.f * S, 20.f * S, Font, 1.05f * S);
	for (int32 i = 0; i < 4; ++i)
	{
		const float SX = BarStartX + i * (SegW + SegGap);
		DrawRect(FLinearColor(0.22f, 0.22f, 0.24f, 0.9f), SX, BarY, SegW, SegH);
		const float Fill = i < ShotIdx ? 1.f : i == ShotIdx ? ShotProg : 0.f;
		if (Fill > 0.f)
		{
			DrawRect(Gold, SX, BarY, SegW * Fill, SegH);
		}
	}

	// Untertitel-Bereich unten im Kino-Stil
	const float Size = FMath::Max(1.05f, H / 520.f);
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
		if (TextW > W * 0.76f && !Line.IsEmpty())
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
	const float Row = 24.f * Size;
	const float BoxTop = H - Row * (Lines.Num() + 2.3f);
	DrawRect(FLinearColor(0.01f, 0.01f, 0.015f, 0.82f), 0.f, BoxTop, W, H - BoxTop);
	DrawRect(FLinearColor(0.95f, 0.65f, 0.05f, 0.75f), 0.f, BoxTop, W, 2.f * S);
	for (int32 i = 0; i < Lines.Num(); ++i)
	{
		float TextW = 0.f;
		float TextH = 0.f;
		GetTextSize(Lines[i], TextW, TextH, Font, Size);
		const float TX = (W - TextW) * 0.5f;
		const float TY = BoxTop + Row * 0.55f + Row * i;
		DrawText(Lines[i], FLinearColor(0.f, 0.f, 0.f, 0.85f), TX + 2.f, TY + 2.f, Font, Size);
		DrawText(Lines[i], FLinearColor::White, TX, TY, Font, Size);
	}
	const FString Hint = TEXT("LEERTASTE: weiter     |     ENTER: überspringen");
	float HintW = 0.f;
	float HintH = 0.f;
	GetTextSize(Hint, HintW, HintH, Font, Size * 0.72f);
	DrawText(Hint, FLinearColor(0.68f, 0.68f, 0.72f), (W - HintW) * 0.5f, H - Row * 0.95f, Font, Size * 0.72f);
}

void ASTBHud::DrawWake(const ASTBGameMode& Game)
{
	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	const float S = FMath::Min(W / 1600.f, H / 900.f);
	UFont* Font = GEngine->GetMediumFont();
	const FLinearColor Gold(0.95f, 0.65f, 0.05f);

	// Sanfte Kino-Balken oben und unten statt normalem Spiel-HUD
	const float TopBarH = 54.f * S;
	const float BotBarH = 44.f * S;
	DrawRect(FLinearColor(0.01f, 0.01f, 0.015f, 0.86f), 0.f, 0.f, W, TopBarH);
	DrawRect(FLinearColor(0.95f, 0.65f, 0.05f, 0.75f), 0.f, TopBarH - 2.f * S, W, 2.f * S);
	DrawText(TEXT("TAG 1   —   DEIN KINDERZIMMER"), Gold, 28.f * S, 15.f * S, Font, 1.3f * S);

	DrawRect(FLinearColor(0.01f, 0.01f, 0.015f, 0.86f), 0.f, H - BotBarH, W, BotBarH);
	DrawRect(FLinearColor(0.95f, 0.65f, 0.05f, 0.55f), 0.f, H - BotBarH, W, 2.f * S);

	const FString WakeText = Game.WakeLineText();
	if (Game.IsWakeReadyToStand())
	{
		const float BoxW = 540.f * S;
		const float BoxH = 68.f * S;
		const float BX = (W - BoxW) * 0.5f;
		const float BY = H - BotBarH - BoxH - 28.f * S;
		DrawRect(FLinearColor(0.02f, 0.03f, 0.02f, 0.92f), BX, BY, BoxW, BoxH);
		DrawRect(Gold, BX, BY, BoxW, 4.f * S);
		const FString Prompt = TEXT("E  —  Aufstehen und in den Tag starten");
		float PW = 0.f;
		float PH = 0.f;
		GetTextSize(Prompt, PW, PH, Font, 1.35f * S);
		DrawText(Prompt, FLinearColor::White, BX + (BoxW - PW) * 0.5f, BY + (BoxH - PH) * 0.5f, Font, 1.35f * S);
	}
	else if (!WakeText.IsEmpty())
	{
		const float BoxW = FMath::Min(W - 120.f * S, 920.f * S);
		const float BoxH = 136.f * S;
		const float BX = (W - BoxW) * 0.5f;
		const float BY = H - BotBarH - BoxH - 24.f * S;
		DrawRect(FLinearColor(0.015f, 0.015f, 0.025f, 0.92f), BX, BY, BoxW, BoxH);
		DrawRect(Gold, BX, BY, 6.f * S, BoxH);
		DrawText(TEXT("Mama Monika"), Gold, BX + 24.f * S, BY + 16.f * S, Font, 1.3f * S);
		Wrapped(FString::Printf(TEXT("\"%s\""), *WakeText), FLinearColor::White, BX + 24.f * S, BY + 48.f * S, BoxW - 48.f * S, 1.35f * S);
	}
	else
	{
		const FString WaitText = TEXT("Mama kommt ins Zimmer ...");
		float WW = 0.f;
		float WH = 0.f;
		GetTextSize(WaitText, WW, WH, Font, 1.25f * S);
		const float BoxW = WW + 56.f * S;
		const float BoxH = 48.f * S;
		const float BX = (W - BoxW) * 0.5f;
		const float BY = H - BotBarH - BoxH - 24.f * S;
		DrawRect(FLinearColor(0.015f, 0.015f, 0.025f, 0.84f), BX, BY, BoxW, BoxH);
		DrawText(WaitText, FLinearColor(0.88f, 0.88f, 0.92f), BX + 28.f * S, BY + 12.f * S, Font, 1.25f * S);
	}

	const FString Hint = Game.IsWakeReadyToStand()
		? TEXT("E: Aufstehen")
		: TEXT("LEERTASTE: weiter     |     ENTER: überspringen");
	float HintW = 0.f;
	float HintH = 0.f;
	GetTextSize(Hint, HintW, HintH, Font, 1.05f * S);
	DrawText(Hint, FLinearColor(0.72f, 0.72f, 0.76f), (W - HintW) * 0.5f, H - BotBarH + 11.f * S, Font, 1.05f * S);

	const float EyeDark = Game.WakeFadeAlpha();
	if (EyeDark > 0.01f)
	{
		DrawRect(FLinearColor(0.f, 0.f, 0.f, EyeDark), 0.f, 0.f, W, H);
	}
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
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.75f), Left - 40.f * S, 0.f, 640.f * S, H);
	DrawText(TEXT("SMALL TOWN BOSS"), FLinearColor(0.95f, 0.65f, 0.05f), Left, 50.f * S, Font, 3.0f * S);

	float Y = 130.f * S;
	TArray<FString> Note;
	Game.MenuNote().ParseIntoArray(Note, TEXT("\n"), true);
	for (const FString& Line : Note)
	{
		Y += Wrapped(Line, FLinearColor::White, Left, Y, 540.f * S, 1.25f * S);
	}
	Y += 18.f * S;

	TArray<int32> Actions;
	TArray<FString> Labels;
	Game.MenuEntries(Actions, Labels);
	float MouseX = 0.f;
	float MouseY = 0.f;
	const bool bMouse = GetOwningPlayerController()->GetMousePosition(MouseX, MouseY);
	for (int32 i = 0; i < Actions.Num(); ++i)
	{
		const float Tall = 48.f * S;
		const float Box = 540.f * S;
		const bool bOver = bMouse && MouseX >= Left && MouseX <= Left + Box && MouseY >= Y && MouseY <= Y + Tall;
		DrawRect(bOver ? FLinearColor(0.55f, 0.03f, 0.02f, 0.95f) : FLinearColor(0.12f, 0.12f, 0.12f, 0.9f), Left, Y, Box, Tall);
		DrawText(Labels[i], FLinearColor::White, Left + 18.f * S, Y + 12.f * S, Font, 1.35f * S);
		Buttons.Add(FSTBButton{ Left, Y, Box, Tall, MenuButton + Actions[i] });
		Y += Tall + 10.f * S;
	}
}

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
