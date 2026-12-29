// Freundschaft, Liebe, Familie und das eigene Haus.
#include "STBGameMode.h"
#include "STBAudio.h"
#include "STBHud.h"
#include "STBLines.h"
#include "STBShapes.h"
#include "STBWalker.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Misc/ConfigCacheIni.h"

using namespace STBLines;

namespace
{
	// Wer als Partner in Frage kommt, und was die Person bei jedem Schritt sagt
	struct FSTBLover { int32 Figure; const TCHAR* Date; const TCHAR* Couple; const TCHAR* MoveIn; const TCHAR* Wedding; const TCHAR* Baby; const TCHAR* Home; };
	const FSTBLover Lovers[] =
	{
		{ Alex,
			TEXT("Ein Date? Mit mir? Ich zieh sogar eine saubere Hose an."), TEXT("Zusammen? Endlich fragst du. Ich warte seit der dritten Klasse."), TEXT("Ich bring nur drei Kisten und eine schlechte Idee mit."), TEXT("Ja! Und zum Essen gibt es Leberkäs, keine Widerrede."), TEXT("Ein kleines Chaos mehr? Ich bin dabei."), TEXT("Na, du? Ich hab nichts angezündet, versprochen.") },
		{ Jessi,
			TEXT("Ein Date? Nach der Schicht, beim See. Sei pünktlich."), TEXT("Zusammen, meinetwegen. Aber am Radio dreh ich."), TEXT("Ich zieh ein. Mein Motorrad kommt mit ins Wohnzimmer."), TEXT("Ja. Ganz in Weiß komm ich aber nicht."), TEXT("Ein Zwerg mit Helm. Das gefällt mir."), TEXT("Da bist du ja. Ich hab den Kaffee warm gehalten.") },
		{ Amara,
			TEXT("Sehr gern. Aber nur, wenn du vorher geschlafen hast."), TEXT("Ja. Ich fühle mich hier zum ersten Mal richtig daheim."), TEXT("Gut, ich ziehe ein. Die Hausapotheke richte ich ein."), TEXT("Ja, ich will. Mein Puls ist übrigens viel zu hoch."), TEXT("Ein Kind in Bad Radau. Dann sind wir wirklich von hier."), TEXT("Schön, dass du da bist. Hast du genug getrunken?") },
		{ Lisa,
			TEXT("Ein Date? Ohne Aufnahmegerät, versprochen."), TEXT("Ja. Das schreibe ich nicht in die Zeitung."), TEXT("Ich ziehe ein. Mein Archiv braucht nur ein halbes Zimmer."), TEXT("Ja! Die Schlagzeile mache ich selber."), TEXT("Ein Baby. Die beste Geschichte meines Lebens."), TEXT("Hallo du. Ich hab heute nichts recherchiert, fast nichts.") },
		{ Nicole,
			TEXT("Ein Date? Ich frag die Nachbarin wegen dem Kleinen."), TEXT("Ja. Mein Bub mag dich auch, das zählt doppelt."), TEXT("Wir ziehen ein. Zu zweit, das weißt du."), TEXT("Ja, ich will. Die Frisur mache ich mir selber."), TEXT("Noch eins? Na gut, Herzerl."), TEXT("Schön, dass du heimkommst. Deine Haare, da müssen wir reden.") },
		{ Toni,
			TEXT("Ein Date? Ich wasch mir sogar die Hände."), TEXT("Zusammen. Ja. Das passt wie ein neuer Zahnriemen."), TEXT("Ich zieh ein. Die Garage gehört mir."), TEXT("Ja. Mein Bruder hätte sich gefreut."), TEXT("Ein Kind. Ich bau ihm ein Tretauto."), TEXT("Da bist du. Dein Bus klang heute gut.") },
		{ Franzi,
			TEXT("Ein Date? Ich sing auch nur ein einziges Lied."), TEXT("Ja! Das gibt mindestens sieben Strophen."), TEXT("Ich zieh ein, die Gitarre auch. Sie ist sehr ruhig."), TEXT("Ja, und die Hochzeitsmusik mache ich nicht selber, fast."), TEXT("Endlich jemand, der meine Lieder nicht abdrehen kann."), TEXT("Da ist ja meine Muse. Ich hab was Neues.") },
		{ Dominik,
			TEXT("Ein Date? Mit mir? Okay. Ich zahl nicht mit Vaters Karte."), TEXT("Ja. Sag meinem Vater, ich hab das selber entschieden."), TEXT("Ich zieh aus der Villa aus. Zu dir. Freiwillig."), TEXT("Ja. Und mein Vater darf kommen, wenn er sich benimmt."), TEXT("Ich werde ein besserer Vater als meiner."), TEXT("Hey. Ich hab gekocht. Also bestellt.") },
	};

