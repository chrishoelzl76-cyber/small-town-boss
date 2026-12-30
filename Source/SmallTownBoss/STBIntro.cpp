// Der Einstieg: Film zur gewählten Geschichte, Aufwachen im Kinderzimmer, Fähigkeitenbaum.
#include "STBGameMode.h"
#include "STBAudio.h"
#include "STBHud.h"
#include "STBLines.h"
#include "STBWalker.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "FileMediaSource.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "MediaPlayer.h"
#include "MediaSoundComponent.h"
#include "MediaTexture.h"
#include "Misc/Paths.h"

using namespace STBLines;

namespace
{
	constexpr int32 XPPerPoint = 200; // so viel Erfahrung gibt einen Punkt

	const FVector BedRoom(-7000.f, -7000.f, 0.f); // wie das Kinderzimmer

	struct FSTBShot
	{
		const TCHAR* Picture; // Datei im Ordner Intro, "betrieb" = Bild zur Branche
		const TCHAR* Text;    // wird vom Radio erzählt
	};

	const FSTBShot Films[3][4] =
	{
		{
			{ TEXT("stadt"), TEXT("Das ist Bad Radau. Eine Kirche, ein Wirtshaus und kein Geheimnis, das länger als einen Tag hält.") },
			{ TEXT("fest"), TEXT("Jetzt ist der Opa tot. Alle warten bei der Testamentseröffnung auf das Sparbuch.") },
			{ TEXT("betrieb"), TEXT("Du bekommst einen Schlüsselbund, seinen alten Betrieb und einen Ordner voller Mahnungen.") },
			{ TEXT("titel"), TEXT("Achtzigtausend Euro Schulden, und niemand weiß, wofür. Jetzt bist du der Chef.") },
		},
		{
			{ TEXT("bus"), TEXT("Du wolltest in der Großstadt groß werden. Zurück kommst du mit einem Koffer und zweihundert Euro.") },
			{ TEXT("stadt"), TEXT("Es regnet. Der Erste, der dich in Bad Radau erkennt, lacht.") },
			{ TEXT("betrieb"), TEXT("Also fängst du klein an. Mit dem, was da ist, und dem, was keiner mehr wollte.") },
			{ TEXT("titel"), TEXT("Die ganze Stadt redet über dich. Zeig ihnen, dass sie sich irren.") },
		},
		{
			{ TEXT("zimmer"), TEXT("Ein Abend im Kinderzimmer. Du schaust am Computer auf die Zahlen, und unten schreit der Papa.") },
			{ TEXT("haus"), TEXT("Fünfhunderttausend Euro. Am nächsten Morgen weiß es schon die Bäckerei.") },
			{ TEXT("betrieb"), TEXT("Du willst trotzdem selber etwas aufbauen. Geld ersetzt aber kein Können.") },
			{ TEXT("fest"), TEXT("Verwandte, Vereine und Erfinder stehen Schlange. Wer mag dich, und wer dein Geld?") },
		},
	};

	const TCHAR* const WakeFirst = TEXT("Guten Morgen! Aufstehen, du Murmeltier, es ist schon halb acht.");
	const TCHAR* const WakeStory[3] =
	{
		TEXT("Heute ist der Tag. Dein Opa hätte gewollt, dass du pünktlich aufsperrst."),
		TEXT("Schön, dass du wieder da bist. Wie lange bleibst du eigentlich?"),
		TEXT("Unten stehen schon drei Leute, die alle behaupten, mit dir verwandt zu sein."),
	};
	const TCHAR* const WakeFood = TEXT("Hast du was gegessen?");
	const TCHAR* const WakeLast = TEXT("Dann raus aus den Federn. Ich mach dir ein Jausenbrot.");
	constexpr int32 WakeCount = 4;

	const TCHAR* WakeText(int32 Index, int32 Story)
	{
		return Index == 0 ? WakeFirst : Index == 1 ? WakeStory[Story] : Index == 2 ? WakeFood : WakeLast;
	}

