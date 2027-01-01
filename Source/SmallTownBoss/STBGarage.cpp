// Die Werkstatt: Autos auf zwei Hebebühnen, Fehler suchen, Teil holen, reparieren, kassieren.
// Zwischendurch läutet das Telefon und du fährst selber mit dem Abschleppwagen los.
#include "STBGameMode.h"
#include "STBAudio.h"
#include "STBLines.h"
#include "STBShapes.h"
#include "STBHud.h"
#include "STBWalker.h"
#include "Components/PointLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/Engine.h"
#include "Engine/PointLight.h"
#include "Engine/TextRenderActor.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Misc/ConfigCacheIni.h"

using namespace STBLines;

namespace
{
	const FVector GarageAt(-7000.f, 5000.f, 0.f);
	const float LiftY[2] = { -270.f, 270.f };
	const FVector2D ShelfAt(440.f, 0.f);
	const FVector2D MasterAt(400.f, -200.f);   // der Toni
	const FVector2D KeyAt(-560.f, 280.f);      // Schlüssel vom Abschleppwagen
	const FVector2D GateAt(-590.f, 0.f);
	const FVector Yard(23200.f, 210.f, 230.f); // vor der Werkstatt an der Hauptstraße
	const int32 CarOwners[] = { Resi, Gruber, Karl, Nicole, Leni, Kranz, Moser, Benedikt, Pichler, Hubert, Ziegler, Mario, Jessi, Amara, Walter, Gerti, Mehmet, Sabine, Ferdl, Lisa, Dominik, Alex, Hanni, Monika };

	struct FFault
	{
		const TCHAR* Part;
		const TCHAR* Sorry[2];  // was die Kundschaft sagt
		const TCHAR* Found;
		int32 Spot;             // 0 vorne, 1 an der Seite, 2 hinten
		int32 Grips;            // Handgriffe, 0 = Füllbalken
		const TCHAR* Work;
		int32 Cost;             // Ersatzteil in Euro
		int32 Price;            // Rechnung in Euro
	};
	const FFault Faults[5] =
	{
		{ TEXT("Reifen"), { TEXT("Er zieht so komisch nach rechts."), TEXT("Beim Fahren rumpelt es.") }, TEXT("Der Reifen ist platt."), 1, 4, TEXT("Radmutter anziehen"), 35, 87 },
		{ TEXT("Bremsbeläge"), { TEXT("Beim Bremsen quietscht es wie eine Sau."), TEXT("Beim Fahren rumpelt es.") }, TEXT("Die Bremsbeläge sind blank."), 1, 5, TEXT("Schraube festziehen"), 40, 136 },
		{ TEXT("Batterie"), { TEXT("Er springt nicht an."), TEXT("Das Licht wird immer schwächer.") }, TEXT("Die Batterie ist tot."), 0, 3, TEXT("Pol anklemmen"), 45, 109 },
		{ TEXT("Motoröl"), { TEXT("Da leuchtet so ein rotes Kännchen."), TEXT("Er springt nicht an.") }, TEXT("Kein Tropfen Öl drin."), 0, 0, TEXT("Öl einfüllen"), 12, 48 },
		{ TEXT("Auspuff"), { TEXT("Er röhrt wie ein Hirsch."), TEXT("Die Nachbarn beschweren sich.") }, TEXT("Der Auspuff hat ein Loch."), 2, 0, TEXT("schweißen"), 40, 128 },
	};

	struct FTowSpot
	{
		const TCHAR* Name;
		float X;
		float Y;
		float Yaw;
	};
	const FTowSpot TowSpots[] =
	{
		{ TEXT("beim Hauptplatz"), 8850.f, -210.f, 180.f },
		{ TEXT("auf der Oststraße beim Sägewerk"), 31790.f, 16000.f, 90.f },
		{ TEXT("vor der Volksschule"), 16000.f, 31790.f, 180.f },
		{ TEXT("draußen am Westring"), 210.f, 16000.f, -90.f },
	};

	FVector GarageSpot(float X, float Y, float Z)
	{
		return GarageAt + FVector(X, Y, Z);
	}

	void GarageText(UWorld* World, const FVector& At, const TCHAR* Text, float Size)
	{
		ATextRenderActor* Label = World->SpawnActor<ATextRenderActor>(At, FRotator(0.f, 180.f, 0.f));
		if (Label)
		{
			UTextRenderComponent* Render = Label->GetTextRender();
			Render->SetText(FText::FromString(Text));
			Render->SetWorldSize(Size);
			Render->SetHorizontalAlignment(EHTA_Center);
			Render->SetTextRenderColor(FColor::White);
		}
	}

	void AddBlock(UWorld* World, FSTBModel& Model, const FVector& Offset, const FVector& Size, const FLinearColor& Color)
	{
		Model.Parts.Add(STBShapes::Box(World, FVector(0.f, 0.f, -2000.f), Size, Color, false));
		Model.Offsets.Add(Offset);
	}

	// Modell an eine Stelle setzen; Nase zeigt in Richtung Yaw
	void PutModel(const FSTBModel& Model, const FVector& Base, float Yaw)
	{
		const FRotator Turn(0.f, Yaw, 0.f);
		for (int32 i = 0; i < Model.Parts.Num(); ++i)
		{
			if (Model.Parts[i].IsValid())
			{
				Model.Parts[i]->SetActorLocationAndRotation(Base + Turn.RotateVector(Model.Offsets[i]), Turn);
			}
		}
	}

	void DropModel(FSTBModel& Model)
	{
		for (const TWeakObjectPtr<AActor>& Part : Model.Parts)
		{
			if (Part.IsValid())
			{
				Part->Destroy();
			}
		}
		Model.Parts.Reset();
		Model.Offsets.Reset();
	}

