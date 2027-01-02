// Polizei und Zelle, Jahreszeiten, Feste, Bitten der Leute und das Finanzamt.
#include "STBSongs.h"
#include "STBGameMode.h"
#include "STBAudio.h"
#include "STBLines.h"
#include "STBShapes.h"
#include "STBWalker.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/ConfigCacheIni.h"

using namespace STBLines;

namespace
{
	struct FSTBErrand { int32 Figure; int32 Target; int32 Reward; const TCHAR* Text; };
	const FSTBErrand Errands[] =
	{
		{ Resi, Benedikt, 40, TEXT("Bringst du dem Pfarrer meine Kerze? Ich hör die Glocken eh nicht.") },
		{ Monika, Leni, 30, TEXT("Holst du mir bei der Leni das Rezept für die Krapfen?") },
		{ Josef, Toni, 50, TEXT("Frag den Toni, ob er Arbeit für einen alten Werkler hat. Aber sag nicht, dass ich frag.") },
		{ Sepp, Pichler, 60, TEXT("Gib der Pichler den Brief. Es geht um meinen Hof.") },
		{ Gruber, Karl, 30, TEXT("Sag dem Karl, mein Paket ist seit drei Wochen unterwegs.") },
		{ Karl, Ziegler, 50, TEXT("Der Ziegler hat einen alten Fahrplan von 1958. Ich brauche ihn.") },
		{ Kevin, Mehmet, 20, TEXT("Sag dem Mehmet, ich zahl die Kebabs am Ersten. Wirklich.") },
		{ Nicole, Sabine, 30, TEXT("Sag der Lehrerin, mein Bub kommt morgen später.") },
		{ Mia, Tobi, 10, TEXT("Der Tobi weiß, wo meine Katze ist. Frag ihn!") },
		{ Tobi, Mia, 10, TEXT("Sag der Mia, die Katze sitzt beim Feuerwehrhaus.") },
		{ Franzi, Hanni, 40, TEXT("Frag die Hanni, ob ich am Samstag bei ihr singen darf.") },
		{ Hanni, Sepp, 60, TEXT("Der Sepp soll die Eier bringen. Heute, nicht zu Ostern.") },
		{ Leni, Moser, 50, TEXT("Die Bürgermeisterin soll wissen, dass mir der Supermarkt die Kunden nimmt.") },
		{ Toni, Mario, 60, TEXT("Sag dem Mario, sein Vorführwagen hat keine Bremsen mehr.") },
		{ Kranz, Dominik, 80, TEXT("Sag meinem Sohn, er soll mich anrufen. Bitte. Das hast du nicht gehört.") },
		{ Moser, Lisa, 50, TEXT("Die Reporterin soll zur Eröffnung kommen, mit Foto.") },
		{ Benedikt, Ferdl, 40, TEXT("Frag den Ferdl, ob er eine lange Leiter fürs Kirchendach hat.") },
		{ Pichler, Hubert, 50, TEXT("Bringen Sie dem Inspektor diese Mappe. Ungeöffnet.") },
		{ Hubert, Ziegler, 70, TEXT("Frag den Ziegler unauffällig nach einer goldenen Uhr.") },
		{ Ziegler, Resi, 60, TEXT("Sagen Sie der alten Resi, ihr Brief liegt bei mir sicher.") },
		{ Mario, Jessi, 40, TEXT("Die Jessi soll sich das Motorrad anschauen. Für sie fast geschenkt.") },
		{ Jessi, Amara, 40, TEXT("Bring der Doktorin meine Schlaftabletten zurück, ich brauch sie nicht.") },
		{ Amara, Walter, 50, TEXT("Erinnern Sie den Walter an seine Blutdruckmessung.") },
		{ Walter, Karl, 40, TEXT("Der Karl schuldet mir eine Revanche beim Schnapsen. Sag ihm das.") },
		{ Gerti, Franzi, 30, TEXT("Der Franzi hat seinen Lottoschein vergessen. Sag es ihm.") },
		{ Mehmet, Gerti, 30, TEXT("Frag die Gerti, ob sie meine Speisekarte in der Trafik aufhängt.") },
		{ Sabine, Moser, 50, TEXT("Die Bürgermeisterin muss hören, dass die Schule bleiben soll.") },
		{ Ferdl, Kevin, 40, TEXT("Frag den Studenten, ob er zur Feuerwehr will. Wir brauchen junge Leute.") },
		{ Lisa, Gruber, 50, TEXT("Die Frau Gruber weiß etwas über die Grundstücke. Frag sie.") },
		{ Dominik, Toni, 60, TEXT("Frag den Toni, ob er meinen Sportwagen richtet. Vater darf nichts erfahren.") },
		{ Alex, Nicole, 30, TEXT("Ich trau mich nicht. Frag die Nicole, ob sie mir die Haare rettet.") },
	};

