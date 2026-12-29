// Startbildschirm und Pausenmenü: laden, neues Spiel, Einstellungen, beenden.
#include "STBGameMode.h"
#include "STBAudio.h"
#include "STBBus.h"
#include "STBHud.h"
#include "STBWalker.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"

namespace
{
	const float MouseFactors[5] = { 0.5f, 0.75f, 1.f, 1.5f, 2.f };
	const TCHAR* const MouseNames[5] = { TEXT("sehr langsam"), TEXT("langsam"), TEXT("normal"), TEXT("schnell"), TEXT("sehr schnell") };
	const TCHAR* const QualityNames[4] = { TEXT("niedrig"), TEXT("mittel"), TEXT("hoch"), TEXT("sehr hoch") };
}

void ASTBGameMode::LoadSettings()
{
	GConfig->GetInt(TEXT("SmallTownBoss"), TEXT("Lautstaerke"), VolumeStep, GGameUserSettingsIni);
	GConfig->GetInt(TEXT("SmallTownBoss"), TEXT("Maus"), MouseStep, GGameUserSettingsIni);
	VolumeStep = FMath::Clamp(VolumeStep, 0, 5);
	MouseStep = FMath::Clamp(MouseStep, 0, 4);
	ASTBWalker::MouseFactor = MouseFactors[MouseStep];
	if (Audio)
	{
		Audio->SetMaster(VolumeStep * 0.2f);
	}
}

void ASTBGameMode::OpenMenu(APlayerController* PC, bool bAtStart)
{
	MenuPage = 0;
	bMenuAtStart = bAtStart;
	bCursorBefore = bCursor;
	SetCursor(PC, true);
	GEngine->ClearOnScreenDebugMessages();
	UGameplayStatics::SetGamePaused(this, true);
}

void ASTBGameMode::CloseMenu(APlayerController* PC)
{
	MenuPage = -1;
	SetCursor(PC, bCursorBefore);
	UGameplayStatics::SetGamePaused(this, false);
}

FString ASTBGameMode::MenuNote() const
{
	if (MenuPage == 1)
	{
		return TEXT("Neues Spiel? Der alte Spielstand wird dabei überschrieben.");
	}
	if (MenuPage == 2)
	{
		return TEXT("Einstellungen: anklicken zum Ändern");
	}
	if (MenuPage == 3)
	{
		return TEXT("WASD gehen und fahren\nMaus umsehen\nE benutzen, reden, einsteigen\nLeertaste bremsen und weiter\nC Kamera wechseln\nG im Bus aufstehen\nH hupen\nUmschalt+F Fähigkeitenbaum\nX zweite Person am selben PC\nBeim Reden: 6 Geschenk, 7 Liebe, 8 Bitte\nZu Fuß: B schimpfen, M Finger (nicht vor Hubert)\nHaus bauen: Tafel BAUGRUND nach Norden\nTab dieses Menü");
	}
	return TEXT("Vom Kinderzimmer zum Chef");
}

void ASTBGameMode::MenuEntries(TArray<int32>& Actions, TArray<FString>& Labels) const
{
	auto Add = [&Actions, &Labels](int32 Action, const FString& Label)
	{
		Actions.Add(Action);
		Labels.Add(Label);
	};
	if (MenuPage == 0)
	{
		if (!bMenuAtStart)
		{
			Add(MenuContinue, TEXT("Weiterspielen"));
		}
		if (bHaveSave)
		{
			Add(MenuLoad, FString::Printf(TEXT("Spiel laden (Tag %d)"), Day));
		}
		Add(MenuNew, TEXT("Neues Spiel"));
		if (bMenuAtStart)
		{
			Add(MenuFilmPreview, TEXT("Film ansehen"));
		}
		Add(MenuSettings, TEXT("Einstellungen"));
		Add(MenuKeys, TEXT("Steuerung"));
		Add(MenuQuit, TEXT("Beenden"));
		return;
	}
	if (MenuPage == 1)
	{
		Add(MenuNewYes, TEXT("Ja, neu anfangen"));
	}
	if (MenuPage == 2)
	{
		UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings();
		const int32 Quality = Settings ? Settings->GetOverallScalabilityLevel() : -1;
		const float Limit = Settings ? Settings->GetFrameRateLimit() : 0.f;
		Add(MenuVolume, FString::Printf(TEXT("Lautstärke: %d %%"), VolumeStep * 20));
		Add(MenuMouse, FString::Printf(TEXT("Maus: %s"), MouseNames[MouseStep]));
		Add(MenuQuality, FString::Printf(TEXT("Grafik: %s"), Quality >= 0 ? QualityNames[FMath::Min(Quality, 3)] : TEXT("eigene")));
		Add(MenuFrames, Limit > 0.f ? FString::Printf(TEXT("Bilder pro Sekunde: höchstens %d"), FMath::RoundToInt(Limit)) : FString(TEXT("Bilder pro Sekunde: unbegrenzt")));
		Add(MenuWindow, Settings && Settings->GetFullscreenMode() != EWindowMode::Windowed ? TEXT("Vollbild: ja") : TEXT("Vollbild: nein"));
	}
	Add(MenuBack, TEXT("Zurück"));
}

