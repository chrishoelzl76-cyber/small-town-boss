// Ereignisse während der Fahrt, Taxi-Funk, Haltewunsch, Bitten der Stammgäste und der Bus-Ausbau
#include "STBGameMode.h"
#include "STBAudio.h"
#include "STBHud.h"
#include "STBBus.h"
#include "STBLines.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "Misc/ConfigCacheIni.h"

using namespace STBLines;

namespace
{
	const int32 TaxiVIPs[] = { Benedikt, Moser, Franzi, Amara, Pichler, Kranz, Ziegler, Sabine };
}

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
		if (!R.bAsleep && !R.bLeaving && R.Ticket == 0 && R.Figure != Thief && R.Figure != Sepp && !(TaxiStage == 3 && R.Figure == TaxiFigure) && !Figures[R.Figure].bChild)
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

// ------------------------------------------------------------------ Taxi-Funk ("Bus und Taxi")

bool ASTBGameMode::GetTaxiHudInfo(int32& OutStage, FString& OutTitle, FString& OutDetail, int32& OutSeconds) const
{
	OutStage = TaxiStage;
	if (TaxiStage == 0 || TaxiFigure < 0 || !Stops.IsValidIndex(TaxiFromStop) || !Stops.IsValidIndex(TaxiToStop))
	{
		return false;
	}
	OutSeconds = FMath::Max(0, FMath::CeilToInt(TaxiTime));
	const TCHAR* Name = Figures[TaxiFigure].Name;
	if (TaxiStage == 1)
	{
		OutTitle = FString::Printf(TEXT("TAXI-FUNK: %s (%d Euro)"), Name, TaxiFare);
		OutDetail = FString::Printf(TEXT("Abholung: %s  ->  Ziel: %s"), *Stops[TaxiFromStop].Name, *Stops[TaxiToStop].Name);
	}
	else if (TaxiStage == 2)
	{
		OutTitle = FString::Printf(TEXT("TAXI-FAHRT: %s abholen (%d Euro)"), Name, TaxiFare);
		OutDetail = FString::Printf(TEXT("Halt bei %s anfahren & Tür öffnen"), *Stops[TaxiFromStop].Name);
	}
	else
	{
		OutTitle = FString::Printf(TEXT("TAXI-GAST AN BORD: %s"), Name);
		OutDetail = FString::Printf(TEXT("Ziel: %s  (%d Euro + 20 € Schnellbonus)"), *Stops[TaxiToStop].Name, TaxiFare);
	}
	return true;
}

void ASTBGameMode::CheckTaxiStop(int32 StopIndex, ASTBBus* Bus)
{
	if (TaxiStage == 2 && StopIndex == TaxiFromStop)
	{
		if (AddRider(TaxiFigure, StopIndex, Bus))
		{
			const int32 Idx = FindFigure(TaxiFigure);
			if (Idx != INDEX_NONE)
			{
				Riders[Idx].Ticket = 0;
				Riders[Idx].bChecked = true;
				Speak(Idx, TEXT("Danke fürs Abholen! Bitte schnell weiter!"), Bus);
			}
			TaxiStage = 3;
			TaxiTime = 95.f;
			Tell(FString::Printf(TEXT("Taxi-Gast %s eingestiegen! Ziel: %s."), Figures[TaxiFigure].Name, *Stops[TaxiToStop].Name), FColor::Cyan);
		}
		else
		{
			Tell(TEXT("Kein freier Sitzplatz mehr fürs Taxi!"), FColor::Red);
			TaxiStage = 0;
		}
	}
	else if (TaxiStage == 3 && StopIndex == TaxiToStop)
	{
		const int32 Idx = FindFigure(TaxiFigure);
		if (Idx != INDEX_NONE)
		{
			Riders.RemoveAt(Idx);
		}
		const int32 Bonus = TaxiTime > 0.f ? 20 : 0;
		const int32 Total = TaxiFare + Bonus;
		Money += Total;
		AddXP(25);
		AddRuf(2);
		Hearts[TaxiFigure] = FMath::Min(5, Hearts[TaxiFigure] + 1);
		ShowSubtitle(TaxiFigure, TEXT("Besten Dank für die flotte Fahrt! Stimmt so."), 5.f);
		Tell(FString::Printf(TEXT("Taxi-Auftrag erledigt! +%d Euro%s, Ruf +2"), Total, Bonus > 0 ? TEXT(" (inkl. 20 € Schnellbonus)") : TEXT("")), FColor::Green);
		TaxiStage = 0;
		TaxiFigure = -1;
	}
}

