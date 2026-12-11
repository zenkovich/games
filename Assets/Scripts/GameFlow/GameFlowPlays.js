// Play records, one per try, for balance analysis; the same id is rewritten on a continue or retry (the last wins)
GameFlowPlays = class GameFlowPlays
{
    // { attempts: { "mode:level": tries }, records: [...] }; in a browser localStorage, elsewhere the save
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

    // Only the local dev server takes records (a line of Work/castle/stats/plays.jsonl)
    PostPlay(record)
    {
        if (typeof fetch !== "function" || typeof location === "undefined" ||
            !/^(localhost|127\.0\.0\.1)$/.test(location.hostname))
            return;

        fetch("/stats", { method: "POST", headers: { "Content-Type": "application/json" },
                          body: JSON.stringify(record) })
            .catch(() => {});
    }

    PlaysBuild()
    {
        let hash = 5381;
        const config = JSON.stringify(this._config || {});
        for (let i = 0; i < config.length; i++)
            hash = ((hash << 5) + hash + config.charCodeAt(i)) | 0;

        const browser = typeof document !== "undefined";
        return { platform: browser ? "web" : "native", page: browser ? String(document.lastModified) : "",
                 levels: (hash >>> 0).toString(16),
                 screen: Math.round(this._hud.GetWidth()) + "x" + Math.round(this._hud.GetHeight()) };
    }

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

    // Every frame of the battle; the time played counts battle frames only, not pauses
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

    // A battle left before a win or a loss is a quit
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

    // A lost try stays at hand for a continue or a retry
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

    // Cheat: a file and the clipboard in a browser, the log elsewhere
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
                link.download = "castlecrush2-plays-" +
                                new Date().toISOString().slice(0, 19).replace(/[:T]/g, "-") + ".json";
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
};
