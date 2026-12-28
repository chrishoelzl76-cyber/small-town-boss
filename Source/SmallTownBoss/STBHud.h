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

// Zeichnet den Münzautomaten
UCLASS()
class ASTBHud : public AHUD
{
	GENERATED_BODY()

public:
	static constexpr int32 GiveButton = -1;
	static constexpr int32 BackButton = -2;
	static constexpr int32 CardButton = -3;
	static constexpr int32 MenuButton = 200000;
	static constexpr int32 SetupButton = 300000;
	static constexpr int32 BuildButton = 400000;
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
	void DrawBackdrop();             // das Bild hinter Startbildschirm und Auswahl
	void Fade(const FString& Screen); // jeder neue Schirm blendet aus dem Schwarz auf
	FString FadeScreen;
	float FadeStart = 0.f;
	float Wrapped(const FString& Text, const FLinearColor& Color, float X, float Y, float MaxWidth, float Size); // gibt die Höhe zurück

	TArray<FSTBButton> Buttons;
	void Coin(float CenterX, float CenterY, float Radius, int32 Value, float Scale);
	void Label(const FString& Text, const FLinearColor& Color, float X, float Y, float Size);
	void Key(float X, float Y, float W, float H, int32 Code, const FString& Text, const FLinearColor& Color, float Scale);
};
