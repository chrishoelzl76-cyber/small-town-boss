// Reden zu Fuß und daheim: fünf Themen, alle aufgenommenen Sätze der Figur der Reihe nach.
#include "STBGameMode.h"
#include "STBAudio.h"
#include "STBDialog.h"
#include "STBLines.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

using namespace STBLines;

void ASTBGameMode::SayTown(const TCHAR* Text)
{
	GEngine->AddOnScreenDebugMessage(6, 12.f, FColor::Green, FString::Printf(TEXT("%s: %s"), Figures[ChatWith].Name, Text));
	if (Audio)
	{
		Audio->Say(ChatWith, Text);
	}
}

void ASTBGameMode::StartChat(int32 Figure, const FVector& At)
{
	ChatWith = Figure;
	ChatPos = At;
	ChatStep = 0;
	if (ChatCount.Num() < FigureCount * 5)
	{
		ChatCount.Init(0, FigureCount * 5);
	}
	// Begrüßung: acht verschiedene, der Reihe nach
	const int32 N = ChatCount[Figure * 5]++ % 8;
	SayTown(N % 2 == 0 ? Greet[Figure].Lines[(N / 2) % Greet[Figure].Num] : Figures[Figure].Talk[N / 2]);
}

void ASTBGameMode::UpdateChat(APlayerController* PC, const FVector& Here)
{
	if (FVector::Dist2D(Here, ChatPos) > 330.f || PC->WasInputKeyJustPressed(EKeys::E))
	{
		ChatWith = -1;
		GEngine->AddOnScreenDebugMessage(8, 0.f, FColor::Cyan, TEXT(""));
		return;
	}
	const int32 Figure = ChatWith;
	const FFigure& Who = Figures[Figure];
	const bool bBusy = Audio && Audio->IsSpeaking(); // erst ausreden lassen
	const int32 Key = bBusy ? 0 : PC->WasInputKeyJustPressed(EKeys::One) ? 1 : PC->WasInputKeyJustPressed(EKeys::Two) ? 2 : PC->WasInputKeyJustPressed(EKeys::Three) ? 3 : PC->WasInputKeyJustPressed(EKeys::Four) ? 4 : PC->WasInputKeyJustPressed(EKeys::Five) ? 5 : PC->WasInputKeyJustPressed(EKeys::Six) ? 6 : PC->WasInputKeyJustPressed(EKeys::Seven) ? 7 : PC->WasInputKeyJustPressed(EKeys::Eight) ? 8 : 0;

	if (ChatStep == 1)
	{
		const STBDialog::FTalk& Talk = STBDialog::Talks[ChatTree];
		GEngine->AddOnScreenDebugMessage(8, 0.f, FColor::Cyan, FString::Printf(TEXT("1: %s   2: %s   3: %s"), Talk.Mine[0], Talk.Mine[1], Talk.Mine[2]));
		if (Key >= 1 && Key <= 3)
		{
			SayAsDriver(Talk.Mine[Key - 1]);
			SayTown(Talk.Back[Key - 1]);
			ChatStep = 2;
		}
		return;
	}
	if (ChatStep == 2)
	{
		if (!bBusy)
		{
			SayTown(STBDialog::Talks[ChatTree].Then);
			ChatStep = 3;
		}
		return;
	}
	if (ChatStep == 3)
	{
		const STBDialog::FTalk& Talk = STBDialog::Talks[ChatTree];
		GEngine->AddOnScreenDebugMessage(8, 0.f, FColor::Cyan, FString::Printf(TEXT("1: %s   2: %s"), Talk.Mine2[0], Talk.Mine2[1]));
		if (Key == 1 || Key == 2)
		{
			SayAsDriver(Talk.Mine2[Key - 1]);
			SayTown(Talk.Back2[Key - 1]);
			Hearts[Figure] = FMath::Min(5, Hearts[Figure] + 1);
			ChatStep = 0;
		}
		return;
	}

	GEngine->AddOnScreenDebugMessage(8, 0.f, FColor::Cyan, FString::Printf(TEXT("%s (Freundschaft %d/5)   1: Wie geht's?   2: Was gibt's Neues?   3: Erzähl von dir   4: Plaudern   5: Frech sein   E: Tschüss\n%s"), Who.Name, Hearts[Figure], *(LoveOptions(Figure) + ErrandOption(Figure))));
	if (Key == 6)
	{
		GiveGift(Figure);
		return;
	}
	if (Key == 7)
	{
		LoveStep(Figure);
		return;
	}
	if (Key == 8)
	{
		DoErrand(Figure);
		return;
	}
	if (Key == 1)
	{
		SayAsDriver(PlayerTalk[0]);
		const int32 N = ChatCount[Figure * 5 + 1]++ % (Daily[Figure].Num + 2);
		SayTown(N < Daily[Figure].Num ? Daily[Figure].Lines[N] : Who.Happy[N - Daily[Figure].Num]);
	}
	else if (Key == 2)
	{
		SayAsDriver(PlayerTalk[1]);
		// Tratsch, dazwischen was die Figur sonst zu anderen sagt
		TArray<const TCHAR*> Sayings;
		for (int32 i = 0; i < Gossip[Figure].Num; ++i)
		{
			Sayings.Add(Gossip[Figure].Lines[i]);
		}
		for (int32 i = 0; i < STBDialog::DuoCount; ++i)
		{
			const STBDialog::FDuo& Duo = STBDialog::Duos[i];
			if (Duo.A == Figure)
			{
				Sayings.Add(Duo.Lines[0]);
			}
		}
		SayTown(Sayings[ChatCount[Figure * 5 + 2]++ % Sayings.Num()]);
	}
	else if (Key == 3)
	{
		SayAsDriver(PlayerTalk[2]);
		SayTown(Friend[Figure].Lines[ChatCount[Figure * 5 + 3]++ % Friend[Figure].Num]);
	}
	else if (Key == 4)
	{
		TArray<int32> Trees;
		for (int32 i = 0; i < STBDialog::TalkCount; ++i)
		{
			if (STBDialog::Talks[i].Figure == Figure)
			{
				Trees.Add(i);
			}
		}
		if (Trees.Num() > 0)
		{
			ChatTree = Trees[ChatCount[Figure * 5 + 4]++ % Trees.Num()];
			SayTown(STBDialog::Talks[ChatTree].Open);
			ChatStep = 1;
		}
	}
	else if (Key == 5)
	{
		SayAsDriver(TEXT("Beschwerden bitte in den Auspuff sprechen."));
		int32& Line = ChatCount[Figure * 5];
		const int32 N = Line++ % (Who.bChild ? 3 : 5);
		SayTown(N < 3 ? Who.Angry[N] : Who.Adult[N - 3]);
	}
}
