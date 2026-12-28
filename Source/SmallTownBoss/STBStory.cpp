// Der Spielkreislauf: jeden Morgen Post mit Frist, Tagesereignis und Szenen aus der gewählten Geschichte.
#include "STBGameMode.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

namespace
{
	enum ESTBStoryId
	{
		StoryNotebook, StoryAnschreiben, StoryOffer, StorySecret,
		StoryReunion, StoryFirstJob, StoryAlexLoan, StoryLie, StoryRepay, StoryTruth,
		StoryClub, StoryInventor, StoryAdvisor, StoryCrash, StoryFriends
	};

	struct FSTBStoryScene
	{
		ESTBStoryId Id;
		int32 Story;
		int32 Day;
		bool bChoice;
		const TCHAR* Text;
		const TCHAR* Yes;
		const TCHAR* No;
	};

	const FSTBStoryScene Scenes[] =
	{
		{ StoryNotebook, 0, 2, false, TEXT("Im Staub liegt Opas Notizbuch. Lauter Namen und Beträge.\nWofür hat er so viel Geld gebraucht?"), TEXT(""), TEXT("") },
		{ StoryAnschreiben, 0, 3, true, TEXT("Oma Resi: \"Beim Opa hab ich immer anschreiben dürfen, gell?\"\nDarf sie weiter anschreiben lassen?"), TEXT("Ja, wie beim Opa (-40 Euro, Ruf +4)"), TEXT("Nein, bar oder gar nicht (Ruf -2)") },
		{ StoryOffer, 0, 8, true, TEXT("Rudi Kranz sitzt am Küchentisch: \"Ich zahl alle deine Schulden. Du musst mir nur alles verkaufen.\"\nMama schaut dich an, Papa schaut in den Kaffee."), TEXT("Verkaufen (das Spiel endet)"), TEXT("Niemals (Ruf +6)") },
		{ StorySecret, 0, 30, false, TEXT("Jetzt verstehst du das Notizbuch: Opa hat heimlich Leuten geholfen, der halben Stadt.\nDie Leute erzählen es dir selber. (Ruf +8)"), TEXT(""), TEXT("") },

		{ StoryReunion, 1, 3, true, TEXT("Klassentreffen. Alle fragen, was du in der Großstadt gemacht hast.\nSagst du die Wahrheit?"), TEXT("Ehrlich: es ist schiefgegangen (Ruf +8)"), TEXT("Prahlen: Geschäftsführer, was sonst (Ruf +15)") },
		{ StoryFirstJob, 1, 6, true, TEXT("Ausgerechnet Rudi Kranz hat Arbeit für dich. Die Bedingungen sind mies."), TEXT("Annehmen (+600 Euro, Ruf -3)"), TEXT("Ablehnen (Ruf +3)") },
		{ StoryAlexLoan, 1, 10, true, TEXT("Alex: \"Ich hab 2.000 Euro gespart. Zahlst sie mir halt zurück.\""), TEXT("Annehmen (+2.000 Euro, in drei Wochen zurück)"), TEXT("Du schaffst das allein (Ruf +2)") },
		{ StoryLie, 1, 15, false, TEXT("Ein alter Kollege war beim Imbiss und hat erzählt, was wirklich war."), TEXT(""), TEXT("") },
		{ StoryRepay, 1, 28, false, TEXT("Zahltag bei Alex."), TEXT(""), TEXT("") },
		{ StoryTruth, 1, 32, false, TEXT("Das ganze Dorf redet über die Großstadt. Und dann sagt die Wirtin: \"Na und? Jetzt bist du da.\" (Ruf +8)"), TEXT(""), TEXT("") },

		{ StoryClub, 2, 3, true, TEXT("Die Feuerwehr, die Blasmusik und ein Cousin dritten Grades stehen vor der Tür."), TEXT("Jedem etwas geben (-5.000 Euro, Ruf +10)"), TEXT("Tür zu (Ruf -4)") },
		{ StoryInventor, 2, 8, true, TEXT("Ein Erfinder braucht 20.000 Euro für die selbstfahrende Schubkarre."), TEXT("Investieren (-20.000 Euro)"), TEXT("Nein danke") },
		{ StoryAdvisor, 2, 14, true, TEXT("Ein charmanter Berater hat eine todsichere Anlage: \"Nur heute. Alle vertrauen mir.\"\nSein Ausweis ist an der Ecke überklebt."), TEXT("400.000 Euro anlegen"), TEXT("Höflich hinauswerfen (Ruf +5)") },
		{ StoryCrash, 2, 18, false, TEXT("Der Berater ist weg. Am Friseurtisch liegt nur noch seine Visitenkarte."), TEXT(""), TEXT("") },
		{ StoryFriends, 2, 30, false, TEXT("Seit sich herumspricht, dass du selber arbeitest, grüßen dich andere Leute. Die besseren. (Ruf +8)"), TEXT(""), TEXT("") },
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
	const int32 Percent = DayEvent == 1 ? 125 : DayEvent == 2 ? 90 : DayEvent == 3 ? 110 : 100;
	return Amount * Percent / 100;
}

void ASTBGameMode::OpenMorning()
{
	Phase = 4;
	Scene = -1;
	Ending = 0;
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
	if (BusHealth <= 60)
	{
		Mail += FString::Printf(TEXT("\nDein Bus ist nur noch bei %d %%. Ab in die Werkstatt, sonst bleibt er liegen."), BusHealth);
	}

	// Ende erreicht?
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
		Mail = Ending == 2 ? TEXT("SCHULDENFREI!\n\nFrau Pichler bringt persönlich Blumen. Der Betrieb gehört dir.\nUnd du entscheidest, ob du wie Opa anschreiben lässt.\n\nENTER: weiterspielen")
			: StoryId == 1 ? TEXT("DIE ERÖFFNUNGSFEIER\n\nWer früher gelacht hat, steht jetzt in der Schlange. Du bist wirklich daheim.\n\nENTER: weiterspielen")
			: TEXT("REICH ODER NICHT\n\nDu weißt jetzt, auf wen du zählen kannst.\n\nENTER: weiterspielen");
		SaveGame();
		return;
	}

