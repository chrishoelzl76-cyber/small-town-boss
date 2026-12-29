// Der Spielkreislauf: jeden Morgen Post mit Frist, Tagesereignis und Szenen aus der gewählten Geschichte.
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

using namespace STBLines;

namespace
{
	const FVector DoorStep(-7850.f, -7000.f, -3.f);

	enum ESTBStoryId
	{
		StoryNotebook, StoryAnschreiben, StoryOffer, StorySecret,
		StoryReunion, StoryFirstJob, StoryAlexLoan, StoryLie, StoryRepay, StoryTruth,
		StoryClub, StoryInventor, StoryAdvisor, StoryCrash, StoryFriends,
		VisitKid, VisitNeighbour, VisitBrigade, VisitMechanic, VisitPriest, VisitBaker, VisitTeacher, VisitLotto,
		StoryDeadline, StoryBakery, StoryBigBuy, StoryRegroup, StoryParty
	};

	struct FSTBStoryScene
	{
		ESTBStoryId Id;
		int32 Visitor;
		int32 Story;
		int32 Day;
		bool bChoice;
		const TCHAR* Text;
		const TCHAR* Yes;
		const TCHAR* No;
	};

	const FSTBStoryScene Scenes[] =
	{
		{ StoryNotebook, -1, 0, 2, false, TEXT("Im Staub liegt Opas Notizbuch. Lauter Namen und Beträge.\nWofür hat er so viel Geld gebraucht? (Schau an deinem PC ins Notizbuch!)"), TEXT(""), TEXT("") },
		{ StoryAnschreiben, Resi, 0, 3, true, TEXT("Oma Resi: \"Beim Opa hab ich immer anschreiben dürfen, gell?\"\nDarf sie weiter anschreiben lassen?"), TEXT("Ja, wie beim Opa (-40 Euro, Ruf +4)"), TEXT("Nein, bar oder gar nicht (Ruf -2)") },
		{ StoryOffer, Kranz, 0, 8, true, TEXT("Rudi Kranz sitzt am Küchentisch: \"Ich zahl alle deine Schulden. Du musst mir nur alles verkaufen.\"\nMama schaut dich an, Papa schaut in den Kaffee."), TEXT("Verkaufen (das Spiel endet)"), TEXT("Niemals (Ruf +6)") },
		{ StoryDeadline, Pichler, 0, 20, false, TEXT("Frau Pichler: \"Bis Ende Woche vier will ich die 5.000 Euro sehen. Ich vergess nichts.\""), TEXT(""), TEXT("") },
		{ StorySecret, Sepp, 0, 30, false, TEXT("Jetzt verstehst du das Notizbuch: Opa hat heimlich Leuten geholfen, der halben Stadt.\nDie Leute erzählen es dir selber. (Ruf +8)"), TEXT(""), TEXT("") },

		{ StoryReunion, Dominik, 1, 3, true, TEXT("Klassentreffen. Alle fragen, was du in der Großstadt gemacht hast.\nSagst du die Wahrheit?"), TEXT("Ehrlich: es ist schiefgegangen (Ruf +8)"), TEXT("Prahlen: Geschäftsführer, was sonst (Ruf +15)") },
		{ StoryFirstJob, Kranz, 1, 6, true, TEXT("Ausgerechnet Rudi Kranz hat Arbeit für dich. Die Bedingungen sind mies."), TEXT("Annehmen (+600 Euro, Ruf -3)"), TEXT("Ablehnen (Ruf +3)") },
		{ StoryAlexLoan, Alex, 1, 10, true, TEXT("Alex: \"Ich hab 2.000 Euro gespart. Zahlst sie mir halt zurück.\""), TEXT("Annehmen (+2.000 Euro, in drei Wochen zurück)"), TEXT("Du schaffst das allein (Ruf +2)") },
		{ StoryLie, Lisa, 1, 15, false, TEXT("Ein alter Kollege war beim Imbiss und hat erzählt, was wirklich war."), TEXT(""), TEXT("") },
		{ StoryRepay, Alex, 1, 28, false, TEXT("Zahltag bei Alex."), TEXT(""), TEXT("") },
		{ StoryTruth, Hanni, 1, 32, false, TEXT("Das ganze Dorf redet über die Großstadt. Und dann sagt die Wirtin: \"Na und? Jetzt bist du da.\" (Ruf +8)"), TEXT(""), TEXT("") },

		{ StoryParty, Moser, 1, 38, false, TEXT("Die Bürgermeisterin: \"Zu deiner Eröffnungsfeier kommt das halbe Dorf. Die andere Hälfte schaut beim Fenster raus.\" (Ruf +10)"), TEXT(""), TEXT("") },

		{ StoryBakery, Leni, 2, 2, false, TEXT("Leni: \"Fünfhunderttausend! Nein, von mir weiß es keiner. Nur die ganze Schlange.\""), TEXT(""), TEXT("") },
		{ StoryClub, Ferdl, 2, 3, true, TEXT("Die Feuerwehr, die Blasmusik und ein Cousin dritten Grades stehen vor der Tür."), TEXT("Jedem etwas geben (-5.000 Euro, Ruf +10)"), TEXT("Tür zu (Ruf -4)") },
		{ StoryBigBuy, Toni, 2, 5, true, TEXT("Toni: \"Mit so viel Geld fängst du nicht klein an. Alles neu und alles groß, oder?\""), TEXT("Groß einkaufen (-50.000 Euro, Ruf +6)"), TEXT("Klein anfangen (Ruf +2)") },
		{ StoryInventor, Ziegler, 2, 8, true, TEXT("Ein Erfinder braucht 20.000 Euro für die selbstfahrende Schubkarre."), TEXT("Investieren (-20.000 Euro)"), TEXT("Nein danke") },
		{ StoryAdvisor, Mario, 2, 14, true, TEXT("Ein charmanter Berater hat eine todsichere Anlage: \"Nur heute. Alle vertrauen mir.\"\nSein Ausweis ist an der Ecke überklebt."), TEXT("400.000 Euro anlegen"), TEXT("Höflich hinauswerfen (Ruf +5)") },
		{ StoryCrash, Nicole, 2, 18, false, TEXT("Der Berater ist weg. Am Friseurtisch liegt nur noch seine Visitenkarte."), TEXT(""), TEXT("") },
		{ StoryRegroup, Walter, 2, 24, false, TEXT("Walter: \"Geld kommt und geht, zwei Hände hast du noch. Morgen sperrst du auf, ich helf dir.\" (Ruf +8)"), TEXT(""), TEXT("") },
		{ StoryFriends, Benedikt, 2, 30, false, TEXT("Seit sich herumspricht, dass du selber arbeitest, grüßen dich andere Leute. Die besseren. (Ruf +8)"), TEXT(""), TEXT("") },

		{ VisitKid, Mia, -1, 0, true, TEXT("Mia: \"Ich verkauf Lose für die Volksschule. Du nimmst doch eins, oder?\""), TEXT("Ein Los (-5 Euro, Ruf +2)"), TEXT("Heute nicht (Ruf -1)") },
		{ VisitNeighbour, Gruber, -1, 0, true, TEXT("Frau Gruber: \"Ihr Bus steht schon wieder halb vor meinem Fenster!\""), TEXT("Entschuldigen, mit Kuchen (-10 Euro, Ruf +3)"), TEXT("Er steht dort gut (Ruf -3)") },
		{ VisitBrigade, Ferdl, -1, 0, true, TEXT("Ferdl: \"Die Feuerwehr sammelt für eine neue Spritze. Die alte spritzt nach hinten.\""), TEXT("Spenden (-30 Euro, Ruf +4)"), TEXT("Nächstes Mal (Ruf -1)") },
		{ VisitMechanic, Toni, -1, 0, true, TEXT("Toni: \"Kannst du mir 50 Euro leihen? Morgen. Oder nächste Woche.\""), TEXT("Klar (-50 Euro, Ruf +2)"), TEXT("Geht gerade nicht") },
		{ VisitPriest, Benedikt, -1, 0, true, TEXT("Pfarrer Benedikt: \"Das Kirchendach tropft genau auf die Orgel.\""), TEXT("Etwas geben (-40 Euro, Ruf +5)"), TEXT("Nichts geben") },
		{ VisitBaker, Leni, -1, 0, false, TEXT("Leni: \"Die Semmeln von gestern. Iss, du schaust verhungert aus.\"\nDu bist heute schneller zu Fuß."), TEXT(""), TEXT("") },
		{ VisitTeacher, Sabine, -1, 0, true, TEXT("Frau Sabine: \"Die Klasse muss zum See, und der Gemeinde fehlt das Geld. Fährst du gratis?\""), TEXT("Natürlich (-30 Euro Diesel, Ruf +5)"), TEXT("Ich bin kein Verein (Ruf -2)") },
		{ VisitLotto, Gerti, -1, 0, true, TEXT("Gerti: \"Ich hab ein Gefühl. Heute gewinnst du. Ein Los um 10 Euro?\""), TEXT("Her damit (-10 Euro, vielleicht 60 zurück)"), TEXT("Ich glaub nicht an Gefühle") },
	};

