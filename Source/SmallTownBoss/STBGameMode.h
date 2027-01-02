#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "STBWalker.h"
#include "STBGameMode.generated.h"

class UAnimSequence;
class USkeletalMesh;
class UPoseableMeshComponent;
class ASTBBus;
class ASTBHud;
class ASTBWalker;
class ASTBAudio;
class ADirectionalLight;
class AExponentialHeightFog;
class UMediaPlayer;
class UMediaTexture;
class UMediaSoundComponent;

struct FSTBStop
{
	FString Name;
	FVector Location;
	TArray<TWeakObjectPtr<AActor>> Waiting;
};

// Ein Fahrgast im Bus
struct FSTBRider
{
	int32 Figure = 0; // Eintrag in der Figurenliste
	int32 From = -1;  // Einstiegshaltestelle
	int32 Seat = 0;
	int32 Mood = 3;   // 0 bis 5, bei 0 steigt er aus
	bool bLeaving = false;
	bool bAsleep = false;
	int32 Anim = 0;        // 1 lacht, 2 streitet, 3 steht auf, 4 winkt
	float AnimTime = 0.f;
	int32 LookSeat = -1;   // mit wem er gerade redet
	float Awake = 25.f; // nur für den Nachtschwärmer: bis er einschläft
	float Chatter = 8.f;
	int32 Id = 0;          // bleibt gleich, auch wenn der Sitz neu vergeben wird
	int32 Ticket = 0;      // 0 bezahlt, 1 will gerade zahlen, 2 Schwarzfahrer
	bool bChecked = false; // schon kontrolliert
};

// Was der Münzautomat gerade zeigt (Beträge in Cent)
struct FSTBTill
{
	bool bOpen = false;
	bool bCard = false;
	int32 Price = 0;
	int32 Given = 0;
	int32 Sum = 0;          // schon hingelegtes Rückgeld
	FString Title;
	TArray<int32> Coins;
};

// Jemand, der auf der Straße auf und ab geht
struct FSTBStroll
{
	FVector Pos = FVector::ZeroVector;
	float Target = 0.f; // wohin auf dem Gehsteig
	float Wait = 0.f;   // Sekunden Pause
	float Wave = 0.f;   // winkt noch so lange
	float Angry = 0.f;  // schimpft noch so lange
	float Calm = 0.f;   // bis zum nächsten Winken
	int32 Act = 0;      // Geste (4 bis 8)
	float ActTime = 0.f; // so lange läuft sie noch
};

// Eine Figur aus Klötzen in der Welt, mit beweglichem Mund
struct FSTBPuppet
{
	int32 Figure = 0;
	TWeakObjectPtr<AActor> Mouth;
	TWeakObjectPtr<AActor> Label;
	TArray<TWeakObjectPtr<AActor>> Parts;
	FVector Base = FVector::ZeroVector; // wo sie steht
	float Yaw = 0.f;
	bool bModel = false;                // echtes Figurenmodell statt Klötze
	int32 Motion = 0;                   // 0 stehen, 1 gehen, 2 winken, 3 schimpfen, 4 nicken, 5 Kopfschütteln, 6 freuen, 7 ausruhen, 8 abwinken
	TWeakObjectPtr<UAnimSequence> Idle;
	TWeakObjectPtr<UAnimSequence> Walk;
	TWeakObjectPtr<UAnimSequence> Wave;
	TWeakObjectPtr<UAnimSequence> Angry;
	TWeakObjectPtr<UAnimSequence> Gestures[5]; // Nod, Shake, Happy, Rest, Dismiss
	TWeakObjectPtr<AActor> Arm;         // der rechte Arm der Klotzfigur
};

// Etwas aus Klötzen, das man verschieben kann (Autos, Abschleppwagen)
struct FSTBModel
{
	TArray<TWeakObjectPtr<AActor>> Parts;
	TArray<FVector> Offsets;
};

// Lebendige Tiere & sanft schaukelnde Boote in Bad Radau (mit echtem Knochen-Skelett über UPoseableMeshComponent!)
struct FSTBAnimal
{
	TWeakObjectPtr<AActor> Actor;
	TWeakObjectPtr<UPoseableMeshComponent> PoseComp;
	TArray<FTransform> RefLocal;
	TArray<int32> ParentIdx;
	TArray<FName> BoneNames;
	TArray<int32> Legs;      // Hüfte/Schulter je Bein
	TArray<int32> Knees;     // Knie/Sprunggelenk je Bein
	TArray<float> LegShift;  // Versatz im Schritt (0..1)
	TArray<int8> BoneLeg;    // je Knochen: -1 oder Bein*2 (+1 = Knie)
	float LegLength = 30.f;
	float Gait = 0.f;
	float Stride = 0.f;      // 0 steht, 1 geht (weich überblendet)
	int32 NeckBone = INDEX_NONE;
	int32 TailBone = INDEX_NONE;
	FVector SideAxis = FVector(1.f, 0.f, 0.f);
	float MeshYawOffset = -90.f;
	FVector Home = FVector::ZeroVector;
	FVector Pos = FVector::ZeroVector;
	FVector Target = FVector::ZeroVector;
	float Yaw = 0.f;
	float Phase = 0.f;
	float Wait = 0.f;
	float Radius = 260.f;
	float BaseZ = 0.f;
	// 0 Henne, 1 Katze, 2 Ruderboot, 3 Goaß, 4 Alpenkuh, 5 Alpenschaf, 6 Reh, 7 Ente/Enterich (schwimmend), 8 Blasmusik-Schunkeln
	int32 Kind = 0;
};

// Eine Hebebühne in der Werkstatt
struct FSTBLift
{
	int32 State = 0;    // -1 für den Abschleppfall freigehalten, 0 frei, 1 kaputt, 2 fertig, will zahlen
	int32 Figure = -1;
	int32 Fault = 0;
	int32 Done = 0;     // Handgriffe
	float Level = 0.f;  // Füllbalken beim Öl und beim Schweißen
	float Left = 0.f;   // Geduld in Sekunden
	bool bFound = false;
	bool bBus = false;  // ein Bus statt einem Auto
	bool bOwn = false;  // dein eigener Bus
	FSTBModel Car;
};

// Ein Tisch im Wirtshaus
struct FSTBTable
{
	int32 State = 0;     // 0 frei, 1 will bestellen, 2 wartet, 3 isst, 4 will zahlen, 5 rauft
	int32 Figure = -1;
	int32 Order = 0;     // 0 bis 2 Getränke, 3 und 4 Speisen
	int32 Price = 0;     // Zeche in Cent
	int32 Shoves = 0;    // wie oft schon gepackt
	float Left = 0.f;    // Geduld bzw. Essenszeit in Sekunden
	bool bSecond = false;
	bool bSeated = false;            // sitzt am Tisch (sonst noch unterwegs)
	int32 Seen = 0;                  // letzter Zustand, den Hanni gesehen hat
	float Wait = 0.f;                // wie lange er in diesem Zustand schon wartet
	FVector2D Pos = FVector2D::ZeroVector; // wo der Gast gerade ist
	TArray<FVector2D> Path;          // Weg, den er noch geht
};

// Ein laufendes Gespräch zwischen zwei Gästen
struct FSTBConvo
{
	int32 Chat = -1;     // Eintrag in der Liste, -1 = frei
	bool bKids = false;
	bool bDuo = false;   // Gespräch zwischen zwei bestimmten Gästen
	int32 Next = 0;
	int32 SeatA = 0;
	int32 SeatB = 0;
	float Wait = 0.f;
};

// Ein zusätzlicher Spaziergänger / Tourist / Einkäufer für lebendiges Getümmel auf Straßen & Dorfplatz
struct FSTBExtraWalker
{
	TWeakObjectPtr<AActor> Actor;
	TWeakObjectPtr<UAnimSequence> IdleAnim;
	TWeakObjectPtr<UAnimSequence> WalkAnim;
	FVector Start = FVector::ZeroVector;
	FVector End = FVector::ZeroVector;
	FVector Pos = FVector::ZeroVector;
	float Yaw = 0.f;
	float Wait = 0.f;
	float Speed = 105.f;
	bool bToEnd = true;
	bool bWalking = false;
};