	const FSTBErrand* ErrandOf(int32 Figure)
	{
		for (const FSTBErrand& Errand : Errands)
		{
			if (Errand.Figure == Figure)
			{
				return &Errand;
			}
		}
		return nullptr;
	}

	const TCHAR* const SeasonNames[] = { TEXT("Sommer"), TEXT("Herbst"), TEXT("Winter"), TEXT("Frühling") };
	const TCHAR* const FestNames[] = { TEXT("KIRTAG"), TEXT("ERNTEDANKFEST"), TEXT("WEIHNACHTSMARKT"), TEXT("FRÜHLINGSFEST") };
	const FLinearColor GroundColors[] = { FLinearColor(0.05f, 0.18f, 0.03f), FLinearColor(0.2f, 0.13f, 0.02f), FLinearColor(0.75f, 0.77f, 0.8f), FLinearColor(0.08f, 0.26f, 0.05f) };

	// Stadtfest (Kirtag, Erntedankfest, Weihnachtsmarkt, Frühlingsfest) direkt am großen gepflasterten Dorfplatz!
	const FVector FestAt(8600.f, 4950.f, 0.f);
	const FVector CanStall(7250.f, 3850.f, 90.f);
	const FVector BeerStall(9950.f, 3850.f, 90.f);
	const FVector HeartStall(8600.f, 6550.f, 90.f);

	const FVector JailAt(-6500.f, 6500.f, 0.f);

	void StoreValue(const FString& Sec, const TCHAR* Key, int32 Value)
	{
		GConfig->SetInt(*Sec, Key, Value, GGameUserSettingsIni);
	}
}

