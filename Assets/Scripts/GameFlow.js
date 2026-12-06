// Rules of the battle: builds the level from the config, frames its current barrier with the camera,
// watches the destruction and the ammo, moves the battery on when a barrier falls, decides the win or the
// defeat, pays coins for it, keeps the progress and the upgrades of the weapons, serves the menu with the
// castles of the campaign and of the test ground, and the cheats panel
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
        this.strip = new o2.LinkRefActor();       // Actor with the AimArea over the weapon strip
        this.levels = new o2.AssetRefDataAsset(); // Config of the levels

        this.startLevel = 1;
        this.seedStep = 7919;        // Seeds of the levels go by this step

        this.winShare = 0.55;        // Destroyed share of the castle that wins the level and gives a star, when the config has none
        this.twoStarsShare = 0.75;
        this.threeStarsShare = 0.92;
        this.stageGoal = 0.4;        // Destroyed share of a barrier that opens the way to the next one, when the config has none
        this.settleDelay = 3.0;      // Seconds after the last shot has landed before the level is judged
        this.winDelay = 1.5;         // Seconds the full destruction is shown before the result window
        this.stageDelay = 2.2;       // Seconds a fallen barrier is shown before the battery moves on
        this.moveDelay = 0.3;        // Seconds into the shade of the move the battery jumps
        this.chargesWait = 6.0;      // Seconds the stuck charges wait for the detonation once the ammo is out
        this.cheatHold = 0.7;        // Seconds of a press on the corner that open the cheats

        this.cameraFov = 64;         // Vertical view angle of the 3D camera, degrees
        this.cameraBack = 800;       // How far behind the player root the camera stands
        this.cameraHeight = 320;     // Height of the camera above the ground
        this.viewMargin = 1.15;      // The view at the barrier front is this much wider than the barrier
        this.topViewAngle = 27;      // Angle above the horizon the barrier top may reach, degrees
        this.minDistance = 1500;     // Closest the camera comes to the barrier front
        this.maxDistance = 3200;
        this.waterGround = -20;      // Ground lower than this is under water: the battery does not stand there

        // States of the camera pivot per weapon: high over the battery for the lobbing ones, close for the harpoon
        this.weaponViews = { mortar: "high", catapult: "high", cluster: "high", fire: "high", harpoon: "close" };
        this.defaultView = "low";
        this.viewBlend = 0.6;        // Seconds the camera moves between the views

        // Quality: 0 low, 1 medium, 2 high. In the auto mode it starts high and steps down while the frames are slow
        this.autoWindow = 3.0;       // Seconds of the battle the frame time is averaged over
        this.slowFrame = 1/42;       // Average frame time that steps the quality down
        this.qualityNames = ["низкое", "среднее", "высокое"];

        this.rumbleShake = 60;       // Weight by speed of the falling pieces that shakes the camera
        this.bigRumbleShake = 260;   // ... and shakes it hard
        this.rumbleCooldown = 0.6;   // Seconds between the shakes

        this.cardsPerPage = 6;
        this.upgradesPerPage = 5;
        this.upgradeInfo = "Урон +{damage}%, взрыв +{reach}%";

        this.hints = {
            start: "Потяни, прицелься и отпусти",
            pull: "Держи палец — лебёдка тянет трос",
            steer: "Веди пальцем — ракета летит следом",
            split: "Тапни — снаряд разлетится",
            charges: ""
        };

        this._config = null;
        this._level = 1;
        this._seedShift = 0;
        this._stage = 0;
        this._stars = [0.55, 0.75, 0.92];
        this._goal = 0.4;
        this._state = "play";
        this._timer = 0;
        this._chargesTimer = 0;
        this._castle = null;
        this._weapons = null;
        this._hud = null;
        this._corner = null;
        this._cornerTime = 0;
        this._cheats = false;
        this._endless = false;
        this._allWeapons = false;
        this._loadout = {};
        this._titles = [];
        this._names = [];
        this._mode = "campaign";
        this._test = 0;
        this._tab = "campaign";
        this._page = 0;
        this._viewName = "";
        this._viewAnimation = null;
        this._lastSelected = -1;
        this._earned = 0;
        this._qualityMode = "auto";
        this._quality = 2;
        this._frameSum = 0;
        this._frameCount = 0;
        this._rig = null;
        this._rumbleTimer = 0;
        this._stageBase = 0;
    }

    OnStart()
    {
        this._castle = this.castle.Get().GetComponent("Castle");
        this._weapons = this.battery.Get().GetComponent("WeaponController");
        this._hud = this.hud.Get().GetComponent(GameHud).GetInstance();

        const corner = this.cheatCorner.Get();
        this._corner = corner ? corner.GetComponent("AimArea") : null;

        const view = this.view.Get();
        this._viewAnimation = view ? view.GetComponent("o2::AnimationComponent") : null;

        const strip = this.strip.Get();
        if (strip)
            this._hud.BindStrip(strip, strip.GetComponent("AimArea"));

        const rig = this.cameraRig.Get();
        this._rig = rig ? rig.GetComponent("o2::AnimationComponent") : null;

        this._config = this.LoadConfig();
        this._stars = this._config.stars || [this.winShare, this.twoStarsShare, this.threeStarsShare];
        this._goal = this._config.stageGoal || this.stageGoal;

        for (let i = 0; i < this._weapons.GetWeaponsCount(); i++)
        {
            this._titles.push(String(this._weapons.GetWeaponTitle(i)).toLowerCase());
            this._names.push(this.WeaponName(this._titles[i]));
        }

        this._hud.Bind((index) => this.SelectWeapon(index), () => this.NextLevel(), () => this.Finish(true),
                       () => this._weapons.DetonateCharges());
        this._hud.BindCheats(this.CheatHandlers());
        this._hud.BindMenu(this.MenuHandlers());

        const progress = this.LoadProgress();
        this._level = Math.max(this.startLevel, progress.level || 1);
        this._qualityMode = progress.qualityMode !== undefined ? progress.qualityMode : "auto";
        this.ApplyQuality(progress.quality !== undefined ? progress.quality : 2);
        this.StartLevel();
        this.OpenMenu("campaign");
    }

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
    UpdateQuality(dt)
    {
        if (this._qualityMode != "auto" || this._quality <= 0 || this._state != "play")
            return;

        this._frameSum += Math.min(dt, 0.25);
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

    WeaponName(title)
    {
        const names = { cannon: "Пушка", ballista: "Баллиста", catapult: "Катапульта", mortar: "Мортира",
                        grapeshot: "Картечь", harpoon: "Гарпун", rocket: "Ракета", cluster: "Кассетный",
                        mine: "Мины", fire: "Огонь" };
        return names[title] || title;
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
            return {};

        return o2libs.Saves.Get("progress") || {};
    }

    WriteProgress(progress)
    {
        if (typeof o2libs === "undefined" || !o2libs.Saves)
            return;

        o2libs.Saves.Set("progress", progress);
        o2libs.Saves.Save();
    }

    // Saves the won level and pays for it: full on the first win, the new stars and half the pay for a level later.
    // Returns the coins paid
    SaveProgress(stars)
    {
        const progress = this.LoadProgress();
        const coins = this._config.coins || {};
        const before = (progress.stars || {})[this._level] || 0;
        const first = (progress.level || 1) <= this._level;
        const paid = Math.floor((coins.perLevel || 30)*(first ? 1 : 0.5)) + (coins.perStar || 40)*Math.max(0, stars - before);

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
        return this._config.upgrades || { maxLevel: 4, prices: [60, 120, 220, 380], ammoPerLevel: 0.5 };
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

    StartLevel()
    {
        const entry = this.CurrentEntry();
        const seed = (this._mode == "test" ? 100 + this._test : this._level)*this.seedStep + this._seedShift;

        if (entry)
            this._castle.BuildLevel(seed, this.PlanText(entry.level, entry.round));
        else
            this._castle.Generate(seed, this._level);

        this._loadout = entry ? entry.level.weapons : { cannon: 5 };
        this._stars = (entry && entry.level.stars) || this._config.stars || [this.winShare, this.twoStarsShare, this.threeStarsShare];
        this.ArmBattery();

        this._weapons.ClearProjectiles();
        this._weapons.SetInputEnabled(!this._cheats);

        this._stage = 0;
        this._castle.SetFocusStage(0);
        this._stageBase = this._castle.GetStageDestruction(0);
        this.FrameStage(0);

        this._hud.HideResult();
        this._hud.SetFinishVisible(false);
        this._hud.SetHint(this._level == 1 && this._mode == "campaign" ? this.hints.start : "");
        this._hud.SetLevel(this._mode == "test" ? "T" : this._level);
        this._hud.SetStage(0, this._castle.GetStagesCount());

        this._state = "play";
        this._timer = 0;
        this._chargesTimer = 0;
    }

    // Gives the battery the weapons of the level, their shots and upgrades; the test ground has all of them for ever
    ArmBattery()
    {
        const test = this._mode == "test";
        const endless = this._endless || test;
        const upgrades = this.UpgradeConfig();

        this._weapons.RefillAmmo();
        this._weapons.SetEndlessAmmo(endless);

        let first = -1;
        const available = [];
        const levels = [];
        for (let i = 0; i < this._titles.length; i++)
        {
            const level = this.UpgradeLevel(i);
            const shots = this._loadout[this._titles[i]];
            const has = this._allWeapons || test || shots !== undefined;
            const bonus = Math.floor(level*(upgrades.ammoPerLevel || 0));

            this._weapons.SetWeaponUpgrade(i, level);
            this._weapons.SetWeaponAvailable(i, has);
            this._weapons.SetWeaponAmmo(i, has ? (shots !== undefined ? shots : 3) + bonus : 0);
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

    // The camera turns to the view of the weapon in hands
    UpdateView()
    {
        const selected = this._weapons.GetSelectedWeapon();
        if (selected == this._lastSelected || !this._viewAnimation)
            return;

        this._lastSelected = selected;
        const view = this.weaponViews[this._titles[selected]] || this.defaultView;
        if (view == this._viewName)
            return;

        this._viewName = view;
        this._viewAnimation.BlendTo(view, this.viewBlend);
    }

    Update(dt)
    {
        this.UpdateCheatCorner(dt);
        if (this._cheats || this._hud.IsMenuShown())
            return;

        this._hud.UpdateStrip();
        this.UpdateView();
        this.UpdateQuality(dt);
        this.UpdateRumble(dt);

        const count = this._weapons.GetWeaponsCount();
        let ammo = [];
        for (let i = 0; i < count; i++)
            ammo.push(this._weapons.GetAmmo(i));

        const stages = this._castle.GetStagesCount();
        const last = this._stage >= stages - 1;
        const share = this.StageShare();

        if (last)
            this._hud.SetProgress(share, this._stars);
        else
            this._hud.SetProgress(Math.min(1, share/this._goal), [1.01, 1.01, 1.01]);

        this._hud.SetWeapons(this._weapons.GetSelectedWeapon(), ammo, this._endless);

        const armed = this._weapons.GetArmedCharges();
        this._hud.SetDetonateVisible(armed > 0 && this._state == "play");
        this.UpdateHint(armed);

        if (this._state == "stage")
        {
            this._timer += dt;
            if (this._timer >= this.stageDelay)
            {
                this._hud.ShowStageShade("Этап " + (this._stage + 2) + " из " + stages);
                this._state = "moving";
                this._timer = 0;
            }

            return;
        }

        if (this._state == "moving")
        {
            this._timer += dt;
            if (this._timer >= this.moveDelay)
                this.NextStage();

            return;
        }

        if (this._state != "play")
            return;

        if (this._weapons.GetShotsFired() > 0 && this._hud.GetHint() == this.hints.start)
            this._hud.SetHint("");

        // An empty weapon hands over to the next loaded one
        const selected = this._weapons.GetSelectedWeapon();
        if (ammo[selected] == 0 && !this._weapons.IsAiming() && !this._endless)
        {
            for (let i = 0; i < count; i++)
            {
                if (ammo[i] > 0 && this._weapons.IsWeaponAvailable(i))
                {
                    this._weapons.SelectWeapon(i);
                    break;
                }
            }
        }

        if (!last)
        {
            this._hud.SetFinishVisible(false);
            if (share >= this._goal)
            {
                this._state = "stage";
                this._timer = 0;
                return;
            }
        }
        else
            this._hud.SetFinishVisible(share >= this._stars[0]);

        const landed = this._weapons.GetFlyingProjectiles() - armed == 0;
        const empty = this._weapons.GetTotalAmmo() == 0 && !this._endless;

        // Charges left stuck when the shots are out go off by themselves after a while
        if (empty && armed > 0)
        {
            this._chargesTimer += dt;
            if (this._chargesTimer >= this.chargesWait)
                this._weapons.DetonateCharges();
        }

        if (last && share >= this._stars[2])
        {
            this._timer += dt;
            if (this._timer >= this.winDelay)
                this.Finish(true);
        }
        else if (empty && landed && armed == 0)
        {
            this._timer += dt;
            if (this._timer >= this.settleDelay)
                this.Finish(last && share >= this._stars[0]);
        }
        else
            this._timer = 0;
    }

    UpdateHint(armed)
    {
        const control = String(this._weapons.GetControlHint());
        let hint = "";
        if (control == "pull")
            hint = this.hints.pull;
        else if (control == "steer")
            hint = this.hints.steer;
        else if (control == "split")
            hint = this.hints.split;
        else if (armed > 0)
            hint = this.hints.charges;

        const current = this._hud.GetHint();
        if (hint != "" && current != hint)
            this._hud.SetHint(hint);
        else if (hint == "" && current != "" && current != this.hints.start)
            this._hud.SetHint("");
    }

    // Destroyed share of the current barrier since it became current: what shots and blasts knocked loose of it
    // while it waited its turn does not count
    StageShare()
    {
        const raw = this._castle.GetStageDestruction(this._stage);
        return Math.max(0, (raw - this._stageBase)/Math.max(0.01, 1 - this._stageBase));
    }

    // The battery moves up to the next barrier behind the shade
    NextStage()
    {
        this._stage++;
        this._castle.ClearStagesBefore(this._stage);
        this._castle.SetFocusStage(this._stage);
        this._stageBase = this._castle.GetStageDestruction(this._stage);
        this.FrameStage(this._stage);
        this._weapons.ClearProjectiles();
        this._hud.SetStage(this._stage, this._castle.GetStagesCount());
        this._state = "play";
        this._timer = 0;
    }

    SelectWeapon(index)
    {
        if (this._state == "play" && this._weapons.IsWeaponAvailable(index) && (this._weapons.GetAmmo(index) > 0 || this._endless))
            this._weapons.SelectWeapon(index);
    }

    Finish(win)
    {
        if (this._state != "play")
            return;

        this._state = win ? "won" : "lost";
        this._weapons.SetInputEnabled(false);
        this._hud.SetFinishVisible(false);
        this._hud.SetHint("");
        this._hud.SetDetonateVisible(false);

        const last = this._castle.GetStagesCount() - 1;
        const share = this._stage >= last ? this.StageShare() : 0;
        const stars = win ? Math.max(1, this._hud.CountStars(share, this._stars)) : 0;
        const test = this._mode == "test";
        const coins = win && !test ? this.SaveProgress(stars) : 0;
        this._hud.ShowResult(win, stars, win ? share : this._castle.GetDestruction(), coins, test);
    }

    // The button of the result window: a won level leads to the next one, a lost one is replayed, a castle of the
    // test ground goes back to the menu
    NextLevel()
    {
        if (this._state == "play")
            return;

        if (this._mode == "test")
        {
            this.OpenMenu("tests");
            return;
        }

        if (this._state == "won")
            this._level++;

        this.StartLevel();
    }

    OpenMenu(tab)
    {
        this._tab = tab || this._tab;
        this._page = this._tab == "campaign" ? Math.floor((Math.max(1, this._level) - 1)/this.cardsPerPage) : 0;
        this._weapons.SetInputEnabled(false);
        this._hud.ShowMenu(true);
        this.ShowMenuPage();
    }

    CloseMenu()
    {
        this._hud.ShowMenu(false);
        this._weapons.SetInputEnabled(this._state == "play" && !this._cheats);
    }

    ShowMenuPage()
    {
        const progress = this.LoadProgress();
        const opened = progress.level || 1;
        const stars = progress.stars || {};
        this._hud.SetCoins(progress.coins || 0);

        if (this._tab == "upgrades")
        {
            const config = this.UpgradeConfig();
            const maxLevel = config.maxLevel || 4;
            const rows = [];
            for (let i = 0; i < this._titles.length; i++)
            {
                const level = this.UpgradeLevel(i);
                const price = (config.prices || [])[Math.min(level, (config.prices || [1]).length - 1)] || 100;
                const next = Math.min(level + 1, maxLevel);
                rows.push({
                    title: this._names[i] + "  " + level + "/" + maxLevel,
                    info: this.upgradeInfo.replace("{damage}", Math.round(next*25)).replace("{reach}", Math.round(next*10)),
                    level: level, maxLevel: maxLevel, price: price, affordable: (progress.coins || 0) >= price });
            }

            const pages = Math.ceil(rows.length/this.upgradesPerPage);
            this._page = Math.min(this._page, pages - 1);
            this._hud.ShowTab("upgrades", this._page, pages);
            this._hud.ShowUpgrades(this._page, this.upgradesPerPage, rows);
            return;
        }

        const list = this._tab == "tests" ? (this._config.tests || []) : (this._config.levels || []);
        const cards = [];
        for (let i = 0; i < list.length; i++)
            cards.push({ stars: this._tab == "tests" ? 0 : (stars[i + 1] || 0), locked: this._tab == "campaign" && i + 1 > opened });

        const pages = Math.max(1, Math.ceil(list.length/this.cardsPerPage));
        this._page = Math.max(0, Math.min(this._page, pages - 1));
        this._hud.ShowTab(this._tab, this._page, pages);
        this._hud.ShowCards(this._tab, this._page, this.cardsPerPage, cards);
    }

    MenuHandlers()
    {
        return {
            open: () => this.OpenMenu(this._mode == "test" ? "tests" : "campaign"),
            tab: (name) => { this._tab = name; this._page = 0; this.ShowMenuPage(); },
            page: (delta) => { this._page += delta; this.ShowMenuPage(); },
            play: () =>
            {
                if (this._mode == "test")
                {
                    this._mode = "campaign";
                    this._level = Math.max(1, this.LoadProgress().level || 1);
                    this._seedShift = 0;
                    this.StartLevel();
                }

                this.CloseMenu();
            },
            card: (tab, index) =>
            {
                const opened = this.LoadProgress().level || 1;
                if (tab == "campaign" && index + 1 > opened)
                    return;

                this._mode = tab == "tests" ? "test" : "campaign";
                this._test = index;
                this._level = tab == "tests" ? this._level : index + 1;
                this._seedShift = 0;
                this.StartLevel();
                this.CloseMenu();
            },
            upgrade: (index) =>
            {
                const progress = this.LoadProgress();
                const config = this.UpgradeConfig();
                const level = this.UpgradeLevel(index);
                const price = (config.prices || [])[Math.min(level, (config.prices || [1]).length - 1)] || 100;
                if (level >= (config.maxLevel || 4) || (progress.coins || 0) < price)
                    return;

                progress.coins -= price;
                progress.upgrades = progress.upgrades || {};
                progress.upgrades[this._titles[index]] = level + 1;
                this.WriteProgress(progress);

                this._weapons.SetWeaponUpgrade(index, level + 1);
                const levels = [];
                for (let i = 0; i < this._titles.length; i++)
                    levels.push(this.UpgradeLevel(i));

                this._hud.SetWeaponUpgrades(levels);
                this.ShowMenuPage();
            }
        };
    }

    // Moves the player back until the barrier fits the view by its width and by its height, in front of its
    // middle and on the ground there
    FrameStage(stage)
    {
        const halfWidthTan = Math.tan(this.cameraFov*0.5*Math.PI/180)*this._hud.GetAspect();
        const x = this._castle.GetStageCenterX(stage);
        const front = this._castle.GetStageFront(stage);
        const top = this._castle.GetStageBase(stage) + this._castle.GetStageHeight(stage);
        const byWidth = this._castle.GetStageWidth(stage)*0.5*this.viewMargin/halfWidthTan;

        // The ground under the battery changes the height to look up to: twice is enough to settle
        let ground = 0;
        let y = 0;
        for (let i = 0; i < 2; i++)
        {
            const byHeight = (top - ground - this.cameraHeight)/Math.tan(this.topViewAngle*Math.PI/180);
            const distance = Math.min(this.maxDistance, Math.max(this.minDistance, byWidth, byHeight));
            y = front - distance + this.cameraBack;
            ground = this._castle.GetGroundHeight(x, y);
        }

        // The ground lower than the field is water: the battery backs off to the bank
        for (let i = 0; i < 30 && ground < this.waterGround; i++)
        {
            y -= 100;
            ground = this._castle.GetGroundHeight(x, y);
        }

        const transform = this.player.Get().GetTransform();
        transform.SetPositionX(x);
        transform.SetPositionY(y);
        transform.SetPositionZ(ground);
    }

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
        this._weapons.SetInputEnabled(!visible && this._state == "play");
        this._hud.ShowCheats(visible);

        if (visible)
        {
            const stages = this._castle.GetStagesCount();
            const entry = this.CurrentEntry();
            this._hud.SetCheatInfo((this._mode == "test" ? "Полигон" : "Уровень " + this._level) +
                                   (entry ? " «" + entry.level.name + "»" : "") + ", этап " +
                                   (this._stage + 1) + " из " + stages + ", сид " + (this._level*this.seedStep + this._seedShift) +
                                   "\nразрушено " + Math.floor(this._castle.GetDestruction()*100) + "%, кусков " +
                                   this._castle.GetPiecesCount() + ", монет " + (this.LoadProgress().coins || 0));
            this._hud.SetCheatCaption("endless", "Бесконечно: " + (this._endless ? "вкл" : "выкл"));
            this._hud.SetCheatCaption("all_weapons", "Все орудия: " + (this._allWeapons ? "вкл" : "выкл"));
            this._hud.SetCheatCaption("quality", "Качество: " + (this._qualityMode == "auto" ? "авто (" : "") +
                                      this.qualityNames[this._quality] + (this._qualityMode == "auto" ? ")" : ""));
        }
    }

    GoToLevel(level)
    {
        this._level = Math.max(1, level);
        this._mode = "campaign";
        this._seedShift = 0;
        this.ShowCheats(false);
        this.CloseMenu();
        this.StartLevel();
    }

    SetAllUpgrades(level)
    {
        const progress = this.LoadProgress();
        progress.upgrades = {};
        for (let i = 0; i < this._titles.length; i++)
            progress.upgrades[this._titles[i]] = level;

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
                if (this._stage < this._castle.GetStagesCount() - 1)
                {
                    this._state = "moving";
                    this._timer = 0;
                    this._hud.ShowStageShade("Этап " + (this._stage + 2) + " из " + this._castle.GetStagesCount());
                }
                else
                {
                    this._state = "play";
                    this.Finish(true);
                }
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
                this.ShowCheats(true);
            },
            coins: () =>
            {
                const progress = this.LoadProgress();
                progress.coins = (progress.coins || 0) + 1000;
                this.WriteProgress(progress);
                this.ShowCheats(true);
            },
            max_upgrades: () => this.SetAllUpgrades(this.UpgradeConfig().maxLevel || 4),
            reset_upgrades: () => this.SetAllUpgrades(0),
            quality: () =>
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
                this.ShowCheats(true);
            },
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
