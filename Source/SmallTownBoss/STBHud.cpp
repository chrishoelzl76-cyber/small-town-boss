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
	if (Game && Canvas && Game->IsFilm() && GetOwningPlayerController() == GetWorld()->GetFirstPlayerController())
	{
		DrawFilm(*Game);
		return;
	}
	if (!Game || !Canvas || !Game->GetTill().bOpen || GetOwningPlayerController() != GetWorld()->GetFirstPlayerController())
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