	void MakeCar(UWorld* World, FSTBModel& Car, const FLinearColor& Color)
	{
		const FLinearColor Black(0.01f, 0.01f, 0.01f);
		const FLinearColor Glass(0.3f, 0.5f, 0.7f);
		AddBlock(World, Car, FVector(0, 0, 55), FVector(300, 140, 45), Color);
		AddBlock(World, Car, FVector(20, 0, 105), FVector(150, 130, 55), Color);
		AddBlock(World, Car, FVector(20, 0, 108), FVector(154, 100, 36), Glass);
		AddBlock(World, Car, FVector(20, 0, 108), FVector(110, 134, 36), Glass);
		for (const float X : { -95.f, 95.f })
		{
			for (const float Y : { -70.f, 70.f })
			{
				AddBlock(World, Car, FVector(X, Y, 32), FVector(58, 22, 58), Black);
			}
		}
		for (const float Y : { -45.f, 45.f })
		{
			AddBlock(World, Car, FVector(151, Y, 60), FVector(4, 26, 14), FLinearColor(0.9f, 0.85f, 0.5f));
			AddBlock(World, Car, FVector(-151, Y, 60), FVector(4, 26, 14), FLinearColor(0.5f, 0.02f, 0.02f));
		}
		AddBlock(World, Car, FVector(-135, 35, 30), FVector(50, 16, 14), FLinearColor(0.25f, 0.25f, 0.27f));
	}

	void MakeBus(UWorld* World, FSTBModel& Coach, const FLinearColor& Color)
	{
		const FLinearColor Black(0.01f, 0.01f, 0.01f);
		const FLinearColor Glass(0.3f, 0.5f, 0.7f);
		const FLinearColor White(0.75f, 0.75f, 0.72f);
		AddBlock(World, Coach, FVector(0, 0, 80), FVector(500, 150, 90), Color);
		AddBlock(World, Coach, FVector(0, 0, 160), FVector(496, 146, 70), Glass);
		for (int32 i = 0; i < 6; ++i)
		{
			AddBlock(World, Coach, FVector(-246 + i * 98.4f, 0, 160), FVector(12, 152, 72), Color); // Fensterstreben
		}
		AddBlock(World, Coach, FVector(0, 0, 208), FVector(504, 154, 26), White);
		for (const float X : { -160.f, 165.f })
		{
			for (const float Y : { -74.f, 74.f })
			{
				AddBlock(World, Coach, FVector(X, Y, 38), FVector(72, 24, 72), Black);
			}
		}
		for (const float Y : { -50.f, 50.f })
		{
			AddBlock(World, Coach, FVector(251, Y, 65), FVector(4, 28, 16), FLinearColor(0.9f, 0.85f, 0.5f));
			AddBlock(World, Coach, FVector(-251, Y, 65), FVector(4, 28, 16), FLinearColor(0.5f, 0.02f, 0.02f));
		}
		AddBlock(World, Coach, FVector(-230, 40, 30), FVector(60, 20, 18), FLinearColor(0.25f, 0.25f, 0.27f));
	}
}

// ------------------------------------------------------------------ Aufbau

void ASTBGameMode::BuildGarage()
{
	bGarageBuilt = true;
	UWorld* World = GetWorld();
	auto Box = [World](float X, float Y, float Z, const FVector& Size, const FLinearColor& Color)
	{
		STBShapes::Box(World, GarageAt + FVector(X, Y, Z), Size, Color, false);
	};
	const FLinearColor Floor(0.14f, 0.14f, 0.15f);
	const FLinearColor Wall(0.4f, 0.42f, 0.45f);
	const FLinearColor Steel(0.3f, 0.32f, 0.35f);
	const FLinearColor Yellow(0.8f, 0.55f, 0.02f);
	const FLinearColor Red(0.4f, 0.03f, 0.02f);

	STBShapes::ApplyMaterial(STBShapes::Box(World, GarageAt + FVector(-50, 0, 0), FVector(1120, 1120, 6), Floor, false), TEXT("/Game/Umgebung/M_STBAsphalt.M_STBAsphalt"));
	Box(-50, 0, 342, FVector(1130, 1130, 8), FLinearColor(0.72f, 0.74f, 0.76f));
	for (const FVector& Lp : { FVector(-180.f, -240.f, 305.f), FVector(-180.f, 240.f, 305.f), FVector(220.f, 0.f, 305.f) })
	{
		if (APointLight* L = World->SpawnActor<APointLight>(GarageAt + Lp, FRotator::ZeroRotator))
		{
			L->PointLightComponent->SetMobility(EComponentMobility::Movable);
			L->PointLightComponent->SetIntensity(7500.f);
			L->PointLightComponent->SetAttenuationRadius(1400.f);
			L->PointLightComponent->SetLightColor(FLinearColor(0.96f, 0.98f, 1.0f));
			L->PointLightComponent->SetCastShadows(false);
		}
		Box(Lp.X, Lp.Y, 334.f, FVector(90, 28, 10), FLinearColor(0.98f, 0.98f, 1.0f));
	}
	for (const TPair<FVector, FVector>& GW : {
		TPair<FVector, FVector>(FVector( 505,    0, 170), FVector(10, 1120, 340)),
		TPair<FVector, FVector>(FVector( -50, -555, 170), FVector(1120, 10, 340)),
		TPair<FVector, FVector>(FVector( -50,  555, 170), FVector(1120, 10, 340)),
		TPair<FVector, FVector>(FVector(-605,    0, 170), FVector(10, 1120, 340)) })
	{
		STBShapes::ApplyMaterial(STBShapes::Box(World, GarageAt + GW.Key, GW.Value, Wall, false), TEXT("/Game/Umgebung/M_STBWand.M_STBWand"));
	}
	Box(-597, 0, 120, FVector(6, 160, 240), Steel);                 // Tor
	// Hebebühnen
	for (int32 i = 0; i < 2; ++i)
	{
		for (const float X : { -55.f, 55.f })
		{
			Box(X, LiftY[i] + (LiftY[i] > 0.f ? 105.f : -105.f), 110, FVector(24, 24, 220), Red);
		}
		Box(0, LiftY[i], 4, FVector(340, 190, 3), Yellow);
		GarageText(World, GarageSpot(190.f, LiftY[i], 240.f), i == 0 ? TEXT("BÜHNE 1") : TEXT("BÜHNE 2"), 34.f);
	}
	// Ersatzteillager
	for (const float Z : { 60.f, 140.f, 220.f })
	{
		Box(485, 0, Z, FVector(35, 420, 6), Steel);
	}
	for (int32 i = 0; i < 4; ++i)
	{
		Box(480, -165 + i * 45.f, 90, FVector(30, 32, 55), FLinearColor(0.01f, 0.01f, 0.01f)); // Reifen
		Box(480, 40 + i * 45.f, 165, FVector(28, 36, 40), i % 2 == 0 ? Yellow : Red);
	}
	GarageText(World, GarageSpot(462.f, 0.f, 262.f), TEXT("LAGER"), 36.f);
	// Werkbank, Werkzeug, Schlüsselbrett
	Box(440, 340, 50, FVector(80, 260, 100), FLinearColor(0.22f, 0.1f, 0.03f));
	for (int32 i = 0; i < 6; ++i)
	{
		Box(496, 240 + i * 40.f, 170, FVector(6, 10, 60), Steel);
	}
	Box(-595, 280, 140, FVector(8, 70, 50), FLinearColor(0.22f, 0.1f, 0.03f));
	Box(-590, 280, 135, FVector(6, 14, 22), Yellow);
	GarageText(World, GarageSpot(-585.f, 280.f, 190.f), TEXT("ABSCHLEPPWAGEN"), 20.f);

	SpawnPuppet(GarageSpot(MasterAt.X, MasterAt.Y, -3.f), 180.f, Toni, false);
	GarageText(World, GarageSpot(MasterAt.X, MasterAt.Y, 225.f), Figures[Toni].Name, 24.f);
}