	const FSTBLover* LoverOf(int32 Figure)
	{
		for (const FSTBLover& Lover : Lovers)
		{
			if (Lover.Figure == Figure)
			{
				return &Lover;
			}
		}
		return nullptr;
	}

	struct FSTBPart { const TCHAR* Name; int32 Price; int32 Needs; }; // Needs: Bauteil davor, -1 = keins
	const FSTBPart HouseParts[] =
	{
		{ TEXT("Baugrund"), 5000, -1 },
		{ TEXT("Fundament"), 3000, 0 },
		{ TEXT("Wände und Fenster"), 8000, 1 },
		{ TEXT("Dach"), 6000, 2 },
		{ TEXT("Küche"), 4000, 3 },
		{ TEXT("Wohnzimmer"), 3000, 3 },
		{ TEXT("Schlafzimmer"), 3000, 3 },
		{ TEXT("Kinderzimmer"), 2500, 3 },
		{ TEXT("Garten"), 2000, 0 },
		{ TEXT("Garage"), 4000, 0 },
	};
	constexpr int32 HousePartCount = 10;

	const FLinearColor WallColors[] = { FLinearColor(0.75f, 0.55f, 0.2f), FLinearColor(0.75f, 0.75f, 0.7f), FLinearColor(0.2f, 0.4f, 0.25f), FLinearColor(0.55f, 0.15f, 0.1f) };
	const FLinearColor RoofColors[] = { FLinearColor(0.35f, 0.05f, 0.02f), FLinearColor(0.04f, 0.04f, 0.05f), FLinearColor(0.02f, 0.12f, 0.25f) };

	const FVector PlotAt(2800.f, 3200.f, 0.f);
	const FVector BuildSign(2800.f, 2450.f, 90.f);
	const FVector PartnerSpot(2600.f, 3150.f, -5.f);
	const FVector CradleSpot(3150.f, 3350.f, 90.f);

	void SaveValue(const FString& Sec, const TCHAR* Key, int32 Value)
	{
		GConfig->SetInt(*Sec, Key, Value, GGameUserSettingsIni);
	}
}

void ASTBGameMode::SaveLife()
{
	SaveValue(SlotSection(), TEXT("Haus"), HouseMask);
	SaveValue(SlotSection(), TEXT("HausWand"), WallColor);
	SaveValue(SlotSection(), TEXT("HausDach"), RoofColor);
	SaveValue(SlotSection(), TEXT("Partner"), LovePartner);
	SaveValue(SlotSection(), TEXT("Beziehung"), LoveStage);
	SaveValue(SlotSection(), TEXT("LiebeTag"), LoveDay);
	SaveValue(SlotSection(), TEXT("BabyTag"), BabyDay);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void ASTBGameMode::LoadLife()
{
	GConfig->GetInt(*SlotSection(), TEXT("Haus"), HouseMask, GGameUserSettingsIni);
	GConfig->GetInt(*SlotSection(), TEXT("HausWand"), WallColor, GGameUserSettingsIni);
	GConfig->GetInt(*SlotSection(), TEXT("HausDach"), RoofColor, GGameUserSettingsIni);
	GConfig->GetInt(*SlotSection(), TEXT("Partner"), LovePartner, GGameUserSettingsIni);
	GConfig->GetInt(*SlotSection(), TEXT("Beziehung"), LoveStage, GGameUserSettingsIni);
	GConfig->GetInt(*SlotSection(), TEXT("LiebeTag"), LoveDay, GGameUserSettingsIni);
	GConfig->GetInt(*SlotSection(), TEXT("BabyTag"), BabyDay, GGameUserSettingsIni);
	WallColor = FMath::Clamp(WallColor, 0, 3);
	RoofColor = FMath::Clamp(RoofColor, 0, 2);
	if (!LoverOf(LovePartner))
	{
		LovePartner = -1;
		LoveStage = 0;
	}
}

void ASTBGameMode::ResetLife()
{
	HouseMask = 0;
	WallColor = 0;
	RoofColor = 0;
	LovePartner = -1;
	LoveStage = 0;
	LoveDay = 0;
	BabyDay = 0;
	SaveLife();
}

int32 ASTBGameMode::LifeBonus() const
{
	// Jeder Raum, Garten und Garage bringen etwas, eine Partnerschaft auch
	int32 Bonus = LoveStage >= 2 ? 40 : 0;
	for (int32 i = 4; i < HousePartCount; ++i)
	{
		if (HouseMask & (1 << i))
		{
			Bonus += 20;
		}
	}
	return Bonus;
}

FString ASTBGameMode::BuildLabel(int32 Part) const
{
	const FSTBPart& Item = HouseParts[Part];
	if (HouseMask & (1 << Part))
	{
		return FString::Printf(TEXT("%d   %s: fertig"), (Part + 1) % 10, Item.Name);
	}
	if (Item.Needs >= 0 && !(HouseMask & (1 << Item.Needs)))
	{
		return FString::Printf(TEXT("%d   %s: zuerst %s"), (Part + 1) % 10, Item.Name, HouseParts[Item.Needs].Name);
	}
	return FString::Printf(TEXT("%d   %s: %d Euro"), (Part + 1) % 10, Item.Name, Item.Price);
}

void ASTBGameMode::BuyPart(int32 Part)
{
	const FSTBPart& Item = HouseParts[Part];
	if ((HouseMask & (1 << Part)) || (Item.Needs >= 0 && !(HouseMask & (1 << Item.Needs))))
	{
		return;
	}
	if (Account < Item.Price)
	{
		Tell(TEXT("Dafür reicht dein Konto nicht."), FColor::Red);
		return;
	}
	Account -= Item.Price;
	HouseMask |= 1 << Part;
	if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("muenze"), 0.6f); }
	SaveLife();
	SaveGame();
	AddXP(60);
	RefreshHouse();
}

