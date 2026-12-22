// The quality and the heat, the config, the progress, the levels
GameFlowProgress = class GameFlowProgress
{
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

    // The player's choice as is, auto under the heat cap; a critically hot device draws low whatever was chosen
    DrawnQuality()
    {
        if (this._qualityMode == "auto")
            return Math.min(this._quality, this._heatCap);

        return this._heatCap == 0 ? 0 : this._quality;
    }

    // Serious thermal state: smaller 3D view, softer shadows, auto capped at medium; critical: low at hotFrameRate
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

    // The stepped-down quality is kept for the next start
    UpdateQuality(realDt)
    {
        // On a hot device slow frames say nothing of the quality to keep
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
            const config = this.ApplyBalance(asset ? JSON.parse(asset.GetJson()) : { levels: [] });
            this.FillLevelPacks(config, asset);
            return config;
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

    // A save from the service (a copy or an edit on the portal): a battle under way plays on, the menu shows it at once
    OnSaveReplaced()
    {
        if (this._hud.IsMenuShown())
            this.RefreshMenu();
        else
            this._hud.SetCoins(this.LoadProgress().coins || 0, true);

        // What the player owns for good may be missing in the other save
        if (this.Purchases())
            this.Purchases().Refresh();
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

    // A replay pays a share of the pay; returns the coins paid
    SaveProgress()
    {
        const progress = this.LoadProgress();
        const coins = this._config.coins || {};
        const first = (progress.level || 1) <= this._level;
        const pay = this.LevelPay(this._level)*this.BonusPay();
        const paid = Math.floor(pay*(first ? 1 : (coins.replayShare || 0.5)));

        if (!this._bonusList)
            progress.level = Math.max(progress.level || 1, this._level + 1);
        delete progress.levelStars;
        progress.coins = (progress.coins || 0) + paid;
        this.WriteProgress(progress);
        return paid;
    }

    // The coins a level pays at its first win, before its chests
    LevelPay(level)
    {
        const coins = this._config.coins || {};
        return (coins.perLevel || 15) + (coins.perLevelGrowth || 0)*level;
    }

    // A bonus castle's chests hold "loot" level pays ("lootPay" of its own) in all, by its chests' coins at scale 1
    // ("lootBase"); without them, as much more as the levels around it pay over the first bonus level
    LootScale(entry)
    {
        const bonus = this._config.bonusLevels || {};
        if (!entry || !entry.bonus || this._mode == "test")
            return 1;

        const castle = entry.level || {};
        const pays = castle.lootPay || bonus.loot || 0;
        if (castle.lootBase > 0 && pays > 0)
            return pays*this.LevelPay(this._level)/castle.lootBase;

        return bonus.lootFrom ? Math.max(1, this.LevelPay(this._level)/this.LevelPay(bonus.lootFrom)) : 1;
    }

    BonusPay()
    {
        return this._bonusLevel && this._mode != "test" ? ((this._config.bonusLevels || {}).pay || 1) : 1;
    }

    // A lost try pays a little for the share knocked down, so the shop stays in reach; returns the coins
    PayLoss(share)
    {
        const progress = this.LoadProgress();
        const coins = this._config.coins || {};
        const first = (progress.level || 1) <= this._level;
        const paid = Math.floor(this.LevelPay(this._level)*(first ? 1 : (coins.replayShare || 0.5))*
                                (coins.lossShare || 0)*share);
        if (paid <= 0)
            return 0;

        progress.coins = (progress.coins || 0) + paid;
        this.WriteProgress(progress);
        return paid;
    }

    // The chests' coins of the level in play are at stake until it is won: leaving it otherwise takes them back
    StakeCoins(progress, coins)
    {
        progress.coins = (progress.coins || 0) + coins;
        progress.stake = (progress.stake || 0) + coins;
    }

    // Coins spent come from those at stake first
    SpendCoins(progress, price)
    {
        progress.coins = (progress.coins || 0) - price;
        progress.stake = Math.max(0, (progress.stake || 0) - price);
    }

    StakeLeft()
    {
        return Math.min(this.LoadProgress().stake || 0, this.LoadProgress().coins || 0);
    }

    SecureStake()
    {
        const progress = this.LoadProgress();
        if (!progress.stake)
            return;

        progress.stake = 0;
        this.WriteProgress(progress);
    }

    // Takes back the coins at stake; returns how many
    ForfeitStake()
    {
        const progress = this.LoadProgress();
        if (!progress.stake)
            return 0;

        const lost = Math.min(progress.stake, progress.coins || 0);
        progress.coins = (progress.coins || 0) - lost;
        progress.stake = 0;
        this.WriteProgress(progress);
        this._hud.SetCoins(progress.coins, true);
        return lost;
    }

    // A level not won is left only after a yes while coins are at stake
    LeaveLevel(action)
    {
        const stake = this.StakeLeft();
        if (stake <= 0 || this._state == "won")
        {
            action();
            return;
        }

        this._hud.ShowConfirm({ title: GameFlow.T("Выйти?"),
                                text: GameFlow.T("Вы потеряете накопленные монеты: {0}. Точно выйти?", stake),
                                leave: GameFlow.T("Выйти"), stay: GameFlow.T("Остаться") },
                              () => { this.ForfeitStake(); action(); });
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

    // The cheapest shop weapon with shots left: the one in hand by default
    WeakestWeapon()
    {
        let best = -1;
        let bestPrice = 1e12;
        for (let i = 0; i < this._titles.length; i++)
        {
            // The bonus nuke is taken in hand by its button only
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

    // Landing error by upgrade level, world units; a shop weapon may have its own errors per level and a scale
    AimError(level, title)
    {
        const item = title ? (this._shop[title] || {}) : {};
        const errors = item.aimError || this.UpgradeConfig().aimError || [];
        const scale = item.aim || 1;
        return errors.length ? errors[Math.min(Math.max(level, 0), errors.length - 1)]*scale : 0;
    }

    // Levels past the config's end repeat its last ones, a bit harder each round; bonus levels cycle "bonusCastles"
    LevelConfig(level)
    {
        const levels = this._config.levels || [];
        if (levels.length == 0)
            return null;

        const bonus = this.BonusIndex(level);
        if (bonus >= 0)
        {
            const list = this._config.bonusCastles;
            return { level: list[bonus%list.length], round: 0, bonus: true,
                     preview: "bonus_" + Pad(bonus%list.length + 1) };
        }

        const regular = level - this.BonusCount(level);
        if (regular <= levels.length)
            return { level: levels[regular - 1], round: 0, preview: CardName(levels[regular - 1], regular) };

        const from = Math.min(Math.max(1, this._config.repeatFrom || 1), levels.length);
        const span = levels.length - from + 1;
        const past = regular - levels.length - 1;
        return { level: levels[from - 1 + past%span], round: 1 + Math.floor(past/span),
                 preview: CardName(levels[from - 1 + past%span], from + past%span) };
    }

    // Place among the bonus levels ("bonusLevels.at", then every "every" after the last), or -1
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
        return rule.every > 0 && level > last && (level - last)%rule.every == 0 ?
               at.length - 1 + (level - last)/rule.every : -1;
    }

    BonusCount(level)
    {
        const rule = this._config.bonusLevels;
        if (!rule || !(this._config.bonusCastles || []).length)
            return 0;

        const at = rule.at || [];
        const last = at.length > 0 ? at[at.length - 1] : 0;
        return at.filter((n) => n <= level).length +
               (rule.every > 0 && level > last ? Math.floor((level - last)/rule.every) : 0);
    }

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

    CampaignCount()
    {
        const count = (this._config.levels || []).length;
        let total = count;
        while (total - this.BonusCount(total) < count)
            total++;

        return total;
    }

    // Structures split by '|', their keys by ','; a stage's structures each get its number, the ground goes first
    PlanText(level, round, lootScale)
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
            else if (key == "loot" && lootScale && lootScale != 1)
                value = Math.max(1, Math.round(value*lootScale));

            return key + "=" + value;
        }).concat(index == 0 ? this.LevelKeys(level) : []).join(",")).join("|");
    }

    // The keys of the whole level (ground, water, woods, boulders) go with the first barrier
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

    CurrentEntry()
    {
        if (this._mode == "test")
        {
            const tests = this._config.tests || [];
            return tests.length > 0 ? { level: tests[Math.min(this._test, tests.length - 1)], round: 0 } : null;
        }

        return this.LevelConfig(this._level);
    }
};
