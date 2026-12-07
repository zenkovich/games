// Rules and flow of the game: the menu with the castles, the arsenal and the test ground. A level is a settlement:
// a few buildings on one field, all of them targets at once. The battery looks over the whole of it, the player
// picks a building by its mark and the battery drives up to it; a building knocked down enough is taken and blown
// up. The flow watches the destruction, the ammo and the chests, shows the big moments in slow motion, decides the
// win or the defeat by the share of the settlement taken, pays coins, sells extra shots after a defeat, offers
// upgrades and new weapons, keeps the progress, the weapons bought and their upgrades; the pause, the quality and
// the cheats panel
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
        this.view = new o2.LinkRefActor();        // Pivot of the camera with the AnimationComponent of its views
        this.cameraRig = new o2.LinkRefActor();   // Camera rig with the AnimationComponent of its shakes
        this.strip = new o2.LinkRefActor();       // Actor with the AimArea over the weapon dock
        this.list = new o2.LinkRefActor();        // Actor with the AimArea over the menu list
        this.director = new o2.LinkRefActor();    // The 3D camera with the ViewDirector
        this.levels = new o2.AssetRefDataAsset(); // Config of the levels

        this.startLevel = 1;
        this.seedStep = 7919;        // Seeds of the levels go by this step

        this.winShare = 0.55;        // Destroyed share of the castle that wins the level and gives a star, when the config has none
        this.twoStarsShare = 0.75;
        this.threeStarsShare = 0.92;
        this.stageGoal = 0.4;        // Destroyed share of a building that takes it, when the config has none
        this.settleDelay = 3.0;      // Seconds after the last shot has landed before the level is judged
        this.winDelay = 1.2;         // Seconds the full destruction is shown before the result window
        this.returnDelay = 0.8;      // Seconds after the blast of a taken target the battery goes back to look over the settlement
        this.moveTime = 1.4;         // Seconds the battery travels to a building
        this.chargesWait = 6.0;      // Seconds the stuck charges wait for the detonation once the ammo is out
        this.lostShotWait = 3.5;     // Seconds after the last shot the shots still in the air stop being waited for
        this.cheatHold = 0.7;        // Seconds of a press on the corner that open the cheats

        this.cameraFov = 64;         // Vertical view angle of the 3D camera, degrees
        this.cameraBack = 800;       // How far behind the player root the camera stands
        this.cameraHeight = 320;     // Height of the camera above the ground
        this.viewMargin = 1.15;      // The view at the barrier front is this much wider than the barrier
        this.topViewAngle = 27;      // Angle above the horizon the barrier top may reach, degrees
        this.minDistance = 1500;     // Closest the camera comes to the barrier front
        this.maxDistance = 3200;
        this.overviewBack = 2050;    // How far before the middle of the settlement the battery looks over it from: its middle comes to the middle of the view from above
        this.overviewFit = 1100;     // A settlement wider than this sends the battery farther back ...
        this.overviewWidth = 1.7;    // ... by this much of its extra width
        this.overviewView = "high";  // State of the camera pivot while the battery looks over the settlement
        this.waterGround = -20;      // Ground lower than this is under water: the battery does not stand there

        // States of the camera pivot per weapon: high over the battery for the lobbing ones, close for the harpoon
        this.weaponViews = { mortar: "high", catapult: "high", cluster: "high", fire: "high", acid: "high", nuke: "high",
                             harpoon: "close" };
        this.defaultView = "low";
        this.viewBlend = 0.6;        // Seconds the camera moves between the views

        // The shows of the big moments: the camera flies around the barrier in slow motion
        this.showSeconds = 3.2;      // Real seconds of a show
        this.showSlow = 0.28;        // Speed of the game meanwhile
        this.showSwing = 70;         // Degrees the camera swings around the barrier
        this.showGap = 7;            // Seconds of the battle between two shows at least
        this.introSeconds = 1.6;     // Real seconds the camera flies in at the start of a level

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
            steer: "Веди пальцем — ракета летит следом",
            split: "Тапни — снаряд разлетится",
            charges: "Заряды прилипли — жми «Взорвать»",
            orbit: "Два пальца — осмотреть замок",
            choose: "Стреляй отсюда или тапни метку — батарея подъедет"
        };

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
            rocket: "Ведёшь пальцем, время замедляется",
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
        this._target = -1;           // Building the battery stands at, -1 while it looks over the settlement
        this._taken = [];
        this._progress = 0;
        this._returnTimer = -1;
        this._stars = [0.55, 0.75, 0.92];
        this._goal = 0.4;
        this._state = "menu";
        this._timer = 0;
        this._chargesTimer = 0;
        this._castle = null;
        this._weapons = null;
        this._hud = null;
        this._director = null;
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

        const view = this.view.Get();
        this._viewAnimation = view ? view.GetComponent("o2::AnimationComponent") : null;

        const rig = this.cameraRig.Get();
        this._rig = rig ? rig.GetComponent("o2::AnimationComponent") : null;

        const director = this.director.Get();
        this._director = director ? director.GetComponent("ViewDirector") : null;

        const strip = this.strip.Get();
        const list = this.list.Get();
        this._hud.BindAreas(strip, strip ? strip.GetComponent("AimArea") : null, list, list ? list.GetComponent("AimArea") : null);

        this._config = this.LoadConfig();
        this._stars = this._config.stars || [this.winShare, this.twoStarsShare, this.threeStarsShare];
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

        if (this._state == "intro")
        {
            this._timer += realDt;
            if (this._timer >= this.introSeconds*0.8)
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

        if (this._state != "play")
            return;

        this._showTimer += dt;
        this.PlayRules(dt);
    }

    // The battle: an empty weapon hands over, a building knocked down enough is taken, the stars and the end of the
    // shots decide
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

        this.UpdateBuildings(dt, controlled);
        const share = this._progress;

        // Every star but the last is shown in slow motion, once
        const stars = this._hud.CountStars(share, this._stars);
        if (stars > this._shownStars)
        {
            this._shownStars = stars;
            if (stars < 3 && !controlled && this._showTimer > this.showGap)
            {
                this._hud.ShowToast(["", "Первая звезда!", "Вторая звезда!"][stars]);
                this.PlayShow(stars == 1 ? "Поселение трещит" : "Поселение рушится");
                return;
            }
        }

        const landed = this._weapons.GetFlyingProjectiles() - armed == 0;
        const empty = this._weapons.GetTotalAmmo() == 0 && !this._endless;

        // Charges left stuck when the shots are out go off by themselves after a while
        if (empty && armed > 0)
        {
            this._chargesTimer += dt;
            if (this._chargesTimer >= this.chargesWait)
                this._weapons.DetonateCharges();
        }

        if (share >= this._stars[2] || this.LeftCount() == 0)
        {
            this._timer += dt;
            if (this._timer >= this.winDelay && !controlled)
            {
                this._hud.ShowToast("Три звезды!");
                this.PlayShow("Полный разгром", () => this.Finish(true));
            }
        }
        else if (empty && armed == 0 && (landed || this._emptyTimer >= this.lostShotWait))
        {
            this._timer += dt;
            if (this._timer >= this.settleDelay)
                this.Finish(share >= this._stars[0]);
        }
        else
            this._timer = 0;

        // A shot sent over the hills is not waited for long once the ammo is out
        this._emptyTimer = empty && armed == 0 ? this._emptyTimer + dt : 0;
    }

    // Destroyed share of the building, what the shots knocked down of it from any place
    BuildingShare(index)
    {
        return this._castle.GetStageDestruction(index);
    }

    LeftCount()
    {
        return this._taken.filter((t) => !t).length;
    }

    // A building knocked down to the goal is taken and blown up; the share of the settlement taken counts a taken
    // building whole and the rest by their way to the goal. A taken target sends the battery back to look over the rest
    UpdateBuildings(dt, controlled)
    {
        const count = this._taken.length;
        let sum = 0;
        for (let i = 0; i < count; i++)
        {
            const reached = Math.min(1, this.BuildingShare(i)/Math.max(0.05, this._goal));
            if (!this._taken[i] && reached >= 1 && !controlled)
                this.TakeBuilding(i);

            sum += this._taken[i] ? 1 : Math.min(0.99, reached);
        }

        this._progress = count > 0 ? sum/count : 0;

        if (this._returnTimer >= 0)
        {
            this._returnTimer -= dt;
            if (this._returnTimer < 0 && this.LeftCount() > 0 && this._state == "play")
                this.ChooseTarget(-1);
        }
    }

    TakeBuilding(index)
    {
        this._taken[index] = true;
        const left = this.LeftCount();
        const total = this._taken.length;
        const wait = this._castle.DemolishStage(index);
        this._hud.ShowToast(left > 0 ? "Постройка взята! " + (total - left) + " из " + total : "Поселение взято!");
        if (index == this._target && left > 0 && total > 1)
            this._returnTimer = wait + this.returnDelay;
    }

    // The marks over the buildings not taken: where they are seen, how far each is knocked down, which one the battery
    // stands at; they show while the battle goes on and there is a choice
    UpdateTargets()
    {
        const count = this._taken.length;
        const marks = [];
        const shown = this._state == "play" && count > 1 && !(this._director && this._director.IsShowPlaying());
        for (let i = 0; i < count; i++)
        {
            if (!shown || this._taken[i])
            {
                marks.push(null);
                continue;
            }

            const x = this._castle.GetStageCenterX(i);
            const y = (this._castle.GetStageFront(i) + this._castle.GetStageBack(i))*0.5;
            const z = this._castle.GetStageBase(i) + this._castle.GetStageHeight(i);
            let view = null;
            try { view = JSON.parse(String(this._castle.ProjectToView(x, y, z))); } catch (error) { view = null; }
            if (!view || view.depth <= 0)
            {
                marks.push(null);
                continue;
            }

            marks.push({ x: view.x, y: view.y, current: i == this._target,
                         percent: Math.floor(Math.min(1, this.BuildingShare(i)/Math.max(0.05, this._goal))*100) });
        }

        this._hud.SetTargets(marks);
    }

    UpdateHud()
    {
        const count = this._weapons.GetWeaponsCount();
        const ammo = [];
        for (let i = 0; i < count; i++)
            ammo.push(this._weapons.GetAmmo(i));

        const share = this._progress;
        this._hud.SetProgress(share, this._stars);
        this._hud.SetBuildings(this._taken, this._target);
        this._hud.SetWeapons(this._weapons.GetSelectedWeapon(), ammo, this._endless || this._mode == "test");
        this.UpdateTargets();

        const playing = this._state == "play";
        const armed = this._weapons.GetArmedCharges();
        const control = String(this._weapons.GetControlHint());
        this._hud.SetAction("detonate", armed > 0 && playing);
        this._hud.SetAction("release", this._weapons.IsHookActive() && playing);
        this._hud.SetAction("finish", playing && share >= this._stars[0] && share < this._stars[2]);
        this._hud.SetAction("overview", playing && this._target >= 0 && this.LeftCount() > 1);
        this.UpdateHint(armed, control);
        this.UpdateInput();
    }

    UpdateHint(armed, control)
    {
        let hint = "";
        if (control == "pull")
            hint = this.hints.pull;
        else if (control == "steer")
            hint = this.hints.steer;
        else if (control == "split")
            hint = this.hints.split;
        else if (armed > 0)
            hint = this.hints.charges;
        else if (this._state == "play" && this._weapons.GetShotsFired() == 0 && this._mode == "campaign")
            hint = this._level == 1 ? this.hints.start : (this._target < 0 && this._taken.length > 1 ? this.hints.choose :
                   (this._level == 2 ? this.hints.orbit : ""));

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

    // The camera turns to the view of the weapon in hands; it looks over the settlement from above
    UpdateView()
    {
        const selected = this._weapons.GetSelectedWeapon();
        if (!this._viewAnimation)
            return;

        const overview = this._target < 0 && this._taken.length > 1;
        const view = overview ? this.overviewView : (this.weaponViews[this._titles[selected]] || this.defaultView);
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
        this._stars = (entry && entry.level.stars) || this._config.stars || [this.winShare, this.twoStarsShare, this.threeStarsShare];
        this._goal = (entry && entry.level.goal) || this._config.stageGoal || this.stageGoal;
        this._hardLevel = !!(entry && entry.level.wall);
        this.ArmBattery();

        this._weapons.ClearProjectiles();
        const buildings = this._castle.GetStagesCount();
        this._taken = [];
        for (let i = 0; i < buildings; i++)
            this._taken.push(false);

        this._progress = 0;
        this._returnTimer = -1;
        this._target = buildings > 1 ? -1 : 0;
        this._castle.SetFocusStage(0);
        this.FrameTarget(this._target, true);

        this._hud.HideResult();
        this._hud.ShowBattle(true);
        this._hud.SetHint("");
        const name = entry && entry.level.name ? " · " + entry.level.name : "";
        this._hud.SetLevel(this._mode == "test" ? "Полигон" + name : "Уровень " + this._level + name);
        this._hud.SetBuildings(this._taken, this._target);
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

        if (this._director && !this._hud.IsMenuShown())
            this._director.PlayFlyIn(this.introSeconds, 0.9, 16, 18);
    }

    Play()
    {
        this._state = "play";
        this._timer = 0;
        const count = this._castle.GetStagesCount();
        const title = this._mode == "test" ? "Полигон" : (this._hardLevel ? "Крепкий орешек!" : "Уровень " + this._level);
        this._hud.ShowBanner(count > 1 ? title + " · построек: " + count : title);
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
        const available = this._titles.map((t, i) => this._weapons.IsWeaponAvailable(i));
        this._hud.LayoutWeapons(available);
    }

    // The battery drives up to the building, or back to look over the settlement for -1; the camera goes with it
    ChooseTarget(index)
    {
        if (this._state != "play" || index == this._target || (index >= 0 && this._taken[index]))
            return;

        const from = { x: this._playerPos.x, y: this._playerPos.y, z: this._playerPos.z };
        this._target = index;
        this._returnTimer = -1;
        this._weapons.ClearProjectiles();
        const to = this.FrameTarget(index, false);
        this._move = { from: from, to: to, time: 0 };
        this._state = "moving";
        this._hud.SetTargets([]);
        this.UpdateInput();
    }

    UpdateMove(realDt)
    {
        const move = this._move;
        move.time += realDt;
        const k = Math.min(1, move.time/this.moveTime);
        const e = k < 0.5 ? 4*k*k*k : 1 - Math.pow(-2*k + 2, 3)/2;
        const lift = Math.sin(k*Math.PI)*120;
        this.PlacePlayer(move.from.x + (move.to.x - move.from.x)*e, move.from.y + (move.to.y - move.from.y)*e,
                         move.from.z + (move.to.z - move.from.z)*e + lift);

        if (k >= 1)
        {
            this._move = null;
            this._state = "play";
            this._timer = 0;
            this._showTimer = this.showGap*0.5;
            this.UpdateInput();
        }
    }

    // Plays the show of the target, or of the settlement: the camera flies around it in slow motion with the cinema bars; after()
    // goes on when it ends
    PlayShow(caption, after)
    {
        if (!this._director || this._state == "show")
        {
            if (after)
                after();

            return;
        }

        const box = this.TargetBox(this._target);
        this._director.SetPivot(box.x, (box.front + box.back)*0.5, box.base + box.height*0.35);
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
        this._hud.SetAction("finish", false);
        this._hud.SetAction("detonate", false);
        this._hud.SetAction("release", false);

        const share = this._progress;
        const stars = win ? Math.max(1, this._hud.CountStars(share, this._stars)) : 0;
        const test = this._mode == "test";
        const coins = win && !test ? this.SaveProgress(stars) : 0;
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
                     price: price, affordable: (progress.coins || 0) >= price, locked: false, info: "", lockText: "",
                     title: owned ? name + " +1" : "Новое: " + name };
        }

        return {
            index: index, icon: "UI/icon_" + title + ".png", owned: owned, level: level, maxLevel: maxLevel, price: price,
            affordable: (progress.coins || 0) >= price, locked: locked,
            title: owned ? name + "  " + level + "/" + maxLevel : "Новое: " + name,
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
            this._director.PlayFlyIn(this.introSeconds, 0.9, 16, 18);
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
        const stars = progress.stars || {};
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
            finish: () => { if (this._state == "play") this.PlayShow("Разгром", () => this.Finish(true)); },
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
            target: (index) => this.ChooseTarget(index),
            overview: () => this.ChooseTarget(-1),
            offer: (row) => this.TakeOffer(row)
        };
    }

    // ---------------------------------------------------------------------------------------------------------------
    // Camera

    // The box of the building, or of all the buildings not taken for -1: its middle across, front, back, width,
    // ground and height
    TargetBox(index)
    {
        const c = this._castle;
        if (index >= 0)
            return { x: c.GetStageCenterX(index), front: c.GetStageFront(index), back: c.GetStageBack(index),
                     width: c.GetStageWidth(index), base: c.GetStageBase(index), height: c.GetStageHeight(index) };

        let x0 = 1e9, x1 = -1e9, front = 1e9, back = -1e9, base = 1e9, top = -1e9;
        for (let i = 0; i < c.GetStagesCount(); i++)
        {
            if (this._taken[i] && this.LeftCount() > 0)
                continue;

            const half = c.GetStageWidth(i)*0.5;
            x0 = Math.min(x0, c.GetStageCenterX(i) - half);
            x1 = Math.max(x1, c.GetStageCenterX(i) + half);
            front = Math.min(front, c.GetStageFront(i));
            back = Math.max(back, c.GetStageBack(i));
            base = Math.min(base, c.GetStageBase(i));
            top = Math.max(top, c.GetStageBase(i) + c.GetStageHeight(i));
        }

        return { x: (x0 + x1)*0.5, front: front, back: back, width: x1 - x0, base: base, height: top - base };
    }

    // Puts the battery in front of the building so that it fits the view by its width and by its height; for -1 it
    // stands farther back, before the middle of the settlement, and looks over all of it from above.
    // atOnce - placed now, otherwise only returned for the move
    FrameTarget(index, atOnce)
    {
        const box = this.TargetBox(index);
        const halfWidthTan = Math.tan(this.cameraFov*0.5*Math.PI/180)*this._hud.GetAspect();
        const x = box.x;
        const top = box.base + box.height;
        let ground = 0;
        let y = 0;
        if (index < 0)
        {
            y = (box.front + box.back)*0.5 - this.overviewBack - Math.max(0, box.width - this.overviewFit)*this.overviewWidth;
            ground = this._castle.GetGroundHeight(x, y);
        }
        else
        {
            // The ground under the battery changes the height to look up to: twice is enough to settle
            const byWidth = box.width*0.5*this.viewMargin/halfWidthTan;
            for (let i = 0; i < 2; i++)
            {
                const byHeight = (top - ground - this.cameraHeight)/Math.tan(this.topViewAngle*Math.PI/180);
                const distance = Math.min(this.maxDistance, Math.max(this.minDistance, byWidth, byHeight));
                y = box.front - distance + this.cameraBack;
                ground = this._castle.GetGroundHeight(x, y);
            }
        }

        // The ground lower than the field is water: the battery backs off to the bank
        for (let i = 0; i < 30 && ground < this.waterGround; i++)
        {
            y -= 100;
            ground = this._castle.GetGroundHeight(x, y);
        }

        if (this._director)
            this._director.SetPivot(x, (box.front + box.back)*0.5, box.base + box.height*0.4);

        if (atOnce)
            this.PlacePlayer(x, y, ground);

        return { x: x, y: y, z: ground };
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
        const before = (progress.stars || {})[this._level] || 0;
        const first = (progress.level || 1) <= this._level;
        const pay = (coins.perLevel || 15) + (coins.perLevelGrowth || 0)*this._level;
        const paid = Math.floor(pay*(first ? 1 : (coins.replayShare || 0.5))) + (coins.perStar || 10)*Math.max(0, stars - before);

        progress.level = Math.max(progress.level || 1, this._level + 1);
        progress.stars = progress.stars || {};
        progress.stars[this._level] = Math.max(before, stars);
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

    // The plan the castle is built by: barriers by '|', their keys by ','; the ground of the level goes with the first
    PlanText(level, round)
    {
        return level.stages.map((stage, index) => Object.keys(stage).map((key) =>
        {
            let value = stage[key];
            if (key == "width")
                value = Math.min(value + round*2, 22);
            else if (key == "iron")
                value = Math.min(value + round*0.15, 0.9);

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
                                   (entry ? " «" + entry.level.name + "»" : "") + ", взято " +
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
                const next = this._target >= 0 && !this._taken[this._target] ? this._target : this._taken.indexOf(false);
                if (next >= 0)
                    this.TakeBuilding(next);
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