void ASTBGameMode::SaveWorld()
{
	StoreValue(SlotSection(), TEXT("Delikte"), Offences);
	StoreValue(SlotSection(), TEXT("DeliktTag"), OffenceDay);
	StoreValue(SlotSection(), TEXT("Bitte"), ErrandFrom);
	StoreValue(SlotSection(), TEXT("BittenA"), ErrandDoneLow);
	StoreValue(SlotSection(), TEXT("BittenB"), ErrandDoneHigh);
	StoreValue(SlotSection(), TEXT("Jahreszeitgewinn"), SeasonProfit);
	StoreValue(SlotSection(), TEXT("Steuertag"), TaxDay);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void ASTBGameMode::LoadWorld()
{
	GConfig->GetInt(*SlotSection(), TEXT("Delikte"), Offences, GGameUserSettingsIni);
	GConfig->GetInt(*SlotSection(), TEXT("DeliktTag"), OffenceDay, GGameUserSettingsIni);
	GConfig->GetInt(*SlotSection(), TEXT("Bitte"), ErrandFrom, GGameUserSettingsIni);
	GConfig->GetInt(*SlotSection(), TEXT("BittenA"), ErrandDoneLow, GGameUserSettingsIni);
	GConfig->GetInt(*SlotSection(), TEXT("BittenB"), ErrandDoneHigh, GGameUserSettingsIni);
	GConfig->GetInt(*SlotSection(), TEXT("Jahreszeitgewinn"), SeasonProfit, GGameUserSettingsIni);
	GConfig->GetInt(*SlotSection(), TEXT("Steuertag"), TaxDay, GGameUserSettingsIni);
}

void ASTBGameMode::ResetWorld()
{
	Offences = 0;
	OffenceDay = 0;
	ErrandFrom = -1;
	ErrandDoneLow = 0;
	ErrandDoneHigh = 0;
	SeasonProfit = 0;
	TaxDay = 0;
	SaveWorld();
}

int32 ASTBGameMode::Season() const
{
	return ((Day - 1) / 12) % 4;
}

bool ASTBGameMode::IsFestDay() const
{
	return (Day - 1) % 12 == 5;
}

// Boden, Schmuck an der Straße und die Buden auf der Festwiese
void ASTBGameMode::RefreshWorld()
{
	const int32 Now = Season();
	// Handgemalte Tavern-Legends-Alpenwiese (M_STBGras) IMMER behalten & sanft je Jahreszeit einfärben (niemals mit BasicShape überschreiben!)
	if (AStaticMeshActor* Ground = Cast<AStaticMeshActor>(GroundActor.Get()))
	{
		if (UStaticMeshComponent* GComp = Ground->GetStaticMeshComponent())
		{
			UMaterialInstanceDynamic* GroundMid = Cast<UMaterialInstanceDynamic>(GComp->GetMaterial(0));
			if (!GroundMid)
			{
				if (UMaterialInterface* GrassMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Umgebung/M_STBGras.M_STBGras")))
				{
					GroundMid = GComp->CreateDynamicMaterialInstance(0, GrassMat);
				}
			}
			if (GroundMid)
			{
				const FLinearColor SeasonTints[4] = {
					FLinearColor(1.00f, 1.04f, 0.94f, 1.f), // Sommer: sattes warmes Alpengrün
					FLinearColor(1.16f, 0.90f, 0.62f, 1.f), // Herbst: goldenes Wiesengrün
					FLinearColor(0.95f, 0.98f, 1.02f, 1.f), // Winter: weißer Schnee
					FLinearColor(0.96f, 1.12f, 0.90f, 1.f), // Frühling: frisches Frühlingsgrün
				};
				GroundMid->SetVectorParameterValue(TEXT("SeasonTint"), SeasonTints[FMath::Clamp(Now, 0, 3)]);
				GroundMid->SetScalarParameterValue(TEXT("SnowBlend"), (Now == 2 || DailyWeather == 3) ? 0.88f : 0.0f);
			}
		}
	}
	for (const TWeakObjectPtr<AActor>& Piece : SeasonPieces)
	{
		if (Piece.IsValid())
		{
			Piece->Destroy();
		}
	}
	SeasonPieces.Reset();
	UWorld* World = GetWorld();
	auto Box = [this, World](const FVector& At, const FVector& Size, const FLinearColor& Color)
	{
		SeasonPieces.Add(STBShapes::Box(World, At, Size, Color, false));
	};
	const FLinearColor Trunk(0.12f, 0.06f, 0.02f);
	if (!IsFestDay())
	{
		RefreshWinterProps();
		return;
	}
	// Dorffest-Deko erscheint EXKLUSIV am Dorffest: 3D-Musikbühne, Feuerwehr-Blasmusik + Sänger Franzi, 3 Feststandln & Biertische!
	if (AActor* Stage = SpawnPropActor(TEXT("Musikbuehne"), FVector(10350.f, 6600.f, 0.f), -135.f, 480.f, 0))
	{
		SeasonPieces.Add(Stage);
	}
	// Feuerwehr-Blasmusik (Harmonika, Trompete, Tuba) schunkelt auf der Bühne + Sänger Franzi tanzt vorne mit!
	const FVector BandSpots[3] = {
		FVector(10220.f, 6720.f, 88.f),
		FVector(10420.f, 6640.f, 88.f),
		FVector(10510.f, 6460.f, 88.f)
	};
	const TCHAR* BandKeys[3] = { TEXT("Feuerwehr_Harmonika"), TEXT("Feuerwehr_Trompete"), TEXT("Feuerwehr_Tuba") };
	for (int32 m = 0; m < 3; ++m)
	{
		if (AActor* Musi = SpawnPropActor(BandKeys[m], BandSpots[m], -135.f, 178.f, m))
		{
			SeasonPieces.Add(Musi);
			FSTBAnimal BandAnim;
			BandAnim.Actor = Musi;
			BandAnim.Home = Musi->GetActorLocation();
			BandAnim.Pos = BandAnim.Home;
			BandAnim.BaseZ = static_cast<float>(BandAnim.Home.Z);
			BandAnim.Yaw = -135.f;
			BandAnim.Phase = m * 0.9f;
			BandAnim.Kind = 8;
			TownAnimals.Add(BandAnim);
		}
	}
	if (AActor* StageFranzi = SpawnExtraCharacter(TEXT("franzi"), FVector(10180.f, 6430.f, 88.f), -135.f, 180.f, TEXT("Dance")))
	{
		SeasonPieces.Add(StageFranzi);
	}
	if (AActor* FanA = SpawnExtraCharacter(TEXT("charakterer"), FVector(9880.f, 6120.f, 0.f), 45.f, 180.f, TEXT("Clap")))
	{
		SeasonPieces.Add(FanA);
	}
	if (AActor* FanB = SpawnExtraCharacter(TEXT("charaktersie"), FVector(10020.f, 5980.f, 0.f), 45.f, 170.f, TEXT("Dance")))
	{
		SeasonPieces.Add(FanB);
	}
	const FVector Stalls[] = { CanStall, BeerStall, HeartStall };
	const float StallYaws[] = { 0.f, -90.f, 180.f };
	const FLinearColor Roofs[] = { FLinearColor(0.6f, 0.03f, 0.03f), FLinearColor(0.9f, 0.65f, 0.05f), FLinearColor(0.6f, 0.05f, 0.3f) };
	for (int32 i = 0; i < 3; ++i)
	{
		const FVector At(Stalls[i].X, Stalls[i].Y + 90.f, 0.f);
		if (AActor* Stand = SpawnPropActor(TEXT("Feststandl"), At, StallYaws[i], 315.f, i))
		{
			SeasonPieces.Add(Stand);
		}
		else
		{
			Box(At + FVector(0, 0, 50), FVector(260, 80, 100), Trunk);
			Box(At + FVector(-125, 0, 160), FVector(10, 10, 220), Trunk);
			Box(At + FVector(125, 0, 160), FVector(10, 10, 220), Trunk);
			Box(At + FVector(0, 0, 280), FVector(320, 160, 30), Roofs[i]);
		}
	}
	for (const FVector& FestTable : {
		FVector(7350.f, 5250.f, 0.f), FVector(7350.f, 4650.f, 0.f),
		FVector(9750.f, 5150.f, 0.f), FVector(9750.f, 4550.f, 0.f),
		FVector(9650.f, 6200.f, 0.f), FVector(8200.f, 6450.f, 0.f) })
	{
		if (AActor* Bt = SpawnPropActor(TEXT("Biertisch"), FestTable, 0.f, 64.f, 0))
		{
			SeasonPieces.Add(Bt);
		}
	}
	for (int32 i = 0; i < 15; ++i)
	{
		Box(FestAt + FVector(-1400.f + i * 200.f, -850.f, 310.f), FVector(46, 10, 34), Roofs[i % 3]); // Fest-Girlande quer über den Dorfplatz
		Box(FestAt + FVector(-1400.f + i * 200.f,  850.f, 310.f), FVector(46, 10, 34), Roofs[(i + 1) % 3]);
	}
	RefreshWinterProps();
}

const TCHAR* ASTBGameMode::WeatherName() const
{
	switch (DailyWeather)
	{
	case 1: return TEXT("Alpen-Morgennebel");
	case 2: return TEXT("Regenwetter");
	case 3: return TEXT("Schneefall");
	default: return TEXT("Sonnenschein");
	}
}

void ASTBGameMode::RollDailyWeather()
{
	const int32 Now = Season();
	const int32 Roll = FMath::RandRange(0, 99);
	if (DayEvent == 2)
	{
		DailyWeather = 2; // Regen-Ereignis
	}
	else if (DayEvent == 4)
	{
		DailyWeather = 3; // Winter-Glatteis / Schnee
	}
	else if (Now == 2) // Winter
	{
		DailyWeather = Roll < 55 ? 3 : Roll < 80 ? 1 : 0;
	}
	else if (Now == 1) // Herbst
	{
		DailyWeather = Roll < 35 ? 1 : Roll < 65 ? 2 : 0;
	}
	else if (Now == 3) // Frühling
	{
		DailyWeather = Roll < 55 ? 0 : Roll < 80 ? 2 : 1;
	}
	else // Sommer
	{
		DailyWeather = Roll < 68 ? 0 : Roll < 85 ? 1 : 2;
	}
	WorldClockHours = 8.0f;
}

// Was am Morgen dazukommt: Jahreszeit, tägliches Wetter, Fest und Steuer
void ASTBGameMode::WorldMorning()
{
	RollDailyWeather();
	Mail += FString::Printf(TEXT("\nWetter in Bad Radau (%s): %s."), SeasonNames[Season()], WeatherName());
	if (Day > 1 && (Day - 1) % 12 == 0)
	{
		Mail += FString::Printf(TEXT("\n\nAb heute ist %s."), SeasonNames[Season()]);
		if (TaxDay != Day)
		{
			const int32 Tax = FMath::Max(0, SeasonProfit - 2000) * 20 / 100;
			Account -= Tax;
			Mail += FString::Printf(TEXT("\nFINANZAMT: Gewinn %d Euro, davon 2.000 frei. Steuer: %d Euro."), SeasonProfit, Tax);
			SeasonProfit = 0;
			TaxDay = Day;
			SaveWorld();
			SaveGame();
		}
	}
	if (IsFestDay())
	{
		DayEvent = 3;
		Mail += FString::Printf(TEXT("\n\nHEUTE IST %s! Die Festbuden und Girlanden stehen mitten am großen gepflasterten Dorfplatz rund um den Brunnen!"), FestNames[Season()]);
	}
	RefreshWorld();
}

void ASTBGameMode::UpdateFestSong(float DeltaSeconds, const FVector& Here)
{
	// Draußen singt Franzi, wenn man ihn bittet; am Dorffest ruft ihm auch jemand aus der Menge zu
	const bool bAtFest = !bInn && IsFestDay() && FVector::Dist2D(Here, FVector(10250.f, 6500.f, 0.f)) <= 2600.f;
	if (FestSongLine >= 0 && (bStreetSong ? bInn || FVector::Dist2D(Here, SongAt) > 900.f : !bAtFest))
	{
		if (Audio) { Audio->Stop(ASTBAudio::Song); }
		FestSongLine = -1;
		FestSongTime = 1.f;
	}
	FestSongTime -= DeltaSeconds;
	if (FestSongLine < 0)
	{
		if (!bAtFest)
		{
			bFestAsked = false;
		}
		if (bInn || ChatWith >= 0 || (!bSongWanted && (!bAtFest || FestSongTime > 0.f)))
		{
			return;
		}
		if (!bSongWanted && !bFestAsked)
		{
			ShowSubtitle(STBLines::Sepp, TEXT("Franzi, sing moi!"), 3.f);
			if (Audio) { Audio->Say(STBLines::Sepp, TEXT("Franzi, sing moi!")); }
			bFestAsked = true;
			FestSongTime = 3.5f;
			return;
		}
		bSongWanted = false;
		bFestAsked = false;
		bStreetSong = !bAtFest;
		SongAt = Here;
		OutSongNo = bStreetSong ? FranziSongIndex++ % 12 : 12 + FestSongNo++ % 12;
		FestSongLine = 0;
		FestSongTime = STBSongs::IntroSeconds;
		if (Audio) { Audio->Play(ASTBAudio::Song, FString::Printf(TEXT("lied_%s%02d"), bStreetSong ? TEXT("w") : TEXT("d"), OutSongNo % 12 + 1), 0.45f); }
		SongStep = STBSongs::Step(Audio ? Audio->Remaining(ASTBAudio::Song) : 120.f);
		return;
	}
	if (FestSongTime > 0.f)
	{
		return;
	}
	if (FestSongLine >= STBSongs::SungLines)
	{
		FestSongLine = -1;
		FestSongTime = FMath::FRandRange(60.f, 120.f); // Applaus und ein Schluck
		return;
	}
	if (ChatWith < 0)
	{
		const STBSongs::FSong& Song = OutSongNo < 12 ? STBSongs::Inn[OutSongNo] : STBSongs::Fest[OutSongNo - 12];
		ShowSubtitle(STBLines::Franzi, STBSongs::Line(Song, FestSongLine), SongStep - 0.1f);
	}
	FestSongTime = SongStep;
	++FestSongLine;
}

bool ASTBGameMode::UpdateFest(APlayerController* PC, ASTBWalker* Walker, const FVector& Here)
{
	if (!IsFestDay())
	{
		return false;
	}
	const bool bCans = FVector::Dist2D(Here, CanStall) < 180.f;
	const bool bBeer = FVector::Dist2D(Here, BeerStall) < 180.f;
	const bool bHeart = FVector::Dist2D(Here, HeartStall) < 180.f;
	if (!bCans && !bBeer && !bHeart)
	{
		return false;
	}
	const int32 Price = bCans ? 5 : bBeer ? 6 : 8;
	GEngine->AddOnScreenDebugMessage(3, 0.f, FColor::White, bCans ? TEXT("E: Dosenschießen (5 Euro)") : bBeer ? TEXT("E: ein Seidel im Bierzelt (6 Euro)") : TEXT("E: Lebkuchenherz (8 Euro)"));
	if (!PC->WasInputKeyJustPressed(EKeys::E))
	{
		return true;
	}
	if (Account < Price)
	{
		Tell(TEXT("Dafür reicht dein Konto nicht."), FColor::Red);
		return true;
	}
	Account -= Price;
	if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("muenze"), 0.6f); }
	if (bCans)
	{
		const bool bWin = FMath::RandBool();
		Account += bWin ? 20 : 0;
		Tell(bWin ? TEXT("Alle Dosen gefallen! 20 Euro gewonnen.") : TEXT("Eine Dose steht noch. Schiebung!"), bWin ? FColor::Green : FColor::Yellow);
	}
	else if (bBeer)
	{
		bFit = true;
		Walker->WalkSpeed = 620.f;
		Tell(TEXT("Prost! Die Blasmusik spielt, du gehst beschwingt weiter."), FColor::Green);
	}
	else if (LovePartner >= 0)
	{
		Hearts[LovePartner] = FMath::Min(5, Hearts[LovePartner] + 1);
		Tell(FString::Printf(TEXT("Ein Herz für %s. Das kommt an."), Figures[LovePartner].Name), FColor::Green);
	}
	else
	{
		Tell(TEXT("Du isst das Herz selber. Auch schön."), FColor::Green);
	}
	SaveGame();
	return true;
}

