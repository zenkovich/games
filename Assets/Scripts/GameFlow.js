// Rules and flow of the game: menu, levels taken stage by stage, shots, coins, shop, progress, quality and cheats.

include("Scripts/GameFlow/GameFlowRules.js");
include("Scripts/GameFlow/GameFlowLevel.js");
include("Scripts/GameFlow/GameFlowShop.js");
include("Scripts/GameFlow/GameFlowBonuses.js");
include("Scripts/GameFlow/GameFlowPlays.js");
include("Scripts/GameFlow/GameFlowMenu.js");
include("Scripts/GameFlow/GameFlowTutorials.js");
include("Scripts/GameFlow/GameFlowCamera.js");
include("Scripts/GameFlow/GameFlowProgress.js");
include("Scripts/GameFlow/GameFlowCheats.js");
include("Scripts/GameFlow/GameFlowLiveOps.js");
include("Scripts/GameFlow/GameFlowPacks.js");
include("Scripts/GameFlow/GameFlowPurchases.js");
include("LiveOps/Migrations.js");

GameFlow = class GameFlow extends o2.Component
{
    constructor()
    {
        super();

        this.castle = new o2.LinkRefActor();      // Actor with the Castle component
        this.battery = new o2.LinkRefActor();     // Actor with the WeaponController component
        this.player = new o2.LinkRefActor();      // Root of the camera and the battery, moved to frame the barrier
        this.hud = new o2.LinkRefActor();         // Actor with the GameHud script
        this.cheatCorner = new o2.LinkRefActor(); // Actor with the AimArea of the corner that opens the cheats
        this.cheatTabs = new o2.LinkRefActor();   // Actor with the AimArea of the cheats' tab strip
        this.field = new o2.LinkRefActor();       // Actor with the AimArea of the field (a tap ends the hold)
        this.view = new o2.LinkRefActor();        // Pivot of the camera with the AnimationComponent of its views
        this.cameraRig = new o2.LinkRefActor();   // Camera rig with the AnimationComponent of its shakes
        this.strip = new o2.LinkRefActor();       // Actor with the AimArea over the weapon dock
        this.list = new o2.LinkRefActor();        // Actor with the AimArea over the menu list
        this.director = new o2.LinkRefActor();    // The 3D camera with the ViewDirector
        this.effects = new o2.LinkRefActor();     // Actor with the EffectPool
        this.levels = new o2.AssetRefDataAsset(); // Config of the levels

        this.startLevel = 1;
        this.seedStep = 7919;        // Seeds of the levels go by this step

        this.stageGoal = 0.625;      // Share of each structure knocked out that takes a stage (config default)
        this.settleDelay = 3.0;      // Seconds after the last shot has landed before the level is judged
        this.burnStall = 4.5;        // ... while fire or acid still eats the castle: seconds it gives way no more
        this.winDelay = 1.2;         // Seconds the fall of the last stage is shown before the result window
        this.settleTime = 1.6;       // Real seconds the decisive hit plays out before the stage is finished off
        this.burstDelay = 0.45;      // Real seconds between the charges at its foot going off and its fall
        this.holdTime = 3.0;         // Real seconds the camera holds still on a fallen stage once its dust has settled
        this.holdSkip = 0.25;        // A tap on the field ends the hold after this many seconds of it
        this.nextFlashDelay = 0.9;   // Real seconds after arriving at the next stage before its structures blink
        this.moveTime = 1.8;         // Seconds the battery travels to the next stage at least ...
        this.hurrySeconds = 0.55;    // A tap finishes the travel in this many seconds, as the camera's
        this.moveTimeMax = 3.0;      // ... and at most
        this.moveSpeed = 1500;       // World units a second it travels with between the two
        this.moveRise = 420;         // How high the camera rises over the way ...
        this.moveRiseShare = 0.12;   // ... and more by this share of the way's length
        this.chargesWait = 6.0;      // Seconds the stuck charges wait for the detonation once the ammo is out
        this.lostShotWait = 3.5;     // Seconds after the last shot the shots still in the air stop being waited for
        this.cheatHold = 0.7;        // Seconds of a press on the corner that open the cheats

        this.cameraFov = 64;         // Vertical view angle of the 3D camera, degrees
        this.cameraBack = 800;       // How far behind the player root the camera stands
        this.cameraHeight = 320;     // Height of the camera above the ground
        this.viewMargin = 1.15;      // The view at the barrier front is this much wider than the barrier
        this.topViewAngle = 27;      // Angle above the horizon the barrier top may reach, degrees
        this.fireNear = 1900;        // Open ground between the battery and the front of a small stage
        this.fireWidth = 0.45;       // ... and more of it by this share of the stage's width
        this.fireReach = 2650;       // The lobbing weapons reach this far: the middle of the stage stays within it
        this.fireMin = 1250;         // The battery never stands closer than this to the stage
        this.lobRange = 2940;        // Farthest the slowest lobbing weapon reaches on flat ground: less uphill
        this.lobAim = 0.35;          // ... at this share of the stage's height, from the muzzle height below
        this.muzzleHeight = 100;
        this.sightMargin = 35;       // The line of fire to a stage's foot passes at least this high over the ground
        this.steepStand = 80;        // The ground under the battery rises or falls less than this over 150 units
        this.waterGround = -20;      // Ground lower than this is under water: the battery does not stand there
        this.rubbleMargin = 260;     // Rubble this close to the battery and the camera behind it is cleared away
        this.lineReach = 250;        // Stages whose fronts stand this close to the one in play are framed with it

        // Camera pivot state per weapon: high for the lobbing ones, close for the harpoon
        this.weaponViews = { mortar: "high", catapult: "high", cluster: "high", fire: "high", acid: "high",
                             nuke: "high", harpoon: "close" };
        this.defaultView = "low";
        this.viewBlend = 0.6;        // Seconds the camera moves between the views

        // Shows of the big moments: the camera flies around the barrier in slow motion
        this.showSeconds = 3.6;      // Real seconds of a show
        this.showSlow = 0.28;        // Speed of the game meanwhile
        this.showSwing = 40;         // Degrees the camera swings around the barrier
        this.showCloser = -0.08;     // Share of the distance the show comes closer by: below zero it stands back
        this.showGap = 7;            // Seconds of the battle between two shows at least
        this.introSeconds = 4.0;     // Real seconds the camera flies in over the site at the start of a level
        this.introBack = 0.9;        // It starts this many sizes of the site away ...
        this.introRise = 15;         // ... this many degrees over it ...
        this.introRiseHigh = 32;     // ... over a pass, a mountain or a crag ...
        this.introSwing = 150;       // ... and turned around it by these degrees, to either side in turn

        // Shots sold after a defeat: this many for the cannon and one for the strongest weapon at hand

        // Quality: 0 low, 1 medium, 2 high; auto starts high and steps down while frames are slow
        this.autoWindow = 3.0;       // Seconds of the battle the frame time is averaged over
        this.slowFrame = 1/42;       // Average frame time that steps the quality down
        this.heatCheck = 2.0;        // Seconds between the looks at how hot the device runs
        this.hotFrameRate = 30;      // Frames per second of a device in the critical thermal state
        this.qualityNames = ["низкое", "среднее", "высокое"];

        this.rumbleShake = 60;       // Weight by speed of the falling pieces that shakes the camera
        this.bigRumbleShake = 260;   // ... and shakes it hard
        this.rumbleCooldown = 0.6;   // Seconds between the shakes

        this.hints = {
            start: "Потяни, прицелься и отпусти",
            pull: "Держи палец — лебёдка тянет. Тап по орудию отпускает",
            split: "Тапни — снаряд разлетится",
            charges: "Заряды прилипли — жми «Взорвать»",
            orbit: "Два пальца — осмотреть замок",
            hard: "Разрушайте основные строения",
            tapStart: "Нажми, чтобы начать",
            tapSkip: "Нажми, чтобы продолжить"
        };
        this.hardHintTime = 3.5;     // Seconds the hint stays after a shot into a framing wall ...
        this.hardHintEvery = 3;      // ... every this many shots into them, the first at the third

        // Russian names of the layouts, for the levels that give no names to their stages
        this.layoutNames = { Palisade: "Частокол", Wall: "Стена", Fort: "Форт", House: "Дом", Tower: "Башня",
                             Fortress: "Замок", Citadel: "Цитадель", Spires: "Замок", Row: "Замок", Ziggurat: "Замок",
                             Office: "Офис", Skyscraper: "Небоскрёб", Factory: "Завод", WaterTower: "Водокачка",
                             Hangar: "Ангар", Bridge: "Мост", Jenga: "Дженга", Cards: "Карточный домик",
                             Dominoes: "Домино", Henge: "Кромлех", Rocket: "Ракета", Stack: "Штабель" };

        this.names = { cannon: "Пушка", ballista: "Баллиста", catapult: "Катапульта", mortar: "Мортира",
                       grapeshot: "Картечь", harpoon: "Кошка", rocket: "Ракета", cluster: "Кассетный", mine: "Мины",
                       fire: "Огонь", flamethrower: "Огнемёт", gatling: "Гатлинг", tesla: "Тесла",
                       chainshot: "Цепные ядра", acid: "Кислота", saw: "Пила", nuke: "Ядерная бомба" };
        this.descriptions = {
            cannon: "Ядро крушит кладку и ломает балки",
            ballista: "Болт пробивает несколько деталей насквозь",
            catapult: "Валун по крутой дуге — через стены",
            mortar: "Бомба навесом, взрыв разносит всё вокруг",
            grapeshot: "Веер картечи сносит мелкие детали",
            harpoon: "Кошка цепляется зубьями и вырывает куски",
            rocket: "Быстрая ракета: летит прямо в цель и взрывается",
            cluster: "Тап в полёте — дождь бомбочек",
            mine: "Липкие заряды, взрываются по команде",
            fire: "Горшок с огнём поджигает дерево",
            flamethrower: "Струя огня поджигает всё деревянное",
            gatling: "Шквал пуль, пока держишь палец",
            tesla: "Молния прыгает по металлу",
            chainshot: "Два ядра на цепи режут постройки",
            acid: "Кислота разъедает детали, металл особенно",
            saw: "Огромный диск прорезает всё на пути",
            nuke: "Последний довод: стирает квартал"
        };

        // Battle bonuses (boosters): charges kept in the progress; prices come from the config "bonuses" section
        this.bonusKinds = ["saboteur", "tornado", "nuke"];
        // Nuke show: real seconds craned up, pull back, rise in degrees, world speed and its seconds at the blast
        this.nukeShow = { seconds: 7.5, closer: -0.45, rise: 30, slow: 0.4, slowSeconds: 1.4 };
        this.bonusNames = { saboteur: "Диверсант", tornado: "Смерч", nuke: "Ядерная бомба" };
        this.bonusDescriptions = {
            saboteur: "Цепь подрывов внутри этапа: он рушится изнутри",
            tornado: "Смерч кружит по замку, рвёт и затягивает его части",
            nuke: "Один выстрел ядерной бомбой: стирает квартал"
        };
        this.bonusIcons = { saboteur: "UI/Bonus/bonus_saboteur.png", tornado: "UI/Bonus/bonus_tornado.png",
                            nuke: WeaponIcon("nuke") };
        this.bonusArt = { saboteur: "UI/Bonus/art_saboteur.png", tornado: "UI/Bonus/art_tornado.png",
                          nuke: "UI/Bonus/art_nuke.png" };
        this.offerCoachDelay = 1.3;  // Seconds the victory window shows before its offer is taught
        this.bonusCoachDelay = 3.0;  // Seconds of a calm battle after a shot before a new bonus is taught ...
        this.bonusCoachAfterWeapon = 5.0; // ... and after the tutorial of a new weapon in the same battle
        this.bankReturnDelay = 0.9;  // Seconds the bank over a battle stays after a purchase that pays for the bonus
        this.playsKey = "castlecrush2.plays"; // The records of the plays in the localStorage of a browser
        this.playsCapBrowser = 2000; // Records kept there at most, the oldest go
        this.playsCapSave = 150;     // ... and in the save on the other platforms

        this._bonusNuke = null;      // The nuke armed by its bonus till it is fired: { index, ammo, had }
        this._bonusQueued = null;    // A bonus tapped while a flight played: it acts once the battle is in hand
        this._nukeWatch = 0;         // Real seconds left to wait for the fired nuke to go off
        this._nukeSlowLeft = 0;      // ... and the slow motion of its blast
        this._bonusShop = null;      // The bonus whose purchase window is open
        this._bankOver = null;       // The bank opened over the paused battle by a short purchase: { price, back }
        this._bonusCoach = null;     // The bonus just bought whose use the coach shows once the battle is in play
        this._play = null;           // The record of the try of the level going on
        this._lastPlay = null;       // The last try lost: a continue or a retry is written into it
        this._playsMemory = null;    // The records without a storage (a fresh run of the tests)
        this._stockArmed = null;     // The shells of the stock given to the battle, by the weapon's title
        this._delayedCoach = null;   // A tutorial step shown in a moment: { left, step }

        this._config = null;
        this._level = 1;
        this._seedShift = 0;
        this._stage = 0;             // Stage in play
        this._target = 0;            // The same, for the camera: the stage the battery frames
        this._stages = [];           // Names, kinds and the words of the fall of the stages: { name, kind, fall }
        this._taken = [];
        this._share = 0;             // Progress of the stage in play to its goal
        this._shares = [];           // ... and of every stage, in turn or not
        this._judgeMark = 0;         // How far the stages had given way when the shots ran out, last seen
        this._falls = [];            // Stages knocked down to their goal and being finished off: { stage, phase, left }
        this._holdTimer = 0;         // Real seconds left to look at a fallen stage before the battery moves on
        this._holdTime = 0;
        this._field = null;          // The aim area of the field: a tap there hurries the flights and ends the hold
        this._fieldDown = false;     // The press on the field the last frame: a tap is its start
        this._tapHold = false;       // A tap hurried a flight: the weapons wait till the finger is up ...
        this._tapGrace = 0;          // ... and a moment more: skipping taps do not shoot when the battle returns
        this._splashGone = false;
        this._splashFrames = 0;
        this.tapGrace = 0.5;         // Seconds of that moment
        this.splashFrames = 6;       // Frames of the game drawn under the splash of the launch before it fades ...
        this.splashFade = 0.35;      // ... over these seconds
        this.loadingMinSeconds = 0.6;    // The loading screen stays at least this long: no flash of it
        this.loadingMaxSeconds = 8;      // ... and waits for the ground no longer than this
        this.packRetrySeconds = 3;       // A level's pack that failed to download is asked for again this often
        this.packAhead = 20;             // Levels ahead of the player whose packs are asked for at once
        this.loadingSettleFrames = 3;    // Frames drawn after the build before the ground counts as settled
        this.loadingBakeHurry = 4;       // Times faster the colors of the ground are baked behind it
        this._loading = null;        // The level being built behind the loading screen
        this._ammoTotal = 0;         // Shots of the level, the ones bought after a defeat too
        this._goal = 0.4;
        this._state = "menu";
        this._timer = 0;
        this._chargesTimer = 0;
        this._castle = null;
        this._hardHint = 0;
        this._hardHits = 0;          // Shots into the framing walls this level
        this._weapons = null;
        this._hud = null;
        this._director = null;
        this._look = null;
        this._freshRun = false;     // CC_FRESH: the progress in memory, as on the very first launch
        this._coachQueue = [];       // Tutorial steps waiting for their turn, and the one shown
        this._coaching = null;
        this._effects = null;
        this._corner = null;
        this._cornerTime = -1;       // Seconds the corner of the cheats is held, -1 - no press on it
        this._cornerPresses = 0;
        this._cheats = false;
        this._fpsShown = true;      // The counter of the frames a second in the corner, switched by the cheats
        this._fpsValue = -1;
        this._endless = false;
        this._allWeapons = false;
        this._titles = [];
        this._mode = "campaign";
        this._test = 0;
        this._bonusList = false;     // A bonus level started from the cheats list: the progress stays as is
        this._near = -1;
        this._levelView = null;
        this._tab = "campaign";
        this._viewName = "";
        this._viewAnimation = null;
        this._lastSelected = -1;
        this._qualityMode = "auto";
        this._quality = 2;
        this._heatCap = 2;
        this._heatTimer = 0;
        this._frameSum = 0;
        this._frameCount = 0;
        this._rig = null;
        this._rumbleTimer = 0;
        this._cannonShots = 5;
        this._shotBudget = 5;        // Strength the level takes, in shots of a plain cannon
        this._shotPlan = null;       // Shots of every weapon of the battery this level
        this._hardLevel = false;
        this._bonusLevel = false;
        this._offerRows = [];
        this._showTimer = 0;
        this._afterShow = null;
        this._move = null;
        this._introSide = 1;
        this._offers = 0;
        this._continueShort = false; // The bank over the result was opened for the shots on sale
        this._configStale = false;   // A remote config came: the balance reloads at the next level
        this._offersConfig = null;
        this._cheatPage = "level";
        this._remoteOff = false;     // The cheats turned the remote configs off: the game runs on the files of Config/
        this._chestCoins = 0;
        this._paused = false;
        this._playerPos = { x: 0, y: 0, z: 0 };
        this._emptyTimer = 0;
    }

    OnStart()
    {
        GameFlow.instance = this;
        this._castle = this.castle.Get().GetComponent("Castle");
        this._weapons = this.battery.Get().GetComponent("WeaponController");
        this._hud = this.hud.Get().GetComponent(GameHud).GetInstance();

        const corner = this.cheatCorner.Get();
        this._corner = corner ? corner.GetComponent("AimArea") : null;
        this._fpsShown = this.CheatsAllowed();
        this._hud.ShowFps(this._fpsShown);
        const field = this.field.Get();
        this._field = field ? field.GetComponent("AimArea") : null;

        const view = this.view.Get();
        this._viewAnimation = view ? view.GetComponent("o2::AnimationComponent") : null;

        const rig = this.cameraRig.Get();
        this._rig = rig ? rig.GetComponent("o2::AnimationComponent") : null;

        const director = this.director.Get();
        this._director = director ? director.GetComponent("ViewDirector") : null;
        this._look = director ? director.GetComponent("WorldLook") : null;
        this._freshRun = !!(this._look && this._look.IsFreshRun());

        const effects = this.effects.Get();
        this._effects = effects ? effects.GetComponent("EffectPool") : null;

        this._sounds = this._actor ? this._actor.GetComponent("SoundBank") : null;
        const settings = this.LoadProgress();
        if (this._sounds)
        {
            this._sounds.SetMuted(!!settings.muted);
            this._sounds.SetHapticsOn(settings.haptics !== false);
            this._sounds.SetMusicOn(settings.music !== false);
        }

        const strip = this.strip.Get();
        const list = this.list.Get();
        this._hud.BindAreas(strip, strip ? strip.GetComponent("AimArea") : null,
                            list, list ? list.GetComponent("AimArea") : null);

        // The scene is up meanwhile: the manifest of the content packs went out at the application's start
        this.WhenContentReady(() => this.Boot());
    }

    // The game itself, once its content is settled: the config, the menu, the first level behind it
    Boot()
    {
        this._booted = true;
        this.UseMigrations();
        this._config = this.LoadConfig();
        this._goal = this._config.stageGoal || this.stageGoal;
        this._shop = this._config.shop || {};

        this.LoadLanguages();
        GameFlow._language = this.PickLanguage();
        const names = [];
        const icons = [];
        for (let i = 0; i < this._weapons.GetWeaponsCount(); i++)
        {
            const title = String(this._weapons.GetWeaponTitle(i)).toLowerCase();
            this._titles.push(title);
            names.push(GameFlow.T(this.names[title] || title));
            icons.push(WeaponIcon(title));
        }

        this._hud.MakeWeapons(names, icons);
        this._hud.Bind(this.Handlers());
        const cheatTabs = this.cheatTabs.Get();
        this._hud.BindCheatTabs(cheatTabs, cheatTabs ? cheatTabs.GetComponent("AimArea") : null);
        this._hud.BindCheats(this.CheatHandlers());
        this._hud.Translate();
        this.BuildMenu();

        // A fetched remote config rebuilds the bank; the balance applies from the next level
        if (typeof o2libs !== "undefined" && o2libs.RemoteConfig && o2libs.RemoteConfig.OnChanged)
        {
            o2libs.RemoteConfig.OnChanged(() =>
            {
                this._configStale = true;
                this._offersConfig = null;
                this._bankKey = null;
                this.SetProducts();
                if (this._bankOver)
                    this.ShowBankOver();
                else if (this._hud.IsMenuShown())
                    this.RefreshMenu();
            });
        }

        const packs = this.Packs();
        if (packs && packs.OnChanged && !GameFlow._packsHooked)
        {
            GameFlow._packsHooked = true;
            packs.OnChanged((event, pack) => GameFlow.instance && GameFlow.instance.OnPacksChanged(event, pack));
        }

        // The listeners chain up in o2libs.Saves: one for the game, whichever GameFlow is running
        if (typeof o2libs !== "undefined" && o2libs.Saves && o2libs.Saves.OnReplaced && !GameFlow._saveHooked)
        {
            GameFlow._saveHooked = true;
            o2libs.Saves.OnReplaced(() => GameFlow.instance && GameFlow.instance.OnSaveReplaced());
        }

        this.HookPurchases();

        const progress = this.LoadProgress();
        this._level = Math.max(this.startLevel, Math.min(progress.level || 1, this.CampaignCount() || 1));
        this._qualityMode = progress.qualityMode !== undefined ? progress.qualityMode : "auto";
        this.ApplyQuality(progress.quality !== undefined ? progress.quality : 2);
        this._hud.SetCoins(progress.coins || 0, true);
        // The first level waits behind the menu (intro and music start when it closes); the very first launch skips it
        const first = !progress.started;
        if (first)
        {
            progress.started = true;
            this.WriteProgress(progress);
        }

        this._booting = true;
        this.StartLevel();
        this._booting = false;
        if (first)
            this.CloseMenu();
        else
            this.OpenMenu("campaign");
    }

    Update(dt)
    {
        if (!this._booted)
            return;

        const realDt = this._director ? this._director.GetRealDelta() : dt;
        this.UpdateHeat(realDt);
        this._hud.Tick(realDt);
        this.UpdateCheatCorner(realDt);
        this.UpdateFps();
        this.UpdateDelayedCoach(realDt);
        this.UpdateBankOver(realDt);
        this.UpdateStageFlash(realDt);

        // The splash of the launch goes once the first screen of the game has been drawn a few times
        if (!this._splashGone && this._look && ++this._splashFrames > this.splashFrames)
        {
            this._splashGone = true;
            this._look.HideSplash(this.splashFade);
        }
        const hardHits = this._castle ? this._castle.TakeHardHits() : 0;
        if (hardHits > 0)
        {
            const before = this._hardHits;
            this._hardHits += hardHits;
            // A bonus castle is a toy as a whole: its booth or stand is no wall to warn about
            if (Math.floor(this._hardHits/this.hardHintEvery) > Math.floor(before/this.hardHintEvery) &&
                !this._bonusLevel)
                this._hardHint = this.hardHintTime;
        }
        else if (this._hardHint > 0)
            this._hardHint -= realDt;

        if (this._packWait)
        {
            this.UpdatePackWait(realDt);
            return;
        }

        if (this._loading)
        {
            this.UpdateLoading(realDt);
            return;
        }

        if (this._cheats || this._paused || this._hud.IsMenuShown())
            return;

        // A tap on the field hurries a camera flight, a second one skips it; that finger does not aim
        const tap = this.TakeFieldTap();
        if (tap && this.HurryFlight())
        {
            this._tapHold = true;
            this._tapGrace = this.tapGrace;
            this.UpdateInput();
        }
        else if (this._tapHold && !this._fieldDown)
        {
            this._tapGrace -= realDt;
            if (this._tapGrace <= 0)
            {
                this._tapHold = false;
                this.UpdateInput();
            }
        }

        this.SkipAhead();
        this.UpdateView();
        this.UpdateQuality(realDt);
        this.UpdateRumble(dt);
        this.UpdateLoot();
        this.UpdateHud();
        this.UpdateBonuses(dt);
        this.UpdateLearning(realDt);
        if (this._state != "intro" && this._state != "won" && this._state != "lost")
            this.UpdateFalls(realDt);

        if (this._state == "intro")
        {
            this._timer += realDt;
            if (this._timer >= this.introSeconds*0.8 || (this._director && !this._director.IsFlyingIn()))
                this.Play();

            return;
        }

        if (this._state == "show")
        {
            this._showTimer += realDt;
            if (this._director && this._director.IsShowPlaying() && this._showTimer < this.showSeconds + 1)
                return;

            this._hud.SetCinema(false);
            const after = this._afterShow;
            this._afterShow = null;
            this._state = "play";
            this._showTimer = 0;
            this.UpdateInput();
            if (after)
                after();

            return;
        }

        if (this._state == "moving")
        {
            this.UpdateMove(realDt);
            return;
        }

        if (this._state == "hold")
        {
            this.UpdateHold(realDt, tap);
            return;
        }

        if (this._state == "falling")
            return;

        if (this._state != "play")
            return;

        this._showTimer += dt;
        this.PlayRules(dt);
    }

    // The Russian text is the key of Config/Localization.json; {0}, {1} take the arguments
    static T(text, ...args)
    {
        let s = String(text === undefined || text === null ? "" : text);
        const table = GameFlow._strings;
        const language = GameFlow._language;
        if (table && language && language != "ru")
        {
            const row = table[s];
            if (row)
                s = row[language] || row.en || s;
        }

        for (let i = 0; i < args.length; i++)
            s = s.split("{" + i + "}").join(String(args[i]));

        return s;
    }

    Music(name)
    {
        if (this._sounds)
            this._sounds.PlayMusic(name);
    }

    DuckMusic(seconds)
    {
        if (this._sounds)
            this._sounds.DuckMusic(seconds);
    }

    Sound(name, volume, pitch)
    {
        if (this._sounds)
            this._sounds.PlayCue(name, volume === undefined ? 1 : volume, pitch === undefined ? 1 : pitch);
    }

    Haptic(kind)
    {
        if (this._sounds)
            this._sounds.PlayHaptic(kind);
    }

    Handlers()
    {
        const handlers = this.ButtonHandlers();
        const touched = {};
        for (const name of Object.keys(handlers))
        {
            const handler = handlers[name];
            touched[name] = (...args) =>
            {
                this.Sound("tap");
                this.Haptic("tap");
                return handler(...args);
            };
        }

        return touched;
    }

    ButtonHandlers()
    {
        return {
            language: () => this.CycleLanguage(),
            sound: () => this.ToggleSound(),
            music: () => this.ToggleMusic(),
            haptics: () => this.ToggleHaptics(),
            weapon: (index) =>
            {
                this.SelectWeapon(index);
                this.EndCoach("select");
                this.EndCoach("pick_" + this._titles[index]);
            },
            bonus: (kind) =>
            {
                this.EndCoach("bonus_" + kind);
                this.EndCoach("bonus_new_" + kind);
                this.UseBonus(kind);
            },
            bonusShop: (kind) => this.BuyBonusInMenu(kind),
            bankClose: () => this.CloseBankOver(true),
            coins: () => this.OpenBank(),
            bonusBuy: (pack) => this.BuyBonus(pack),
            bonusClose: () => this.CloseBonusShop(),
            pause: () => this.Pause(true),
            resume: () => this.Pause(false),
            restart: () => this.LeaveLevel(() => { this.Pause(false); this.StartLevel(); }),
            map: () => this.LeaveLevel(() => { this.Pause(false); this.OpenMenu("campaign"); }),
            quality: () => this.CycleQuality(),
            settings: () => this.Pause(true),
            release: () => this._weapons.ReleaseHook(),
            detonate: () => this._weapons.DetonateCharges(),
            next: () => this.NextLevel(),
            retry: () => this.LeaveLevel(() => this.StartLevel()),
            toMenu: () => this.LeaveLevel(() => this.OpenMenu(this._mode == "test" ? "tests" :
                                                              this._bonusList ? "bonus" : "campaign")),
            buy: () => this.BuyShots(),
            tab: (name) => { this._tab = name; this.RefreshMenu(); },
            bank: (id) => this.BuyBank(id),
            bankRestore: () => this.RestorePurchases(),
            play: () =>
            {
                const progress = this.LoadProgress();
                const target = Math.min(Math.max(1, progress.level || 1), this.CampaignCount() || 1);
                if (this._mode == "test" || this._bonusList || this._level != target || this._state != "intro")
                {
                    this._mode = "campaign";
                    this._bonusList = false;
                    this._level = target;
                    this._seedShift = 0;
                    this.StartLevel();
                }

                this.CloseMenu();
            },
            card: (tab, id) =>
            {
                const opened = this.LoadProgress().level || 1;
                if (tab == "campaign" && id > opened)
                {
                    this._hud.ShowToast(GameFlow.T("Сначала пройди уровень {0}", opened));
                    return;
                }

                this._mode = tab == "tests" ? "test" : "campaign";
                this._bonusList = tab == "bonus";
                this._test = tab == "tests" ? id : this._test;
                this._level = tab == "tests" ? this._level : id;
                this._seedShift = 0;
                this.StartLevel();
                this.CloseMenu();
            },
            upgrade: (index) =>
            {
                const owned = this.IsOwned(this._titles[index]);
                if (!this.Buy(index))
                    return;

                if (!owned)
                    this.MarkTutorial("buy_offer");

                this.EndCoach("upgrade");
                this.RefreshMenu();
            },
            offer: (row) => this.TakeOffer(row)
        };
    }
}

// The methods of its parts in Scripts/GameFlow/, copied the way the class has its own
for (const part of [GameFlowRules, GameFlowLevel, GameFlowShop, GameFlowBonuses, GameFlowPlays, GameFlowMenu,
                    GameFlowTutorials, GameFlowCamera, GameFlowProgress, GameFlowCheats, GameFlowLiveOps, GameFlowPacks,
                    GameFlowPurchases])
{
    for (const name of Object.getOwnPropertyNames(part.prototype))
    {
        if (name !== "constructor")
            Object.defineProperty(GameFlow.prototype, name, Object.getOwnPropertyDescriptor(part.prototype, name));
    }
}

WeaponIcon = function(title)
{
    return "UI/Weapons/icon_" + title + ".png";
};

Pad = function(n)
{
    return n < 10 ? "0" + n : String(n);
};

// The menu card of a level: its own ("card"), drawn wherever it stood when the cards were made, or by its number
CardName = function(level, regular)
{
    return level.card || "level_" + Pad(regular);
};

SlowReset = function(director)
{
    if (!director)
        return;

    director.StopShow();
    director.SetSlowMotion("pause", 1);
};
