#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "STBHud.generated.h"

// Ein anklickbares Feld am Bildschirm
struct FSTBButton
{
	float X, Y, W, H;
	int32 Code;
};

// Zeichnet HUD, Münzautomat, Morgenpost, Abrechnung, PC-Menü, Statusleiste und Kompass
UCLASS()
class ASTBHud : public AHUD
{
	GENERATED_BODY()

public:
	static constexpr int32 GiveButton = -1;
	static constexpr int32 BackButton = -2;
	static constexpr int32 CardButton = -3;
	static constexpr int32 ContinueButton = -4;
	static constexpr int32 MenuButton = 200000;
	static constexpr int32 SetupButton = 300000;
	static constexpr int32 BuildButton = 400000;
	static constexpr int32 PCButton = 500000;
	static constexpr int32 SkillButton = 100000; // + Ast * 10 + Stufe (weit über jedem Münzwert)

	virtual void DrawHUD() override;
	int32 ButtonAt(float X, float Y) const; // 0 = daneben, sonst Münzwert in Cent oder eine Taste

private:
	UPROPERTY()
	class UTexture2D* FilmImage = nullptr;
	FString FilmLoaded;
	void DrawFilm(const class ASTBGameMode& Game);
	void DrawTree(const class ASTBGameMode& Game);
	void DrawMenu(const class ASTBGameMode& Game);
	void DrawSetup(const class ASTBGameMode& Game);
	void DrawBuild(const class ASTBGameMode& Game);
	void DrawMorning(const class ASTBGameMode& Game);
	void DrawReport(const class ASTBGameMode& Game);
	void DrawPC(const class ASTBGameMode& Game);
	void DrawStatusBar(const class ASTBGameMode& Game);
	void DrawCompass(const class ASTBGameMode& Game);
	void DrawPrompt(const class ASTBGameMode& Game);
	void DrawBackdrop();             // das Bild hinter Startbildschirm und Auswahl
	void Fade(const FString& Screen); // jeder neue Schirm blendet aus dem Schwarz auf
	FString FadeScreen;
	float FadeStart = 0.f;
	float Wrapped(const FString& Text, const FLinearColor& Color, float X, float Y, float MaxWidth, float Size); // gibt die Höhe zurück
	float WrappedLines(const FString& Text, const FLinearColor& Color, float X, float Y, float MaxWidth, float Size);

	TArray<FSTBButton> Buttons;
	void Coin(float CenterX, float CenterY, float Radius, int32 Value, float Scale);
	void Label(const FString& Text, const FLinearColor& Color, float X, float Y, float Size);
	void Key(float X, float Y, float W, float H, int32 Code, const FString& Text, const FLinearColor& Color, float Scale);
};