void ASTBGameMode::RefreshHouse()
{
	for (const TWeakObjectPtr<AActor>& Piece : HousePieces)
	{
		if (Piece.IsValid())
		{
			Piece->Destroy();
		}
	}
	HousePieces.Reset();
	if (HouseSolidStart < 0)
	{
		HouseSolidStart = Solids.Num();
	}
	Solids.SetNum(HouseSolidStart);

	UWorld* World = GetWorld();
	auto Box = [this, World](float X, float Y, float Z, const FVector& Size, const FLinearColor& Color)
	{
		HousePieces.Add(STBShapes::Box(World, PlotAt + FVector(X, Y, Z), Size, Color, false));
	};
	auto Solid = [this](float X, float Y, float HalfX, float HalfY)
	{
		const float Ox = static_cast<float>(PlotAt.X) + X;
		const float Oy = static_cast<float>(PlotAt.Y) + Y;
		Solids.Add(FSTBRect{ Ox - HalfX, Oy - HalfY, Ox + HalfX, Oy + HalfY });
	};
	auto Has = [this](int32 Part) { return (HouseMask & (1 << Part)) != 0; };

	const FLinearColor Wood(0.22f, 0.1f, 0.03f);
	const FLinearColor White(0.75f, 0.75f, 0.72f);
	const FLinearColor Black(0.01f, 0.01f, 0.01f);

	// Tafel an der Straße und Weg zum Grund
	Box(-120, -760, 90, FVector(12, 12, 180), Wood);
	Box(-120, -760, 200, FVector(260, 12, 80), FLinearColor(0.9f, 0.7f, 0.0f));
	Box(0, -900, 0, FVector(200, 900, 2), FLinearColor(0.2f, 0.15f, 0.08f));
	if (!Has(0))
	{
		return;
	}
	for (const float X : { -700.f, -350.f, 350.f, 700.f })
	{
		Box(X, -600, 40, FVector(14, 14, 80), Wood);
		Box(X, 600, 40, FVector(14, 14, 80), Wood);
	}
	if (Has(1))
	{
		Box(0, 0, 2, FVector(1000, 800, 6), FLinearColor(0.3f, 0.3f, 0.3f));
	}
	if (Has(2))
	{
		const FLinearColor Wall = WallColors[WallColor];
		// vorne mit Türöffnung in der Mitte
		for (const float X : { -300.f, 300.f })
		{
			Box(X, -400, 150, FVector(400, 20, 300), Wall);
			Box(X, -412, 160, FVector(130, 4, 100), FLinearColor(0.35f, 0.6f, 0.9f));
			Solid(X, -400, 200, 15);
		}
		Box(0, -400, 265, FVector(200, 20, 70), Wall);
		Box(0, 400, 150, FVector(1000, 20, 300), Wall);
		Box(-500, 0, 150, FVector(20, 800, 300), Wall);
		Box(500, 0, 150, FVector(20, 800, 300), Wall);
		Solid(0, 400, 500, 15);
		Solid(-500, 0, 15, 400);
		Solid(500, 0, 15, 400);
	}
	if (Has(3))
	{
		const FLinearColor Roof = RoofColors[RoofColor];
		Box(0, 0, 315, FVector(1100, 900, 30), Roof);
		Box(0, 0, 355, FVector(900, 640, 50), Roof);
		Box(0, 0, 400, FVector(650, 360, 45), Roof);
	}
	if (Has(4))
	{
		Box(-440, -150, 45, FVector(90, 300, 90), White);
		Box(-440, -200, 93, FVector(70, 70, 6), Black);
		Box(-440, 40, 90, FVector(90, 70, 180), White);
		Solid(-440, -110, 50, 190);
	}
	if (Has(5))
	{
		Box(-330, 320, 35, FVector(240, 90, 50), FLinearColor(0.35f, 0.03f, 0.02f));
		Box(-330, 370, 90, FVector(240, 30, 70), FLinearColor(0.35f, 0.03f, 0.02f));
		Box(-330, 180, 40, FVector(110, 70, 8), Wood);
		Solid(-330, 330, 125, 60);
	}
	if (Has(6))
	{
		Box(100, 300, 30, FVector(220, 170, 40), Wood);
		Box(100, 300, 58, FVector(210, 160, 18), White);
		Box(100, 360, 72, FVector(160, 40, 14), FLinearColor(0.02f, 0.12f, 0.4f));
		Solid(100, 300, 115, 90);
	}
	if (Has(7))
	{
		Box(420, 300, 40, FVector(110, 80, 50), Wood);
		Box(420, 300, 68, FVector(95, 66, 8), White);
		Box(440, 120, 20, FVector(30, 30, 30), FLinearColor(0.9f, 0.5f, 0.0f));
		Box(400, 90, 14, FVector(22, 22, 22), FLinearColor(0.05f, 0.3f, 0.8f));
		if (BabyDay > 0 && Day >= BabyDay)
		{
			Box(415, 300, 80, FVector(45, 24, 18), FLinearColor(0.6f, 0.7f, 0.9f));
			Box(450, 300, 84, FVector(22, 22, 20), FLinearColor(0.65f, 0.35f, 0.22f));
		}
		Solid(420, 300, 60, 45);
	}
	if (Has(8))
	{
		for (int32 i = 0; i < 6; ++i)
		{
			const float X = -620.f + i * 80.f;
			Box(X, -520, 14, FVector(20, 20, 28), FLinearColor(0.05f, 0.3f, 0.08f));
			Box(X, -520, 34, FVector(16, 16, 14), i % 2 == 0 ? FLinearColor(0.8f, 0.05f, 0.1f) : FLinearColor(0.9f, 0.7f, 0.0f));
		}
		Box(620, -450, 110, FVector(30, 30, 220), Wood);
		Box(620, -450, 260, FVector(170, 170, 130), FLinearColor(0.04f, 0.22f, 0.04f));
		Solid(620, -450, 25, 25);
	}
	if (Has(9))
	{
		Box(760, 100, 130, FVector(20, 500, 260), White);
		Box(640, 340, 130, FVector(260, 20, 260), White);
		Box(640, 100, 270, FVector(280, 520, 20), RoofColors[RoofColor]);
		Box(640, 80, 60, FVector(170, 320, 60), FLinearColor(0.5f, 0.02f, 0.02f));
		Box(640, 60, 110, FVector(150, 170, 50), FLinearColor(0.35f, 0.6f, 0.9f));
		Solid(760, 100, 15, 250);
		Solid(640, 340, 130, 15);
		Solid(640, 80, 90, 165);
	}
}

