// Der Spieltag: Kinderzimmer, Route wählen, Schicht fahren, Abrechnung, Opas Schulden, Speichern.
#include "STBGameMode.h"
#include "STBAudio.h"
#include "STBLines.h"
#include "STBBus.h"
#include "STBShapes.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/LightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

using namespace STBLines;

namespace
{
	struct FShiftRoute
	{
		const TCHAR* Name;
		const TCHAR* Info;
		int32 StartHour;
		int32 Pay;          // Gemeindeauftrag, wenn alle Halte geschafft sind
		int32 Count;
		int32 Stops[8];     // 0 Hauptplatz, 1 Wirtshaus, 2 Schule, 3 Gewerbegebiet
	};

	const FShiftRoute Routes[] =
	{
		{ TEXT("Dorfrunde"), TEXT("kurz und gemütlich"), 6, 1000, 5, { 0, 1, 2, 3, 0 } },
		{ TEXT("Schulfahrt"), TEXT("länger, Kinder bei der Schule"), 7, 1200, 7, { 0, 1, 2, 3, 0, 1, 2 } },
		{ TEXT("Nachtlinie"), TEXT("Nacht, Diebe und Franzi"), 20, 1400, 6, { 0, 1, 2, 3, 0, 1 } },
	};

	constexpr float MinutesPerSecond = 0.5f; // Spieluhr: 1 Sekunde = eine halbe Minute

	// Fahrplan: so schnell muss man im Schnitt sein, dazu Zeit zum Halten (zum Nachstellen)
	constexpr float PlanSpeed = 700.f; // cm je Sekunde, etwa 25 km/h
	constexpr float PlanStop = 10.f;   // Sekunden je Halt
	const FVector RoomAt(-7000.f, -7000.f, 0.f);

	// Wochenrate für Opas Schulden (Tab "Zahlen")
	int32 WeekRate(int32 Week)
	{
		if (Week <= 2) { return 1000; }
		if (Week <= 4) { return 1500; }
		if (Week <= 8) { return 1750; }
		if (Week <= 16) { return 2500; }
		if (Week <= 24) { return 3000; }
		return 0;
	}

	const TCHAR* Story(int32 Day)
	{
		if (Day == 1) { return TEXT("Testamentseröffnung: Alle erwarten ein Sparbuch. Opa hinterlässt dir Schlüssel, einen alten Bus und 80.000 Euro Schulden."); }
		if (Day == 2) { return TEXT("Im Staub liegt Opas Notizbuch. Lauter Namen und Beträge. Wofür hat er so viel Geld gebraucht?"); }
		if (Day <= 4) { return TEXT("Oma Resi: Beim Opa hab ich immer anschreiben dürfen, gell?"); }
		if (Day <= 6) { return TEXT("Am Samstag will die Bank die erste Rate. Frau Pichler vergisst nichts."); }
		if (Day <= 12) { return TEXT("Rudi Kranz: Ich zahl alle deine Schulden. Du musst mir nur alles verkaufen. Überleg nicht zu lang."); }
		if (Day <= 24) { return TEXT("Frau Pichler: Bis zum Herbst will ich 5.000 Euro auf meinem Tisch sehen."); }
		if (Day <= 48) { return TEXT("Die Namen im Notizbuch: Leute, denen Opa heimlich geholfen hat."); }
		return TEXT("Die Stadt redet über dich. Diesmal gut, wenn dein Ruf passt.");
	}
}

