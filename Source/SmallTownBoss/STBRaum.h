#pragma once

#include "CoreMinimal.h"
#include "STBProps.h"
#include "STBWalker.h"

class ASTBGameMode;

// Aussehen eines Raums; die Grundwerte ergeben die Wirtsstube
struct FSTBStil
{
	enum ERueckwand { Bruchstein, Ziegel, Kacheln, Bretter, Kassetten, Streifen };
	enum ELicht { Kerzenrad, Haengelampen, Deckenfelder };

	ERueckwand Rueckwand = Bruchstein;
	FLinearColor RueckFarbe = FLinearColor(0.24f, 0.19f, 0.13f);
	bool bHolzdecke = true;   // sonst heller Putz
	bool bBalken = true;      // Deckenbalken und Fachwerk
	ELicht Licht = Kerzenrad;
	FLinearColor Schirm = FLinearColor(0.45f, 0.27f, 0.06f);   // Lampenschirme
	FLinearColor Vertaefelung = FLinearColor(0.28f, 0.125f, 0.04f);
	bool bSteinboden = false; // raue Steinplatten statt glatter Fliesen
	bool bVorhang = true;
	FLinearColor Vorhang = FLinearColor(0.30f, 0.02f, 0.015f);
	FLinearColor Boden2 = FLinearColor(0.f, 0.f, 0.f, 0.f);    // zweite Fliesenfarbe (Schachbrett), Alpha 0 = nur Helligkeit
};

// Ein Innenraum im Stil der Wirtsstube: alle Teile mit derselben Oberfläche werden gesammelt
// und am Ende auf einmal aufgestellt.
struct FSTBRaum
{
	struct FTeil
	{
		FSTBShape Shape;
		FString Surface;
		FLinearColor Color;
		float Rough = 0.6f;
		float Glow = 0.f;
	};

	FVector At = FVector::ZeroVector;
	// Zeiger, damit ein mit In() geholtes Teil gültig bleibt, wenn weitere dazukommen (sonst Absturz)
	TMap<FString, TSharedPtr<FTeil>> Parts;

	explicit FSTBRaum(const FVector& InAt) : At(InAt) {}

	FSTBShape& In(const TCHAR* Surface, const FLinearColor& Color, float Rough = 0.6f, float Glow = 0.f);

	// Kiste und Säule: Holztöne bekommen Maserung, alles andere weichen Anstrich
	void Box(float X, float Y, float Z, const FVector& Size, const FLinearColor& Color);
	void Cyl(float X, float Y, float Z, const FVector& Size, const FLinearColor& Color);

	// Boden, Wände, Balken, Fenster, Vorhänge, Tür, Wandlampen
	void Shell(float MinX, float MaxX, float HalfY, float Height, const FLinearColor& Floor, const FLinearColor& Wall, bool bPlanks, const FSTBStil& Stil = FSTBStil());

	// Wandregal mit Brettern; Yaw = Richtung, in die das Regal schaut
	enum EWare { Glaeser, Brote, Flaschen, Schachteln, Buecher, Dosen, Vasen };
	void Shelf(const FVector& Foot, float Yaw, float Width, float Height, EWare Ware, int32 Seed);

	void Plant(float X, float Y);
	void Rug(float X, float Y, float SizeX, float SizeY, const FLinearColor& Color);
	void Picture(const FVector& Center, float Yaw, float W, float H, const FLinearColor& Color);
	void Clock(const FVector& Center, float Yaw);
	void Chair(float X, float Y, float Yaw, const FLinearColor& Seat);
	// Polstersofa; Yaw = Richtung, in die man sitzt
	void Sofa(float X, float Y, float Yaw, float Length, const FLinearColor& Color);
	void Crate(float X, float Y, float Z, const FLinearColor& Fruit);
	// Theke mit Holzkassetten, Farbstreifen und Platte; Länge entlang Y
	void Counter(float X, float Y, float Length, const FLinearColor& Accent);
	void Table(float X, float Y, float Radius, float Height);

	void Spawn(ASTBGameMode* Mode, TArray<TWeakObjectPtr<AActor>>* Made = nullptr) const;
	// wo Möbel stehen und man nicht durchgehen kann (Weltkoordinaten)
	TArray<FSTBRect> Blockers() const;
};
