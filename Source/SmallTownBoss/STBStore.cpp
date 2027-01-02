// Alle 18 betretbaren Läden & Dorfgebäude in Bad Radau: vollwertig individuell eingerichtet, frei begehbar & interaktiv!
#include "STBGameMode.h"
#include "STBRaum.h"
#include "STBAudio.h"
#include "STBBus.h"
#include "STBHud.h"
#include "STBLines.h"
#include "STBShapes.h"
#include "STBWalker.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/Engine.h"
#include "Engine/PointLight.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TextRenderActor.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Misc/ConfigCacheIni.h"

using namespace STBLines;

namespace
{
	enum EEffect
	{
		Nothing, Fit, Mum, Dad, Look, Scratch, Stove, Chairs, Tap,
		PayDebt, SaveDeposit, SaveWithdraw, TakeLoanSmall, TakeLoanCar, TakeLoanBuild,
		BuyModernBus, OverhaulBus, CabrioRide,
		BuyCarAuto, BuyCarVan, BuyCarTractor, BuyCarLimo,
		DonateRuf, DonateHeart, FitAndRuf, RentHouseToggle, MoveParentsHome,
		BuyCigs, BuyNewspaper, EatSnack, EatMeal, EatSpicy, BuyFridgePack, BuyChainsaw,
		StyleOutfit, StyleHair, StyleHat, StyleGlasses, StyleGender,
		PawnBuy, PawnSell, AttendMass, StartFireDispatch
	};

	struct FWare
	{
		const TCHAR* Name;
		int32 Price; // Euro
		EEffect Effect;
		const TCHAR* Note;
	};

	struct FShop
	{
		const TCHAR* Name;
		int32 Keeper;
		float DoorX;
		float DoorY;
		float ExitYaw;
		FLinearColor Color;
		int32 Count;
		FWare Wares[6];
	};

	// 0..10: Haupt-Läden (Reihenfolge wie Places[]), 11..18: alle 8 weiteren Dorfgebäude (Kirche, Gemeindeamt, Arzt, Polizei, Feuerwehr, Pfandleihe, Therme, Schule)
	const FShop Shops[] =
	{
		{ TEXT("Bäckerei Leni"), Leni, 5480.f, 5650.f, 0.f, FLinearColor(0.8f, 0.45f, 0.1f), 3, {
			{ TEXT("Kipferl & Semmel"), 2, EatSnack, TEXT("+35 Hunger & heute schneller zu Fuß") },
			{ TEXT("Häferlkaffee"), 3, Fit, TEXT("+28 Energie/Wachheit & schneller zu Fuß") },
			{ TEXT("Torte für Mama"), 18, Mum, TEXT("Mama mag dich mehr") } } },
		{ TEXT("Wirtshaus"), Hanni, 5480.f, 3250.f, 0.f, FLinearColor::White, 0, {} },
		{ TEXT("Radauer Dorfbank"), Pichler, 11620.f, 6200.f, 180.f, FLinearColor(0.02f, 0.1f, 0.4f), 6, {
			{ TEXT("Sondertilgung: 500 € zurückzahlen"), 500, PayDebt, TEXT("Restschuld direkt senken, Ruf +1") },
			{ TEXT("Große Sondertilgung: 2.500 €"), 2500, PayDebt, TEXT("oder komplette Restschuld tilgen, Ruf +3") },
			{ TEXT("Sparbuch: +1.000 € einzahlen / abheben"), 1000, SaveDeposit, TEXT("3 % Zinsen jeden Samstag (abheben per Tresor/Klick)") },
			{ TEXT("Kleinkredit: +2.500 € bar aufs Konto"), 0, TakeLoanSmall, TEXT("Schuld +2.800 € — sofort verfügbar!") },
			{ TEXT("Autokredit: +5.000 € bar aufs Konto"), 0, TakeLoanCar, TEXT("Schuld +5.600 € — perfekt fürs erste Privatauto!") },
			{ TEXT("Baukredit: +15.000 € bar aufs Konto"), 0, TakeLoanBuild, TEXT("Schuld +16.800 € — für deinen Baugrund & Hausbau!") } } },
		{ TEXT("Trafik Gerti"), Gerti, 6200.f, 7320.f, -90.f, FLinearColor(0.05f, 0.3f, 0.08f), 4, {
			{ TEXT("Zigaretten-Packerl (10 Stück)"), 8, BuyCigs, TEXT("Jederzeit mit Taste Z rauchen (mit Rauch-Effekt!)") },
			{ TEXT("Radauer Dorfbote (Dorf-Zeitung)"), 3, BuyNewspaper, TEXT("Aktuelle Schlagzeile über dich & fürs WC lesen!") },
			{ TEXT("Rubbellos"), 3, Scratch, TEXT("vielleicht gewinnst du bis 100 €") },
			{ TEXT("Große Lose, zehn Stück"), 30, Scratch, TEXT("zehnmal Glück") } } },
		{ TEXT("Salon Nicole (Charakter-Editor)"), Nicole, 3600.f, -880.f, 90.f, FLinearColor(0.6f, 0.05f, 0.3f), 6, {
			{ TEXT("Haarschnitt & Styling"), 22, Look, TEXT("Ruf +3 & 2 Tage +20 % Trinkgeld-Bonus!") },
			{ TEXT("Outfit wechseln (Alltag / Bus / Tracht / Feuerwehr / Boss)"), 0, StyleOutfit, TEXT("Live in Third-Person (V/C) sichtbar!") },
			{ TEXT("Haarfarbe wechseln"), 0, StyleHair, TEXT("Braun / Blond / Schwarz / Rotbraun / Grau") },
			{ TEXT("Kopfbedeckung (Keine / Kappe / Bauernhut / Tracht / Helm)"), 0, StyleHat, TEXT("Sofort auf deinem 3D-Charakter!") },
			{ TEXT("Sonnenbrille auf- / absetzen"), 0, StyleGlasses, TEXT("Cooler Look durch Bad Radau") },
			{ TEXT("Figur wechseln (Weiblich / Männlich)"), 0, StyleGender, TEXT("3D-Charakter sofort umstellen") } } },
		{ TEXT("Mehmets Imbiss"), Mehmet, 7350.f, 2380.f, 90.f, FLinearColor(0.7f, 0.1f, 0.02f), 2, {
			{ TEXT("Leberkässemmel"), 5, EatMeal, TEXT("+70 Hunger & heute fit") },
			{ TEXT("Scharfer Kebab mit allem"), 8, EatSpicy, TEXT("+100 % Hunger voll — aber danach bald aufs WC!") } } },
		{ TEXT("Greißlerei Alex"), Alex, 11620.f, 4100.f, 180.f, FLinearColor(0.02f, 0.25f, 0.2f), 4, {
			{ TEXT("Wocheneinkauf für deinen Kühlschrank (+6 Mahlzeiten)"), 35, BuyFridgePack, TEXT("Jederzeit daheim in deiner Küche gratis satt essen!") },
			{ TEXT("Frische Jause für unterwegs"), 6, EatMeal, TEXT("+65 Hunger & fit") },
			{ TEXT("Blumen für Mama"), 12, Mum, TEXT("Mama mag dich mehr") },
			{ TEXT("Speck für Papa"), 10, Dad, TEXT("Papa mag dich mehr") } } },
		{ TEXT("Baumarkt Walter"), Walter, 24200.f, 16860.f, -90.f, FLinearColor(0.7f, 0.3f, 0.0f), 4, {
			{ TEXT("Kettensäge & Einsatz-Werkzeug"), 320, BuyChainsaw, TEXT("Doppelter Bonus bei Feuerwehr-Baumeinsätzen!") },
			{ TEXT("Großer Herd fürs Wirtshaus"), 400, Stove, TEXT("kocht ein Drittel schneller") },
			{ TEXT("Gepolsterte Sessel"), 300, Chairs, TEXT("Gäste warten länger") },
			{ TEXT("Neuer Zapfhahn"), 250, Tap, TEXT("Zapfen geht leichter") } } },
		{ TEXT("Tankstelle Jessi"), Jessi, 19600.f, 900.f, -90.f, FLinearColor(0.02f, 0.18f, 0.5f), 2, {
			{ TEXT("Energiedrink"), 4, Fit, TEXT("+45 Schlaf/Energie & sofort schneller (+15 WC-Drang)") },
			{ TEXT("Mitternachts-Toast"), 6, EatSnack, TEXT("+45 Hunger & +20 Energie") } } },
		{ TEXT("Werkstatt"), Toni, 23200.f, 880.f, -90.f, FLinearColor::White, 0, {} },
		{ TEXT("Autohaus Mario"), Mario, 23200.f, -1240.f, 90.f, FLinearColor(0.02f, 0.25f, 0.3f), 6, {
			{ TEXT("Dorf-PKW (Privatauto zum Selberfahren)"), 2800, BuyCarAuto, TEXT("Wendig & flott durch Bad Radau, Ruf +3") },
			{ TEXT("Lieferwagen (Privat-Transporter)"), 4500, BuyCarVan, TEXT("Robust & geräumig, Ruf +4") },
			{ TEXT("Alpen-Traktor (Kult-Traktor)"), 6500, BuyCarTractor, TEXT("Wie Bauer Sepp – Dorf-Respekt +6 Ruf") },
			{ TEXT("Schwarze Chef-Limousine"), 9500, BuyCarLimo, TEXT("Wie die Bürgermeisterin – Top-Prestige, Ruf +10") },
			{ TEXT("Moderner Reisebus (14 Sitze)"), 15000, BuyModernBus, TEXT("14 Sitze, schneller, -30 % Diesel & Verschleiß") },
			{ TEXT("Generalüberholung & Rostschutz"), 800, OverhaulBus, TEXT("Bus-Zustand sofort auf 100 %, Ruf +1") } } },
		// 11..18: Neu betretbare, vollwertig eingerichtete Dorf-Gebäude!
		{ TEXT("Pfarrkirche Bad Radau"), Benedikt, 8975.f, 8680.f, -90.f, FLinearColor(0.55f, 0.08f, 0.08f), 3, {
			{ TEXT("Sonntagsmesse besuchen (jeden Samstag/Sonntag)"), 0, AttendMass, TEXT("Ruf +5, Energie voll & Dorf-Sympathie!") },
			{ TEXT("Kerze anzünden"), 5, DonateRuf, TEXT("Ruf +2, bringt inneren Frieden") },
			{ TEXT("Spende für die Kirchturm-Uhr"), 35, DonateHeart, TEXT("Ruf +4, Pfarrer Benedikt mag dich mehr") } } },
		{ TEXT("Gemeindeamt & Bauamt"), Moser, 11480.f, 7750.f, 180.f, FLinearColor(0.14f, 0.24f, 0.38f), 3, {
			{ TEXT("Dorf-Haus mieten / kündigen (85 €/Tag)"), 0, RentHouseToggle, TEXT("Sofort möbliert einziehen — eigenes Zuhause in Bad Radau!") },
			{ TEXT("Wieder im Elternhaus wohnen (kostenlos)"), 0, MoveParentsHome, TEXT("Morgens wieder bei Mama & Papa aufwachen") },
			{ TEXT("Spende für den Dorfplatz-Schmuck"), 100, DonateHeart, TEXT("Ruf +5, Bürgermeisterin Moser mag dich mehr") } } },
		{ TEXT("Ordination Dr. Amara"), Amara, 11800.f, -900.f, 90.f, FLinearColor(0.08f, 0.45f, 0.42f), 2, {
			{ TEXT("Vitamin-Aufbaukur"), 25, FitAndRuf, TEXT("Energie 100 %, heute topfit, Ruf +1") },
			{ TEXT("Gesundheits-Check"), 15, DonateHeart, TEXT("Ruf +2, Dr. Amara mag dich mehr") } } },
		{ TEXT("Polizeiwache Bad Radau"), Hubert, 10850.f, 1540.f, -90.f, FLinearColor(0.05f, 0.18f, 0.48f), 2, {
			{ TEXT("Kaffee & Krapfen für Hubert & Hannes"), 12, DonateHeart, TEXT("Ruf +2, Inspektor Hubert mag dich mehr") },
			{ TEXT("Verkehrssicherheits-Kurs"), 60, DonateRuf, TEXT("Ruf +4, Vorbild im Dorfverkehr") } } },
		{ TEXT("Feuerwehrhaus Bad Radau"), Ferdl, 13800.f, 940.f, -90.f, FLinearColor(0.68f, 0.06f, 0.05f), 3, {
			{ TEXT("Zum nächsten Feuerwehr-Einsatz ausrücken!"), 0, StartFireDispatch, TEXT("Baum, Brand, Tier oder Hochwasser mit Ferdl (+45–70 €, Ruf +4)!") },
			{ TEXT("Spende für die Freiwillige Feuerwehr"), 50, DonateHeart, TEXT("Ruf +4, Kommandant Ferdl mag dich mehr") },
			{ TEXT("Rauchmelder-Set fürs Haus"), 30, DonateRuf, TEXT("Ruf +2, vorbildlicher Brandschutz") } } },
		{ TEXT("Pfandleihe Ziegler (An- & Verkauf)"), Ziegler, 5800.f, -900.f, 90.f, FLinearColor(0.38f, 0.24f, 0.08f), 4, {
			{ TEXT("Rarität ankaufen (Tageskurs)"), 0, PawnBuy, TEXT("Günstig kaufen & an gutem Tag teurer verkaufen!") },
			{ TEXT("1 Rarität verkaufen (Tageskurs)"), 0, PawnSell, TEXT("Dein Bestand bringt heute bares Geld!") },
			{ TEXT("Goldene Kette für Mama"), 45, Mum, TEXT("Mama +1 Herz & große Freude") },
			{ TEXT("Antike Taschenuhr"), 85, DonateRuf, TEXT("Ruf +4, edles Sammlerstück") } } },
		{ TEXT("Therme Bad Radau"), Lisa, 20200.f, 8220.f, -90.f, FLinearColor(0.08f, 0.56f, 0.68f), 2, {
			{ TEXT("Thermalbad & Sauna (Tageskarte)"), 35, FitAndRuf, TEXT("Ruf +3 & heute topfit zu Fuß") },
			{ TEXT("VIP-Wellness & Massage"), 90, FitAndRuf, TEXT("Ruf +5 & maximale Erholung") } } },
		{ TEXT("Volksschule Bad Radau"), Sabine, 19600.f, 28720.f, -90.f, FLinearColor(0.68f, 0.48f, 0.10f), 2, {
			{ TEXT("Spende für neue Schulbücher"), 40, DonateHeart, TEXT("Ruf +3, Lehrerin Sabine mag dich mehr") },
			{ TEXT("Schulbus-Sicherheitstag sponsern"), 75, DonateRuf, TEXT("Ruf +5, alle Eltern sind begeistert") } } },
	};

	FVector StoreAt(int32 Which)
	{
		// die Therme (17) ist eine große Halle und steht abseits, damit sie keinen Nachbarraum schneidet
		return FVector(Which == 17 ? -12000.f : -7000.f, 9000.f + Which * 1250.f, 0.f);
	}
}

void ASTBGameMode::GetStoreHudInfo(FString& OutShopName, FString& OutKeeperName, FString& OutExtraInfo, TArray<FString>& OutItems, TArray<bool>& OutOwned) const
{
	if (Store < 0 || Store >= static_cast<int32>(UE_ARRAY_COUNT(Shops)))
	{
		return;
	}
	const FShop& Shop = Shops[Store];
	OutShopName = Shop.Name;
	OutKeeperName = Figures[Shop.Keeper].Name;
	if (Store == 2)
	{
		OutExtraInfo = FString::Printf(TEXT("Konto: %d €   |   Restschuld: %d €   |   Sparbuch: %d € (3 %%/Woche)"), Account, Debt, SavingsAccount);
	}
	else if (Store == 10)
	{
		const FString CarInfo = ActiveCarKind > 0 ? GetCarName(ActiveCarKind) : FString(TEXT("Noch keines"));
		OutExtraInfo = FString::Printf(TEXT("Konto: %d €   |   Privatauto: %s   |   Bus: %s (%d %%)"), Account, *CarInfo, bModernBus ? TEXT("Reisebus") : TEXT("Linienbus"), BusHealth);
	}
	else if (Store == 4)
	{
		OutExtraInfo = FString::Printf(TEXT("Konto: %d €   |   Dein Look: %s   |   Taste V: Third-Person!"), Account, *GetAppearanceSummary());
	}
	else if (Store == 16)
	{
		const int32 BuyP = FMath::RoundToInt(40.f * PawnRatePct / 100.f);
		const int32 SellP = FMath::RoundToInt(48.f * PawnRatePct / 100.f);
		OutExtraInfo = FString::Printf(TEXT("Konto: %d €   |   Deine Raritäten: %d   |   Tageskurs: %d %% (Ankauf %d € / Verkauf %d €)"), Account, PawnItems, PawnRatePct, BuyP, SellP);
	}
	else if (Store == 12)
	{
		OutExtraInfo = FString::Printf(TEXT("Konto: %d €   |   Aktuelles Zuhause: %s   |   Baugründe: %d/%d"), Account, *GetActiveHomeName(), OwnedPlotCount(), PlotCount);
	}
	else
	{
		OutExtraInfo = FString::Printf(TEXT("Konto: %d €   |   Tipp: Taste R um den Raum frei zu erkunden!"), Account);
	}

	for (int32 i = 0; i < Shop.Count; ++i)
	{
		const FWare& W = Shop.Wares[i];
		const int32 Bit = W.Effect == Stove ? 1 : W.Effect == Chairs ? 2 : W.Effect == Tap ? 4 : 0;
		const int32 CarKind = W.Effect == BuyCarAuto ? 1 : W.Effect == BuyCarVan ? 2 : W.Effect == BuyCarTractor ? 3 : W.Effect == BuyCarLimo ? 4 : 0;
		const bool bCarOwned = CarKind > 0 && (OwnedCars & (1 << (CarKind - 1))) != 0;
		const bool bOwned = (Bit != 0 && (Goods & Bit) != 0) || (W.Effect == BuyModernBus && bModernBus) || bCarOwned
			|| (W.Effect == RentHouseToggle && bRentedHouse) || (W.Effect == MoveParentsHome && HomeSlot == -1)
			|| (W.Effect == BuyChainsaw && bHasChainsaw);
		OutOwned.Add(bOwned);
		if (W.Effect == PawnBuy)
		{
			const int32 BuyP = FMath::RoundToInt(40.f * PawnRatePct / 100.f);
			OutItems.Add(FString::Printf(TEXT("%d   Rarität ankaufen: %d Euro  (Tageskurs %d %%, günstig < 95 %%)"), i + 1, BuyP, PawnRatePct));
		}
		else if (W.Effect == PawnSell)
		{
			const int32 SellP = FMath::RoundToInt(48.f * PawnRatePct / 100.f);
			OutItems.Add(FString::Printf(TEXT("%d   1 Rarität verkaufen: +%d Euro  (Du hast %d Stück)"), i + 1, SellP, PawnItems));
		}
		else if (W.Effect == RentHouseToggle)
		{
			OutItems.Add(bRentedHouse
				? FString::Printf(TEXT("%d   Miet-Haus Hauptstraße: GEMIETET (85 €/Tag) — Klick zum Kündigen"), i + 1)
				: FString::Printf(TEXT("%d   Miet-Haus Hauptstraße mieten: 85 €/Tag (sofort möbliert einziehen!)"), i + 1));
		}
		else if (W.Effect == MoveParentsHome)
		{
			OutItems.Add(HomeSlot == -1
				? FString::Printf(TEXT("%d   Elternhaus (Daheim)  —  AKTUELLES ZUHAUSE"), i + 1)
				: FString::Printf(TEXT("%d   Wieder bei Mama & Papa im Elternhaus wohnen (kostenlos)"), i + 1));
		}
		else if (bCarOwned)
		{
			OutItems.Add(ActiveCarKind == CarKind
				? FString::Printf(TEXT("%d   %s  —  AKTIV VOR DER TÜR"), i + 1, W.Name)
				: FString::Printf(TEXT("%d   %s  —  IM FUHRPARK (Klick zum Auswählen)"), i + 1, W.Name));
		}
		else if (bOwned)
		{
			OutItems.Add(FString::Printf(TEXT("%d   %s  —  BEREITS VORHANDEN"), i + 1, W.Name));
		}
		else if (W.Price > 0)
		{
			OutItems.Add(FString::Printf(TEXT("%d   %s:  %d Euro  (%s)"), i + 1, W.Name, W.Price, W.Note));
		}
		else
		{
			OutItems.Add(FString::Printf(TEXT("%d   %s  (%s)"), i + 1, W.Name, W.Note));
		}
	}
}