// ------------------------------------------------------------------ Kommen und Gehen

// Wo man in der Halle gehen kann, je nachdem was auf den Bühnen steht
void ASTBGameMode::GarageWalls(ASTBWalker* Walker)
{
	const float Ox = static_cast<float>(GarageAt.X);
	const float Oy = static_cast<float>(GarageAt.Y);
	auto Rect = [Ox, Oy](float X0, float Y0, float X1, float Y1) { return FSTBRect{ Ox + X0, Oy + Y0, Ox + X1, Oy + Y1 }; };
	const TArray<FSTBRect> Floor = { Rect(-590, -540, 490, 540) };
	TArray<FSTBRect> Furniture = {
		Rect(455, -215, 500, 215),                     // Lager
		Rect(395, 205, 500, 480),                      // Werkbank
	};
	const FVector At = Walker->GetActorLocation();
	for (int32 i = 0; i < 2; ++i)
	{
		const float Half = Lifts[i].bBus ? 255.f : 155.f;
		const float Wide = Lifts[i].bBus ? 82.f : 78.f;
		const FSTBRect Area = Rect(-Half, LiftY[i] - Wide, Half, LiftY[i] + Wide);
		Furniture.Add(Area);
		if (Area.Has(At))
		{
			// stand gerade dort, wo jetzt das Fahrzeug steht: in den Mittelgang stellen
			Walker->SetActorLocation(FVector(At.X, Oy + LiftY[i] + (i == 0 ? Wide + 20.f : -Wide - 20.f), At.Z));
		}
	}
	Walker->SetHome(Floor, Furniture);
}

void ASTBGameMode::WalkInGarage(ASTBWalker* Walker, const FVector& At, float Yaw)
{
	Walker->WalkSpeed = bFit || SkillLevel[3] >= 2 ? 500.f : 420.f;
	Walker->SetActorLocationAndRotation(At, FRotator(0.f, Yaw, 0.f));
	GarageWalls(Walker);
}

void ASTBGameMode::EnterGarage(APlayerController* PC, ASTBWalker* Walker)
{
	if (!bGarageBuilt)
	{
		BuildGarage();
	}
	ClearGarage();
	bGarage = true;
	bOutside = false;
	ChatWith = -1;
	WalkInGarage(Walker, GarageSpot(-500.f, 0.f, 90.f), 0.f);
	GEngine->ClearOnScreenDebugMessages();
	Tell(((OwnedBranches & 4) != 0) ? TEXT("Deine Werkstatt. Der Toni steht dir noch zur Seite.") : TEXT("Toni: Kannst mir heute zur Hand gehen?"), FColor::Cyan);
}

void ASTBGameMode::LeaveGarage(APlayerController* PC, ASTBWalker* Walker)
{
	ClearGarage();
	SetCursor(PC, false);
	GoOutside(Walker);
	Walker->SetActorLocationAndRotation(FVector(23200.f, 880.f, 90.f), FRotator(0.f, -90.f, 0.f));
}

void ASTBGameMode::ClearGarage()
{
	for (int32 i = 0; i < 2; ++i)
	{
		EmptyLift(i);
	}
	DropModel(Truck);
	DropModel(Towed);
	bGarage = false;
	bGarageOpen = false;
	Till.bOpen = false;
	PayLift = -1;
	Hand = -1;
	Tow = 0;
	TowLift = -1;
	LeaveArmed = 0.f;
}

void ASTBGameMode::EmptyLift(int32 Index)
{
	FSTBLift& Lift = Lifts[Index];
	if (Lift.Figure >= 0)
	{
		RemovePuppet(Lift.Figure, GarageSpot(-230.f, LiftY[Index], 130.f));
	}
	DropModel(Lift.Car);
	Lift = FSTBLift();
	if (bGarage && HomeWalker.IsValid() && !HomeWalker->bTruck)
	{
		GarageWalls(HomeWalker.Get());
	}
	if (PayLift == Index)
	{
		PayLift = -1;
		Till.bOpen = false;
	}
}

