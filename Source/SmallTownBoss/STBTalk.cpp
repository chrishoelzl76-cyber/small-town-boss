// Reden zu Fuß und daheim: klickbares HUD-Dialogfenster & Untertitel.
#include "STBGameMode.h"
#include "STBAudio.h"
#include "STBDialog.h"
#include "STBHud.h"
#include "STBLines.h"
#include "STBWalker.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

using namespace STBLines;

void ASTBGameMode::SayTown(const TCHAR* Text)
{
	ShowSubtitle(ChatWith, Text, 6.f);
	if (Audio)
	{
		Audio->Say(ChatWith, Text);
	}
	Gesture(ChatWith, 4); // nickt beim Reden; einzelne Themen wählen danach eine andere Geste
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
	const int32 N = ChatCount[Figure * 5]++ % 8;
	SayTown(N % 2 == 0 ? Greet[Figure].Lines[(N / 2) % Greet[Figure].Num] : Figures[Figure].Talk[N / 2]);
	Gesture(Figure, 6); // freut sich beim Begrüßen
}

void ASTBGameMode::GetChatHudInfo(FString& OutName, int32& OutHearts, int32& OutStep, TArray<FString>& OutOptions, TArray<int32>& OutCodes) const
{
	if (ChatWith < 0)
	{
		return;
	}
	const int32 Figure = ChatWith;
	const FFigure& Who = Figures[Figure];
	OutName = Who.Name;
	OutHearts = Hearts.IsValidIndex(Figure) ? Hearts[Figure] : 0;
	OutStep = ChatStep;

	if (ChatStep == 1)
	{
		const STBDialog::FTalk& Talk = STBDialog::Talks[ChatTree];
		for (int32 i = 0; i < 3; ++i)
		{
			OutOptions.Add(FString::Printf(TEXT("%d   %s"), i + 1, Talk.Mine[i]));
			OutCodes.Add(ASTBHud::ChatButton + i + 1);
		}
		return;
	}
	if (ChatStep == 2)
	{
		OutOptions.Add(TEXT("... hört zu ..."));
		OutCodes.Add(0);
		return;
	}
	if (ChatStep == 3)
	{
		const STBDialog::FTalk& Talk = STBDialog::Talks[ChatTree];
		for (int32 i = 0; i < 2; ++i)
		{
			OutOptions.Add(FString::Printf(TEXT("%d   %s"), i + 1, Talk.Mine2[i]));
			OutCodes.Add(ASTBHud::ChatButton + i + 1);
		}
		return;
	}

	OutOptions.Add(TEXT("1   Wie geht's?"));
	OutCodes.Add(ASTBHud::ChatButton + 1);
	OutOptions.Add(TEXT("2   Was gibt's Neues?"));
	OutCodes.Add(ASTBHud::ChatButton + 2);
	OutOptions.Add(TEXT("3   Erzähl mir was von dir"));
	OutCodes.Add(ASTBHud::ChatButton + 3);
	OutOptions.Add(TEXT("4   Plaudern"));
	OutCodes.Add(ASTBHud::ChatButton + 4);
	OutOptions.Add(TEXT("5   Frecher Spruch"));
	OutCodes.Add(ASTBHud::ChatButton + 5);

	if (!Who.bChild)
	{
		OutOptions.Add(TEXT("6   Geschenk machen (10 Euro)"));
		OutCodes.Add(ASTBHud::ChatButton + 6);
	}
	const FString Love = LoveOptions(Figure);
	if (Love.Contains(TEXT("7:")))
	{
		const int32 Pos = Love.Find(TEXT("7:"));
		OutOptions.Add(Love.Mid(Pos).Replace(TEXT("7:"), TEXT("7  ")));
		OutCodes.Add(ASTBHud::ChatButton + 7);
	}
	const FString Err = ErrandOption(Figure);
	if (Err.Contains(TEXT("8:")))
	{
		const int32 Pos = Err.Find(TEXT("8:"));
		OutOptions.Add(Err.Mid(Pos).Replace(TEXT("8:"), TEXT("8  ")));
		OutCodes.Add(ASTBHud::ChatButton + 8);
	}
	if (Figure == STBLines::Franzi || (bInn && (Figure == STBLines::Sepp || Figure == STBLines::Karl)))
	{
		OutOptions.Add(TEXT("9   Franzi, sing moi!"));
		OutCodes.Add(ASTBHud::ChatButton + 10);
	}
	OutOptions.Add(TEXT("E   Tschüss (Gespräch beenden)"));
	OutCodes.Add(ASTBHud::ChatButton + 9);
}

