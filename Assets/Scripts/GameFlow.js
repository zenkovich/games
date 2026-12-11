// Rules and flow of the game: the menu with the castles, the arsenal and the test ground. A level is one fortified
// site taken stage by stage in a strict order - the outer wall, the defences, the buildings, the main building - the
// route of the battery. Everything standing takes damage; a stage whose structures are knocked down to the goal is
// taken, slumps into a heap of rubble, and once the one in play falls the battery moves on to the next one left. The level is won when the last stage falls, lost when the
// shots run out before; the stars are for the shots left. The flow watches the destruction, the ammo and the chests,
// shows the big moments in slow motion, pays coins, sells extra shots after a defeat, offers upgrades and new
// weapons, keeps the progress, the weapons bought and their upgrades; the pause, the quality and the cheats panel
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
        this.field = new o2.LinkRefActor();       // Actor with the AimArea of the field: a tap there ends the hold on a fallen stage
        this.view = new o2.LinkRefActor();        // Pivot of the camera with the AnimationComponent of its views
        this.cameraRig = new o2.LinkRefActor();   // Camera rig with the AnimationComponent of its shakes
        this.strip = new o2.LinkRefActor();       // Actor with the AimArea over the weapon dock
        this.list = new o2.LinkRefActor();        // Actor with the AimArea over the menu list
        this.director = new o2.LinkRefActor();    // The 3D camera with the ViewDirector
        this.effects = new o2.LinkRefActor();     // Actor with the EffectPool
        this.levels = new o2.AssetRefDataAsset(); // Config of the levels

        this.startLevel = 1;
        this.seedStep = 7919;        // Seeds of the levels go by this step

        this.starShares = [0, 0.15, 0.35]; // Share of the shots left at the win for one, two and three stars, when the config has none
        this.stageGoal = 0.625;      // Share of every structure of a stage knocked out of its place that takes it, when the config has none
        this.settleDelay = 3.0;      // Seconds after the last shot has landed before the level is judged
        this.winDelay = 1.2;         // Seconds the fall of the last stage is shown before the result window
        this.coinStars = [0, 0.45, 0.8]; // Shares of the coins of a bonus level for its stars
        this.settleTime = 1.6;       // Real seconds the decisive hit plays out before the stage is finished off
        this.burstDelay = 0.45;      // Real seconds between the charges at its foot going off and its fall
        this.holdTime = 3.0;         // Real seconds the camera holds still on a fallen stage once its dust has settled
        this.holdSkip = 0.25;        // A tap on the field ends the hold after this many seconds of it
        this.nextFlashDelay = 0.9;   // Real seconds after the battery comes to the next stage before its structures blink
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
        this.lobAim = 0.35;          // ... at this share of the stage's height, from its muzzle this high over the ground:
        this.muzzleHeight = 100;
        this.sightMargin = 35;       // The line of fire to the foot of a stage passes this high over the ground at least
        this.steepStand = 80;        // The ground under the battery rises or falls less than this over 150 units
        this.waterGround = -20;      // Ground lower than this is under water: the battery does not stand there
        this.rubbleMargin = 260;     // Rubble this close to the battery and the camera behind it is cleared away
        this.lineReach = 250;        // Stages whose fronts stand this close to the one in play are framed with it

        // States of the camera pivot per weapon: high over the battery for the lobbing ones, close for the harpoon
        this.weaponViews = { mortar: "high", catapult: "high", cluster: "high", fire: "high", acid: "high", nuke: "high",
                             harpoon: "close" };
        this.defaultView = "low";
        this.viewBlend = 0.6;        // Seconds the camera moves between the views

        // The shows of the big moments: the camera flies around the barrier in slow motion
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
        this.offerShots = 3;
        this.offerPrice = 60;        // Coins of the first offer of a level; every next one costs half as much again
        this.offerTimes = 2;         // Offers of one level at most

        // Quality: 0 low, 1 medium, 2 high. In the auto mode it starts high and steps down while the frames are slow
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
                             Hangar: "Ангар", Bridge: "Мост", Jenga: "Дженга", Cards: "Карточный домик", Dominoes: "Домино",
                             Henge: "Кромлех", Rocket: "Ракета", Stack: "Штабель" };

        this.names = { cannon: "Пушка", ballista: "Баллиста", catapult: "Катапульта", mortar: "Мортира", grapeshot: "Картечь",
                       harpoon: "Кошка", rocket: "Ракета", cluster: "Кассетный", mine: "Мины", fire: "Огонь",
                       flamethrower: "Огнемёт", gatling: "Гатлинг", tesla: "Тесла", chainshot: "Цепные ядра", acid: "Кислота",
                       saw: "Пила", nuke: "Ядерная бомба" };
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

        // The bonuses of the battle, the boosters of a match-3: their charges are kept in the progress for any level. The
        // nuke arms the weapon with one shot, the saboteur and the tornado are the castle's own; prices and rewards come
        // from the "bonuses" section of the levels config
        this.bonusKinds = ["saboteur", "tornado", "nuke"];
        // The nuke's show: real seconds the camera stays craned up, how far back it pulls and up it rises (degrees); the
        // speed of the world for a moment when it goes off
        this.nukeShow = { seconds: 7.5, closer: -0.45, rise: 30, slow: 0.4, slowSeconds: 1.4 };
        this.bonusNames = { saboteur: "Диверсант", tornado: "Смерч", nuke: "Ядерная бомба" };
        this.bonusDescriptions = {
            saboteur: "Цепь подрывов внутри этапа: он рушится изнутри",
            tornado: "Смерч кружит по замку, рвёт и затягивает его части",
            nuke: "Один выстрел ядерной бомбой: стирает квартал"
        };
        this.bonusIcons = { saboteur: "UI/Bonus/bonus_saboteur.png", tornado: "UI/Bonus/bonus_tornado.png", nuke: "UI/icon_nuke.png" };
        this.bonusArt = { saboteur: "UI/Bonus/art_saboteur.png", tornado: "UI/Bonus/art_tornado.png", nuke: "UI/Bonus/art_nuke.png" };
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
        this._bankOver = null;       // The bank opened over the paused battle by a purchase short of coins: { price, back }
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
        this._falls = [];            // Stages knocked down to their goal and being finished off: { stage, phase, left }
        this._holdTimer = 0;         // Real seconds left to look at a fallen stage before the battery moves on
        this._holdTime = 0;
        this._field = null;          // The aim area of the field: a tap there hurries the flights and ends the hold
        this._fieldDown = false;     // The press on the field the last frame: a tap is its start
        this._tapHold = false;       // A tap hurried a flight: the weapons wait till the finger is up ...
        this._tapGrace = 0;          // ... and a moment more: the taps that skip do not shoot when the battle comes back
        this._splashGone = false;
        this._splashFrames = 0;
        this.tapGrace = 0.5;         // Seconds of that moment
        this.splashFrames = 6;       // Frames of the game drawn under the splash of the launch before it fades ...
        this.splashFade = 0.35;      // ... over these seconds
        this.loadingMinSeconds = 0.6;    // The loading screen stays at least this long: no flash of it
        this.loadingMaxSeconds = 8;      // ... and waits for the ground no longer than this
        this.loadingSettleFrames = 3;    // Frames drawn after the build before the ground counts as settled
        this.loadingBakeHurry = 4;       // Times faster the colors of the ground are baked behind it
        this._loading = null;        // The level being built behind the loading screen
        this._ammoTotal = 0;         // Shots of the level, the ones bought after a defeat too
        this._stars = [0, 0.15, 0.35];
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
        this._bonusList = false;     // A bonus level started from the list of the cheats: it leaves the progress as it is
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
        this._shownStars = 0;
        this._showTimer = 0;
        this._afterShow = null;
        this._move = null;
        this._introSide = 1;
        this._offers = 0;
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

        // The sounds and the haptics, as the player left them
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
        this._hud.BindAreas(strip, strip ? strip.GetComponent("AimArea") : null, list, list ? list.GetComponent("AimArea") : null);

        this._config = this.LoadConfig();
        this._stars = this._config.stars || this.starShares;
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
            icons.push("UI/icon_" + title + ".png");
        }

        this._hud.MakeWeapons(names, icons);
        this._hud.Bind(this.Handlers());
        this._hud.BindCheats(this.CheatHandlers());
        this._hud.Translate();
        this.BuildMenu();

        // A new remote config of the bank comes in a fetch: the bank is rebuilt from it
        if (typeof o2libs !== "undefined" && o2libs.RemoteConfig && o2libs.RemoteConfig.OnChanged)
        {
            o2libs.RemoteConfig.OnChanged(() =>
            {
                this._bankKey = null;
                if (this._bankOver)
                    this.ShowBankOver();
                else if (this._hud.IsMenuShown())
                    this.RefreshMenu();
            });
        }

        const progress = this.LoadProgress();
        this._level = Math.max(this.startLevel, Math.min(progress.level || 1, this.CampaignCount() || 1));
        this._qualityMode = progress.qualityMode !== undefined ? progress.qualityMode : "auto";
        this.ApplyQuality(progress.quality !== undefined ? progress.quality : 2);
        this._hud.SetCoins(progress.coins || 0, true);
        // The first level waits behind the menu: its intro, fanfare and music come when the menu closes. The very first
        // launch skips the menu: the first castle and its tutorial at once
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

    // ---------------------------------------------------------------------------------------------------------------
    // Frame

    Update(dt)
    {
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
            if (Math.floor(this._hardHits/this.hardHintEvery) > Math.floor(before/this.hardHintEvery) && !this._bonusLevel)
                this._hardHint = this.hardHintTime;
        }
        else if (this._hardHint > 0)
            this._hardHint -= realDt;

        if (this._loading)
        {
            this.UpdateLoading(realDt);
            return;
        }

        if (this._cheats || this._paused || this._hud.IsMenuShown())
            return;

        // A tap on the field hurries a flight of the camera, a second one skips it; the finger that tapped does not aim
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

    // A tap on the field since the last frame, by the count of its presses: the weapons take the presses themselves
    TakeFieldTap()
    {
        this._fieldDown = !!(this._field && this._field.IsDown());
        const presses = this._field ? this._field.GetPressCount() : 0;
        const tapped = this._fieldPresses !== undefined && presses > this._fieldPresses;
        this._fieldPresses = presses;
        return tapped;
    }

    // The player taps through what the camera plays: one tap skips it all - the fly-in over the site, the fall of the
    // stage, its show, the calm after it and the travel to the next stage, one stage or several - to the next shot.
    // True if a tap was taken
    HurryFlight()
    {
        const skippable = ["intro", "show", "moving", "hold", "falling"];
        if (skippable.indexOf(this._state) < 0)
            return false;

        this._skipAll = true;
        this.SkipAhead();
        return true;
    }

    // While skipping: whatever plays ends at once, until the battle is in hand again
    SkipAhead()
    {
        if (!this._skipAll)
            return;

        if (this._state == "won" || this._state == "lost" || (this._state == "play" && this._falls.length == 0))
        {
            this._skipAll = false;
            return;
        }

        if (this._director && this._director.IsShowPlaying())
            this._director.StopShow();

        for (const fall of this._falls)
            fall.left = 0;

        if (this._state == "hold")
        {
            this._holdTimer = 0;
            this._holdTime = Math.max(this._holdTime || 0, this.holdSkip);
        }

        if (this._state == "moving" && this._move && this._move.seconds)
            this._move.time = this._move.seconds;
    }

    // The battle: an empty weapon hands over, the stage in play knocked down to its goal is taken and the battery moves
    // on; the fall of the last stage wins, the end of the shots before it loses
    PlayRules(dt)
    {
        const count = this._weapons.GetWeaponsCount();
        const armed = this._weapons.GetArmedCharges();

        const selected = this._weapons.GetSelectedWeapon();
        if (this._weapons.GetAmmo(selected) == 0 && !this._weapons.IsAiming() && !this._endless)
        {
            const weakest = this.WeakestWeapon();
            if (weakest >= 0)
                this._weapons.SelectWeapon(weakest);
        }

        // A shot the camera follows keeps the camera: the shows wait for it
        const controlled = String(this._weapons.GetControlHint()) != "" || this._weapons.IsFollowingShot();

        this.UpdateStages(dt, controlled);
        if (this._state != "play")
            return;

        const landed = this._weapons.GetFlyingProjectiles() - armed == 0;
        const empty = this._weapons.GetTotalAmmo() == 0 && !this._endless;

        // Charges left stuck when the shots are out go off by themselves after a while
        if (empty && armed > 0)
        {
            this._chargesTimer += dt;
            if (this._chargesTimer >= this.chargesWait)
                this._weapons.DetonateCharges();
        }

        if (this.LeftCount() == 0)
        {
            this._timer += dt;
            if (this._timer >= this.winDelay && !controlled)
            {
                this._timer = -1e9;
                this.PlayShow(GameFlow.T(this._bonusLevel ? "Все сокровища наши!" : "Полный разгром"), () => this.Finish(true));
            }
        }
        else if (empty && armed == 0 && (landed || this._emptyTimer >= this.lostShotWait) && this._castle.GetLitCount() == 0)
        {
            // A bonus level is never lost: when the shots are out the coins taken are the prize
            this._timer += dt;
            if (this._timer >= this.settleDelay)
                this.Finish(this._bonusLevel);
        }
        else
            this._timer = 0;

        // A shot sent over the hills is not waited for long once the ammo is out
        this._emptyTimer = empty && armed == 0 ? this._emptyTimer + dt : 0;
    }

    LeftCount()
    {
        return this._taken.filter((t) => !t).length;
    }

    // Share of the whole level: the stages taken and the way of the one in play to its goal
    LevelShare()
    {
        const count = this._taken.length;
        if (count == 0)
            return 0;

        const taken = count - this.LeftCount();
        return Math.min(1, (taken + (this._taken[this._stage] ? 0 : this._share))/count);
    }

    // The stage in play knocked down to the goal is taken; a moment later the battery moves on to the next one
    UpdateStages(dt, controlled)
    {
        // Every stage still standing counts what is knocked off it, in turn or not; the one in play shows its way
        for (let k = 0; k < this._taken.length; k++)
        {
            if (this._taken[k])
                continue;

            let progress = this._castle.GetStageProgress(k, this._goal);
            // A bonus stage with chests is taken once they are all open, whatever still stands
            const chests = this._bonusLevel ? this._castle.GetStageChests(k) : 0;
            if (chests > 0)
            {
                const left = this._castle.GetStageChestsLeft(k);
                progress = Math.max(progress, left == 0 ? 1 : 0.95*(1 - left/chests));
            }

            this._shares[k] = progress;
            if (k == this._stage)
                this._share = progress;

            if (progress >= 1 && !controlled && !this.IsFalling(k))
                this.StartFall(k);
        }
    }

    // A stage knocked down to its goal is finished off in beats: the hit that did it plays out, the charges at its foot go
    // off, it comes down into a heap. The one in play holds the battery meanwhile: no more shots at it
    StartFall(index)
    {
        this._falls.push({ stage: index, phase: "settle", left: this.settleTime });
        if (index == this._stage)
        {
            this._state = "falling";
            this.UpdateInput();
        }
    }

    IsFalling(index)
    {
        return this._falls.some((f) => f.stage == index);
    }

    // The blink of the next stage waits till the banners of the last one are gone and the battle is in hand
    UpdateStageFlash(realDt)
    {
        if (!(this._flashLeft > 0))
            return;

        this._flashLeft -= realDt;
        if (this._flashLeft > 0)
            return;

        if (this._state != "play")
        {
            this._flashLeft = 0.2;
            return;
        }

        this._castle.FlashStage(this._stage);
    }

    UpdateFalls(realDt)
    {
        for (let i = this._falls.length - 1; i >= 0; i--)
        {
            const fall = this._falls[i];
            fall.left -= realDt;
            if (fall.left > 0)
                continue;

            if (fall.phase == "settle")
            {
                fall.phase = "burst";
                fall.left = this.burstDelay;
                this._castle.BurstStage(fall.stage);
                if (this.PlayCollapse)
                    this.PlayCollapse(fall.stage);

                continue;
            }

            this._falls.splice(i, 1);
            if (this._state == "falling" && fall.stage == this._stage)
                this._state = "play";

            this.TakeStage(fall.stage);
        }
    }

    // The camera holds still on the stage that has fallen in play: it comes down, the dust settles, the HUD tells of
    // it; then the battery moves on. No shots meanwhile; a tap on the field cuts the calm part short
    Hold(seconds)
    {
        this._state = "hold";
        this._holdTimer = seconds;
        this._holdTime = 0;
        this.UpdateInput();
    }

    UpdateHold(realDt, tap)
    {
        this._holdTimer -= realDt;
        this._holdTime += realDt;
        // A tornado that took the stage rages on in front of the camera till it dies down
        const tapped = tap && this._holdTime >= this.holdSkip;
        if ((this._holdTimer > 0 && !tapped) || this._castle.IsTornadoActive())
            return;

        this._state = "play";
        if (this.LeftCount() > 0)
            this.MoveToStage(this._taken.indexOf(false));
        else
            this.UpdateInput();
    }

    TakeStage(index)
    {
        if (this._taken[index])
            return;

        this._taken[index] = true;
        const wait = this._castle.CollapseStage(index);
        this.DuckMusic(2.2);
        this.Sound("stage");
        this.Haptic("success");

        const last = this.LeftCount() == 0;
        if (last)
        {
            this._timer = 0;
            return;
        }

        // A stage knocked down before its turn falls where it stands: the battery keeps to the one in play and later
        // passes it by. The HUD tells of the fall by itself when the stage turns taken
        if (index != this._stage)
            return;

        const info = this._stages[index] || {};
        const caption = info.fall ? GameFlow.T(info.fall) : GameFlow.T("{0} — взято!", this.StageName(info));

        // The first fall of a level is shown in slow motion, then the calm hold; later ones are only held on
        if (this._showTimer > this.showGap && !this._weapons.IsFollowingShot())
            this.PlayShow(caption, () => this.Hold(this.holdTime), index);
        else
            this.Hold(wait + this.holdTime);
    }

    UpdateHud()
    {
        const count = this._weapons.GetWeaponsCount();
        const ammo = [];
        for (let i = 0; i < count; i++)
            ammo.push(this._weapons.GetAmmo(i));

        // The stars are for the shots left: the bar shows the way through the stages without star marks
        this._hud.SetProgress(this.LevelShare(), [2, 2, 2]);
        this.ShowStages();
        this._hud.SetWeapons(this._weapons.GetSelectedWeapon(), ammo, this._endless || this._mode == "test");
        this._hud.SetWeaponsReady(!this._weapons.IsFireBlocked() || this._weapons.IsBursting(), this._weapons.GetReloadShare());
        this._hud.SetBonusesReady(this._state == "play" && !this._taken[this._stage] && !this.IsFalling(this._stage));
        this.CountShots(ammo);

        const playing = this._state == "play";
        const armed = this._weapons.GetArmedCharges();
        const control = String(this._weapons.GetControlHint());
        this._hud.SetAction("detonate", armed > 0 && playing);
        this._hud.SetAction("release", this._weapons.IsHookActive() && playing);
        this.UpdateHint(armed, control);
        if (this._coaching && this._coaching.name == "aim" && this._weapons.GetShotsFired() > 0)
            this.EndCoach("aim");

        this.UpdateInput();
    }

    // The track of the stages: their names and kinds, which are taken, the one in play and its way to the goal
    ShowStages()
    {
        if (!this._hud.SetStages)
            return;

        const stages = this._stages.map((info, i) => ({ name: this.StageName(info), kind: info.kind, taken: !!this._taken[i],
                                                         share: this._shares[i] || 0 }));
        const share = this._taken[this._stage] ? 1 : this._share;
        this._hud.SetStages(stages, Math.min(this._stage, Math.max(0, stages.length - 1)), share);
    }

    // The Russian names of the stages are the keys of the table: the name is taken in the language at the moment
    StageName(info)
    {
        return info.name ? GameFlow.T(info.name) : GameFlow.T("Этап {0}", info.number || 1);
    }

    UpdateHint(armed, control)
    {
        let hint = "";
        if (this._state == "intro")
            hint = this.hints.tapStart;
        else if (["show", "moving", "hold", "falling"].indexOf(this._state) >= 0 && !this._skipAll)
            hint = this.hints.tapSkip;
        else if (control == "pull")
            hint = this.hints.pull;
        else if (control == "split")
            hint = this.hints.split;
        else if (armed > 0)
            hint = this.hints.charges;
        else if (this._hardHint > 0 && this._state == "play")
            hint = this.hints.hard;
        else if (this._state == "play" && this._weapons.GetShotsFired() == 0 && this._mode == "campaign")
            hint = this._level == 1 ? this.hints.start : (this._level == 2 ? this.hints.orbit : "");

        hint = hint && !this._coaching ? GameFlow.T(hint) : "";

        if (hint != this._hud.GetHint())
            this._hud.SetHint(hint);
    }

    // Aiming works in the battle only: not under a window, a show, a move or the fingers looking around
    UpdateInput()
    {
        const orbiting = this._director && this._director.IsOrbiting();
        const showing = this._director && this._director.IsShowPlaying() && this._state != "intro";
        const free = (this._state == "play" || this._state == "intro") && !this._cheats && !this._paused && !this._tapHold &&
                     !this.IsCoachWaiting() &&
                     !this._hud.IsMenuShown() && !this._hud.IsResultShown() && !orbiting && !showing;
        if (this._director)
        {
            const orbit = this._state == "play" && !this._paused && !this._weapons.IsFollowingShot();
            if (this._orbitFree !== orbit)
            {
                this._orbitFree = orbit;
                this._director.orbitEnabled = orbit;
            }
        }

        if (this._inputFree !== free)
        {
            this._inputFree = free;
            this._weapons.SetInputEnabled(free);
        }
    }

    // The camera turns to the view of the weapon in hands
    UpdateView()
    {
        const selected = this._weapons.GetSelectedWeapon();
        if (!this._viewAnimation)
            return;

        const view = this._levelView || this.weaponViews[this._titles[selected]] || this.defaultView;
        this._lastSelected = selected;
        if (view == this._viewName)
            return;

        this._viewName = view;
        this._viewAnimation.BlendTo(view, this.viewBlend);
    }

    // Chests broken since the last frame pay their coins: they fly from the chest to the counter
    UpdateLoot()
    {
        if (typeof this._castle.TakeLootEvents != "function")
            return;

        const text = String(this._castle.TakeLootEvents());
        if (!text || text == "[]")
            return;

        let events = [];
        try { events = JSON.parse(text); } catch (error) { return; }

        const progress = this.LoadProgress();
        const aspect = this._hud.GetAspect();
        for (let i = 0; i < events.length; i++)
        {
            const e = events[i];
            const coins = Math.max(0, Math.round(e.coins || 0));
            progress.coins = (progress.coins || 0) + coins;
            this._chestCoins += coins;
            const x = this._director ? this._director.ProjectX(e.x, e.y, e.z, aspect) : 0;
            const y = this._director ? this._director.ProjectY(e.x, e.y, e.z, aspect) : 0;
            this._hud.SetCoins(progress.coins);
            this._hud.FlyCoins(x, y, coins);
            this._hud.ShowToast("+" + coins);
            this.Sound("chest");
            this.Sound("coins", 0.8);
            this.Haptic("success");
        }

        this.WriteProgress(progress);
    }

    // ---------------------------------------------------------------------------------------------------------------
    // Level

    StartLevel()
    {
        this.EndBattle();
        this._bonusQueued = null;
        const entry = this.CurrentEntry();
        const seed = (this._mode == "test" ? 100 + this._test : this._level)*this.seedStep + this._seedShift;

        SlowReset(this._director);
        // The powder of an early level goes off weaker: its key "blast"
        this._castle.SetBlastScale(entry && entry.level.blast !== undefined ? entry.level.blast : 1);
        this._castle.SetChainFuse(entry && entry.level.fuse !== undefined ? entry.level.fuse : -1);
        const fire = entry && entry.level.fire ? entry.level.fire : [-1, -1, -1];
        this._castle.SetFireSpread(fire[0], fire[1], fire[2]);
        // A bonus castle's structures behind wait for their turn untouched: the stray shots and debris pass them by
        this._castle.SetProtectAhead(!!(entry && entry.level.protect));

        // A level is built a part a frame behind the loading screen; the first one of a launch at once, under the splash
        if (entry && !this._booting && typeof this._castle.BeginBuildLevel == "function")
        {
            this._loading = { entry: entry, built: false, frames: 0, worst: 0, log: [], start: Date.now(), last: Date.now(),
                              holdWorld: this._worldDrawn === false };
            this._state = "loading";
            this._paused = false;
            this._weapons.ClearProjectiles();
            this._castle.BeginBuildLevel(seed, this.PlanText(entry.level, entry.round));
            this._hud.ShowLoading(true);
            if (this._look)
                this._look.SetGroundHurry(this.loadingBakeHurry);

            this.UpdateInput();
            return;
        }

        if (entry)
            this._castle.BuildLevel(seed, this.PlanText(entry.level, entry.round));
        else
            this._castle.Generate(seed, this._level);

        this.SetUpLevel(entry);
        this.PlayIntro();
    }

    // The castle is built a part a frame once the loading screen covers the old one; then the level is set up behind it,
    // and it goes when the land is drawn as it will stay: the props placed and the colors of the ground baked
    UpdateLoading(dt)
    {
        const loading = this._loading;
        const now = Date.now();
        const seconds = (now - loading.start)/1000;
        if (loading.holdWorld && this._hud.IsLoadingCovering())
        {
            loading.holdWorld = false;
            this.SetWorldDrawn(this._worldDrawn);
        }

        if (this._hud.IsLoadingCovering())
        {
            if (loading.covered === undefined)
                loading.covered = now - loading.start;

            loading.worst = Math.max(loading.worst, (now - loading.last)/1000);
            loading.log.push(now - loading.last);
        }

        loading.last = now;
        if (!loading.built)
        {
            if (!this._hud.IsLoadingCovering() || !this._castle.ContinueBuild())
                return;

            loading.built = true;
            loading.buildTime = seconds;
            this.SetUpLevel(loading.entry);
            return;
        }

        loading.frames++;
        const settled = !this._look || this._look.IsGroundSettled();
        if (seconds < this.loadingMaxSeconds &&
            (loading.frames < this.loadingSettleFrames || !settled || seconds < this.loadingMinSeconds))
            return;

        print("Level loaded in " + seconds.toFixed(2) + " s, built in " + loading.buildTime.toFixed(2) + " s, covered in " + loading.covered + " ms, the longest frame " +
              loading.worst.toFixed(3) + " s" + (settled ? "" : ", the ground not settled") + ", frames ms " + loading.log.join(" "));
        this._loading = null;
        if (this._look)
            this._look.SetGroundHurry(1);

        this._hud.ShowLoading(false);
        this._timer = 0;
        this.PlayIntro();
        this.UpdateInput();
    }

    // What the level holds once its castle is built: its shots and goals, the stages, the HUD, its look
    SetUpLevel(entry)
    {
        this._cannonShots = entry && entry.level.cannon !== undefined ? entry.level.cannon : 5;
        this._shotBudget = entry && entry.level.shots !== undefined ? entry.level.shots :
            this._cannonShots*((this._config.ammo || {}).budgetScale || 1);
        this._stars = (entry && entry.level.stars) || this._config.stars || this.starShares;
        this._goal = (entry && entry.level.goal) || this._config.stageGoal || this.stageGoal;
        this._hardLevel = !!(entry && entry.level.wall);
        this._bonusLevel = !!(entry && entry.bonus);
        // A bonus level lends its own weapons with their shots ("arsenal": { title: shots }); its stars are for the coins
        this._arsenal = entry && entry.level.arsenal && this._mode != "test" ? entry.level.arsenal : null;
        this._coinStars = (entry && entry.level.coinStars) || this.coinStars;
        // A show castle is looked at closer: "near" - the open ground before it instead of fireNear and its share of the width
        this._near = entry && entry.level.near !== undefined ? entry.level.near : -1;
        // ... and "view" - from that view of the camera whatever the weapon, as a domino run from above
        this._levelView = entry && entry.level.view ? entry.level.view : null;
        this._lootTotal = this._castle.GetLootLeft();
        this._hardHits = 0;
        this._hardHint = 0;
        this.ArmBattery();
        this.ShowBonuses();

        this._weapons.ClearProjectiles();
        const count = this._castle.GetStagesCount();
        this._stages = this.StageInfos(entry, count);
        this._taken = [];
        this._shares = [];
        for (let i = 0; i < count; i++)
        {
            this._taken.push(false);
            this._shares.push(0);
        }

        this._stage = 0;
        this._target = 0;
        this._share = 0;
        this._holdTimer = 0;
        this._falls = [];
        this._castle.SetFocusStage(0);
        this.FrameTarget(0, true);
        this._hud.SetAction("overview", false);
        this._hud.SetAction("finish", false);
        if (this._hud.SetTargets)
            this._hud.SetTargets([]);

        this._hud.HideResult();
        this._hud.ShowBattle(true);
        this._hud.SetHint("");
        this._levelName = entry && entry.level.name ? entry.level.name : "";
        this.ShowLevelTitle();
        this.ShowStages();
        this._hud.SetCoins(this.LoadProgress().coins || 0, true);

        this._shownStars = 0;
        this._showTimer = this.showGap;
        this._offers = 0;
        this._chestCoins = 0;
        this._timer = 0;
        this._chargesTimer = 0;
        this._emptyTimer = 0;
        this._move = null;
        this._afterShow = null;
        this._state = "intro";
        this.UpdateInput();

        this.ApplyLook(entry);
    }

    Play()
    {
        this._state = "play";
        this._timer = 0;
        this._castle.FlashStage(this._stage);
        this.BattleTutorials();
        const count = this._stages.length;
        const title = this._mode == "test" ? GameFlow.T("Полигон") : this._bonusLevel ? GameFlow.T("Бонусный уровень!") :
            this._hardLevel ? GameFlow.T("Крепкий орешек!") : GameFlow.T("Уровень {0}", this._level);
        this._hud.ShowBanner(count > 1 ? title + GameFlow.T(" · этапов: {0}", count) : title);
        this.BeginPlay();
    }

    // Names, kinds and the words of the fall of the stages: from the config, or by the layouts of the castle
    StageInfos(entry, count)
    {
        const stages = entry && entry.level.stages ? entry.level.stages : [];
        const infos = [];
        for (let i = 0; i < count; i++)
        {
            const stage = stages[i] || {};
            if (stage.parts)
            {
                infos.push({ name: stage.name || "", number: i + 1, kind: stage.kind || "buildings", fall: stage.fall || "" });
                continue;
            }

            const layout = String(this._castle.GetStageName(i)).split("+")[0];
            infos.push({ name: this.layoutNames[layout] || "Постройка", number: i + 1, kind: i == count - 1 ? "keep" : "buildings",
                         fall: "" });
        }

        return infos;
    }

    // Gives the battery the cannon with the shots of the level and every weapon bought with its own shots, all with
    // their upgrades; the test ground has all of them for ever
    ArmBattery()
    {
        const test = this._mode == "test";
        const endless = this._endless || test;

        this._weapons.RefillAmmo();
        this._weapons.SetEndlessAmmo(endless);

        let first = -1;
        const available = [];
        const levels = [];
        const progress = this.LoadProgress();
        // The nuke is a bonus: its button arms it, it is never one of the weapons, not even with all of them on
        const arsenal = this._arsenal;
        for (let i = 0; i < this._titles.length; i++)
        {
            if (arsenal)
                available.push((arsenal[this._titles[i]] || 0) > 0);
            else
                available.push(this._titles[i] != "nuke" && (this._allWeapons || test || this.IsOwned(this._titles[i], progress)));
        }

        this._shotPlan = arsenal ? this._titles.map((t) => arsenal[t] || 0) : this.PlanShots(available);
        for (let i = 0; i < this._titles.length; i++)
        {
            const level = this.UpgradeLevel(i);
            const has = available[i];

            this._weapons.SetWeaponUpgrade(i, level);
            this._weapons.SetWeaponAimError(i, this.AimError(level, this._titles[i]));
            this._weapons.SetWeaponAvailable(i, has);
            this._weapons.SetWeaponAmmo(i, has ? this.WeaponShots(i) + (arsenal ? 0 : this.StockShots(i)) : 0);
            levels.push(level);

            if (has && first < 0)
                first = i;
        }

        // The battle starts with the weakest weapon in hand, the strong ones kept for the player to pick; the test
        // ground with the first one, they are all there
        const weakest = test ? -1 : this.WeakestWeapon();
        this._weapons.SelectWeapon(weakest >= 0 ? weakest : Math.max(first, 0));
        this._ammoTotal = this._weapons.GetTotalAmmo();
        this._hud.LayoutWeapons(available);
        this._hud.SetWeaponUpgrades(levels);
        this._lastSelected = -1;
    }

    // Shots of the weapon in a level, as planned for the weapons at hand; a weapon joining the battle after a defeat
    // brings a share of the level's budget of its own
    WeaponShots(index)
    {
        if (this._shotPlan && this._shotPlan[index] > 0)
            return this._shotPlan[index];

        const ammo = this._config.ammo || {};
        return Math.max(1, Math.round(this._shotBudget*(ammo.joinShare || 0.2)/this.ShotPower(index)));
    }

    // The level's shots: the strength it takes, in shots of a plain cannon, shared out among the weapons at hand - the
    // weaker a weapon, the less upgraded, the bigger its share and the more of its shots. The budget holds however many
    // weapons there are: every weapon gets a shot while it lasts, the weakest first, and what is left goes to the
    // biggest shares; a big arsenal no longer brings a shot of every weapon on top of it
    PlanShots(available)
    {
        const ammo = this._config.ammo || {};
        const bias = ammo.weakBias || 1;
        const powers = this._titles.map((t, i) => available[i] ? this.ShotPower(i) : 0);
        let weights = 0;
        for (const power of powers)
            weights += power > 0 ? Math.pow(power, -bias) : 0;

        const exact = powers.map((power) => power > 0 ? this._shotBudget*Math.pow(power, -bias)/weights/power : 0);
        const shots = exact.map((value) => Math.floor(value));
        let left = this._shotBudget;
        shots.forEach((count, i) => { left -= count*powers[i]; });

        const armed = powers.map((power, i) => i).filter((i) => powers[i] > 0);
        const byPower = armed.slice().sort((a, b) => powers[a] - powers[b]);
        for (const i of byPower)
        {
            if (shots[i] == 0 && left >= powers[i]*0.5)
            {
                shots[i] = 1;
                left -= powers[i];
            }
        }

        const byShare = armed.slice().sort((a, b) => (exact[b] - Math.floor(exact[b])) - (exact[a] - Math.floor(exact[a])));
        for (let pass = 0; pass < 4 && left > 0; pass++)
        {
            for (const i of byShare)
            {
                if (left >= powers[i]*0.5)
                {
                    shots[i]++;
                    left -= powers[i];
                }
            }
        }

        if (armed.length && shots.every((count) => count == 0))
            shots[byPower[0]] = 1;

        return shots;
    }

    // What one shot of the weapon is worth against a castle, in shots of a plain cannon; its upgrades add to it
    ShotPower(index)
    {
        const ammo = this._config.ammo || {};
        const base = (ammo.power || {})[this._titles[index]] || 1.5;
        return base*(1 + (ammo.upgradePower || 0.15)*this.UpgradeLevel(index));
    }

    // A weapon bought in the window of a defeat joins the battle the shots continue
    JoinBattery(index)
    {
        if (this._weapons.IsWeaponAvailable(index))
            return;

        this._weapons.SetWeaponAvailable(index, true);
        this._weapons.SetWeaponAmmo(index, this.WeaponShots(index));
        this._ammoTotal += this.WeaponShots(index);
        const available = this._titles.map((t, i) => this._weapons.IsWeaponAvailable(i));
        this._hud.LayoutWeapons(available);
    }

    // The next stage comes into play: it stops waiting for its turn, the battery drives to where it frames it and the
    // camera goes with it
    MoveToStage(index)
    {
        if (index < 0 || index >= this._taken.length || this._taken[index])
            return;

        const from = { x: this._playerPos.x, y: this._playerPos.y, z: this._playerPos.z };
        this._stage = index;
        this._target = index;
        this._share = 0;
        this._holdTimer = 0;
        this._castle.SetFocusStage(index);
        this._weapons.ClearProjectiles();
        const to = this.FrameTarget(index, false);
        this.ClearStand(to);
        this._move = { from: from, to: to, time: 0 };
        this._state = "moving";
        this.UpdateInput();
    }

    // The battery drives over the ground to its new place, easing in and out; the camera rises, glides over the field
    // looking at the stage ahead and settles behind the battery
    UpdateMove(realDt)
    {
        const move = this._move;
        if (!move.seconds)
        {
            const dx = move.to.x - move.from.x;
            const dy = move.to.y - move.from.y;
            const way = Math.sqrt(dx*dx + dy*dy);
            move.seconds = Math.min(this.moveTimeMax, Math.max(this.moveTime, way/this.moveSpeed));
            const box = this.TargetBox(this._target);
            if (this._director)
                this._director.PlayTravel(move.seconds, this.moveRise + way*this.moveRiseShare, box.x,
                                          (box.front + box.back)*0.5, box.base + box.height*0.4);
        }

        // Hurried by a tap the way the camera is: the rest in a moment; a second tap ends it
        if (move.taps >= 2)
            move.time = move.seconds;
        else if (move.taps == 1)
        {
            const pace = Math.max(1, (move.seconds - move.time)/this.hurrySeconds);
            move.pace = Math.max(move.pace || 1, (move.pace || 1) + (pace - (move.pace || 1))*Math.min(1, realDt*10));
        }

        move.time += realDt*(move.pace || 1);
        const k = Math.min(1, move.time/move.seconds);
        const e = k*k*k*(k*(k*6 - 15) + 10);
        const x = move.from.x + (move.to.x - move.from.x)*e;
        const y = move.from.y + (move.to.y - move.from.y)*e;

        // It climbs what is higher than its way and bridges the dips and the water
        const z = Math.max(this._castle.GetGroundHeight(x, y), move.from.z + (move.to.z - move.from.z)*e);
        this.PlacePlayer(x, y, k >= 1 ? move.to.z : z);

        if (k >= 1)
        {
            this._move = null;
            this._state = "play";
            this._timer = 0;
            // The structures of the new stage blink a moment later: where to aim now
            this._flashLeft = this.nextFlashDelay;
            this._showTimer = this.showGap*0.5;
            this.UpdateInput();
        }
    }

    // Raises the dust and the lingering smoke of a stage coming down over its ground; -1 for all of the site
    PlayCollapse(index)
    {
        if (!this._effects)
            return;

        const box = this.TargetBox(index);
        this._effects.PlayCollapse(box.x, (box.front + box.back)*0.5, box.base, box.width, box.back - box.front);
    }

    // The look of the level - its hour, weather and color grading: the one it names by "grade", or the one of its number
    // and its ground - and the age of its chapter; the land and its props around follow them
    ApplyLook(entry)
    {
        if (!this._look)
            return;

        const level = entry ? entry.level : {};
        const number = this._mode == "test" ? 1 : this._level;
        const chapters = (this._config && this._config.chapters) || [];
        let era = 0;
        for (let i = 0; i < chapters.length; i++)
        {
            if (number >= (chapters[i].from || 1))
                era = i;
        }

        this._look.SetEra(era);
        this._look.ApplyFor(String(level.grade || ""), number, String(level.terrain || "field"));
    }

    // The camera sweeps in over the whole site from high above it and lands behind the battery
    PlayIntro()
    {
        if (!this._director || this._hud.IsMenuShown() || this._booting || this._loading)
            return;

        this.Music("music_battle");
        this.DuckMusic(2.5);
        this.Sound("level_start");
        this.Haptic("medium");

        const c = this._castle;
        let x0 = 1e9, x1 = -1e9, front = 1e9, back = -1e9, base = 1e9, top = -1e9;
        for (let i = 0; i < c.GetStagesCount(); i++)
        {
            const half = c.GetStageWidth(i)*0.5;
            x0 = Math.min(x0, c.GetStageCenterX(i) - half);
            x1 = Math.max(x1, c.GetStageCenterX(i) + half);
            front = Math.min(front, c.GetStageFront(i));
            back = Math.max(back, c.GetStageBack(i));
            base = Math.min(base, c.GetStageBase(i));
            top = Math.max(top, c.GetStageBase(i) + c.GetStageHeight(i));
        }

        // The walls round a wide yard belong to the view of the site
        const site = typeof c.GetSiteBox == "function" ? JSON.parse(String(c.GetSiteBox())) : {};
        if (site.x0 !== undefined && x0 <= x1)
        {
            x0 = Math.min(x0, site.x0);
            x1 = Math.max(x1, site.x1);
            back = Math.max(back, site.y1);
        }

        if (x0 <= x1)
            this._director.SetSite((x0 + x1)*0.5, (front + back)*0.5, base, x1 - x0, back - front, top - base);

        this._introSide = this._introSide == 1 ? -1 : 1;
        // Over the slopes of a pass or a mountain the camera flies higher
        const entry = this.CurrentEntry();
        const terrain = entry && entry.level ? String(entry.level.terrain || "") : "";
        const rise = terrain == "pass" || terrain == "mountain" || terrain == "crag" ? this.introRiseHigh : this.introRise;
        this._director.PlayFlyIn(this.introSeconds, this.introBack, rise, this.introSwing*this._introSide);
    }

    // Plays the show of the target, or of the settlement: the camera flies around it in slow motion with the cinema bars; after()
    // goes on when it ends
    PlayShow(caption, after, stage)
    {
        if (!this._director || this._state == "show")
        {
            if (after)
                after();

            return;
        }

        const box = this.TargetBox(stage !== undefined ? stage : this._stage);
        this._director.SetPivot(box.x, (box.front + box.back)*0.5, box.base + box.height*0.35);
        this.PlayCollapse(this._target);
        this._director.PlayShow(this.showSeconds, this.showSwing*(Math.random() < 0.5 ? -1 : 1), this.showCloser, 14, this.showSlow);
        this._hud.SetCinema(true, caption);
        this._afterShow = after || null;
        this._showTimer = 0;
        this._state = "show";
        this.UpdateInput();
    }

    SelectWeapon(index)
    {
        // A tap on any weapon lets go of the grappling hook, and only that
        if (this._weapons.IsHookActive())
        {
            this._weapons.ReleaseHook();
            return;
        }

        if (this._state == "play" && this._weapons.IsWeaponAvailable(index) && (this._weapons.GetAmmo(index) > 0 || this._endless))
            this._weapons.SelectWeapon(index);
    }

    Finish(win)
    {
        if (this._state != "play" && this._state != "show")
            return;

        this._state = win ? "won" : "lost";
        this.UpdateInput();
        this.DuckMusic(win ? 5 : 3.5);
        this.Sound(win ? "win" : "lose");
        this.Haptic(win ? "success" : "error");
        this._hud.SetHint("");
        this._hud.SetAction("detonate", false);
        this._hud.SetAction("release", false);
        this.EndBattle();

        const share = this.LevelShare();
        const stars = win ? this.CountStars() : 0;
        const test = this._mode == "test";
        const firstWin = win && !test && !this._bonusList && (this.LoadProgress().level || 1) <= this._level;
        const coins = test ? 0 : win ? this.SaveProgress(stars) : this.PayLoss(share);
        const reward = firstWin ? this.GiveReward() : [];
        const progress = this.LoadProgress();
        this._hud.SetCoins(progress.coins || 0, true);

        let offer = null;
        if (!win && !test && this._offers < this.offerTimes)
        {
            const price = this.OfferPrice();
            const have = progress.coins || 0;
            offer = { shots: this.offerShots + 1, price: price, affordable: have >= price,
                      note: have >= price ? GameFlow.T("У тебя {0} монет", have) : GameFlow.T("Не хватает монет: есть {0}", have) };
        }

        this._hud.ShowResult(win, stars, share, coins, this._chestCoins, test, offer, reward);
        this.PlayResult(win, coins, stars);
        this.ShowOffers();
        this.OfferTutorial(win);
    }

    // Stars of a won level by the share of its shots left: one for the win, more for the shots saved
    CountStars()
    {
        if (this._endless || this._mode == "test")
            return 3;

        // A bonus level: by the share of its coins taken
        if (this._bonusLevel)
        {
            const share = this._lootTotal > 0 ? this._chestCoins/this._lootTotal : 1;
            let stars = 1;
            for (let i = 1; i < this._coinStars.length; i++)
            {
                if (share >= this._coinStars[i] - 1e-6)
                    stars = i + 1;
            }

            return Math.min(3, stars);
        }

        const left = this._ammoTotal > 0 ? this._weapons.GetTotalAmmo()/this._ammoTotal : 0;
        let stars = 1;
        for (let i = 1; i < this._stars.length; i++)
        {
            if (left >= this._stars[i] - 1e-6)
                stars = i + 1;
        }

        return Math.min(3, stars);
    }

    // ---------------------------------------------------------------------------------------------------------------
    // Shop: weapons are bought for coins from the level they come in, then upgraded

    IsOwned(title, progress)
    {
        const shop = this._shop[title];
        if (!shop)
            return false;

        return !shop.price || !!((progress || this.LoadProgress()).owned || {})[title];
    }

    UpgradePrice(title, level)
    {
        const steps = this.UpgradeConfig().priceSteps || [1, 2.2, 4, 7];
        const base = (this._shop[title] || {}).upgrade || 100;
        return Math.round(base*steps[Math.min(level, steps.length - 1)]/10)*10;
    }

    // Buys the weapon or its next upgrade; returns false when it cannot be done now
    Buy(index)
    {
        const title = this._titles[index];
        const shop = this._shop[title];
        const progress = this.LoadProgress();
        if (!shop)
            return false;

        const owned = this.IsOwned(title, progress);
        const level = this.UpgradeLevel(index);
        if (owned && level >= (this.UpgradeConfig().maxLevel || 4))
            return false;

        if (!owned && (shop.from || 1) > (progress.level || 1))
        {
            this._hud.ShowToast(GameFlow.T("Откроется на уровне {0}", shop.from));
            return false;
        }

        const price = owned ? this.UpgradePrice(title, level) : shop.price;
        if ((progress.coins || 0) < price)
        {
            this._hud.ShowToast(GameFlow.T("Мало монет"));
            this.Haptic("error");
            return false;
        }

        progress.coins -= price;
        if (owned)
        {
            progress.upgrades = progress.upgrades || {};
            progress.upgrades[title] = level + 1;
        }
        else
        {
            progress.owned = progress.owned || {};
            progress.owned[title] = true;
        }

        this.WriteProgress(progress);
        this._weapons.SetWeaponUpgrade(index, this.UpgradeLevel(index));
        this._weapons.SetWeaponAimError(index, this.AimError(this.UpgradeLevel(index), title));
        this._hud.SetWeaponUpgrades(this._titles.map((t, i) => this.UpgradeLevel(i)));
        this._hud.SetCoins(progress.coins, true);
        this._hud.ShowToast(owned ? GameFlow.T("Улучшено!") : GameFlow.T("Новое орудие: {0}!", GameFlow.T(this.names[title] || title)));
        this.Sound("confirm");
        this.Sound("coins", 0.6);
        this.Haptic("success");
        return true;
    }

    // What to buy after a level: the cheapest next upgrade of a weapon owned and the cheapest weapon of the shop open now
    Offers()
    {
        const progress = this.LoadProgress();
        const maxLevel = this.UpgradeConfig().maxLevel || 4;
        let upgrade = null;
        let weapon = null;
        for (let i = 0; i < this._titles.length; i++)
        {
            const title = this._titles[i];
            const shop = this._shop[title];
            if (!shop)
                continue;

            if (this.IsOwned(title, progress))
            {
                const level = this.UpgradeLevel(i);
                const price = this.UpgradePrice(title, level);
                if (level < maxLevel && (!upgrade || price < upgrade.price))
                    upgrade = { index: i, price: price };
            }
            else if ((shop.from || 1) <= (progress.level || 1) && (!weapon || shop.price < weapon.price))
                weapon = { index: i, price: shop.price };
        }

        return [weapon, upgrade].filter((o) => o).map((o) => this.ShopRow(o.index, progress, true));
    }

    // How a weapon is shown in the arsenal, and short in the offers
    ShopRow(index, progress, short)
    {
        const title = this._titles[index];
        const shop = this._shop[title] || {};
        const name = GameFlow.T(this.names[title] || title);
        const maxLevel = this.UpgradeConfig().maxLevel || 4;
        const owned = this.IsOwned(title, progress);
        const level = this.UpgradeLevel(index);
        const locked = !owned && (shop.from || 1) > (progress.level || 1);
        const price = owned ? this.UpgradePrice(title, level) : (shop.price || 0);
        if (short)
        {
            return { index: index, icon: "UI/icon_" + title + ".png", owned: owned, level: level, maxLevel: maxLevel,
                     price: price, affordable: (progress.coins || 0) >= price, locked: false, lockText: "", title: name,
                     info: owned ? GameFlow.T("Сильнее: ур. {0} из {1}", level + 1, maxLevel) : GameFlow.T("Новое орудие!") };
        }

        return {
            index: index, icon: "UI/icon_" + title + ".png", owned: owned, level: level, maxLevel: maxLevel, price: price,
            affordable: (progress.coins || 0) >= price, locked: locked, title: name,
            info: owned && level < maxLevel ? GameFlow.T("Сильнее удар, точнее, больше выстрелов") : GameFlow.T(this.descriptions[title] || ""),
            lockText: locked ? GameFlow.T("Откроется\nна уровне {0}", shop.from) : ""
        };
    }

    ShowOffers()
    {
        if (this._mode == "test")
        {
            this._offerRows = [];
            this._hud.ShowOffers([]);
            return;
        }

        this._offerRows = this.Offers();
        this._hud.ShowOffers(this._offerRows);
    }

    TakeOffer(row)
    {
        const offer = this._offerRows[row];
        if (!offer || !this.Buy(offer.index))
            return;

        if (this._coaching && this._coaching.name == "upgrade_offer")
        {
            this.EndCoach("upgrade_offer");
            this.MarkTutorial("upgrade_tab");
            this.MarkTutorial("upgrade");
        }

        if (this._state == "lost")
            this.JoinBattery(offer.index);

        this.ShowOffers();
    }

    OfferPrice()
    {
        return Math.round(this.offerPrice*(1 + this._offers*0.5)/10)*10;
    }

    // Extra shots after a defeat: the coins go, the weapons of the level get their shots and the battle goes on
    BuyShots()
    {
        if (this._state != "lost")
            return;

        const progress = this.LoadProgress();
        const price = this.OfferPrice();
        if ((progress.coins || 0) < price)
        {
            this._hud.ShowToast(GameFlow.T("Мало монет"));
            this.Haptic("error");
            return;
        }

        progress.coins -= price;
        this.WriteProgress(progress);
        this._offers++;
        this.PlayContinued(price);

        // The cannon gets its shots and the strongest weapon at hand one more
        const cannon = this._titles.indexOf("cannon");
        let strongest = -1;
        for (let i = 0; i < this._titles.length; i++)
        {
            if (this._titles[i] != "nuke" && this._weapons.IsWeaponAvailable(i) &&
                (strongest < 0 || this.ShotPower(i) > this.ShotPower(strongest)))
                strongest = i;
        }

        const given = [];
        for (let k = 0; k < this.offerShots; k++)
            given.push(cannon >= 0 && this._weapons.IsWeaponAvailable(cannon) ? cannon : strongest);

        given.push(strongest);
        for (const index of given)
        {
            if (index < 0)
                continue;

            this._weapons.SetWeaponAmmo(index, this._weapons.GetAmmo(index) + 1);
            this._ammoTotal++;
        }

        this._hud.HideResult();
        this._hud.SetCoins(progress.coins, true);
        this._hud.ShowToast(GameFlow.T("+{0} выстрела!", given.filter((i) => i >= 0).length));
        this._state = "play";
        this._timer = 0;
        this._chargesTimer = 0;
        const weakest = this.WeakestWeapon();
        if (weakest >= 0)
            this._weapons.SelectWeapon(weakest);

        this.UpdateInput();
    }

    // The button of the result window: a won level leads to the next one, a castle of the test ground back to the menu
    NextLevel()
    {
        if (this._mode == "test")
        {
            this.OpenMenu("tests");
            return;
        }

        // From the list of the bonus levels a won one leads to the next of them, the last back to the list
        if (this._bonusList && this._state == "won")
        {
            const next = this.BonusLevels().find((n) => n > this._level);
            if (!next)
            {
                this.OpenMenu("bonus");
                return;
            }

            this._level = next;
            this.StartLevel();
            return;
        }

        if (this._state == "won")
            this._level++;

        this.StartLevel();
    }

    // ---------------------------------------------------------------------------------------------------------------
    // Bonuses and the shells of the stock

    // { from: { kind: the level it opens at } (or one level for all of them), gift: charges given when one opens, price:
    // { kind: coins }, pack: charges of a pack, packPrice, rewards: { from, every, cycle: [kinds in turn], count } } - a
    // first win of every few levels gives a charge. first - the level the column of the bonuses shows from
    BonusConfig()
    {
        const config = (this._config && this._config.bonuses) || {};
        const from = config.from !== undefined ? config.from : { saboteur: 3, tornado: 6, nuke: 9 };
        const opens = {};
        for (const kind of this.bonusKinds)
            opens[kind] = typeof from == "object" ? from[kind] || 1 : from;

        return { from: opens, first: Math.min(...this.bonusKinds.map((kind) => opens[kind])), gift: config.gift !== undefined ? config.gift : 1,
                 price: config.price || { saboteur: 200, tornado: 300, nuke: 500 }, pack: config.pack || 3,
                 packPrice: config.packPrice || { saboteur: 500, tornado: 750, nuke: 1250 },
                 rewards: config.rewards || { from: 3, every: 3, cycle: ["saboteur", "tornado", "nuke"], count: 1 } };
    }

    // A bonus is open once the player has come to its level; the test ground has them all
    BonusOpen(kind, progress)
    {
        return this._mode == "test" || ((progress || this.LoadProgress()).level || 1) >= this.BonusConfig().from[kind];
    }

    BonusCharges(kind, progress)
    {
        return Math.max(0, ((progress || this.LoadProgress()).bonuses || {})[kind] || 0);
    }

    AddBonus(kind, count)
    {
        const progress = this.LoadProgress();
        progress.bonuses = progress.bonuses || {};
        progress.bonuses[kind] = Math.max(0, (progress.bonuses[kind] || 0) + count);
        this.WriteProgress(progress);
    }

    // The row of the bonuses over the dock: their charges, a plus on the empty ones; the test ground has them for free
    ShowBonuses()
    {
        const test = this._mode == "test";
        const progress = this.LoadProgress();
        const config = this.BonusConfig();
        const shown = test || (progress.level || 1) >= config.first ||
                      this.bonusKinds.some((kind) => this.BonusCharges(kind, progress) > 0);
        this._hud.SetBonuses(shown ? this.bonusKinds.map((kind) => ({
            kind: kind, icon: this.bonusIcons[kind], count: test ? -1 : this.BonusCharges(kind, progress),
            active: kind == "nuke" && !!this._bonusNuke, locked: !this.BonusOpen(kind, progress), from: config.from[kind] })) : []);
    }

    // A tap on a bonus: with charges it acts on the stage in play, without them its purchase window opens
    UseBonus(kind)
    {
        const test = this._mode == "test";
        if (!this.BonusOpen(kind))
        {
            this._hud.ShowToast(GameFlow.T("Откроется на уровне {0}", this.BonusConfig().from[kind]));
            this.Haptic("error");
            return;
        }

        if (!test && this.BonusCharges(kind) <= 0)
        {
            this.OpenBonusShop(kind);
            return;
        }

        // A flight of the camera or a stage coming down is hurried as a tap on the field does: the bonus acts after it
        if (!this._paused && !this.IsCoachWaiting() && this.HurryFlight())
        {
            this._bonusQueued = kind;
            this.Haptic("light");
            return;
        }

        if (this._state != "play" || this._paused || this.IsCoachWaiting() || this._taken[this._stage] || this.IsFalling(this._stage))
        {
            this._hud.ShowToast(GameFlow.T("Сейчас нельзя"));
            this.Haptic("error");
            return;
        }

        if (kind == "nuke")
        {
            this.ArmNuke();
            return;
        }

        if (kind == "tornado" && this._castle.IsTornadoActive())
        {
            this._hud.ShowToast(GameFlow.T("Смерч ещё бушует"));
            return;
        }

        const used = kind == "saboteur" ? this._castle.Sabotage(this._stage) : this._castle.SummonTornado(this._stage);
        if (!used)
            return;

        if (!test)
            this.AddBonus(kind, -1);

        this.CountBonus(kind);

        this._hud.ShowToast(GameFlow.T("{0}!", GameFlow.T(this.bonusNames[kind])));
        this.Haptic("heavy");
        this.ShowBonuses();
    }

    // The nuke of the bonus: the weapon joins the battery with one shot more and comes into the hands; the charge goes
    // with the shot, an unfired one comes back when the battle ends
    ArmNuke()
    {
        const index = this._titles.indexOf("nuke");
        if (index < 0)
            return;

        // The test ground and the endless cheat pay nothing for it, but it has to be in the battery to come into the hands
        if ((this._endless || this._mode == "test") && (!this._weapons.IsWeaponAvailable(index) || this._weapons.GetAmmo(index) == 0))
        {
            const had = this._weapons.IsWeaponAvailable(index);
            this._weapons.SetWeaponAvailable(index, true);
            this._weapons.SetWeaponAmmo(index, 1);
            if (!had)
                this._hud.LayoutWeapons(this._titles.map((t, i) => this._weapons.IsWeaponAvailable(i)));
        }

        if (!this._bonusNuke && !this._endless && this._mode != "test")
        {
            const had = this._weapons.IsWeaponAvailable(index);
            const ammo = had ? this._weapons.GetAmmo(index) : 0;
            this._weapons.SetWeaponAvailable(index, true);
            this._weapons.SetWeaponAmmo(index, ammo + 1);
            this._bonusNuke = { index: index, ammo: ammo + 1, had: had };
            if (!had)
                this._hud.LayoutWeapons(this._titles.map((t, i) => this._weapons.IsWeaponAvailable(i)));
        }

        this._weapons.SelectWeapon(index);
        this.Sound("confirm");
        this.Haptic("medium");
        this.ShowBonuses();
    }

    DisarmNuke()
    {
        const nuke = this._bonusNuke;
        this._bonusNuke = null;
        if (!nuke)
            return;

        const ammo = Math.max(0, this._weapons.GetAmmo(nuke.index) - 1);
        this._weapons.SetWeaponAmmo(nuke.index, ammo);
        if (!nuke.had && ammo == 0)
            this._weapons.SetWeaponAvailable(nuke.index, false);
    }

    // The nuke's charge goes when its shot has gone; a bonus just bought is shown for a tap once the battle is in play
    UpdateBonuses(dt)
    {
        if (this._bonusQueued && (this._state == "won" || this._state == "lost"))
            this._bonusQueued = null;

        if (this._bonusQueued && this._state == "play" && this._falls.length == 0 && !this._paused && !this.IsCoachWaiting())
        {
            const kind = this._bonusQueued;
            this._bonusQueued = null;
            this.UseBonus(kind);
        }

        if (this._bonusCoach && this._state == "play" && !this._coaching)
        {
            const kind = this._bonusCoach;
            this._bonusCoach = null;
            this.CoachBonus(kind);
        }

        const nuke = this._bonusNuke;
        if (nuke && !this._weapons.IsWeaponAvailable(nuke.index))
            this._bonusNuke = null;
        else if (nuke)
        {
            const ammo = this._weapons.GetAmmo(nuke.index);
            if (ammo < nuke.ammo)
            {
                this._bonusNuke = null;
                this.AddBonus("nuke", -1);
                this.CountBonus("nuke");
                this.ShowBonuses();

                // The camera cranes up and back to see the whole blast; the world slows a little when it goes off
                if (this._director)
                    this._director.PlayCrane(this.nukeShow.seconds, 0, this.nukeShow.closer, this.nukeShow.rise, 0.9);

                this._nukeWatch = this.nukeShow.seconds;
            }
            else
                nuke.ammo = ammo;
        }

        if (this._nukeWatch > 0 && this._castle)
        {
            this._nukeWatch -= dt;
            if (this._castle.TakeBigBlast(500) > 0)
            {
                this._nukeWatch = 0;
                this._nukeSlowLeft = this.nukeShow.slowSeconds;
                if (this._director)
                    this._director.SetSlowMotion("nuke", this.nukeShow.slow);
            }
        }

        if (this._nukeSlowLeft > 0)
        {
            this._nukeSlowLeft -= this._director ? this._director.GetRealDelta() : dt;
            if (this._nukeSlowLeft <= 0 && this._director)
                this._director.SetSlowMotion("nuke", 1);
        }

    }

    // The purchase window of a bonus stops the battle as the pause does
    OpenBonusShop(kind)
    {
        if (this._bonusShop || this._paused || this._hud.IsMenuShown() || this._hud.IsResultShown() || !this.BonusOpen(kind))
            return;

        this._bonusShop = kind;
        this._paused = true;
        if (this._director)
            this._director.SetSlowMotion("pause", 0.001);

        this._hud.ShowBonusShop(this.BonusShopInfo(kind));
        this.UpdateInput();
    }

    BonusShopInfo(kind)
    {
        const T = GameFlow.T;
        const config = this.BonusConfig();
        const progress = this.LoadProgress();
        const coins = progress.coins || 0;
        const one = config.price[kind] || 0, pack = config.packPrice[kind] || 0;
        const saving = one > 0 ? Math.round((1 - pack/(one*config.pack))*100) : 0;
        return { kind: kind, title: T(this.bonusNames[kind]), text: T(this.bonusDescriptions[kind]), art: this.bonusArt[kind],
                 have: T("Сейчас у тебя: {0}", this.BonusCharges(kind, progress)), coins: coins,
                 one: { count: 1, price: one, affordable: coins >= one },
                 pack: { count: config.pack, price: pack, affordable: coins >= pack, tag: saving > 0 ? T("Выгода {0}%", saving) : "" } };
    }

    // Buys one charge or the pack of the bonus whose window is open; the window closes, the bonus waits for a tap
    BuyBonus(pack)
    {
        const kind = this._bonusShop;
        if (!kind)
            return;

        const config = this.BonusConfig();
        const price = (pack ? config.packPrice[kind] : config.price[kind]) || 0;
        const count = pack ? config.pack : 1;
        const progress = this.LoadProgress();
        if ((progress.coins || 0) < price)
        {
            this._hud.ShowBonusShopShort();
            this.Haptic("error");
            this.OpenBankOver(price);
            return;
        }

        progress.coins -= price;
        progress.bonuses = progress.bonuses || {};
        progress.bonuses[kind] = (progress.bonuses[kind] || 0) + count;
        this.WriteProgress(progress);
        this._hud.SetCoins(progress.coins, true);
        this.Sound("confirm");
        this.Sound("coins", 0.6);
        this.Haptic("success");
        this.CloseBonusShop();
        this._hud.ShowToast(GameFlow.T("+{0} · {1}", count, GameFlow.T(this.bonusNames[kind])));
        this.ShowBonuses();
        this._hud.BumpBonus(kind);
        this._bonusCoach = kind;
    }

    // The coach over the button of the bonus just bought: the rest of the screen waits for its tap, the tap uses it
    CoachBonus(kind)
    {
        if (!this._hud.BonusButton(kind) || this.BonusCharges(kind) <= 0)
            return;

        this.Coach({ name: "bonus_" + kind, again: true, wait: false, pad: 6, text: GameFlow.T("Нажми, чтобы применить"),
                     target: () => this._hud.BonusButton(kind) });
    }

    CloseBonusShop()
    {
        if (!this._bonusShop)
            return;

        if (this._bankOver)
            this.CloseBankOver(false);

        this._bonusShop = null;
        this._paused = false;
        if (this._director)
            this._director.SetSlowMotion("pause", 1);

        this._hud.HideBonusShop();
        this.UpdateInput();
    }

    // The purchase of a bonus short of coins opens the bank over the paused battle: the battle stays as it was, the
    // purchase window comes back when the bank closes - by its cross, or by itself a moment after a purchase that pays
    // for the bonus
    // A tap on a coin plate: the tab of the bank in the menu; in the battle the bank over it, paused - over the purchase
    // window of a bonus when it is open
    OpenBank()
    {
        if (this._bankOver || this._hud.IsPauseShown())
            return;

        if (this._hud.IsMenuShown())
        {
            this._tab = "bank";
            this.RefreshMenu();
            return;
        }

        const pause = !this._bonusShop;
        if (pause)
        {
            this._paused = true;
            if (this._director)
                this._director.SetSlowMotion("pause", 0.001);
        }

        this.OpenBankOver(0);
        if (this._bankOver)
            this._bankOver.pause = pause;
    }

    // menu - opened from the arsenal: the bank goes back to it. price - the coins wanted (0 - opened by a tap on the
    // coins: no purchase takes it back by itself)
    OpenBankOver(price, menu)
    {
        if (this._bankOver)
            return;

        this._bankOver = { price: price, back: -1, menu: !!menu };
        if (!menu && this._bonusShop)
            this._hud.HideBonusShop();

        this.ShowBankOver();
        this._hud.ShowBankOver(true, !!menu);
        if (!menu)
            this.SetWorldDrawn(false);

        this.UpdateInput();
    }

    // The list of the bank over the battle: how many coins the bonus still wants under its title
    ShowBankOver()
    {
        const progress = this.LoadProgress();
        this._hud.SetCoins(progress.coins || 0, true);
        this.ShowBank(progress);
        this._hud.ShowTab("bank");
    }

    // back - the purchase window of the bonus comes back over the battle
    CloseBankOver(back)
    {
        const over = this._bankOver;
        if (!over)
            return;

        this._bankOver = null;
        this._bankKey = null;
        this._hud.ShowBankOver(false, over.menu);
        if (over.menu)
        {
            this.RefreshMenu();
            return;
        }

        this.SetWorldDrawn(true);
        const progress = this.LoadProgress();
        this._hud.SetCoins(progress.coins || 0, true);
        if (back && this._bonusShop)
            this._hud.ShowBonusShop(this.BonusShopInfo(this._bonusShop));

        if (over.pause)
        {
            this._paused = false;
            if (this._director)
                this._director.SetSlowMotion("pause", 1);
        }

        this.UpdateInput();
    }

    // A charge of a bonus bought in the arsenal for its price; short of coins the bank opens over the arsenal
    BuyBonusInMenu(kind)
    {
        const progress = this.LoadProgress();
        const config = this.BonusConfig();
        if (!this.BonusOpen(kind, progress))
            return;

        const price = config.price[kind] || 0;
        if ((progress.coins || 0) < price)
        {
            this.Haptic("error");
            this.OpenBankOver(price, true);
            return;
        }

        progress.coins -= price;
        progress.bonuses = progress.bonuses || {};
        progress.bonuses[kind] = (progress.bonuses[kind] || 0) + 1;
        this.WriteProgress(progress);
        this.Sound("confirm");
        this.Sound("coins", 0.6);
        this.Haptic("success");
        this.RefreshMenu();
        this._hud.BumpBonusRow(kind);
    }

    // How a bonus is shown in the arsenal
    BonusRow(kind, progress)
    {
        const config = this.BonusConfig();
        const price = config.price[kind] || 0;
        const locked = !this.BonusOpen(kind, progress);
        return { kind: kind, count: this.BonusCharges(kind, progress), price: price, affordable: (progress.coins || 0) >= price,
                 locked: locked, lockText: locked ? GameFlow.T("Откроется\nна уровне {0}", config.from[kind]) : "" };
    }

    UpdateBankOver(realDt)
    {
        const over = this._bankOver;
        if (!over || over.back < 0)
            return;

        over.back -= realDt;
        if (over.back <= 0)
            this.CloseBankOver(true);
    }

    // The bonus charges a first win of the level gives: the level's own "bonus" ({ kind: count }), else the rule of the
    // bonuses - every few levels one charge, the kinds in turn. [{ kind, count }]
    LevelReward(level)
    {
        const entry = this.LevelConfig(level);
        const config = this.BonusConfig();
        const open = (kind) => this.bonusKinds.indexOf(kind) >= 0 && config.from[kind] <= level;
        const own = entry && entry.round == 0 ? entry.level.bonus : null;
        if (own)
            return Object.keys(own).filter((kind) => open(kind) && own[kind] > 0).map((kind) => ({ kind: kind, count: own[kind] }));

        const rule = config.rewards;
        const from = rule.from || 3, every = rule.every || 3;
        if (!rule.cycle || rule.cycle.length == 0 || level < from || (level - from)%every != 0)
            return [];

        // A kind of the turn still locked gives way to the last one opened
        let kind = rule.cycle[Math.floor((level - from)/every)%rule.cycle.length];
        if (!open(kind))
            kind = this.bonusKinds.filter(open).sort((a, b) => config.from[b] - config.from[a])[0];

        return kind ? [{ kind: kind, count: rule.count || 1 }] : [];
    }

    // Gives the reward of the level won for the first time; the victory window shows it
    GiveReward()
    {
        const reward = this.LevelReward(this._level);
        for (const item of reward)
            this.AddBonus(item.kind, item.count);

        if (reward.length > 0)
            this.ShowBonuses();

        return reward.map((item) => ({ icon: this.bonusIcons[item.kind], count: item.count, name: GameFlow.T(this.bonusNames[item.kind]) }));
    }

    // Shells bought in the arsenal of old for a weapon owned (no longer sold): they join its shots in every battle till
    // they are fired
    StockShots(index)
    {
        if (this._mode == "test" || this._endless)
            return 0;

        const title = this._titles[index];
        const stock = (this.LoadProgress().stock || {})[title] || 0;
        if (stock > 0)
        {
            this._stockArmed = this._stockArmed || {};
            this._stockArmed[title] = stock;
        }

        return stock;
    }

    // The battle is over: the shells of the stock it did not fire stay in the stock - the level's own shots go first
    SettleStock()
    {
        const armed = this._stockArmed;
        this._stockArmed = null;
        if (!armed)
            return;

        const progress = this.LoadProgress();
        progress.stock = progress.stock || {};
        for (const title of Object.keys(armed))
        {
            const index = this._titles.indexOf(title);
            const left = index >= 0 ? this._weapons.GetAmmo(index) : 0;
            progress.stock[title] = Math.max(0, Math.min(armed[title], left));
        }

        this.WriteProgress(progress);
    }

    // What the end of a battle settles, whether won, lost or left: the unfired nuke of the bonus, the shells, the
    // tutorial steps, the purchase window
    EndBattle()
    {
        this.EndPlay();
        this._bonusCoach = null;
        this._nukeWatch = 0;
        if (this._nukeSlowLeft > 0 && this._director)
            this._director.SetSlowMotion("nuke", 1);

        this._nukeSlowLeft = 0;
        this.CloseBonusShop();
        this.DisarmNuke();
        this.SettleStock();
        this._learned = null;
        this.ClearCoach();
    }

    // ---------------------------------------------------------------------------------------------------------------
    // The records of the plays: one a try of a level, for the analysis of the balance. In a browser they are kept in
    // localStorage and, when the page comes from the local dev server (Work/castle/serve_web.py), posted to its /stats
    // as they change; elsewhere in the save. A record changes after its end too: a continue bought after a loss, the
    // retry - the same id is written again (the server keeps every version, the last one counts)

    // { attempts: { "mode:level": tries }, records: [...] }
    LoadPlays()
    {
        const empty = { attempts: {}, records: [] };
        if (this._freshRun)
            return this._playsMemory || (this._playsMemory = empty);

        try
        {
            if (typeof localStorage !== "undefined")
                return JSON.parse(localStorage.getItem(this.playsKey) || "null") || empty;
        }
        catch (error)
        {
            return this._playsMemory || (this._playsMemory = empty);
        }

        if (typeof o2libs !== "undefined" && o2libs.Saves)
            return o2libs.Saves.Get("plays") || empty;

        return this._playsMemory || (this._playsMemory = empty);
    }

    // The record goes in in place of its older version, the oldest ones go out past the cap
    SavePlay(record)
    {
        const plays = this.LoadPlays();
        const at = plays.records.findIndex((r) => r.id == record.id);
        if (at >= 0)
            plays.records[at] = record;
        else
            plays.records.push(record);

        const browser = typeof localStorage !== "undefined";
        const cap = browser ? this.playsCapBrowser : this.playsCapSave;
        if (plays.records.length > cap)
            plays.records.splice(0, plays.records.length - cap);

        if (this._freshRun)
            this._playsMemory = plays;
        else
        {
            try
            {
                if (browser)
                    localStorage.setItem(this.playsKey, JSON.stringify(plays));
                else if (typeof o2libs !== "undefined" && o2libs.Saves)
                {
                    o2libs.Saves.Set("plays", plays);
                    o2libs.Saves.Save();
                }
                else
                    this._playsMemory = plays;
            }
            catch (error)
            {
                print("GameFlow: the records of the plays are not saved: " + error);
            }
        }

        this.PostPlay(record);
    }

    // The local dev server takes every record: a line of Work/castle/stats/plays.jsonl
    PostPlay(record)
    {
        if (typeof fetch !== "function" || typeof location === "undefined" || !/^(localhost|127\.0\.0\.1)$/.test(location.hostname))
            return;

        fetch("/stats", { method: "POST", headers: { "Content-Type": "application/json" }, body: JSON.stringify(record) })
            .catch(() => {});
    }

    // Where the record comes from: the build of the page in a browser, the levels config it was played with
    PlaysBuild()
    {
        let hash = 5381;
        const config = JSON.stringify(this._config || {});
        for (let i = 0; i < config.length; i++)
            hash = ((hash << 5) + hash + config.charCodeAt(i)) | 0;

        const browser = typeof document !== "undefined";
        return { platform: browser ? "web" : "native", page: browser ? String(document.lastModified) : "",
                 levels: (hash >>> 0).toString(16), screen: Math.round(this._hud.GetWidth()) + "x" + Math.round(this._hud.GetHeight()) };
    }

    // A try begins with the play of the level: what it was given, what the player had
    BeginPlay()
    {
        const progress = this.LoadProgress();
        const plays = this.LoadPlays();
        const key = this._mode + ":" + (this._mode == "test" ? this._test : this._level);
        plays.attempts[key] = (plays.attempts[key] || 0) + 1;

        const last = this._lastPlay;
        const retry = !!(last && last.key == key && last.result == "loss");
        if (retry)
        {
            last.afterLoss.retried = true;
            this.SavePlay(this.PlayRecord(last));
        }

        const plan = {}, upgrades = {};
        const ammo = [];
        for (let i = 0; i < this._titles.length; i++)
        {
            ammo.push(this._weapons.GetAmmo(i));
            if (!this._weapons.IsWeaponAvailable(i))
                continue;

            plan[this._titles[i]] = ammo[i];
            upgrades[this._titles[i]] = this.UpgradeLevel(i);
        }

        const now = Date.now();
        this._play = {
            id: now.toString(36) + Math.floor(Math.random()*1e6).toString(36), key: key, mode: this._mode,
            level: this._mode == "test" ? this._test + 1 : this._level, attempt: plays.attempts[key], retry: retry,
            result: "", started: new Date(now).toISOString(), ended: "", duration: 0, played: 0,
            stages: { total: this._stages.length, taken: 0, last: 0 }, share: 0, stars: 0,
            plan: plan, planTotal: Object.keys(plan).reduce((sum, title) => sum + plan[title], 0), given: {},
            fired: {}, left: {}, shotsFired: 0,
            coins: { start: progress.coins || 0, end: 0, paid: 0, chests: 0 }, bonuses: {}, upgrades: upgrades,
            afterLoss: { continues: 0, spent: 0, retried: false }, build: this.PlaysBuild(),
            open: true, startMs: now, tickMs: now, lastAmmo: ammo
        };

        this._lastPlay = null;
        this.SavePlays(plays);
        this.SavePlay(this.PlayRecord(this._play));
    }

    SavePlays(plays)
    {
        if (this._freshRun)
            this._playsMemory = plays;
        else
        {
            try
            {
                if (typeof localStorage !== "undefined")
                    localStorage.setItem(this.playsKey, JSON.stringify(plays));
                else if (typeof o2libs !== "undefined" && o2libs.Saves)
                    o2libs.Saves.Set("plays", plays);
            }
            catch (error)
            {
                print("GameFlow: the records of the plays are not saved: " + error);
            }
        }
    }

    // Every frame of the battle: the shots gone and given by the weapons; the time played - the frames of the battle,
    // not its pauses
    CountShots(ammo)
    {
        const play = this._play;
        if (!play || !play.open)
            return;

        const now = Date.now();
        play.played += Math.min(0.25, Math.max(0, (now - play.tickMs)/1000));
        play.tickMs = now;
        for (let i = 0; i < ammo.length; i++)
        {
            const was = play.lastAmmo[i] || 0;
            const title = this._titles[i];
            if (ammo[i] < was)
                play.fired[title] = (play.fired[title] || 0) + was - ammo[i];
            else if (ammo[i] > was)
                play.given[title] = (play.given[title] || 0) + ammo[i] - was;
        }

        play.lastAmmo = ammo.slice();
    }

    CountBonus(kind)
    {
        if (this._play && this._play.open)
            this._play.bonuses[kind] = (this._play.bonuses[kind] || 0) + 1;
    }

    // The end of the battle: what was left; a battle left before a win or a loss is a quit
    EndPlay()
    {
        const play = this._play;
        if (!play || !play.open)
            return;

        play.open = false;
        const now = Date.now();
        play.duration = Math.round((now - play.startMs)/100)/10;
        play.played = Math.round(play.played*10)/10;
        play.ended = new Date(now).toISOString();
        play.left = {};
        for (let i = 0; i < this._titles.length; i++)
        {
            if (this._weapons.IsWeaponAvailable(i))
                play.left[this._titles[i]] = this._weapons.GetAmmo(i);
        }

        play.shotsFired = this._weapons.GetShotsFired();
        play.stages.taken = this._taken.filter((taken) => taken).length;
        play.stages.last = this._stage;
        play.share = Math.round(this.LevelShare()*1000)/1000;
        play.coins.chests = this._chestCoins;
        play.coins.end = this.LoadProgress().coins || 0;
        // A win or a loss is written with its pay by PlayResult
        if (this._state != "won" && this._state != "lost")
        {
            play.result = "quit";
            this._play = null;
            this.SavePlay(this.PlayRecord(play));
        }
    }

    // A win or a loss: the pay and the stars; a lost try stays at hand for a continue or a retry
    PlayResult(win, paid, stars)
    {
        const play = this._play;
        if (!play)
            return;

        play.result = win ? "win" : "loss";
        play.coins.paid = (play.coins.paid || 0) + (paid || 0);
        play.coins.end = this.LoadProgress().coins || 0;
        play.stars = stars || 0;
        this._play = null;
        this._lastPlay = win ? null : play;
        this.SavePlay(this.PlayRecord(play));
    }

    // Shots bought after a loss: the same try goes on
    PlayContinued(price)
    {
        const play = this._lastPlay;
        if (!play)
            return;

        play.afterLoss.continues++;
        play.afterLoss.spent += price;
        play.open = true;
        play.result = "";
        play.tickMs = Date.now();
        play.lastAmmo = this._titles.map((t, i) => this._weapons.GetAmmo(i));
        this._lastPlay = null;
        this._play = play;
    }

    // The record as it is kept: the working fields of the try left out
    PlayRecord(play)
    {
        const record = {};
        for (const key of Object.keys(play))
        {
            if (["open", "startMs", "tickMs", "lastAmmo", "key"].indexOf(key) < 0)
                record[key] = play[key];
        }

        return JSON.parse(JSON.stringify(record));
    }

    // The cheat: all the records as a file and in the clipboard in a browser, into the log elsewhere
    ExportPlays()
    {
        const plays = this.LoadPlays();
        const text = JSON.stringify(plays.records, null, 1);
        let where = "в логе (CC_STATS)";
        if (typeof document !== "undefined" && typeof Blob !== "undefined")
        {
            try
            {
                const link = document.createElement("a");
                link.href = URL.createObjectURL(new Blob([text], { type: "application/json" }));
                link.download = "castlecrush2-plays-" + new Date().toISOString().slice(0, 19).replace(/[:T]/g, "-") + ".json";
                document.body.appendChild(link);
                link.click();
                link.remove();
                where = "файл скачан";
                if (typeof navigator !== "undefined" && navigator.clipboard)
                    navigator.clipboard.writeText(text).catch(() => {});
            }
            catch (error)
            {
                print("GameFlow: the records are not exported: " + error);
            }
        }
        else
            print("CC_STATS " + JSON.stringify(plays.records));

        this._hud.SetCheatInfo("Статистика: записей " + plays.records.length + ", " + where);
    }

    // ---------------------------------------------------------------------------------------------------------------
    // Menu, pause

    OpenMenu(tab)
    {
        // A battle left for the menu is over; the one waiting behind it from the start has not begun
        if (this._state == "intro")
            this.ClearCoach();
        else
            this.EndBattle();

        this._tab = tab || this._tab;
        this._paused = false;
        this._hud.ShowPause(false);
        this._hud.HideResult();
        this._hud.ShowBattle(false);
        this._hud.ShowMenu(true);
        this.Music("music_menu");
        SlowReset(this._director);
        this.SetWorldDrawn(false);
        this.RefreshMenu();
        this.UpdateInput();
    }

    CloseMenu()
    {
        this.ClearCoach();
        this._hud.ShowMenu(false);
        this._hud.ShowBattle(true);
        this.SetWorldDrawn(true);
        if (this._director && this._state == "intro")
        {
            this._timer = 0;
            this.PlayIntro();
        }

        this.UpdateInput();
    }

    BuildMenu()
    {
        const count = this.CampaignCount();
        const eras = this._config.chapters || [{ title: "Средневековье", from: 1 }];
        const chapters = [];
        for (let i = 0; i < eras.length; i++)
        {
            const first = eras[i].from;
            const last = i + 1 < eras.length ? eras[i + 1].from - 1 : count;
            const cards = [];
            for (let n = first; n <= last; n++)
            {
                const entry = this.LevelConfig(n);
                cards.push({ id: n, number: n, name: entry.level.name ? GameFlow.T(entry.level.name) : GameFlow.T("Замок {0}", n),
                             preview: "UI/Cards/" + entry.preview + ".png" });
            }

            chapters.push({ title: GameFlow.T("Глава {0} · {1}", i + 1, GameFlow.T(eras[i].title)), sub: GameFlow.T("Замки {0}–{1}", first, last), cards: cards });
        }

        this._hud.BuildCards("campaign", chapters);

        const tests = this._config.tests || [];
        const testCards = tests.map((t, i) => ({ id: i, number: i + 1, name: t.name ? GameFlow.T(t.name) : GameFlow.T("Тест {0}", i + 1),
                                                 preview: "UI/Cards/test_" + Pad(i + 1) + ".png" }));
        this._hud.BuildCards("tests", [{ title: GameFlow.T("Полигон"), sub: GameFlow.T("Все орудия, бесконечные выстрелы"), cards: testCards }]);

        const bonusCards = this.BonusLevels().map((n) => ({ id: n, number: n, name: GameFlow.T(this.LevelConfig(n).level.name),
                                                            preview: "UI/Cards/" + this.LevelConfig(n).preview + ".png" }));
        this._hud.BuildCards("bonus", [{ title: GameFlow.T("Бонусные уровни"), sub: GameFlow.T("Каждый бонусный замок по разу"), cards: bonusCards }]);

        const T = GameFlow.T;
        this._hud.BuildArsenal(T("Бонусы"), this.bonusKinds.map((kind) => ({ kind: kind, icon: this.bonusArt[kind], title: T(this.bonusNames[kind]),
                                                                              info: T(this.bonusDescriptions[kind]) })),
                               T("Орудия"), this.ArsenalWeapons().map((i) => ({ index: i, icon: "UI/icon_" + this._titles[i] + ".png" })));
    }

    // The weapons of the arsenal: those of the shop, by their index in the battery, in the order they open
    ArsenalWeapons()
    {
        const out = [];
        for (let i = 0; i < this._titles.length; i++)
        {
            if (this._shop[this._titles[i]])
                out.push(i);
        }

        const from = (i) => this._shop[this._titles[i]].from || 0;
        return out.sort((a, b) => from(a) - from(b) || a - b);
    }


    RefreshMenu()
    {
        const progress = this.LoadProgress();
        const opened = progress.level || 1;
        const stars = progress.levelStars || [];
        this._hud.SetCoins(progress.coins || 0, true);

        const cards = {};
        const count = this.CampaignCount();
        const current = Math.min(opened, count);
        for (let n = 1; n <= count; n++)
            cards[n] = { stars: stars[n] || 0, locked: n > opened, current: n == current };

        this._hud.ShowCards("campaign", cards);
        this._hud.ShowCards("tests", {});
        this._hud.ShowCards("bonus", {});
        const entry = this.LevelConfig(current);
        this._hud.SetPlayLevel(GameFlow.T("Уровень {0}", current) + (entry && entry.level.name ? " · " + GameFlow.T(entry.level.name) : ""));

        this._hud.ShowUpgrades(this.ArsenalWeapons().map((i) => this.ShopRow(i, progress)));
        this._hud.ShowBonusRows(this.bonusKinds.map((kind) => this.BonusRow(kind, progress)));
        this.ShowBank(progress);
        this._hud.ShowTab(this._tab, this._tab == "campaign" ? current : undefined);
        this.MenuTutorials();
    }

    // The menu covers the whole screen: the 3D camera stops drawing under it. A level loaded from the menu has its world
    // drawn once the loading screen covers it: the first frames of the world compile its shaders
    SetWorldDrawn(drawn)
    {
        this._worldDrawn = drawn;
        if (drawn && this._loading && this._loading.holdWorld)
            return;

        if (this._director)
            this._director.SetDrawn(drawn);
    }

    Pause(on)
    {
        if (on && this._loading)
            return;

        if (this._hud.IsMenuShown())
        {
            this._hud.ShowPause(on, false, this.SettingsCaptions());
            return;
        }

        this._paused = on;
        if (this._director)
            this._director.SetSlowMotion("pause", on ? 0.001 : 1);

        this._hud.ShowPause(on, true, this.SettingsCaptions());
        this.UpdateInput();
    }

    QualityCaption()
    {
        const T = GameFlow.T;
        return T("Графика: {0}", this._qualityMode == "auto" ?
            T("авто") + " (" + T(this.qualityNames[this.DrawnQuality()]) + ")" : T(this.qualityNames[this._quality]));
    }

    // The captions of the setting buttons (the graphics, the language) and the states of the toggles (the sound, the
    // music, the haptics)
    SettingsCaptions()
    {
        const T = GameFlow.T;
        return { quality: this.QualityCaption(),
                 language: T("Язык: {0}", this._languageNames[GameFlow._language] || GameFlow._language),
                 sound: this._sounds ? !this._sounds.IsMuted() : true,
                 music: this._sounds ? this._sounds.IsMusicOn() : true,
                 haptics: this._sounds ? this._sounds.IsHapticsOn() : true };
    }

    ToggleMusic()
    {
        if (!this._sounds)
            return;

        this._sounds.SetMusicOn(!this._sounds.IsMusicOn());
        const progress = this.LoadProgress();
        progress.music = this._sounds.IsMusicOn();
        this.WriteProgress(progress);
        this._hud.SetSettingsCaptions(this.SettingsCaptions());
    }

    ToggleSound()
    {
        if (!this._sounds)
            return;

        this._sounds.SetMuted(!this._sounds.IsMuted());
        const progress = this.LoadProgress();
        progress.muted = this._sounds.IsMuted();
        this.WriteProgress(progress);
        this._hud.SetSettingsCaptions(this.SettingsCaptions());
    }

    ToggleHaptics()
    {
        if (!this._sounds)
            return;

        this._sounds.SetHapticsOn(!this._sounds.IsHapticsOn());
        const progress = this.LoadProgress();
        progress.haptics = this._sounds.IsHapticsOn();
        this.WriteProgress(progress);
        this._hud.SetSettingsCaptions(this.SettingsCaptions());
        this.Haptic("medium");
    }

    // ---------------------------------------------------------------------------------------------------------------
    // Languages

    // A text of the game in the language chosen: the Russian one is the key of the table (Config/Localization.json),
    // {0}, {1} take the arguments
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

    LoadLanguages()
    {
        this._languages = ["ru"];
        this._languageNames = { ru: "Русский" };
        try
        {
            const asset = new o2.AssetRefDataAsset("Config/Localization.json").Get();
            const data = asset ? JSON.parse(asset.GetJson()) : null;
            if (data)
            {
                GameFlow._strings = data.strings || {};
                this._languages = data.languages || this._languages;
                this._languageNames = data.names || this._languageNames;
            }
        }
        catch (error)
        {
            print("GameFlow: the localization is broken: " + error);
        }
    }

    // The language the player chose, else the device's when the game has it, else English
    PickLanguage()
    {
        const saved = this.LoadProgress().language;
        if (saved && this._languages.indexOf(saved) >= 0)
            return saved;

        const device = this._look ? String(this._look.GetSystemLanguage()) : "en";
        if (this._languages.indexOf(device) >= 0)
            return device;

        return this._languages.indexOf("en") >= 0 ? "en" : this._languages[0];
    }

    ShowLevelTitle()
    {
        const name = this._levelName ? " · " + GameFlow.T(this._levelName) : "";
        this._hud.SetLevel(this._mode == "test" ? GameFlow.T("Полигон") + name : GameFlow.T("Уровень {0}", this._level) + name);
    }

    ApplyLanguage(language)
    {
        GameFlow._language = language;
        this._hud.Translate();
        this._hud.SetWeaponNames(this._titles.map((title) => GameFlow.T(this.names[title] || title)));
        if (this._level)
        {
            this.ShowLevelTitle();
            this.ShowStages();
        }
        this.BuildMenu();
        if (this._hud.IsMenuShown())
            this.RefreshMenu();

        this._hud.SetSettingsCaptions(this.SettingsCaptions());
    }

    CycleLanguage()
    {
        const at = this._languages.indexOf(GameFlow._language);
        const next = this._languages[(at + 1) % this._languages.length];
        const progress = this.LoadProgress();
        progress.language = next;
        this.WriteProgress(progress);
        this.ApplyLanguage(next);
    }

    CycleQuality()
    {
        // auto, then high, medium, low, and auto again
        if (this._qualityMode == "auto")
        {
            this._qualityMode = "fixed";
            this.ApplyQuality(2);
        }
        else if (this._quality > 0)
            this.ApplyQuality(this._quality - 1);
        else
        {
            this._qualityMode = "auto";
            this.ApplyQuality(2);
        }

        this.SaveQuality();
        this._hud.SetSettingsCaptions(this.SettingsCaptions());
    }

    // ---------------------------------------------------------------------------------------------------------------
    // Tutorials: each shown once, kept in the progress; one at a time, the next waits in the queue

    TutorialDone(name)
    {
        return !!(this.LoadProgress().tutorials || {})[name];
    }

    MarkTutorial(name)
    {
        const progress = this.LoadProgress();
        progress.tutorials = progress.tutorials || {};
        progress.tutorials[name] = true;
        this.WriteProgress(progress);
    }

    // step: { name, title, text, icon, target (a widget, widgets or a function giving them) or area ("field"), wait (a
    // tap anywhere goes on; without it the player uses what is in the hole and EndCoach ends it), free (the game keeps
    // its input), then (after it), again (shown every time: not kept in the progress), aim (the box of the target on
    // the screen for the field), side ("below" - the bubble under the hole) }
    Coach(step)
    {
        if ((!step.again && this.TutorialDone(step.name)) || (this._coaching && this._coaching.name == step.name) ||
            this._coachQueue.some((s) => s.name == step.name))
            return;

        this._coachQueue.push(step);
        this.NextCoach();
    }

    NextCoach()
    {
        if (this._coaching || this._coachQueue.length == 0)
            return;

        const step = this._coachQueue.shift();
        this._coaching = step;
        if (step.show)
            step.show();

        this._hud.ShowCoach(step, () =>
        {
            this._coaching = null;
            if (!step.again)
                this.MarkTutorial(step.name);
            if (step.then)
                step.then();

            this.UpdateInput();
            this.NextCoach();
        });
        this.UpdateInput();
    }

    // Ends the step shown now if it is this one: the player did what it asked
    EndCoach(name)
    {
        if (!this._coaching || this._coaching.name != name)
            return;

        const step = this._coaching;
        this._hud.HideCoach();
        this._coaching = null;
        if (!step.again)
            this.MarkTutorial(name);

        this.UpdateInput();
        this.NextCoach();
    }

    // Drops the steps waiting and the one shown: a new screen, a new battle
    ClearCoach()
    {
        this._coachQueue = [];
        this._delayedCoach = null;
        if (this._coaching)
            this._hud.HideCoach();

        this._coaching = null;
    }

    // The coach takes the input of the game: all its steps but the free ones
    IsCoachWaiting()
    {
        return !!(this._coaching && !this._coaching.free);
    }

    // The battle teaches what it shows first: the aim on the first castle, the stages, the choice of the weapons and
    // every weapon new to the player the first time it is in the battle
    BattleTutorials()
    {
        if (this._mode != "campaign")
            return;

        const T = GameFlow.T;
        const w = this._hud._w;
        if (this._level == 1)
            this.Coach({ name: "aim", text: T("Потяни назад, прицелься и отпусти — ядро полетит в замок"), area: "field",
                         free: true, wait: false });

        if (this._stages.length >= 2)
            this.Coach({ name: "stages", title: T("Этапы"), target: () => this._hud.StageMarks(), wait: true,
                         text: T("Замок берут по этапам. Разрушь подсвеченные строения — и орудие двинется к следующим") });

        const available = [];
        for (let i = 0; i < this._titles.length; i++)
        {
            if (this._weapons.IsWeaponAvailable(i) && this._weapons.GetAmmo(i) > 0)
                available.push(i);
        }

        // A new weapon teaches the choice itself
        if (available.length >= 2 && this.NewWeapon() < 0)
            this.Coach({ name: "select", title: T("Орудия"), target: () => this._hud.WeaponButtons(), wait: false,
                         text: T("Здесь все твои орудия. Нажми на любое, чтобы выстрелить им") });

        // A new bonus waits for a calm moment of the battle: see UpdateBonusCoach
        this._coachCalm = 0;
        this._weaponTaught = false;
        this.WeaponTutorials();
    }

    // Every bonus open and not announced yet: its button in the column is lit with what it does; without charges it gets
    // the gift of the config, and the tap uses it
    BonusTutorials()
    {
        if (this._mode != "campaign")
            return;

        const T = GameFlow.T;
        const config = this.BonusConfig();
        const kinds = this.bonusKinds.filter((kind) => this.BonusOpen(kind) && !this.TutorialDone("bonus_new_" + kind))
            .sort((a, b) => config.from[a] - config.from[b]);
        for (const kind of kinds)
        {
            const gift = this.BonusCharges(kind) <= 0 ? config.gift : 0;
            this.Coach({ name: "bonus_new_" + kind, title: T("Новый бонус: {0}!", T(this.bonusNames[kind])), icon: this.bonusArt[kind],
                         wait: false, target: () => this._hud.BonusButton(kind),
                         show: () =>
                         {
                             if (gift > 0 && this.BonusCharges(kind) <= 0)
                                 this.AddBonus(kind, gift);

                             this.ShowBonuses();
                         },
                         text: T(this.bonusDescriptions[kind]) + ". " + T(gift > 0 ? "Держи в подарок — нажми, чтобы применить" : "Нажми, чтобы применить") });
        }
    }

    // The first weapon of the battery with shots the player has not learned yet, -1 when there is none. The bonus's
    // nuke is not one: it is taught by its button
    NewWeapon()
    {
        if (this._mode != "campaign" || this._allWeapons)
            return -1;

        // Asked every frame: the weapons known to be learned skip the saves
        this._learned = this._learned || {};
        let tutorials = null;
        for (let i = 0; i < this._titles.length; i++)
        {
            const title = this._titles[i];
            if (title == "cannon" || this._learned[title] || (this._bonusNuke && this._bonusNuke.index == i) ||
                !this._weapons.IsWeaponAvailable(i) || this._weapons.GetAmmo(i) <= 0)
                continue;

            tutorials = tutorials || this.LoadProgress().tutorials || {};
            if (tutorials["fire_" + title] || tutorials["weapon_" + title])
            {
                this._learned[title] = true;
                continue;
            }

            return i;
        }

        return -1;
    }

    // A weapon new to the player is taught in the battle it first comes to, at once: its button in the dock is lit for
    // a press, then the field for a shot of it; each step ends when the player has done it
    WeaponTutorials()
    {
        const index = this.NewWeapon();
        if (index < 0 || this._state != "play")
            return;

        const T = GameFlow.T;
        const title = this._titles[index];
        const name = T(this.names[title] || title);
        const how = { harpoon: "Держи палец — лебёдка тянет, тап по орудию отпускает", cluster: "Тапни в полёте — снаряд разлетится",
                      mine: "Мины липнут к стенам: жми «Взорвать»", gatling: "Держи палец — орудие бьёт очередью",
                      flamethrower: "Держи палец — струя огня" };
        this._weaponTaught = true;
        this.Coach({ name: "pick_" + title, title: T("Новое орудие: {0}!", name), icon: "UI/icon_" + title + ".png", wait: false,
                     hideBonuses: true,
                     target: () => this._hud.WeaponButton(index), show: () => this._hud.RevealSlot(index),
                     text: T(this.descriptions[title] || "") + ". " + T("Нажми на него, чтобы взять в руки") });

        const fire = { name: "fire_" + title, area: "field", free: true, wait: false, index: index, side: "below", hideBonuses: true,
                       aim: () => this.AimBox(),
                       text: T("Теперь выстрели: потяни, прицелься и отпусти") + (how[title] ? ". " + T(how[title]) : "") };
        fire.show = () =>
        {
            // Picked before, in a battle left halfway: it is in the hands again
            if (this._weapons.GetSelectedWeapon() != index)
                this._weapons.SelectWeapon(index);

            this.MarkTutorial("select");

            fire.ammo = this._weapons.GetAmmo(index);
        };
        this.Coach(fire);
    }

    // The box of the stage in play on the screen, -1..1 from the middle: the camera of a lobbing weapon looks down from
    // high above and puts the stage in another part of the screen than the low one
    AimBox()
    {
        if (!this._director || !this._castle || this._stage === undefined || this._stage < 0)
            return null;

        const b = this.TargetBox(this._stage);
        const aspect = this._hud.GetAspect();
        const box = { left: 1e9, bottom: 1e9, right: -1e9, top: -1e9 };
        for (const x of [b.x - b.width*0.5, b.x + b.width*0.5])
            for (const y of [b.front, b.back])
                for (const z of [b.base, b.base + b.height])
                {
                    const px = this._director.ProjectX(x, y, z, aspect), py = this._director.ProjectY(x, y, z, aspect);
                    box.left = Math.min(box.left, px);
                    box.right = Math.max(box.right, px);
                    box.bottom = Math.min(box.bottom, py);
                    box.top = Math.max(box.top, py);
                }

        return box;
    }

    // The steps of a new weapon end by the player's own doing: it is in the hands, then its shot has gone
    UpdateLearning(realDt)
    {
        const step = this._coaching;
        if (!step)
        {
            if (this._state == "play" && this._coachQueue.length == 0 && this.NewWeapon() >= 0)
                this.WeaponTutorials();
            else
                this.UpdateBonusCoach(realDt);

            return;
        }

        this._coachCalm = 0;

        if (step.name.indexOf("pick_") == 0)
        {
            const index = this._titles.indexOf(step.name.substr(5));
            if (index >= 0 && this._weapons.GetSelectedWeapon() == index && this._state == "play")
                this.EndCoach(step.name);
        }
        else if (step.name.indexOf("fire_") == 0 && step.ammo !== undefined && this._weapons.GetAmmo(step.index) < step.ammo)
            this.EndCoach(step.name);
    }

    // A bonus opened and not taught yet comes after the player has shot in the battle and it has gone calm for a while:
    // no shot in the air, no move, no show - longer after the tutorial of a new weapon, so the two never run together
    UpdateBonusCoach(realDt)
    {
        if (this._mode != "campaign" || this._state != "play" || this._coachQueue.length > 0)
            return;

        const w = this._weapons;
        const busy = this._paused || this._move || w.GetShotsFired() == 0 || w.IsFollowingShot() || w.IsBursting() ||
            w.GetFlyingProjectiles() - w.GetArmedCharges() > 0 || (this._director && this._director.IsShowPlaying());
        if (busy)
        {
            this._coachCalm = 0;
            return;
        }

        this._coachCalm = (this._coachCalm || 0) + realDt;
        if (this._coachCalm < (this._weaponTaught ? this.bonusCoachAfterWeapon : this.bonusCoachDelay))
            return;

        if (this.bonusKinds.some((kind) => this.BonusOpen(kind) && !this.TutorialDone("bonus_new_" + kind)))
            this.BonusTutorials();
    }

    // The victory window of an early level teaches the upgrade of its offer, once the window has come in: the hole over
    // the offer's button waits for the purchase
    OfferTutorial(win)
    {
        if (!win || this._mode != "campaign" || this._level < 2 || this.TutorialDone("upgrade_offer") || this.TutorialDone("upgrade"))
            return;

        const row = this._offerRows.findIndex((o) => o.owned && o.affordable && o.level < o.maxLevel);
        if (row < 0)
            return;

        const T = GameFlow.T;
        this._delayedCoach = { left: this.offerCoachDelay, step: { name: "upgrade_offer", title: T("Улучшение"), wait: false,
            icon: this._offerRows[row].icon, target: () => this._hud.OfferButton(row),
            text: T("Монет хватает на улучшение. Нажми: сильнее удар, точнее и больше выстрелов") } };
    }

    UpdateDelayedCoach(realDt)
    {
        const delayed = this._delayedCoach;
        if (!delayed)
            return;

        delayed.left -= realDt;
        if (delayed.left > 0)
            return;

        this._delayedCoach = null;
        if (this._state == "won" && this._hud.IsResultShown())
            this.Coach(delayed.step);
    }

    // The menu teaches the upgrades once there are coins for one: the tab of the arsenal, then the button
    MenuTutorials()
    {
        const progress = this.LoadProgress();
        if (this.TutorialDone("upgrade") || (progress.level || 1) < 2)
            return;

        let row = -1;
        for (let i = 0; i < this._titles.length && row < 0; i++)
        {
            const shop = this.ShopRow(i, progress);
            if (shop.owned && shop.level < shop.maxLevel && shop.affordable)
                row = i;
        }

        if (row < 0)
            return;

        const T = GameFlow.T;
        if (this._tab != "arsenal")
        {
            this.Coach({ name: "upgrade_tab", target: this._hud._w.tabArsenal, wait: false,
                         text: T("Монет хватает на улучшение. Открой Арсенал") });
            return;
        }

        this.EndCoach("upgrade_tab");
        this.MarkTutorial("upgrade_tab");
        this.Coach({ name: "upgrade", target: () => this._hud.ShopButton(row), wait: false,
                     text: T("Нажми, чтобы улучшить: сильнее удар и больше выстрелов") });
    }

    // ---------------------------------------------------------------------------------------------------------------
    // The bank: its offers come from the remote config "bank" (the live-ops service), Config/Bank.json when there is
    // none. The purchases are test ones: the offer is given at once, nothing is paid

    BankConfig()
    {
        if (typeof o2libs !== "undefined" && o2libs.RemoteConfig)
        {
            try
            {
                const remote = o2libs.RemoteConfig.Get("bank");
                if (remote && Array.isArray(remote.packs))
                    return remote;
            }
            catch (error)
            {
                print("GameFlow: remote bank config is broken: " + error);
            }
        }

        try
        {
            const asset = new o2.AssetRefDataAsset("Config/Bank.json").Get();
            return asset ? JSON.parse(asset.GetJson()) : { packs: [] };
        }
        catch (error)
        {
            print("GameFlow: bank config is broken: " + error);
            return { packs: [] };
        }
    }

    // 12000 as the language writes it: 12,000 / 12 000 / 12.000
    FormatNumber(value)
    {
        const separator = { en: ",", ru: " ", fr: " " }[GameFlow._language] || ".";
        return String(Math.round(value)).replace(/\B(?=(\d{3})+(?!\d))/g, separator);
    }

    BankOffer(id)
    {
        const config = this.BankConfig();
        if (config.featured && config.featured.id == id)
            return config.featured;

        return (config.packs || []).find((pack) => pack.id == id) || null;
    }

    // The bank's list is rebuilt when its offers, their state or the language change
    ShowBank(progress)
    {
        const T = GameFlow.T;
        const config = this.BankConfig();
        const bought = progress.bank || {};
        let featured = config.featured && !(config.featured.once && bought[config.featured.id]) ? config.featured : null;
        const missing = this._bankOver ? this._bankOver.price - (progress.coins || 0) : 0;
        const sub = missing > 0 ? T("Не хватает монет: {0}", this.FormatNumber(missing)) : T("Тестовые покупки: без оплаты");
        const key = JSON.stringify(config) + "|" + (featured ? 1 : 0) + "|" + GameFlow._language + "|" + sub;
        if (key == this._bankKey)
            return;

        this._bankKey = key;
        const tags = { popular: "Популярное", best: "Выгоднее всего" };
        if (featured)
        {
            featured = { id: featured.id, title: T(featured.title || "Особое предложение"), image: featured.image || "UI/Bank/bank_offer.png",
                         coinsText: this.FormatNumber(featured.coins || 0), price: featured.price, oldPrice: featured.oldPrice,
                         tag: featured.tag ? T(tags[featured.tag] || featured.tag) : "",
                         items: (featured.weapons || []).filter((title) => this._shop[title]).map((title) => "UI/icon_" + title + ".png") };
        }

        const packs = (config.packs || []).map((pack) => ({
            id: pack.id, image: pack.image, coinsText: this.FormatNumber(pack.coins || 0), price: pack.price,
            bonus: pack.bonus ? T("+{0}% бонус", pack.bonus) : "", tag: pack.tag ? T(tags[pack.tag] || pack.tag) : "" }));
        this._hud.BuildBank(T("Банк"), sub, featured, packs);
    }

    // A test purchase: the coins and the weapons of the offer go to the player at once
    BuyBank(id)
    {
        const offer = this.BankOffer(id);
        if (!offer)
            return;

        const progress = this.LoadProgress();
        const before = progress.coins || 0;
        progress.coins = before + (offer.coins || 0);
        progress.owned = progress.owned || {};
        for (const title of offer.weapons || [])
        {
            if (this._shop[title])
                progress.owned[title] = true;
        }

        progress.bank = progress.bank || {};
        progress.bank[id] = true;
        this.WriteProgress(progress);
        print("GameFlow: test purchase " + id + ", +" + (offer.coins || 0) + " coins");
        this.Sound("coins", 0.8);
        this.Haptic("success");
        if (this._bankOver)
        {
            this.ShowBankOver();
            if (this._bankOver.price > 0 && progress.coins >= this._bankOver.price)
                this._bankOver.back = this.bankReturnDelay;
        }
        else
            this.RefreshMenu();

        this._hud.CreditCoins(before, progress.coins);
    }

    // The music of the screen: the menu's, the battle's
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

    // A sound of the game and a knock of the haptics by name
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

    // Every button of the interface clicks and ticks under the finger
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
            restart: () => { this.Pause(false); this.StartLevel(); },
            map: () => { this.Pause(false); this.OpenMenu("campaign"); },
            quality: () => this.CycleQuality(),
            settings: () => this.Pause(true),
            release: () => this._weapons.ReleaseHook(),
            detonate: () => this._weapons.DetonateCharges(),
            next: () => this.NextLevel(),
            retry: () => this.StartLevel(),
            toMenu: () => this.OpenMenu(this._mode == "test" ? "tests" : this._bonusList ? "bonus" : "campaign"),
            buy: () => this.BuyShots(),
            tab: (name) => { this._tab = name; this.RefreshMenu(); },
            bank: (id) => this.BuyBank(id),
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
                if (!this.Buy(index))
                    return;

                this.EndCoach("upgrade");
                this.RefreshMenu();
            },
            offer: (row) => this.TakeOffer(row)
        };
    }

    // ---------------------------------------------------------------------------------------------------------------
    // Camera

    // The box of the stage: its middle across, front, back, width, ground and height
    TargetBox(index)
    {
        const c = this._castle;
        return { x: c.GetStageCenterX(index), front: c.GetStageFront(index), back: c.GetStageBack(index),
                 width: c.GetStageWidth(index), base: c.GetStageBase(index), height: c.GetStageHeight(index) };
    }

    // The box the battery frames for the stage: the stage and the stages still standing on the same line with it, the
    // towers at the ends of a wall; its middle stays the stage's own
    FrameBox(index)
    {
        const c = this._castle;
        const box = this.TargetBox(index);
        let half = box.width*0.5;
        for (let k = index + 1; k < this._taken.length; k++)
        {
            if (this._taken[k] || Math.abs(c.GetStageFront(k) - box.front) > this.lineReach)
                continue;

            const reach = Math.max(Math.abs(c.GetStageCenterX(k) - c.GetStageWidth(k)*0.5 - box.x),
                                   Math.abs(c.GetStageCenterX(k) + c.GetStageWidth(k)*0.5 - box.x));
            half = Math.max(half, reach);
            box.height = Math.max(box.height, c.GetStageBase(k) + c.GetStageHeight(k) - box.base);
        }

        box.width = half*2;
        return box;
    }

    // Puts the battery at a firing distance before the stage: open ground between them, more for a wide stage, the
    // whole stage in the view by its width and by its height, and its middle in the reach of the lobbing weapons - less
    // of it uphill. It stands on dry ground that is not steep, from the foot of a hill when the weapons reach the stage
    // from there, higher up the slope otherwise. atOnce - placed now, otherwise only returned for the move
    FrameTarget(index, atOnce)
    {
        const c = this._castle;
        const box = this.FrameBox(index);
        const halfWidthTan = Math.tan(this.cameraFov*0.5*Math.PI/180)*this._hud.GetAspect();
        const x = box.x;
        const top = box.base + box.height;
        const half = (box.back - box.front)*0.5;

        // From the front of the stage: how far its middle stays in the reach from the ground at this height - the
        // structures at its sides a little farther, the aim at a third of its height higher up
        const reachFrom = (ground) =>
        {
            const up = Math.max(0, box.base + box.height*this.lobAim - ground - this.muzzleHeight);
            const range = this.lobRange*Math.sqrt(Math.max(0, 1 - 2*up/this.lobRange));
            const side = box.width*0.4;
            const middle = Math.min(this.fireReach, Math.sqrt(Math.max(0, range*range - side*side)));
            return Math.max(this.fireMin, middle - half);
        };

        // The ground under the battery changes the height to look up to and the reach: twice is enough to settle
        let ground = 0;
        let y = 0;
        const byWidth = box.width*0.5*this.viewMargin/halfWidthTan;
        for (let i = 0; i < 2; i++)
        {
            const byHeight = (top - ground - this.cameraHeight)/Math.tan(this.topViewAngle*Math.PI/180);
            const view = Math.max(byWidth, byHeight) - this.cameraBack;
            const open = this._near >= 0 ? this._near : this.fireNear + this.fireWidth*box.width;
            const distance = Math.min(reachFrom(ground), Math.max(this.fireMin, open, view));
            y = box.front - distance;
            ground = c.GetGroundHeight(x, y);
        }

        // The ground between keeps well out of the straight line from the muzzle to the foot of the stage: the edge of a
        // hill the stage stands on would take the flat shots
        const open = (py, g) =>
        {
            const z0 = g + this.muzzleHeight, z1 = box.base + box.height*0.25;
            for (let k = 1; k < 12; k++)
            {
                const t = k/12;
                if (c.GetGroundHeight(x, py + (box.front - py)*t) > z0 + (z1 - z0)*t - this.sightMargin)
                    return false;
            }

            return true;
        };

        // Off the water and the steep slopes, low enough under the stage for the weapons to reach it, in the open. Under
        // a stage standing higher it may come closer: up on the raised ground the foot of the stage is in sight
        const bad = (py, steep, sight, closer) =>
        {
            const g = c.GetGroundHeight(x, py);
            const closest = (box.base - g > 60 ? this.fireMin*0.7 : this.fireMin)*closer;
            if (box.front - py > reachFrom(g) + 1 || box.front - py < closest - 1 || (sight && !open(py, g)))
                return true;

            for (let k = -1; k <= 1; k++)
            {
                if (c.GetGroundHeight(x, py + k*150) < this.waterGround)
                    return true;
            }

            return Math.abs(c.GetGroundHeight(x, py + 150) - g) > steep || Math.abs(c.GetGroundHeight(x, py - 150) - g) > steep ||
                   Math.abs(c.GetGroundHeight(x + 150, py) - g) > steep || Math.abs(c.GetGroundHeight(x - 150, py) - g) > steep;
        };

        // Nearest good place, back or forward, within the firing distances; a little closer when the flat ground in
        // front of the stage is short (a stage behind another on one hill); on a slope steeper than wanted when there
        // is none, then with the foot of the stage out of sight, farther back as the last resort
        const near = (steep, sight, closer) =>
        {
            for (let i = 0; i < 40; i++)
            {
                const py = y + (i%2 == 1 ? -1 : 1)*Math.ceil(i/2)*100;
                if (!bad(py, steep, sight, closer))
                    return py;
            }

            return null;
        };

        let placed = null;
        for (const [steep, sight, closer] of [[1, true, 1], [1, true, 0.88], [2, true, 1], [1, false, 1], [2, false, 1]])
        {
            if (placed === null)
                placed = near(this.steepStand*steep, sight, closer);
        }

        if (placed === null)
        {
            placed = y;
            for (let i = 0; i < 30 && bad(placed, 1e9, false, 1); i++)
                placed -= 100;
        }

        y = placed;
        ground = c.GetGroundHeight(x, y);
        if (this._director)
            this._director.SetPivot(x, (box.front + box.back)*0.5, box.base + box.height*0.4);

        if (atOnce)
            this.PlacePlayer(x, y, ground);

        return { x: x, y: y, z: ground };
    }

    // The battery clears the rubble of the taken stages where it stands and where the camera behind it stands
    ClearStand(to)
    {
        if (typeof this._castle.ClearRubbleAround != "function")
            return;

        for (let k = 0; k <= 4; k++)
            this._castle.ClearRubbleAround(to.x, to.y - this.cameraBack*k/4, this.rubbleMargin + 60*k);
    }

    // The scripts read no 3D vectors back: the position of the player is kept here as well
    PlacePlayer(x, y, z)
    {
        const transform = this.player.Get().GetTransform();
        transform.SetPositionX(x);
        transform.SetPositionY(y);
        transform.SetPositionZ(z);
        this._playerPos = { x: x, y: y, z: z };
    }

    // Heavy pieces hitting the ground shake the camera
    UpdateRumble(dt)
    {
        const rumble = this._castle.TakeRumble();
        this._rumbleTimer = Math.max(0, this._rumbleTimer - dt);
        if (!this._rig || this._rumbleTimer > 0 || rumble < this.rumbleShake)
            return;

        this._rumbleTimer = this.rumbleCooldown;
        this._rig.RewindAndPlay(rumble >= this.bigRumbleShake ? "explosion" : "shot");
    }

    // ---------------------------------------------------------------------------------------------------------------
    // Quality, config, progress

    ApplyQuality(quality)
    {
        this._quality = Math.max(0, Math.min(2, quality));
        this._castle.SetQuality(this.DrawnQuality());
        this._frameSum = 0;
        this._frameCount = 0;
    }

    SaveQuality()
    {
        const progress = this.LoadProgress();
        progress.quality = this._quality;
        progress.qualityMode = this._qualityMode;
        this.WriteProgress(progress);
    }

    // The quality drawn now: the player's own choice as it is, the auto one under the cap of the heat; a critically hot
    // device draws the low one whatever was chosen
    DrawnQuality()
    {
        if (this._qualityMode == "auto")
            return Math.min(this._quality, this._heatCap);

        return this._heatCap == 0 ? 0 : this._quality;
    }

    // A hot device draws less until it cools down, keeping its 60 frames: the serious thermal state draws the 3D view
    // smaller with softer shadows (and caps the auto quality at the medium); only the critical one draws the low quality
    // at hotFrameRate. The fair state is how a phone runs a game: nothing changes
    UpdateHeat(realDt)
    {
        if (!this._look || !this._castle)
            return;

        this._heatTimer -= realDt;
        if (this._heatTimer > 0)
            return;

        this._heatTimer = this.heatCheck;
        const state = this._look.GetThermalState();
        const cap = state >= 3 ? 0 : state == 2 ? 1 : 2;
        if (cap == this._heatCap)
            return;

        this._heatCap = cap;
        this._castle.SetQuality(this.DrawnQuality());
        this._look.SetHeatRelief(state >= 2 ? 1 : 0);
        this._look.SetFrameRate(state >= 3 ? this.hotFrameRate : 60);
        this._frameSum = 0;
        this._frameCount = 0;
        print("GameFlow: thermal state " + state + ", the quality is capped at " + cap);
    }

    // In the auto mode slow frames of the battle step the quality down; it is kept for the next start
    UpdateQuality(realDt)
    {
        // A hot device draws less for a while: its slow frames say nothing of the quality to keep
        if (this._qualityMode != "auto" || this._quality <= 0 || this._state != "play" || this._heatCap < 2)
            return;

        this._frameSum += Math.min(realDt, 0.25);
        this._frameCount++;
        if (this._frameSum < this.autoWindow)
            return;

        const average = this._frameSum/this._frameCount;
        this._frameSum = 0;
        this._frameCount = 0;
        if (average > this.slowFrame)
        {
            this.ApplyQuality(this._quality - 1);
            this.SaveQuality();
            print("GameFlow: frames of " + Math.round(average*1000) + " ms, the quality goes down to " + this._quality);
        }
    }

    LoadConfig()
    {
        let asset = this.levels ? this.levels.Get() : null;
        if (!asset)
            asset = new o2.AssetRefDataAsset("Config/Levels.json").Get();

        try
        {
            return asset ? JSON.parse(asset.GetJson()) : { levels: [] };
        }
        catch (error)
        {
            print("GameFlow: levels config is broken: " + error);
            return { levels: [] };
        }
    }

    LoadProgress()
    {
        if (typeof o2libs === "undefined" || !o2libs.Saves || this._freshRun)
            return this._memory || (this._memory = {});

        return o2libs.Saves.Get("progress") || {};
    }

    WriteProgress(progress)
    {
        if (typeof o2libs === "undefined" || !o2libs.Saves || this._freshRun)
        {
            this._memory = progress;
            return;
        }

        o2libs.Saves.Set("progress", progress);
        o2libs.Saves.Save();
    }

    // Saves the won level and pays for it: the pay grows with the level, a win again pays a share of it; every new
    // star pays once. Returns the coins paid
    SaveProgress(stars)
    {
        const progress = this.LoadProgress();
        const coins = this._config.coins || {};
        const before = (progress.levelStars || [])[this._level] || 0;
        const first = (progress.level || 1) <= this._level;
        const pay = ((coins.perLevel || 15) + (coins.perLevelGrowth || 0)*this._level)*this.BonusPay();
        const paid = Math.floor(pay*(first ? 1 : (coins.replayShare || 0.5))) + (coins.perStar || 10)*Math.max(0, stars - before);

        if (!this._bonusList)
            progress.level = Math.max(progress.level || 1, this._level + 1);
        // An array: the saves drop objects with number keys
        const levelStars = progress.levelStars || [];
        while (levelStars.length <= this._level)
            levelStars.push(0);
        levelStars[this._level] = Math.max(before, stars);
        progress.levelStars = levelStars;
        progress.coins = (progress.coins || 0) + paid;
        this.WriteProgress(progress);
        return paid;
    }

    // A bonus level pays more
    BonusPay()
    {
        return this._bonusLevel && this._mode != "test" ? ((this._config.bonusLevels || {}).pay || 1) : 1;
    }

    // A lost try pays a little for the share of the level knocked down, so the shop stays in reach. Returns the coins
    PayLoss(share)
    {
        const progress = this.LoadProgress();
        const coins = this._config.coins || {};
        const first = (progress.level || 1) <= this._level;
        const pay = (coins.perLevel || 15) + (coins.perLevelGrowth || 0)*this._level;
        const paid = Math.floor(pay*(first ? 1 : (coins.replayShare || 0.5))*(coins.lossShare || 0)*share);
        if (paid <= 0)
            return 0;

        progress.coins = (progress.coins || 0) + paid;
        this.WriteProgress(progress);
        return paid;
    }

    UpgradeLevel(index)
    {
        const upgrades = this.LoadProgress().upgrades || {};
        return upgrades[this._titles[index]] || 0;
    }

    UpgradeConfig()
    {
        return this._config.upgrades || { maxLevel: 4, priceSteps: [1, 2.2, 4, 7], ammoPerLevel: 0.5 };
    }

    // The strongest weapon at hand with shots left: the dearest of the shop, the later one of two alike; -1 without any
    // The cheapest weapon of the shop with shots left: the one in hand by default
    WeakestWeapon()
    {
        let best = -1;
        let bestPrice = 1e12;
        for (let i = 0; i < this._titles.length; i++)
        {
            // The nuke of a bonus comes into the hands by its button only
            if (!this._weapons.IsWeaponAvailable(i) || (this._weapons.GetAmmo(i) <= 0 && !this._endless) ||
                (this._bonusNuke && this._bonusNuke.index == i))
                continue;

            const price = (this._shop[this._titles[i]] || {}).price || 0;
            if (price < bestPrice)
            {
                best = i;
                bestPrice = price;
            }
        }

        return best;
    }

    StrongestWeapon()
    {
        let best = -1;
        let bestPrice = -1;
        for (let i = 0; i < this._titles.length; i++)
        {
            if (!this._weapons.IsWeaponAvailable(i) || (this._weapons.GetAmmo(i) <= 0 && !this._endless))
                continue;

            const price = (this._shop[this._titles[i]] || {}).price || 0;
            if (price >= bestPrice)
            {
                best = i;
                bestPrice = price;
            }
        }

        return best;
    }

    // How far from the aimed point a shot of a weapon at the upgrade level lands, world units; a weapon of the shop may
    // have its own errors by the level (the cannon is accurate from the start, the lobbing ones never quite) and a scale
    AimError(level, title)
    {
        const item = title ? (this._shop[title] || {}) : {};
        const errors = item.aimError || this.UpgradeConfig().aimError || [];
        const scale = item.aim || 1;
        return errors.length ? errors[Math.min(Math.max(level, 0), errors.length - 1)]*scale : 0;
    }

    // Levels past the end of the config repeat its last ones wider, every round a bit harder
    // A bonus level takes its easy castle from "bonusCastles" in turn; the others go through "levels" by their own count
    LevelConfig(level)
    {
        const levels = this._config.levels || [];
        if (levels.length == 0)
            return null;

        const bonus = this.BonusIndex(level);
        if (bonus >= 0)
        {
            const list = this._config.bonusCastles;
            return { level: list[bonus%list.length], round: 0, bonus: true, preview: "bonus_" + Pad(bonus%list.length + 1) };
        }

        const regular = level - this.BonusCount(level);
        if (regular <= levels.length)
            return { level: levels[regular - 1], round: 0, preview: "level_" + Pad(regular) };

        const from = Math.min(Math.max(1, this._config.repeatFrom || 1), levels.length);
        const span = levels.length - from + 1;
        const past = regular - levels.length - 1;
        return { level: levels[from - 1 + past%span], round: 1 + Math.floor(past/span), preview: "level_" + Pad(from + past%span) };
    }

    // The place of a level among the bonus ones (the numbers of "bonusLevels.at", then every "every" after the last)
    // or -1
    BonusIndex(level)
    {
        const rule = this._config.bonusLevels;
        if (!rule || !(this._config.bonusCastles || []).length)
            return -1;

        const at = rule.at || [];
        const index = at.indexOf(level);
        if (index >= 0)
            return index;

        const last = at.length > 0 ? at[at.length - 1] : 0;
        return rule.every > 0 && level > last && (level - last)%rule.every == 0 ? at.length - 1 + (level - last)/rule.every : -1;
    }

    // The bonus levels up to this one, itself included
    BonusCount(level)
    {
        const rule = this._config.bonusLevels;
        if (!rule || !(this._config.bonusCastles || []).length)
            return 0;

        const at = rule.at || [];
        const last = at.length > 0 ? at[at.length - 1] : 0;
        return at.filter((n) => n <= level).length + (rule.every > 0 && level > last ? Math.floor((level - last)/rule.every) : 0);
    }

    // The first level of every bonus castle, in their order
    BonusLevels()
    {
        const count = (this._config.bonusCastles || []).length;
        const last = this.CampaignCount() + count*100;
        const out = [];
        for (let n = 1; out.length < count && n <= last; n++)
        {
            if (this.BonusIndex(n) == out.length)
                out.push(n);
        }

        return out;
    }

    // The levels of the campaign: those of the config with the bonus ones among them
    CampaignCount()
    {
        const count = (this._config.levels || []).length;
        let total = count;
        while (total - this.BonusCount(total) < count)
            total++;

        return total;
    }

    // The plan the castle is built by: structures by '|', their keys by ','; a stage of several structures gives each
    // its number; the ground of the level goes with the first
    PlanText(level, round)
    {
        const structures = [];
        level.stages.forEach((stage, index) =>
        {
            if (stage.parts)
                stage.parts.forEach((part) => structures.push(Object.assign({ stage: index }, part)));
            else
                structures.push(stage);
        });

        return structures.map((stage, index) => Object.keys(stage).map((key) =>
        {
            let value = stage[key];
            if (key == "width" && stage.role === undefined)
                value = Math.min(value + round*2, 22);
            else if (key == "iron")
                value = Math.min(value + round*0.15, 0.9);
            else if (key == "budget")
                value = Math.round(value*(1 + round*0.1));

            return key + "=" + value;
        }).concat(index == 0 ? this.LevelKeys(level) : []).join(",")).join("|");
    }

    // The keys of the whole level go with the first barrier: the ground, the water, the woods and the boulders
    LevelKeys(level)
    {
        const keys = [];
        ["terrain", "water", "trees", "rocks"].forEach((key) =>
        {
            if (level[key] !== undefined)
                keys.push(key + "=" + level[key]);
        });

        return keys;
    }

    // The level being played: of the campaign, or a castle of the test ground
    CurrentEntry()
    {
        if (this._mode == "test")
        {
            const tests = this._config.tests || [];
            return tests.length > 0 ? { level: tests[Math.min(this._test, tests.length - 1)], round: 0 } : null;
        }

        return this.LevelConfig(this._level);
    }

    // ---------------------------------------------------------------------------------------------------------------
    // Cheats

    // A long press on the top right corner opens the cheats
    UpdateCheatCorner(dt)
    {
        if (!this._corner)
            return;

        // The corner lies over the coins of the battle and takes their presses: a short one there is a tap on the coins
        const presses = this._corner.GetPressCount();
        const pressed = presses != this._cornerPresses;
        this._cornerPresses = presses;
        const released = this._corner.TakeRelease();
        if (this._cheats)
        {
            this._cornerTime = -1;
            return;
        }

        if (pressed)
            this._cornerTime = 0;

        if (this._corner.IsDown())
        {
            if (this._cornerTime >= 0)
                this._cornerTime += dt;

            if (this._cornerTime >= this.cheatHold)
            {
                this._cornerTime = -1;
                this.ShowCheats(true);
            }
        }
        else
        {
            if (released && this._cornerTime >= 0 && this._hud.TapCoins())
                this.OpenBank();

            this._cornerTime = -1;
        }
    }

    UpdateFps()
    {
        if (!this._fpsShown || !this._look)
            return;

        const fps = Math.round(this._look.GetFps());
        if (fps == this._fpsValue)
            return;

        this._fpsValue = fps;
        this._hud.SetFps("FPS " + fps);
    }

    ShowCheats(visible)
    {
        this._cheats = visible;
        this._hud.ShowCheats(visible);
        this.UpdateInput();

        if (visible)
        {
            const stages = this._castle.GetStagesCount();
            const entry = this.CurrentEntry();
            this._hud.SetCheatInfo((this._mode == "test" ? "Полигон" : "Уровень " + this._level) +
                                   (entry ? " «" + entry.level.name + "»" : "") + ", этапов взято " +
                                   (stages - this.LeftCount()) + " из " + stages + ", сид " + (this._level*this.seedStep + this._seedShift) +
                                   "\nразрушено " + Math.floor(this._castle.GetDestruction()*100) + "%, кусков " +
                                   this._castle.GetPiecesCount() + ", монет " + (this.LoadProgress().coins || 0));
            this._hud.SetCheatCaption("endless", "Бесконечно: " + (this._endless ? "вкл" : "выкл"));
            this._hud.SetCheatCaption("all_weapons", "Все орудия: " + (this._allWeapons ? "вкл" : "выкл"));
            this._hud.SetCheatCaption("quality", this.QualityCaption());
            this._hud.SetCheatCaption("stats", "Статистика: " + this.LoadPlays().records.length);
            this._hud.SetCheatCaption("profiler", "Профайлер: " + (this._look && this._look.IsProfilerShown() ? "вкл" : "выкл"));
            this._hud.SetCheatCaption("fps", "FPS: " + (this._fpsShown ? "вкл" : "выкл"));
        }
    }

    GoToLevel(level)
    {
        this._level = Math.max(1, level);
        this._mode = "campaign";
        this._bonusList = false;
        this._seedShift = 0;
        this.ShowCheats(false);
        this._hud.ShowMenu(false);
        this._hud.ShowBattle(true);
        this.SetWorldDrawn(true);
        this.StartLevel();
    }

    SetAllUpgrades(level)
    {
        const progress = this.LoadProgress();
        progress.upgrades = {};
        progress.owned = {};
        for (let i = 0; i < this._titles.length; i++)
        {
            progress.upgrades[this._titles[i]] = level;
            progress.owned[this._titles[i]] = level > 0;
        }

        this.WriteProgress(progress);
        this.ArmBattery();
        this.ShowCheats(true);
    }

    CheatHandlers()
    {
        return {
            win_stage: () =>
            {
                this.ShowCheats(false);
                if (this._state == "play" && !this._taken[this._stage] && !this.IsFalling(this._stage))
                    this.StartFall(this._stage);
            },
            win_level: () => { this.ShowCheats(false); this._state = "play"; this.Finish(true); },
            lose_level: () => { this.ShowCheats(false); this._state = "play"; this.Finish(false); },
            refill: () => { this.ArmBattery(); this.ShowCheats(true); },
            prev_level: () => this.GoToLevel(this._level - 1),
            next_level: () => this.GoToLevel(this._level + 1),
            skip5: () => this.GoToLevel(this._level + 5),
            first_level: () => this.GoToLevel(1),
            endless: () =>
            {
                this._endless = !this._endless;
                this._weapons.SetEndlessAmmo(this._endless);
                this.ShowCheats(true);
            },
            all_weapons: () =>
            {
                this._allWeapons = !this._allWeapons;
                this.ArmBattery();
                this.ShowCheats(true);
            },
            explode: () => { this.ShowCheats(false); this._castle.DetonateExplosives(); },
            stats: () => this.ExportPlays(),
            open_all: () =>
            {
                const progress = this.LoadProgress();
                progress.level = Math.max(progress.level || 1, this.CampaignCount());
                this.WriteProgress(progress);
                this.RefreshMenu();
                this.ShowCheats(true);
            },
            coins: () =>
            {
                const progress = this.LoadProgress();
                progress.coins = (progress.coins || 0) + 1000;
                this.WriteProgress(progress);
                this._hud.SetCoins(progress.coins, true);
                this.ShowCheats(true);
            },
            max_upgrades: () => this.SetAllUpgrades(this.UpgradeConfig().maxLevel || 4),
            reset_upgrades: () => this.SetAllUpgrades(0),
            quality: () => { this.CycleQuality(); this.ShowCheats(true); },
            reroll: () => { this._seedShift++; this.ShowCheats(false); this.StartLevel(); },
            reset: () =>
            {
                if (typeof o2libs !== "undefined" && o2libs.Saves)
                {
                    o2libs.Saves.Set("progress", {});
                    o2libs.Saves.Save();
                }

                this.GoToLevel(1);
            },
            profiler: () =>
            {
                const shown = this._look && this._look.IsProfilerShown();
                if (this._look)
                    this._look.SetProfilerShown(!shown);

                this.ShowCheats(shown);
            },
            fps: () =>
            {
                this._fpsShown = !this._fpsShown;
                this._fpsValue = -1;
                this._hud.ShowFps(this._fpsShown);
                this.ShowCheats(true);
            },
            close: () => this.ShowCheats(false)
        };
    }
}

// Two digits of a level number in the names of the previews
Pad = function(n)
{
    return n < 10 ? "0" + n : String(n);
};

// Takes every slow motion back: a new level or the menu starts at the normal speed
SlowReset = function(director)
{
    if (!director)
        return;

    director.StopShow();
    director.SetSlowMotion("pause", 1);
};
