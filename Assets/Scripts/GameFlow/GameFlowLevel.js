// A level: loading it, setting it up, playing it, the end of the battle and its rewards
GameFlowLevel = class GameFlowLevel
{
    StartLevel()
    {
        this.EndBattle();
        this._bonusQueued = null;
        this.ReloadConfigIfStale();
        this.UpdateAttributes();
        const entry = this.CurrentEntry();
        const seed = (this._mode == "test" ? 100 + this._test : this._level)*this.seedStep + this._seedShift;

        SlowReset(this._director);
        this._castle.SetBlastScale(entry && entry.level.blast !== undefined ? entry.level.blast : 1);
        this._castle.SetChainFuse(entry && entry.level.fuse !== undefined ? entry.level.fuse : -1);
        const fire = entry && entry.level.fire ? entry.level.fire : [-1, -1, -1];
        this._castle.SetFireSpread(fire[0], fire[1], fire[2]);
        // Structures of later stages stay untouched: stray shots and debris pass them by
        this._castle.SetProtectAhead(!!(entry && entry.level.protect));

        // Built a part a frame behind the loading screen; the first level of a launch at once, under the splash
        if (entry && !this._booting && typeof this._castle.BeginBuildLevel == "function")
        {
            this._loading = { entry: entry, built: false, frames: 0, worst: 0, log: [], start: Date.now(),
                              last: Date.now(), holdWorld: this._worldDrawn === false };
            this._state = "loading";
            this._paused = false;
            this._weapons.ClearProjectiles();
            this._castle.BeginBuildLevel(seed, this.PlanText(entry.level, entry.round, this.LootScale(entry)));
            this._hud.ShowLoading(true);
            if (this._look)
                this._look.SetGroundHurry(this.loadingBakeHurry);

            this.UpdateInput();
            return;
        }

        if (entry)
            this._castle.BuildLevel(seed, this.PlanText(entry.level, entry.round, this.LootScale(entry)));
        else
            this._castle.Generate(seed, this._level);

        this.SetUpLevel(entry);
        this.PlayIntro();
        if (!this._booting)
            this.ShowPendingOffer();
    }

    // The loading screen goes once the land is drawn as it will stay: props placed, ground colors baked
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

        print("Level loaded in " + seconds.toFixed(2) + " s, built in " + loading.buildTime.toFixed(2) +
              " s, covered in " + loading.covered + " ms, the longest frame " +
              loading.worst.toFixed(3) + " s" + (settled ? "" : ", the ground not settled") + ", frames ms " +
              loading.log.join(" "));
        this._loading = null;
        if (this._look)
            this._look.SetGroundHurry(1);

        this._hud.ShowLoading(false);
        this._timer = 0;
        this.PlayIntro();
        this.UpdateInput();
        this.ShowPendingOffer();
    }

    SetUpLevel(entry)
    {
        this._cannonShots = entry && entry.level.cannon !== undefined ? entry.level.cannon : 5;
        this._shotBudget = entry && entry.level.shots !== undefined ? entry.level.shots :
            this._cannonShots*((this._config.ammo || {}).budgetScale || 1);
        if (this._mode == "campaign" && !(entry && entry.bonus))
            this._shotBudget *= this.ShotsScale(this._level);
        this._stars = (entry && entry.level.stars) || this._config.stars || this.starShares;
        this._goal = (entry && entry.level.goal) || this._config.stageGoal || this.stageGoal;
        this._hardLevel = !!(entry && entry.level.wall);
        this._bonusLevel = !!(entry && entry.bonus);
        // A bonus level brings its own weapons ("arsenal": { title: shots }); its stars are for the coins
        this._arsenal = entry && entry.level.arsenal && this._mode != "test" ? entry.level.arsenal : null;
        this._coinStars = (entry && entry.level.coinStars) || this.coinStars;
        // "near" replaces fireNear and the width share; "view" forces a camera view whatever the weapon
        this._near = entry && entry.level.near !== undefined ? entry.level.near : -1;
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
        this._judgeMark = 0;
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
        const title = this._mode == "test" ? GameFlow.T("Полигон") :
            this._bonusLevel ? GameFlow.T("Бонусный уровень!") :
            this._hardLevel ? GameFlow.T("Крепкий орешек!") : GameFlow.T("Уровень {0}", this._level);
        this._hud.ShowBanner(count > 1 ? title + GameFlow.T(" · этапов: {0}", count) : title);
        this.BeginPlay();
    }

    StageInfos(entry, count)
    {
        const stages = entry && entry.level.stages ? entry.level.stages : [];
        const infos = [];
        for (let i = 0; i < count; i++)
        {
            const stage = stages[i] || {};
            if (stage.parts)
            {
                infos.push({ name: stage.name || "", number: i + 1, kind: stage.kind || "buildings",
                             fall: stage.fall || "" });
                continue;
            }

            const layout = String(this._castle.GetStageName(i)).split("+")[0];
            infos.push({ name: this.layoutNames[layout] || "Постройка", number: i + 1,
                         kind: i == count - 1 ? "keep" : "buildings", fall: "" });
        }

        return infos;
    }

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
        // The nuke is a bonus: its button arms it, it is never a regular weapon
        const arsenal = this._arsenal;
        const trial = this.LevelTrial(progress);
        for (let i = 0; i < this._titles.length; i++)
        {
            if (arsenal)
                available.push((arsenal[this._titles[i]] || 0) > 0);
            else
                available.push(this._titles[i] != "nuke" && (this._allWeapons || test ||
                               this.IsOwned(this._titles[i], progress) || (trial[this._titles[i]] || 0) > 0));
        }

        this._shotPlan = arsenal ? this._titles.map((t) => arsenal[t] || 0) : this.PlanShots(available);
        // A weapon lent for the battle where it goes on sale: tried before it is bought
        this._shotPlan = this._shotPlan.map((shots, i) => Math.max(shots, trial[this._titles[i]] || 0));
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

        // The battle starts with the weakest weapon (the first one on the test ground)
        const weakest = test ? -1 : this.WeakestWeapon();
        this._weapons.SelectWeapon(weakest >= 0 ? weakest : Math.max(first, 0));
        this._ammoTotal = this._weapons.GetTotalAmmo();
        this._hud.LayoutWeapons(available);
        this._hud.SetWeaponUpgrades(levels);
        this._lastSelected = -1;
    }

    // "trial": { title: shots } of the level, the weapons of it not owned yet; none in the proving ground or a replay
    LevelTrial(progress)
    {
        const entry = this.CurrentEntry();
        const trial = entry && entry.round == 0 && this._mode == "campaign" && !this._allWeapons ? entry.level.trial : null;
        const out = {};
        for (const title of Object.keys(trial || {}))
        {
            if (!this.IsOwned(title, progress))
                out[title] = trial[title];
        }

        this._trial = out;
        return out;
    }

    // A weapon joining after a defeat brings a share of the level's shot budget
    WeaponShots(index)
    {
        if (this._shotPlan && this._shotPlan[index] > 0)
            return this._shotPlan[index];

        const ammo = this._config.ammo || {};
        return Math.max(1, Math.round(this._shotBudget*(ammo.joinShare || 0.2)/this.ShotPower(index)));
    }

    // Shares the budget (plain-cannon shots) out: weaker weapons get more; each gets a shot while it lasts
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

        const byShare = armed.slice().sort((a, b) => (exact[b] - Math.floor(exact[b])) -
                                                     (exact[a] - Math.floor(exact[a])));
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

    // Worth of one shot in plain-cannon shots; upgrades add to it
    ShotPower(index)
    {
        const ammo = this._config.ammo || {};
        const base = (ammo.power || {})[this._titles[index]] || 1.5;
        return base*(1 + (ammo.upgradePower || 0.15)*this.UpgradeLevel(index));
    }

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

        // A tap hurries it like the camera; a second tap ends it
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

        const z = Math.max(this._castle.GetGroundHeight(x, y), move.from.z + (move.to.z - move.from.z)*e);
        this.PlacePlayer(x, y, k >= 1 ? move.to.z : z);

        if (k >= 1)
        {
            this._move = null;
            this._state = "play";
            this._timer = 0;
            this._flashLeft = this.nextFlashDelay;
            this._showTimer = this.showGap*0.5;
            this.UpdateInput();
        }
    }

    PlayCollapse(index)
    {
        if (!this._effects)
            return;

        const box = this.TargetBox(index);
        this._effects.PlayCollapse(box.x, (box.front + box.back)*0.5, box.base, box.width, box.back - box.front);
    }

    // Hour, weather and grading: the level's "grade", else by its number and ground; the chapter sets the age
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
        const entry = this.CurrentEntry();
        const terrain = entry && entry.level ? String(entry.level.terrain || "") : "";
        const rise = terrain == "pass" || terrain == "mountain" || terrain == "crag" ? this.introRiseHigh :
                     this.introRise;
        this._director.PlayFlyIn(this.introSeconds, this.introBack, rise, this.introSwing*this._introSide);
    }

    // The show of the target; after() goes on when it ends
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
        this._director.PlayShow(this.showSeconds, this.showSwing*(Math.random() < 0.5 ? -1 : 1), this.showCloser, 14,
                                this.showSlow);
        this._hud.SetCinema(true, caption);
        this._afterShow = after || null;
        this._showTimer = 0;
        this._state = "show";
        this.UpdateInput();
    }

    SelectWeapon(index)
    {
        // A tap on any weapon only lets go of the grappling hook
        if (this._weapons.IsHookActive())
        {
            this._weapons.ReleaseHook();
            return;
        }

        if (this._state == "play" && this._weapons.IsWeaponAvailable(index) &&
            (this._weapons.GetAmmo(index) > 0 || this._endless))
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
        if (!test && !this._bonusLevel)
        {
            this.CountLoss(win);
            const lent = Object.keys(this._trial || {});
            if (win && lent.length)
                this.OfferEvent("trialWin", { weapon: lent[0] });
            else
                this.OfferEvent(win ? "win" : "loss");
        }

        const progress = this.LoadProgress();
        this._hud.SetCoins(progress.coins || 0, true);
        const taken = this._bonusLevel ? (this._lootTotal > 0 ? this._chestCoins/this._lootTotal : 1) : share;
        this._hud.ShowResult(win, stars, taken, coins, this._chestCoins, test, this.ContinueOffer(progress), reward,
                             !!this._bonusLevel);
        this.PlayResult(win, coins, stars);
        this.ShowOffers();
        this.OfferTutorial(win);
    }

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

    // Charges of a first win: the level's own "bonus" ({ kind: count }), else the config rewards rule
    LevelReward(level)
    {
        const entry = this.LevelConfig(level);
        const config = this.BonusConfig();
        const open = (kind) => this.bonusKinds.indexOf(kind) >= 0 && config.from[kind] <= level;
        const own = entry && entry.round == 0 ? entry.level.bonus : null;
        if (own)
            return Object.keys(own).filter((kind) => open(kind) && own[kind] > 0)
                         .map((kind) => ({ kind: kind, count: own[kind] }));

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

    GiveReward()
    {
        const reward = this.LevelReward(this._level);
        for (const item of reward)
            this.AddBonus(item.kind, item.count);

        if (reward.length > 0)
            this.ShowBonuses();

        return reward.map((item) => ({ icon: this.bonusIcons[item.kind], count: item.count,
                                       name: GameFlow.T(this.bonusNames[item.kind]) }));
    }

    // Shells bought in the arsenal of old (no longer sold) join the weapon's shots in every battle till fired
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

    // Unfired stock shells stay in the stock - the level's own shots go first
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
};