	const TCHAR* const EventTexts[] =
	{
		TEXT("Ein ganz normaler Tag."),
		TEXT("MARKTTAG in Bad Radau: mehr Umsatz."),
		TEXT("Sauwetter: etwas weniger Umsatz."),
		TEXT("FEUERWEHRFEST: das Wirtshaus wird voll."),
		TEXT("GLATTEIS: viel Arbeit für die Werkstatt, der Bus leidet mehr."),
	};
}

void ASTBGameMode::RollDayEvent()
{
	const int32 Roll = FMath::RandRange(0, 9);
	DayEvent = Roll <= 4 ? 0 : Roll == 5 ? 1 : Roll == 6 ? 2 : Roll <= 8 ? 3 : 4;
}

int32 ASTBGameMode::DayTrade(int32 Amount) const
{
	const int32 Percent = (DayEvent == 1 ? 125 : DayEvent == 2 ? 90 : DayEvent == 3 ? 110 : 100) + (SkillLevel[2] >= 5 ? 20 : 0);
	return Amount * Percent / 100;
}

void ASTBGameMode::OpenMorning()
{
	CloseDoor();
	Phase = 4;
	Ending = 0;
	if (SkillLevel[0] >= 3)
	{
		Ruf = FMath::Min(100, Ruf + (SkillLevel[0] >= 5 ? 2 : 1));
	}
	if ((HiredStaff & 8) != 0)
	{
		Ruf = FMath::Min(100, Ruf + 1);
	}
	const int32 Weekday = (Day - 1) % 6;
	const int32 Week = (Day - 1) / 6 + 1;
	Mail = FString::Printf(TEXT("GUTEN MORGEN. Tag %d, Woche %d\nGestern übrig: %d Euro.   Konto: %d Euro.   Ruf: %d\n%s"), Day, Week, LastProfit, Account, Ruf, EventTexts[FMath::Clamp(DayEvent, 0, 4)]);
	if (Debt > 0)
	{
		Mail += FString::Printf(TEXT("\n\nSchulden: %d Euro (abbezahlt: %d von 80.000).  Samstag in %d Tagen."), Debt, 80000 - Debt, 5 - Weekday);
		if (Week <= 4)
		{
			Mail += FString::Printf(TEXT("\nHerbstfrist: bis Ende Woche 4 müssen noch %d Euro zur Bank."), FMath::Max(0, 5000 - (80000 - Debt)));
		}
		if (Arrears > 0)
		{
			Mail += FString::Printf(TEXT("\nMahnung: %d Euro sind überfällig."), Arrears);
		}
	}
	if (SavingsAccount > 0)
	{
		Mail += FString::Printf(TEXT("\nSparbuch: %d Euro (3 %% Zinsen am Samstag)."), SavingsAccount);
	}
	if (BusHealth <= 60)
	{
		Mail += FString::Printf(TEXT("\nDein Bus ist nur noch bei %d %%. Ab in die Werkstatt, sonst bleibt er liegen."), BusHealth);
	}

	if (BabyDay > 0 && Day == BabyDay)
	{
		Mail += TEXT("\n\nDAS BABY IST DA! Mama weint, Papa sagt: Passt schon.");
	}
	RefreshLife();
	WorldMorning();

	if (StoryId == 0 && Debt <= 0 && (StoryDone & (1 << 20)) == 0)
	{
		Ending = 2;
		StoryDone |= 1 << 20;
	}
	else if (StoryId != 0 && Day >= 40 && Ruf >= 70 && Account > 0 && (StoryDone & (1 << 20)) == 0)
	{
		Ending = 3;
		StoryDone |= 1 << 20;
	}
	if (Ending != 0)
	{
		Phase = 5;
		Mail = Ending == 2 ? TEXT("SCHULDENFREI!\n\nFrau Pichler bringt persönlich Blumen. Der Betrieb gehört dir.\nUnd du entscheidest, ob du wie Opa anschreiben lässt.")
			: StoryId == 1 ? TEXT("DIE ERÖFFNUNGSFEIER\n\nWer früher gelacht hat, steht jetzt in der Schlange. Du bist wirklich daheim.")
			: TEXT("REICH ODER NICHT\n\nDu weißt jetzt, auf wen du zählen kannst.");
		SaveGame();
		return;
	}

	TArray<int32> Anyday;
	for (int32 i = 0; i < static_cast<int32>(UE_ARRAY_COUNT(Scenes)); ++i)
	{
		const FSTBStoryScene& Next = Scenes[i];
		if (Next.Story < 0)
		{
			Anyday.Add(i);
			continue;
		}
		if (Visit >= 0 || Next.Story != StoryId || Day < Next.Day || (StoryDone & (1 << Next.Id)) != 0)
		{
			continue;
		}
		if (Next.Visitor < 0)
		{
			Mail += FString::Printf(TEXT("\n\n--------\n%s"), Next.Text);
			StoryDone |= 1 << Next.Id;
			SaveGame();
			continue;
		}
		Visit = i;
	}
	if (Visit < 0 && Day >= 2 && Anyday.Num() > 0 && FMath::FRand() < 0.6f)
	{
		Visit = Anyday[FMath::RandRange(0, Anyday.Num() - 1)];
	}
	if (Visit >= 0)
	{
		Mail += TEXT("\n\nKLOPF KLOPF! Jemand steht vor der Haustür.");
	}
}