	// Die nächste fällige Szene, höchstens eine je Morgen
	for (int32 i = 0; i < static_cast<int32>(UE_ARRAY_COUNT(Scenes)); ++i)
	{
		const FSTBStoryScene& Next = Scenes[i];
		if (Next.Story != StoryId || Day < Next.Day || (StoryDone & (1 << Next.Id)) != 0)
		{
			continue;
		}
		Scene = i;
		Mail += FString::Printf(TEXT("\n\n--------\n%s"), Next.Text);
		switch (Next.Id)
		{
		case StorySecret:
		case StoryTruth:
		case StoryFriends:
			AddRuf(8);
			break;
		case StoryLie:
			if ((StoryChoice & (1 << StoryReunion)) == 0)
			{
				AddRuf(-25);
				Mail += TEXT("\nDeine Geschichte vom Geschäftsführer ist geplatzt. (Ruf -25)");
			}
			else
			{
				AddRuf(5);
				Mail += TEXT("\nWar eh nichts Neues, du warst ja ehrlich. (Ruf +5)");
			}
			break;
		case StoryRepay:
			if ((StoryChoice & (1 << StoryAlexLoan)) != 0)
			{
				Account -= 2000;
				Mail += TEXT("\nDu gibst Alex die 2.000 Euro zurück.");
			}
			else
			{
				Mail += TEXT("\nAlex will nur auf ein Bier. Du schuldest nichts.");
			}
			break;
		case StoryCrash:
			if ((StoryChoice & (1 << StoryAdvisor)) != 0)
			{
				Mail += TEXT("\nDeine 400.000 Euro sind mit ihm verreist. Jetzt zeigt sich, wer bleibt.");
			}
			else
			{
				Mail += TEXT("\nDein Geld hat er nicht. Dafür das vom Obmann der Schützen.");
			}
			break;
		default:
			break;
		}
		if (Next.bChoice)
		{
			Mail += FString::Printf(TEXT("\n\n  J  %s\n  N  %s"), Next.Yes, Next.No);
		}
		else
		{
			StoryDone |= 1 << Next.Id;
			SaveGame();
		}
		break;
	}
	if (Scene < 0 || !Scenes[Scene].bChoice)
	{
		Mail += TEXT("\n\nENTER: aufstehen");
	}
}

void ASTBGameMode::UpdateMorning(APlayerController* PC)
{
	GEngine->AddOnScreenDebugMessage(30, 0.f, FColor::White, Mail, true, FVector2D(1.4f, 1.4f));
	const bool bAsk = Phase == 4 && Scene >= 0 && Scenes[Scene].bChoice;
	if (!bAsk)
	{
		if (PC->WasInputKeyJustPressed(EKeys::Enter))
		{
			GEngine->ClearOnScreenDebugMessages();
			if (Phase == 5 && Ending == 1)
			{
				Phase = 3; // verkauft: neues Spiel
				SetupStep = 0;
			}
			else
			{
				Phase = 0;
			}
		}
		return;
	}

	const bool bYes = PC->WasInputKeyJustPressed(EKeys::J);
	if (!bYes && !PC->WasInputKeyJustPressed(EKeys::N))
	{
		return;
	}
	const ESTBStoryId Id = Scenes[Scene].Id;
	StoryDone |= 1 << Id;
	if (bYes) { StoryChoice |= 1 << Id; }
	switch (Id)
	{
	case StoryAnschreiben:
		if (bYes) { Account -= 40; AddRuf(4); }
		else { AddRuf(-2); }
		break;
	case StoryOffer:
		if (bYes)
		{
			Phase = 5;
			Ending = 1;
			Mail = TEXT("VERKAUFT.\n\nKranz zahlt, die Schulden sind weg. Über dem Betrieb hängt jetzt sein Schild.\nIm Wirtshaus redet keiner mehr mit dir.\n\nENTER: noch einmal von vorne");
			GEngine->ClearOnScreenDebugMessages();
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
	default:
		break;
	}
	SaveGame();
	Phase = 0;
	GEngine->ClearOnScreenDebugMessages();
}
