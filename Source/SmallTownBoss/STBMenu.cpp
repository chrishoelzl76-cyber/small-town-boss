// Startbildschirm und Pausenmenü: 3 Speicherplätze, Dorf-Register, Einstellungen, Beenden.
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
	const TCHAR* const StoryNames[3] = { TEXT("Das Erbe"), TEXT("Der Heimkehrer"), TEXT("Der Lottogewinn") };
}

void ASTBGameMode::LoadSettings()
{
	GConfig->GetInt(TEXT("SmallTownBoss"), TEXT("Lautstaerke"), VolumeStep, GGameUserSettingsIni);
	GConfig->GetInt(TEXT("SmallTownBoss"), TEXT("Maus"), MouseStep, GGameUserSettingsIni);
	GConfig->GetBool(TEXT("SmallTownBoss"), TEXT("Beduerfnisse"), bNeedsEnabled, GGameUserSettingsIni);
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
	if (Audio)
	{
		Audio->StopVoice();
	}
	RenamingCompany = -1;
	MenuPage = 0;
	bMenuAtStart = bAtStart;
	bCursorBefore = bCursor;
	SetCursor(PC, true);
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
		return TEXT("Speicherplatz für das neue Spiel wählen (bestehender Stand wird überschrieben):");
	}
	if (MenuPage == 4)
	{
		return TEXT("Gespeicherten Spielstand laden:");
	}
	if (MenuPage == 5)
	{
		return TEXT("DORF-REGISTER: Einwohner, Freundschaft & Bitten in Bad Radau");
	}
	if (MenuPage == 2)
	{
		return TEXT("Einstellungen: anklicken zum Ändern");
	}
	if (MenuPage == 3)
	{
		return TEXT("WASD gehen und fahren\nShift sprinten (Ausdauer)\nV oder C Kamera / Third-Person\nMaus umsehen\nE benutzen, reden, einsteigen\nZ Zigarette rauchen  |  U Wildpinkeln\nLeertaste bremsen und weiter\nG im Bus aufstehen / plaudern\nH hupen  |  F6 Wetter  |  F7 +2h Zeit\nUmschalt+F Fähigkeitenbaum\nF1 Tutorial ein-/ausblenden\nTab dieses Menü");
	}
	if (MenuPage == 6)
	{
		return TEXT("SPIELHANDBUCH BAD RADAU\n\nBUS & TAXI: Route am PC wählen -> zur blauen Busdepot-Halle (Westen) -> mit E einsteigen. An Haltestellen anhalten, E öffnet die Tür, Rückgeld in der Kassa anklicken. Zwischendurch Taxi-Funk (1/2)!\n\nWIRTSHAUS: Wochenmenü wählen, ENTER sperrt auf. Schank (1-3 halten), Herd (1-2, mit E abnehmen), Tische bedienen & kassieren.\n\nWERKSTATT: ENTER sperrt auf, Schaden an Hebebühne suchen (E), Teil im Lager holen (1-5), reparieren. Bei Telefon-Notruf: Abschleppwagen nutzen!\n\nIMPERIUM & NAMEN: Am PC unter 'I' kannst du alle 3 Firmengebäude frei benennen, weitere Betriebe kaufen und Personal anwerben.\n\nDORF & LEBEN: Mit Leuten reden (E) bringt Herzen (ab 3 Herzen: Geheimnisse, Bitten, Liebe & eigenes Haus am BAUGRUND).");
	}
	return FString::Printf(TEXT("Vom Kinderzimmer zum Chef  (Aktiver Slot: %d)"), SaveSlot + 1);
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
			Add(MenuLoad, TEXT("Spiel laden (3 Speicherplätze)"));
		}
		Add(MenuNew, TEXT("Neues Spiel starten"));
		if (!bMenuAtStart)
		{
			Add(MenuRegister, TEXT("Einwohner & Beziehungen"));
		}
		if (bMenuAtStart)
		{
			Add(MenuFilmPreview, TEXT("Intro-Film ansehen"));
		}
		Add(MenuSettings, TEXT("Einstellungen"));
		Add(MenuTutorial, TEXT("Handbuch & Tutorial"));
		Add(MenuKeys, TEXT("Steuerung"));
		Add(MenuQuit, TEXT("Beenden"));
		return;
	}
	if (MenuPage == 6)
	{
		if (!bMenuAtStart)
		{
			Add(MenuTutorialToggle, IsTutorialActive() ? TEXT("Aktives Tutorial überspringen") : TEXT("Mentor-Tutorial neu starten"));
		}
		Add(MenuBack, TEXT("Zurück"));
		return;
	}
	if (MenuPage == 1 || MenuPage == 4)
	{
		const bool bIsLoad = (MenuPage == 4);
		for (int32 s = 0; s < 3; ++s)
		{
			bool bExists = false;
			int32 SDay = 1, SStory = 0, SAcc = 0;
			GetSlotSummary(s, bExists, SDay, SStory, SAcc);
			const int32 Act = (bIsLoad ? MenuSlotLoad0 : MenuSlotNew0) + s;
			if (bExists)
			{
				Add(Act, FString::Printf(TEXT("Slot %d: Tag %d — %s (%d €)"), s + 1, SDay, StoryNames[FMath::Clamp(SStory, 0, 2)], SAcc));
			}
			else
			{
				Add(Act, FString::Printf(TEXT("Slot %d: [ Leer ]"), s + 1));
			}
		}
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
		Add(MenuNeeds, bNeedsEnabled ? TEXT("Bedürfnisse (Hunger, Schlaf, WC): AN") : TEXT("Bedürfnisse (Hunger, Schlaf, WC): AUS"));
	}
	Add(MenuBack, TEXT("Zurück"));
}

