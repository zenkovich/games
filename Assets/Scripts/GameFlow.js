// Rules of the battle: builds the level from the config, frames its current barrier with the camera,
// watches the destruction and the ammo, moves the battery on when a barrier falls, decides the win or the
// defeat, keeps the progress and serves the cheats panel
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
    }

    OnStart()
    {
        this._castle = this.castle.Get().GetComponent("Castle");
        this._weapons = this.battery.Get().GetComponent("WeaponController");
        this._hud = this.hud.Get().GetComponent(GameHud).GetInstance();

        const corner = this.cheatCorner.Get();
        this._corner = corner ? corner.GetComponent("AimArea") : null;

        this._config = this.LoadConfig();
        this._stars = this._config.stars || [this.winShare, this.twoStarsShare, this.threeStarsShare];
        this._goal = this._config.stageGoal || this.stageGoal;

        for (let i = 0; i < this._weapons.GetWeaponsCount(); i++)
            this._titles.push(String(this._weapons.GetWeaponTitle(i)).toLowerCase());

        this._hud.Bind((index) => this.SelectWeapon(index), () => this.NextLevel(), () => this.Finish(true),
                       () => this._weapons.DetonateCharges());
        this._hud.BindCheats(this.CheatHandlers());

        const progress = this.LoadProgress();
        this._level = Math.max(this.startLevel, progress.level || 1);
        this.StartLevel();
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

    SaveProgress(stars)
    {
        if (typeof o2libs === "undefined" || !o2libs.Saves)
            return;

        const progress = this.LoadProgress();
        progress.level = Math.max(progress.level || 1, this._level + 1);
        progress.stars = progress.stars || {};
        progress.stars[this._level] = Math.max(progress.stars[this._level] || 0, stars);
        o2libs.Saves.Set("progress", progress);
        o2libs.Saves.Save();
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

    PlanText(stages, round)
    {
        return stages.map((stage) => Object.keys(stage).map((key) =>
        {
            let value = stage[key];
            if (key == "width")
                value = Math.min(value + round*2, 22);
            else if (key == "iron")
                value = Math.min(value + round*0.15, 0.9);

            return key + "=" + value;
        }).join(",")).join("|");
    }

    StartLevel()
    {
        const entry = this.LevelConfig(this._level);
        const seed = this._level*this.seedStep + this._seedShift;

        if (entry)
            this._castle.BuildLevel(seed, this.PlanText(entry.level.stages, entry.round));
        else
            this._castle.Generate(seed, this._level);

        this._loadout = entry ? entry.level.weapons : { cannon: 5 };
        this._stars = (entry && entry.level.stars) || this._config.stars || [this.winShare, this.twoStarsShare, this.threeStarsShare];
        this.ArmBattery();

        this._weapons.ClearProjectiles();
        this._weapons.SetInputEnabled(!this._cheats);

        this._stage = 0;
        this._castle.SetFocusStage(0);
        this.FrameStage(0);

        this._hud.HideResult();
        this._hud.SetFinishVisible(false);
        this._hud.SetHint(this._level == 1 ? this.hints.start : "");
        this._hud.SetLevel(this._level);
        this._hud.SetStage(0, this._castle.GetStagesCount());

        this._state = "play";
        this._timer = 0;
        this._chargesTimer = 0;
    }

    // Gives the battery the weapons of the level and their shots
    ArmBattery()
    {
        this._weapons.RefillAmmo();
        this._weapons.SetEndlessAmmo(this._endless);

        let first = -1;
        const available = [];
        for (let i = 0; i < this._titles.length; i++)
        {
            const shots = this._loadout[this._titles[i]];
            const has = this._allWeapons || shots !== undefined;
            this._weapons.SetWeaponAvailable(i, has);
            this._weapons.SetWeaponAmmo(i, has ? (shots !== undefined ? shots : 3) : 0);
            available.push(has);

            if (has && first < 0)
                first = i;
        }

        this._weapons.SelectWeapon(Math.max(first, 0));
        this._hud.LayoutWeapons(available);
    }

    Update(dt)
    {
        this.UpdateCheatCorner(dt);
        if (this._cheats)
            return;

        const count = this._weapons.GetWeaponsCount();
        let ammo = [];
        for (let i = 0; i < count; i++)
            ammo.push(this._weapons.GetAmmo(i));

        const stages = this._castle.GetStagesCount();
        const last = this._stage >= stages - 1;
        const share = this._castle.GetStageDestruction(this._stage);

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

    // The battery moves up to the next barrier behind the shade
    NextStage()
    {
        this._stage++;
        this._castle.ClearStagesBefore(this._stage);
        this._castle.SetFocusStage(this._stage);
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
        const share = this._stage >= last ? this._castle.GetStageDestruction(last) : 0;
        const stars = win ? Math.max(1, this._hud.CountStars(share, this._stars)) : 0;
        this._hud.ShowResult(win, stars, win ? share : this._castle.GetDestruction());

        if (win)
            this.SaveProgress(stars);
    }

    // The button of the result window: a won level leads to the next one, a lost one is replayed
    NextLevel()
    {
        if (this._state == "play")
            return;

        if (this._state == "won")
            this._level++;

        this.StartLevel();
    }

    // Moves the player back until the barrier fits the view by its width and by its height
    FrameStage(stage)
    {
        const halfWidthTan = Math.tan(this.cameraFov*0.5*Math.PI/180)*this._hud.GetAspect();

        const byWidth = this._castle.GetStageWidth(stage)*0.5*this.viewMargin/halfWidthTan;
        const byHeight = (this._castle.GetStageHeight(stage) - this.cameraHeight)/Math.tan(this.topViewAngle*Math.PI/180);
        const distance = Math.min(this.maxDistance, Math.max(this.minDistance, byWidth, byHeight));

        const front = this._castle.GetStageFront(stage);
        this.player.Get().GetTransform().SetPositionY(front - distance + this.cameraBack);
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
            const entry = this.LevelConfig(this._level);
            this._hud.SetCheatInfo("Уровень " + this._level + (entry ? " «" + entry.level.name + "»" : "") + ", этап " +
                                   (this._stage + 1) + " из " + stages + ", сид " + (this._level*this.seedStep + this._seedShift) +
                                   "\nразрушено " + Math.floor(this._castle.GetDestruction()*100) + "%, кусков " +
                                   this._castle.GetPiecesCount());
            this._hud.SetCheatCaption("endless", "Бесконечно: " + (this._endless ? "вкл" : "выкл"));
            this._hud.SetCheatCaption("all_weapons", "Все орудия: " + (this._allWeapons ? "вкл" : "выкл"));
        }
    }

    GoToLevel(level)
    {
        this._level = Math.max(1, level);
        this._seedShift = 0;
        this.ShowCheats(false);
        this.StartLevel();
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