void ASTBGameMode::BuildStore(int32 Which)
{
	const FShop& Shop = Shops[Which];
	const FVector At = StoreAt(Which);
	UWorld* World = GetWorld();
	FSTBRaum Raum(At);
	auto Box = [&Raum](float X, float Y, float Z, const FVector& Size, const FLinearColor& Color)
	{
		Raum.Box(X, Y, Z, Size, Color);
	};
	auto Cyl = [&Raum](float X, float Y, float Z, const FVector& Size, const FLinearColor& Color)
	{
		Raum.Cyl(X, Y, Z, Size, Color);
	};
	// Keine schwebenden gelben 3D-Texte mitten im Raum — saubere Einblendung erscheint nur unten am Bildschirm, wenn du davorstehst!
	auto StationSign = [](float, float, float, float, const TCHAR*) {};

	const FLinearColor Wood(0.24f, 0.12f, 0.04f);
	const FLinearColor LightWood(0.55f, 0.38f, 0.18f);
	const FLinearColor White(0.86f, 0.86f, 0.84f);
	const FLinearColor Steel(0.42f, 0.45f, 0.50f);
	const FLinearColor Glass(0.42f, 0.72f, 0.88f);
	const FLinearColor Gold(0.88f, 0.68f, 0.14f);

	// Jeder Raum hat eigenen Boden, eigene Wände, Rückwand, Decke, Licht und Vorhänge
	typedef FSTBStil S;
	FSTBStil Stil;
	FLinearColor FloorCol(0.20f, 0.085f, 0.028f);
	FLinearColor WallCol(0.62f, 0.52f, 0.36f);
	FLinearColor Licht(1.f, 0.74f, 0.47f);
	float Hell = 5200.f;
	bool bPlanks = true;
	auto Fliesen = [&](const FLinearColor& A, const FLinearColor& B) { bPlanks = false; FloorCol = A; Stil.Boden2 = B; };
	switch (Which)
	{
	case 0: // Bäckerei: Terrakotta, Ziegelwand, Messinglampen
		Fliesen({ 0.30f, 0.10f, 0.045f }, { 0.42f, 0.19f, 0.08f }); WallCol = { 0.78f, 0.62f, 0.38f };
		Stil.Rueckwand = S::Ziegel; Stil.RueckFarbe = { 0.36f, 0.11f, 0.05f }; Stil.Licht = S::Haengelampen;
		Stil.Vorhang = { 0.62f, 0.36f, 0.04f }; break;
	case 2: // Bank: Marmor, Mahagoni, dunkelgrüne Wände
		Fliesen({ 0.55f, 0.53f, 0.48f }, { 0.05f, 0.09f, 0.07f }); WallCol = { 0.07f, 0.16f, 0.11f };
		Stil.Rueckwand = S::Kassetten; Stil.RueckFarbe = { 0.11f, 0.028f, 0.012f }; Stil.Vertaefelung = { 0.13f, 0.035f, 0.014f };
		Stil.bHolzdecke = false; Stil.Licht = S::Haengelampen; Stil.Schirm = { 0.02f, 0.16f, 0.07f }; Stil.Vorhang = { 0.02f, 0.09f, 0.05f }; break;
	case 3: // Trafik: dunkles Holz, Senfgelb
		FloorCol = { 0.12f, 0.05f, 0.018f }; WallCol = { 0.55f, 0.36f, 0.09f };
		Stil.Rueckwand = S::Bretter; Stil.RueckFarbe = { 0.09f, 0.04f, 0.016f }; Stil.Vertaefelung = { 0.10f, 0.045f, 0.018f };
		Stil.Licht = S::Haengelampen; Stil.Schirm = { 0.04f, 0.14f, 0.06f }; Stil.Vorhang = { 0.05f, 0.14f, 0.05f }; Hell = 4200.f; break;
	case 4: // Salon: rosa Streifentapete, helle Fliesen, weiße Vertäfelung
		Fliesen({ 0.70f, 0.66f, 0.64f }, { 0.55f, 0.18f, 0.28f }); WallCol = { 0.80f, 0.55f, 0.58f };
		Stil.Rueckwand = S::Streifen; Stil.RueckFarbe = { 0.42f, 0.14f, 0.22f }; Stil.Vertaefelung = { 0.74f, 0.70f, 0.66f };
		Stil.bHolzdecke = false; Stil.bBalken = false; Stil.Licht = S::Haengelampen; Stil.Schirm = { 0.65f, 0.28f, 0.38f };
		Stil.Vorhang = { 0.55f, 0.12f, 0.28f }; Licht = { 1.f, 0.85f, 0.8f }; break;
	case 5: // Imbiss: weiße Kacheln, Schachbrettboden
		Fliesen({ 0.70f, 0.68f, 0.62f }, { 0.35f, 0.02f, 0.015f }); WallCol = { 0.75f, 0.60f, 0.30f };
		Stil.Rueckwand = S::Kacheln; Stil.RueckFarbe = { 0.70f, 0.70f, 0.66f }; Stil.Vertaefelung = { 0.38f, 0.025f, 0.015f };
		Stil.bHolzdecke = false; Stil.bBalken = false; Stil.Licht = S::Deckenfelder; Stil.bVorhang = false; Licht = { 1.f, 0.9f, 0.75f }; break;
	case 6: // Greißlerei: helle Eiche, Mintgrün
		FloorCol = { 0.36f, 0.20f, 0.07f }; WallCol = { 0.36f, 0.56f, 0.38f };
		Stil.Rueckwand = S::Bretter; Stil.RueckFarbe = { 0.40f, 0.24f, 0.09f }; Stil.Vertaefelung = { 0.40f, 0.24f, 0.09f };
		Stil.Licht = S::Haengelampen; Stil.Schirm = { 0.55f, 0.50f, 0.36f }; Stil.Vorhang = { 0.10f, 0.28f, 0.08f }; break;
	case 7: // Baumarkt: Beton, rohe Bretter, Werkslampen
		Fliesen({ 0.17f, 0.17f, 0.17f }, { 0.21f, 0.21f, 0.20f }); WallCol = { 0.42f, 0.42f, 0.40f };
		Stil.Rueckwand = S::Bretter; Stil.RueckFarbe = { 0.34f, 0.18f, 0.06f }; Stil.Vertaefelung = { 0.55f, 0.20f, 0.012f };
		Stil.Licht = S::Haengelampen; Stil.Schirm = { 0.04f, 0.045f, 0.05f }; Stil.bVorhang = false; Licht = { 1.f, 0.86f, 0.66f }; break;
	case 8: // Tankstelle: blau-weiß
		Fliesen({ 0.62f, 0.62f, 0.60f }, { 0.04f, 0.05f, 0.07f }); WallCol = { 0.70f, 0.72f, 0.70f };
		Stil.Rueckwand = S::Kacheln; Stil.RueckFarbe = { 0.05f, 0.16f, 0.45f }; Stil.Vertaefelung = { 0.04f, 0.12f, 0.35f };
		Stil.bHolzdecke = false; Stil.bBalken = false; Stil.Licht = S::Deckenfelder; Stil.bVorhang = false; Licht = { 0.92f, 0.95f, 1.f }; break;
	case 10: // Autohaus: dunkler Glanzboden, Nussholz
		Fliesen({ 0.05f, 0.055f, 0.065f }, { 0.09f, 0.095f, 0.11f }); WallCol = { 0.72f, 0.72f, 0.72f };
		Stil.Rueckwand = S::Kassetten; Stil.RueckFarbe = { 0.16f, 0.07f, 0.025f }; Stil.Vertaefelung = { 0.16f, 0.07f, 0.025f };
		Stil.bHolzdecke = false; Stil.bBalken = false; Stil.Licht = S::Deckenfelder; Stil.bVorhang = false; Licht = { 1.f, 0.93f, 0.85f }; break;
	case 11: // Kirche: Steinboden, Kalkweiß, Kerzen
		Fliesen({ 0.26f, 0.23f, 0.19f }, { 0.32f, 0.29f, 0.24f }); Stil.bSteinboden = true; WallCol = { 0.82f, 0.78f, 0.66f };
		Stil.RueckFarbe = { 0.34f, 0.29f, 0.21f }; Stil.bHolzdecke = false; Stil.bVorhang = false; Hell = 4300.f; break;
	case 12: // Gemeindeamt: Parkett, Salbeigrün, Holzkassetten
		FloorCol = { 0.28f, 0.14f, 0.045f }; WallCol = { 0.38f, 0.46f, 0.32f };
		Stil.Rueckwand = S::Kassetten; Stil.RueckFarbe = { 0.24f, 0.11f, 0.035f }; Stil.Licht = S::Haengelampen; Stil.Schirm = { 0.62f, 0.55f, 0.40f }; break;
	case 13: // Ordination: weiß und mint
		Fliesen({ 0.62f, 0.68f, 0.66f }, { 0.34f, 0.52f, 0.48f }); WallCol = { 0.78f, 0.82f, 0.80f };
		Stil.Rueckwand = S::Kacheln; Stil.RueckFarbe = { 0.42f, 0.66f, 0.60f }; Stil.Vertaefelung = { 0.70f, 0.72f, 0.70f };
		Stil.bHolzdecke = false; Stil.bBalken = false; Stil.Licht = S::Deckenfelder; Stil.Vorhang = { 0.08f, 0.38f, 0.32f }; Licht = { 0.95f, 0.97f, 1.f }; break;
	case 14: // Polizei: graublau, graue Ziegel
		Fliesen({ 0.12f, 0.13f, 0.15f }, { 0.16f, 0.17f, 0.20f }); WallCol = { 0.30f, 0.38f, 0.50f };
		Stil.Rueckwand = S::Ziegel; Stil.RueckFarbe = { 0.28f, 0.29f, 0.31f }; Stil.Vertaefelung = { 0.04f, 0.09f, 0.22f };
		Stil.Licht = S::Haengelampen; Stil.Schirm = { 0.03f, 0.07f, 0.18f }; Stil.bVorhang = false; Licht = { 0.96f, 0.92f, 0.85f }; break;
	case 15: // Feuerwehr: Ziegel, rot
		Fliesen({ 0.15f, 0.14f, 0.13f }, { 0.19f, 0.18f, 0.17f }); WallCol = { 0.72f, 0.68f, 0.60f };
		Stil.Rueckwand = S::Ziegel; Stil.RueckFarbe = { 0.32f, 0.075f, 0.035f }; Stil.Vertaefelung = { 0.40f, 0.02f, 0.012f };
		Stil.Licht = S::Haengelampen; Stil.Schirm = { 0.45f, 0.02f, 0.012f }; Stil.bVorhang = false; break;
	case 16: // Pfandleihe: violette Tapete, schummrig
		FloorCol = { 0.07f, 0.028f, 0.012f }; WallCol = { 0.20f, 0.09f, 0.13f };
		Stil.Rueckwand = S::Streifen; Stil.RueckFarbe = { 0.09f, 0.022f, 0.07f }; Stil.Vertaefelung = { 0.08f, 0.032f, 0.012f };
		Stil.Vorhang = { 0.12f, 0.02f, 0.14f }; Licht = { 1.f, 0.6f, 0.3f }; Hell = 3200.f; break;
	case 17: // Therme
		Fliesen({ 0.41f, 0.46f, 0.47f }, { 0.48f, 0.55f, 0.56f }); WallCol = { 0.64f, 0.72f, 0.74f };
		Stil.Rueckwand = S::Kacheln; Stil.RueckFarbe = { 0.30f, 0.60f, 0.66f }; Stil.bHolzdecke = true; Stil.Licht = S::Deckenfelder; Licht = { 0.85f, 0.96f, 1.f }; break;
	case 18: // Schule: sonnengelb, Dielen
		FloorCol = { 0.30f, 0.17f, 0.06f }; WallCol = { 0.80f, 0.60f, 0.20f };
		Stil.Rueckwand = S::Bretter; Stil.RueckFarbe = { 0.46f, 0.30f, 0.12f }; Stil.bHolzdecke = false; Stil.Licht = S::Haengelampen;
		Stil.Schirm = { 0.75f, 0.72f, 0.62f }; Stil.Vorhang = { 0.05f, 0.20f, 0.45f }; Licht = { 1.f, 0.88f, 0.68f }; break;
	}

	// Die Therme ist eine große Halle, alle anderen Räume sind gleich groß
	const float HalbX = Which == 17 ? 1300.f : 425.f, HalbY = Which == 17 ? 1000.f : 375.f;
	Raum.Shell(-HalbX, HalbX, HalbY, Which == 17 ? 560.f : 340.f, FloorCol, WallCol, bPlanks, Stil);
	// Deckenbeleuchtung (echtes PointLight!)
	if (APointLight* Lamp = World->SpawnActor<APointLight>(At + FVector(20.f, 0.f, 240.f), FRotator::ZeroRotator))
	{
		Lamp->PointLightComponent->SetMobility(EComponentMobility::Movable);
		Lamp->PointLightComponent->SetIntensity(Hell);
		Lamp->PointLightComponent->SetAttenuationRadius(1250.f);
		Lamp->PointLightComponent->SetLightColor(Licht);
		Lamp->PointLightComponent->SetCastShadows(true);
	}
	// Gemeinsame Deko: Uhr, Bilder, Pflanzen, Teppich vor der Tür
	if (Which != 17)
	{
		if (Which != 2) { Raum.Clock(FVector(414.f, -150.f, 262.f), 180.f); } // die Bank hat ihre eigene große Uhr
		Raum.Picture(FVector(-414.f, -230.f, 185.f), 0.f, 110.f, 80.f, FLinearColor(0.30f, 0.52f, 0.72f));
		Raum.Picture(FVector(-414.f, 230.f, 185.f), 0.f, 110.f, 80.f, FLinearColor(0.72f, 0.50f, 0.24f));
		Raum.Plant(-375.f, -320.f);
		Raum.Plant(-375.f, 320.f);
		Raum.Rug(-300.f, 0.f, 150.f, 230.f, FLinearColor(0.28f, 0.02f, 0.015f));
	}
	switch (Which)
	{
	case 0: // Bäckerei: Brotregale, Körbe, Mehlsäcke
		Raum.Shelf(FVector(392.f, -250.f, 0.f), 180.f, 180.f, 250.f, FSTBRaum::Brote, 1);
		Raum.Shelf(FVector(392.f, 250.f, 0.f), 180.f, 180.f, 250.f, FSTBRaum::Brote, 2);
		Raum.Shelf(FVector(-290.f, 342.f, 0.f), -90.f, 170.f, 100.f, FSTBRaum::Glaeser, 3);
		for (int32 i = 0; i < 3; ++i) { Raum.In(TEXT("Stoff"), FLinearColor(0.55f, 0.46f, 0.30f), 0.95f).Blob(FVector(340.f - i * 58.f, 320.f, 34.f), FVector(28, 30, 36)); }
		for (int32 i = 0; i < 2; ++i) { Raum.Chair(-140.f, -175.f - i * 130.f, i ? 90.f : -90.f, FLinearColor(0.30f, 0.02f, 0.015f)); }
		break;
	case 2: // Bank: Absperrband, Wartestühle, Aktenregale
		for (int32 i = 0; i < 3; ++i) { Raum.Chair(-250.f + i * 90.f, 320.f, -90.f, FLinearColor(0.04f, 0.10f, 0.28f)); }
		Raum.Shelf(FVector(392.f, -250.f, 0.f), 180.f, 180.f, 240.f, FSTBRaum::Buecher, 4);
		for (const float Y : { -130.f, 130.f })
		{
			Raum.In(TEXT("Putz"), FLinearColor(0.45f, 0.27f, 0.06f), 0.25f).Lathe(FVector(20.f, Y, 3.f), { {0, 0}, {20, 0}, {20, 5}, {4, 9}, {4, 96}, {8, 102}, {0, 108} });
		}
		Raum.In(TEXT("Stoff"), FLinearColor(0.35f, 0.02f, 0.015f), 0.9f).Tube({ { 20.f, -130.f, 100.f }, { 20.f, 0.f, 74.f }, { 20.f, 130.f, 100.f } }, 5.f);
		break;
	case 3: // Trafik: Zigaretten, Zuckerlgläser, Zeitschriften
		Raum.Shelf(FVector(392.f, -250.f, 0.f), 180.f, 180.f, 250.f, FSTBRaum::Schachteln, 5);
		Raum.Shelf(FVector(392.f, 250.f, 0.f), 180.f, 180.f, 250.f, FSTBRaum::Schachteln, 6);
		Raum.Shelf(FVector(-290.f, -342.f, 0.f), 90.f, 170.f, 105.f, FSTBRaum::Buecher, 7);
		for (int32 i = 0; i < 4; ++i) { Raum.In(TEXT("Putz"), i % 2 ? FLinearColor(0.75f, 0.2f, 0.3f) : FLinearColor(0.8f, 0.55f, 0.05f), 0.08f).Lathe(FVector(150.f, -140.f + i * 38.f, 104.f), { {0, 0}, {12, 1}, {13, 20}, {8, 26}, {0, 27} }, 12); }
		break;
	case 4: // Salon: Pflegeflaschen, Handtücher, Trockenhaube
		Raum.Shelf(FVector(392.f, 0.f, 0.f), 180.f, 190.f, 200.f, FSTBRaum::Flaschen, 8);
		for (int32 i = 0; i < 4; ++i) { Raum.In(TEXT("Stoff"), i % 2 ? FLinearColor(0.70f, 0.66f, 0.62f) : FLinearColor(0.55f, 0.12f, 0.28f), 0.95f).RoundBox(FVector(150.f, -110.f, 110.f + i * 9.f), FVector(48, 60, 9), 4.f); }
		Raum.Chair(-200.f, 310.f, -90.f, FLinearColor(0.45f, 0.06f, 0.20f));
		Raum.In(TEXT("Putz"), FLinearColor(0.55f, 0.57f, 0.60f), 0.2f).Lathe(FVector(-200.f, 318.f, 132.f), { {21, 0}, {25, 3}, {24, 16}, {19, 28}, {9, 35}, {0, 37} }, 24);
		Raum.In(TEXT("Putz"), FLinearColor(0.45f, 0.06f, 0.20f), 0.3f).Lathe(FVector(-200.f, 318.f, 130.f), { {22, 0}, {27, 2}, {25, 6}, {22, 4} }, 24);
		Raum.In(TEXT("Putz"), FLinearColor(0.2f, 0.2f, 0.22f), 0.3f).Tube({ { -200.f, 362.f, 10.f }, { -200.f, 362.f, 150.f }, { -200.f, 335.f, 165.f } }, 4.f);
		break;
	case 5: // Imbiss: Getränke, Soßen, Speisetafel, Hocker
		Raum.Shelf(FVector(392.f, -250.f, 0.f), 180.f, 180.f, 240.f, FSTBRaum::Flaschen, 9);
		Raum.Shelf(FVector(392.f, 260.f, 0.f), 180.f, 150.f, 240.f, FSTBRaum::Dosen, 10);
		Raum.Picture(FVector(414.f, 20.f, 240.f), 180.f, 170.f, 90.f, FLinearColor(0.02f, 0.03f, 0.025f));
		for (int32 i = 0; i < 3; ++i) { Raum.In(TEXT("Putz"), i == 0 ? FLinearColor(0.6f, 0.03f, 0.02f) : i == 1 ? FLinearColor(0.75f, 0.55f, 0.03f) : FLinearColor(0.7f, 0.68f, 0.6f), 0.2f).Lathe(FVector(146.f, 80.f + i * 22.f, 113.f), { {0, 0}, {8, 0}, {8, 20}, {3, 26}, {2, 32}, {0, 32} }, 10); }
		for (const float Y : { -220.f, 220.f }) { Raum.Chair(-215.f, Y, 0.f, FLinearColor(0.55f, 0.06f, 0.03f)); Raum.Chair(-65.f, Y, 180.f, FLinearColor(0.55f, 0.06f, 0.03f)); }
		break;
	case 6: // Greißlerei: volle Regale und Obstkisten
		Raum.Shelf(FVector(392.f, -250.f, 0.f), 180.f, 190.f, 250.f, FSTBRaum::Glaeser, 11);
		Raum.Shelf(FVector(392.f, 250.f, 0.f), 180.f, 190.f, 250.f, FSTBRaum::Dosen, 12);
		Raum.Shelf(FVector(-290.f, -342.f, 0.f), 90.f, 170.f, 180.f, FSTBRaum::Flaschen, 13);
		Raum.Crate(40.f, 150.f, 4.f, FLinearColor(0.55f, 0.02f, 0.01f));
		Raum.Crate(40.f, 80.f, 4.f, FLinearColor(0.35f, 0.45f, 0.03f));
		Raum.Crate(40.f, 115.f, 34.f, FLinearColor(0.75f, 0.28f, 0.01f));
		break;
	case 7: // Baumarkt: Werkzeugwand, Kisten, Farbdosen
		Raum.Shelf(FVector(-290.f, 342.f, 0.f), -90.f, 170.f, 230.f, FSTBRaum::Dosen, 14);
		Raum.Shelf(FVector(-140.f, 342.f, 0.f), -90.f, 110.f, 128.f, FSTBRaum::Schachteln, 15);
		for (int32 i = 0; i < 7; ++i)
		{
			const float Y = -240.f + i * 80.f;
			Raum.In(TEXT("Maserung"), FLinearColor(0.30f, 0.14f, 0.04f)).Tube({ { 352.f, Y, 130.f }, { 352.f, Y, 205.f } }, 5.f);
			Raum.In(TEXT("Putz"), FLinearColor(0.20f, 0.22f, 0.25f), 0.25f).RoundBox(FVector(352.f, Y, 212.f), FVector(10, i % 2 ? 40 : 24, i % 2 ? 12 : 26), 3.f);
		}
		break;
	case 8: // Tankstelle: Getränke und Knabberzeug
		Raum.Shelf(FVector(-290.f, 342.f, 0.f), -90.f, 170.f, 170.f, FSTBRaum::Schachteln, 16);
		Raum.Shelf(FVector(-100.f, -342.f, 0.f), 90.f, 190.f, 110.f, FSTBRaum::Flaschen, 17);
		Raum.Shelf(FVector(60.f, 342.f, 0.f), -90.f, 160.f, 110.f, FSTBRaum::Dosen, 18);
		break;
	case 10: // Autohaus: Reifenstapel, Sessel, Prospekte
		for (int32 i = 0; i < 4; ++i)
		{
			TArray<FVector> Reifen;
			for (int32 k = 0; k <= 20; ++k) { Reifen.Add(FVector(330.f + FMath::Cos(k * PI / 10.f) * 32.f, 300.f + FMath::Sin(k * PI / 10.f) * 32.f, 16.f + i * 26.f)); }
			Raum.In(TEXT("Putz"), FLinearColor(0.012f, 0.012f, 0.012f), 0.6f).Tube(Reifen, 13.f);
		}
		Raum.Shelf(FVector(-200.f, 342.f, 0.f), -90.f, 150.f, 150.f, FSTBRaum::Buecher, 19);
		Raum.Chair(190.f, -220.f, 0.f, FLinearColor(0.04f, 0.14f, 0.22f));
		break;
	case 11: // Kirche: Rückenlehnen, Kerzen, Blumen, bunte Fenster
		for (int32 r = 0; r < 3; ++r)
		{
			for (const float Y : { -210.f, 210.f }) { Raum.Box(-262.f + r * 135.f, Y, 72.f, FVector(10, 220, 66), FLinearColor(0.20f, 0.085f, 0.028f)); }
		}
		for (const float Y : { -95.f, -70.f, 70.f, 95.f })
		{
			Raum.In(TEXT("Putz"), FLinearColor(0.85f, 0.74f, 0.50f), 0.5f).Lathe(FVector(290.f, Y, 120.f), { {0, 0}, {5, 0}, {5, 34}, {0, 35} }, 10);
			Raum.In(TEXT("Putz"), FLinearColor(1.f, 0.5f, 0.08f), 0.4f, 6.f).Blob(FVector(290.f, Y, 161.f), FVector(3, 3, 7));
		}
		for (const float Y : { -165.f, 165.f }) { Raum.Plant(330.f, Y); }
		for (int32 i = 0; i < 6; ++i)
		{
			const FLinearColor Bunt[3] = { { 0.5f, 0.03f, 0.02f }, { 0.05f, 0.12f, 0.6f }, { 0.75f, 0.5f, 0.03f } };
			const float WY = i < 3 ? -260.f + i * 45.f : 170.f + (i - 3) * 45.f; Raum.In(TEXT("Maserung"), FLinearColor(0.085f, 0.033f, 0.012f)).RoundBox(FVector(417.f, WY, 220.f), FVector(6, 40, 132), 2.f); for (int32 k = 0; k < 4; ++k) { Raum.In(TEXT("Putz"), Bunt[(i + k) % 3], 0.15f, 0.8f).RoundBox(FVector(413.f, WY, 178.f + k * 28.f), FVector(4, 28, 25), 1.5f); }
		}
		break;
	case 12: // Gemeindeamt
		Raum.Shelf(FVector(-290.f, -342.f, 0.f), 90.f, 170.f, 230.f, FSTBRaum::Buecher, 20);
		Raum.Shelf(FVector(-110.f, -342.f, 0.f), 90.f, 170.f, 128.f, FSTBRaum::Buecher, 21);
		for (int32 i = 0; i < 2; ++i) { Raum.Chair(40.f, -60.f + i * 120.f, 0.f, FLinearColor(0.04f, 0.10f, 0.28f)); }
		break;
	case 13: // Ordination
		Raum.Shelf(FVector(392.f, -250.f, 0.f), 180.f, 180.f, 220.f, FSTBRaum::Flaschen, 22);
		Raum.Picture(FVector(414.f, 250.f, 200.f), 180.f, 90.f, 120.f, FLinearColor(0.75f, 0.74f, 0.70f));
		for (int32 i = 0; i < 3; ++i) { Raum.Chair(-280.f + i * 80.f, -320.f, 90.f, FLinearColor(0.04f, 0.30f, 0.28f)); }
		break;
	case 14: // Polizeiwache
		Raum.Shelf(FVector(-290.f, -342.f, 0.f), 90.f, 170.f, 220.f, FSTBRaum::Buecher, 23);
		Raum.Picture(FVector(414.f, -60.f, 200.f), 180.f, 70.f, 90.f, FLinearColor(0.70f, 0.62f, 0.45f));
		Raum.Picture(FVector(414.f, 50.f, 200.f), 180.f, 70.f, 90.f, FLinearColor(0.70f, 0.62f, 0.45f));
		Raum.Chair(40.f, -110.f, 0.f, FLinearColor(0.04f, 0.10f, 0.28f));
		break;
	case 15: // Feuerwehr: Schlauchrollen und Feuerlöscher
		for (const float X : { -352.f, -270.f })
		{
			for (const float Rad : { 38.f, 26.f, 14.f })
			{
				TArray<FVector> Rolle;
				for (int32 k = 0; k <= 20; ++k) { Rolle.Add(FVector(X + FMath::Cos(k * PI / 10.f) * Rad, -358.f, 160.f + FMath::Sin(k * PI / 10.f) * Rad)); }
				Raum.In(TEXT("Stoff"), FLinearColor(0.60f, 0.45f, 0.20f), 0.9f).Tube(Rolle, 6.f);
			}
		}
		for (int32 i = 0; i < 3; ++i) { Raum.In(TEXT("Putz"), FLinearColor(0.55f, 0.015f, 0.01f), 0.2f).Lathe(FVector(40.f + i * 40.f, 345.f, 4.f), { {0, 0}, {14, 0}, {15, 55}, {8, 66}, {4, 70}, {4, 76}, {0, 76} }, 12); }
		for (int32 i = 0; i < 2; ++i) { Raum.Chair(-130.f, 165.f + i * 150.f, i ? -90.f : 90.f, FLinearColor(0.30f, 0.02f, 0.015f)); }
		break;
	case 16: // Pfandleihe: Vasen, Bücher, Krimskrams
		Raum.Shelf(FVector(392.f, -250.f, 0.f), 180.f, 190.f, 250.f, FSTBRaum::Vasen, 24);
		Raum.Shelf(FVector(392.f, 250.f, 0.f), 180.f, 190.f, 250.f, FSTBRaum::Vasen, 25);
		Raum.Shelf(FVector(-290.f, 342.f, 0.f), -90.f, 170.f, 200.f, FSTBRaum::Buecher, 26);
		Raum.Shelf(FVector(-100.f, -342.f, 0.f), 90.f, 190.f, 110.f, FSTBRaum::Glaeser, 27);
		break;
	case 18: // Schule: Stühle, Bücher, Globus
		for (int32 r = 0; r < 2; ++r) { for (int32 c = 0; c < 3; ++c) { if (r != 0 || c == 1) { Raum.Chair(-240.f + r * 140.f, -210.f + c * 210.f, 0.f, FLinearColor(0.04f, 0.14f, 0.28f)); } } }
		Raum.Shelf(FVector(-290.f, -342.f, 0.f), 90.f, 170.f, 190.f, FSTBRaum::Buecher, 28);
		Raum.In(TEXT("Putz"), FLinearColor(0.04f, 0.20f, 0.45f), 0.2f).Blob(FVector(210.f, 60.f, 122.f), FVector(22, 22, 22));
		break;
	}

	// Individuelle thematische Einrichtung für JEDES einzelne Dorfgebäude!
	const FLinearColor Oben = FLinearColor(0.42f, 0.19f, 0.05f);   // Deckplatte
	const FLinearColor Leinen(0.72f, 0.66f, 0.52f);
	const FLinearColor Rot(0.35f, 0.02f, 0.015f);
	const FLinearColor Blau(0.03f, 0.10f, 0.28f);
	const FLinearColor Gruen(0.03f, 0.16f, 0.06f);
	if (Which == 0) // BÄCKEREI LENI: Theke mit Torten, gemauerter Backofen
	{
		Raum.Counter(150, 0, 420, Rot);
		for (int32 i = 0; i < 6; ++i)
		{
			const float Y = -165.f + i * 66.f;
			Raum.In(TEXT("Putz"), Leinen, 0.2f).Lathe(FVector(145, Y, 107), { {0, 0}, {24, 0}, {28, 3}, {0, 2} }, 16);
			if (i % 2 == 0)
			{
				Raum.In(TEXT("Putz"), FLinearColor(0.30f, 0.10f, 0.02f), 0.6f).Lathe(FVector(145, Y, 110), { {0, 0}, {21, 0}, {21, 16}, {18, 20}, {0, 20} }, 16);
				Raum.In(TEXT("Putz"), Leinen, 0.4f).Lathe(FVector(145, Y, 129), { {0, 0}, {18, 0}, {0, 5} }, 16);
				Raum.In(TEXT("Putz"), Rot, 0.2f).Blob(FVector(145, Y, 137), FVector(5, 5, 5));
			}
			else
			{
				for (int32 k = 0; k < 3; ++k) { Raum.In(TEXT("Putz"), FLinearColor(0.50f, 0.24f, 0.05f), 0.7f).Blob(FVector(132.f + k * 13.f, Y + (k % 2 ? 9.f : -7.f), 117), FVector(11, 13, 9)); }
			}
		}
		// Backofen aus Stein mit Glut
		for (int32 i = 0; i < 24; ++i)
		{
			const int32 Reihe = i / 6;
			Raum.In(TEXT("Stein"), FLinearColor(0.30f, 0.10f, 0.04f) * (0.8f + (i % 3) * 0.2f), 0.85f).RoundBox(FVector(390, -175.f + (i % 6) * 40.f + (Reihe % 2) * 12.f, 20.f + Reihe * 40.f), FVector(60, 37, 37), 7.f);
		}
		Raum.In(TEXT("Stein"), FLinearColor(0.20f, 0.07f, 0.03f), 0.85f).Blob(FVector(392, -65, 162), FVector(34, 130, 46));
		Raum.In(TEXT("Putz"), FLinearColor(0.012f, 0.008f, 0.006f), 0.9f).Blob(FVector(360, -65, 92), FVector(6, 52, 38));
		Raum.In(TEXT("Putz"), FLinearColor(1.f, 0.30f, 0.03f), 0.5f, 5.f).Blob(FVector(356, -65, 74), FVector(5, 38, 12));
		Raum.Table(-140, -240, 46, 96);
	}
	else if (Which == 2) // DORFBANK: Schalter mit Messinggitter, Tresor, Sofa
	{
		Raum.Counter(150, 0, 480, Blau);
		for (float Y = -230.f; Y <= 231.f; Y += 23.f)
		{
			if (FMath::Abs(Y) > 55.f) { Raum.In(TEXT("Putz"), FLinearColor(0.45f, 0.27f, 0.06f), 0.25f).Tube({ { 150.f, Y, 106.f }, { 150.f, Y, 186.f } }, 2.5f); }
		}
		for (const float Y : { -145.f, 145.f }) { Raum.In(TEXT("Putz"), FLinearColor(0.45f, 0.27f, 0.06f), 0.25f).RoundBox(FVector(150, Y, 190), FVector(12, 190, 9), 3.f); }
		Raum.In(TEXT("Putz"), FLinearColor(0.16f, 0.18f, 0.20f), 0.25f).RoundBox(FVector(385, 140, 122), FVector(70, 190, 238), 10.f);
		Raum.In(TEXT("Putz"), FLinearColor(0.28f, 0.31f, 0.34f), 0.2f).RoundBox(FVector(348, 140, 122), FVector(8, 156, 200), 5.f);
		TArray<FVector> Rad;
		for (int32 k = 0; k <= 16; ++k) { Rad.Add(FVector(336.f, 140.f + FMath::Cos(k * PI / 8.f) * 30.f, 130.f + FMath::Sin(k * PI / 8.f) * 30.f)); }
		Raum.In(TEXT("Putz"), FLinearColor(0.55f, 0.36f, 0.08f), 0.2f).Tube(Rad, 5.f);
		Raum.In(TEXT("Putz"), FLinearColor(0.55f, 0.36f, 0.08f), 0.2f).Tube({ { 336.f, 110.f, 130.f }, { 336.f, 170.f, 130.f } }, 4.f);
		Raum.Sofa(-160.f, -328.f, 90.f, 180.f, Blau);
	}
	else if (Which == 3) // TRAFIK GERTI: Theke, Tabakregal, Lotto-Ecke
	{
		Raum.Counter(150, 0, 380, Gruen);
		Raum.Shelf(FVector(392.f, 0.f, 0.f), 180.f, 250.f, 250.f, FSTBRaum::Schachteln, 41);
		Raum.Picture(FVector(-150.f, 362.f, 190.f), -90.f, 150.f, 90.f, FLinearColor(0.75f, 0.52f, 0.03f));
		Raum.Table(-150, 315, 34, 100);
	}
	else if (Which == 4) // SALON NICOLE: Spiegel mit Holzrahmen, Frisierstühle, Wartebank
	{
		Raum.Counter(160, 0, 300, FLinearColor(0.40f, 0.05f, 0.20f));
		for (const float SY : { -220.f, 220.f })
		{
			Raum.Box(402, SY, 170, FVector(8, 176, 196), FLinearColor(0.20f, 0.085f, 0.028f));
			Raum.In(TEXT("Putz"), FLinearColor(0.35f, 0.52f, 0.62f), 0.04f).Blob(FVector(396, SY, 170), FVector(3, 74, 92));
			Raum.Box(385, SY, 70, FVector(48, 160, 10), Oben);
			for (int32 i = 0; i < 4; ++i) { Raum.In(TEXT("Putz"), i % 2 ? FLinearColor(0.55f, 0.06f, 0.22f) : Leinen, 0.1f).Lathe(FVector(382, SY - 45.f + i * 30.f, 75), { {0, 0}, {7, 1}, {7, 18}, {3, 22}, {3, 27}, {0, 27} }, 10); }
			Raum.In(TEXT("Putz"), FLinearColor(0.25f, 0.27f, 0.30f), 0.2f).Lathe(FVector(300, SY, 3), { {0, 0}, {30, 0}, {26, 6}, {7, 10}, {7, 36}, {0, 36} });
			Raum.Chair(300, SY, 0.f, FLinearColor(0.45f, 0.06f, 0.20f));
		}
		Raum.Sofa(-150.f, -328.f, 90.f, 200.f, FLinearColor(0.45f, 0.06f, 0.20f));
	}
	else if (Which == 5) // MEHMETS IMBISS: Theke, Döner-Spieß, Grillplatte, Stehtische
	{
		Raum.Counter(150, 0, 420, Rot);
		Raum.In(TEXT("Putz"), FLinearColor(0.25f, 0.27f, 0.30f), 0.2f).Tube({ { 355.f, -80.f, 5.f }, { 355.f, -80.f, 215.f } }, 6.f);
		Raum.In(TEXT("Putz"), FLinearColor(0.30f, 0.11f, 0.025f), 0.55f).Lathe(FVector(355, -80, 85), { {0, 0}, {18, 2}, {24, 30}, {31, 78}, {28, 106}, {12, 112}, {0, 112} }, 14);
		for (int32 i = 0; i < 4; ++i) { Raum.In(TEXT("Putz"), FLinearColor(1.f, 0.28f, 0.03f), 0.5f, 3.f).RoundBox(FVector(398, -80, 105.f + i * 26.f), FVector(6, 54, 7), 2.f); }
		Raum.Box(380, 110, 45, FVector(66, 200, 88), FLinearColor(0.10f, 0.11f, 0.12f));
		for (int32 i = 0; i < 6; ++i) { Raum.In(TEXT("Putz"), FLinearColor(0.35f, 0.09f, 0.03f), 0.5f).Tube({ { 362.f, 40.f + i * 28.f, 95.f }, { 398.f, 40.f + i * 28.f, 95.f } }, 7.f); }
		for (const float TY : { -220.f, 220.f }) { Raum.Table(-140, TY, 42, 100); }
	}
	else if (Which == 6) // GREISSLEREI ALEX: Wandregale, Theke, Kühltruhe
	{
		Raum.Counter(155, -120, 260, Gruen);
		for (const float X : { -40.f, 170.f })
		{
			Raum.Shelf(FVector(X, -342.f, 0.f), 90.f, 190.f, 128.f, X < 0 ? FSTBRaum::Dosen : FSTBRaum::Glaeser, 42);
			Raum.Shelf(FVector(X, 342.f, 0.f), -90.f, 190.f, 128.f, X < 0 ? FSTBRaum::Schachteln : FSTBRaum::Brote, 43);
		}
		Raum.In(TEXT("Putz"), Leinen, 0.3f).RoundBox(FVector(-130, 160, 48), FVector(200, 95, 90), 14.f);
		Raum.In(TEXT("Putz"), FLinearColor(0.20f, 0.42f, 0.55f), 0.05f).RoundBox(FVector(-130, 160, 96), FVector(176, 74, 7), 3.f);
	}
	else if (Which == 7) // BAUMARKT WALTER: Theke, Bretterstapel, Werkzeugwand, Farbdosen
	{
		Raum.Counter(155, 0, 380, FLinearColor(0.55f, 0.22f, 0.01f));
		{
			// Bretterstapel: einzelne Bretter mit Lagerhölzern, unterschiedlich lang und schief
			FRandomStream Zufall(77);
			for (const float X : { -225.f, -120.f, -15.f }) { Raum.Box(X, -300.f, 8.f, FVector(14, 92, 12), FLinearColor(0.12f, 0.05f, 0.016f)); }
			for (int32 Lage = 0; Lage < 6; ++Lage)
			{
				for (int32 i = 0; i < 3; ++i)
				{
					const FLinearColor Ton = FLinearColor(0.46f, 0.27f, 0.09f) * (0.75f + Zufall.RandRange(0, 3) * 0.14f);
					Raum.In(TEXT("Maserung"), Ton, 0.8f).RoundBox(FVector(-120.f + Zufall.FRandRange(-14.f, 14.f), -328.f + i * 28.f + Zufall.FRandRange(-1.5f, 1.5f), 19.f + Lage * 10.f),
						FVector(270.f + Zufall.FRandRange(-20.f, 30.f), 25, 8), 2.f, FRotator(0.f, Zufall.FRandRange(-1.2f, 1.2f), 0.f));
				}
			}
		}
		Raum.Box(392, 0, 165, FVector(16, 600, 150), FLinearColor(0.20f, 0.085f, 0.028f));
		for (int32 i = 0; i < 6; ++i) { Raum.In(TEXT("Putz"), i % 2 ? FLinearColor(0.05f, 0.18f, 0.40f) : FLinearColor(0.70f, 0.45f, 0.03f), 0.2f).Lathe(FVector(-140.f + i * 55.f, 295, 3), { {0, 0}, {18, 0}, {18, 42}, {20, 44}, {20, 48}, {0, 48} }, 14); }
	}
	else if (Which == 8) // TANKSTELLE JESSI: Theke, Kühlschränke, Kaffeebar
	{
		Raum.Counter(155, 0, 380, Blau);
		for (int32 i = 0; i < 4; ++i)
		{
			Raum.Shelf(FVector(392.f, -225.f + i * 150.f, 0.f), 180.f, 130.f, 225.f, FSTBRaum::Flaschen, 44 + i);
		}
		Raum.Counter(-150, -315, 120, FLinearColor(0.10f, 0.05f, 0.02f));
		{
			const FLinearColor Black(0.03f, 0.03f, 0.035f), Chrome(0.55f, 0.57f, 0.60f), Red(0.45f, 0.02f, 0.01f);
			Raum.In(TEXT("Putz"), Black, 0.25f).RoundBox(FVector(-150, -332, 134), FVector(46, 22, 54), 4.f);  // Rückwand
			Raum.In(TEXT("Putz"), Red, 0.2f).RoundBox(FVector(-150, -316, 160), FVector(48, 52, 20), 6.f);     // Kopf
			Raum.In(TEXT("Putz"), Chrome, 0.08f).RoundBox(FVector(-150, -310, 110), FVector(46, 40, 5), 2.f);  // Tropfblech
			for (const float DX : { -10.f, 10.f })
			{
				Raum.In(TEXT("Putz"), Chrome, 0.08f).Tube({ { -150.f + DX, -304.f, 150.f }, { -150.f + DX, -304.f, 138.f } }, 3.f);
				Raum.In(TEXT("Putz"), Leinen, 0.15f).Lathe(FVector(-150.f + DX, -304.f, 112.f), { {0, 0}, {5, 0}, {7, 12}, {6, 12}, {4, 2}, {0, 2} }, 14);
				Raum.In(TEXT("Putz"), Chrome, 0.08f).Blob(FVector(-150.f + DX, -289.f, 161.f), FVector(6, 4, 6));
			}
		}
		Raum.In(TEXT("Putz"), Leinen, 0.2f).RoundBox(FVector(-210, 330, 45), FVector(60, 50, 80), 14.f);
	}
	else if (Which == 10) // AUTOHAUS MARIO: Beratungstisch und Ausstellungsauto
	{
		Raum.Box(255, -220, 76, FVector(100, 180, 8), Oben);
		for (const float Y : { -295.f, -145.f }) { Raum.Box(255, Y, 38, FVector(80, 12, 72), FLinearColor(0.085f, 0.033f, 0.012f)); }
		Raum.In(TEXT("Putz"), FLinearColor(0.06f, 0.07f, 0.09f), 0.15f).Lathe(FVector(-60, 40, 3), { {0, 0}, {184, 0}, {184, 16}, {178, 20}, {0, 20} }, 40);
		Raum.In(TEXT("Putz"), FLinearColor(0.55f, 0.36f, 0.08f), 0.2f).Lathe(FVector(-60, 40, 22), { {172, 0}, {180, 3}, {172, 6} }, 40);
		if (ASTBBus* Bus = BusRef.Get())
		{
			if (UStaticMesh* ShowCar = Bus->GetPrivateCarMesh(4) ? Bus->GetPrivateCarMesh(4) : Bus->GetPrivateCarMesh(1))
			{
				const FBoxSphereBounds B = ShowCar->GetBounds();
				const float MaxDim = FMath::Max(1.f, static_cast<float>(FMath::Max(B.BoxExtent.X, B.BoxExtent.Y) * 2.0));
				const float Sc = 310.f / MaxDim;
				const float MinZ = static_cast<float>(B.Origin.Z - B.BoxExtent.Z);
				if (AStaticMeshActor* CarA = World->SpawnActor<AStaticMeshActor>(At + FVector(-60.f, 40.f, 24.f - MinZ * Sc), FRotator(0.f, 35.f, 0.f)))
				{
					CarA->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
					CarA->GetStaticMeshComponent()->SetStaticMesh(ShowCar);
					CarA->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
					CarA->SetActorScale3D(FVector(Sc));
				}
			}
		}
	}
	else if (Which == 11) // KIRCHE: roter Läufer, Bänke, Altar, Kreuz
	{
		Raum.In(TEXT("Stoff"), Rot, 0.95f).RoundBox(FVector(0, 0, 5), FVector(740, 120, 3), 1.f);
		for (int32 r = 0; r < 3; ++r)
		{
			const float RX = -230.f + r * 135.f;
			for (const float Y : { -210.f, 210.f })
			{
				Raum.Box(RX, Y, 48, FVector(52, 220, 9), FLinearColor(0.28f, 0.125f, 0.04f));
				for (const float E : { -106.f, 106.f }) { Raum.Box(RX - 8.f, Y + E, 46, FVector(66, 12, 88), FLinearColor(0.085f, 0.033f, 0.012f)); }
			}
		}
		Raum.In(TEXT("Stein"), FLinearColor(0.36f, 0.30f, 0.22f), 0.8f).RoundBox(FVector(310, 0, 18), FVector(210, 480, 32), 6.f);
		Raum.In(TEXT("Stein"), FLinearColor(0.60f, 0.54f, 0.42f), 0.6f).RoundBox(FVector(290, 0, 74), FVector(85, 220, 80), 8.f);
		Raum.In(TEXT("Stoff"), Leinen, 0.9f).RoundBox(FVector(290, 0, 116), FVector(100, 246, 6), 2.f);
		Raum.In(TEXT("Stoff"), Rot, 0.9f).RoundBox(FVector(243, 0, 88), FVector(4, 90, 52), 1.f);
		Raum.In(TEXT("Putz"), FLinearColor(0.55f, 0.36f, 0.08f), 0.2f).RoundBox(FVector(405, 0, 225), FVector(14, 18, 130), 4.f);
		Raum.In(TEXT("Putz"), FLinearColor(0.55f, 0.36f, 0.08f), 0.2f).RoundBox(FVector(405, 0, 250), FVector(14, 85, 18), 4.f);
	}
	else if (Which == 12) // GEMEINDEAMT: Schreibtisch, Fahne, Dorfkarte, Aktenschrank
	{
		Raum.Counter(170, 0, 260, Blau);
		Raum.Picture(FVector(414.f, 30.f, 200.f), 180.f, 300.f, 150.f, FLinearColor(0.20f, 0.40f, 0.14f));
		for (int32 i = 0; i < 3; ++i) { Raum.In(TEXT("Stoff"), i == 1 ? Leinen : Rot, 0.9f).RoundBox(FVector(412, -250, 236.f - i * 30.f), FVector(6, 100, 30), 1.f); }
		Raum.Shelf(FVector(392.f, 265.f, 0.f), 180.f, 150.f, 230.f, FSTBRaum::Buecher, 45);
	}
	else if (Which == 13) // ORDINATION: Empfang, Liege, Medizinschrank
	{
		Raum.Counter(140, -140, 240, FLinearColor(0.04f, 0.30f, 0.28f));
		for (const float X : { 95.f, 265.f })
		{
			for (const float Y : { 178.f, 242.f }) { Raum.In(TEXT("Putz"), FLinearColor(0.25f, 0.27f, 0.30f), 0.2f).Tube({ { X, Y, 3.f }, { X, Y, 40.f } }, 4.f); }
		}
		Raum.In(TEXT("Stoff"), FLinearColor(0.04f, 0.32f, 0.28f), 0.7f).RoundBox(FVector(180, 210, 50), FVector(210, 84, 20), 9.f);
		Raum.In(TEXT("Stoff"), Leinen, 0.95f).RoundBox(FVector(255, 210, 66), FVector(44, 66, 14), 6.f);
		Raum.Box(390, 0, 118, FVector(44, 200, 228), Leinen);
		Raum.In(TEXT("Putz"), Rot, 0.4f).RoundBox(FVector(366, 0, 185), FVector(6, 22, 66), 2.f);
		Raum.In(TEXT("Putz"), Rot, 0.4f).RoundBox(FVector(366, 0, 185), FVector(6, 66, 22), 2.f);
	}
	else if (Which == 14) // POLIZEIWACHE: Schreibtisch, Zelle mit Gitter
	{
		Raum.Counter(150, -110, 280, Blau);
		for (int32 b = 0; b < 7; ++b) { Raum.In(TEXT("Putz"), FLinearColor(0.10f, 0.11f, 0.13f), 0.25f).Tube({ { 135.f, 135.f + b * 38.f, 3.f }, { 135.f, 135.f + b * 38.f, 260.f } }, 4.f); }
		for (const float Z : { 30.f, 250.f }) { Raum.In(TEXT("Putz"), FLinearColor(0.10f, 0.11f, 0.13f), 0.25f).Tube({ { 135.f, 130.f, Z }, { 135.f, 368.f, Z } }, 5.f); }
		Raum.Box(310, 320, 34, FVector(170, 70, 12), FLinearColor(0.28f, 0.125f, 0.04f));
		Raum.In(TEXT("Stoff"), FLinearColor(0.20f, 0.22f, 0.26f), 0.95f).RoundBox(FVector(310, 320, 48), FVector(160, 62, 14), 6.f);
		SpawnExtraCharacter(TEXT("Hannes"), At + FVector(255.f, -210.f, 0.f), 170.f, 178.f, TEXT("Idle"));
	}
	else if (Which == 15) // FEUERWEHRHAUS: Spinde, Helme, Mannschaftstisch, Einsatz-Tafel
	{
		Raum.Counter(155, -140, 260, Rot);
		for (int32 s = 0; s < 5; ++s)
		{
			const float Y = -240.f + s * 120.f;
			Raum.In(TEXT("Putz"), FLinearColor(0.38f, 0.025f, 0.018f), 0.35f).RoundBox(FVector(390, Y, 112), FVector(50, 100, 220), 6.f);
			Raum.In(TEXT("Putz"), FLinearColor(0.03f, 0.03f, 0.03f), 0.3f).RoundBox(FVector(362, Y + 30.f, 120), FVector(5, 7, 30), 2.f);
			Raum.In(TEXT("Putz"), FLinearColor(0.75f, 0.55f, 0.03f), 0.15f).Blob(FVector(388, Y, 236), FVector(24, 24, 17));
			Raum.In(TEXT("Putz"), FLinearColor(0.75f, 0.55f, 0.03f), 0.15f).Lathe(FVector(388, Y, 224), { {0, 0}, {29, 0}, {28, 4}, {0, 4} }, 16);
		}
		Raum.Box(-130, 240, 78, FVector(200, 100, 9), Oben);
		for (const float X : { -215.f, -45.f }) { for (const float Y : { 202.f, 278.f }) { Raum.Box(X, Y, 39, FVector(12, 12, 72), FLinearColor(0.085f, 0.033f, 0.012f)); } }
		Raum.Picture(FVector(-414.f, -300.f, 175.f), 0.f, 100.f, 130.f, FLinearColor(0.05f, 0.06f, 0.08f));
	}
	else if (Which == 16) // PFANDLEIHE: Theke mit Schmuck, goldgerahmtes Bild
	{
		Raum.Counter(155, 0, 400, FLinearColor(0.10f, 0.02f, 0.10f));
		for (int32 g = 0; g < 6; ++g)
		{
			Raum.In(TEXT("Stoff"), FLinearColor(0.10f, 0.01f, 0.02f), 0.95f).RoundBox(FVector(148, -150.f + g * 60.f, 110), FVector(40, 40, 8), 3.f);
			Raum.In(TEXT("Putz"), FLinearColor(0.80f, 0.55f, 0.08f), 0.15f).Blob(FVector(148, -150.f + g * 60.f, 119), FVector(11, 11, g % 2 ? 11.f : 5.f));
		}
		Raum.Picture(FVector(414.f, 0.f, 200.f), 180.f, 170.f, 110.f, FLinearColor(0.08f, 0.18f, 0.32f));
	}	else if (Which == 17) // THERME BAD RADAU: große Wellnesshalle mit Becken, Säulen, Sauna, Whirlpool, Liegen und WC
	{
		const TCHAR* MatTile = TEXT("/Game/Umgebung/M_STBTilePool.M_STBTilePool");
		const TCHAR* MatWat  = TEXT("/Game/Umgebung/M_STBBecken.M_STBBecken");
		auto Fliese = [&](const FVector& C, const FVector& Size) { STBShapes::ApplyMaterial(STBShapes::Box(World, At + C, Size, White, false), MatTile); };
		auto Wasser = [&](const FVector& C, const FVector& Size) { STBShapes::ApplyMaterial(STBShapes::Box(World, At + C, Size, FLinearColor(0.08f, 0.72f, 0.86f), false), MatWat); };
		// zusätzliche warme Lichter für die große Halle
		for (const FVector& Wo : { FVector(-650.f, -450.f, 480.f), FVector(-650.f, 450.f, 480.f), FVector(750.f, -450.f, 480.f), FVector(750.f, 450.f, 480.f) })
		{
			if (APointLight* SpaLight = World->SpawnActor<APointLight>(At + Wo, FRotator::ZeroRotator))
			{
				SpaLight->PointLightComponent->SetMobility(EComponentMobility::Movable);
				SpaLight->PointLightComponent->SetIntensity(5600.f);
				SpaLight->PointLightComponent->SetAttenuationRadius(1500.f);
				SpaLight->PointLightComponent->SetLightColor(FLinearColor(1.0f, 0.88f, 0.66f));
				SpaLight->PointLightComponent->SetCastShadows(false);
			}
		}
		// 1. Großes Schwimmbecken (14 x 10 m) mit abgerundetem Steinrand, Einstiegsstufen und Handläufen
		Fliese(FVector(150, 0, 5), FVector(1460, 1060, 8));
		Wasser(FVector(150, 0, 18), FVector(1380, 980, 24));
		for (const float Y : { -510.f, 510.f }) { Fliese(FVector(150, Y, 20), FVector(1460, 40, 34)); }
		for (const float X : { -560.f, 860.f }) { Fliese(FVector(X, 0, 20), FVector(40, 1060, 34)); }
		for (int32 i = 0; i < 14; ++i) { for (const float Y : { -510.f, 510.f }) { Raum.In(TEXT("Stein"), FLinearColor(0.62f, 0.58f, 0.50f), 0.6f).RoundBox(FVector(-528.f + i * 104.f, Y, 42), FVector(101, 54, 13), 6.f); } }
		for (int32 i = 0; i < 9; ++i) { for (const float X : { -560.f, 860.f }) { Raum.In(TEXT("Stein"), FLinearColor(0.62f, 0.58f, 0.50f), 0.6f).RoundBox(FVector(X, -428.f + i * 107.f, 42), FVector(54, 104, 13), 6.f); } }
		for (int32 st = 0; st < 3; ++st) { Fliese(FVector(-640.f + st * 26.f, 0.f, 24.f - st * 7.f), FVector(28, 220, 12)); }
		for (const float Y : { -90.f, 90.f })
		{
			Raum.In(TEXT("Putz"), Steel, 0.12f).Tube({ FVector(-622, Y, 8), FVector(-618, Y, 92), FVector(-600, Y, 110), FVector(-570, Y, 112), FVector(-530, Y, 78), FVector(-505, Y, 30) }, 4.f, 12);
		}
		// Wasserspeier aus Naturstein am hinteren Rand
		for (int32 i = 0; i < 14; ++i)
		{
			const float W = (i % 5) * 38.f - 76.f;
			Raum.In(TEXT("Stein"), FLinearColor(0.30f, 0.27f, 0.22f) * (0.8f + (i % 3) * 0.18f), 0.85f).Blob(FVector(935.f + (i % 2) * 18.f, W, 30.f + (i / 5) * 55.f), FVector(52, 44, 40), FRotator(i * 11.f, i * 37.f, i * 7.f));
		}
		for (const float W : { -30.f, 0.f, 30.f }) { Raum.In(TEXT("Putz"), FLinearColor(0.70f, 0.85f, 0.90f), 0.08f).Tube({ FVector(905, W, 152), FVector(868, W, 140), FVector(840, W, 105), FVector(826, W, 36) }, 6.f, 10); }
		// 2. Acht Säulen mit Sockel und Holzkapitell
		for (const float X : { -700.f, -140.f, 440.f, 1000.f })
		{
			for (const float Y : { -640.f, 640.f })
			{
				Raum.In(TEXT("Stein"), FLinearColor(0.50f, 0.47f, 0.41f), 0.6f).Lathe(FVector(X, Y, 0), { {0, 0}, {52, 0}, {52, 14}, {44, 20}, {44, 34}, {0, 34} }, 28);
				Raum.In(TEXT("Putz"), FLinearColor(0.62f, 0.60f, 0.54f), 0.45f).Lathe(FVector(X, Y, 34), { {0, 0}, {40, 0}, {34, 12}, {32, 180}, {29, 480}, {38, 494}, {0, 496} }, 28);
				Raum.In(TEXT("Maserung"), Wood, 0.5f).Lathe(FVector(X, Y, 528), { {0, 0}, {44, 0}, {52, 14}, {52, 26}, {0, 26} }, 28);
			}
		}
		// 3. Holzsauna aus einzelnen Brettern, mit Glastür, Dach, Ofen und Dampf
		for (int32 i = 0; i < 16; ++i)
		{
			const float X = -1188.f + i * 27.f;
			const FLinearColor Brett = LightWood * (0.75f + (i % 3) * 0.13f);
			if (i < 5 || i > 9) { Raum.In(TEXT("Maserung"), Brett, 0.6f).RoundBox(FVector(X, -828, 132), FVector(25, 12, 260), 4.f); }
		}
		for (int32 i = 0; i < 6; ++i) { Raum.In(TEXT("Maserung"), LightWood * (0.75f + (i % 3) * 0.13f), 0.6f).RoundBox(FVector(-772, -840.f - i * 27.f, 132), FVector(12, 25, 260), 4.f); }
		Raum.In(TEXT("Maserung"), Wood, 0.5f).RoundBox(FVector(-985, -910, 276), FVector(460, 190, 26), 8.f);
		Raum.In(TEXT("Maserung"), Wood * 1.3f, 0.5f).RoundBox(FVector(-985, -824, 122), FVector(122, 9, 240), 5.f);
		Raum.In(TEXT("Putz"), FLinearColor(0.10f, 0.16f, 0.18f), 0.06f).RoundBox(FVector(-985, -817, 168), FVector(62, 4, 84), 8.f);
		Raum.In(TEXT("Maserung"), Wood, 0.5f).Tube({ FVector(-940, -816, 100), FVector(-940, -816, 150) }, 5.f);
		Raum.In(TEXT("Maserung"), LightWood, 0.7f).RoundBox(FVector(-1040, -960, 45), FVector(280, 60, 16), 5.f);
		Raum.In(TEXT("Maserung"), LightWood, 0.7f).RoundBox(FVector(-1040, -982, 96), FVector(280, 34, 16), 5.f);
		Box(-1160, -890, 44, FVector(54, 54, 78), FLinearColor(0.18f, 0.18f, 0.20f));
		for (int32 i = 0; i < 7; ++i) { Raum.In(TEXT("Stein"), FLinearColor(0.35f, 0.10f, 0.04f), 0.9f).Blob(FVector(-1172.f + (i % 3) * 13.f, -900.f + (i / 3) * 13.f, 88.f), FVector(10, 10, 8)); }
		SpawnSoftPuff(At + FVector(-1150.f, -890.f, 150.f), FVector(60, 60, 54), FLinearColor(0.80f, 0.82f, 0.85f), 0.2f);
		// 4. Zwei Sprudel-Whirlpools
		for (const FVector2D& Wo : { FVector2D(1080.f, -820.f), FVector2D(660.f, -820.f) })
		{
			STBShapes::ApplyMaterial(STBShapes::Cylinder(World, At + FVector(Wo.X, Wo.Y, 26), FVector(300, 300, 52), White, false), MatTile);
			STBShapes::ApplyMaterial(STBShapes::Cylinder(World, At + FVector(Wo.X, Wo.Y, 48), FVector(256, 256, 14), FLinearColor(0.24f, 0.84f, 0.95f), false), MatWat);
			TArray<FVector> Rand;
			for (int32 k = 0; k <= 28; ++k) { Rand.Add(FVector(Wo.X + FMath::Cos(k * PI / 14.f) * 146.f, Wo.Y + FMath::Sin(k * PI / 14.f) * 146.f, 56.f)); }
			Raum.In(TEXT("Maserung"), Wood * 1.4f, 0.45f).Tube(Rand, 11.f, 12);
			for (int32 b = 0; b < 40; ++b)
			{
				const float Ang = b * 2.4f, R = 12.f + (b % 11) * 10.f;
				Raum.In(TEXT("Putz"), FLinearColor(0.85f, 0.93f, 0.95f), 0.1f).Blob(FVector(Wo.X + FMath::Cos(Ang) * R, Wo.Y + FMath::Sin(Ang) * R, 55.f), FVector(3, 3, 2) * (1.f + b % 3 * 0.5f));
			}
		}
		// 5. Liegen mit gepolsterter Auflage, schräger Lehne und Handtuchrolle, dazwischen Beistelltische
		for (int32 n = 0; n < 12; ++n)
		{
			const bool bHinten = n < 8;
			const float X = bHinten ? -640.f + n * 250.f : -420.f + (n - 8) * 250.f, Y = bHinten ? 870.f : -870.f, M = bHinten ? 1.f : -1.f;
			const FLinearColor Auflage = n % 3 == 0 ? FLinearColor(0.08f, 0.36f, 0.42f) : FLinearColor(0.74f, 0.70f, 0.62f);
			for (const float E : { -34.f, 34.f })
			{
				for (const float F : { -80.f, 70.f }) { Raum.In(TEXT("Maserung"), Wood).Tube({ FVector(X + E, Y + F * M, 0), FVector(X + E, Y + F * M, 30) }, 4.5f, 10); }
				Raum.In(TEXT("Maserung"), LightWood, 0.55f).Tube({ FVector(X + E, Y - 95.f * M, 31), FVector(X + E, Y + 45.f * M, 31), FVector(X + E, Y + 98.f * M, 70) }, 4.5f, 10);
			}
			Raum.In(TEXT("Stoff"), Auflage, 0.95f).RoundBox(FVector(X, Y - 26.f * M, 39), FVector(64, 138, 13), 6.f);
			Raum.In(TEXT("Stoff"), Auflage, 0.95f).RoundBox(FVector(X, Y + 68.f * M, 55), FVector(64, 68, 13), 6.f, FRotator(0.f, 0.f, -36.f * M));
			Raum.In(TEXT("Stoff"), FLinearColor(0.80f, 0.78f, 0.74f), 0.95f).Tube({ FVector(X - 24, Y - 78.f * M, 52), FVector(X + 24, Y - 78.f * M, 52) }, 9.f, 14);
			if (n % 2 == 0)
			{
				Raum.In(TEXT("Maserung"), Wood, 0.4f).Lathe(FVector(X + 125.f, Y + 20.f * M, 0), { {0, 0}, {22, 0}, {22, 3}, {5, 7}, {5, 48}, {30, 50}, {30, 55}, {0, 55} }, 24);
				Raum.In(TEXT("Putz"), FLinearColor(0.85f, 0.55f, 0.10f), 0.08f).Lathe(FVector(X + 125.f, Y + 20.f * M, 55), { {0, 0}, {5, 0}, {7, 16}, {0, 16} }, 14);
			}
		}
		// 6. WC als eigene Kabine in der Ecke: zwei Holzwände mit offener Tür
		for (int32 i = 0; i < 9; ++i) { Raum.In(TEXT("Maserung"), LightWood * (0.75f + (i % 3) * 0.13f), 0.6f).RoundBox(FVector(-1040, 745.f + i * 29.f, 125), FVector(12, 28, 246), 3.f); }
		for (int32 i = 0; i < 4; ++i) { Raum.In(TEXT("Maserung"), LightWood * (0.75f + (i % 3) * 0.13f), 0.6f).RoundBox(FVector(-1284.f + i * 29.f, 730, 125), FVector(28, 12, 246), 3.f); }
		Raum.In(TEXT("Maserung"), Wood, 0.5f).RoundBox(FVector(-1170, 730, 256), FVector(262, 20, 20), 5.f);
		Raum.In(TEXT("Maserung"), Wood * 1.3f, 0.5f).RoundBox(FVector(-1092, 690, 122), FVector(10, 86, 240), 4.f, FRotator(0.f, -14.f, 0.f));
		Raum.In(TEXT("Putz"), White, 0.2f).Lathe(FVector(-1190, 915, 0), { {0, 0}, {16, 0}, {14, 22}, {27, 40}, {28, 46}, {0, 46} }, 24);
		Raum.In(TEXT("Putz"), White, 0.2f).RoundBox(FVector(-1190, 960, 66), FVector(54, 22, 52), 8.f);
		// 7. Wandschmuck: große Bergbilder, Handtuchregale und Holzbänke, damit die Wände nicht kahl sind
		for (const float X : { -760.f, -260.f, 260.f, 760.f })
		{
			for (const float Seite : { -1.f, 1.f })
			{
				Raum.Picture(FVector(X, Seite * 984.f, 305.f), Seite > 0.f ? -90.f : 90.f, 190.f, 125.f, FLinearColor(0.16f, 0.36f, 0.52f));
				const float Y = Seite * 976.f;
				for (int32 g = 0; g < 3; ++g) { Raum.In(TEXT("Stein"), FLinearColor(0.20f, 0.24f, 0.28f) * (1.f + g * 0.5f), 0.9f).Blob(FVector(X - 50.f + g * 50.f, Seite * 979.f, 282.f + (g % 2) * 14.f), FVector(48, 2, 30)); }
				Raum.In(TEXT("Maserung"), Wood, 0.5f).RoundBox(FVector(X + 250.f, Y, 190), FVector(120, 34, 8), 3.f);
				for (int32 h = 0; h < 4; ++h) { Raum.In(TEXT("Stoff"), h % 2 ? FLinearColor(0.80f, 0.78f, 0.72f) : FLinearColor(0.08f, 0.36f, 0.42f), 0.95f).Tube({ FVector(X + 205.f + h * 28.f, Y - Seite * 16.f, 204), FVector(X + 205.f + h * 28.f, Y + Seite * 12.f, 204) }, 11.f, 14); }
			}
		}
		for (const float Y : { -760.f, -360.f, 360.f })
		{
			Raum.In(TEXT("Maserung"), LightWood, 0.55f).RoundBox(FVector(-1262, Y, 46), FVector(46, 210, 10), 4.f);
			for (const float E : { -88.f, 88.f }) { Raum.In(TEXT("Maserung"), Wood).Tube({ FVector(-1262, Y + E, 0), FVector(-1262, Y + E, 44) }, 5.f, 10); }
			Raum.Picture(FVector(-1285.f, Y, 250.f), 0.f, 170.f, 110.f, FLinearColor(0.62f, 0.44f, 0.22f));
		}
		for (const float X : { -840.f, -420.f, 80.f, 620.f, 1180.f }) { Raum.Plant(X, -945.f); }
		for (const float Y : { -520.f, -220.f, 220.f, 520.f }) { Raum.Plant(1240.f, Y); }
		for (const float Y : { -520.f, 240.f, 520.f }) { Raum.Plant(-1240.f, Y); }
		SpawnLyingCharacter(TEXT("fahrgast"), At + FVector(-140.f, 850.f, 47.f), FVector(0.f, -1.f, 0.f), 168.f);
	}
	else if (Which == 18) // VOLKSSCHULE: Grüne Schultafel, 6 Schulbänke + Lukas & Lina!
	{
		Box(410, 0, 180, FVector(12, 380, 150), FLinearColor(0.06f, 0.28f, 0.12f)); // Grüne Schultafel
		Raum.Counter(210, 0, 200, Gruen); // Lehrerpult
		for (int32 r = 0; r < 2; ++r)
		{
			for (int32 c = 0; c < 3; ++c)
			{
				const float BX = -180 + r * 140.f, BY = -210 + c * 210.f; // Schulbänke
				Box(BX, BY, 72, FVector(75, 130, 8), Oben);
				for (const float E : { -58.f, 58.f }) { Box(BX, BY + E, 36, FVector(60, 8, 66), FLinearColor(0.085f, 0.033f, 0.012f)); }
			}
		}
		SpawnExtraCharacter(TEXT("Schulkind"), At + FVector(-140.f, -210.f, 0.f), 0.f, 135.f, TEXT("Sit"));
		SpawnExtraCharacter(TEXT("Schulkindweiblich"), At + FVector(-140.f, 210.f, 0.f), 0.f, 132.f, TEXT("Sit"));
		StationSign(350, 0, 265, 180.f, TEXT("SCHULTAFEL\nE: Verkehrs-Unterricht (+30 €, Ruf +3)"));
	}

	{
		const FLinearColor Eisen(0.03f, 0.028f, 0.025f), Messing(0.55f, 0.36f, 0.08f), Papier(0.75f, 0.70f, 0.55f), Holz(0.28f, 0.125f, 0.04f);
		auto Putz = [&Raum](const FLinearColor& C, float R) -> FSTBShape& { return Raum.In(TEXT("Putz"), C, R); };
		auto Ring = [&](const FVector& C, float R, float Dick, const FLinearColor& Farbe)
		{
			TArray<FVector> Punkte; // Ring auf der Rückwand (Ebene Y/Z)
			for (int32 k = 0; k <= 20; ++k) { Punkte.Add(C + FVector(0.f, FMath::Cos(k * PI / 10.f) * R, FMath::Sin(k * PI / 10.f) * R)); }
			Putz(Farbe, 0.35f).Tube(Punkte, Dick);
		};
		// Girlande aus Hängeware unter einem Balken
		auto Haengt = [&](float X, float Y, const FLinearColor& Farbe, const FVector& Form)
		{
			Putz(Eisen, 0.5f).Tube({ { X, Y, 316.f }, { X, Y, 280.f } }, 1.2f);
			Putz(Farbe, 0.5f).Blob(FVector(X, Y, 280.f - Form.Z), Form);
		};
		switch (Which)
		{
		case 0: // Brezen und Ährenbüschel
			for (const float Y : { -95.f, 0.f, 95.f })
			{
				Ring(FVector(408.f, Y - 14.f, 262.f), 17.f, 6.f, { 0.30f, 0.11f, 0.02f });
				Ring(FVector(408.f, Y + 14.f, 262.f), 17.f, 6.f, { 0.30f, 0.11f, 0.02f });
			}
			for (int32 i = 0; i < 5; ++i) { Haengt(-165.f, -240.f + i * 120.f, { 0.55f, 0.38f, 0.08f }, FVector(9, 9, 22)); }
			break;
		case 2: // große Bahnhofsuhr, Banklampen auf dem Schalter
			Ring(FVector(408.f, -20.f, 250.f), 46.f, 6.f, Messing);
			Putz(Papier, 0.4f).Blob(FVector(412.f, -20.f, 250.f), FVector(4, 42, 42));
			Putz(Eisen, 0.3f).Tube({ { 406.f, -20.f, 282.f }, { 406.f, -20.f, 250.f }, { 406.f, 2.f, 250.f } }, 2.5f);
			for (const float Y : { -190.f, 190.f })
			{
				Putz(Messing, 0.25f).Tube({ { 122.f, Y, 106.f }, { 122.f, Y, 138.f } }, 2.5f);
				Putz({ 0.02f, 0.20f, 0.08f }, 0.1f).RoundBox(FVector(122.f, Y, 142.f), FVector(22, 46, 13), 6.f);
			}
			break;
		case 3: // Zeitungsleiste und Pfeifen
			for (int32 i = 0; i < 6; ++i)
			{
				
				Putz(i % 2 ? Papier : FLinearColor(0.55f, 0.08f, 0.04f), 0.8f).RoundBox(FVector(250.f + (i / 2) * 55.f, -362.f, 150.f + (i % 2) * 52.f), FVector(40, 4, 46), 1.f);
			}
			break;
		case 4: // Blumenampeln
			for (const float Y : { -280.f, 280.f })
			{
				Haengt(250.f, Y, { 0.30f, 0.09f, 0.04f }, FVector(22, 22, 16));
				for (int32 k = 0; k < 7; ++k) { Putz(k % 2 ? FLinearColor(0.05f, 0.18f, 0.04f) : FLinearColor(0.75f, 0.25f, 0.40f), 0.6f).Blob(FVector(250.f + (k % 3 - 1) * 14.f, Y + (k / 3 - 1) * 14.f, 262.f + (k % 2) * 8.f), FVector(12, 12, 10)); }
			}
			break;
		case 5: // Leuchtschild und Wimpel
			Raum.In(TEXT("Putz"), { 1.f, 0.16f, 0.03f }, 0.4f, 2.5f).Tube({ { 406.f, -70.f, 286.f }, { 406.f, 70.f, 286.f }, { 406.f, 92.f, 300.f }, { 406.f, -92.f, 300.f }, { 406.f, -70.f, 286.f } }, 3.f);
			for (int32 i = 0; i < 12; ++i) { Putz(i % 3 == 0 ? FLinearColor(0.6f, 0.03f, 0.02f) : i % 3 == 1 ? Papier : FLinearColor(0.03f, 0.22f, 0.07f), 0.7f).Lathe(FVector(-60.f, -330.f + i * 60.f, 284.f), { {0, 0}, {11, 24}, {0, 25} }, 3); }
			break;
		case 6: // Würste, Zwiebeln und Kräuter an der Decke
			for (int32 i = 0; i < 9; ++i)
			{
				const float Y = -240.f + i * 60.f;
				if (i % 3 == 0) { Haengt(95.f, Y, { 0.22f, 0.04f, 0.02f }, FVector(6, 6, 26)); }
				else if (i % 3 == 1) { Haengt(95.f, Y, { 0.48f, 0.20f, 0.05f }, FVector(12, 12, 13)); }
				else { Haengt(95.f, Y, { 0.07f, 0.16f, 0.04f }, FVector(13, 13, 20)); }
			}
			break;
		case 7: // Sägeblätter, Seilrolle, Leiter an der Wand
			for (const float Y : { -130.f, 130.f }) { Ring(FVector(352.f, Y, 270.f), 24.f, 5.f, { 0.45f, 0.47f, 0.50f }); }
			Ring(FVector(405.f, 250.f, 270.f), 30.f, 7.f, { 0.50f, 0.34f, 0.10f });
			for (const float X : { 260.f, 320.f }) { Putz({ 0.45f, 0.47f, 0.50f }, 0.3f).Tube({ { X, -364.f, 20.f }, { X, -364.f, 260.f } }, 4.f); }
			for (int32 i = 0; i < 8; ++i) { Putz({ 0.45f, 0.47f, 0.50f }, 0.3f).Tube({ { 260.f, -364.f, 40.f + i * 28.f }, { 320.f, -364.f, 40.f + i * 28.f } }, 3.f); }
			break;
		case 8: // Preistafel
			Raum.Box(408.f, 0.f, 286.f, FVector(8, 220, 50), { 0.02f, 0.025f, 0.03f });
			for (int32 i = 0; i < 3; ++i) { Raum.In(TEXT("Putz"), { 1.f, 0.55f, 0.05f }, 0.4f, 2.f).RoundBox(FVector(402.f, -70.f + i * 70.f, 286.f), FVector(3, 48, 20), 2.f); }
			break;
		case 10: // Pokale und Wimpelkette
			for (int32 i = 0; i < 3; ++i) { Putz(Messing, 0.15f).Lathe(FVector(255.f, -260.f + i * 40.f, 80.f), { {0, 0}, {12, 0}, {10, 4}, {3, 8}, {3, 20}, {13, 30}, {15, 44}, {0, 43} }, 14); }
			for (int32 i = 0; i < 14; ++i) { Putz(i % 2 ? FLinearColor(0.04f, 0.12f, 0.45f) : FLinearColor(0.7f, 0.68f, 0.6f), 0.7f).Lathe(FVector(190.f, -350.f + i * 54.f, 292.f), { {0, 0}, {11, 24}, {0, 25} }, 3); }
			break;
		case 12: // Wappen über der Dorfkarte
			Putz({ 0.40f, 0.02f, 0.012f }, 0.4f).RoundBox(FVector(405.f, 30.f, 296.f), FVector(8, 56, 46), 14.f);
			Putz(Messing, 0.25f).Blob(FVector(400.f, 30.f, 298.f), FVector(4, 16, 14));
			break;
		case 13: // Sehtesttafel
			Raum.Box(406.f, -68.f, 240.f, FVector(6, 80, 110), Papier);
			for (int32 z = 0; z < 5; ++z) { for (int32 k = 0; k <= z; ++k) { Putz(Eisen, 0.6f).RoundBox(FVector(402.f, -68.f + (k - z * 0.5f) * 13.f, 280.f - z * 20.f), FVector(2, 9 - z, 12 - z), 0.5f); } }
			break;
		case 14: // Fahndungstafel und Schlüsselbrett
			Raum.Box(406.f, 190.f, 215.f, FVector(8, 190, 120), { 0.30f, 0.16f, 0.06f });
			for (int32 i = 0; i < 6; ++i) { Putz(Papier, 0.9f).RoundBox(FVector(400.f, 130.f + (i % 3) * 60.f, 245.f - (i / 3) * 58.f), FVector(2, 40, 48), 0.5f); Putz(Eisen, 0.8f).Blob(FVector(398.f, 130.f + (i % 3) * 60.f, 250.f - (i / 3) * 58.f), FVector(2, 10, 12)); }
			break;
		case 15: // Alarmglocke und Axt
			Putz(Messing, 0.2f).Blob(FVector(402.f, -300.f, 272.f), FVector(16, 30, 30));
			Raum.In(TEXT("Maserung"), Holz).Tube({ { 405.f, 270.f, 250.f }, { 405.f, 340.f, 300.f } }, 4.f);
			Putz({ 0.45f, 0.02f, 0.012f }, 0.25f).RoundBox(FVector(405.f, 340.f, 296.f), FVector(8, 34, 22), 5.f);
			break;
		case 16: // Hirschgeweih, Gitarre, Standuhr
			for (const float M : { -1.f, 1.f })
			{
				Putz({ 0.45f, 0.36f, 0.22f }, 0.6f).Tube({ { 402.f, M * 8.f, 262.f }, { 398.f, M * 42.f, 292.f }, { 400.f, M * 66.f, 320.f } }, 5.f);
				Putz({ 0.45f, 0.36f, 0.22f }, 0.6f).Tube({ { 398.f, M * 42.f, 292.f }, { 398.f, M * 34.f, 322.f } }, 4.f);
			}
			Raum.In(TEXT("Maserung"), Holz).Blob(FVector(262.f, -362.f, 170.f), FVector(28, 7, 32));
			Raum.In(TEXT("Maserung"), Holz).Blob(FVector(262.f, -362.f, 212.f), FVector(20, 7, 22));
			Raum.In(TEXT("Maserung"), { 0.085f, 0.033f, 0.012f }).Tube({ { 262.f, -362.f, 225.f }, { 262.f, -362.f, 296.f } }, 5.f);
			Raum.Box(330.f, 350.f, 110.f, FVector(48, 34, 220), { 0.085f, 0.033f, 0.012f });
			Putz(Papier, 0.4f).Blob(FVector(330.f, 332.f, 190.f), FVector(18, 3, 18));
			break;
		case 18: // Alphabet-Fries und Wimpel
			for (int32 i = 0; i < 16; ++i) { Putz(i % 4 == 0 ? FLinearColor(0.6f, 0.03f, 0.02f) : i % 4 == 1 ? FLinearColor(0.75f, 0.5f, 0.03f) : i % 4 == 2 ? FLinearColor(0.04f, 0.22f, 0.07f) : FLinearColor(0.04f, 0.12f, 0.45f), 0.8f).RoundBox(FVector(408.f, -262.f + i * 35.f, 284.f), FVector(4, 28, 34), 3.f); }
			break;
		}
	}

	Raum.Spawn(this);
	TArray<FSTBRect> Sperren = Raum.Blockers();
	if (Which == 17)
	{
		const float Ax = static_cast<float>(At.X), Ay = static_cast<float>(At.Y);
		for (const FSTBRect& R : { FSTBRect{ -1200.f, -1000.f, -760.f, -810.f }, FSTBRect{ 930.f, -970.f, 1230.f, -670.f }, FSTBRect{ 510.f, -970.f, 810.f, -670.f }, FSTBRect{ 880.f, -130.f, 1000.f, 130.f } })
		{
			Sperren.Add(FSTBRect{ Ax + R.X0, Ay + R.Y0, Ax + R.X1, Ay + R.Y1 });
		}
	}
	StoreBlocks.Add(Which, Sperren);

	// Ansprechpartner-3D-Figur im Raum platzieren
	const FVector KeeperPos = Which == 10 ? FVector(285.f, -220.f, 0.f) : Which == 17 ? FVector(1060.f, 260.f, 0.f) : FVector(265.f, 0.f, 0.f);
	SpawnPuppet(At + KeeperPos, 180.f, Shop.Keeper, false);
	if (ATextRenderActor* Label = World->SpawnActor<ATextRenderActor>(At + KeeperPos + FVector(-5.f, 0.f, 225.f), FRotator(0.f, 180.f, 0.f)))
	{
		UTextRenderComponent* Render = Label->GetTextRender();
		Render->SetText(FText::FromString(Figures[Shop.Keeper].Name));
		Render->SetWorldSize(26.f);
		Render->SetHorizontalAlignment(EHTA_Center);
		Render->SetTextRenderColor(FColor::White);
	}
}

