// Ereignisse während der Fahrt, Haltewunsch, Bitten der Stammgäste und der Bus-Ausbau
#include "STBGameMode.h"
#include "STBAudio.h"
#include "STBBus.h"
#include "STBLines.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "Misc/ConfigCacheIni.h"

using namespace STBLines;

int32 ASTBGameMode::RiderById(int32 Id) const
{
	return Riders.IndexOfByPredicate([Id](const FSTBRider& R) { return R.Id == Id; });
}

int32 ASTBGameMode::RandomAdult() const
{
	TArray<int32> Free;
	for (int32 i = 0; i < Riders.Num(); ++i)
	{
		const FSTBRider& R = Riders[i];
		if (!R.bAsleep && !R.bLeaving && R.Ticket == 0 && R.Figure != Thief && R.Figure != Sepp && !Figures[R.Figure].bChild)
		{
			Free.Add(i);
		}
	}
	return Free.Num() > 0 ? Free[FMath::RandRange(0, Free.Num() - 1)] : INDEX_NONE;
}

void ASTBGameMode::ResetFun(ASTBBus* Bus)
{
	EventTime = 45.f;
	LastEvent = -1;
	TeethId = -1;
	HenId = -1;
	DrunkTime = 0.f;
	BellTime = 0.f;
	NextBell = 70.f;
	ParcelStop = -1;
	LateTime = 0.f;
	for (int32 i = 0; i < ASTBBus::ItemCount; ++i)
	{
		Bus->SetItem(i, false, 0.f, 0.f, 0.f);
	}
}

// 0 Gebiss aufheben, 1 Henne fangen
bool ASTBGameMode::UseItem(int32 Item, ASTBBus* Bus)
{
	int32& Id = Item == 0 ? TeethId : HenId;
	const int32 Who = RiderById(Id);
	Id = -1;
	if (Who != INDEX_NONE)
	{
		Speak(Who, Item == 0 ? TEXT("Mein Gebiss! Du bist ein Engel.") : TEXT("Da ist ja meine Berta. Dank dir!"), Bus);
		Animate(Who, 1, 3.f);
	}
	Cash(500);
	AddRuf(3);
	Tell(TEXT("5 Euro Finderlohn."), FColor::Green);
	return true;
}

void ASTBGameMode::CheckParcel(int32 StopIndex, ASTBBus* Bus)
{
	if (ParcelStop == StopIndex)
	{
		ParcelStop = -1;
		Cash(1500);
		AddRuf(2);
		Tell(TEXT("Packerl abgegeben: 15 Euro."), FColor::Green);
	}
}

// An der Haltestelle hat manchmal wer eine Bitte.
void ASTBGameMode::StartRequest(ASTBBus* Bus)
{
	const int32 Who = RandomAdult();
	if (Who == INDEX_NONE || LateTime > 0.f || FMath::FRand() > 0.3f)
	{
		return;
	}
	const int32 NextStop = NextStopIndex();
	if (FMath::RandBool() && ParcelStop < 0 && NextStop >= 0)
	{
		ParcelStop = NextStop;
		Speak(Who, TEXT("Nimmst du mir das Packerl mit? Nur eine Station."), Bus);
		Tell(FString::Printf(TEXT("Packerl für %s. Gibt 15 Euro."), *Stops[NextStop].Name), FColor::Cyan);
	}
	else if (Riders.Num() < ASTBBus::SeatCount)
	{
		LateTime = 14.f;
		Speak(Who, TEXT("Wart! Mein Nachbar rennt noch her!"), Bus);
	}
}