// Ein KI-Fahrzeug im dichten Verkehr von Bad Radau (unterstützt beliebige Rundkurse bis 4x4 km)
struct FSTBTrafficCar
{
	int32 Figure = 0;
	FString Name;
	FLinearColor Color = FLinearColor::Black;
	TArray<TWeakObjectPtr<AActor>> Parts;
	TArray<FVector> Offsets;
	TArray<float> YawOffsets;
	FVector Pos = FVector::ZeroVector;
	float Yaw = 0.f;
	float VisualYaw = 0.f;
	float HalfLen = 175.f;
	float Speed = 0.f;
	float BaseSpeed = 650.f;
	int32 Leg = 0;         // 0 Süd, 1 Ost, 2 Nord, 3 West
	bool bClockwise = false;
	float MinX = 210.f;
	float MaxX = 19790.f;
	float MinY = 210.f;
	float MaxY = 19790.f;
	float HonkCooldown = 0.f;
	float HitCooldown = 0.f;
	float StuckTime = 0.f;
};

UCLASS()
class ASTBGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	// Startbildschirm und Pausenmenü (Tab), gezeichnet in STBHud
	enum ESTBMenuAction {
		MenuContinue, MenuLoad, MenuNew, MenuNewYes, MenuSettings, MenuKeys, MenuTutorial, MenuTutorialToggle, MenuBack, MenuQuit,
		MenuVolume, MenuMouse, MenuQuality, MenuFrames, MenuWindow, MenuNeeds, MenuFilmPreview,
		MenuRegister, MenuSlotLoad0, MenuSlotLoad1, MenuSlotLoad2, MenuSlotNew0, MenuSlotNew1, MenuSlotNew2
	};
	bool IsMenu() const { return MenuPage >= 0; }
	int32 GetMenuPage() const { return MenuPage; }
	FString MenuNote() const;
	void MenuEntries(TArray<int32>& Actions, TArray<FString>& Labels) const;
	int32 GetSaveSlot() const { return SaveSlot; }
	void GetSlotSummary(int32 Slot, bool& bOutExists, int32& OutDay, int32& OutStory, int32& OutAccount) const;

	// Für den Baum am Schirm
	static constexpr int32 SkillBranches = 4;
	static constexpr int32 SkillSteps = 5;
	const TCHAR* SkillName(int32 Which) const;
	const TCHAR* SkillText(int32 Which, int32 Step) const;
	bool IsSkillScreen() const { return bSkillMenu; }
	bool IsSetup() const { return Phase == 3; }
	int32 GetSetupStep() const { return SetupStep; }
	int32 GetSkill(int32 Which) const { return SkillLevel[Which]; }
	int32 GetXP() const { return XP; }
	int32 NextPointAt() const;
	int32 SkillPoints() const;

	// Hausbau am Schirm
	bool IsBuilding() const { return bBuildMenu; }
	FString BuildLabel(int32 Part) const;
	int32 GetAccount() const { return Account; }

	// Für das Bild am Schirm während des Films und beim Aufwachen
	bool IsFilm() const { return Phase == 6; }
	bool IsFilmVideo() const { return bFilmVideo; }
	UMediaTexture* GetFilmVideoTexture() const { return FilmVideoTexture; }
	FString FilmPicture() const;
	FString FilmText() const;
	FString FilmTitle() const;
	int32 FilmShotIndex() const { return FilmShot; }
	float FilmProgress() const { return SceneLength > 0.f ? SceneTime / SceneLength : 0.f; }
	bool IsWake() const { return Phase == 7; }
	FString WakeLineText() const;
	bool IsWakeReadyToStand() const;
	float WakeFadeAlpha() const;

	// HUD-Fenster, Statusleiste, Kompass, Notizbuch, Dorf-Register, Taxi & Schicht-Widgets
	bool IsMorning() const { return Phase == 4 || Phase == 5; }
	FString GetMorningText() const { return Mail; }
	int32 GetMorningEnding() const { return Ending; }
	bool IsReport() const { return Phase == 2; }
	FString GetReportText() const { return Report; }
	bool IsAtPC() const { return Phase == 0 && bAtPC && !bOutside && !bInn && !bGarage && Store < 0 && !bJail; }
	bool IsPCShop() const { return bShop; }
	bool IsPCNotebook() const { return bNotebook; }
	bool IsPCRegister() const { return bRegister; }
	bool IsPCEmpire() const { return bEmpire; }
	int32 GetOwnedBranches() const { return OwnedBranches; }
	int32 GetHiredStaff() const { return HiredStaff; }
	FString GetCompanyName(int32 Index) const;
	bool IsRenamingCompany() const { return RenamingCompany >= 0; }
	int32 GetRenamingCompany() const { return RenamingCompany; }
	FString GetRenameBuffer() const { return RenameBuffer; }
	void OnRenameChar(TCHAR Ch);
	bool IsIcyWeather() const { return DayEvent == 4 || Season() == 2; }
	void GetMinimapData(FVector2D& OutPlayerPos, float& OutPlayerYaw, TArray<FVector2D>& OutTrafficPos, TArray<FLinearColor>& OutTrafficColors) const;
	bool GetMinimapGoal(FVector2D& OutGoalPos) const;
	bool IsTutorialActive() const { return TutorialStep >= 0 && TutorialStep < 7; }
	bool IsTutorialCollapsed() const { return bTutorialCollapsed; }
	void GetTutorialHudInfo(FString& OutMentor, FString& OutTitle, FString& OutBody, int32& OutStep, int32& OutTotal) const;
	int32 GetDay() const { return Day; }
	int32 GetDebt() const { return Debt; }
	int32 GetRuf() const { return Ruf; }
	int32 GetBranch() const { return Branch; }
	int32 GetBusHealth() const { return BusHealth; }
	int32 GetUpgrades() const { return Upgrades; }
	int32 GetStoryId() const { return StoryId; }
	bool IsModernBus() const { return bModernBus; }
	int32 GetSavingsAccount() const { return SavingsAccount; }
	int32 GetRepairCost() const { return (100 - BusHealth) * (Craft(0, 5) ? 2 : 4); }
	FString GetSeasonName() const;
	FString GetStatusLine() const;
	FString GetCurrentPrompt() const { return HudPrompt; }
	bool GetCompassInfo(FString& OutLabel, float& OutAngleDeg, int32& OutMeters) const;
	void GetPCRoutes(TArray<FString>& OutNames, TArray<FString>& OutInfos, TArray<int32>& OutPays) const;
	FString GetNotebookText() const;
	void GetRegisterEntries(TArray<FString>& OutNames, TArray<int32>& OutHearts, TArray<FString>& OutStatus, TArray<FString>& OutErrandStatus) const;

	// Untertitel & Hinweis-Banner
	bool GetSubtitle(FString& OutSpeaker, FString& OutText, FLinearColor& OutColor) const;
	bool GetBanner(FString& OutText, FLinearColor& OutColor) const;

	// Bus-Schicht & Taxi-Funk
	bool IsBusShift() const { return Phase == 1; }
	bool IsBusOnFoot() const;
	FString GetShiftHeader() const;
	FString GetShiftNextStop(FLinearColor& OutColor) const;
	FString GetShiftAlert() const;
	int32 GetBusChoiceMode() const; // 0 keine, 1 Betrunkener, 2 Schwarzfahrer, 3 Fahrgast-Frage
	FString GetBusChoiceTitle() const;
	void GetBusChoiceOptions(TArray<FString>& OutOptions) const;
	bool GetTaxiHudInfo(int32& OutStage, FString& OutTitle, FString& OutDetail, int32& OutSeconds) const;

	// Wirtshaus, Werkstatt, Läden, Haustür, Gespräche, Zelle
	bool IsInnOpen() const { return Phase == 0 && bInn && bInnOpen; }
	bool IsInnMenu() const { return Phase == 0 && bInn && !bInnOpen; }
	int32 GetWeekMenuId() const { return WeekMenuId; }
	bool NeedsWeekMenuChoice() const { return MenuWeek != ((Day - 1) / 6 + 1); }
	void GetInnHudInfo(FString& OutSummary, FString& OutTables, float& OutPourPct, FString& OutPourName, float& OutPan0Pct, FString& OutPan0Name, float& OutPan1Pct, FString& OutPan1Name) const;

	bool IsGarageOpen() const { return Phase == 0 && bGarage && bGarageOpen; }
	bool IsGarageMenu() const { return Phase == 0 && bGarage && !bGarageOpen; }
	bool IsGarageTruck() const;
	void GetGarageHudInfo(FString& OutSummary, FString& OutLifts, float& OutWorkPct, FString& OutWorkName, int32& OutTowSeconds) const;

	bool IsInStore() const { return Phase == 0 && Store >= 0 && !bInn && !bGarage && !bJail; }
	bool IsStoreBrowsing() const { return bStoreBrowse; }
	void GetStoreHudInfo(FString& OutShopName, FString& OutKeeperName, FString& OutExtraInfo, TArray<FString>& OutItems, TArray<bool>& OutOwned) const;

	// Privat-Autos (bei Autohaus Mario gekauft), Baugründe & eigenes Wohnen (Miet-Haus / Selbstbau!)
	static constexpr int32 PlotCount = 6;
	bool IsDrivingPrivateCar() const { return Phase == 0 && bDrivingPrivateCar; }
	bool IsPlotMenuOpen() const { return Phase == 0 && ActivePlotMenu >= 0 && (ActivePlotMenu < PlotCount || ActivePlotMenu == 100); }
	bool IsInsideOwnHouse() const { return Phase == 0 && InsideOwnHouseSlot >= 0; }
	bool HasRentedHouse() const { return bRentedHouse; }
	int32 GetHomeSlot() const { return HomeSlot; }
	FString GetActiveHomeName() const;
	void GetPlotHudInfo(FString& OutTitle, FString& OutStatus, FString& OutExtra, TArray<FString>& OutOptions, TArray<bool>& OutOwned) const;
	void GetMinimapPlots(TArray<FVector2D>& OutPositions, TArray<int32>& OutStates) const;
	FString GetCarName(int32 CarKind) const;
	int32 DailyPlotIncome() const;
	int32 OwnedPlotCount() const;
	int32 BuiltPlotCount() const;

	// Etappe 1: Bedürfnisse (Hunger/Schlaf/WC), Ausdauer, Charakter-Editor, Zigaretten, Pfandleihe & Feuerwehr-Einsätze!
	bool AreNeedsEnabled() const { return bNeedsEnabled; }
	void GetNeedsHudInfo(float& OutHunger, float& OutEnergy, float& OutBladder, float& OutStamina, bool& bOutShowStamina, int32& OutCigs, int32& OutFridge, int32& OutPawn) const;
	bool GetActiveFireCallHud(FString& OutTitle, FVector2D& OutPos) const;
	bool GetPendingFireCallHud(FString& OutTitle, int32& OutSecondsLeft) const;
	bool IsSundayMassDay() const { return (Day % 6) == 0; }
	FString GetAppearanceSummary() const;
	FString GetDorfboteHeadline() const;

	bool IsVisitOpen() const { return Phase == 0 && bVisitOpen && Visit >= 0; }
	void GetVisitHudInfo(FString& OutVisitorName, FString& OutText, bool& bOutChoice, FString& OutYes, FString& OutNo) const;

	bool IsChatting() const { return ChatWith >= 0; }
	void GetChatHudInfo(FString& OutName, int32& OutHearts, int32& OutStep, TArray<FString>& OutOptions, TArray<int32>& OutCodes) const;

	bool IsInJail() const { return Phase == 0 && bJail; }
	int32 GetJailDays() const { return JailDays; }

	// Online-Gast: dieselbe Stadt auf seinem Rechner bauen (nur Kulisse, ohne Spielablauf)
	static bool BuildGuestWorld(UWorld* World, TArray<FSTBRect>& OutSolids);

	ASTBGameMode();
	const FSTBTill& GetTill() const { return Till; }
	virtual void StartPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual APawn* SpawnDefaultPawnFor_Implementation(AController* NewPlayer, AActor* StartSpot) override;

	// Nur zum Prüfen mit Bildschirmfotos (Konsole: STBFoto an|tag|abend|liege|sitz), nicht im fertigen Spiel.
	UFUNCTION(Exec)
	void STBFoto(const FString& What);