void ASTBGameMode::OpenDoor()
{
	bVisitOpen = true;
	if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("tuer"), 0.7f); }
	const int32 Who = Scenes[Visit].Visitor;
	DoorGap = STBShapes::Box(GetWorld(), DoorStep + FVector(-39.f, 0.f, 111.f), FVector(4, 108, 208), FLinearColor(0.45f, 0.65f, 0.9f), false);
	SpawnPuppet(DoorStep, 0.f, Who, false);
	if (ASTBWalker* Walker = HomeWalker.Get())
	{
		Walker->SetActorLocationAndRotation(DoorStep + FVector(170.f, 0.f, 93.f), FRotator(0.f, 180.f, 0.f));
	}
	const TCHAR* Hello = Greet[Who].Lines[FMath::RandRange(0, Greet[Who].Num - 1)];
	ShowSubtitle(Who, Hello, 5.f);
	if (Audio)
	{
		Audio->Say(Who, Hello);
	}
}

void ASTBGameMode::CloseDoor()
{
	if (bVisitOpen && Visit >= 0)
	{
		RemovePuppet(Scenes[Visit].Visitor, DoorStep + FVector(0.f, 0.f, 130.f));
	}
	if (DoorGap.IsValid())
	{
		DoorGap->Destroy();
	}
	bVisitOpen = false;
	Visit = -1;
}