bool ASTBGameMode::UpdateMenu(APlayerController* PC, ASTBBus* Bus)
{
	if (MenuPage < 0)
	{
		if (!PC->WasInputKeyJustPressed(EKeys::Tab) || bSkillMenu || Phase == 6 || Phase == 7 || IsRenamingCompany())
		{
			return false;
		}
		OpenMenu(PC, false);
		return true;
	}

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
	if (Code == ASTBHud::BackButton)
	{
		MenuPage = 0;
		return true;
	}
	if (Code < ASTBHud::MenuButton)
	{
		return true;
	}

	UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings();
	const int32 Action = Code - ASTBHud::MenuButton;
	switch (Action)
	{
	case MenuContinue:
		CloseMenu(PC);
		break;
	case MenuLoad:
		MenuPage = 4;
		break;
	case MenuNew:
		MenuPage = 1;
		break;
	case MenuRegister:
		MenuPage = 5;
		break;
	case MenuSlotLoad0:
	case MenuSlotLoad1:
	case MenuSlotLoad2:
	{
		const int32 ChosenSlot = Action - MenuSlotLoad0;
		bool bExists = false; int32 SDay = 0, SStory = 0, SAcc = 0;
		GetSlotSummary(ChosenSlot, bExists, SDay, SStory, SAcc);
		if (!bExists)
		{
			break;
		}
		SaveSlot = ChosenSlot;
		GConfig->SetInt(TEXT("SmallTownBoss"), TEXT("LetzterSlot"), SaveSlot, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
		CloseMenu(PC);
		LoadGame();
		EnterRoom(PC, Bus);
		if (Day >= 2)
		{
			OpenMorning();
		}
		break;
	}
	case MenuSlotNew0:
	case MenuSlotNew1:
	case MenuSlotNew2:
	{
		SaveSlot = Action - MenuSlotNew0;
		GConfig->SetInt(TEXT("SmallTownBoss"), TEXT("LetzterSlot"), SaveSlot, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
		CloseMenu(PC);
		EnterRoom(PC, Bus);
		Phase = 3;
		SetupStep = 0;
		break;
	}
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
	case MenuTutorial:
		MenuPage = 6;
		break;
	case MenuTutorialToggle:
		if (IsTutorialActive())
		{
			TutorialStep = 7;
			SaveTutorial();
			Tell(TEXT("Tutorial übersprungen. Du kannst es jederzeit im Menü neu starten."), FColor::Yellow);
		}
		else
		{
			TutorialStep = 0;
			bTutorialCollapsed = false;
			bTutorialSawTree = false;
			SaveTutorial();
			Tell(TEXT("Mentor-Tutorial neu gestartet! (F1 zum Ein-/Ausblenden)"), FColor::Green);
		}
		CloseMenu(PC);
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
	case MenuNeeds:
		bNeedsEnabled = !bNeedsEnabled;
		GConfig->SetBool(TEXT("SmallTownBoss"), TEXT("Beduerfnisse"), bNeedsEnabled, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
		break;
	default:
		break;
	}
	return true;
}