void ASTBGameMode::CarArrives(int32 Index, int32 Figure, bool bBus)
{
	FSTBLift& Lift = Lifts[Index];
	Lift = FSTBLift();
	Lift.State = 1;
	Lift.Figure = Figure;
	Lift.Fault = FMath::RandRange(0, 4);
	Lift.Left = bBus ? 180.f : 150.f;
	Lift.bBus = bBus;
	if (bBus)
	{
		MakeBus(GetWorld(), Lift.Car, Figures[Figure].Coat);
	}
	else
	{
		MakeCar(GetWorld(), Lift.Car, Figures[Figure].Coat);
	}
	PutModel(Lift.Car, GarageSpot(0.f, LiftY[Index], 12.f), 180.f);
	SpawnPuppet(GarageSpot(-210.f, LiftY[Index] + (Index == 0 ? -100.f : 100.f), -3.f), 0.f, Figure, false);
	if (HomeWalker.IsValid())
	{
		GarageWalls(HomeWalker.Get());
	}
	if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("piep"), 0.25f); }
	const TCHAR* Complaint = Faults[Lift.Fault].Sorry[FMath::RandRange(0, 1)];
	Tell(FString::Printf(TEXT("Bühne %d, %s mit einem %s: \"%s\""), Index + 1, Figures[Figure].Name, bBus ? TEXT("BUS") : TEXT("Auto"), Complaint), FColor::Yellow);
	GuestSays(Figure, Greet[Figure].Lines[FMath::RandRange(0, Greet[Figure].Num - 1)]);
}

// Opas Bus zum Service: keine Rechnung, nur die Teile, dafür keine Panne
void ASTBGameMode::OwnBusArrives(int32 Index)
{
	FSTBLift& Lift = Lifts[Index];
	Lift = FSTBLift();
	Lift.State = 1;
	Lift.Fault = FMath::RandRange(0, 4);
	Lift.bBus = true;
	Lift.bOwn = true;
	MakeBus(GetWorld(), Lift.Car, FLinearColor(0.55f, 0.03f, 0.02f));
	PutModel(Lift.Car, GarageSpot(0.f, LiftY[Index], 12.f), 180.f);
	if (HomeWalker.IsValid())
	{
		GarageWalls(HomeWalker.Get());
	}
	Tell(FString::Printf(TEXT("Dein Bus steht auf Bühne %d. Du hörst: \"%s\""), Index + 1, Faults[Lift.Fault].Sorry[0]), FColor::Yellow);
}

void ASTBGameMode::StartGarageShift()
{
	bGarageOpen = true;
	JobsTotal = 5 + Ruf / 25 + (DayEvent == 4 ? 2 : 0);
	JobsCome = 0;
	JobsDone = 0;
	JobsLost = 0;
	Tows = 0;
	Calls = 0;
	PartCost = 0;
	Money = 0;
	TillCents = 0;
	NextJob = 2.f;
	GEngine->ClearOnScreenDebugMessages();
	Tell(FString::Printf(TEXT("Aufgesperrt! Heute sind etwa %d Autos zu erwarten."), JobsTotal), FColor::Green);
}

// ------------------------------------------------------------------ Am Steuer

bool ASTBGameMode::IsGarageTruck() const
{
	const ASTBWalker* W = HomeWalker.Get();
	return W && W->bTruck;
}

void ASTBGameMode::GetGarageHudInfo(FString& OutSummary, FString& OutLifts, float& OutWorkPct, FString& OutWorkName, int32& OutTowSeconds) const
{
	OutSummary = FString::Printf(TEXT("Werkstatt  |  Autos: %d/%d (fertig %d, verloren %d)  |  Kassa: %d €  |  In der Hand: %s"),
		JobsCome, JobsTotal, JobsDone, JobsLost, Money, Hand >= 0 ? Faults[Hand].Part : TEXT("nichts"));

	OutLifts.Reset();
	OutWorkPct = -1.f;
	OutWorkName.Reset();
	for (int32 i = 0; i < 2; ++i)
	{
		const FSTBLift& Lift = Lifts[i];
		const FString What = Lift.State == 0 ? FString(TEXT("frei"))
			: Lift.State == -1 ? FString(TEXT("freigehalten (Abschleppwagen)"))
			: Lift.State == 2 ? FString(TEXT("fertig, will zahlen"))
			: Lift.bOwn ? FString(TEXT("dein eigener Bus"))
			: FString::Printf(TEXT("%s (%d s)"), Lift.bFound ? Faults[Lift.Fault].Found : TEXT("Fehler suchen"), FMath::Max(0, FMath::CeilToInt(Lift.Left)));
		OutLifts += FString::Printf(TEXT("Bühne %d: %s"), i + 1, *What);
		if (i == 0) { OutLifts += TEXT("   |   "); }

		if (Lift.State == 1 && Hand >= 0 && Hand == Lift.Fault && Faults[Lift.Fault].Grips == 0 && Lift.Level > 0.f)
		{
			OutWorkPct = FMath::Clamp(Lift.Level / 100.f, 0.f, 1.f);
			OutWorkName = Faults[Lift.Fault].Work;
		}
	}
	OutTowSeconds = (Tow == 1) ? FMath::Max(0, FMath::CeilToInt((Craft(2, 3) ? 150.f : 90.f) - TowTime)) : 0;
}