	// Allgemein
	const TCHAR* const TalkTexts[5] =
	{
		TEXT("Gutes Mundwerk: gute Taten bringen 1 Ruf mehr"),
		TEXT("Trinkgeldgesicht: jeden Tag 60 Euro Trinkgeld extra"),
		TEXT("Dorfliebling: jeden Morgen 1 Ruf dazu"),
		TEXT("Dicke Haut: du verlierst nur halb so viel Ruf"),
		TEXT("Ehrenbürger: jeden Morgen 2 Ruf dazu"),
	};
	const TCHAR* const LifeTexts[5] =
	{
		TEXT("Schnell gelernt: ein Viertel mehr Erfahrung"),
		TEXT("Flinke Beine: zu Fuß immer schnell"),
		TEXT("Stammkundschaft: jeden Tag 100 Euro extra"),
		TEXT("Steuerfuchs: nur halbe Abgaben"),
		TEXT("Lebenskünstler: die Hälfte mehr Erfahrung"),
	};
	// Je Branche: 0 Bus und Taxi, 1 Wirtshaus, 2 Werkstatt
	const TCHAR* const CraftNames[3] = { TEXT("Am Steuer"), TEXT("Küche und Schank"), TEXT("Schrauben") };
	const TCHAR* const CraftTexts[3][5] =
	{
		{
			TEXT("Sanfter Fuß: dein Bus nutzt sich nur halb so schnell ab"),
			TEXT("Gut geschmiert: dein Bus bleibt viel seltener liegen"),
			TEXT("Pünktlichkeitsprofi: pünktlich gibt 3 statt 2 Euro je Gast"),
			TEXT("Spritsparer: nur halb so viel Diesel"),
			TEXT("Gute Quellen: Busreparatur halb so teuer"),
		},
		{
			TEXT("Ruhige Hand: das Glas füllt sich langsamer, weniger Verschütten"),
			TEXT("Flinke Pfanne: das Essen ist ein Viertel schneller fertig"),
			TEXT("Nichts brennt an: doppelt so lange Zeit an der Pfanne"),
			TEXT("Starker Arm: Raufbolde fliegen schon beim zweiten Griff"),
			TEXT("Haubenküche: 3 Euro Trinkgeld von jedem Gast"),
		},
		{
			TEXT("Ruhige Hand: die Anzeige beim Reparieren läuft langsamer"),
			TEXT("Gute Quellen: Ersatzteile halb so teuer"),
			TEXT("Blaulicht: beim Abschleppen 60 Sekunden mehr Zeit"),
			TEXT("Schmiergeld vom Kunden: 15 Euro Trinkgeld je Auto"),
			TEXT("Meisterbrief: jeden Tag 150 Euro aus Nebenarbeiten"),
		},
	};
	const TCHAR* const TradeNames[3] = { TEXT("Linienbetrieb"), TEXT("Wirtsgeschäft"), TEXT("Werkstattgeschäft") };
	const TCHAR* const TradeSecond[3] =
	{
		TEXT("Gemeindevertrag: ein Fünftel mehr Geld für deine Route"),
		TEXT("Geduldige Gäste: sie warten deutlich länger"),
		TEXT("Geduldige Kundschaft: sie wartet deutlich länger"),
	};
	const TCHAR* const TradeTexts[5] =
	{
		TEXT("Startkapital: sofort 1.000 Euro aufs Konto"),
		TEXT(""), // je Branche, siehe oben
		TEXT("Freund der Bank: Wochenraten 20 Prozent niedriger"),
		TEXT("Verhandler: 60 Euro weniger Fixkosten am Tag"),
		TEXT("Großes Geschäft: 20 Prozent mehr Umsatz am Tag"),
	};
}

// ------------------------------------------------------------------ Fähigkeiten

const TCHAR* ASTBGameMode::SkillName(int32 Which) const
{
	const int32 Kind = FMath::Clamp(Branch, 0, 2);
	return Which == 0 ? TEXT("Schmäh") : Which == 1 ? CraftNames[Kind] : Which == 2 ? TradeNames[Kind] : TEXT("Lebensart");
}

