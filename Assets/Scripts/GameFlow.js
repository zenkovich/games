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
        this.stageGoal = 0.75;       // Share of every structure of a stage knocked out of its place that takes it, when the config has none
        this.settleDelay = 3.0;      // Seconds after the last shot has landed before the level is judged
        this.winDelay = 1.2;         // Seconds the fall of the last stage is shown before the result window
        this.settleTime = 1.6;       // Real seconds the decisive hit plays out before the stage is finished off
        this.burstDelay = 0.45;      // Real seconds between the charges at its foot going off and its fall
        this.holdTime = 3.0;         // Real seconds the camera holds still on a fallen stage once its dust has settled
        this.holdSkip = 0.8;         // A tap on the field ends the hold after this many seconds of it
        this.moveTime = 1.8;         // Seconds the battery travels to the next stage at least ...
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
        this.showSwing = 70;         // Degrees the camera swings around the barrier
        this.showGap = 7;            // Seconds of the battle between two shows at least
        this.introSeconds = 3.4;     // Real seconds the camera flies in over the site at the start of a level
        this.introBack = 1.1;        // It starts this many sizes of the site away ...
        this.introRise = 17;         // ... this many degrees over it ...
        this.introRiseHigh = 34;     // ... over a pass, a mountain or a crag ...
        this.introSwing = 115;       // ... and turned around it by these degrees, to either side in turn

        // Shots sold after a defeat
        this.offerShots = 3;
        this.offerPrice = 60;        // Coins of the first offer of a level; every next one costs half as much again
        this.offerTimes = 2;         // Offers of one level at most

        // Quality: 0 low, 1 medium, 2 high. In the auto mode it starts high and steps down while the frames are slow
        this.autoWindow = 3.0;       // Seconds of the battle the frame time is averaged over
        this.slowFrame = 1/42;       // Average frame time that steps the quality down
        this.qualityNames = ["низкое", "среднее", "высокое"];

        this.rumbleShake = 60;       // Weight by speed of the falling pieces that shakes the camera
        this.bigRumbleShake = 260;   // ... and shakes it hard
        this.rumbleCooldown = 0.6;   // Seconds between the shakes

        this.hints = {
            start: "Потяни, прицелься и отпусти",
            pull: "Держи палец — лебёдка тянет. Тап по орудию отпускает",
            split: "Тапни — снаряд разлетится",
            charges: "Заряды прилипли — жми «Взорвать»",
            orbit: "Два пальца — осмотреть замок"
        };

        // Russian names of the layouts, for the levels that give no names to their stages
        this.layoutNames = { Palisade: "Частокол", Wall: "Стена", Fort: "Форт", House: "Дом", Tower: "Башня",
                             Fortress: "Замок", Citadel: "Цитадель", Spires: "Замок", Row: "Замок", Ziggurat: "Замок",
                             Office: "Офис", Skyscraper: "Небоскрёб", Factory: "Завод", WaterTower: "Водокачка",
                             Hangar: "Ангар", Bridge: "Мост" };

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

        this._config = null;
        this._level = 1;
        this._seedShift = 0;
        this._stage = 0;             // Stage in play
        this._target = 0;            // The same, for the camera: the stage the battery frames
        this._stages = [];           // Names, kinds and the words of the fall of the stages: { name, kind, fall }
        this._taken = [];
        this._share = 0;             // Progress of the stage in play to its goal
        this._falls = [];            // Stages knocked down to their goal and being finished off: { stage, phase, left }
        this._holdTimer = 0;         // Real seconds left to look at a fallen stage before the battery moves on
        this._holdTime = 0;
        this._field = null;          // The aim area of the field: a tap there ends the hold
        this._ammoTotal = 0;         // Shots of the level, the ones bought after a defeat too
        this._stars = [0, 0.15, 0.35];
        this._goal = 0.4;
        this._state = "menu";
        this._timer = 0;
        this._chargesTimer = 0;
        this._castle = null;
        this._weapons = null;
        this._hud = null;
        this._director = null;
        this._look = null;
        this._effects = null;
        this._corner = null;
        this._cornerTime = 0;
        this._cheats = false;
        this._endless = false;
        this._allWeapons = false;
        this._titles = [];
        this._mode = "campaign";
        this._test = 0;
        this._tab = "campaign";
        this._viewName = "";
        this._viewAnimation = null;
        this._lastSelected = -1;
        this._qualityMode = "auto";
        this._quality = 2;
        this._frameSum = 0;
        this._frameCount = 0;
        this._rig = null;
        this._rumbleTimer = 0;
        this._cannonShots = 5;
        this._hardLevel = false;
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

        const effects = this.effects.Get();
        this._effects = effects ? effects.GetComponent("EffectPool") : null;

        const strip = this.strip.Get();
        const list = this.list.Get();
        this._hud.BindAreas(strip, strip ? strip.GetComponent("AimArea") : null, list, list ? list.GetComponent("AimArea") : null);

        this._config = this.LoadConfig();
        this._stars = this._config.stars || this.starShares;
        this._goal = this._config.stageGoal || this.stageGoal;
        this._shop = this._config.shop || {};

        const names = [];
        const icons = [];
        for (let i = 0; i < this._weapons.GetWeaponsCount(); i++)
        {
            const title = String(this._weapons.GetWeaponTitle(i)).toLowerCase();
            this._titles.push(title);
            names.push(this.names[title] || title);
            icons.push("UI/icon_" + title + ".png");
        }

        this._hud.MakeWeapons(names, icons);
        this._hud.Bind(this.Handlers());
        this._hud.BindCheats(this.CheatHandlers());
        this.BuildMenu();

        const progress = this.LoadProgress();
        this._level = Math.max(this.startLevel, Math.min(progress.level || 1, (this._config.levels || []).length || 1));
        this._qualityMode = progress.qualityMode !== undefined ? progress.qualityMode : "auto";
        this.ApplyQuality(progress.quality !== undefined ? progress.quality : 2);
        this._hud.SetCoins(progress.coins || 0, true);
        this.StartLevel();
        this.OpenMenu("campaign");
    }

    // ---------------------------------------------------------------------------------------------------------------
    // Frame

    Update(dt)
    {
        const realDt = this._director ? this._director.GetRealDelta() : dt;
        this._hud.Tick(realDt);
        this.UpdateCheatCorner(realDt);

        if (this._cheats || this._paused || this._hud.IsMenuShown())
            return;

        this.UpdateView();
        this.UpdateQuality(realDt);
        this.UpdateRumble(dt);
        this.UpdateLoot();
        this.UpdateHud();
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
            this.UpdateHold(realDt);
            return;
        }

        if (this._state == "falling")
            return;

        if (this._state != "play")
            return;

        this._showTimer += dt;
        this.PlayRules(dt);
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
            for (let i = 0; i < count; i++)
            {
                if (this._weapons.GetAmmo(i) > 0 && this._weapons.IsWeaponAvailable(i))
                {
                    this._weapons.SelectWeapon(i);
                    break;
                }
            }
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
                this.PlayShow("Полный разгром", () => this.Finish(true));
            }
        }
        else if (empty && armed == 0 && (landed || this._emptyTimer >= this.lostShotWait))
        {
            this._timer += dt;
            if (this._timer >= this.settleDelay)
                this.Finish(false);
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

            const progress = this._castle.GetStageProgress(k, this._goal);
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
        if (this._field)
            this._field.TakePress();

        this.UpdateInput();
    }

    UpdateHold(realDt)
    {
        this._holdTimer -= realDt;
        this._holdTime += realDt;
        const tapped = this._field && this._field.TakePress() && this._holdTime >= this.holdSkip;
        if (this._holdTimer > 0 && !tapped)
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
        const caption = info.fall || ((info.name || "Этап") + " — взято!");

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

        const playing = this._state == "play";
        const armed = this._weapons.GetArmedCharges();
        const control = String(this._weapons.GetControlHint());
        this._hud.SetAction("detonate", armed > 0 && playing);
        this._hud.SetAction("release", this._weapons.IsHookActive() && playing);
        this.UpdateHint(armed, control);
        this.UpdateInput();
    }

    // The track of the stages: their names and kinds, which are taken, the one in play and its way to the goal
    ShowStages()
    {
        if (!this._hud.SetStages)
            return;

        const stages = this._stages.map((info, i) => ({ name: info.name, kind: info.kind, taken: !!this._taken[i] }));
        const share = this._taken[this._stage] ? 1 : this._share;
        this._hud.SetStages(stages, Math.min(this._stage, Math.max(0, stages.length - 1)), share);
    }

    UpdateHint(armed, control)
    {
        let hint = "";
        if (control == "pull")
            hint = this.hints.pull;
        else if (control == "split")
            hint = this.hints.split;
        else if (armed > 0)
            hint = this.hints.charges;
        else if (this._state == "play" && this._weapons.GetShotsFired() == 0 && this._mode == "campaign")
            hint = this._level == 1 ? this.hints.start : (this._level == 2 ? this.hints.orbit : "");

        if (hint != this._hud.GetHint())
            this._hud.SetHint(hint);
    }

    // Aiming works in the battle only: not under a window, a show, a move or the fingers looking around
    UpdateInput()
    {
        const orbiting = this._director && this._director.IsOrbiting();
        const showing = this._director && this._director.IsShowPlaying() && this._state != "intro";
        const free = (this._state == "play" || this._state == "intro") && !this._cheats && !this._paused &&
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

        const view = this.weaponViews[this._titles[selected]] || this.defaultView;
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
        }

        this.WriteProgress(progress);
    }

    // ---------------------------------------------------------------------------------------------------------------
    // Level

    StartLevel()
    {
        const entry = this.CurrentEntry();
        const seed = (this._mode == "test" ? 100 + this._test : this._level)*this.seedStep + this._seedShift;

        SlowReset(this._director);
        if (entry)
            this._castle.BuildLevel(seed, this.PlanText(entry.level, entry.round));
        else
            this._castle.Generate(seed, this._level);

        this._cannonShots = entry && entry.level.cannon !== undefined ? entry.level.cannon : 5;
        this._stars = (entry && entry.level.stars) || this._config.stars || this.starShares;
        this._goal = (entry && entry.level.goal) || this._config.stageGoal || this.stageGoal;
        this._hardLevel = !!(entry && entry.level.wall);
        this.ArmBattery();

        this._weapons.ClearProjectiles();
        const count = this._castle.GetStagesCount();
        this._stages = this.StageInfos(entry, count);
        this._taken = [];
        for (let i = 0; i < count; i++)
            this._taken.push(false);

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
        const name = entry && entry.level.name ? " · " + entry.level.name : "";
        this._hud.SetLevel(this._mode == "test" ? "Полигон" + name : "Уровень " + this._level + name);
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
        this.PlayIntro();
    }

    Play()
    {
        this._state = "play";
        this._timer = 0;
        const count = this._stages.length;
        const title = this._mode == "test" ? "Полигон" : (this._hardLevel ? "Крепкий орешек!" : "Уровень " + this._level);
        this._hud.ShowBanner(count > 1 ? title + " · этапов: " + count : title);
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
                infos.push({ name: stage.name || "Этап " + (i + 1), kind: stage.kind || "buildings", fall: stage.fall || "" });
                continue;
            }

            const layout = String(this._castle.GetStageName(i)).split("+")[0];
            const name = this.layoutNames[layout] || "Постройка";
            infos.push({ name: name, kind: i == count - 1 ? "keep" : "buildings", fall: name + " — взято!" });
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
        for (let i = 0; i < this._titles.length; i++)
        {
            const level = this.UpgradeLevel(i);
            const has = this._allWeapons || test || this.IsOwned(this._titles[i], progress);

            this._weapons.SetWeaponUpgrade(i, level);
            this._weapons.SetWeaponAvailable(i, has);
            this._weapons.SetWeaponAmmo(i, has ? this.WeaponShots(i) : 0);
            available.push(has);
            levels.push(level);

            if (has && first < 0)
                first = i;
        }

        this._weapons.SelectWeapon(Math.max(first, 0));
        this._ammoTotal = this._weapons.GetTotalAmmo();
        this._hud.LayoutWeapons(available);
        this._hud.SetWeaponUpgrades(levels);
        this._lastSelected = -1;
    }

    // Shots of the weapon in a level: the cannon's are the level's, a weapon bought brings its own; upgrades add more
    WeaponShots(index)
    {
        const title = this._titles[index];
        const base = title == "cannon" ? this._cannonShots : ((this._shop[title] || {}).shots || 2);
        return base + Math.floor(this.UpgradeLevel(index)*(this.UpgradeConfig().ammoPerLevel || 0));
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

        move.time += realDt;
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
        if (!this._director || this._hud.IsMenuShown())
            return;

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
        this._director.PlayShow(this.showSeconds, this.showSwing*(Math.random() < 0.5 ? -1 : 1), 0.3, 12, this.showSlow);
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
        this._hud.SetHint("");
        this._hud.SetAction("detonate", false);
        this._hud.SetAction("release", false);

        const share = this.LevelShare();
        const stars = win ? this.CountStars() : 0;
        const test = this._mode == "test";
        const coins = test ? 0 : win ? this.SaveProgress(stars) : this.PayLoss(share);
        const progress = this.LoadProgress();
        this._hud.SetCoins(progress.coins || 0, true);

        let offer = null;
        if (!win && !test && this._offers < this.offerTimes)
        {
            const price = this.OfferPrice();
            const have = progress.coins || 0;
            offer = { shots: this.offerShots, price: price, affordable: have >= price,
                      note: have >= price ? "У тебя " + have + " монет" : "Не хватает монет: есть " + have };
        }

        this._hud.ShowResult(win, stars, share, coins, this._chestCoins, test, offer);
        this.ShowOffers();
    }

    // Stars of a won level by the share of its shots left: one for the win, more for the shots saved
    CountStars()
    {
        if (this._endless || this._mode == "test")
            return 3;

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
            this._hud.ShowToast("Откроется на уровне " + shop.from);
            return false;
        }

        const price = owned ? this.UpgradePrice(title, level) : shop.price;
        if ((progress.coins || 0) < price)
        {
            this._hud.ShowToast("Мало монет");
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
        this._hud.SetWeaponUpgrades(this._titles.map((t, i) => this.UpgradeLevel(i)));
        this._hud.SetCoins(progress.coins, true);
        this._hud.ShowToast(owned ? "Улучшено!" : "Новое орудие: " + (this.names[title] || title) + "!");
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
        const name = this.names[title] || title;
        const maxLevel = this.UpgradeConfig().maxLevel || 4;
        const owned = this.IsOwned(title, progress);
        const level = this.UpgradeLevel(index);
        const locked = !owned && (shop.from || 1) > (progress.level || 1);
        const price = owned ? this.UpgradePrice(title, level) : (shop.price || 0);
        if (short)
        {
            return { index: index, icon: "UI/icon_" + title + ".png", owned: owned, level: level, maxLevel: maxLevel,
                     price: price, affordable: (progress.coins || 0) >= price, locked: false, lockText: "", title: name,
                     info: owned ? "Сильнее: ур. " + (level + 1) + " из " + maxLevel : "Новое орудие!" };
        }

        return {
            index: index, icon: "UI/icon_" + title + ".png", owned: owned, level: level, maxLevel: maxLevel, price: price,
            affordable: (progress.coins || 0) >= price, locked: locked, title: name,
            info: owned && level < maxLevel ? "Сильнее удар, больше выстрелов" : this.descriptions[title] || "",
            lockText: locked ? "Откроется\nна уровне " + shop.from : ""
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
            this._hud.ShowToast("Мало монет");
            return;
        }

        progress.coins -= price;
        this.WriteProgress(progress);
        this._offers++;

        // The strongest weapons of the level get the shots first: the last ones of the battery
        const available = [];
        for (let i = this._titles.length - 1; i >= 0; i--)
        {
            if (this._weapons.IsWeaponAvailable(i))
                available.push(i);
        }

        for (let k = 0; k < this.offerShots && available.length > 0; k++)
        {
            const index = available[k%available.length];
            this._weapons.SetWeaponAmmo(index, this._weapons.GetAmmo(index) + 1);
            this._ammoTotal++;
        }

        this._hud.HideResult();
        this._hud.SetCoins(progress.coins, true);
        this._hud.ShowToast("+" + this.offerShots + " выстрела!");
        this._state = "play";
        this._timer = 0;
        this._chargesTimer = 0;
        if (available.length > 0)
            this._weapons.SelectWeapon(available[0]);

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

        if (this._state == "won")
            this._level++;

        this.StartLevel();
    }

    // ---------------------------------------------------------------------------------------------------------------
    // Menu, pause

    OpenMenu(tab)
    {
        this._tab = tab || this._tab;
        this._paused = false;
        this._hud.ShowPause(false);
        this._hud.HideResult();
        this._hud.ShowBattle(false);
        this._hud.ShowMenu(true);
        SlowReset(this._director);
        this.SetWorldDrawn(false);
        this.RefreshMenu();
        this.UpdateInput();
    }

    CloseMenu()
    {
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
        const levels = this._config.levels || [];
        const eras = this._config.chapters || [{ title: "Средневековье", from: 1 }];
        const chapters = [];
        for (let i = 0; i < eras.length; i++)
        {
            const first = eras[i].from;
            const last = i + 1 < eras.length ? eras[i + 1].from - 1 : levels.length;
            const cards = [];
            for (let n = first; n <= last; n++)
                cards.push({ id: n, number: n, name: levels[n - 1].name || ("Замок " + n), preview: "UI/Previews/level_" + Pad(n) + ".png",
                             hard: !!levels[n - 1].wall });

            chapters.push({ title: "Глава " + (i + 1) + " · " + eras[i].title, sub: "Замки " + first + "–" + last, cards: cards });
        }

        this._hud.BuildCards("campaign", chapters);

        const tests = this._config.tests || [];
        const testCards = tests.map((t, i) => ({ id: i, number: i + 1, name: t.name || ("Тест " + (i + 1)),
                                                 preview: "UI/Previews/test_" + Pad(i + 1) + ".png" }));
        this._hud.BuildCards("tests", [{ title: "Полигон", sub: "Все орудия, бесконечные выстрелы", cards: testCards }]);

        this._hud.BuildArsenal("Арсенал", "Покупай новые орудия и улучшай их за монеты",
                               this._titles.map((t) => ({ name: t, icon: "UI/icon_" + t + ".png" })));
    }


    RefreshMenu()
    {
        const progress = this.LoadProgress();
        const opened = progress.level || 1;
        const stars = progress.levelStars || [];
        this._hud.SetCoins(progress.coins || 0, true);

        const cards = {};
        const levels = this._config.levels || [];
        const current = Math.min(opened, levels.length);
        for (let n = 1; n <= levels.length; n++)
            cards[n] = { stars: stars[n] || 0, locked: n > opened, current: n == current };

        this._hud.ShowCards("campaign", cards);
        this._hud.ShowCards("tests", {});
        this._hud.SetPlayLevel("Уровень " + current + (levels[current - 1] ? " · " + levels[current - 1].name : ""));

        this._hud.ShowUpgrades(this._titles.map((t, i) => this.ShopRow(i, progress)));
        this._hud.ShowTab(this._tab, this._tab == "campaign" ? current : undefined);
    }

    // The menu covers the whole screen: the 3D camera stops drawing under it
    SetWorldDrawn(drawn)
    {
        if (this._director)
            this._director.SetDrawn(drawn);
    }

    Pause(on)
    {
        if (this._hud.IsMenuShown())
        {
            this._hud.ShowPause(on, false, this.QualityCaption());
            return;
        }

        this._paused = on;
        if (this._director)
            this._director.SetSlowMotion("pause", on ? 0.001 : 1);

        this._hud.ShowPause(on, true, this.QualityCaption());
        this.UpdateInput();
    }

    QualityCaption()
    {
        return "Графика: " + (this._qualityMode == "auto" ? "авто" : this.qualityNames[this._quality]);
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
        this._hud.SetQualityCaption(this.QualityCaption());
    }

    Handlers()
    {
        return {
            weapon: (index) => this.SelectWeapon(index),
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
            toMenu: () => this.OpenMenu(this._mode == "test" ? "tests" : "campaign"),
            buy: () => this.BuyShots(),
            tab: (name) => { this._tab = name; this.RefreshMenu(); },
            play: () =>
            {
                const progress = this.LoadProgress();
                const target = Math.min(Math.max(1, progress.level || 1), (this._config.levels || []).length || 1);
                if (this._mode == "test" || this._level != target || this._state != "intro")
                {
                    this._mode = "campaign";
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
                    this._hud.ShowToast("Сначала пройди уровень " + opened);
                    return;
                }

                this._mode = tab == "tests" ? "test" : "campaign";
                this._test = tab == "tests" ? id : this._test;
                this._level = tab == "tests" ? this._level : id;
                this._seedShift = 0;
                this.StartLevel();
                this.CloseMenu();
            },
            upgrade: (index) => { if (this.Buy(index)) this.RefreshMenu(); },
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
            const distance = Math.min(reachFrom(ground), Math.max(this.fireMin, this.fireNear + this.fireWidth*box.width, view));
            y = box.front - distance;
            ground = c.GetGroundHeight(x, y);
        }

        // The ground between keeps out of the straight line from the muzzle to the foot of the stage: the edge of a
        // hill the stage stands on would take the flat shots
        const open = (py, g) =>
        {
            const z0 = g + this.muzzleHeight, z1 = box.base + box.height*0.25;
            for (let k = 1; k < 12; k++)
            {
                const t = k/12;
                if (c.GetGroundHeight(x, py + (box.front - py)*t) > z0 + (z1 - z0)*t)
                    return false;
            }

            return true;
        };

        // Off the water and the steep slopes, low enough under the stage for the weapons to reach it, in the open
        const bad = (py, steep, sight) =>
        {
            const g = c.GetGroundHeight(x, py);
            if (box.front - py > reachFrom(g) + 1 || box.front - py < this.fireMin - 1 || (sight && !open(py, g)))
                return true;

            for (let k = -1; k <= 1; k++)
            {
                if (c.GetGroundHeight(x, py + k*150) < this.waterGround)
                    return true;
            }

            return Math.abs(c.GetGroundHeight(x, py + 150) - g) > steep || Math.abs(c.GetGroundHeight(x, py - 150) - g) > steep ||
                   Math.abs(c.GetGroundHeight(x + 150, py) - g) > steep || Math.abs(c.GetGroundHeight(x - 150, py) - g) > steep;
        };

        // Nearest good place, back or forward, within the firing distances; on a slope steeper than wanted when there
        // is none, then with the foot of the stage out of sight, farther back as the last resort
        const near = (steep, sight) =>
        {
            for (let i = 0; i < 40; i++)
            {
                const py = y + (i%2 == 1 ? -1 : 1)*Math.ceil(i/2)*100;
                if (!bad(py, steep, sight))
                    return py;
            }

            return null;
        };

        let placed = null;
        for (const [steep, sight] of [[1, true], [2, true], [1, false], [2, false]])
        {
            if (placed === null)
                placed = near(this.steepStand*steep, sight);
        }

        if (placed === null)
        {
            placed = y;
            for (let i = 0; i < 30 && bad(placed, 1e9, false); i++)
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
        this._castle.SetQuality(this._quality);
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

    // In the auto mode slow frames of the battle step the quality down; it is kept for the next start
    UpdateQuality(realDt)
    {
        if (this._qualityMode != "auto" || this._quality <= 0 || this._state != "play")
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
        if (typeof o2libs === "undefined" || !o2libs.Saves)
            return this._memory || (this._memory = {});

        return o2libs.Saves.Get("progress") || {};
    }

    WriteProgress(progress)
    {
        if (typeof o2libs === "undefined" || !o2libs.Saves)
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
        const pay = (coins.perLevel || 15) + (coins.perLevelGrowth || 0)*this._level;
        const paid = Math.floor(pay*(first ? 1 : (coins.replayShare || 0.5))) + (coins.perStar || 10)*Math.max(0, stars - before);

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

    // Levels past the end of the config repeat its last ones wider, every round a bit harder
    LevelConfig(level)
    {
        const levels = this._config.levels || [];
        if (levels.length == 0)
            return null;

        if (level <= levels.length)
            return { level: levels[level - 1], round: 0 };

        const from = Math.min(Math.max(1, this._config.repeatFrom || 1), levels.length);
        const span = levels.length - from + 1;
        const past = level - levels.length - 1;
        return { level: levels[from - 1 + past%span], round: 1 + Math.floor(past/span) };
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
        if (!this._corner || this._cheats)
            return;

        if (this._corner.IsDown())
        {
            this._cornerTime += dt;
            if (this._cornerTime >= this.cheatHold)
            {
                this._cornerTime = 0;
                this.ShowCheats(true);
            }
        }
        else
            this._cornerTime = 0;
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
        }
    }

    GoToLevel(level)
    {
        this._level = Math.max(1, level);
        this._mode = "campaign";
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
            open_all: () =>
            {
                const progress = this.LoadProgress();
                progress.level = Math.max(progress.level || 1, (this._config.levels || []).length);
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