void ASTBGameMode::UpdateDriving(float DeltaSeconds, APlayerController* PC, ASTBWalker* Walker)
{
	const FVector Here = Walker->GetActorLocation();
	const float Yaw = static_cast<float>(Walker->GetActorRotation().Yaw);
	const FVector Ground(Here.X, Here.Y, 0.f);
	PutModel(Truck, Ground, Yaw);
	const FTowSpot& Spot = TowSpots[TowPlace];
	const FVector Broken(Spot.X, Spot.Y, 0.f);
	if (Tow == 3)
	{
		// das Auto steht hinten auf der Ladefläche
		PutModel(Towed, Ground + FRotator(0.f, Yaw, 0.f).RotateVector(FVector(-330.f, 0.f, 105.f)), Yaw);
	}
	const FVector Goal = Tow == 2 ? Broken : FVector(Yard.X, Yard.Y, 0.f);
	bHasGoal = true;
	ActiveGoal = Goal;
	ActiveGoalName = Tow == 2 ? Spot.Name : TEXT("Werkstatt");
	const float Distance = static_cast<float>(FVector::Dist2D(Ground, Goal));
	if (Marker)
	{
		Marker->SetActorLocation(FVector(Goal.X, Goal.Y, 3.f));
	}
	const FVector To = Walker->GetActorTransform().InverseTransformPosition(FVector(Goal.X, Goal.Y, Here.Z));
	const TCHAR* Way = To.X < -600.f ? TEXT("hinter dir") : To.Y > FMath::Abs(To.X) * 0.4f ? TEXT("rechts") : To.Y < -FMath::Abs(To.X) * 0.4f ? TEXT("links") : TEXT("geradeaus");
	TowTime += DeltaSeconds;
	GEngine->AddOnScreenDebugMessage(1, 0.f, FColor::Yellow, FString::Printf(TEXT("ABSCHLEPPWAGEN   %s: %d m %s (goldene Zielmarkierung)   W Gas, S Bremse/zurück, A/D lenken   %d km/h"),
		Tow == 2 ? *FString::Printf(TEXT("Zum Liegengebliebenen %s"), Spot.Name) : TEXT("Zurück zur Werkstatt"), FMath::RoundToInt(Distance / 100.f), Way, FMath::RoundToInt(FMath::Abs(Walker->TruckSpeed) * 0.036f)));
	const bool bThere = Distance < 650.f && FMath::Abs(Walker->TruckSpeed) < 150.f;
	SetPrompt(!bThere ? TEXT("W Gas  |  S Bremse/Rückwärts  |  A/D Lenken") : Tow == 2 ? TEXT("E: Auto aufladen") : TEXT("E: in der Werkstatt abladen"));
	if (!bThere || !PC->WasInputKeyJustPressed(EKeys::E))
	{
		return;
	}
	if (Tow == 2)
	{
		Tow = 3;
		GuestSays(TowFigure, Greet[TowFigure].Lines[FMath::RandRange(0, Greet[TowFigure].Num - 1)]);
		Tell(TEXT("Aufgeladen. Zurück in die Werkstatt!"), FColor::Green);
		return;
	}
	const int32 Fee = TowTime < 75.f ? 180 : 120;
	Money += Fee;
	++Tows;
	AddXP(20); // abgeschleppt
	Tell(FString::Printf(TEXT("Abgeschleppt: %d Euro%s"), Fee, TowTime < 75.f ? TEXT(" (schnell da gewesen)") : TEXT("")), FColor::Green);
	Tow = 0;
	DropModel(Truck);
	DropModel(Towed);
	WalkInGarage(Walker, GarageSpot(-500.f, 0.f, 90.f), 0.f);
	CarArrives(TowLift, TowFigure, false);
	TowLift = -1;
}

// ------------------------------------------------------------------ In der Halle