void ASTBGameMode::RefreshLife()
{
	RefreshHouse();
	RefreshPeople();
	RefreshWorld();
	if (HomePartner >= 0)
	{
		RemovePuppet(HomePartner, PartnerSpot);
		HomePartner = -1;
	}
	if (LoveStage >= 3 && LovePartner >= 0)
	{
		SpawnPuppet(PartnerSpot, -90.f, LovePartner, false);
		HomePartner = LovePartner;
	}
	if (ASTBWalker* Walker = HomeWalker.Get())
	{
		if (bOutside && !bInn && !bGarage && Store < 0)
		{
			SetTownWalls(Walker);
		}
	}
}

void ASTBGameMode::CloseBuild(APlayerController* PC)
{
	bBuildMenu = false;
	SetCursor(PC, false);
	if (ASTBWalker* Walker = HomeWalker.Get())
	{
		Walker->bFrozen = false;
	}
}

// Baugrund, Partner daheim und Wiege. Wahr, wenn hier gerade etwas davon dran ist.
bool ASTBGameMode::UpdateHome(APlayerController* PC, ASTBWalker* Walker, const FVector& Here)
{
	if (bBuildMenu)
	{
		int32 Choice = -1;
		const FKey Numbers[HousePartCount] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine, EKeys::Zero };
		for (int32 i = 0; i < HousePartCount; ++i)
		{
			if (PC->WasInputKeyJustPressed(Numbers[i]))
			{
				Choice = i;
			}
		}
		float MouseX = 0.f;
		float MouseY = 0.f;
		const ASTBHud* Hud = Cast<ASTBHud>(PC->GetHUD());
		const int32 Code = Hud && PC->WasInputKeyJustPressed(EKeys::LeftMouseButton) && PC->GetMousePosition(MouseX, MouseY) ? Hud->ButtonAt(MouseX, MouseY) : 0;
		if (Code >= ASTBHud::BuildButton)
		{
			Choice = Code - ASTBHud::BuildButton;
		}
		GEngine->AddOnScreenDebugMessage(3, 0.f, FColor::White, TEXT(""));
		if (PC->WasInputKeyJustPressed(EKeys::E) || Choice == 12)
		{
			CloseBuild(PC);
		}
		else if (Choice == 10 || Choice == 11)
		{
			int32& Shade = Choice == 10 ? WallColor : RoofColor;
			Shade = (Shade + 1) % (Choice == 10 ? 4 : 3);
			SaveLife();
			RefreshHouse();
			SetTownWalls(Walker);
		}
		else if (Choice >= 0 && Choice < HousePartCount)
		{
			BuyPart(Choice);
			SetTownWalls(Walker);
		}
		return true;
	}

	if (FVector::Dist2D(Here, BuildSign) < 260.f)
	{
		GEngine->AddOnScreenDebugMessage(3, 0.f, FColor::White, TEXT("E: dein Haus bauen"));
		if (PC->WasInputKeyJustPressed(EKeys::E))
		{
			bBuildMenu = true;
			SetCursor(PC, true);
			Walker->bFrozen = true;
			GEngine->ClearOnScreenDebugMessages();
		}
		return true;
	}
	if (HomePartner >= 0 && FVector::Dist2D(Here, PartnerSpot) < 200.f)
	{
		GEngine->AddOnScreenDebugMessage(3, 0.f, FColor::White, FString::Printf(TEXT("E: mit %s reden"), Figures[HomePartner].Name));
		if (PC->WasInputKeyJustPressed(EKeys::E))
		{
			StartChat(HomePartner, FVector(PartnerSpot.X, PartnerSpot.Y, 90.f));
			if (const FSTBLover* Lover = LoverOf(HomePartner))
			{
				SayTown(Lover->Home);
			}
		}
		return true;
	}
	if (BabyDay > 0 && Day >= BabyDay && FVector::Dist2D(Here, CradleSpot) < 180.f)
	{
		GEngine->AddOnScreenDebugMessage(3, 0.f, FColor::White, TEXT("E: das Baby wiegen"));
		if (PC->WasInputKeyJustPressed(EKeys::E))
		{
			bFit = true;
			Walker->WalkSpeed = 620.f;
			Tell(TEXT("Das Baby gluckst. Du gehst gleich leichter."), FColor::Green);
		}
		return true;
	}
	return false;
}