const TCHAR* ASTBGameMode::SkillText(int32 Which, int32 Step) const
{
	const int32 Kind = FMath::Clamp(Branch, 0, 2);
	const int32 Rung = FMath::Clamp(Step, 0, 4);
	if (Which == 0)
	{
		return TalkTexts[Rung];
	}
	if (Which == 1)
	{
		return CraftTexts[Kind][Rung];
	}
	if (Which == 2)
	{
		return Rung == 1 ? TradeSecond[Kind] : TradeTexts[Rung];
	}
	return LifeTexts[Rung];
}

int32 ASTBGameMode::SkillPoints() const
{
	// Ein Punkt zum Start, dann je 200 Erfahrung einer
	return FMath::Max(0, 1 + XP / XPPerPoint - SkillSum());
}

int32 ASTBGameMode::NextPointAt() const
{
	return (XP / XPPerPoint + 1) * XPPerPoint;
}

int32 ASTBGameMode::DayBonus() const
{
	return (Craft(2, 5) ? 150 : 0) + (SkillLevel[0] >= 2 ? 60 : 0) + (SkillLevel[3] >= 3 ? 100 : 0) + LifeBonus() + StaffBonus();
}

void ASTBGameMode::AddXP(int32 Amount)
{
	const int32 Before = SkillPoints();
	Amount = Amount * (SkillLevel[3] >= 5 ? 150 : SkillLevel[3] >= 1 ? 125 : 100) / 100;
	XP += Amount;
	GConfig->SetInt(*SlotSection(), TEXT("Erfahrung"), XP, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
	const bool bNewPoint = SkillPoints() > Before && SkillSum() + SkillPoints() <= SkillBranches * SkillSteps;
	GEngine->AddOnScreenDebugMessage(33, bNewPoint ? 8.f : 3.f, FColor::Yellow, bNewPoint
		? FString(TEXT("NEUER FÄHIGKEITSPUNKT! Mit Umschalt+F den Baum öffnen."))
		: FString::Printf(TEXT("+%d Erfahrung"), Amount));
}

void ASTBGameMode::SaveSkills()
{
	// eine Ziffer je Ast
	const int32 Packed = SkillLevel[0] + SkillLevel[1] * 10 + SkillLevel[2] * 100 + SkillLevel[3] * 1000;
	GConfig->SetInt(*SlotSection(), TEXT("Faehigkeiten"), Packed, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

// Der Baum selbst wird am Schirm gezeichnet (STBHud), hier nur die Tasten
bool ASTBGameMode::UpdateSkills(APlayerController* PC)
{
	GEngine->ClearOnScreenDebugMessages();
	int32 Choice = PC->WasInputKeyJustPressed(EKeys::One) ? 0 : PC->WasInputKeyJustPressed(EKeys::Two) ? 1
		: PC->WasInputKeyJustPressed(EKeys::Three) ? 2 : PC->WasInputKeyJustPressed(EKeys::Four) ? 3 : -1;

	// Mausklick auf ein Feld: nur die nächste Stufe im Ast lässt sich lernen
	float MouseX = 0.f;
	float MouseY = 0.f;
	const ASTBHud* Hud = Cast<ASTBHud>(PC->GetHUD());
	const int32 Code = Hud && PC->WasInputKeyJustPressed(EKeys::LeftMouseButton) && PC->GetMousePosition(MouseX, MouseY) ? Hud->ButtonAt(MouseX, MouseY) : 0;
	if (Code >= ASTBHud::SkillButton)
	{
		UE_LOG(LogTemp, Display, TEXT("STB: Klick im Baum, Feld %d"), Code - ASTBHud::SkillButton);
		const int32 Which = (Code - ASTBHud::SkillButton) / 10;
		if (Which < SkillBranches && (Code - ASTBHud::SkillButton) % 10 == SkillLevel[Which])
		{
			Choice = Which;
		}
	}
	if (Choice < 0 || SkillPoints() <= 0 || SkillLevel[Choice] >= SkillSteps)
	{
		return false;
	}
	++SkillLevel[Choice];
	if (Choice == 2 && SkillLevel[2] == 1)
	{
		Account += 1000;
	}
	SaveSkills();
	SaveGame();
	return true;
}

bool ASTBGameMode::UpdateTree(APlayerController* PC)
{
	const bool bShift = PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift);
	const bool bKeys = bShift && PC->WasInputKeyJustPressed(EKeys::F);
	if (!bSkillMenu)
	{
		if (!bKeys || Phase == 3 || Phase == 6 || Phase == 7 || IsRenamingCompany())
		{
			return false;
		}
		bSkillMenu = true;
		bCursorBefore = bCursor;
		SetCursor(PC, true);
		GEngine->ClearOnScreenDebugMessages();
		UGameplayStatics::SetGamePaused(this, true);
		return true;
	}

	float MouseX = 0.f;
	float MouseY = 0.f;
	const ASTBHud* Hud = Cast<ASTBHud>(PC->GetHUD());
	const bool bClickClose = Hud && PC->WasInputKeyJustPressed(EKeys::LeftMouseButton) && PC->GetMousePosition(MouseX, MouseY)
		&& Hud->ButtonAt(MouseX, MouseY) == ASTBHud::BackButton;
	if (bKeys || bClickClose || PC->WasInputKeyJustPressed(EKeys::E))
	{
		bSkillMenu = false;
		SetCursor(PC, bCursorBefore);
		UGameplayStatics::SetGamePaused(this, false);
		return true; // diese Taste ist verbraucht
	}
	UpdateSkills(PC);
	return true;
}

// ------------------------------------------------------------------ Film

FString ASTBGameMode::FilmPicture() const
{
	const FString Name = Films[FMath::Clamp(StoryId, 0, 2)][FMath::Clamp(FilmShot, 0, 3)].Picture;
	if (Name == TEXT("betrieb"))
	{
		return Branch == 1 ? TEXT("wirtshaus") : Branch == 2 ? TEXT("werkstatt") : TEXT("radau");
	}
	return Name;
}

FString ASTBGameMode::FilmText() const
{
	return Films[FMath::Clamp(StoryId, 0, 2)][FMath::Clamp(FilmShot, 0, 3)].Text;
}

FString ASTBGameMode::FilmTitle() const
{
	const TCHAR* const Titles[3] = { TEXT("DAS ERBE"), TEXT("DER HEIMKEHRER"), TEXT("DER LOTTOGEWINN") };
	return Titles[FMath::Clamp(StoryId, 0, 2)];
}

void ASTBGameMode::StopFilmMedia()
{
	if (FilmPlayer)
	{
		FilmPlayer->Close();
	}
	if (FilmSound)
	{
		FilmSound->SetMediaPlayer(nullptr);
		FilmSound->DestroyComponent();
		FilmSound = nullptr;
	}
	if (FilmVideoTexture)
	{
		FilmVideoTexture->SetMediaPlayer(nullptr);
		FilmVideoTexture = nullptr;
	}
	FilmPlayer = nullptr;
	bFilmVideo = false;
	bFilmVideoStarted = false;
	if (FilmCamera.IsValid())
	{
		FilmCamera->Destroy();
		FilmCamera = nullptr;
	}
}

void ASTBGameMode::UpdateFilmCamera()
{
	AActor* Cam = FilmCamera.Get();
	if (!Cam)
	{
		return;
	}
	const float T = FMath::SmoothStep(0.f, 1.f, FMath::Clamp(FilmProgress(), 0.f, 1.f));
	FVector StartPos(0.f), EndPos(0.f), StartLook(0.f), EndLook(0.f);
	if (FilmShot == 0)
	{
		// Exakt der Blickwinkel aus dem Foto: über den großen gepflasterten Dorfplatz, 3-stufigen Brunnen, Polizei & Zwiebelturm-Kirche
		StartPos = FVector(4600.f, -2600.f, 2600.f);
		EndPos = FVector(10400.f, -1800.f, 2200.f);
		StartLook = FVector(8600.f, 5200.f, 520.f);
		EndLook = FVector(9200.f, 7600.f, 640.f);
	}
	else if (FilmShot == 1)
	{
		// Tiefer Spazierflug mitten über den großen gepflasterten Dorfplatz vorbei an Brunnen, Gastgärten & Kirchhof-Treppe
		StartPos = FVector(8600.f, 2400.f, 440.f);
		EndPos = FVector(8600.f, 5600.f, 420.f);
		StartLook = FVector(8600.f, 5200.f, 300.f);
		EndLook = FVector(8900.f, 9600.f, 920.f);
	}
	else if (FilmShot == 2)
	{
		// Hero-Kamerafahrt direkt zu deinem gewählten Betrieb (Busdepot, Wirtshaus am Dorfplatz oder Werkstatt)
		if (Branch == 1)
		{
			StartPos = FVector(7400.f, 2800.f, 420.f);
			EndPos = FVector(6500.f, 3600.f, 300.f);
			StartLook = FVector(4850.f, 3250.f, 260.f);
			EndLook = FVector(4850.f, 3250.f, 280.f);
		}
		else if (Branch == 2)
		{
			StartPos = FVector(21200.f, -650.f, 420.f);
			EndPos = FVector(23700.f, -120.f, 290.f);
			StartLook = FVector(23200.f, 1500.f, 250.f);
			EndLook = FVector(23200.f, 1500.f, 270.f);
		}
		else
		{
			StartPos = FVector(-1150.f, -1100.f, 380.f);
			EndPos = FVector(-1900.f, 680.f, 260.f);
			StartLook = FVector(-3100.f, 0.f, 240.f);
			EndLook = FVector(-3350.f, 0.f, 280.f);
		}
	}
	else
	{
		// Großer aufsteigender Finale-Blick exakt wie das Stadtbild: Dorfplatz, 2 Steinbrücken, See, 48m-Serpentine & riesige Schneegipfel!
		StartPos = FVector(9200.f, -2600.f, 2400.f);
		EndPos = FVector(4600.f, -7200.f, 8200.f);
		StartLook = FVector(17200.f, 12500.f, 850.f);
		EndLook = FVector(25500.f, 23500.f, 2400.f);
	}
	const FVector Pos = FMath::Lerp(StartPos, EndPos, T);
	const FVector Look = FMath::Lerp(StartLook, EndLook, T);
	Cam->SetActorLocationAndRotation(Pos, (Look - Pos).Rotation());
}

void ASTBGameMode::StartFilm(APlayerController* PC)
{
	StopFilmMedia();
	Phase = 6;
	FilmShot = 0;
	UE_LOG(LogTemp, Display, TEXT("STB: Film startet, Geschichte %d"), StoryId);
	if (ASTBWalker* Walker = HomeWalker.Get())
	{
		Walker->bFrozen = true;
	}

	// 1. Prüfen, ob eine echte MP4-Videodatei im Ordner Intro liegt (erbe.mp4 / heimkehrer.mp4 / lotto.mp4 / intro.mp4)
	const TCHAR* const StoryFiles[3] = { TEXT("erbe.mp4"), TEXT("heimkehrer.mp4"), TEXT("lotto.mp4") };
	const FString IntroDir = FPaths::Combine(FPaths::ProjectDir(), TEXT("Intro"));
	FString Mp4Path = FPaths::Combine(IntroDir, StoryFiles[FMath::Clamp(StoryId, 0, 2)]);
	if (!FPaths::FileExists(Mp4Path))
	{
		Mp4Path = FPaths::Combine(IntroDir, TEXT("intro.mp4"));
	}
	if (FPaths::FileExists(Mp4Path))
	{
		FilmPlayer = NewObject<UMediaPlayer>(this);
		FilmPlayer->PlayOnOpen = true;
		FilmPlayer->SetLooping(false);

		FilmVideoTexture = NewObject<UMediaTexture>(this);
		FilmVideoTexture->SetMediaPlayer(FilmPlayer);
		FilmVideoTexture->UpdateResource();

		FilmSound = NewObject<UMediaSoundComponent>(this);
		FilmSound->SetMediaPlayer(FilmPlayer);
		FilmSound->RegisterComponent();

		UFileMediaSource* Source = NewObject<UFileMediaSource>(this);
		Source->SetFilePath(Mp4Path);
		if (FilmPlayer->OpenSource(Source))
		{
			bFilmVideo = true;
			bFilmVideoStarted = false;
			SceneTime = 0.f;
			SceneLength = 120.f;
			if (Audio)
			{
				Audio->StopVoice();
				Audio->Stop(ASTBAudio::Radio);
			}
			UE_LOG(LogTemp, Display, TEXT("STB: Echte MP4-Videodatei gestartet: %s"), *Mp4Path);
			return;
		}
		StopFilmMedia();
	}

	// 2. Kein MP4 vorhanden -> Lebendige 3D-Kamerafahrt direkt über dein Bad Radau!
	ACameraActor* Cam = GetWorld()->SpawnActor<ACameraActor>(FVector(-200.f, -1450.f, 880.f), FRotator(-15.f, 35.f, 0.f));
	if (Cam)
	{
		Cam->GetCameraComponent()->bConstrainAspectRatio = false;
		FilmCamera = Cam;
		PC->SetViewTargetWithBlend(Cam);
	}
	if (Audio)
	{
		Audio->StopVoice();
		Audio->Play(ASTBAudio::Radio, TEXT("welle_berg"), 0.06f, true);
	}
	ShowShot();
	UpdateFilmCamera();
}

void ASTBGameMode::ShowShot()
{
	SceneTime = 0.f;
	UE_LOG(LogTemp, Display, TEXT("STB: Filmbild %d (%s)"), FilmShot, *FilmPicture());
	float Voice = 0.f;
	if (Audio)
	{
		Audio->StopVoice();
		Voice = Audio->Say(RadioVoice, FilmText());
	}
	SceneLength = FMath::Max(7.f, Voice + 1.5f);
}

void ASTBGameMode::UpdateFilm(float DeltaSeconds, APlayerController* PC)
{
	GEngine->ClearOnScreenDebugMessages();
	SceneTime += DeltaSeconds;
	// Im ersten Moment zählt keine Taste, damit nichts aus Versehen übersprungen wird
	const bool bReady = SceneTime > 0.8f;
	const bool bSkipAll = bReady && PC->WasInputKeyJustPressed(EKeys::Enter);
	const bool bSkip = bReady && PC->WasInputKeyJustPressed(EKeys::SpaceBar);

	if (bFilmVideo)
	{
		if (FilmPlayer && FilmPlayer->IsPlaying())
		{
			bFilmVideoStarted = true;
		}
		const bool bVideoEnded = bFilmVideoStarted && FilmPlayer && !FilmPlayer->IsPlaying();
		const bool bTimedOut = !bFilmVideoStarted && SceneTime > 4.f;
		if (!bSkipAll && !bSkip && !bVideoEnded && !bTimedOut && SceneTime < SceneLength)
		{
			return;
		}
		StopFilmMedia();
		if (FilmReturn >= 0)
		{
			Phase = FilmReturn;
			FilmReturn = -1;
			if (ASTBWalker* Walker = HomeWalker.Get())
			{
				Walker->bFrozen = false;
				PC->SetViewTargetWithBlend(Walker);
			}
			OpenMenu(PC, true);
			return;
		}
		StartWake(PC);
		return;
	}

	UpdateFilmCamera();
	if (bSkipAll || bSkip)
	{
		UE_LOG(LogTemp, Display, TEXT("STB: Film per Taste weiter (Enter %d), Bild %d nach %.1f s"), bSkipAll ? 1 : 0, FilmShot, SceneTime);
	}
	if (!bSkipAll && !bSkip && SceneTime < SceneLength)
	{
		return;
	}
	if (!bSkipAll && FilmShot < 3)
	{
		++FilmShot;
		ShowShot();
		UpdateFilmCamera();
		return;
	}
	StopFilmMedia();
	if (Audio)
	{
		Audio->StopVoice();
		Audio->Stop(ASTBAudio::Radio);
	}
	if (FilmReturn >= 0)
	{
		Phase = FilmReturn;
		FilmReturn = -1;
		if (ASTBWalker* Walker = HomeWalker.Get())
		{
			Walker->bFrozen = false;
			PC->SetViewTargetWithBlend(Walker);
		}
		OpenMenu(PC, true);
		return;
	}
	StartWake(PC);
}

// ------------------------------------------------------------------ Aufwachen

FString ASTBGameMode::WakeLineText() const
{
	return WakeLine >= 0 && WakeLine < WakeCount ? FString(WakeText(WakeLine, FMath::Clamp(StoryId, 0, 2))) : FString();
}

bool ASTBGameMode::IsWakeReadyToStand() const
{
	return WakeLine >= WakeCount;
}

float ASTBGameMode::WakeFadeAlpha() const
{
	return FMath::Clamp(1.f - WakeElapsed / 1.4f, 0.f, 1.f);
}

void ASTBGameMode::StartWake(APlayerController* PC)
{
	Phase = 7;
	UE_LOG(LogTemp, Display, TEXT("STB: Aufwachen"));
	if (Audio)
	{
		Audio->StopVoice();
		Audio->Stop(ASTBAudio::Radio);
	}
	if (WakeCamera.IsValid())
	{
		WakeCamera->Destroy();
		WakeCamera = nullptr;
	}
	// Mama ist heute nicht in der Küche, sie kommt zur Tür herein
	RemovePuppet(Monika, BedRoom + FVector(-520.f, -200.f, 130.f));
	if (WakeMum.Mouth.IsValid())
	{
		RemovePuppet(Monika, WakeMum.Mouth->GetActorLocation());
	}
	WakeMum = SpawnPuppet(BedRoom + FVector(-330.f, 200.f, -3.f), -10.f, Monika, false);

	// Du liegst im Bett und schaust zur Tür
	const FVector Pillow = BedRoom + FVector(195.f, 240.f, 105.f);
	const FRotator ToDoor = (BedRoom + FVector(-240.f, 195.f, 140.f) - Pillow).Rotation();
	ACameraActor* Camera = GetWorld()->SpawnActor<ACameraActor>(Pillow, ToDoor);
	if (Camera)
	{
		Camera->GetCameraComponent()->bConstrainAspectRatio = false;
		WakeCamera = Camera;
		PC->SetViewTargetWithBlend(Camera);
	}
	WakeLine = -1;
	WakeElapsed = 0.f;
	SceneTime = 0.f;
	SceneLength = 1.6f; // erst einen Moment Ruhe beim Augenöffnen
}

void ASTBGameMode::SayWakeLine()
{
	SceneTime = 0.f;
	float Voice = 0.f;
	if (Audio)
	{
		Audio->StopVoice();
		Voice = Audio->Say(Monika, WakeText(WakeLine, FMath::Clamp(StoryId, 0, 2)));
	}
	SceneLength = FMath::Max(4.5f, Voice + 0.9f);
}

void ASTBGameMode::UpdateWake(float DeltaSeconds, APlayerController* PC)
{
	WakeElapsed += DeltaSeconds;
	SceneTime += DeltaSeconds;

	const FVector Pillow = BedRoom + FVector(195.f, 240.f, 105.f);
	// Mama geht von der Tür ans Bett und schaut dich dort direkt an
	if (WakeMum.Mouth.IsValid())
	{
		const FVector Goal = BedRoom + FVector(60.f, 135.f, -3.f);
		const FVector Way(Goal.X - WakeMum.Base.X, Goal.Y - WakeMum.Base.Y, 0.f);
		const float Dist = static_cast<float>(Way.Size2D());
		if (Dist > 8.f)
		{
			const float Step = FMath::Min(Dist, 135.f * DeltaSeconds);
			const FVector NextBase = WakeMum.Base + Way.GetSafeNormal2D() * Step;
			const float WalkYaw = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Way.Y, Way.X)));
			const float SmoothYaw = static_cast<float>(FMath::RInterpTo(FRotator(0.f, WakeMum.Yaw, 0.f), FRotator(0.f, WalkYaw, 0.f), DeltaSeconds, 6.f).Yaw);
			PosePuppet(WakeMum, NextBase, SmoothYaw, 1);
		}
		else
		{
			const float LookYaw = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Pillow.Y - WakeMum.Base.Y, Pillow.X - WakeMum.Base.X)));
			const float SmoothYaw = static_cast<float>(FMath::RInterpTo(FRotator(0.f, WakeMum.Yaw, 0.f), FRotator(0.f, LookYaw, 0.f), DeltaSeconds, 5.f).Yaw);
			PosePuppet(WakeMum, WakeMum.Base, SmoothYaw, 0);
		}
	}

	// Kamera folgt Mama sanft vom Türrahmen ans Bett
	if (AActor* Cam = WakeCamera.Get())
	{
		const FVector LookTarget = WakeMum.Base + FVector(0.f, 0.f, 148.f);
		const FRotator Want = (LookTarget - Cam->GetActorLocation()).Rotation();
		Cam->SetActorRotation(FMath::RInterpTo(Cam->GetActorRotation(), Want, DeltaSeconds, 3.f));
	}

	const bool bNext = SceneTime > 0.35f && PC->WasInputKeyJustPressed(EKeys::SpaceBar);
	if (WakeLine < WakeCount)
	{
		if (SceneTime >= SceneLength || bNext)
		{
			++WakeLine;
			if (WakeLine < WakeCount)
			{
				SayWakeLine();
			}
		}
	}

	if ((WakeElapsed > 0.6f && PC->WasInputKeyJustPressed(EKeys::Enter)) || (WakeLine >= WakeCount && PC->WasInputKeyJustPressed(EKeys::E)))
	{
		EndWake(PC);
	}
}