void ASTBGameMode::UpdateGarage(float DeltaSeconds, APlayerController* PC, ASTBWalker* Walker, ASTBBus* Bus)
{
	if (Walker->bTruck)
	{
		UpdateDriving(DeltaSeconds, PC, Walker);
		return;
	}
	if (Marker)
	{
		Marker->SetActorLocation(FVector(0.f, 0.f, -2000.f));
	}
	const FVector Here = Walker->GetActorLocation() - GarageAt;
	const FVector Forward = Walker->GetActorForwardVector();

	// Was ist vor mir? 0-2 Bühne 1 (vorne, Seite, hinten), 3-5 Bühne 2, 6 Lager, 7 Toni, 8 Schlüssel, 9 Tor
	// Die Nase der Autos zeigt zum Tor.
	const FVector2D Spots[] = {
		FVector2D(-185.f, LiftY[0]), FVector2D(0.f, LiftY[0] + 120.f), FVector2D(185.f, LiftY[0]),
		FVector2D(-185.f, LiftY[1]), FVector2D(0.f, LiftY[1] - 120.f), FVector2D(185.f, LiftY[1]),
		ShelfAt, MasterAt, KeyAt, GateAt };
	int32 Target = INDEX_NONE;
	float Best = 1000.f;
	for (int32 i = 0; i < 10; ++i)
	{
		const float Dx = static_cast<float>(Spots[i].X - Here.X);
		const float Dy = static_cast<float>(Spots[i].Y - Here.Y);
		const float Distance = FMath::Sqrt(Dx * Dx + Dy * Dy);
		const float Aim = Dx * static_cast<float>(Forward.X) + Dy * static_cast<float>(Forward.Y);
		const float Score = Distance * (2.f - Aim / FMath::Max(1.f, Distance));
		if (Distance < (i == 6 ? 220.f : 170.f) && Aim > 0.3f * Distance && Score < Best)
		{
			Best = Score;
			Target = i;
		}
	}

	if (!bGarageOpen)
	{
		const bool bOwnUp = Lifts[0].bOwn;
		if (ChatWith < 0 && !bOwnUp)
		{
			SetCursor(PC, true);
			Walker->bNoLook = true;
			float MouseX = 0.f;
			float MouseY = 0.f;
			const ASTBHud* Hud = Cast<ASTBHud>(PC->GetHUD());
			const int32 Code = Hud && PC->WasInputKeyJustPressed(EKeys::LeftMouseButton) && PC->GetMousePosition(MouseX, MouseY) ? Hud->ButtonAt(MouseX, MouseY) : 0;

			if (PC->WasInputKeyJustPressed(EKeys::B) || Code == ASTBHud::PCButton)
			{
				if (BusHealth >= 100)
				{
					Tell(TEXT("Dein Bus ist in Schuss."), FColor::Green);
				}
				else
				{
					SetCursor(PC, false);
					Walker->bNoLook = false;
					OwnBusArrives(0);
					return;
				}
			}
			if (PC->WasInputKeyJustPressed(EKeys::Enter) || Code == ASTBHud::ContinueButton)
			{
				SetCursor(PC, false);
				Walker->bNoLook = false;
				StartGarageShift();
				return;
			}
			if (Code == ASTBHud::BackButton)
			{
				SetCursor(PC, false);
				Walker->bNoLook = false;
				LeaveGarage(PC, Walker);
				return;
			}
		}
		if (bOwnUp && PC->WasInputKeyJustPressed(EKeys::Enter))
		{
			StartGarageShift();
			return;
		}
	}
	else
	{
		// Neues Auto
		NextJob -= DeltaSeconds;
		if (NextJob <= 0.f && JobsCome < JobsTotal)
		{
			const int32 Free = Lifts[0].State == 0 ? 0 : Lifts[1].State == 0 ? 1 : -1;
			if (Free >= 0)
			{
				int32 Figure = CarOwners[0];
				for (int32 Try = 0; Try < 20; ++Try)
				{
					Figure = CarOwners[FMath::RandRange(0, static_cast<int32>(UE_ARRAY_COUNT(CarOwners)) - 1)];
					if (Lifts[0].Figure != Figure && Lifts[1].Figure != Figure && (Tow == 0 || TowFigure != Figure))
					{
						break;
					}
				}
				// etwa jedes dritte Fahrzeug ist ein Bus, das erste sicher eines der beiden ersten
				CarArrives(Free, Figure, JobsCome == 1 || FMath::FRand() < 0.3f);
				++JobsCome;
				NextJob = FMath::FRandRange(14.f, 24.f);
			}
		}
		// Telefon: höchstens zweimal am Tag
		if (Tow == 0 && Calls < 2 && JobsCome >= (Calls == 0 ? 2 : 4))
		{
			++Calls;
			Tow = 1;
			TowTime = 0.f;
			TowPlace = FMath::RandRange(0, static_cast<int32>(UE_ARRAY_COUNT(TowSpots)) - 1);
			for (int32 Try = 0; Try < 20; ++Try)
			{
				TowFigure = CarOwners[FMath::RandRange(0, static_cast<int32>(UE_ARRAY_COUNT(CarOwners)) - 1)];
				if (Lifts[0].Figure != TowFigure && Lifts[1].Figure != TowFigure)
				{
					break;
				}
			}
			Tell(FString::Printf(TEXT("RRRING! %s liegt %s. Schlüssel vom Abschleppwagen beim Tor holen!"), Figures[TowFigure].Name, TowSpots[TowPlace].Name), FColor::Red);
		}
		if (Tow == 1)
		{
			TowTime += DeltaSeconds;
			if (TowTime > (Craft(2, 3) ? 150.f : 90.f))
			{
				Tow = 0;
				AddRuf(-2);
				Tell(TEXT("Zu spät: Die Konkurrenz hat abgeschleppt."), FColor::Red);
			}
		}
		// Geduld
		for (int32 i = 0; i < 2; ++i)
		{
			FSTBLift& Lift = Lifts[i];
			if (Lift.State != 1 || Lift.bOwn)
			{
				continue;
			}
			Lift.Left -= DeltaSeconds * (((OwnedBranches & 4) != 0) && SkillLevel[2] >= 2 ? 0.7f : 1.f);
			if (Lift.Left <= 0.f)
			{
				GuestSays(Lift.Figure, Figures[Lift.Figure].Angry[FMath::RandRange(0, 2)]);
				Tell(TEXT("Zu lange: Die Kundschaft schiebt das Auto wieder raus."), FColor::Red);
				AddRuf(-2);
				++JobsLost;
				EmptyLift(i);
			}
		}

		// Kassieren
		if (PayLift >= 0 && (Lifts[PayLift].State != 2 || FVector::Dist2D(Walker->GetActorLocation(), GarageSpot(0.f, LiftY[PayLift], 90.f)) > 400.f))
		{
			PayLift = -1;
			Till.bOpen = false;
		}
		SetCursor(PC, Till.bOpen);
		Walker->bNoLook = Till.bOpen;
		if (PayLift >= 0 && RunTill(PC, Lifts[PayLift].Figure))
		{
			++JobsDone;
			AddXP(20); // Auto repariert
			if (Craft(2, 4))
			{
				Money += 15;
			}
			AddRuf(1);
			EmptyLift(PayLift);
			SetCursor(PC, false);
			Walker->bNoLook = false;
		}

		// Anzeige
		GEngine->AddOnScreenDebugMessage(1, 0.f, FColor::Yellow, FString::Printf(TEXT("Werkstatt, Tag %d.  Autos %d von %d, fertig %d, verloren %d.  Kassa %d Euro, Ruf %d.  In der Hand: %s"), Day, JobsCome, JobsTotal, JobsDone, JobsLost, Money, Ruf, Hand >= 0 ? Faults[Hand].Part : TEXT("nichts")));
		FString List;
		for (int32 i = 0; i < 2; ++i)
		{
			const FSTBLift& Lift = Lifts[i];
			const FString What = Lift.State == 0 ? FString(TEXT("frei"))
				: Lift.State == -1 ? FString(TEXT("freigehalten"))
				: Lift.State == 2 ? FString(TEXT("fertig, will zahlen"))
				: Lift.bOwn ? FString(TEXT("dein Bus"))
				: FString::Printf(TEXT("%s (%d s)"), Lift.bFound ? Faults[Lift.Fault].Found : TEXT("Fehler suchen"), FMath::Max(0, FMath::CeilToInt(Lift.Left)));
			List += FString::Printf(TEXT("Bühne %d: %s     "), i + 1, *What);
		}
		if (Tow == 1)
		{
			List += FString::Printf(TEXT("TELEFON: abschleppen (%d s)"), FMath::Max(0, FMath::CeilToInt((Craft(2, 3) ? 150.f : 90.f) - TowTime)));
		}
		GEngine->AddOnScreenDebugMessage(2, 0.f, FColor::White, List);
	}

	if (ChatWith >= 0)
	{
		GEngine->AddOnScreenDebugMessage(3, 0.f, FColor::White, TEXT(""));
		UpdateChat(PC, Walker->GetActorLocation());
		return;
	}

	LeaveArmed = FMath::Max(0.f, LeaveArmed - DeltaSeconds);
	if (bGarageOpen)
	{
		if (JobsCome >= JobsTotal && (Lifts[0].State == 0 || Lifts[0].bOwn) && Lifts[1].State == 0 && Tow == 0)
		{
			EndGarageDay(PC, Bus);
			return;
		}
		if (PC->WasInputKeyJustPressed(EKeys::Enter))
		{
			if (LeaveArmed > 0.f)
			{
				EndGarageDay(PC, Bus);
				return;
			}
			LeaveArmed = 4.f;
			Tell(TEXT("Jetzt schon Feierabend? Drück nochmal ENTER."), FColor::Yellow);
		}
	}

	// Am Auto
	if (Target >= 0 && Target < 6 && (bGarageOpen || Lifts[Target / 3].bOwn))
	{
		const int32 Index = Target / 3;
		const int32 Side = Target % 3;
		FSTBLift& Lift = Lifts[Index];
		const TCHAR* Where = Side == 0 ? TEXT("Motorhaube") : Side == 1 ? TEXT("Rad und Bremse") : TEXT("Auspuff");
		if (Lift.State == 2)
		{
			SetPrompt(TEXT("E: kassieren (dann mit der Maus)"));
			if (PayLift != Index && PC->WasInputKeyJustPressed(EKeys::E))
			{
				const int32 Price = Faults[Lift.Fault].Price * (Lift.bBus ? 200 : 100);
				PayLift = Index;
				Till = FSTBTill();
				Till.bOpen = true;
				Till.Price = Price;
				Till.bCard = FMath::FRand() < 0.3f;
				Till.Given = Till.bCard ? 0 : (Price / 1000 + 1) * 1000;
				Till.Title = FString::Printf(TEXT("%s: %s getauscht"), Figures[Lift.Figure].Name, Faults[Lift.Fault].Part);
			}
			return;
		}
		if (Lift.State != 1)
		{
			GEngine->AddOnScreenDebugMessage(3, 0.f, FColor::White, TEXT(""));
			return;
		}
		const FFault& Fault = Faults[Lift.Fault];
		const int32 Grips = Fault.Grips > 0 && Lift.bBus ? Fault.Grips + 2 : Fault.Grips; // am Bus ist mehr zu tun
		if (Hand >= 0 && Hand == Lift.Fault && Side == Fault.Spot)
		{
			bool bFinished = false;
			if (Grips > 0)
			{
				SetPrompt(FString::Printf(TEXT("E: %s  (%d von %d)"), Fault.Work, Lift.Done, Grips));
				if (PC->WasInputKeyJustPressed(EKeys::E))
				{
					++Lift.Done;
					if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("muenze"), 0.35f); }
					bFinished = Lift.Done >= Grips;
				}
			}
			else
			{
				if (PC->IsInputKeyDown(EKeys::E))
				{
					Lift.Level += DeltaSeconds * (Craft(2, 1) ? 28.f : 38.f);
					if (Lift.Level > 100.f)
					{
						Lift.Level = 0.f;
						PartCost += 5;
						Tell(TEXT("Zu viel des Guten! Noch einmal von vorne (5 Euro Material)."), FColor::Red);
					}
				}
				else if (Lift.Level >= 75.f)
				{
					bFinished = true;
				}
				else
				{
					Lift.Level = FMath::Max(0.f, Lift.Level - DeltaSeconds * 10.f);
				}
				FString Bar;
				for (int32 i = 0; i < 20; ++i)
				{
					Bar += i < static_cast<int32>(Lift.Level / 5.f) ? TEXT("#") : i >= 15 ? TEXT("=") : TEXT(".");
				}
				SetPrompt(FString::Printf(TEXT("E halten: %s (im grünen Bereich loslassen)"), Fault.Work));
			}
			if (bFinished && Lift.bOwn)
			{
				// Teile zahlst du sofort, sonst kostet der eigene Bus nichts
				PartCost = FMath::Max(0, PartCost - Fault.Cost);
				Account -= Fault.Cost * 2;
				Hand = -1;
				BusHealth = 100;
				SaveGame();
				Tell(FString::Printf(TEXT("Dein Bus ist wie neu (Teile: %d Euro). Zustand: 100 %%."), Fault.Cost * 2), FColor::Green);
				EmptyLift(Index);
			}
			else if (bFinished)
			{
				if (Lift.bBus) { PartCost += Fault.Cost; } // Busteile kosten das Doppelte
				Lift.State = 2;
				Hand = -1;
				GuestSays(Lift.Figure, Figures[Lift.Figure].Happy[FMath::RandRange(0, 1)]);
				Tell(TEXT("Läuft wieder! Jetzt kassieren."), FColor::Green);
			}
			return;
		}
		SetPrompt(FString::Printf(TEXT("E: %s prüfen"), Where));
		if (PC->WasInputKeyJustPressed(EKeys::E))
		{
			if (Side == Fault.Spot)
			{
				Lift.bFound = true;
				Tell(FString::Printf(TEXT("%s Hol aus dem Lager: %s"), Fault.Found, Fault.Part), FColor::Green);
			}
			else
			{
				Lift.Left -= 5.f;
				Tell(FString::Printf(TEXT("%s: passt alles."), Where), FColor::White);
			}
		}
		return;
	}

	if (Target == 6 && (bGarageOpen || Lifts[0].bOwn))
	{
		SetPrompt(TEXT("LAGER:  1 Reifen (35)  |  2 Bremsbeläge (40)  |  3 Batterie (45)  |  4 Motoröl (12)  |  5 Auspuff (40)  |  E: zurücklegen"));
		const int32 Take = PC->WasInputKeyJustPressed(EKeys::One) ? 0 : PC->WasInputKeyJustPressed(EKeys::Two) ? 1 : PC->WasInputKeyJustPressed(EKeys::Three) ? 2 : PC->WasInputKeyJustPressed(EKeys::Four) ? 3 : PC->WasInputKeyJustPressed(EKeys::Five) ? 4 : -1;
		if (Take >= 0 && Take != Hand)
		{
			// das Teil in der Hand kommt zurück ins Regal
			if (Hand >= 0) { PartCost -= Faults[Hand].Cost; }
			Hand = Take;
			PartCost += Faults[Take].Cost;
		}
		if (PC->WasInputKeyJustPressed(EKeys::E) && Hand >= 0)
		{
			PartCost -= Faults[Hand].Cost;
			Hand = -1;
		}
		return;
	}

	const TCHAR* Prompt = Target == 7 ? TEXT("E: mit Toni reden")
		: Target == 8 ? (bGarageOpen && Tow == 1 ? TEXT("E: Schlüssel nehmen und losfahren") : TEXT("Schlüssel vom Abschleppwagen. Erst wenn das Telefon läutet."))
		: Target == 9 ? (bGarageOpen ? TEXT("Erst zusperren: zweimal ENTER.") : TEXT("E: hinausgehen"))
		: TEXT("");
	SetPrompt(Prompt);
	if (Target == INDEX_NONE || !PC->WasInputKeyJustPressed(EKeys::E))
	{
		return;
	}
	if (Target == 7)
	{
		StartChat(Toni, Walker->GetActorLocation());
	}
	else if (Target == 8 && bGarageOpen && Tow == 1)
	{
		TowLift = Lifts[0].State == 0 ? 0 : Lifts[1].State == 0 ? 1 : -1;
		if (TowLift < 0)
		{
			Tell(TEXT("Erst eine Bühne frei machen, sonst kannst du nirgends abladen."), FColor::Yellow);
			return;
		}
		Lifts[TowLift].State = -1;
		Tow = 2;
		TowTime = 0.f;
		Till.bOpen = false;
		PayLift = -1;
		SetCursor(PC, false);
		Walker->bNoLook = false;
		GEngine->ClearOnScreenDebugMessages();

		// Abschleppwagen: Führerhaus vorne, Ladefläche hinten. Das Steuer sitzt auf Augenhöhe.
		UWorld* World = GetWorld();
		const FLinearColor Orange(0.8f, 0.3f, 0.01f);
		const FLinearColor Black(0.01f, 0.01f, 0.01f);
		AddBlock(World, Truck, FVector(170, 0, 140), FVector(130, 200, 80), Orange);
		AddBlock(World, Truck, FVector(70, 0, 200), FVector(20, 200, 40), Black);
		AddBlock(World, Truck, FVector(-90, 0, 180), FVector(20, 200, 200), Orange);
		AddBlock(World, Truck, FVector(-330, 0, 90), FVector(460, 210, 25), FLinearColor(0.25f, 0.25f, 0.27f));
		for (const float X : { 160.f, -250.f, -450.f })
		{
			for (const float Y : { -105.f, 105.f })
			{
				AddBlock(World, Truck, FVector(X, Y, 45), FVector(85, 30, 85), Black);
			}
		}
		const FTowSpot& Spot = TowSpots[TowPlace];
		MakeCar(World, Towed, Figures[TowFigure].Coat);
		PutModel(Towed, FVector(Spot.X, Spot.Y, 0.f), Spot.Yaw);

		const TArray<FSTBRect> Ground = { FSTBRect{ -4800.f, -2600.f, 44500.f, 43200.f } };
		Walker->SetHome(Ground, Solids);
		Walker->SetActorLocationAndRotation(Yard, FRotator(0.f, 180.f, 0.f));
		Walker->bTruck = true;
	}
	else if (Target == 9 && !bGarageOpen)
	{
		LeaveGarage(PC, Walker);
	}
}

