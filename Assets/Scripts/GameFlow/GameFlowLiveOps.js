// Live-ops: the remote config over the files of Config/ - the balance ("balance" over Levels.json), the offers ("offers"
// instead of Offers.json), the bank ("bank", see GameFlowShop) - and the player's attributes for the targeting
GameFlowLiveOps = class GameFlowLiveOps
{
    RemoteConfig(key)
    {
        if (typeof o2libs === "undefined" || !o2libs.RemoteConfig || this._remoteOff)
            return null;

        try
        {
            const value = o2libs.RemoteConfig.Get(key);
            return value && typeof value == "object" ? value : null;
        }
        catch (error)
        {
            print("GameFlow: remote config " + key + " is broken: " + error);
            return null;
        }
    }

    // A merge patch of the sections; "levelTweaks": { "<number in levels>": patch of that level }
    ApplyBalance(config)
    {
        const patch = this.RemoteConfig("balance");
        this._balanceInPlay = JSON.stringify(patch);
        this._levelTweaks = patch && patch.levelTweaks ? patch.levelTweaks : null;
        if (!patch)
            return config;

        const rest = Object.assign({}, patch);
        const tweaks = rest.levelTweaks;
        delete rest.levelTweaks;
        config = MergePatch(config, rest);
        if (tweaks && Array.isArray(config.levels))
        {
            for (const key of Object.keys(tweaks))
            {
                const n = parseInt(key);
                if (n >= 1 && n <= config.levels.length)
                    config.levels[n - 1] = MergePatch(config.levels[n - 1], tweaks[key]);
            }
        }

        print("GameFlow: the remote balance is on");
        return config;
    }

    // A fetched config applies from the next level: the battle in play keeps the numbers it started with
    ReloadConfigIfStale()
    {
        if (!this._configStale)
            return;

        this._configStale = false;
        this._config = this.LoadConfig();
        this._goal = this._config.stageGoal || this.stageGoal;
        this._shop = this._config.shop || {};
        this._offersConfig = null;
    }

    // Before the first read: a config of an older format comes migrated, one this build cannot read stays local
    UseMigrations()
    {
        const rc = typeof o2libs !== "undefined" ? o2libs.RemoteConfig : null;
        if (rc && rc.SetMigrations && typeof LiveOpsMigrations !== "undefined")
            rc.SetMigrations(LiveOpsMigrations);
    }

    // The remote configs as the cheats tell them: where they came from, what each player got and is it in the game yet
    RemoteStatus()
    {
        const rc = typeof o2libs !== "undefined" ? o2libs.RemoteConfig : null;
        if (!rc || !rc.GetStatus)
            return { tone: "none", title: "Remote config нет в этой сборке", lines: [], configs: [], tests: [] };

        let status = null;
        try
        {
            status = rc.GetStatus();
        }
        catch (error)
        {
            return { tone: "error", title: "Статус не читается: " + error, lines: [], configs: [], tests: [] };
        }

        const lines = [];
        const ago = (seconds) => seconds >= 0 ? this.Ago(seconds) : "никогда";
        if (status.source != "none")
            lines.push((status.live ? "Публикация №" + status.live + " · " : "") +
                       (status.fetchedAgo >= 0 ? "получена " + ago(status.fetchedAgo) : "из кэша с прошлого запуска"));

        if (status.fetching)
            lines.push("Идёт запрос к серверу…");
        else if (status.nextFetchIn >= 0)
            lines.push("Следующий запрос " + this.In(status.nextFetchIn));

        if (status.player)
            lines.push("Игрок " + status.player);

        if (status.line !== undefined && status.source != "none")
            lines.push("Версия конфигов " + (status.line || "первая"));

        if (status.environment)
            lines.push("Сервисы " + status.environment + (typeof o2libs !== "undefined" && o2libs.Build ?
                       " · версия " + o2libs.Build.GetVersion() + " (" + o2libs.Build.GetNumber() + ")" : ""));

        let tone = "ok", title = "Свежие с сервера";
        if (!status.initialized)
            tone = "none", title = "Не подключено", lines.unshift("В сборке нет LiveOps.json");
        else if (this._remoteOff)
            tone = "danger", title = "Remote выключен", lines.unshift("Игра на файлах Config/");
        else if (status.source == "none")
            tone = status.error ? "error" : "none", title = status.error ? "Нет связи" : "Ещё не получены";
        else if (status.error)
            tone = "error", title = "Из кэша: нет связи";
        else if (status.source == "stored")
            tone = "stale", title = "Из кэша, ждём сервер";

        if (status.error)
            lines.unshift("Ошибка: " + status.error + " · " + ago(status.triedAgo));

        const names = { balance: "Баланс", offers: "Офферы", bank: "Банк" };
        const by = { default: "по умолчанию", rule: "правило", launch: "запуск", experiment: "A/B", schedule: "расписание" };
        const pending = JSON.stringify(this.RemoteConfig("balance")) != this._balanceInPlay;
        const configs = [];
        for (const key of Object.keys(status.configs || {}))
        {
            const config = status.configs[key];
            const variant = config.variant || (config.docs && config.docs[0] ? "док. " + config.docs[0].slice(0, 6) : "—");
            const reason = config.by ? " · " + (by[config.by] || config.by) + (config.id ? " " + config.id : "") : "";
            let state = "в игре", stateTone = "ok";
            if (config.override)
                state = "подмена", stateTone = "override";
            else if (this._remoteOff)
                state = "выключен", stateTone = "danger";
            else if (config.problem)
                state = "не подходит", stateTone = "danger";
            else if (!names[key])
                state = "не читается", stateTone = "soft";
            else if (key == "balance" && pending)
                state = "со след. уровня", stateTone = "stale";

            const format = config.problem ? " · " + config.problem :
                           config.migrated ? " · формат " + config.format + " → " + config.reads : "";
            configs.push({ name: names[key] ? names[key] + " · " + key : key,
                           detail: variant + reason + format,
                           state: state, tone: stateTone });
        }

        const tests = [];
        const experiments = status.experiments || {};
        for (const id of Object.keys(experiments))
            tests.push({ name: id, state: String(experiments[id]) });

        return { tone: tone, title: title, lines: lines, configs: configs, tests: tests, pending: pending,
                 fetching: !!status.fetching };
    }

    // "difficulty": { shotsScale, ranges: [{ from, to, shotsScale }] } by campaign numbers; bonus levels keep theirs
    ShotsScale(level)
    {
        const difficulty = this._config.difficulty || {};
        let scale = difficulty.shotsScale || 1;
        for (const range of difficulty.ranges || [])
        {
            if (level >= (range.from || 1) && level <= (range.to || 1e9))
                scale *= range.shotsScale || 1;
        }

        return scale;
    }

    // The shots bought after a defeat: "continue" { shots, extra, times, base, perLevel, steps, round }
    ContinueConfig()
    {
        return Object.assign({ shots: 3, extra: 1, times: 2, base: 60, perLevel: 0, steps: [1, 1.5], round: 10 },
                             this._config.continue || {});
    }

    ContinuePrice()
    {
        const config = this.ContinueConfig();
        const steps = config.steps || [1];
        const step = steps[Math.min(this._offers, steps.length - 1)];
        const round = config.round || 10;
        return Math.round((config.base + config.perLevel*this._level)*step/round)*round;
    }

    OffersConfig()
    {
        if (this._offersConfig)
            return this._offersConfig;

        let config = this.RemoteConfig("offers");
        if (!config || !Array.isArray(config.offers))
        {
            try
            {
                const asset = new o2.AssetRefDataAsset("Config/Offers.json").Get();
                config = asset ? JSON.parse(asset.GetJson()) : null;
            }
            catch (error)
            {
                print("GameFlow: offers config is broken: " + error);
            }
        }

        this._offersConfig = config && Array.isArray(config.offers) ? config : { offers: [] };
        return this._offersConfig;
    }

    Now()
    {
        return Date.now()/1000;
    }

    // The offer on now, or null: { id, until } in progress.offers.active, still in time and not bought out
    ActiveOffer(progress)
    {
        progress = progress || this.LoadProgress();
        const state = progress.offers || {};
        const active = state.active;
        if (!active || active.until <= this.Now())
            return null;

        const offer = this.OffersConfig().offers.find((o) => o.id == active.id);
        if (!offer || (offer.once && (progress.bank || {})[offer.id]))
            return null;

        return Object.assign({ until: active.until }, offer);
    }

    // An event of the game: "win", "loss", "continueShort", "trialWin", "chapter"; an offer whose "when" fits it goes
    // on for its hours unless one is on already; a popup one waits for the next calm moment (see ShowPendingOffer)
    OfferEvent(event, info)
    {
        if (this._mode != "campaign" || this._bonusList || !this.HasBank())
            return;

        const progress = this.LoadProgress();
        if (this.ActiveOffer(progress))
            return;

        const config = this.OffersConfig();
        const state = progress.offers || {};
        const now = this.Now();
        const level = progress.level || 1;
        const candidates = config.offers.filter((offer) =>
        {
            const when = offer.when || {};
            if (when.event != event || (offer.once && (progress.bank || {})[offer.id]) || !this.IsOnSale(offer))
                return false;

            if (level < (when.levelFrom || 1) || level > (when.levelTo || 1e9))
                return false;

            if (when.weapon && (!info || info.weapon != when.weapon))
                return false;

            if (when.lossStreak && (state.lossStreak || 0) < when.lossStreak)
                return false;

            if (when.payer !== undefined && !!when.payer != this.IsPayer(progress))
                return false;

            const last = (state.last || {})[offer.id] || 0;
            return now - last >= (offer.cooldownHours || 0)*3600;
        }).sort((a, b) => (b.priority || 0) - (a.priority || 0));

        const offer = candidates[0];
        if (!offer)
            return;

        state.active = { id: offer.id, until: now + (offer.hours || 24)*3600 };
        state.last = state.last || {};
        state.last[offer.id] = now;
        if (offer.popup)
            state.pending = offer.id;

        progress.offers = state;
        this.WriteProgress(progress);
        this._bankKey = null;
        print("GameFlow: offer " + offer.id + " on for " + (offer.hours || 24) + " h");
    }

    // Losses in a row: a loss adds one, a win clears them
    CountLoss(win)
    {
        if (this._mode != "campaign" || this._bonusList)
            return;

        const progress = this.LoadProgress();
        const state = progress.offers || {};
        state.lossStreak = win ? 0 : (state.lossStreak || 0) + 1;
        progress.offers = state;
        this.WriteProgress(progress);
    }

    // A popup offer shows once, over the next level's start, at most every popupGap levels
    ShowPendingOffer()
    {
        const progress = this.LoadProgress();
        const state = progress.offers || {};
        if (!state.pending || this._mode != "campaign" || this._bonusList || !this.HasBank())
            return false;

        const offer = this.ActiveOffer(progress);
        const gap = this.OffersConfig().popupGap || 0;
        if (!offer || offer.id != state.pending)
        {
            delete state.pending;
            progress.offers = state;
            this.WriteProgress(progress);
            return false;
        }

        if ((progress.level || 1) - (state.popupLevel || -1e9) < gap)
            return false;

        delete state.pending;
        state.popupLevel = progress.level || 1;
        progress.offers = state;
        this.WriteProgress(progress);
        this.OpenBank();
        return true;
    }

    IsPayer(progress)
    {
        return Object.keys((progress || this.LoadProgress()).bank || {}).length > 0;
    }

    // "Ends in 5 h 12 min" for the bank's subtitle
    OfferTimeText(offer)
    {
        const left = Math.max(0, Math.round(offer.until - this.Now()));
        const hours = Math.floor(left/3600), minutes = Math.floor((left%3600)/60);
        return hours > 0 ? GameFlow.T("Предложение закончится через {0} ч {1} мин", hours, minutes) :
                           GameFlow.T("Предложение закончится через {0} мин", Math.max(1, minutes));
    }

    // Targeting of the live-ops: where the player is and what they paid
    UpdateAttributes()
    {
        if (typeof o2libs === "undefined" || !o2libs.RemoteConfig || !o2libs.RemoteConfig.SetNumberAttribute)
            return;

        const progress = this.LoadProgress();
        try
        {
            o2libs.RemoteConfig.SetNumberAttribute("level", progress.level || 1);
            o2libs.RemoteConfig.SetNumberAttribute("coins", progress.coins || 0);
            o2libs.RemoteConfig.SetNumberAttribute("purchases", Object.keys(progress.bank || {}).length);
            o2libs.RemoteConfig.SetNumberAttribute("lossStreak", (progress.offers || {}).lossStreak || 0);
        }
        catch (error)
        {
            print("GameFlow: remote config attributes: " + error);
        }
    }
};

// RFC 7386: objects merge key by key, null removes a key, anything else replaces
MergePatch = function(target, patch)
{
    if (!patch || typeof patch != "object" || Array.isArray(patch))
        return patch;

    const out = target && typeof target == "object" && !Array.isArray(target) ? Object.assign({}, target) : {};
    for (const key of Object.keys(patch))
    {
        if (patch[key] === null)
            delete out[key];
        else
            out[key] = MergePatch(out[key], patch[key]);
    }

    return out;
};