private:
	TArray<FSTBStop> Stops;
	TArray<FSTBRider> Riders;
	int32 Money = 0;

	// Speicherplätze (0..2 -> Spielstand_1.txt .. Spielstand_3.txt)
	int32 SaveSlot = 0;
	FString SlotSection() const { return FString::Printf(TEXT("SmallTownBoss_Slot%d"), SaveSlot); }
	FString SlotFile(int32 Slot) const;
	void MigrateLegacySave();

	// Panne und Werkstatt
	float NextBreakdown = 20000.f; // erste Panne nach 200 Metern
	int32 BoltsDone = 0;
	int32 Turns = 0;      // Umdrehungen an der aktuellen Schraube
	bool bCloseUp = false;
	TWeakObjectPtr<ASTBBus> BusRef;

	// Leben im Bus
	TArray<AActor*> HandParts;
	TArray<AActor*> CigaretteParts;
	float FingerTime = 0.f;
	float SmokingTime = 0.f;
	int32 Ruf = 50;                // 0 bis 100
	bool bIndexFinger = false;     // mit Kindern nur der Zeigefinger
	int32 ChoiceSeat = -1;         // mit wem man gerade redet
	float ChoiceTime = 0.f;
	float TheftTime = 0.f;         // bis der Dieb zugreift
	bool bStolen = false;
	int32 Boarded = 0;
	bool bSeppSeen = false;
	bool bGoatLoose = false;
	float GoatTime = 0.f;
	float GoatX = 0.f;
	bool bGoatDay = false;         // nur manchmal fährt die Goaß mit
	int32 GoatAt = 3;              // nach so vielen Gästen steigt Sepp ein
	int32 SeppStops = 0;           // so viele Halte bleibt er noch sitzen
	float GoatEventTime = 0.f;
	int32 GoatEvents = 0;
	float StinkTime = 0.f;
	TArray<FVector2D> Piles;       // Haufen im Bus
	int32 Wipes = 0;

	// Fahrscheine
	bool bSaleOpen = false;
	float SaleTime = 0.f;          // wie lange der Gast schon wartet
	FSTBTill Till;
	int32 TillCents = 0;           // Münzrest in der Kassa
	bool bCursor = false;

	// Ereignisse während der Fahrt
	float EventTime = 45.f;
	int32 LastEvent = -1;
	int32 TeethId = -1;          // wem das Gebiss gehört, -1 = keins verloren
	FVector2D TeethAt;
	int32 HenId = -1;            // wem die Henne gehört
	float HenTime = 0.f;
	float HenX = 0.f;
	float DrunkTime = 0.f;
	int32 DrunkId = -1;
	float BellTime = 0.f;          // Haltewunsch läuft
	int32 BellId = -1;
	float NextBell = 70.f;
	int32 ParcelStop = -1;         // Packerl für diese Haltestelle
	float LateTime = 0.f;          // Nachzügler läuft noch

	// Taxi-Funkaufträge ("Bus und Taxi")
	int32 TaxiStage = 0;           // 0 keiner, 1 Funkangebot, 2 Abholung anfahren, 3 Fahrgast an Bord -> Ziel
	int32 TaxiFigure = -1;
	int32 TaxiFromStop = 0;
	int32 TaxiToStop = 1;
	int32 TaxiFare = 55;
	float TaxiTime = 0.f;
	float NextTaxiTime = 45.f;
	void UpdateTaxi(float DeltaSeconds, APlayerController* PC, ASTBBus* Bus, bool bAtWheel);
	void CheckTaxiStop(int32 StopIndex, ASTBBus* Bus);

	// Bus-Ausbau, Moderner Reisebus, Privat-Autos, Baugründe, Imperium & Personal
	int32 Upgrades = 0;
	bool bModernBus = false;
	int32 OwnedCars = 0;           // Bit 0 PKW, Bit 1 Lieferwagen, Bit 2 Traktor, Bit 3 Schwarze Limousine
	int32 ActiveCarKind = 0;       // 0 keines, 1..4 aktives geparktes Privatauto
	bool bDrivingPrivateCar = false;
	FVector ParkedCarLoc = FVector(1860.f, 760.f, 0.f);
	float ParkedCarYaw = 0.f;
	TWeakObjectPtr<AActor> ParkedCarActor;
	void RefreshParkedPrivateCar();
	void ParkCarAtHome();
	void CycleOwnedCar();
	void EnterPrivateCar(APlayerController* PC, ASTBWalker* Walker, ASTBBus* Bus);
	void ExitPrivateCar(APlayerController* PC, ASTBBus* Bus);
	void UpdatePrivateCarDrive(float DeltaSeconds, APlayerController* PC, ASTBBus* Bus);

	int32 PlotState[PlotCount] = {}; // 0 frei, 1 gekauft, 2..4 Vermiet-Haus, 10..14 Selbstbau-Wohnhaus (Stufen 1..5)
	int32 ActivePlotMenu = -1;       // -1 aus, 0..5 Baugrund, 100 Miet-Haus
	int32 HomeSlot = -1;             // -1 Elternhaus, 100 Miet-Haus, 0..5 Eigenes Haus auf Baugrund
	bool bRentedHouse = false;       // Miet-Haus in Bad Radau gemietet (85 €/Tag)
	int32 InsideOwnHouseSlot = -2;   // -2 draußen/Elternhaus, 100 Miet-Haus, 0..5 eigenes Haus betreten
	bool bStoreBrowse = false;       // Im Laden/Gebäude frei herumlaufen & Einrichtung ansehen
	TArray<TWeakObjectPtr<AActor>> PlotVisuals[PlotCount];
	TArray<TWeakObjectPtr<AActor>> OwnHouseVisuals;
	void RefreshAllPlots();
	void RebuildPlotVisual(int32 PlotIndex);
	void HandlePlotAction(int32 ActionIndex, ASTBWalker* Walker);
	void UpdatePlotMenu(APlayerController* PC, ASTBWalker* Walker);
	FVector GetActiveHomeDoor() const;
	FVector GetPlotDoorPos(int32 Slot) const;
	float GetPlotExitYaw(int32 Slot) const;
	void RebuildOwnHouseInterior(int32 StageLevel, const FString& Title);
	void EnterOwnHouse(int32 Slot, APlayerController* PC, ASTBWalker* Walker);
	void LeaveOwnHouse(APlayerController* PC, ASTBWalker* Walker);
	void UpdateOwnHouse(APlayerController* PC, ASTBWalker* Walker, ASTBBus* Bus);
	void ToggleRentHouse();

	// Charakter-Aussehen (Salon Nicole / Start / Third-Person)
	int32 CharOutfit = 0;         // 0 Alltag, 1 Bus-Uniform, 2 Tracht, 3 Feuerwehr, 4 Boss-Anzug
	int32 CharHair = 0;           // 0 Braun, 1 Blond, 2 Schwarz, 3 Rotbraun, 4 Silbergrau
	int32 CharHat = 0;            // 0 Keine, 1 Bus-Kappe, 2 Bauernhut, 3 Trachtenhut, 4 Feuerwehr-Helm
	bool bCharGlasses = false;
	int32 HaircutBonusDays = 0;   // +20 % Trinkgeld für 2 Tage nach Besuch bei Salon Nicole!
	void SyncPlayerAppearance();

	// Bedürfnisse (Hunger, Energie/Schlaf, WC), Trafik, Kühlschrank, Kettensäge & Pfandleihe-Handel
	bool bNeedsEnabled = true;
	float NeedHunger = 92.f;
	float NeedEnergy = 95.f;
	float NeedBladder = 12.f;
	int32 Cigarettes = 0;
	bool bHasNewspaper = false;
	int32 FridgeMeals = 2;
	bool bHasChainsaw = false;
	int32 PawnItems = 0;
	int32 PawnRatePct = 100;
	float PlayerSmokeLeft = 0.f;
	float SmokePuffCooldown = 0.f;
	bool bPlayerSeated = false;

	// Landschaft & Stimmung (STBScenery.cpp)
	struct FSTBPuff
	{
		TWeakObjectPtr<AActor> Actor;
		TWeakObjectPtr<class UMaterialInstanceDynamic> Mid;
		FVector Base = FVector::ZeroVector;
		FVector Size = FVector::ZeroVector;
		FLinearColor Color = FLinearColor::White;
		float Age = 0.f;
		float Speed = 0.1f;
		float Rise = 100.f;
		float Opacity = 0.2f;
	};
	TArray<FSTBPuff> Puffs;
	TArray<FVector> ChimneyTops;
	TWeakObjectPtr<AActor> Vegetation;
	struct FSTBWheels
	{
		TWeakObjectPtr<class UStaticMeshComponent> Mesh;
		FVector Last;
		float Way;
	};
	TArray<FSTBWheels> Wheels;
	UPROPERTY()
	TMap<int32, TObjectPtr<class UHierarchicalInstancedStaticMeshComponent>> Crowns;
	bool AddLeafCrown(const FVector& Base, float Scale, int32 ColorKind, bool bFir);
	void BuildMountains();
	void AddMound(const FVector2D& Center, float Radius, float Height, bool bRock);
	void BuildVegetation();
	void BuildAmbientSteam();
	AActor* SpawnSoftPuff(const FVector& At, const FVector& Size, const FLinearColor& Color, float Opacity, class UMaterialInstanceDynamic** OutMid = nullptr);
	void AddPuffEmitter(const FVector& At, int32 Count, const FVector& Area, const FVector& Size, float Rise, float Period, float Opacity, const FLinearColor& Color);
	void UpdatePuffs(float DeltaSeconds);
	AActor* SpawnLyingCharacter(const TCHAR* Token, const FVector& PadTop, const FVector& HeadDir, float WantedHeight);
	bool UpdateResting(APlayerController* PC, class ASTBWalker* Walker);
	FVector SeatedReturnPos = FVector::ZeroVector;
	FVector SeatedPos = FVector::ZeroVector;
	float SeatedYaw = 0.f;
	float PeeStreamTimer = 0.f;
	FVector PeeOrigin = FVector::ZeroVector;
	FVector PeeForward = FVector(1.f, 0.f, 0.f);
	TArray<TWeakObjectPtr<AActor>> PeeStreamParts;
	TWeakObjectPtr<AActor> PeePuddle;
	FString LastHeadline;
	void UpdateNeedsAndLife(float DeltaSeconds, APlayerController* PC, ASTBWalker* Walker);
	void UpdatePeeStream(float DeltaSeconds);
	void UseToilet(bool bPoop, ASTBWalker* Walker);
	void TryWildPee(ASTBWalker* Walker);
	void SmokeCigarette(ASTBWalker* Walker);
	void SleepToNextDay(APlayerController* PC, ASTBBus* Bus);

	// Samstag-12-Uhr-Probealarm, tägliche Kirchenglocken, Sonntagsmesse & 4 Feuerwehr-Einsätze
	int32 LastBellSlot = -1;
	bool bProbealarmDoneToday = false;
	bool bMassDoneToday = false;
	int32 ActiveFireCall = -1; // -1 keiner, 0 Baum, 1 Brand, 2 Entlaufenes Tier, 3 Hochwasser-Pumpe
	int32 PendingFireCall = -1; // -1 keine Anfrage; sonst wartet auf J (Annehmen) oder N (Ablehnen)
	float PendingFireTimer = 0.f;
	FVector FireCallPos = FVector::ZeroVector;
	float FireSirenTimer = 0.f;
	float FireAutoCooldown = 35.f;
	TArray<TWeakObjectPtr<AActor>> FireCallVisuals;
	void OfferFireCall(int32 Kind);
	void TriggerFireCall(int32 Kind);
	void ClearFireCall();
	void CompleteFireCall();
	void UpdateClockEventsAndFire(float DeltaSeconds, APlayerController* PC);
	int32 SavingsAccount = 0;
	int32 LoanWeek = 0;
	int32 OwnedBranches = 1;       // Bit 0 Bus, Bit 1 Wirtshaus, Bit 2 Werkstatt
	int32 HiredStaff = 0;          // Bit 0 Walter, Bit 1 Hanni, Bit 2 Toni, Bit 3 Alex
	bool bShop = false;
	bool bNotebook = false;
	bool bRegister = false;
	bool bEmpire = false;
	bool bNotebookRewarded = false;
	FString CompanyNames[3];
	TWeakObjectPtr<AActor> CompanySigns[3];
	int32 RenamingCompany = -1;
	FString RenameBuffer;
	TSharedPtr<class IInputProcessor> RenameInput;
	int32 TutorialStep = 7; // 0..6 aktiv, 7 = erledigt oder übersprungen
	bool bTutorialCollapsed = false;
	bool bTutorialSawTree = false;
	void SaveTutorial();
	void AdvanceTutorial(int32 MinNextStep);
	void UpdateTutorial(APlayerController* PC);
	void SetCompanyName(int32 Index, const FString& NewName);
	void RefreshCompanySigns();
	void StartCompanyRename(int32 Index);
	void UpdateCompanyRename(APlayerController* PC, int32 Code);
	FVector BusParkingLocation() const;
	float BusParkingYaw() const;
	int32 StaffBonus() const;
	void HandleEmpireAction(int32 ActionIndex);

	// KI-Gegenverkehr, Wetter & Straßenlaternen
	TArray<FSTBTrafficCar> TrafficCars;
	void ClearTraffic();
	void SpawnTraffic();
	void UpdateTraffic(float DeltaSeconds, ASTBBus* Bus);
	bool IsFigureInTraffic(int32 Figure) const;
	TArray<TWeakObjectPtr<AActor>> StreetLampBulbs;
	TArray<TWeakObjectPtr<AActor>> WeatherDrops;
	TArray<FVector> WeatherOffsets;
	int32 ActiveWeatherKind = 0;   // 0 klar, 1 Regen, 2 Schnee
	void UpdateWeather(float DeltaSeconds);

	// Sänger Franzi singt regelmäßig
	int32 FranziSongIndex = 0;
	// Franzi singt nur, wenn ihn jemand darum bittet
	bool bSongWanted = false, bFestAsked = false, bBusAsked = false, bStreetSong = false;
	int32 OutSongNo = 0;          // laufendes Lied im Freien: 0-11 Wirtshaus, 12-23 Dorffest
	FVector SongAt = FVector::ZeroVector; // wo er auf der Straße angestimmt hat
	float InnSingTime = 18.f;
	float TownSingCooldown = 0.f;
	int32 BusSongLine = -1, BusSongNo = 0;
	int32 FestSongLine = -1, FestSongNo = 0;
	float FestSongTime = 1.f;
	float SongStep = 4.4f; // Sekunden je Liedzeile (ein Lied zur selben Zeit)
	void UpdateFestSong(float DeltaSeconds, const FVector& Here);
	void SingFranziInBus(int32 FranziIndex, ASTBBus* Bus);

	// HUD-Status, Untertitel, Banner & Kompass
	FString HudPrompt;
	bool bHasGoal = false;
	FVector ActiveGoal = FVector::ZeroVector;
	FString ActiveGoalName;
	void SetPrompt(const FString& Text) { HudPrompt = Text; }

	FString SubtitleSpeaker;
	FString SubtitleText;
	FLinearColor SubtitleColor = FLinearColor::White;
	float SubtitleTimer = 0.f;
	void ShowSubtitle(int32 FigureOrVoice, const FString& Text, float Duration = 5.5f);

	FString BannerText;
	FColor BannerColor = FColor::Yellow;
	float BannerTimer = 0.f;

	void SetCursor(APlayerController* PC, bool bOn);
	void UpdateFun(float DeltaSeconds, APlayerController* PC, ASTBBus* Bus, bool bAtWheel);
	void StartRequest(ASTBBus* Bus);
	void CheckParcel(int32 StopIndex, ASTBBus* Bus);
	bool UseItem(int32 Item, ASTBBus* Bus);
	void ResetFun(ASTBBus* Bus);
	void UpdateShop(APlayerController* PC);
	int32 RandomAdult() const;
	int32 RiderById(int32 Id) const;
	int32 NextRiderId = 1;
	void Cash(int32 Cents);

	// Dialog mit dem Fahrer: Frage, Antwort, Nachfrage, Antwort
	int32 DlgStep = 0;             // 0 keiner, 1 erste Antwort, 2 Gast redet, 3 zweite Antwort
	int32 DlgIndex = 0;
	int32 DlgId = -1;
	float DlgTime = 0.f;
	TArray<int32> DlgDone;         // schon erlebt
	TArray<int32> DuoDone;
	void UpdateTalk(float DeltaSeconds, APlayerController* PC, ASTBBus* Bus, bool bAtWheel);
	int32 NextStopIndex() const; // nächster Halt laut Fahrplan, -1 = keiner
	int32 ControlSeat = -1;        // wer gerade ohne Fahrschein erwischt wurde
	float ControlTime = 0.f;
	float FastTime = 0.f;          // wie lange schon zu schnell
	bool bSpeedWarned = false;
	float PrevSpeed = 0.f;
	float JoltCooldown = 0.f;
	float AnnounceCooldown = 0.f;

	// Ton, Tag und Nacht, Gepäck
	UPROPERTY()
	ASTBAudio* Audio = nullptr;

	TArray<TWeakObjectPtr<ADirectionalLight>> Lights;
	UPROPERTY()
	TArray<UObject*> LookAssets; // gefundene Figurenmodelle, damit Unreal sie nicht wegräumt
	TWeakObjectPtr<class ASkyLight> SkyLightRef;
	TWeakObjectPtr<AExponentialHeightFog> FogRef;
	TArray<TWeakObjectPtr<class UPointLightComponent>> TownLampLights;
	TArray<TWeakObjectPtr<class UMaterialInstanceDynamic>> BuildingWindowMIDs;
	float WorldClockHours = 10.5f;
	float CurrentNightFactor = 0.f;
	float LastSkyRecaptureHour = -10.f;
	int32 DailyWeather = 0; // 0 Sonnig, 1 Alpen-Morgennebel, 2 Regen, 3 Schneefall
	bool bNight = false;
	bool bFahrerin = false;
	int32 Station = 0;             // 0 Radio aus
	float NewsTime = 8.f;
	bool bCaughtNews = false;
	bool bEscapedNews = false;
	bool bPrevDoor = false;
	float BleatTime = 3.f;
	float HornCooldown = 0.f;
	int32 SuitcaseState = 0;       // 0 keiner, 1 steht im Gang, 2 verstaut
	int32 StrollerState = 0;
	FVector2D SuitcaseAt;
	FVector2D StrollerAt;
	float SuitcaseShownX = 0.f;
	float StrollerShownX = 0.f;

	// Leben im Bus: Gespräche, Zurufe, Unfug
	FSTBConvo Convos[2];
	TArray<int32> Hearts;          // Freundschaft je Figur, 0 bis 5
	TArray<int32> Talks;           // wie oft schon geplaudert
	TArray<int32> LineCount;       // damit sich Sätze nicht gleich wiederholen
	float ChatTime = 2.f;
	float QuestionTime = 60.f;     // bis zur nächsten Frage an den Fahrer
	float QuestionOpen = 0.f;
	int32 QuestionIndex = 0;
	int32 QuestionSeat = -1;
	float TalkBonus = 0.f;
	float BallTime = 0.f;
	int32 BallFrom = 0;
	int32 BallTo = 0;

	// Spieltag
	int32 Phase = 0;       // 0 Kinderzimmer, 1 Schicht, 2 Abrechnung
	bool bStarted = false;
	int32 Day = 1;
	int32 Account = 500;
	int32 Debt = 80000;
	int32 Arrears = 0;     // offener Rest aus den Vorwochen
	int32 Route = 0;
	int32 Progress = 0;    // geschaffte Halte
	int32 DayRides = 0;
	float ShiftSeconds = 0.f;
	TArray<float> Timetable; // Sollzeit je Halt, in Sekunden seit Schichtbeginn
	float Excused = 0.f;     // Pannenzeit zählt nicht als Verspätung
	int32 OnTime = 0;        // pünktliche Halte heute
	float EndArmed = 0.f;
	bool bNightOverride = false;
	bool bNewGameArmed = false;
	FString Report;

	TWeakObjectPtr<ASTBWalker> HomeWalker; // du, solange du daheim bist
	bool bAtPC = false;                    // Routenwahl am PC offen
	bool bThiefSeen = false;               // höchstens ein Dieb je Schicht
	int32 PapaLine = 0;
	int32 MamaLine = 0;

	// Spielstart und Stadt zu Fuß
	int32 SetupStep = 0;                   // 0 Figur, 1 Geschichte, 2 Branche

	// Fähigkeitenbaum, je fünf Stufen: 0 Schmäh und 3 Lebensart für alle, 1 Handwerk und 2 Geschäft je nach Branche
	int32 SkillLevel[4] = { 0, 0, 0, 0 };
	bool bSkillMenu = false;  // Baum offen (Umschalt+F), das Spiel steht solange
	bool bCursorBefore = false;
	int32 MenuPage = -1;      // -1 zu, 0 Hauptmenü, 1 Slot-Auswahl Neues Spiel, 2 Einstellungen, 3 Steuerung, 4 Slot-Auswahl Laden, 5 Dorf-Register
	int32 MenuReturnPage = -1;
	bool bMenuAtStart = false;
	int32 VolumeStep = 5;     // 0..5, je 20 Prozent
	int32 MouseStep = 2;
	void LoadSettings();
	void OpenMenu(APlayerController* PC, bool bAtStart);
	void CloseMenu(APlayerController* PC);
	bool UpdateMenu(APlayerController* PC, ASTBBus* Bus); // true = Menü offen
	bool UpdateTree(APlayerController* PC); // true = der Baum ist offen, sonst nichts tun
	int32 XP = 0;                              // Erfahrungspunkte aus der Arbeit
	int32 SkillSum() const { return SkillLevel[0] + SkillLevel[1] + SkillLevel[2] + SkillLevel[3]; }
	int32 DayBonus() const; // was die Fähigkeiten jeden Tag einbringen
	// Handwerk einer Branche: zählt nur, wenn es die eigene ist (0 Bus, 1 Wirtshaus, 2 Werkstatt)
	bool Craft(int32 ForBranch, int32 Step) const { return Branch == ForBranch && SkillLevel[1] >= Step; }
	void AddXP(int32 Amount);
	bool UpdateSkills(APlayerController* PC);   // true = etwas gelernt
	void SaveSkills();
	int32 WeekDue(int32 Week) const;

	// Film am Anfang und Aufwachen
	int32 FilmShot = 0;
	int32 FilmReturn = -1;    // Film nur angeschaut: danach zurück zu dieser Phase und ins Menü
	float SceneTime = 0.f;
	float SceneLength = 0.f;
	bool bFilmVideo = false;
	bool bFilmVideoStarted = false;
	TWeakObjectPtr<AActor> FilmCamera;
	UPROPERTY()
	UMediaPlayer* FilmPlayer = nullptr;
	UPROPERTY()
	UMediaTexture* FilmVideoTexture = nullptr;
	UPROPERTY()
	UMediaSoundComponent* FilmSound = nullptr;
	int32 WakeLine = -1;
	float WakeElapsed = 0.f;
	FSTBPuppet WakeMum;
	TWeakObjectPtr<AActor> WakeCamera;
	void StartFilm(APlayerController* PC);
	void StopFilmMedia();
	void UpdateFilmCamera();
	void ShowShot();
	void UpdateFilm(float DeltaSeconds, APlayerController* PC);
	void StartWake(APlayerController* PC);
	void SayWakeLine();
	void UpdateWake(float DeltaSeconds, APlayerController* PC);
	void EndWake(APlayerController* PC);
	int32 StoryId = 0;                     // 0 Erbe, 1 Heimkehrer, 2 Lottogewinn
	bool bHaveSave = false;
	bool bOutside = false;
	int32 PlannedRoute = -1;               // am PC gewählt, Start erst beim Bus
	// Gespräch zu Fuß (Stadt und daheim)
	int32 ChatWith = -1;                   // Figur, -1 = niemand
	FVector ChatPos;
	int32 ChatStep = 0;                    // 0 Thema, 1 erste Antwort, 2 Nachfrage folgt, 3 zweite Antwort
	int32 ChatTree = 0;
	TArray<int32> ChatCount;               // je Figur und Thema: welcher Satz als Nächstes kommt
	void StartChat(int32 Figure, const FVector& At);
	void UpdateChat(APlayerController* PC, const FVector& Here);
	void SayTown(const TCHAR* Text);
	TArray<FSTBRect> Solids;               // Häuser: hier kann man nicht durch
	void BuildStreetLife();

	// Figuren: alle mit Mund, der sich beim Sprechen bewegt
	TArray<FSTBPuppet> Puppets;
	FSTBPuppet SpawnPuppet(const FVector& Base, float Yaw, int32 Figure, bool bSitting);
	bool SpawnModel(FSTBPuppet& Puppet, const FVector& Base, float Yaw, int32 Figure, bool bSitting = false); // STBModels.cpp
	bool SpawnDriverModel(int32 Figure, TArray<TWeakObjectPtr<AActor>>& OutParts, TArray<FVector>& OutOffsets, TArray<float>& OutYawOffsets, const FVector& SeatOffset, float WantedHeight); // STBModels.cpp
	bool SpawnTownMesh(const TCHAR* Key, const FVector& Base, float Yaw, float TargetDepth, float TargetWidth, float TargetHeight, int32 VariantIndex = 0, bool bWithCollision = true, AActor** OutSpawned = nullptr); // STBModels.cpp
	bool SpawnVehicleMesh(const TCHAR* Key, TArray<TWeakObjectPtr<AActor>>& OutParts, TArray<FVector>& OutOffsets, TArray<float>& OutYawOffsets, float TargetLength, float TargetWidth, float TargetHeight, int32 VariantIndex = 0); // STBModels.cpp
	bool SpawnPropMesh(const TCHAR* Key, const FVector& Base, float Yaw, float TargetHeight, int32 VariantIndex = 0); // STBModels.cpp
	AActor* SpawnPropActor(const TCHAR* Key, const FVector& Base, float Yaw, float TargetHeight, int32 VariantIndex = 0); // STBModels.cpp
	static void SitDown(AActor* Actor, const FVector& Seat);
	AActor* SpawnExtraCharacter(const TCHAR* Token, const FVector& Base, float Yaw, float WantedHeight, const TCHAR* AnimKeyword = TEXT("Idle")); // STBModels.cpp
	bool SpawnStrollingVillager(const TCHAR* Token, const FVector& StartPos, const FVector& EndPos, float WantedHeight, float WalkSpeed, FSTBExtraWalker& OutWalker); // STBModels.cpp
	USkeletalMesh* FindAnimalMesh(const TCHAR* Key); // STBModels.cpp
	TArray<FSTBExtraWalker> ExtraWalkers;
	void SpawnExtraCrowd();
	void UpdateExtraCrowd(float DeltaSeconds);
	// Springbrunnen: Wasserstrahlen aus vielen Tropfen
	struct FSTBJet { FVector From; FVector Velocity; float Time = 1.f; };
	TArray<FSTBJet> Jets;
	TWeakObjectPtr<class UInstancedStaticMeshComponent> Spray;
	float SprayClock = 0.f;
	void AddJet(const FVector& From, const FVector& To, float Rise);
	void UpdateFountains(float DeltaSeconds);
	void AddVehicleInterior(TArray<TWeakObjectPtr<AActor>>& OutParts, TArray<FVector>& OutOffsets, TArray<float>& OutYawOffsets, int32 Kind);
	TArray<FSTBAnimal> TownAnimals;
	TArray<TWeakObjectPtr<AActor>> WinterProps;
	TWeakObjectPtr<AActor> Maibaum;
	void SpawnTownAnimal(int32 Kind, const FVector& Home, float Radius, const TCHAR* CustomKey = nullptr);
	void UpdateAnimals(float DeltaSeconds);
	void RefreshWinterProps();
	void RemovePuppet(int32 Figure, const FVector& Near);
	void AnimateMouths(float DeltaSeconds);
	float MouthClock = 0.f;

	// Läden zum Hineingehen und Einkaufen
	int32 Store = -1;                      // in welchem Laden du bist, -1 = keinem
	TArray<bool> StoreBuilt;
	TMap<int32, TArray<struct FSTBRect>> StoreBlocks;
	TArray<struct FSTBRect> RoomBlocks;
	TArray<struct FSTBRect> OwnHouseBlocks;
	int32 Goods = 0;                       // Anschaffungen: 1 Herd, 2 Sessel, 4 Kühlung
	bool bFit = false;                     // gestärkt: heute schneller zu Fuß
	TArray<int32> BoughtToday;             // was nur einmal am Tag wirkt
	int32 BoughtDay = 0;
	void EnterStore(int32 Which, APlayerController* PC, ASTBWalker* Walker);
	void BuildStore(int32 Which);
	void UpdateStore(APlayerController* PC, ASTBWalker* Walker);
	void BuyItem(int32 Item, ASTBWalker* Walker);

	// Zu zweit an einem PC: geteilter Bildschirm
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;
	TWeakObjectPtr<APlayerController> MateControl;
	TWeakObjectPtr<ASTBWalker> MatePawn;
	TWeakObjectPtr<AActor> MateView;       // worauf der zweite Bildschirm gerade schaut
	void ToggleMate(APlayerController* PC);
	void UpdateMatePlayer(APlayerController* PC);

	// Werkstatt und Abschleppdienst
	bool bGarage = false;
	bool bGarageOpen = false;
	bool bGarageBuilt = false;
	FSTBLift Lifts[2];
	int32 JobsTotal = 0;
	int32 JobsCome = 0;
	int32 JobsDone = 0;
	int32 JobsLost = 0;
	int32 Tows = 0;                        // gelungene Abschleppfahrten
	int32 PartCost = 0;
	int32 Hand = -1;                       // Ersatzteil in der Hand
	int32 PayLift = -1;
	float NextJob = 0.f;
	int32 Calls = 0;                       // wie oft heute schon das Telefon ging
	int32 Tow = 0;                         // 0 nichts, 1 Telefon, 2 hinfahren, 3 aufgeladen
	int32 TowLift = -1;
	int32 TowPlace = 0;
	int32 TowFigure = 0;
	float TowTime = 0.f;
	FSTBModel Truck;
	FSTBModel Towed;
	void BuildGarage();
	void EnterGarage(APlayerController* PC, ASTBWalker* Walker);
	void WalkInGarage(ASTBWalker* Walker, const FVector& At, float Yaw);
	void LeaveGarage(APlayerController* PC, ASTBWalker* Walker);
	void ClearGarage();
	void StartGarageShift();
	void UpdateGarage(float DeltaSeconds, APlayerController* PC, ASTBWalker* Walker, ASTBBus* Bus);
	void UpdateDriving(float DeltaSeconds, APlayerController* PC, ASTBWalker* Walker);
	void CarArrives(int32 Index, int32 Figure, bool bBus);
	void OwnBusArrives(int32 Index);
	void GarageWalls(ASTBWalker* Walker);

	// Spielkreislauf: Morgenpost, Story, Tagesereignis, Zustand vom Bus
	int32 BusHealth = 100;                 // 0 bis 100 Prozent
	int32 StoryDone = 0;                   // schon erlebte Szenen, ein Bit je Szene
	int32 StoryChoice = 0;                 // Bit gesetzt: mit Ja beantwortet
	int32 DayEvent = 0;                    // 0 normal, 1 Markttag, 2 Regen, 3 Feuerwehrfest, 4 Glatteis
	int32 LastProfit = 0;                  // gestern übrig geblieben
	int32 Visit = -1;                      // wer heute an der Haustür klopft (Eintrag in der Liste)
	bool bVisitOpen = false;               // Tür ist offen, die Person steht da
	TWeakObjectPtr<AActor> DoorGap;
	void OpenDoor();
	void UpdateVisit(APlayerController* PC);
	void CloseDoor();
	int32 Ending = 0;                      // 1 verkauft, 2 schuldenfrei, 3 angekommen
	FString Mail;
	void OpenMorning();
	void UpdateMorning(APlayerController* PC);
	void RollDayEvent();
	int32 DayTrade(int32 Amount) const;    // Umsatz mit Tagesereignis
	void EmptyLift(int32 Index);
	void EndGarageDay(APlayerController* PC, ASTBBus* Bus);
	bool RunTill(APlayerController* PC, int32 Payer); // Münzautomat bedienen, wahr wenn bezahlt

	// Wirtshaus
	int32 Branch = 0;                      // 0 Bus und Taxi, 1 Wirtshaus, 2 Werkstatt
	bool bInn = false;                     // du bist im Wirtshaus
	bool bInnOpen = false;                 // Schicht läuft
	bool bHanniRuns = false;               // Hanni führt das Wirtshaus selbst (feste Öffnungszeiten)
	bool bWantShift = false;               // Spieler will selbst arbeiten
	static constexpr float InnOpensAt = 8.f, InnClosesAt = 23.f;
	bool IsInnHours() const { return WorldClockHours >= InnOpensAt && WorldClockHours < InnClosesAt; }
	void OpenForHanni();
	// Häuser im Stil der Wirtsstube
	bool SpawnInnStyleHouse(const TCHAR* Key, const FVector& Base, float Yaw, float Depth, float Width, float TargetHeight, int32 Variant, bool bSolid, AActor** OutSpawned);
	UFUNCTION()
	void DropHouseWall(AActor* House);
	TMap<FString, class UMaterialInstanceDynamic*> HouseMaterials;