// Was die Figur beim Reden zusätzlich anbietet (Tasten 6 und 7)
FString ASTBGameMode::LoveOptions(int32 Figure) const
{
	FString Options = Figures[Figure].bChild ? FString() : FString(TEXT("   6: Geschenk (10 Euro)"));
	const FSTBLover* Lover = LoverOf(Figure);
	if (!Lover || (LovePartner >= 0 && LovePartner != Figure))
	{
		return Options;
	}
	if (LovePartner < 0)
	{
		Options += Hearts[Figure] >= 4 ? TEXT("   7: Auf ein Date einladen (30 Euro)") : TEXT("   (Date ab 4 Herzen)");
	}
	else if (LoveStage == 1)
	{
		Options += TEXT("   7: Willst du mit mir zusammen sein?");
	}
	else if (LoveStage == 2)
	{
		Options += TEXT("   7: Zieh bei mir ein");
	}
	else if (LoveStage == 3)
	{
		Options += TEXT("   7: Heiratsantrag (3.000 Euro)");
	}
	else if (LoveStage == 4 && BabyDay == 0)
	{
		Options += TEXT("   7: Über ein Baby reden");
	}
	return Options;
}

void ASTBGameMode::GiveGift(int32 Figure)
{
	if (Figures[Figure].bChild)
	{
		return;
	}
	if (GiftDay.Num() < FigureCount)
	{
		GiftDay.Init(0, FigureCount);
	}
	if (GiftDay[Figure] == Day)
	{
		Tell(TEXT("Heute hast du schon etwas geschenkt. Morgen wieder."), FColor::Yellow);
		return;
	}
	if (Account < 10)
	{
		Tell(TEXT("Dafür reicht dein Konto nicht."), FColor::Red);
		return;
	}
	Account -= 10;
	GiftDay[Figure] = Day;
	Hearts[Figure] = FMath::Min(5, Hearts[Figure] + 1);
	SayTown(Figures[Figure].Happy[Day % 2]);
	Tell(FString::Printf(TEXT("Freundschaft mit %s: %d/5"), Figures[Figure].Name, Hearts[Figure]), FColor::Green);
	SaveGame();
}