// Frech sein auf offener Straße (B schimpfen, M Finger)
bool ASTBGameMode::UpdatePolice(APlayerController* PC, ASTBWalker* Walker, const FVector& Here)
{
	const bool bSwear = PC->WasInputKeyJustPressed(EKeys::B);
	const bool bFinger = PC->WasInputKeyJustPressed(EKeys::M);
	if (!bSwear && !bFinger)
	{
		return false;
	}
	SayAsDriver(bSwear ? TEXT("Jetzt reicht's aber!") : TEXT("Da, für dich!"));
	const int32 Hubertus = TownPersonNear(Here, 600.f, Hubert);
	const int32 Other = TownPersonNear(Here, 350.f, -1);
	if (Hubertus < 0)
	{
		if (Other >= 0)
		{
			ChatWith = Other;
			SayTown(Figures[Other].Angry[FMath::RandRange(0, 2)]);
			ChatWith = -1;
			UpsetPerson(Other);
			Hearts[Other] = FMath::Max(0, Hearts[Other] - 1);
			AddRuf(-1);
		}
		return true;
	}
	if (Day - OffenceDay >= 12)
	{
		Offences = 0; // nach zwei braven Wochen vergessen
	}
	++Offences;
	OffenceDay = Day;
	AddRuf(-3);
	UpsetPerson(Hubert);
	ChatWith = Hubert;
	SayTown(Figures[Hubert].Angry[FMath::Min(Offences - 1, 2)]);
	ChatWith = -1;
	if (Offences >= 3)
	{
		Offences = 0;
		SaveWorld();
		GoToJail(PC, Walker);
		return true;
	}
	const int32 Fine = Offences == 1 ? 100 : 400;
	Account -= Fine;
	Tell(FString::Printf(TEXT("Beamtenbeleidigung: %d Euro Strafe. Beim dritten Mal gibt es die Zelle."), Fine), FColor::Red);
	SaveWorld();
	SaveGame();
	return true;
}