public:
	class UMaterialInterface* FarbMat(const TCHAR* Surface, const FLinearColor& Color, float Rough, float Glow);
private:
	TArray<TWeakObjectPtr<class UMaterialInstanceDynamic>> HouseGlow;
	// Stammtisch: sitzt nur bei offenem Wirtshaus da und spielt Karten
	TArray<TWeakObjectPtr<AActor>> StammProps, StammPoses, StammFans, StammPlayed;
	float CardClock = 0.f;
	void UpdateStammtisch(float DeltaSeconds);
	TWeakObjectPtr<AActor> SeatPoses[3];
	void UpdateSeatedArms();
	bool IsStoreOpen(int32 Which) const;
	FString StoreHoursText(int32 Which) const;
	const TCHAR* StoreLine(int32 Which, int32 Kind) const; // 0 Begrüßung, 1 Dank, 2 Gerede
	float StoreChatTimer = 0.f;
	struct FBeacon { TWeakObjectPtr<AActor> Owner, Lamp; TWeakObjectPtr<class UPointLightComponent> Light; float Phase = 0.f; };
	TArray<FBeacon> Beacons;
	float BeaconClock = 0.f, PoliceTimer = 0.f;
	TArray<TWeakObjectPtr<AActor>> PoliceVisuals;
	AActor* SpawnBeacon(const FVector& At, float Yaw);
	void UpdateBeacons(float DeltaSeconds);
	void CallPolice(const FVector& At);
	void CloseForHanni();
	bool bInnBuilt = false;
	FSTBTable Tables[3];
	TArray<TWeakObjectPtr<AActor>> TableServed[3][5]; // Gedeck je Tisch und Bestellung, sichtbar erst nach dem Servieren
	int32 WalkingGuest = -1;                          // immer nur einer ist unterwegs (3 = Wirtin Hanni)
	TArray<FVector2D> HanniPath;
	FVector2D HanniPos = FVector2D(350.f, 40.f);
	int32 HanniTable = -1;                            // worum sie sich kümmert: Tisch 0 bis 2, 3 = Stammtisch
	int32 HanniJob = 0;                               // 0 Bestellung, 1 bringen, 2 kassieren, 3 hinauswerfen, 4 Stammtisch
	int32 HanniPhase = 0;                             // 0 frei, 1 zur Schank/zum Herd, 2 richtet her, 3 wartet, 4 hin, 5 zurück
	float HanniBusy = 0.f;
	float RoundWait = 0.f;
	float HanniBusyFull = 1.f;
	float WorkClock = 0.f;
	TWeakObjectPtr<AActor> HanniPose, HanniSpoon, HanniMug, HanniStream, HanniFoam;
	TArray<TWeakObjectPtr<AActor>> HanniSteam, HanniCarried;
	class ASkeletalMeshActor* HanniBody() const;
	void StartHanniWork(bool bFood);
	void AnimateHanniWork(float DeltaSeconds, bool bFood, float Progress);
	void EndHanniWork();
	void CarryHanni(int32 Kind);
	int32 SongLine = -1, SongCount = 0;  // Franzis Lied: laufende Zeile, wie viele schon gesungen
	int32 TalkLine = -1, TalkCount = 0;  // Wortwechsel am Stammtisch
	void UpdateInnTalk(float DeltaSeconds);
	bool bCarriesPlate = false;
	void MoveCarried();
	class UPoseableMeshComponent* MakeHanniPose();
	TArray<int32> Tray;                    // was du gerade trägst
	int32 WeekMenuId = 0;                  // Wochenmenü 0 bis 2
	int32 MenuWeek = 0;                    // Woche, für die es gewählt ist
	int32 GuestsTotal = 0;
	int32 GuestsCome = 0;
	int32 GuestsServed = 0;
	int32 GuestsLost = 0;
	int32 Brawls = 0;
	int32 InnDamage = 0;
	float NextGuest = 0.f;
	float PourLevel = 0.f;
	int32 PourKind = -1;
	int32 PanDish[2] = { -1, -1 };
	float PanTime[2] = { 0.f, 0.f };
	int32 PayTable = -1;
	int32 RoundOrder = -1;                 // Stammtisch hat Durst
	float RoundTime = 0.f;
	float BanterTime = 0.f;
	int32 BanterNext = 0;
	float LeaveArmed = 0.f;
	void BuildInn();
	void EnterInn(APlayerController* PC, ASTBWalker* Walker);
	void LeaveInn(APlayerController* PC, ASTBWalker* Walker);
	void ClearInn();
	void StartInnShift();
	void UpdateInn(float DeltaSeconds, APlayerController* PC, ASTBWalker* Walker, ASTBBus* Bus);
	void UpdateTables(float DeltaSeconds, APlayerController* PC);
	void UpdatePaying(APlayerController* PC, ASTBWalker* Walker);
	void GuestSays(int32 Figure, const TCHAR* Text);
	void EmptyTable(int32 Index);
	void PlayGuest(int32 Index, bool bWalk);
	void WalkGuest(int32 Index, float DeltaSeconds);
	void TakeOrder(int32 Index);