void ASTBGameMode::UpdateTaxi(float DeltaSeconds, APlayerController* PC, ASTBBus* Bus, bool bAtWheel)
{
	if (TaxiStage == 0)
	{
		if (bAtWheel && !Bus->IsBroken() && !HasCustomer() && DlgStep == 0 && (NextTaxiTime -= DeltaSeconds) <= 0.f)
		{
			NextTaxiTime = FMath::FRandRange(65.f, 110.f);
			if (Stops.Num() >= 2 && Riders.Num() < Bus->ActiveSeatCount())
			{
				int32 Candidate = TaxiVIPs[FMath::RandRange(0, static_cast<int32>(UE_ARRAY_COUNT(TaxiVIPs)) - 1)];
				if (FindFigure(Candidate) == INDEX_NONE)
				{
					TaxiFigure = Candidate;
					TaxiFromStop = FMath::RandRange(0, Stops.Num() - 1);
					TaxiToStop = (TaxiFromStop + FMath::RandRange(1, Stops.Num() - 1)) % Stops.Num();
					TaxiFare = FMath::RandRange(45, 85);
					TaxiTime = 20.f;
					TaxiStage = 1;
					if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("piep"), 0.5f); }
				}
			}
		}
		return;
	}

	TaxiTime -= DeltaSeconds;
	if (TaxiStage == 1)
	{
		float MouseX = 0.f;
		float MouseY = 0.f;
		const ASTBHud* Hud = Cast<ASTBHud>(PC->GetHUD());
		const int32 Code = Hud && PC->WasInputKeyJustPressed(EKeys::LeftMouseButton) && PC->GetMousePosition(MouseX, MouseY) ? Hud->ButtonAt(MouseX, MouseY) : 0;

		const bool bAccept = (bAtWheel && GetBusChoiceMode() == 0 && PC->WasInputKeyJustPressed(EKeys::One)) || Code == ASTBHud::TaxiButton;
		const bool bDecline = (bAtWheel && GetBusChoiceMode() == 0 && PC->WasInputKeyJustPressed(EKeys::Two)) || Code == ASTBHud::TaxiButton + 1;

		if (bAccept)
		{
			TaxiStage = 2;
			TaxiTime = 95.f;
			SayAsDriver(TEXT("Verstanden, ich bin unterwegs!"));
			Tell(FString::Printf(TEXT("Taxi angenommen: %s bei %s abholen!"), Figures[TaxiFigure].Name, *Stops[TaxiFromStop].Name), FColor::Cyan);
		}
		else if (bDecline || TaxiTime <= 0.f)
		{
			TaxiStage = 0;
			TaxiFigure = -1;
		}
	}
	else if (TaxiStage == 2 && TaxiTime <= 0.f)
	{
		Tell(FString::Printf(TEXT("Taxi-Auftrag verpasst: %s hat ein anderes Auto genommen."), Figures[TaxiFigure].Name), FColor::Red);
		AddRuf(-1);
		TaxiStage = 0;
		TaxiFigure = -1;
	}
	else if (TaxiStage == 3 && FindFigure(TaxiFigure) == INDEX_NONE)
	{
		TaxiStage = 0;
		TaxiFigure = -1;
	}
}

// ------------------------------------------------------------------ Items & Ereignisse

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
	else if (Riders.Num() < Bus->ActiveSeatCount())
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
			float MouseX = 0.f;
			float MouseY = 0.f;
			const ASTBHud* Hud = Cast<ASTBHud>(PC->GetHUD());
			const int32 Code = Hud && PC->WasInputKeyJustPressed(EKeys::LeftMouseButton) && PC->GetMousePosition(MouseX, MouseY) ? Hud->ButtonAt(MouseX, MouseY) : 0;

			if (PC->WasInputKeyJustPressed(EKeys::One) || Code == ASTBHud::ChoiceButton)
			{
				DrunkTime = 0.f;
				Riders[Who].bLeaving = true;
				AddRuf(1);
				SayAsDriver(TEXT("Ist ja gut, ich halt gleich."));
			}
			else if (PC->WasInputKeyJustPressed(EKeys::Two) || Code == ASTBHud::ChoiceButton + 1)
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
	}

	if (PC->WasInputKeyJustPressed(EKeys::P))
	{
		EventTime = 0.f;
		NextBell = FMath::Min(NextBell, 8.f);
	}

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

// Am PC: Trinkgeld in den Bus stecken (wird in STBHud::DrawPC gezeichnet)
void ASTBGameMode::UpdateShop(APlayerController* PC)
{
	const int32 Prices[] = { 60, 40, 200 };
	float MouseX = 0.f;
	float MouseY = 0.f;
	const ASTBHud* Hud = Cast<ASTBHud>(PC->GetHUD());
	const int32 Code = Hud && PC->WasInputKeyJustPressed(EKeys::LeftMouseButton) && PC->GetMousePosition(MouseX, MouseY) ? Hud->ButtonAt(MouseX, MouseY) : 0;

	if (PC->WasInputKeyJustPressed(EKeys::E) || Code == ASTBHud::BackButton)
	{
		bShop = false;
		return;
	}
	int32 Choice = PC->WasInputKeyJustPressed(EKeys::One) ? 0 : PC->WasInputKeyJustPressed(EKeys::Two) ? 1 : PC->WasInputKeyJustPressed(EKeys::Three) ? 2 : -1;
	if (Code >= ASTBHud::PCButton && Code < ASTBHud::PCButton + 3)
	{
		Choice = Code - ASTBHud::PCButton;
	}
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
	GConfig->SetInt(*SlotSection(), TEXT("Ausbau"), Upgrades, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
	SaveGame();
	Tell(TEXT("Eingebaut!"), FColor::Green);
}