void ASTBGameMode::EnterStore(int32 Which, APlayerController* PC, ASTBWalker* Walker)
{
	if (Which < 0 || Which >= static_cast<int32>(UE_ARRAY_COUNT(Shops)))
	{
		return;
	}
	if (!IsStoreOpen(Which))
	{
		Tell(FString::Printf(TEXT("%s ist geschlossen. Offen: %s."), Shops[Which].Name, *StoreHoursText(Which)), FColor::Yellow);
		return;
	}
	StoreChatTimer = 14.f;
	if (StoreBuilt.Num() < static_cast<int32>(UE_ARRAY_COUNT(Shops)))
	{
		StoreBuilt.Init(false, static_cast<int32>(UE_ARRAY_COUNT(Shops)));
	}
	if (!StoreBuilt[Which])
	{
		StoreBuilt[Which] = true;
		BuildStore(Which);
	}
	Store = Which;
	bStoreBrowse = true; // Standard: sofort frei im voll eingerichteten Gebäude herumlaufen & Stationen benutzen!
	bOutside = false;
	ChatWith = -1;
	const FVector At = StoreAt(Which);
	const float Ox = static_cast<float>(At.X);
	const float Oy = static_cast<float>(At.Y);
	const float Lang = Which == 17 ? 875.f : 0.f, Breit = Which == 17 ? 625.f : 0.f; // Therme: große Halle
	const TArray<FSTBRect> Floor = { FSTBRect{ Ox - 405.f - Lang, Oy - 355.f - Breit, Ox + 395.f + Lang, Oy + 355.f + Breit } };
	Walker->SetHome(Floor, StoreBlocks.FindRef(Which));
	Walker->WalkSpeed = bFit || SkillLevel[3] >= 2 ? 460.f : 380.f;
	Walker->SetActorLocationAndRotation(At + FVector(-305.f - Lang, 0.f, 90.f), FRotator::ZeroRotator);
	SetCursor(PC, false);
	Walker->bNoLook = false;

	const int32 Keeper = Shops[Which].Keeper;
	const TCHAR* Hello = StoreLine(Which, 0);
	ShowSubtitle(Keeper, Hello, 5.f);
	if (Audio && !Audio->IsSpeaking())
	{
		Audio->Say(Keeper, Hello);
	}
}