void ASTBGameMode::GoToJail(APlayerController* PC, ASTBWalker* Walker)
{
	bJail = true;
	JailDays = 3;
	bJailWorked = false;
	bOutside = false;
	if (!bJailBuilt)
	{
		bJailBuilt = true;
		UWorld* World = GetWorld();
		auto Box = [World](float X, float Y, float Z, const FVector& Size, const FLinearColor& Color)
		{
			STBShapes::Box(World, JailAt + FVector(X, Y, Z), Size, Color, false);
		};
		const FLinearColor Stone(0.18f, 0.18f, 0.2f);
		const FLinearColor Iron(0.03f, 0.03f, 0.03f);
		Box(0, 0, 0, FVector(600, 500, 6), Stone);
		Box(-300, 0, 150, FVector(10, 500, 300), Stone);
		Box(0, -250, 150, FVector(600, 10, 300), Stone);
		Box(0, 250, 150, FVector(600, 10, 300), Stone);
		for (int32 i = 0; i < 13; ++i)
		{
			Box(300, -240.f + i * 40.f, 150, FVector(8, 8, 300), Iron); // Gitter
		}
		Box(-200, -180, 35, FVector(180, 100, 30), Iron);        // Pritsche
		Box(-200, -180, 55, FVector(170, 90, 12), FLinearColor(0.3f, 0.3f, 0.25f));
		Box(-200, 180, 70, FVector(130, 90, 10), FLinearColor(0.22f, 0.1f, 0.03f)); // Tisch
		SpawnPuppet(JailAt + FVector(60.f, 180.f, -3.f), -90.f, Thief, false);
	}
	const float Ox = static_cast<float>(JailAt.X);
	const float Oy = static_cast<float>(JailAt.Y);
	const TArray<FSTBRect> Floor = { FSTBRect{ Ox - 270.f, Oy - 220.f, Ox + 270.f, Oy + 220.f } };
	const TArray<FSTBRect> Furniture = {
		FSTBRect{ Ox - 290.f, Oy - 230.f, Ox - 110.f, Oy - 130.f },
		FSTBRect{ Ox - 265.f, Oy + 135.f, Ox - 135.f, Oy + 225.f }
	};
	Walker->SetHome(Floor, Furniture);
	Walker->WalkSpeed = 220.f;
	Walker->SetActorLocationAndRotation(JailAt + FVector(100.f, 0.f, 90.f), FRotator(0.f, 180.f, 0.f));
	GEngine->ClearOnScreenDebugMessages();
	Tell(TEXT("Inspektor Hubert: Drei Mal ist einmal zu viel. Drei Tage."), FColor::Red);
}