void ASTBGameMode::UpdateFun(float DeltaSeconds, APlayerController* PC, ASTBBus* Bus, bool bAtWheel)
{
	const float Speed = FMath::Abs(Bus->GetSpeed());
	const bool bStanding = Speed < 5.f;

	// Nachzügler: Tür offen lassen, bis er da ist
	if (LateTime > 0.f)
	{
		if (!Bus->IsDoorOpen())
		{
			LateTime = 0.f;
			AddRuf(-2);
			Tell(TEXT("Du hast ihm die Tür vor der Nase zugemacht."), FColor::Red);
		}
		else if ((LateTime -= DeltaSeconds) <= 0.f)
		{
			LateTime = 0.f;
			if (AddRider(Guest, -1, Bus))
			{
				Cash(540);
				AddRuf(2);
				Tell(TEXT("Er hat's geschafft. Fahrschein und 3 Euro Trinkgeld."), FColor::Green);
			}
		}
		else
		{
			GEngine->AddOnScreenDebugMessage(13, 0.f, FColor::Cyan, FString::Printf(TEXT("Warten! Nachzügler in %d Sekunden. Tür offen lassen."), FMath::CeilToInt(LateTime)));
		}
	}

	// Haltewunsch: Klingel, dann rechts ran
	if (BellTime > 0.f)
	{
		const int32 Who = RiderById(BellId);
		BellTime -= DeltaSeconds;
		if (bStanding)
		{
			Excused += DeltaSeconds;
		}
		if (Who == INDEX_NONE || (Bus->IsDoorOpen() && bStanding))
		{
			BellTime = 0.f;
			if (Who != INDEX_NONE)
			{
				Riders.RemoveAt(Who);
				++DayRides;
			}
			Cash(200);
			AddRuf(2);
			Tell(TEXT("Haltewunsch erfüllt: 2 Euro Trinkgeld."), FColor::Green);
		}
		else if (BellTime <= 0.f)
		{
			Speak(Who, TEXT("Hallo?! Ich hab geläutet!"), Bus);
			Animate(Who, 2, 4.f);
			Annoy(Who, 2, Bus);
			AddRuf(-2);
		}
		else
		{
			GEngine->AddOnScreenDebugMessage(14, 0.f, FColor::Orange, FString::Printf(TEXT("HALTEWUNSCH: %s will raus. Anhalten und Tür auf (noch %d s)."), Figures[Riders[Who].Figure].Name, FMath::CeilToInt(BellTime)));
		}
	}
	else if (bAtWheel && Speed > 500.f && (NextBell -= DeltaSeconds) <= 0.f)
	{
		NextBell = FMath::FRandRange(90.f, 160.f);
		const int32 Who = RandomAdult();
		if (Who != INDEX_NONE)
		{
			BellId = Riders[Who].Id;
			BellTime = 25.f;
			if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("klingel"), 0.8f); }
			Animate(Who, 3, 3.f);
		}
	}

	// Der Betrunkene will mitten auf der Strecke raus
	if (DrunkTime > 0.f)
	{
		const int32 Who = RiderById(DrunkId);
		DrunkTime -= DeltaSeconds;
		if (Who == INDEX_NONE)
		{
			DrunkTime = 0.f;
		}
		else if (DrunkTime <= 0.f)
		{
			Speak(Who, TEXT("Keiner hört mir zu! Saubande!"), Bus);
			for (int32 i = Riders.Num() - 1; i >= 0; --i)
			{
				Annoy(i, 1, Bus);
			}
		}
		else if (bAtWheel)
		{
			GEngine->AddOnScreenDebugMessage(15, 0.f, FColor::Cyan, FString::Printf(TEXT("%s: \"Do wohn i! Lass mi raus!\"   1: rauslassen (anhalten, Tür auf)   2: gut zureden"), Figures[Riders[Who].Figure].Name));
			if (PC->WasInputKeyJustPressed(EKeys::One))
			{
				DrunkTime = 0.f;
				Riders[Who].bLeaving = true;
				AddRuf(1);
				SayAsDriver(TEXT("Ist ja gut, ich halt gleich."));
			}
			else if (PC->WasInputKeyJustPressed(EKeys::Two))
			{
				DrunkTime = 0.f;
				if (FMath::FRand() < 0.6f)
				{
					Speak(Who, TEXT("Na gut. Du bist a Netter."), Bus);
					AddRuf(2);
				}
				else
				{
					Speak(Who, TEXT("Gar nix bin i! Sing ma lieber eins!"), Bus);
					Animate(Who, 3, 5.f);
					const int32 Other = RandomAdult();
					Annoy(Other, 1, Bus);
				}
			}
		}
	}

	// Gebiss und Henne
	if (TeethId >= 0 && RiderById(TeethId) == INDEX_NONE)
	{
		TeethId = -1;
		AddRuf(-2);
		Tell(TEXT("Ausgestiegen ohne Gebiss. Das gibt Gerede."), FColor::Red);
	}
	if (HenId >= 0 && RiderById(HenId) == INDEX_NONE)
	{
		HenId = -1;
		AddRuf(-2);
		Tell(TEXT("Die Henne ist mit ausgestiegen. Irgendwie."), FColor::Yellow);
	}
	if (HenId >= 0)
	{
		HenTime += DeltaSeconds;
		HenX = -80.f + 220.f * FMath::Sin(HenTime * 0.8f);
		GEngine->AddOnScreenDebugMessage(16, 0.f, FColor::Orange, TEXT("Die Henne ist los! Anhalten, G, fangen (E)."));
	}
	if (TeethId >= 0)
	{
		GEngine->AddOnScreenDebugMessage(17, 0.f, FColor::Orange, TEXT("Irgendwo im Gang liegt ein Gebiss. Anhalten, G, suchen (E)."));
	}

	// P: nächstes Ereignis zum Testen sofort
	if (PC->WasInputKeyJustPressed(EKeys::P))
	{
		EventTime = 0.f;
		NextBell = FMath::Min(NextBell, 8.f);
	}

	// Alle paar Minuten passiert etwas.
	if (bAtWheel && Speed > 300.f && !HasCustomer() && !Bus->IsBroken() && DrunkTime <= 0.f && DlgStep == 0 && TeethId < 0 && HenId < 0 && (EventTime -= DeltaSeconds) <= 0.f)
	{
		EventTime = FMath::FRandRange(80.f, 130.f);
		const int32 Who = RandomAdult();
		if (Who != INDEX_NONE)
		{
			int32 Event = FMath::RandRange(0, 2);
			if (Event == LastEvent)
			{
				Event = (Event + 1) % 3;
			}
			LastEvent = Event;
			Animate(Who, 3, 3.f);
			if (Event == 0)
			{
				TeethId = Riders[Who].Id;
				TeethAt = FVector2D(FMath::FRandRange(-300.f, 150.f), FMath::FRandRange(-20.f, 20.f));
				Speak(Who, TEXT("Jessas, mein Gebiss! Es ist mir rausgefallen!"), Bus);
			}
			else if (Event == 1)
			{
				HenId = Riders[Who].Id;
				HenTime = 0.f;
				Speak(Who, TEXT("Meine Henne ist aus dem Koffer!"), Bus);
			}
			else
			{
				DrunkId = Riders[Who].Id;
				DrunkTime = 18.f;
				Speak(Who, TEXT("Do wohn i! Lass mi raus!"), Bus);
			}
		}
	}

	Bus->SetItem(0, TeethId >= 0, static_cast<float>(TeethAt.X), static_cast<float>(TeethAt.Y), 30.f);
	Bus->SetItem(1, HenId >= 0, HenX, FMath::Sin(HenTime * 5.f) * 15.f, FMath::Cos(HenTime * 0.8f) >= 0.f ? 0.f : 180.f);
	Bus->SetItem(2, ParcelStop >= 0, 230.f, 45.f, 0.f);
	Bus->SetDackel((Upgrades & 1) != 0);
}