void ASTBGameMode::UpdateMorning(APlayerController* PC)
{
	SetCursor(PC, true);
	if (ASTBWalker* Walker = HomeWalker.Get())
	{
		Walker->bNoLook = true;
	}
	float MouseX = 0.f;
	float MouseY = 0.f;
	const ASTBHud* Hud = Cast<ASTBHud>(PC->GetHUD());
	const bool bClicked = Hud && PC->WasInputKeyJustPressed(EKeys::LeftMouseButton) && PC->GetMousePosition(MouseX, MouseY) && Hud->ButtonAt(MouseX, MouseY) == ASTBHud::ContinueButton;
	if (PC->WasInputKeyJustPressed(EKeys::Enter) || bClicked)
	{
		SetCursor(PC, false);
		if (ASTBWalker* Walker = HomeWalker.Get())
		{
			Walker->bNoLook = false;
		}
		if (Phase == 5 && Ending == 1)
		{
			Phase = 3;
			SetupStep = 0;
		}
		else
		{
			Phase = 0;
			if (Visit >= 0 && Audio) { Audio->Play(ASTBAudio::Door, TEXT("klingel"), 0.8f); }
		}
	}
}

void ASTBGameMode::GetVisitHudInfo(FString& OutVisitorName, FString& OutText, bool& bOutChoice, FString& OutYes, FString& OutNo) const
{
	if (!IsVisitOpen())
	{
		return;
	}
	const FSTBStoryScene& Now = Scenes[Visit];
	OutVisitorName = Figures[Now.Visitor].Name;
	OutText = Now.Text;
	const bool bHonest = (StoryChoice & (1 << StoryReunion)) != 0;
	const bool bBorrowed = (StoryChoice & (1 << StoryAlexLoan)) != 0;
	const bool bInvested = (StoryChoice & (1 << StoryAdvisor)) != 0;
	if (Now.Id == StoryLie) { OutText += bHonest ? TEXT("\n\nWar eh nichts Neues, du warst ja ehrlich. (Ruf +5)") : TEXT("\n\nDeine Geschichte vom Geschäftsführer ist geplatzt. (Ruf -25)"); }
	if (Now.Id == StoryRepay) { OutText += bBorrowed ? TEXT("\n\nDu gibst Alex die 2.000 Euro zurück.") : TEXT("\n\nAlex will nur auf ein Bier. Du schuldest nichts."); }
	if (Now.Id == StoryCrash) { OutText += bInvested ? TEXT("\n\nDeine 400.000 Euro sind mit ihm verreist. Jetzt zeigt sich, wer bleibt.") : TEXT("\n\nDein Geld hat er nicht. Dafür das vom Obmann der Schützen."); }
	bOutChoice = Now.bChoice;
	OutYes = Now.Yes;
	OutNo = Now.No;
}