void ASTBGameMode::UpdateJail(APlayerController* PC, ASTBWalker* Walker, ASTBBus* Bus)
{
	const FVector Here = Walker->GetActorLocation() - JailAt;
	const bool bCot = FVector::Dist2D(Here, FVector(-200.f, -180.f, 0.f)) < 170.f;
	const bool bTable = FVector::Dist2D(Here, FVector(-200.f, 180.f, 0.f)) < 170.f;
	const bool bMate = FVector::Dist2D(Here, FVector(60.f, 180.f, 0.f)) < 150.f;
	const bool bBars = Here.X > 200.f;
	GEngine->AddOnScreenDebugMessage(1, 0.f, FColor::Yellow, FString::Printf(TEXT("In der Zelle. Noch %d Tage. Die Aushilfe führt deinen Betrieb mit halbem Gewinn."), JailDays));
	GEngine->AddOnScreenDebugMessage(3, 0.f, FColor::White, bCot ? TEXT("E: schlafen (ein Tag vergeht)") : bTable ? TEXT("E: Wäsche falten (+20 Euro)") : bMate ? TEXT("E: mit dem Zellennachbarn reden") : bBars ? TEXT("E: freikaufen (2.000 Euro)") : TEXT(""));
	if (!PC->WasInputKeyJustPressed(EKeys::E))
	{
		return;
	}
	bool bFree = false;
	if (bCot)
	{
		--JailDays;
		bJailWorked = false;
		Account += 450;
		bFree = JailDays <= 0;
		Tell(TEXT("Eine Nacht weniger. Deine Aushilfe bringt 450 Euro."), FColor::Green);
	}
	else if (bTable)
	{
		if (!bJailWorked)
		{
			bJailWorked = true;
			Account += 20;
			Tell(TEXT("Alles gefaltet. 20 Euro Taschengeld."), FColor::Green);
		}
		else
		{
			Tell(TEXT("Für heute ist alles gefaltet."), FColor::Yellow);
		}
	}
	else if (bMate)
	{
		const TCHAR* const Tips[] = { TEXT("Der Kranz? Der kauft heimlich Gründe hinter dem Gewerbegebiet."), TEXT("Beim Ziegler liegt mehr, als man glaubt."), TEXT("Dem Inspektor sagt man nichts. Man nickt."), TEXT("Die Wirtin weiß alles. Frag sie beim dritten Bier.") };
		Tell(FString::Printf(TEXT("Zellennachbar: %s"), Tips[JailDays % 4]), FColor::Cyan);
	}
	else if (bBars)
	{
		if (Account >= 2000)
		{
			Account -= 2000;
			bFree = true;
		}
		else
		{
			Tell(TEXT("Dafür reicht dein Konto nicht."), FColor::Red);
		}
	}
	if (bFree)
	{
		AddRuf(-5);
		SaveGame();
		EnterRoom(PC, Bus);
		Tell(TEXT("Du bist wieder draußen. Die Stadt redet."), FColor::Green);
	}
}