bool ASTBGameMode::UpdateMenu(APlayerController* PC, ASTBBus* Bus)
{
	if (MenuPage < 0)
	{
		// Während Film, Aufwachen und offenem Baum bleibt Tab ohne Wirkung
		if (!PC->WasInputKeyJustPressed(EKeys::Tab) || bSkillMenu || Phase == 6 || Phase == 7)
		{
			return false;
		}
		OpenMenu(PC, false);
		return true;
	}

	GEngine->ClearOnScreenDebugMessages();
	if (PC->WasInputKeyJustPressed(EKeys::Tab))
	{
		if (MenuPage > 0)
		{
			MenuPage = 0;
		}
		else if (!bMenuAtStart)
		{
			CloseMenu(PC);
		}
		return true;
	}

	float MouseX = 0.f;
	float MouseY = 0.f;
	const ASTBHud* Hud = Cast<ASTBHud>(PC->GetHUD());
	const int32 Code = Hud && PC->WasInputKeyJustPressed(EKeys::LeftMouseButton) && PC->GetMousePosition(MouseX, MouseY) ? Hud->ButtonAt(MouseX, MouseY) : 0;
	if (Code < ASTBHud::MenuButton)
	{
		return true;
	}

	UE_LOG(LogTemp, Display, TEXT("STB: Menü, Punkt %d auf Seite %d"), Code - ASTBHud::MenuButton, MenuPage);
	UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings();
	switch (Code - ASTBHud::MenuButton)
	{
	case MenuContinue:
		CloseMenu(PC);
		break;
	case MenuLoad:
		CloseMenu(PC);
		// Zurück zum letzten gespeicherten Morgen
		LoadGame();
		EnterRoom(PC, Bus);
		if (Day >= 2)
		{
			OpenMorning();
		}
		break;
	case MenuNew:
		if (bHaveSave)
		{
			MenuPage = 1;
			break;
		}
		[[fallthrough]]; // ohne Spielstand gleich los
	case MenuNewYes:
		CloseMenu(PC);
		EnterRoom(PC, Bus);
		Phase = 3;
		SetupStep = 0;
		break;
	case MenuFilmPreview:
		CloseMenu(PC);
		FilmReturn = Phase;
		StartFilm(PC);
		break;
	case MenuSettings:
		MenuPage = 2;
		break;
	case MenuKeys:
		MenuPage = 3;
		break;
	case MenuBack:
		MenuPage = 0;
		break;
	case MenuQuit:
		UKismetSystemLibrary::QuitGame(this, PC, EQuitPreference::Quit, false);
		break;
	case MenuVolume:
		VolumeStep = (VolumeStep + 1) % 6;
		GConfig->SetInt(TEXT("SmallTownBoss"), TEXT("Lautstaerke"), VolumeStep, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
		LoadSettings();
		break;
	case MenuMouse:
		MouseStep = (MouseStep + 1) % 5;
		GConfig->SetInt(TEXT("SmallTownBoss"), TEXT("Maus"), MouseStep, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
		LoadSettings();
		break;
	case MenuQuality:
		if (Settings)
		{
			Settings->SetOverallScalabilityLevel((FMath::Max(-1, Settings->GetOverallScalabilityLevel()) + 1) % 4);
			Settings->ApplyNonResolutionSettings();
			Settings->SaveSettings();
		}
		break;
	case MenuFrames:
		if (Settings)
		{
			const float Limit = Settings->GetFrameRateLimit();
			Settings->SetFrameRateLimit(Limit == 30.f ? 60.f : Limit == 60.f ? 0.f : 30.f);
			Settings->ApplyNonResolutionSettings();
			Settings->SaveSettings();
		}
		break;
	case MenuWindow:
		if (Settings)
		{
			Settings->SetFullscreenMode(Settings->GetFullscreenMode() == EWindowMode::Windowed ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed);
			Settings->ApplySettings(false);
		}
		break;
	default:
		break;
	}
	return true;
}
