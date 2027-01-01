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

// Zeichnet komplettes Spiel-HUD, Münzautomat, Dialoge, Läden, Dorf-Register, Statusleiste & Kompass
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
	static constexpr int32 StoreButton = 600000;
	static constexpr int32 ChatButton = 700000;
	static constexpr int32 ChoiceButton = 800000;
	static constexpr int32 TaxiButton = 900000;
	static constexpr int32 EmpireButton = 1100000;
	static constexpr int32 RenameButton = 1200000;
	static constexpr int32 PlotButton = 1300000;
	static constexpr int32 SkillButton = 100000; // + Ast * 10 + Stufe

	virtual void DrawHUD() override;
	int32 ButtonAt(float X, float Y) const; // 0 = daneben, sonst Münzwert in Cent oder eine Taste

private:
	UPROPERTY()
	class UTexture2D* FilmImage = nullptr;
	FString FilmLoaded;
	void DrawFilm(const class ASTBGameMode& Game);
	void DrawWake(const class ASTBGameMode& Game);
	void DrawTree(const class ASTBGameMode& Game);
	void DrawMenu(const class ASTBGameMode& Game);
	void DrawSetup(const class ASTBGameMode& Game);
	void DrawBuild(const class ASTBGameMode& Game);
	void DrawMorning(const class ASTBGameMode& Game);
	void DrawReport(const class ASTBGameMode& Game);
	void DrawPC(const class ASTBGameMode& Game);
	void DrawEmpire(const class ASTBGameMode& Game);
	void DrawMinimap(const class ASTBGameMode& Game);
	void DrawRegister(const class ASTBGameMode& Game, bool bFromPauseMenu);
	void DrawStore(const class ASTBGameMode& Game);
	void DrawPlotMenu(const class ASTBGameMode& Game);
	void DrawVisit(const class ASTBGameMode& Game);
	void DrawDialogue(const class ASTBGameMode& Game);
	void DrawSubtitles(const class ASTBGameMode& Game);
	void DrawBanner(const class ASTBGameMode& Game);
	void DrawBusShift(const class ASTBGameMode& Game);
	void DrawInn(const class ASTBGameMode& Game);
	void DrawGarage(const class ASTBGameMode& Game);
	void DrawJail(const class ASTBGameMode& Game);
	void DrawStatusBar(const class ASTBGameMode& Game);
	void DrawNeedsAndStamina(const class ASTBGameMode& Game);
	void DrawCompass(const class ASTBGameMode& Game);
	void DrawTutorial(const class ASTBGameMode& Game);
	void DrawPrompt(const class ASTBGameMode& Game);
	void DrawBar(float X, float Y, float W, float H, float Pct, float ZoneStart, const FLinearColor& FillColor, const FString& Text, float Scale);
	void DrawBackdrop();
	void Fade(const FString& Screen);
	FString FadeScreen;
	float FadeStart = 0.f;
	float Wrapped(const FString& Text, const FLinearColor& Color, float X, float Y, float MaxWidth, float Size);
	float WrappedLines(const FString& Text, const FLinearColor& Color, float X, float Y, float MaxWidth, float Size);

	TArray<FSTBButton> Buttons;
	void Coin(float CenterX, float CenterY, float Radius, int32 Value, float Scale);
	void Label(const FString& Text, const FLinearColor& Color, float X, float Y, float Size);
	void Key(float X, float Y, float W, float H, int32 Code, const FString& Text, const FLinearColor& Color, float Scale);
};