void ASTBGameMode::UpdateVisit(APlayerController* PC)
{
	SetCursor(PC, true);
	if (ASTBWalker* Walker = HomeWalker.Get())
	{
		Walker->bNoLook = true;
	}

	const FSTBStoryScene& Now = Scenes[Visit];
	const ESTBStoryId Id = Now.Id;

	float MouseX = 0.f;
	float MouseY = 0.f;
	const ASTBHud* Hud = Cast<ASTBHud>(PC->GetHUD());
	const int32 Code = Hud && PC->WasInputKeyJustPressed(EKeys::LeftMouseButton) && PC->GetMousePosition(MouseX, MouseY) ? Hud->ButtonAt(MouseX, MouseY) : 0;

	const bool bYes = Now.bChoice && (PC->WasInputKeyJustPressed(EKeys::J) || Code == ASTBHud::ChoiceButton);
	const bool bNo = Now.bChoice && !bYes && (PC->WasInputKeyJustPressed(EKeys::N) || Code == ASTBHud::ChoiceButton + 1);
	const bool bClose = !Now.bChoice && (PC->WasInputKeyJustPressed(EKeys::Enter) || Code == ASTBHud::ContinueButton);
	if (!bYes && !bNo && !bClose)
	{
		return;
	}
	if (Now.Story >= 0)
	{
		StoryDone |= 1 << Id;
		if (bYes) { StoryChoice |= 1 << Id; }
	}
	const int32 Who = Now.Visitor;
	switch (Id)
	{
	case StorySecret:
	case StoryTruth:
	case StoryFriends:
	case StoryRegroup:
		AddRuf(8);
		break;
	case StoryParty:
		AddRuf(10);
		break;
	case StoryBigBuy:
		if (bYes) { Account -= FMath::Min(50000, FMath::Max(0, Account)); AddRuf(6); }
		else { AddRuf(2); }
		break;
	case StoryLie:
		AddRuf(((StoryChoice & (1 << StoryReunion)) != 0) ? 5 : -25);
		break;
	case StoryRepay:
		if ((StoryChoice & (1 << StoryAlexLoan)) != 0) { Account -= 2000; }
		break;
	case StoryAnschreiben:
		if (bYes) { Account -= 40; AddRuf(4); }
		else { AddRuf(-2); }
		break;
	case StoryOffer:
		if (bYes)
		{
			CloseDoor();
			Phase = 5;
			Ending = 1;
			Mail = TEXT("VERKAUFT.\n\nKranz zahlt, die Schulden sind weg. Über dem Betrieb hängt jetzt sein Schild.\nIm Wirtshaus redet keiner mehr mit dir.");
			return;
		}
		AddRuf(6);
		break;
	case StoryReunion:
		AddRuf(bYes ? 8 : 15);
		break;
	case StoryFirstJob:
		if (bYes) { Account += 600; AddRuf(-3); }
		else { AddRuf(3); }
		break;
	case StoryAlexLoan:
		if (bYes) { Account += 2000; }
		else { AddRuf(2); }
		break;
	case StoryClub:
		if (bYes) { Account -= 5000; AddRuf(10); }
		else { AddRuf(-4); }
		break;
	case StoryInventor:
		if (bYes) { Account -= FMath::Min(20000, FMath::Max(0, Account)); }
		break;
	case StoryAdvisor:
		if (bYes) { Account -= FMath::Min(400000, FMath::Max(0, Account)); }
		else { AddRuf(5); }
		break;
	case VisitKid:
		if (bYes) { Account -= 5; AddRuf(2); }
		else { AddRuf(-1); }
		break;
	case VisitNeighbour:
		if (bYes) { Account -= 10; AddRuf(3); }
		else { AddRuf(-3); }
		break;
	case VisitBrigade:
		if (bYes) { Account -= 30; AddRuf(4); }
		else { AddRuf(-1); }
		break;
	case VisitMechanic:
		if (bYes) { Account -= 50; AddRuf(2); }
		break;
	case VisitPriest:
		if (bYes) { Account -= 40; AddRuf(5); }
		break;
	case VisitBaker:
		bFit = true;
		break;
	case VisitTeacher:
		if (bYes) { Account -= 30; AddRuf(5); }
		else { AddRuf(-2); }
		break;
	case VisitLotto:
		if (bYes)
		{
			const bool bWon = FMath::FRand() < 0.15f;
			Account += bWon ? 50 : -10;
			Tell(bWon ? TEXT("Gewonnen! 60 Euro.") : TEXT("Niete. Gertis Gefühl war Hunger."), bWon ? FColor::Green : FColor::White);
		}
		break;
	default:
		break;
	}
	CloseDoor();
	SetCursor(PC, false);
	if (ASTBWalker* Walker = HomeWalker.Get())
	{
		Walker->bNoLook = false;
	}
	SaveGame();
	const TCHAR* Reply = Figures[Who].Happy[FMath::RandRange(0, 1)];
	ShowSubtitle(Who, Reply, 4.5f);
	if (Audio && !Audio->IsSpeaking())
	{
		Audio->Say(Who, Reply);
	}
}