void ASTBGameMode::EndGarageDay(APlayerController* PC, ASTBBus* Bus)
{
	// Nicht verbautes Teil in der Hand wieder ins Lager legen
	if (Hand >= 0)
	{
		PartCost = FMath::Max(0, PartCost - Faults[Hand].Cost);
		Hand = -1;
	}
	if (((OwnedBranches & 4) == 0))
	{
		// Aushilfe beim Toni: Schichtlohn + Prämie pro Auto/Abschleppen + Freundschaft
		const int32 BaseWage = 140;
		const int32 JobPay = JobsDone * 55 + Tows * 45;
		const int32 Profit = BaseWage + JobPay;
		Account += Profit;
		AddXP(25);
		if (JobsDone + Tows >= 2)
		{
			Hearts[Toni] = FMath::Min(5, Hearts[Toni] + 1);
		}
		LastProfit = Profit;
		Report = FString::Printf(TEXT("FEIERABEND, Tag %d (Aushilfe beim Toni)\n\nReparierte Autos:  %d     Verloren:  %d     Abgeschleppt:  %d\n\nGrundlohn vom Toni:  %d Euro\nSchrauber- & Abschleppprämie:  %d Euro\n\nHeute verdient:  %d Euro"),
			Day, JobsDone, JobsLost, Tows, BaseWage, JobPay, Profit);
		FinishDay(PC, Bus);
		return;
	}

	const int32 Trade = DayTrade((JobsDone + Tows) * 90); // dazu Kleinkram und Stammkunden über den Tag
	const int32 Kitty = Money;
	const int32 PartBill = Craft(2, 2) ? PartCost / 2 : PartCost;
	const int32 Fixed = SkillLevel[2] >= 4 ? 90 : 150;
	const int32 Income = Trade + Kitty;
	const int32 Taxes = FMath::Max(0, Income - PartBill) / (SkillLevel[3] >= 4 ? 20 : 10);
	const int32 Profit = Income - PartBill - Fixed - Taxes + DayBonus();
	Account += Profit;
	AddXP(30); // Tag geschafft
	LastProfit = Profit;
	Report = FString::Printf(TEXT("FEIERABEND, Tag %d (Werkstatt)\n\nReparierte Autos:  %d     Verloren:  %d     Abgeschleppt:  %d\n\nKassa, Abschleppen und Trinkgeld:  %d Euro\nKleinkram über den Tag:  %d Euro\nErsatzteile:  -%d Euro\nAushilfe und Fixkosten:  -%d Euro\nAbgaben (vereinfacht):  -%d Euro\n\nHeute verdient:  %d Euro"),
		Day, JobsDone, JobsLost, Tows, Kitty, Trade, PartBill, Fixed, Taxes, Profit);
	if (DayBonus() > 0)
	{
		Report += FString::Printf(TEXT("\nDarin durch deine Fähigkeiten:  %d Euro"), DayBonus());
	}
	FinishDay(PC, Bus);
}