// Am PC: Trinkgeld in den Bus stecken
void ASTBGameMode::UpdateShop(APlayerController* PC)
{
	const TCHAR* Names[] = { TEXT("Wackeldackel (Gäste besser gelaunt)"), TEXT("Dreiklanghupe (Taste H)"), TEXT("Kaffeemaschine (Kaffee zum Fahrschein)") };
	const int32 Prices[] = { 60, 40, 200 };
	FString Menu = FString::Printf(TEXT("BUS AUSBAUEN      Konto:  %d Euro\n\n"), Account);
	for (int32 i = 0; i < 3; ++i)
	{
		Menu = Menu + FString::Printf(TEXT("  %d  %s:  %d Euro %s\n"), i + 1, Names[i], Prices[i], (Upgrades & (1 << i)) != 0 ? TEXT("(eingebaut)") : TEXT(""));
	}
	Menu = Menu + TEXT("\nE: zurück");
	GEngine->AddOnScreenDebugMessage(30, 0.f, FColor::White, Menu, true, FVector2D(1.4f, 1.4f));

	if (PC->WasInputKeyJustPressed(EKeys::E))
	{
		bShop = false;
		GEngine->ClearOnScreenDebugMessages();
		return;
	}
	const int32 Choice = PC->WasInputKeyJustPressed(EKeys::One) ? 0 : PC->WasInputKeyJustPressed(EKeys::Two) ? 1 : PC->WasInputKeyJustPressed(EKeys::Three) ? 2 : -1;
	if (Choice < 0 || (Upgrades & (1 << Choice)) != 0)
	{
		return;
	}
	if (Account < Prices[Choice])
	{
		Tell(TEXT("Dafür reicht das Konto noch nicht."), FColor::Red);
		return;
	}
	Account -= Prices[Choice];
	Upgrades |= 1 << Choice;
	GConfig->SetInt(TEXT("SmallTownBoss"), TEXT("Ausbau"), Upgrades, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
	SaveGame();
}