void ASTBGameMode::UpdateChat(APlayerController* PC, const FVector& Here)
{
	SetCursor(PC, true);
	if (ASTBWalker* Walker = HomeWalker.Get())
	{
		Walker->bNoLook = true;
	}

	float MouseX = 0.f;
	float MouseY = 0.f;
	const ASTBHud* Hud = Cast<ASTBHud>(PC->GetHUD());
	const int32 Code = Hud && PC->WasInputKeyJustPressed(EKeys::LeftMouseButton) && PC->GetMousePosition(MouseX, MouseY) ? Hud->ButtonAt(MouseX, MouseY) : 0;

	if (FVector::Dist2D(Here, ChatPos) > 330.f || PC->WasInputKeyJustPressed(EKeys::E) || Code == ASTBHud::ChatButton + 9)
	{
		ChatWith = -1;
		SetCursor(PC, false);
		if (ASTBWalker* Walker = HomeWalker.Get())
		{
			Walker->bNoLook = false;
		}
		return;
	}
	const int32 Figure = ChatWith;
	const FFigure& Who = Figures[Figure];
	const bool bBusy = Audio && Audio->IsSpeaking();
	int32 Key = bBusy ? 0 : PC->WasInputKeyJustPressed(EKeys::One) ? 1 : PC->WasInputKeyJustPressed(EKeys::Two) ? 2 : PC->WasInputKeyJustPressed(EKeys::Three) ? 3 : PC->WasInputKeyJustPressed(EKeys::Four) ? 4 : PC->WasInputKeyJustPressed(EKeys::Five) ? 5 : PC->WasInputKeyJustPressed(EKeys::Six) ? 6 : PC->WasInputKeyJustPressed(EKeys::Seven) ? 7 : PC->WasInputKeyJustPressed(EKeys::Eight) ? 8 : 0;
	if (!bBusy && Code >= ASTBHud::ChatButton + 1 && Code <= ASTBHud::ChatButton + 8)
	{
		Key = Code - ASTBHud::ChatButton;
	}

	if (ChatStep == 1)
	{
		const STBDialog::FTalk& Talk = STBDialog::Talks[ChatTree];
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
		if (Key == 1 || Key == 2)
		{
			SayAsDriver(Talk.Mine2[Key - 1]);
			SayTown(Talk.Back2[Key - 1]);
			Hearts[Figure] = FMath::Min(5, Hearts[Figure] + 1);
			ChatStep = 0;
		}
		return;
	}

	const bool bCanAsk = Figure == STBLines::Franzi || (bInn && (Figure == STBLines::Sepp || Figure == STBLines::Karl));
	if (bCanAsk && !bBusy && (Code == ASTBHud::ChatButton + 10 || PC->WasInputKeyJustPressed(EKeys::Nine)))
	{
		if (SongLine >= 0 || FestSongLine >= 0)
		{
			Tell(TEXT("Franzi singt gerade schon."), FColor::Yellow);
			return;
		}
		SayAsDriver(TEXT("Franzi, sing moi!"));
		bSongWanted = true;
		InnSingTime = 1.5f;
		ChatWith = -1; // Gespräch zu, damit man die Liedzeilen sieht
		SetCursor(PC, false);
		if (ASTBWalker* Walker = HomeWalker.Get())
		{
			Walker->bNoLook = false;
		}
		return;
	}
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
		Gesture(Figure, 5); // Kopfschütteln beim Tratschen
	}
	else if (Key == 3)
	{
		SayAsDriver(PlayerTalk[2]);
		SayTown(Friend[Figure].Lines[ChatCount[Figure * 5 + 3]++ % Friend[Figure].Num]);
		Gesture(Figure, 6);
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
		Gesture(Figure, 8); // winkt ab
	}
}