void ASTBGameMode::LoveStep(int32 Figure)
{
	const FSTBLover* Lover = LoverOf(Figure);
	if (!Lover || (LovePartner >= 0 && LovePartner != Figure))
	{
		return;
	}
	if (LovePartner == Figure && LoveDay == Day)
	{
		Tell(TEXT("Nicht alles an einem Tag. Frag morgen wieder."), FColor::Yellow);
		return;
	}
	const TCHAR* Answer = nullptr;
	FString Note;
	if (LovePartner < 0)
	{
		if (Hearts[Figure] < 4 || Account < 30)
		{
			Tell(TEXT("Dafür brauchst du 4 Herzen und 30 Euro."), FColor::Yellow);
			return;
		}
		Account -= 30;
		LovePartner = Figure;
		LoveStage = 1;
		Answer = Lover->Date;
		Note = TEXT("Ihr wart auf eurem ersten Date.");
	}
	else if (LoveStage == 1)
	{
		LoveStage = 2;
		Answer = Lover->Couple;
		Note = TEXT("Ihr seid jetzt zusammen.");
	}
	else if (LoveStage == 2)
	{
		const int32 Needed = (1 << 2) | (1 << 3) | (1 << 6);
		if ((HouseMask & Needed) != Needed)
		{
			Tell(TEXT("Zuerst braucht dein Haus Wände, Dach und Schlafzimmer."), FColor::Yellow);
			return;
		}
		LoveStage = 3;
		Answer = Lover->MoveIn;
		Note = TEXT("Ihr wohnt jetzt zusammen. Schau in deinem Haus vorbei.");
	}
	else if (LoveStage == 3)
	{
		if (Account < 3000)
		{
			Tell(TEXT("Die Hochzeit kostet 3.000 Euro."), FColor::Yellow);
			return;
		}
		Account -= 3000;
		LoveStage = 4;
		Ruf = FMath::Min(100, Ruf + 10);
		Answer = Lover->Wedding;
		Note = TEXT("HOCHZEIT! Ganz Bad Radau feiert mit. (Ruf +10)");
	}
	else if (LoveStage == 4 && BabyDay == 0)
	{
		if (!(HouseMask & (1 << 7)))
		{
			Tell(TEXT("Zuerst braucht dein Haus ein Kinderzimmer."), FColor::Yellow);
			return;
		}
		BabyDay = Day + 6;
		Answer = Lover->Baby;
		Note = TEXT("In sechs Tagen seid ihr zu dritt.");
	}
	else
	{
		return;
	}
	LoveDay = Day;
	SayTown(Answer);
	Tell(Note, FColor::Green);
	SaveLife();
	SaveGame();
	AddXP(80);
	RefreshLife();
}