void ASTBGameMode::BuyItem(int32 Item, ASTBWalker* Walker)
{
	const FWare& Ware = Shops[Store].Wares[Item];
	const int32 Keeper = Shops[Store].Keeper;
	const int32 Id = Store * 6 + Item;
	if (BoughtDay != Day)
	{
		BoughtDay = Day;
		BoughtToday.Reset();
	}
	if (Ware.Effect == RentHouseToggle)
	{
		ToggleRentHouse();
		return;
	}
	if (Ware.Effect == MoveParentsHome)
	{
		HomeSlot = -1;
		ParkCarAtHome();
		SaveGame();
		Tell(TEXT("Du wohnst wieder im Elternhaus bei Mama & Papa!"), FColor::Green);
		return;
	}
	if (Ware.Effect == StyleOutfit || Ware.Effect == StyleHair || Ware.Effect == StyleHat || Ware.Effect == StyleGlasses || Ware.Effect == StyleGender)
	{
		if (Ware.Effect == StyleOutfit)       { CharOutfit = (CharOutfit + 1) % 5; }
		else if (Ware.Effect == StyleHair)    { CharHair = (CharHair + 1) % 5; }
		else if (Ware.Effect == StyleHat)     { CharHat = (CharHat + 1) % 5; }
		else if (Ware.Effect == StyleGlasses) { bCharGlasses = !bCharGlasses; }
		else if (Ware.Effect == StyleGender)  { bFahrerin = !bFahrerin; GConfig->SetBool(TEXT("SmallTownBoss"), TEXT("Fahrerin"), bFahrerin, GGameUserSettingsIni); }
		SyncPlayerAppearance();
		if (Walker) { Walker->SetThirdPerson(true); }
		SaveGame();
		Tell(FString::Printf(TEXT("Neuer Look aktiv: %s (Taste V/C für Ego / Third-Person!)"), *GetAppearanceSummary()), FColor::Green);
		return;
	}
	if (Ware.Effect == StartFireDispatch)
	{
		if (ActiveFireCall >= 0)
		{
			Tell(TEXT("Es läuft bereits ein Feuerwehr-Einsatz in Bad Radau — folge dem roten Blinkpunkt auf der Minimap!"), FColor::Yellow);
			return;
		}
		TriggerFireCall(FMath::RandRange(0, 3));
		return;
	}
	if (Ware.Effect == AttendMass)
	{
		if (bMassDoneToday)
		{
			Tell(TEXT("Du warst heute schon in der Messe — Pfarrer Benedikt freut sich nächste Woche wieder!"), FColor::Yellow);
			return;
		}
		bMassDoneToday = true;
		AddRuf(5);
		NeedEnergy = 100.f;
		bFit = true;
		Hearts[Benedikt] = FMath::Min(5, Hearts[Benedikt] + 1);
		LastHeadline = TEXT("VORBILDLICH: Buschef besucht feierliche Messe in Bad Radau!");
		if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("glocken"), 0.55f); }
		SaveGame();
		Tell(TEXT("Besinnliche Messe mit Pfarrer Benedikt & dem halben Dorf! (+5 Ruf, Energie 100 %, Benedikt +1 Herz)"), FColor::Green);
		return;
	}
	if (Ware.Effect == PawnBuy)
	{
		const int32 BuyP = FMath::RoundToInt(40.f * PawnRatePct / 100.f);
		if (Account < BuyP) { Tell(TEXT("Dafür reicht dein Konto nicht!"), FColor::Red); return; }
		Account -= BuyP;
		++PawnItems;
		if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("muenze"), 0.55f); }
		SaveGame();
		Tell(FString::Printf(TEXT("Rarität für %d € angekauft (Bestand: %d). Verkaufe sie an einem Tag mit hohem Kurs (>110 %%)!"), BuyP, PawnItems), FColor::Green);
		return;
	}
	if (Ware.Effect == PawnSell)
	{
		if (PawnItems <= 0) { Tell(TEXT("Du hast aktuell keine Raritäten zum Verkaufen (findest du in Schatzkisten oder kaufst sie günstig an)!"), FColor::Yellow); return; }
		const int32 SellP = FMath::RoundToInt(48.f * PawnRatePct / 100.f);
		--PawnItems;
		Account += SellP;
		if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("muenze"), 0.6f); }
		SaveGame();
		Tell(FString::Printf(TEXT("Rarität bei Ziegler verkauft: +%d € (Kurs %d %%, Rest: %d)!"), SellP, PawnRatePct, PawnItems), FColor::Green);
		return;
	}

	const int32 Bit = Ware.Effect == Stove ? 1 : Ware.Effect == Chairs ? 2 : Ware.Effect == Tap ? 4 : 0;
	const int32 Once = Ware.Effect == Look ? 100 : Ware.Effect == Mum ? 101 : Ware.Effect == Dad ? 102
		: Ware.Effect == CabrioRide ? 103 : Ware.Effect == DonateRuf ? 200 + Id : Ware.Effect == DonateHeart ? 250 + Id : Ware.Effect == FitAndRuf ? 300 + Id : -1;
	const int32 CarKind = Ware.Effect == BuyCarAuto ? 1 : Ware.Effect == BuyCarVan ? 2 : Ware.Effect == BuyCarTractor ? 3 : Ware.Effect == BuyCarLimo ? 4 : 0;
	if (CarKind > 0 && (OwnedCars & (1 << (CarKind - 1))) != 0)
	{
		ActiveCarKind = CarKind;
		ParkedCarLoc = FVector(22380.f, -680.f, 0.f);
		ParkedCarYaw = 180.f;
		RefreshParkedPrivateCar();
		SaveGame();
		Tell(FString::Printf(TEXT("Ausgewählt: Dein %s steht draußen vor Autohaus Mario bereit — einfach mit E einsteigen!"), *GetCarName(CarKind)), FColor::Green);
		return;
	}
	if ((Bit != 0 && (Goods & Bit) != 0) || (Ware.Effect == BuyModernBus && bModernBus) || (Ware.Effect == BuyChainsaw && bHasChainsaw))
	{
		Tell(TEXT("Das besitzt du bereits."), FColor::Yellow);
		return;
	}
	if (Once >= 0 && BoughtToday.IndexOfByPredicate([Once](int32 Had) { return Had == Once; }) != INDEX_NONE)
	{
		Tell(TEXT("Heute schon erledigt. Morgen wieder."), FColor::Yellow);
		return;
	}
	if (Ware.Effect == PayDebt && Debt <= 0)
	{
		Tell(TEXT("Du hast keine Schulden mehr."), FColor::Green);
		return;
	}
	if (Ware.Effect == SaveWithdraw && SavingsAccount <= 0)
	{
		Tell(TEXT("Auf deinem Sparbuch liegt aktuell kein Geld."), FColor::Yellow);
		return;
	}
	if (Ware.Effect == TakeLoanSmall || Ware.Effect == TakeLoanCar || Ware.Effect == TakeLoanBuild)
	{
		const int32 Cash = Ware.Effect == TakeLoanSmall ? 2500 : Ware.Effect == TakeLoanCar ? 5000 : 15000;
		const int32 AddDebt = Ware.Effect == TakeLoanSmall ? 2800 : Ware.Effect == TakeLoanCar ? 5600 : 16800;
		Account += Cash;
		Debt += AddDebt;
		if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("muenze"), 0.65f); }
		SaveGame();
		Tell(FString::Printf(TEXT("Radauer Dorfbank Kredit genehmigt: +%d € aufs Konto (Restschuld jetzt %d €)!"), Cash, Debt), FColor::Green);
		return;
	}

	const int32 Price = Ware.Effect == PayDebt ? FMath::Min(Ware.Price, Debt) : Ware.Price;
	if (Price > 0 && Account < Price)
	{
		Tell(TEXT("Dafür reicht dein Konto nicht."), FColor::Red);
		return;
	}
	Account -= Price;
	BoughtToday.Add(Once >= 0 ? Once : Id);
	if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("muenze"), 0.6f); }
	FString Done = Price > 0 ? FString::Printf(TEXT("Erledigt: %s (-%d Euro)"), Ware.Name, Price) : FString::Printf(TEXT("Erledigt: %s"), Ware.Name);

	switch (Ware.Effect)
	{
	case Fit:
		bFit = true;
		NeedEnergy = FMath::Min(100.f, NeedEnergy + (Price >= 4 ? 45.f : 28.f));
		NeedBladder = FMath::Min(100.f, NeedBladder + 14.f);
		Walker->WalkSpeed = 520.f;
		Walker->bFastRecovery = true;
		break;
	case EatSnack:
		bFit = true;
		NeedHunger = FMath::Min(100.f, NeedHunger + 40.f);
		NeedEnergy = FMath::Min(100.f, NeedEnergy + 18.f);
		Walker->WalkSpeed = 520.f;
		break;
	case EatMeal:
		bFit = true;
		NeedHunger = FMath::Min(100.f, NeedHunger + 72.f);
		NeedEnergy = FMath::Min(100.f, NeedEnergy + 12.f);
		Walker->WalkSpeed = 520.f;
		break;
	case EatSpicy:
		bFit = true;
		NeedHunger = 100.f;
		NeedBladder = FMath::Min(100.f, NeedBladder + 28.f);
		Walker->WalkSpeed = 530.f;
		Done = TEXT("Scharfer Kebab verputzt! Hunger 100 % voll — aber bald ein WC suchen!");
		break;
	case BuyFridgePack:
		FridgeMeals += 6;
		Done = FString::Printf(TEXT("Wocheneinkauf erledigt! Du hast jetzt %d Mahlzeiten im Kühlschrank daheim."), FridgeMeals);
		break;
	case BuyChainsaw:
		bHasChainsaw = true;
		AddRuf(2);
		Done = TEXT("Kettensäge gekauft! Bei Feuerwehr-Baumeinsätzen räumst du jetzt doppelt so stark ab!");
		break;
	case BuyCigs:
		Cigarettes += 10;
		Done = FString::Printf(TEXT("Zigaretten-Packerl gekauft! Du hast %d Stück — drück Taste Z zum Rauchen!"), Cigarettes);
		break;
	case BuyNewspaper:
		bHasNewspaper = true;
		Done = FString::Printf(TEXT("RADAUER DORFBOTE: \"%s\" (Auch perfekt zum Lesen am WC!)"), *GetDorfboteHeadline());
		break;
	case FitAndRuf:
		bFit = true;
		NeedEnergy = 100.f;
		Walker->WalkSpeed = 540.f;
		Walker->bFastRecovery = true;
		AddRuf(Price >= 80 ? 5 : Price >= 35 ? 3 : 1);
		break;
	case DonateRuf:
		AddRuf(Price >= 70 ? 5 : Price >= 50 ? 4 : 2);
		break;
	case DonateHeart:
		AddRuf(Price >= 80 ? 5 : Price >= 35 ? 4 : 2);
		Hearts[Keeper] = FMath::Min(5, Hearts[Keeper] + 1);
		break;
	case Mum:
		Hearts[Monika] = FMath::Min(5, Hearts[Monika] + 1);
		AddRuf(1);
		break;
	case Dad:
		Hearts[Josef] = FMath::Min(5, Hearts[Josef] + 1);
		break;
	case Look:
		AddRuf(Ware.Price > 30 ? 6 : 3);
		HaircutBonusDays = 2;
		Done = TEXT("Frischer Haarschnitt bei Nicole! Ruf +3 & 2 Tage lang +20 % mehr Trinkgeld!");
		break;
	case Scratch:
	{
		int32 Win = 0;
		for (int32 i = 0; i < (Ware.Price > 3 ? 10 : 1); ++i)
		{
			const float Luck = FMath::FRand();
			Win += Luck < 0.01f ? 100 : Luck < 0.06f ? 20 : Luck < 0.25f ? 3 : 0;
		}
		Account += Win;
		Done += Win > 0 ? FString::Printf(TEXT("   Gewonnen: %d Euro!"), Win) : FString(TEXT("   Niete."));
		break;
	}
	case Stove:
	case Chairs:
	case Tap:
		Goods |= Bit;
		GConfig->SetInt(*SlotSection(), TEXT("Anschaffungen"), Goods, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
		break;
	case PayDebt:
		Debt -= Price;
		AddRuf(Price >= 2500 ? 3 : 1);
		Done = FString::Printf(TEXT("Sondertilgung: -%d Euro Schulden (Restschuld: %d Euro)"), Price, Debt);
		break;
	case SaveDeposit:
		SavingsAccount += Price;
		Done = FString::Printf(TEXT("1.000 Euro aufs Sparbuch eingezahlt (Guthaben: %d Euro)"), SavingsAccount);
		break;
	case SaveWithdraw:
	{
		const int32 Out = SavingsAccount;
		Account += Out;
		SavingsAccount = 0;
		Done = FString::Printf(TEXT("Sparbuch abgehoben: +%d Euro aufs Konto"), Out);
		break;
	}
	case BuyCarAuto:
	case BuyCarVan:
	case BuyCarTractor:
	case BuyCarLimo:
	{
		const int32 BoughtKind = Ware.Effect == BuyCarAuto ? 1 : Ware.Effect == BuyCarVan ? 2 : Ware.Effect == BuyCarTractor ? 3 : 4;
		const int32 RufGain = BoughtKind == 1 ? 3 : BoughtKind == 2 ? 4 : BoughtKind == 3 ? 6 : 10;
		OwnedCars |= (1 << (BoughtKind - 1));
		ActiveCarKind = BoughtKind;
		ParkedCarLoc = FVector(22380.f, -680.f, 0.f);
		ParkedCarYaw = 180.f;
		RefreshParkedPrivateCar();
		Hearts[Mario] = FMath::Min(5, Hearts[Mario] + 1);
		AddRuf(RufGain);
		AddXP(80);
		Done = FString::Printf(TEXT("Gekauft: %s! Steht draußen vor Autohaus Mario bereit (E: einsteigen & selber fahren)!"), *GetCarName(BoughtKind));
		break;
	}
	case BuyModernBus:
		bModernBus = true;
		BusHealth = 100;
		if (ASTBBus* Bus = BusRef.Get())
		{
			Bus->SetModernBus(true);
		}
		Hearts[Mario] = FMath::Min(5, Hearts[Mario] + 1);
		AddRuf(5);
		AddXP(100);
		Done = TEXT("Moderner Reisebus (14 Sitze) gekauft! Steht bereit im Busdepot.");
		break;
	case OverhaulBus:
		BusHealth = 100;
		AddRuf(1);
		Done = TEXT("Generalüberholung abgeschlossen: Bus-Zustand 100 %!");
		break;
	case CabrioRide:
		bFit = true;
		Hearts[Mario] = FMath::Min(5, Hearts[Mario] + 1);
		AddRuf(2);
		break;
	default:
		break;
	}
	SaveGame();
	Tell(Done, FColor::Green);
	const TCHAR* Thanks = StoreLine(Store, 1);
	ShowSubtitle(Keeper, Thanks, 5.f);
	if (Audio && !Audio->IsSpeaking())
	{
		Audio->Say(Keeper, Thanks);
	}
}