void ASTBGameMode::SaveGame() const
{
	FString Data = FString::Printf(TEXT("1;%d;%d;%d;%d;%d"), Day, Account, Debt, Arrears, Ruf);
	for (int32 i = 0; i < Hearts.Num(); ++i)
	{
		Data += FString::Printf(TEXT(";%d"), Hearts[i]);
	}
	FFileHelper::SaveStringToFile(Data, *FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Spielstand.txt")));
}

void ASTBGameMode::LoadGame()
{
	FString Data;
	if (!FFileHelper::LoadFileToString(Data, *FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Spielstand.txt"))))
	{
		return;
	}
	TArray<FString> Fields;
	Data.ParseIntoArray(Fields, TEXT(";"), true);
	if (Fields.Num() < 6)
	{
		return;
	}
	Day = FMath::Max(1, FCString::Atoi(*Fields[1]));
	Account = FCString::Atoi(*Fields[2]);
	Debt = FCString::Atoi(*Fields[3]);
	Arrears = FCString::Atoi(*Fields[4]);
	Ruf = FMath::Clamp(FCString::Atoi(*Fields[5]), 0, 100);
	for (int32 i = 0; i < Hearts.Num() && i + 6 < Fields.Num(); ++i)
	{
		Hearts[i] = FCString::Atoi(*Fields[i + 6]);
	}
}

void ASTBGameMode::NewGame()
{
	Day = 1;
	Account = 500;
	Debt = 80000;
	Arrears = 0;
	Ruf = 50;
	Hearts.Init(0, FigureCount);
	Talks.Init(0, FigureCount);
	SaveGame();
}

void ASTBGameMode::BuildRoom()
{
	UWorld* World = GetWorld();
	auto Box = [World](float X, float Y, float Z, const FVector& Size, const FLinearColor& Color)
	{
		STBShapes::Box(World, RoomAt + FVector(X, Y, Z), Size, Color, false);
	};
	const FLinearColor Wood(0.22f, 0.1f, 0.03f);
	const FLinearColor Wall(0.55f, 0.42f, 0.2f);
	const FLinearColor Black(0.01f, 0.01f, 0.01f);

	Box(0, 0, 0, FVector(600, 640, 6), Wood);                                        // Boden
	Box(300, 0, 150, FVector(10, 640, 300), Wall);                                   // Wand vorne
	Box(0, -320, 150, FVector(600, 10, 300), Wall);                                  // Wand links
	Box(0, 320, 150, FVector(600, 10, 300), Wall);                                   // Wand rechts

	// Schreibtisch mit PC
	Box(255, -20, 75, FVector(75, 190, 6), Wood);
	Box(255, -105, 37, FVector(70, 8, 72), Wood);
	Box(255, 65, 37, FVector(70, 8, 72), Wood);
	Box(272, -20, 82, FVector(20, 30, 8), Black);
	Box(275, -20, 112, FVector(6, 82, 54), Black);
	Box(271, -20, 112, FVector(2, 74, 46), FLinearColor(0.05f, 0.35f, 0.8f));        // Bildschirm
	Box(240, -20, 80, FVector(20, 55, 3), Black);                                    // Tastatur
	Box(240, 30, 80, FVector(12, 8, 4), Black);                                      // Maus
	Box(180, -20, 48, FVector(50, 50, 8), FLinearColor(0.3f, 0.02f, 0.02f));         // Sessel
	Box(157, -20, 82, FVector(8, 50, 60), FLinearColor(0.3f, 0.02f, 0.02f));

	// Bett, zu kurz
	Box(110, 240, 28, FVector(240, 130, 40), Wood);
	Box(110, 240, 55, FVector(230, 120, 18), FLinearColor(0.75f, 0.75f, 0.7f));
	Box(70, 238, 68, FVector(150, 126, 10), FLinearColor(0.02f, 0.12f, 0.4f));
	Box(195, 240, 72, FVector(40, 80, 16), FLinearColor(0.8f, 0.8f, 0.8f));
	// Teddy
	Box(160, 215, 85, FVector(18, 22, 24), FLinearColor(0.35f, 0.17f, 0.05f));
	Box(160, 215, 105, FVector(16, 18, 16), FLinearColor(0.35f, 0.17f, 0.05f));

	// Poster, Fenster, Regal
	Box(293, -200, 175, FVector(3, 90, 120), FLinearColor(0.6f, 0.03f, 0.03f));
	Box(291, -200, 180, FVector(2, 55, 35), FLinearColor(0.9f, 0.7f, 0.0f));
	Box(293, 130, 175, FVector(3, 130, 100), Wood);
	Box(291, 130, 175, FVector(2, 116, 86), FLinearColor(0.35f, 0.6f, 0.9f));
	Box(290, 130, 175, FVector(2, 6, 86), Wood);
	Box(150, -300, 170, FVector(150, 30, 6), Wood);
	Box(110, -300, 190, FVector(14, 20, 34), FLinearColor(0.05f, 0.3f, 0.08f));
	Box(130, -300, 188, FVector(12, 20, 30), FLinearColor(0.4f, 0.05f, 0.3f));
	Box(185, -300, 185, FVector(40, 22, 24), FLinearColor(0.9f, 0.5f, 0.0f));       // Modellbus

	RoomCamera = World->SpawnActor<ACameraActor>(RoomAt + FVector(-190.f, 0.f, 175.f), FRotator(-12.f, 0.f, 0.f));
	if (RoomCamera)
	{
		RoomCamera->GetCameraComponent()->bConstrainAspectRatio = false;
	}

	// Zeiger über der nächsten Haltestelle
	Marker = STBShapes::Box(World, FVector(0.f, 0.f, -500.f), FVector(70, 70, 900), FLinearColor(0.05f, 0.9f, 0.3f), false);
}

// Alles im Bus auf Anfang
void ASTBGameMode::ResetBus(ASTBBus* Bus)
{
	Riders.Reset();
	Quiet();
	Money = 0;
	Boarded = 0;
	bSeppSeen = false;
	bGoatLoose = false;
	bStolen = false;
	SuitcaseState = 0;
	StrollerState = 0;
	ChoiceTime = 0.f;
	ChoiceSeat = -1;
	QuestionOpen = 0.f;
	QuestionTime = 20.f;
	TheftTime = 0.f;
	BallTime = 0.f;
	Turns = 0;
	BoltsDone = 0;
	FingerTime = 0.f;
	SmokingTime = 0.f;
	for (AActor* Part : HandParts) { Part->SetActorHiddenInGame(true); }
	for (AActor* Part : CigaretteParts) { Part->SetActorHiddenInGame(true); }

	TArray<FSTBSeat> Empty;
	Empty.SetNum(ASTBBus::SeatCount);
	Bus->SetPassengers(Empty);
	Bus->SetGoat(false, 0.f, 0.f, 0.f);
	Bus->SetSuitcase(false, 0.f, 0.f);
	Bus->SetStroller(false, 0.f, 0.f);
	Bus->SetBall(false, FVector::ZeroVector);
	Bus->SetBroken(false);
	if (Bus->IsDoorOpen())
	{
		Bus->ToggleDoor();
	}
	Bus->TowTo(FVector(0.f, 200.f, 155.f), 0.f);
	PrevSpeed = 0.f;

	for (int32 i = 0; i < Stops.Num(); ++i)
	{
		for (const TWeakObjectPtr<AActor>& Person : Stops[i].Waiting)
		{
			if (Person.IsValid())
			{
				Person->Destroy();
			}
		}
		Stops[i].Waiting.Reset();
		AddWaiting(i, Ruf >= 70 ? 3 : 2);
	}
}

void ASTBGameMode::SetNightTime(bool bNewNight, ASTBBus* Bus)
{
	bNight = bNewNight;
	for (int32 i = 0; i < Lights.Num(); ++i)
	{
		if (ADirectionalLight* Light = Lights[i].Get())
		{
			Light->GetLightComponent()->SetIntensity(i == 0 ? (bNight ? 0.6f : 10.f) : (bNight ? 0.25f : 2.f));
			Light->GetLightComponent()->SetLightColor(bNight ? FLinearColor(0.35f, 0.45f, 1.0f) : FLinearColor::White);
		}
	}
	Bus->SetNight(bNight);
}

void ASTBGameMode::EnterRoom(APlayerController* PC, ASTBBus* Bus)
{
	Phase = 0;
	bNewGameArmed = false;
	ResetBus(Bus);
	Bus->bParked = true;
	SetNightTime(false, Bus);
	if (Audio)
	{
		Audio->Stop(ASTBAudio::Engine);
		Audio->Stop(ASTBAudio::Radio);
		Audio->Stop(ASTBAudio::Murmur);
		Audio->Stop(ASTBAudio::Chat1);
		Audio->Stop(ASTBAudio::Chat2);
		Audio->Stop(ASTBAudio::Goat);
		Audio->Say(Monika, Figures[Monika].Talk[3]); // "Hast du was gegessen?"
	}
	Station = 0;
	if (Marker)
	{
		Marker->SetActorLocation(FVector(0.f, 0.f, -500.f));
	}
	GEngine->ClearOnScreenDebugMessages();
	if (RoomCamera)
	{
		PC->SetViewTarget(RoomCamera);
	}
}

void ASTBGameMode::StartShift(int32 NewRoute, APlayerController* PC, ASTBBus* Bus)
{
	Route = NewRoute;
	Progress = 0;
	DayRides = 0;
	ShiftSeconds = 0.f;
	EndArmed = 0.f;
	bNightOverride = false;
	Phase = 1;
	Excused = 0.f;
	OnTime = 0;
	// Fahrplan aus den Wegen entlang der Straßen berechnen
	Timetable.Reset();
	FVector From = Bus->GetActorLocation();
	float Time = 0.f;
	for (int32 i = 0; i < Routes[Route].Count; ++i)
	{
		const FVector To = Stops[Routes[Route].Stops[i]].Location;
		Time += static_cast<float>(FMath::Abs(To.X - From.X) + FMath::Abs(To.Y - From.Y)) / PlanSpeed + PlanStop;
		Timetable.Add(Time);
		From = To;
	}
	// Am ersten Tag kommt die Panne früh, sonst zufällig oder gar nicht.
	NextBreakdown = Bus->GetDrivenDistance() + (Day == 1 ? 20000.f : FMath::FRandRange(30000.f, 160000.f));
	Bus->bParked = false;
	PC->SetViewTarget(Bus);
	GEngine->ClearOnScreenDebugMessages();
	SetNightTime(Routes[Route].StartHour >= 20, Bus);
	Tell(FString::Printf(TEXT("%s: Fahr die Halte der Reihe nach und halte den Fahrplan ein. Der grüne Turm zeigt den nächsten."), Routes[Route].Name), FColor::Green);
}

FString ASTBGameMode::ClockText(float Seconds) const
{
	const int32 Minutes = Routes[Route].StartHour * 60 + static_cast<int32>(Seconds * MinutesPerSecond);
	return FString::Printf(TEXT("%02d:%02d"), (Minutes / 60) % 24, Minutes % 60);
}

void ASTBGameMode::CountStop(int32 StopIndex, ASTBBus* Bus)
{
	if (Phase != 1 || Progress >= Routes[Route].Count || Routes[Route].Stops[Progress] != StopIndex || !Timetable.IsValidIndex(Progress))
	{
		return;
	}
	const float Late = ShiftSeconds - Excused - Timetable[Progress];
	++Progress;
	if (Late <= 0.f)
	{
		// Pünktlich: jeder im Bus gibt 2 Euro
		++OnTime;
		Money += Riders.Num() * 2;
		AddRuf(1);
		Tell(FString::Printf(TEXT("Pünktlich! Trinkgeld: %d Euro"), Riders.Num() * 2), FColor::Green);
	}
	else if (Late <= 8.f)
	{
		Tell(TEXT("Knapp. Gerade noch ohne Ärger."), FColor::Yellow);
	}
	else
	{
		AddRuf(-2);
		Tell(FString::Printf(TEXT("%d Minuten zu spät!"), FMath::RoundToInt(Late * MinutesPerSecond)), FColor::Red);
		if (Riders.Num() > 0)
		{
			const int32 Grumpy = FMath::RandRange(0, Riders.Num() - 1);
			Speak(Grumpy, Figures[Riders[Grumpy].Figure].Angry[FMath::RandRange(0, 2)], Bus);
		}
		for (int32 i = 0; i < Riders.Num(); ++i)
		{
			Annoy(i, 1, Bus);
		}
	}
}

void ASTBGameMode::UpdateShift(float DeltaSeconds, APlayerController* PC, ASTBBus* Bus)
{
	const FShiftRoute& Today = Routes[Route];
	ShiftSeconds += DeltaSeconds;
	const int32 Minutes = Today.StartHour * 60 + static_cast<int32>(ShiftSeconds * MinutesPerSecond);
	const int32 Hour = (Minutes / 60) % 24;
	if (Bus->IsBroken())
	{
		Excused += DeltaSeconds;
	}

	// Z schaltet Tag und Nacht zum Ausprobieren um.
	if (PC->WasInputKeyJustPressed(EKeys::Z))
	{
		bNightOverride = !bNightOverride;
	}
	const bool bWantNight = (Hour >= 20 || Hour < 6) != bNightOverride;
	if (bWantNight != bNight)
	{
		SetNightTime(bWantNight, Bus);
	}

	FString Next = TEXT("Alle Halte geschafft. Bleib stehen und drück ENTER für Feierabend.");
	FColor Color = FColor::Green;
	if (Progress < Today.Count)
	{
		const FSTBStop& Stop = Stops[Today.Stops[Progress]];
		if (Marker)
		{
			Marker->SetActorLocation(Stop.Location + (Today.Stops[Progress] % 2 == 0 ? FVector(0.f, 750.f, 900.f) : FVector(750.f, 0.f, 900.f)));
		}
		const FVector Local = Bus->GetActorTransform().InverseTransformPosition(Stop.Location);
		const TCHAR* Way = Local.X < -600.f ? TEXT("hinter dir") : Local.Y > FMath::Abs(Local.X) * 0.4f ? TEXT("rechts") : Local.Y < -FMath::Abs(Local.X) * 0.4f ? TEXT("links") : TEXT("geradeaus");
		const float Left = Timetable.IsValidIndex(Progress) ? Timetable[Progress] + Excused - ShiftSeconds : 0.f;
		const FString Due = ClockText(Timetable.IsValidIndex(Progress) ? Timetable[Progress] + Excused : 0.f);
		const int32 Gap = FMath::RoundToInt(FMath::Abs(Left) * MinutesPerSecond);
		Color = Left < 0.f ? FColor::Red : Left < 8.f ? FColor::Yellow : FColor::Green;
		Next = FString::Printf(TEXT("Nächster Halt: %s, %d m %s.  Plan %s, %s %d min  (%d von %d geschafft)"), *Stop.Name, FMath::RoundToInt(static_cast<float>(FVector::Dist2D(Bus->GetActorLocation(), Stop.Location)) / 100.f), Way, *Due, Left < 0.f ? TEXT("zu spät seit") : TEXT("noch"), Gap, Progress, Today.Count);
	}
	else if (Marker)
	{
		Marker->SetActorLocation(FVector(0.f, 0.f, -500.f));
	}
	GEngine->AddOnScreenDebugMessage(8, 0.f, Color, FString::Printf(TEXT("Tag %d, %02d:%02d Uhr.  %s"), Day, Hour, Minutes % 60, *Next));

	// ENTER: Feierabend. Vor dem letzten Halt nur nach zweimal Drücken.
	EndArmed = FMath::Max(0.f, EndArmed - DeltaSeconds);
	if (PC->GetPawn() == Bus && PC->WasInputKeyJustPressed(EKeys::Enter))
	{
		if (Progress >= Today.Count || EndArmed > 0.f)
		{
			EndDay(PC, Bus);
		}
		else
		{
			EndArmed = 4.f;
			Tell(TEXT("Schon Feierabend? Dann gibt es weniger Geld. Drück nochmal ENTER."), FColor::Yellow);
		}
	}
}

void ASTBGameMode::EndDay(APlayerController* PC, ASTBBus* Bus)
{
	const FShiftRoute& Today = Routes[Route];
	const int32 Contract = Today.Pay * FMath::Min(Progress, Today.Count) / Today.Count;
	const int32 Tickets = DayRides * 30; // jeder Fahrgast steht für viele über den ganzen Tag
	const int32 Cash = Money;            // Kassa samt Trinkgeld, abzüglich Ersatzteile
	const int32 Punctual = 200 * OnTime / Today.Count;
	const int32 Income = Contract + Tickets + Cash + Punctual;
	const int32 Diesel = 150;
	const int32 Fixed = 250;
	const int32 Taxes = FMath::Max(0, Income) / 10;
	const int32 Profit = Income - Diesel - Fixed - Taxes;
	Account += Profit;

	Report = FString::Printf(TEXT("FEIERABEND, Tag %d (%s)\n\nGemeindeauftrag (%d von %d Halten):  %d Euro\nFahrkarten den Tag über:  %d Euro\nPünktlichkeit (%d von %d):  %d Euro\nKassa und Trinkgeld:  %d Euro\nDiesel:  -%d Euro\nAushilfe und Fixkosten:  -%d Euro\nAbgaben (vereinfacht):  -%d Euro\n\nHeute verdient:  %d Euro"),
		Day, Today.Name, FMath::Min(Progress, Today.Count), Today.Count, Contract, Tickets, OnTime, Today.Count, Punctual, Cash, Diesel, Fixed, Taxes, Profit);

	// Samstag: Kostgeld und Bankrate
	if (Day % 6 == 0)
	{
		const int32 Week = Day / 6;
		const int32 Allowance = FMath::Min(50, FMath::Max(0, Account));
		Account -= Allowance;
		int32 Due = FMath::Min(Debt, Arrears + WeekRate(Week));
		if (Week == 24)
		{
			// Zahltag: Die Stadt hilft, wenn der Ruf passt.
			const int32 Help = FMath::Min(Debt, FMath::Min(10000, Ruf * 100));
			Debt -= Help;
			Due = Debt;
			Report += FString::Printf(TEXT("\n\nZAHLTAG. Die Stadt legt für dich zusammen: %d Euro."), Help);
		}
		const int32 Paid = FMath::Min(Due, FMath::Max(0, Account));
		Account -= Paid;
		Debt -= Paid;
		Arrears = Due - Paid;
		Report += FString::Printf(TEXT("\n\nSAMSTAG, Woche %d\nKostgeld an die Eltern:  -%d Euro\nAn die Bank:  -%d Euro von %d Euro"), Week, Allowance, Paid, Due);
		if (Arrears > 0)
		{
			Ruf = FMath::Max(0, Ruf - 5);
			Report += FString::Printf(TEXT("\nFrau Pichler: Da fehlen %d Euro. Nächste Woche, ja? (Ruf -5)"), Arrears);
		}
		if (Debt <= 0)
		{
			Report += TEXT("\n\nDIE SCHULDEN SIND WEG. Der Betrieb gehört dir!");
		}
	}
	Report += FString::Printf(TEXT("\n\nKonto:  %d Euro      Restschuld:  %d Euro      Ruf:  %d\n\nDrück ENTER: schlafen gehen (wird gespeichert)."), Account, Debt, Ruf);

	++Day;
	SaveGame();
	EnterRoom(PC, Bus);
	Phase = 2;
}

void ASTBGameMode::UpdateRoom(float DeltaSeconds, APlayerController* PC, ASTBBus* Bus)
{
	// Falls die Ansicht noch nicht sitzt (ganz am Anfang)
	if (RoomCamera && PC->GetViewTarget() != RoomCamera)
	{
		PC->SetViewTarget(RoomCamera);
	}
	if (Phase == 2)
	{
		GEngine->AddOnScreenDebugMessage(30, 0.f, FColor::White, Report, true, FVector2D(1.4f, 1.4f));
		if (PC->WasInputKeyJustPressed(EKeys::Enter))
		{
			Phase = 0;
		}
		return;
	}

	const int32 ToSaturday = (6 - (Day - 1) % 6) - 1;
	const int32 Week = (Day - 1) / 6 + 1;
	const FString Text = FString::Printf(TEXT("DEIN KINDERZIMMER, Tag %d (Woche %d)\nKonto:  %d Euro      Opas Schulden:  %d Euro      Ruf:  %d\nBankrate am Samstag:  %d Euro  (noch %d Tage davor)\n\n%s\n\nRoute am PC wählen:\n  1  %s: %s, %d Euro\n  2  %s: %s, %d Euro\n  3  %s: %s, %d Euro\n\n(Zweimal ENTF: neues Spiel)"),
		Day, Week, Account, Debt, Ruf, FMath::Min(Debt, Arrears + WeekRate(Week)), ToSaturday, Story(Day),
		Routes[0].Name, Routes[0].Info, Routes[0].Pay,
		Routes[1].Name, Routes[1].Info, Routes[1].Pay,
		Routes[2].Name, Routes[2].Info, Routes[2].Pay);
	GEngine->AddOnScreenDebugMessage(30, 0.f, FColor::White, Text, true, FVector2D(1.4f, 1.4f));

	if (PC->WasInputKeyJustPressed(EKeys::Delete))
	{
		if (bNewGameArmed)
		{
			NewGame();
			bNewGameArmed = false;
			Tell(TEXT("Neues Spiel."), FColor::Yellow);
		}
		else
		{
			bNewGameArmed = true;
			Tell(TEXT("Wirklich alles löschen? Drück nochmal ENTF."), FColor::Red);
		}
		return;
	}
	const int32 Choice = PC->WasInputKeyJustPressed(EKeys::One) ? 0 : PC->WasInputKeyJustPressed(EKeys::Two) ? 1 : PC->WasInputKeyJustPressed(EKeys::Three) ? 2 : -1;
	if (Choice >= 0)
	{
		StartShift(Choice, PC, Bus);
	}
}