public:
	static float FootGap(const class USkeletalMeshComponent* Mesh, float FloorZ); // Abstand der Sohle zum Boden
	static void KeepFeetOnFloor(AActor* Actor, float FootHeight); // Füße beim Stehen und Gehen auf den Boden
	void ServeTable(int32 Index);
	void UpdateHanni(float DeltaSeconds);
	void MoveHanni(const FVector2D& Step, float Yaw);
	void AnimateHanni(bool bWalk);
	void ShowServed(int32 Index, int32 Kind); // Kind -1: alles abräumen
	void EndInnDay(APlayerController* PC, ASTBBus* Bus);
	void FinishDay(APlayerController* PC, ASTBBus* Bus);
	void UpdateSetup(APlayerController* PC);
	void UpdateTown(APlayerController* PC, ASTBWalker* Walker, ASTBBus* Bus);
	void GoOutside(ASTBWalker* Walker);
	void GoInside(APlayerController* PC, ASTBBus* Bus);

	// Liebe, Familie, eigenes Haus (STBLife.cpp)
	int32 LovePartner = -1;                    // Figur, -1 = ledig
	int32 LoveStage = 0;                   // 1 Date, 2 Paar, 3 zusammengezogen, 4 verheiratet
	int32 LoveDay = 0;                     // Tag des letzten Schritts
	int32 BabyDay = 0;                     // ab diesem Tag ist das Baby da, 0 = keins
	int32 HouseMask = 0;                   // ein Bit je Bauteil
	int32 WallColor = 0;
	int32 RoofColor = 0;
	bool bBuildMenu = false;
	int32 HomePartner = -1;                // wer als Figur im Haus steht
	int32 HouseSolidStart = -1;
	TArray<TWeakObjectPtr<AActor>> HousePieces;
	TArray<TWeakObjectPtr<AActor>> TownNames; // Namensschilder der Leute auf der Straße
	TArray<bool> TownAway;
	TArray<FSTBStroll> TownStroll;
	void MoveTown(float DeltaSeconds);
	void PosePuppet(FSTBPuppet& Puppet, const FVector& Base, float Yaw, int32 Motion); // STBModels.cpp
	void UpsetPerson(int32 Figure);
	void Gesture(int32 Figure, int32 Motion); // eine Geste, während jemand redet
	TArray<int32> GiftDay;
	void SaveLife();
	void LoadLife();
	void ResetLife();
	int32 LifeBonus() const;
	void BuyPart(int32 Part);
	void RefreshHouse();
	void RefreshPeople();
	void RefreshLife();
	void CloseBuild(APlayerController* PC);
	bool UpdateHome(APlayerController* PC, ASTBWalker* Walker, const FVector& Here);
	void SetTownWalls(ASTBWalker* Walker);
	FString LoveOptions(int32 Figure) const;
	void GiveGift(int32 Figure);
	void LoveStep(int32 Figure);

	// Polizei, Jahreszeiten, Feste, Bitten, Steuer (STBWorld.cpp)
	int32 Offences = 0;
	int32 OffenceDay = 0;
	bool bJail = false;
	bool bJailBuilt = false;
	bool bJailWorked = false;
	int32 JailDays = 0;
	int32 ErrandFrom = -1;                 // wessen Bitte läuft
	int32 ErrandDoneLow = 0;
	int32 ErrandDoneHigh = 0;
	int32 SeasonProfit = 0;
	int32 TaxDay = 0;
	TWeakObjectPtr<AActor> GroundActor;
	TArray<TWeakObjectPtr<AActor>> SeasonPieces;
	void SaveWorld();
	void LoadWorld();
	void ResetWorld();
	int32 Season() const;
	bool IsFestDay() const;
	void RefreshWorld();
	void WorldMorning();
	void RollDailyWeather();
	const TCHAR* WeatherName() const;
	void UpdateDayNight(float DeltaSeconds, APlayerController* PC, ASTBBus* Bus);
	bool UpdateFest(APlayerController* PC, ASTBWalker* Walker, const FVector& Here);
	bool UpdatePolice(APlayerController* PC, ASTBWalker* Walker, const FVector& Here);
	void GoToJail(APlayerController* PC, ASTBWalker* Walker);
	void UpdateJail(APlayerController* PC, ASTBWalker* Walker, ASTBBus* Bus);
	int32 TownPersonNear(const FVector& Here, float Radius, int32 Figure) const; // -1 = niemand
	FString ErrandOption(int32 Figure) const;
	void DoErrand(int32 Figure);

	UPROPERTY()
	AActor* Marker = nullptr;

	void BuildRoom();
	void EnterRoom(APlayerController* PC, ASTBBus* Bus, bool bGreet = false);
	void UpdateRoom(float DeltaSeconds, APlayerController* PC, ASTBBus* Bus);
	void StartShift(int32 NewRoute, APlayerController* PC, ASTBBus* Bus);
	void UpdateShift(float DeltaSeconds, APlayerController* PC, ASTBBus* Bus);
	void EndDay(APlayerController* PC, ASTBBus* Bus);
	void ResetBus(ASTBBus* Bus);
	void SetNightTime(bool bNewNight, ASTBBus* Bus);
	void NewGame();
	void LoadGame();
	void SaveGame() const;
	void CountStop(int32 StopIndex, ASTBBus* Bus);
	FString ClockText(float Seconds) const;

	void UpdateCrowd(float DeltaSeconds, APlayerController* PC, ASTBBus* Bus, bool bAtWheel);
	float Chatter(int32 RiderIndex, const FString& Text, int32 VoiceId, int32 Slot, ASTBBus* Bus);
	void Animate(int32 RiderIndex, int32 Anim, float Seconds);
	void Quiet();
	int32 RiderAt(int32 Seat) const;
	int32 FindFigure(int32 Figure) const;
	bool HasKids() const;
	bool AddRider(int32 Figure, int32 From, ASTBBus* Bus);
	void Board(int32 StopIndex, ASTBBus* Bus);
	void Annoy(int32 RiderIndex, int32 Amount, ASTBBus* Bus);
	void AddRuf(int32 Amount);
	void Speak(int32 RiderIndex, const FString& Text, ASTBBus* Bus);
	void SayAsDriver(const FString& Text);
	void Tell(const FString& Text, const FColor& Color);
	void UpdateRiders(float DeltaSeconds, APlayerController* PC, ASTBBus* Bus);
	void UpdateSound(float DeltaSeconds, APlayerController* PC, ASTBBus* Bus);
	void UpdateTickets(float DeltaSeconds, APlayerController* PC, ASTBBus* Bus, bool bAtWheel);
	void UpdateGoat(float DeltaSeconds, ASTBBus* Bus);
	bool HasCustomer() const;
	void Arrive(int32 StopIndex, ASTBBus* Bus);
	void BuildHands();
	void UpdateGestures(float DeltaSeconds, APlayerController* PC, ASTBBus* Bus, class ASTBWalker* Walker);
	void UpdateInside(APlayerController* PC, ASTBWalker* Walker, ASTBBus* Bus);
	void StandUp(APlayerController* PC, ASTBBus* Bus);
	void UpdateOnFoot(APlayerController* PC, ASTBWalker* Walker, ASTBBus* Bus);
	void LeaveBus(APlayerController* PC, ASTBBus* Bus);
	void EnterBus(APlayerController* PC, ASTBWalker* Walker, ASTBBus* Bus);
	void FinishRepair(ASTBBus* Bus);
	void UpdateBreakdown(float DeltaSeconds, APlayerController* PC, ASTBBus* Bus);
	void BuildWorkshop();
	void BuildTown();
	void SpawnLight();
	void AddWaiting(int32 StopIndex, int32 Count);
};