void ASTBGameMode::UpdateStore(APlayerController* PC, ASTBWalker* Walker)
{
	const FShop& Shop = Shops[Store];
	if (ChatWith >= 0)
	{
		UpdateChat(PC, Walker->GetActorLocation());
		return;
	}

	const FVector Here = Walker->GetActorLocation() - StoreAt(Store);
	const bool bAtDoor = Here.X < (Store == 17 ? -1200.f : -345.f) && FMath::Abs(Here.Y) < 130.f;

	if (bStoreBrowse)
	{
		if (UpdateResting(PC, Walker))
		{
			return;
		}
		SetCursor(PC, false);
		Walker->bNoLook = false;

		StoreChatTimer -= GetWorld()->GetDeltaSeconds();
		if (StoreChatTimer <= 0.f)
		{
			StoreChatTimer = FMath::FRandRange(16.f, 26.f);
			ShowSubtitle(Shop.Keeper, StoreLine(Store, 2), 5.f);
		}

		if (BoughtDay != Day)
		{
			BoughtDay = Day;
			BoughtToday.Reset();
		}
		auto DailyDone = [&](int32 CodeId) { return BoughtToday.IndexOfByPredicate([CodeId](int32 Had) { return Had == CodeId; }) != INDEX_NONE; };
		auto MarkDaily = [&](int32 CodeId) { BoughtToday.Add(CodeId); };

		const FVector KeeperLocal = Store == 10 ? FVector(285.f, -220.f, 0.f) : Store == 17 ? FVector(1060.f, 260.f, 0.f) : FVector(220.f, 0.f, 0.f);
		const bool bAtKeeper = FVector::Dist2D(Here, KeeperLocal) < 235.f;

		// Konkrete interaktive Stationen direkt im Raum je nach Gebäude!
		int32 StationId = 0; // 1 = Primär-Station, 2 = Sekundär-Station
		FString StationPrompt;
		if (Store == 0)
		{
			if (FVector::Dist2D(Here, FVector(320.f, -120.f, 0.f)) < 210.f) { StationId = 1; StationPrompt = TEXT("E: Leni am Holzbackofen aushelfen (+18 € Trinkgeld & Leni +1 Herz, 1x/Tag)"); }
			else if (FVector::Dist2D(Here, FVector(-140.f, -240.f, 0.f)) < 190.f) { StationId = 2; StationPrompt = TEXT("E: Frischen Kaffee & Kipferl am Stehtisch genießen (5 € -> heute schneller!)"); }
		}
		else if (Store == 2 && FVector::Dist2D(Here, FVector(320.f, 140.f, 0.f)) < 220.f)
		{
			StationId = 1; StationPrompt = TEXT("E: Am Stahltresor Kontostand, Sparbuch-Zinsen & Restschuld prüfen");
		}
		else if (Store == 3 && FVector::Dist2D(Here, FVector(-110.f, 270.f, 0.f)) < 210.f)
		{
			StationId = 1; StationPrompt = TEXT("E: Rubbellos direkt an der Lotto-Tafel freirubbeln (3 € -> bis 100 € Gewinn!)");
		}
		else if (Store == 4 && FVector::Dist2D(Here, FVector(270.f, 220.f, 0.f)) < 210.f)
		{
			StationId = 1; StationPrompt = TEXT("E: Auf den Frisierstuhl setzen — frischer Haarschnitt (22 € -> Ruf +3!)");
		}
		else if (Store == 5 && FVector::Dist2D(Here, FVector(-140.f, -220.f, 0.f)) < 200.f)
		{
			StationId = 1; StationPrompt = TEXT("E: Heißes Kebab frisch vom Spieß schnappen (8 € -> heute topfit!)");
		}
		else if (Store == 6 && FVector::Dist2D(Here, FVector(-130.f, 160.f, 0.f)) < 210.f)
		{
			StationId = 1; StationPrompt = TEXT("E: Frische Jause direkt aus der Theke holen (6 € -> heute schneller!)");
		}
		else if (Store == 7 && FVector::Dist2D(Here, FVector(-120.f, -270.f, 0.f)) < 220.f)
		{
			StationId = 1; StationPrompt = TEXT("E: Walter beim Holzzuschnitt aushelfen (+22 € & Ruf +1, 1x/Tag)");
		}
		else if (Store == 8)
		{
			if (FVector::Dist2D(Here, FVector(-150.f, -270.f, 0.f)) < 210.f) { StationId = 1; StationPrompt = TEXT("E: Kalten Energiedrink an der Kaffeebar ziehen (4 € -> +45 Energie!)"); }
			else if (FVector::Dist2D(Here, FVector(-210.f, 290.f, 0.f)) < 200.f) { StationId = 2; StationPrompt = TEXT("Tankstellen-WC:  E: Pinkeln  |  G: Kacken (+ Zeitung lesen!)"); }
		}
		else if (Store == 10 && FVector::Dist2D(Here, FVector(-60.f, 40.f, 0.f)) < 245.f)
		{
			StationId = 1; StationPrompt = TEXT("E: 3D-Ausstellungsauto ansehen — Autohandel-Katalog öffnen!");
		}
		else if (Store == 11)
		{
			if (FVector::Dist2D(Here, FVector(260.f, 0.f, 0.f)) < 210.f)
			{
				StationId = 1;
				StationPrompt = !bMassDoneToday
					? TEXT("E: Messe am Altar besuchen (+5 Ruf & Energie voll!)  |  R: Spenden")
					: TEXT("E: Am Altar eine Kerze anzünden (5 € -> Ruf +2)");
			}
			else if (FVector::Dist2D(Here, FVector(-95.f, -210.f, 0.f)) < 210.f) { StationId = 2; StationPrompt = TEXT("E: In der Kirchenbank kurz innehalten (gratis -> Ruf +1 & Kraft, 1x/Tag)"); }
		}
		else if (Store == 12 && FVector::Dist2D(Here, FVector(340.f, 230.f, 0.f)) < 220.f)
		{
			StationId = 1; StationPrompt = TEXT("E: Bauamt-Akten & Dorf-Landkarte einsehen (Baugründe & Mieteinnahmen)");
		}
		else if (Store == 13 && FVector::Dist2D(Here, FVector(180.f, 210.f, 0.f)) < 220.f)
		{
			StationId = 1; StationPrompt = TEXT("E: Auf der Behandlungsliege Vitamin-Aufbaukur holen (25 € -> Energie 100 % & Ruf +1)");
		}
		else if (Store == 14 && FVector::Dist2D(Here, FVector(140.f, 240.f, 0.f)) < 230.f)
		{
			StationId = 1; StationPrompt = TEXT("E: An der Arrestzelle dein Strafregister prüfen (0 Delikte -> +15 € Vorbild-Lob!)");
		}
		else if (Store == 15)
		{
			if (FVector::Dist2D(Here, FVector(-130.f, 240.f, 0.f)) < 210.f) { StationId = 1; StationPrompt = TEXT("E: Bei der Feuerwehr-Übung mithelfen (+25 €, Ruf +2 & Ferdl +1 Herz, 1x/Tag)"); }
			else if (FVector::Dist2D(Here, FVector(-260.f, -280.f, 0.f)) < 210.f) { StationId = 2; StationPrompt = TEXT("E: Einsatz-Tafel — Sofort zum nächsten Feuerwehr-Einsatz ausrücken!"); }
		}
		else if (Store == 16 && FVector::Dist2D(Here, FVector(115.f, -150.f, 0.f)) < 210.f)
		{
			StationId = 1; StationPrompt = TEXT("E: Überraschungs-Schatzkiste bei Ziegler öffnen (15 € -> Chance bis 90 € oder Rarität!)");
		}
		else if (Store == 17)
		{
			if (FMath::Abs(Here.X - 150.f) < 830.f && FMath::Abs(Here.Y) < 630.f)
			{
				StationId = 1;
				StationPrompt = Walker->bSwimming
					? TEXT("Du schwimmst im warmen Thermalwasser!  WASD: Schwimmen  |  E: Aus dem Becken steigen")
					: TEXT("E: Ins warme Innen-Thermalbecken springen & echt schwimmen! (+Energie & Ruf)");
			}
			else if (FVector::Dist2D(Here, FVector(-985.f, -760.f, 0.f)) < 220.f) { StationId = 2; StationPrompt = TEXT("E: In die heiße Alpen-Holzsauna — Aufguss & Dampf! (Energie 100 %, topfit & Ruf +2)"); }
			else if (FVector::Dist2D(Here, FVector(-1170.f, 880.f, 0.f)) < 200.f)  { StationId = 3; StationPrompt = TEXT("Therme-WC:  E: Pinkeln  |  G: Kacken (+ Zeitung lesen!)"); }
			else if (FVector::Dist2D(Here, FVector(870.f, -700.f, 0.f)) < 320.f) { StationId = 4; StationPrompt = TEXT("E: Im heißen Sprudel-Whirlpool entspannen! (Energie 100 % & Ruf +2)"); }
			else if (FVector::Dist2D(Here, FVector(1110.f, 780.f, 0.f)) < 240.f)  { StationId = 5; StationPrompt = TEXT("E: Alpen-Aroma-Massage & Wellness genießen (35 € -> Energie 100 %, Sprint-Boost & Ruf +4!)"); }
		}
		else if (Store == 18 && FVector::Dist2D(Here, FVector(320.f, 0.f, 0.f)) < 240.f)
		{
			StationId = 1; StationPrompt = TEXT("E: An der Schultafel Verkehrs-Unterricht geben (+30 € & Ruf +3, 1x/Tag)");
		}

		if (bAtDoor)
		{
			SetPrompt(FString::Printf(TEXT("E: %s verlassen (hinaus nach Bad Radau)"), Shop.Name));
		}
		else if (StationId > 0)
		{
			SetPrompt(StationPrompt);
		}
		else if (bAtKeeper)
		{
			SetPrompt(FString::Printf(TEXT("E: Angebote & Dienste bei %s öffnen  |  G: Mit %s plaudern"), Figures[Shop.Keeper].Name, Figures[Shop.Keeper].Name));
		}
		else
		{
			SetPrompt(FString::Printf(TEXT("%s  |  WASD Frei bewegen (Shift Sprint, V Third-Person)  |  Stationen oder %s (E)  |  R: Menü  |  ESC: Raus"), Shop.Name, Figures[Shop.Keeper].Name));
		}

		if (PC->WasInputKeyJustPressed(EKeys::R))
		{
			bStoreBrowse = false;
			return;
		}
		if (((Store == 8 && StationId == 2) || (Store == 17 && StationId == 3)) && PC->WasInputKeyJustPressed(EKeys::G))
		{
			UseToilet(true, Walker);
			return;
		}
		if (bAtKeeper && PC->WasInputKeyJustPressed(EKeys::G))
		{
			StartChat(Shop.Keeper, Walker->GetActorLocation());
			return;
		}
		if (PC->WasInputKeyJustPressed(EKeys::Escape) || (bAtDoor && PC->WasInputKeyJustPressed(EKeys::E)))
		{
			const float DoorX = Shop.DoorX;
			const float DoorY = Shop.DoorY;
			Walker->bSwimming = false;
			const float ExitYaw = Shop.ExitYaw;
			Store = -1;
			bStoreBrowse = false;
			GoOutside(Walker);
			Walker->SetActorLocationAndRotation(FVector(DoorX, DoorY, 90.f), FRotator(0.f, ExitYaw, 0.f));
			return;
		}
		if (!PC->WasInputKeyJustPressed(EKeys::E))
		{
			return;
		}

		if (StationId > 0)
		{
			const int32 DailyCode = 500 + Store * 4 + StationId;
			if (Store == 0 && StationId == 1)
			{
				if (DailyDone(DailyCode)) { Tell(TEXT("Du hast Leni heute schon am Holzbackofen geholfen!"), FColor::Yellow); return; }
				MarkDaily(DailyCode); Account += 18; Hearts[Leni] = FMath::Min(5, Hearts[Leni] + 1); AddXP(25);
				if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("muenze"), 0.55f); }
				SaveGame(); Tell(TEXT("Frische Semmeln aus dem Ofen! Leni bedankt sich mit +18 € Trinkgeld (+1 Herz)."), FColor::Green);
			}
			else if (Store == 0 && StationId == 2) { BuyItem(1, Walker); }
			else if (Store == 2)
			{
				Tell(FString::Printf(TEXT("Tresor-Übersicht: Konto %d €  |  Sparbuch %d € (3 %%/Woche)  |  Restschuld %d €"), Account, SavingsAccount, Debt), FColor::Cyan);
			}
			else if (Store == 3) { BuyItem(0, Walker); }
			else if (Store == 4) { BuyItem(0, Walker); }
			else if (Store == 5) { BuyItem(1, Walker); }
			else if (Store == 6) { BuyItem(0, Walker); }
			else if (Store == 7)
			{
				if (DailyDone(DailyCode)) { Tell(TEXT("Heute hast du Walter schon beim Holzzuschnitt geholfen!"), FColor::Yellow); return; }
				MarkDaily(DailyCode); Account += 22; AddRuf(1); Hearts[Walter] = FMath::Min(5, Hearts[Walter] + 1); AddXP(25);
				if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("muenze"), 0.55f); }
				SaveGame(); Tell(TEXT("Sauber gesägt! Walter gibt dir +22 € Aushilfs-Lohn (Ruf +1)."), FColor::Green);
			}
			else if (Store == 8 && StationId == 1) { BuyItem(0, Walker); }
			else if (Store == 8 && StationId == 2) { UseToilet(false, Walker); }
			else if (Store == 10) { bStoreBrowse = false; }
			else if (Store == 11 && StationId == 1) { BuyItem(bMassDoneToday ? 1 : 0, Walker); }
			else if (Store == 11 && StationId == 2)
			{
				if (DailyDone(DailyCode)) { Tell(TEXT("Du hast heute schon in Ruhe Kraft geschöpft."), FColor::Yellow); return; }
				MarkDaily(DailyCode); AddRuf(1); NeedEnergy = FMath::Min(100.f, NeedEnergy + 20.f); bFit = true; Walker->WalkSpeed = 520.f;
				SaveGame(); Tell(TEXT("Stille Minute in der Kirche — du fühlst dich erholt & stark! (Ruf +1, +20 Energie)"), FColor::Green);
			}
			else if (Store == 12)
			{
				Tell(FString::Printf(TEXT("Bauamt Bad Radau: Dir gehören %d von %d Baugründen (%d bebaut)  |  Tägliche Miete: +%d €/Tag  |  Zuhause: %s"),
					OwnedPlotCount(), PlotCount, BuiltPlotCount(), DailyPlotIncome(), *GetActiveHomeName()), FColor::Cyan);
			}
			else if (Store == 13) { BuyItem(0, Walker); }
			else if (Store == 14)
			{
				if (Offences > 0)
				{
					Tell(FString::Printf(TEXT("Strafregister: %d Einträge. Inspektor Hubert sagt: Fahr anständig, dann bleibt die Zelle leer!"), Offences), FColor::Yellow);
				}
				else if (DailyDone(DailyCode))
				{
					Tell(TEXT("Blütenreine Weste! 0 Delikte im Strafregister."), FColor::Green);
				}
				else
				{
					MarkDaily(DailyCode); Account += 15; AddRuf(1);
					if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("muenze"), 0.5f); }
					SaveGame(); Tell(TEXT("0 Delikte! Hubert & Hannes loben dich als Vorbild-Fahrer (+15 € Bonus, Ruf +1)!"), FColor::Green);
				}
			}
			else if (Store == 15 && StationId == 1)
			{
				if (DailyDone(DailyCode)) { Tell(TEXT("Du hast heute schon bei der Feuerwehr-Übung mitgeholfen!"), FColor::Yellow); return; }
				MarkDaily(DailyCode); Account += 25; AddRuf(2); Hearts[Ferdl] = FMath::Min(5, Hearts[Ferdl] + 1); AddXP(35);
				if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("muenze"), 0.6f); }
				SaveGame(); Tell(TEXT("Schlauch gerollt & Pumpe geprüft! Ferdl dankt dir (+25 €, Ruf +2, Ferdl +1 Herz)!"), FColor::Green);
			}
			else if (Store == 15 && StationId == 2)
			{
				if (ActiveFireCall >= 0) { Tell(TEXT("Ein Einsatz läuft schon draußen — raus aus dem Feuerwehrhaus & dem roten Punkt folgen!"), FColor::Yellow); }
				else { TriggerFireCall(FMath::RandRange(0, 3)); }
			}
			else if (Store == 16)
			{
				if (Account < 15) { Tell(TEXT("Für die Schatzkiste brauchst du 15 Euro!"), FColor::Red); return; }
				Account -= 15;
				const float Roll = FMath::FRand();
				if (Roll < 0.35f)
				{
					++PawnItems;
					if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("muenze"), 0.6f); }
					SaveGame();
					Tell(FString::Printf(TEXT("SCHATZFUND! Du hast eine echte Rarität gefunden (Bestand: %d — verkaufe sie bei Ziegler zu gutem Kurs)!"), PawnItems), FColor::Green);
				}
				else
				{
					const int32 Found = Roll < 0.45f ? 90 : Roll < 0.72f ? 30 : 0;
					Account += Found;
					if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("muenze"), 0.55f); }
					SaveGame();
					Tell(Found >= 90 ? TEXT("JACKPOT! Eine echte Goldmünze aus 1898 (+90 Euro)!")
						: Found > 0 ? FString::Printf(TEXT("In der Schatzkiste lag ein schönes Stück (+%d Euro)!"), Found)
						: TEXT("Nur ein alter kaputter Knopf — nächstes Mal klappt's! (-15 €)"), Found > 15 ? FColor::Green : FColor::Yellow);
				}
			}
			else if (Store == 17 && StationId == 1)
			{
				Walker->bSwimming = !Walker->bSwimming;
				if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("wasser"), 0.6f); }
				if (Walker->bSwimming)
				{
					Walker->SetActorLocation(StoreAt(17) + FVector(150.f, 0.f, 54.f));
					NeedEnergy = 100.f;
					bFit = true;
					if (!DailyDone(DailyCode)) { MarkDaily(DailyCode); AddRuf(3); SaveGame(); }
					Tell(TEXT("Herrlich! Du schwimmst im warmen Thermalbecken von Bad Radau! (WASD schwimmen, E aussteigen)"), FColor::Cyan);
				}
				else
				{
					Walker->SetActorLocation(StoreAt(17) + FVector(-730.f, 0.f, 90.f));
					Tell(TEXT("Frisch abgetrocknet aus dem Thermalbecken gestiegen!"), FColor::Green);
				}
			}
			else if (Store == 17 && StationId == 2)
			{
				NeedEnergy = 100.f; bFit = true; Walker->WalkSpeed = 540.f; Walker->bFastRecovery = true;
				if (!DailyDone(DailyCode)) { MarkDaily(DailyCode); AddRuf(2); SaveGame(); }
				if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("wasser"), 0.45f); }
				Tell(TEXT("Heißer Latschenkiefer-Aufguss in der Holz-Sauna! Energie 100 %, Ausdauer-Boost & Ruf +2!"), FColor::Green);
			}
			else if (Store == 17 && StationId == 3) { UseToilet(false, Walker); }
			else if (Store == 17 && StationId == 4)
			{
				NeedEnergy = 100.f; bFit = true; Walker->WalkSpeed = 540.f; Walker->bFastRecovery = true;
				if (!DailyDone(DailyCode)) { MarkDaily(DailyCode); AddRuf(2); SaveGame(); }
				if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("wasser"), 0.55f); }
				Tell(TEXT("Herrliches Sprudelbad im warmen Whirlpool! Energie 100 % & komplett entspannt (+2 Ruf)!"), FColor::Cyan);
			}
			else if (Store == 17 && StationId == 5)
			{
				if (Account < 35) { Tell(TEXT("Für die Wellness-Massage brauchst du 35 Euro!"), FColor::Red); return; }
				Account -= 35; NeedEnergy = 100.f; bFit = true; Walker->WalkSpeed = 560.f; Walker->bFastRecovery = true;
				AddRuf(4); SaveGame();
				if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("muenze"), 0.55f); }
				Tell(TEXT("Alpen-Aroma-Massage genossen! (-35 €, Energie 100 %, schneller Sprint & Ruf +4!)"), FColor::Green);
				Walker->StartLie(StoreAt(17) + FVector(190.f, 285.f, 63.f), FVector(1.f, 0.f, 0.f));
			}
			else if (Store == 18)
			{
				if (DailyDone(DailyCode)) { Tell(TEXT("Du hast Lukas & Lina heute schon eine Verkehrsstunde gegeben!"), FColor::Yellow); return; }
				MarkDaily(DailyCode); Account += 30; AddRuf(3); Hearts[Sabine] = FMath::Min(5, Hearts[Sabine] + 1); AddXP(40);
				if (Audio) { Audio->Play(ASTBAudio::Door, TEXT("muenze"), 0.6f); }
				SaveGame(); Tell(TEXT("Tolle Verkehrs-Stunde vor Lukas & Lina! Lehrerin Sabine ist begeistert (+30 €, Ruf +3)!"), FColor::Green);
			}
		}
		else if (bAtKeeper)
		{
			bStoreBrowse = false;
		}
		return;
	}

	SetCursor(PC, true);
	Walker->bNoLook = true;
	float MouseX = 0.f;
	float MouseY = 0.f;
	const ASTBHud* Hud = Cast<ASTBHud>(PC->GetHUD());
	const int32 Code = Hud && PC->WasInputKeyJustPressed(EKeys::LeftMouseButton) && PC->GetMousePosition(MouseX, MouseY) ? Hud->ButtonAt(MouseX, MouseY) : 0;

	if (PC->WasInputKeyJustPressed(EKeys::R) || Code == ASTBHud::StoreButton + 11 || Code == ASTBHud::BackButton || PC->WasInputKeyJustPressed(EKeys::Escape))
	{
		bStoreBrowse = true;
		SetCursor(PC, false);
		Walker->bNoLook = false;
		return;
	}

	int32 Item = PC->WasInputKeyJustPressed(EKeys::One) ? 0 : PC->WasInputKeyJustPressed(EKeys::Two) ? 1 : PC->WasInputKeyJustPressed(EKeys::Three) ? 2 : PC->WasInputKeyJustPressed(EKeys::Four) ? 3 : PC->WasInputKeyJustPressed(EKeys::Five) ? 4 : PC->WasInputKeyJustPressed(EKeys::Six) ? 5 : -1;
	if (Code >= ASTBHud::StoreButton && Code < ASTBHud::StoreButton + Shop.Count)
	{
		Item = Code - ASTBHud::StoreButton;
	}
	if (Item >= 0 && Item < Shop.Count)
	{
		BuyItem(Item, Walker);
		return;
	}

	if (PC->WasInputKeyJustPressed(EKeys::E) || Code == ASTBHud::StoreButton + 10)
	{
		StartChat(Shop.Keeper, Walker->GetActorLocation());
		return;
	}
}