void ASTBGameMode::EndWake(APlayerController* PC)
{
	if (Audio)
	{
		Audio->StopVoice();
	}
	// vom Bett zurück in die Küche
	RemovePuppet(Monika, WakeMum.Mouth.IsValid() ? WakeMum.Mouth->GetActorLocation() : BedRoom);
	WakeMum = FSTBPuppet();
	SpawnPuppet(BedRoom + FVector(-520.f, -200.f, -3.f), 180.f, Monika, false);
	if (ASTBWalker* Walker = HomeWalker.Get())
	{
		Walker->bFrozen = false;
		Walker->SetActorLocationAndRotation(BedRoom + FVector(40.f, 60.f, 90.f), FRotator(0.f, 180.f, 0.f));
		PC->SetViewTargetWithBlend(Walker);
	}
	if (WakeCamera.IsValid())
	{
		WakeCamera->Destroy();
		WakeCamera = nullptr;
	}
	Phase = 0;
	GEngine->ClearOnScreenDebugMessages();
	if (Branch == 0)
	{
		Tell(FString::Printf(TEXT("Tag 1 startet! Geh an deinen PC (E) für deine erste Route — dein Bus wartet im %s."), *GetCompanyName(0)), FColor::Green);
	}
	else if (Branch == 1)
	{
		Tell(FString::Printf(TEXT("Tag 1 startet! Folge draußen den Holz-Wegweisern & dem Kompass zu %s."), *GetCompanyName(1)), FColor::Green);
	}
	else
	{
		Tell(FString::Printf(TEXT("Tag 1 startet! Folge draußen den Holz-Wegweisern & dem Kompass zu %s."), *GetCompanyName(2)), FColor::Green);
	}
}