FString ASTBGameMode::ErrandOption(int32 Figure) const
{
	if (ErrandFrom >= 0)
	{
		const FSTBErrand* Active = ErrandOf(ErrandFrom);
		return Active && Active->Target == Figure ? FString::Printf(TEXT("   8: Von %s ausrichten"), Figures[ErrandFrom].Name) : FString();
	}
	const bool bDone = Figure < 16 ? (ErrandDoneLow & (1 << Figure)) != 0 : (ErrandDoneHigh & (1 << (Figure - 16))) != 0;
	if (!ErrandOf(Figure) || bDone)
	{
		return FString();
	}
	return Hearts[Figure] >= 3 ? TEXT("   8: Kann ich dir helfen?") : TEXT("   (Bitte ab 3 Herzen)");
}

void ASTBGameMode::DoErrand(int32 Figure)
{
	if (ErrandFrom >= 0)
	{
		const FSTBErrand* Active = ErrandOf(ErrandFrom);
		if (!Active || Active->Target != Figure)
		{
			return;
		}
		SayTown(Figures[Figure].Happy[0]);
		const int32 Giver = ErrandFrom;
		Account += Active->Reward;
		Hearts[Giver] = 5;
		if (Giver < 16) { ErrandDoneLow |= 1 << Giver; }
		else { ErrandDoneHigh |= 1 << (Giver - 16); }
		ErrandFrom = -1;
		AddRuf(3);
		AddXP(100);
		Tell(FString::Printf(TEXT("Erledigt! %s dankt dir: %d Euro, Ruf +3, 5 Herzen."), Figures[Giver].Name, Active->Reward), FColor::Green);
	}
	else
	{
		const FSTBErrand* Wish = ErrandOf(Figure);
		const bool bDone = Figure < 16 ? (ErrandDoneLow & (1 << Figure)) != 0 : (ErrandDoneHigh & (1 << (Figure - 16))) != 0;
		if (!Wish || bDone || Hearts[Figure] < 3)
		{
			return;
		}
		ErrandFrom = Figure;
		SayTown(Wish->Text);
		Tell(FString::Printf(TEXT("Neue Bitte: rede mit %s und drück 8."), Figures[Wish->Target].Name), FColor::Green);
	}
	SaveWorld();
	SaveGame();
}
