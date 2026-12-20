// The levels past the build's own come from the CDN in content packs (o2libs.Packs): the assets builder cut the arrays
// of Config/Levels.json by ProjectSettings.json "packs.splits" - "packParts" says which items went to which pack, an item
// not here yet is a stub { name, card, pack }, its part is the asset's part file. The start waits for the content gate,
// the packs of the next levels are asked for ahead (with the packs they need), a level not here yet waits behind the
// loading screen
GameFlowPacks = class GameFlowPacks
{
    Packs()
    {
        return typeof o2libs !== "undefined" && o2libs.Packs ? o2libs.Packs : null;
    }

    // The game reads its content once the manifest is handled (a hot patch applied) or its timeout ran out
    WhenContentReady(then)
    {
        const packs = this.Packs();
        if (!packs || packs.IsStartupDone())
        {
            then();
            return;
        }

        const since = Date.now();
        packs.WhenStartupDone(() =>
        {
            print("GameFlow: content gate " + packs.GetStartupState() + " after " + (Date.now() - since) + " ms of the scene's start");
            // A patch replaced assets this scene loaded: the application loads it again, this one does not start the game
            if (packs.IsReloadNeeded())
                return;

            then();
        });
    }

    // Puts the items of every pack that is here into the config; the rest stay stubs
    FillLevelPacks(config, asset)
    {
        if (asset)
            this._levelsAsset = asset;

        let filled = false;
        for (const [array, split] of Object.entries(config.packParts || {}))
        {
            for (const part of split.parts || [])
                filled = this.FillPart(config, array, part) || filled;
        }

        return filled;
    }

    FillPart(config, array, part)
    {
        const items = config[array] || [];
        const first = items[part.from - 1];
        if (!first || first.pack != part.pack || !this.IsPackHere(part.pack) || !this._levelsAsset)
            return false;

        let data = null;
        try
        {
            const json = this._levelsAsset.GetPartJson(part.pack);
            data = json ? JSON.parse(json) : null;
        }
        catch (error)
        {
            print("GameFlow: " + array + " of " + part.pack + " are broken: " + error);
        }

        if (!data || !Array.isArray(data.items))
            return false;

        const tweaks = array == "levels" ? this._levelTweaks || {} : {};
        for (let i = 0; i < data.items.length; i++)
        {
            const n = data.from + i;
            if (n >= 1 && n <= items.length)
                items[n - 1] = tweaks[n] ? MergePatch(data.items[i], tweaks[n]) : data.items[i];
        }

        return true;
    }

    IsPackHere(pack)
    {
        const packs = this.Packs();
        return !packs || packs.IsReady(pack);
    }

    IsEntryHere(entry)
    {
        return !entry || !entry.level || !entry.level.pack;
    }

    // The packs of this level and of the next packAhead ones are asked for at once, each with the packs it needs
    PrefetchLevels(level)
    {
        const packs = this.Packs();
        if (!packs || !this._config || !this._config.packParts)
            return;

        const asked = {};
        for (let n = Math.max(1, level); n <= level + this.packAhead; n++)
        {
            const entry = this.LevelConfig(n);
            const pack = entry && entry.level ? entry.level.pack : null;
            if (pack && !asked[pack])
            {
                asked[pack] = true;
                packs.Require(pack);
            }
        }
    }

    // The proving ground and the bonus castles show all their cards at once: their packs come when the tab opens
    RequireTabPacks(tab)
    {
        const packs = this.Packs();
        const array = { tests: "tests", bonus: "bonusCastles" }[tab];
        const split = array && this._config && this._config.packParts ? this._config.packParts[array] : null;
        if (!packs || !split)
            return;

        for (const part of split.parts || [])
            packs.Require(part.pack);
    }

    // A pack that came in (or the last pack it needed) fills its items and its cards; the level waiting for it starts
    OnPacksChanged(event, pack)
    {
        if (event != "pack" || !this._config)
            return;

        if (this.FillLevelPacks(this._config))
            this._hud.RefreshPreviews();

        const wait = this._packWait;
        if (wait && this.IsPackHere(wait.pack))
        {
            print("GameFlow: level " + this._level + " waited " + ((Date.now() - wait.since)/1000).toFixed(1) + " s for " + wait.pack);
            this._packWait = null;
            this.StartLevel();
        }
    }

    // StartLevel of a level whose pack is not here yet: the loading screen with the download until it is
    WaitLevelPack(entry)
    {
        if (this.IsEntryHere(entry))
        {
            this._packWait = null;
            return false;
        }

        const pack = entry.level.pack;
        const packs = this.Packs();
        if (!this._packWait || this._packWait.pack != pack)
            this._packWait = { pack: pack, since: Date.now(), retry: 0 };

        this._state = "waitpack";
        this._paused = false;
        if (packs)
            packs.Require(pack);

        this.ShowPackWait();
        return true;
    }

    ShowPackWait()
    {
        if (this._booting || this._hud.IsMenuShown())
            return;

        const packs = this.Packs();
        const wait = this._packWait;
        const caption = !packs || wait.offline ? GameFlow.T("Нет связи. Пробуем ещё раз…") :
                        GameFlow.T("Загружаем уровень… {0}%", Math.round(packs.GetProgress(wait.pack)*100));
        this._hud.ShowLoading(true, caption);
    }

    // A failed pack is asked for again, a manifest that did not come is asked for again, every packRetrySeconds
    UpdatePackWait(dt)
    {
        const wait = this._packWait;
        const packs = this.Packs();
        if (packs)
        {
            const state = packs.GetState(wait.pack);
            wait.look = (wait.look || 0) - dt;
            if (wait.look <= 0)
            {
                wait.look = 0.5;
                wait.offline = state == "failed" || (state == "queued" && !packs.IsChecking() && !!packs.GetStatus().error);
            }

            wait.retry += dt;
            if (wait.offline && wait.retry >= this.packRetrySeconds)
            {
                wait.retry = 0;
                if (state == "failed")
                    packs.Require(wait.pack);
                else if (!packs.IsChecking())
                    packs.CheckForUpdates(() => {});
            }
        }

        this.ShowPackWait();
    }

    // The content packs as the cheats tell them: the build's base, the patch in effect and the staged one, the gate
    PacksStatus()
    {
        const packs = this.Packs();
        if (!packs)
            return { tone: "none", title: "Пакетов нет в этой сборке", lines: ["o2libs.Packs не собран"], list: "" };

        const s = packs.GetStatus();
        const kb = (bytes) => bytes >= 1024*1024 ? (bytes/1024/1024).toFixed(1) + " МБ" : Math.max(1, Math.round(bytes/1024)) + " КБ";
        const lines = [];
        lines.push(s.environment + " · " + s.store + " · " + s.version + " (" + s.build + ") · база " +
                   (s.base ? s.base.slice(0, 8) : "—") + (s.known ? "" : ", сервису неизвестна"));
        lines.push("Патч " + (s.applied.seq > 0 ? "#" + s.applied.seq + (s.applied.hot ? " горячий" : "") +
                   (s.applied.atStart ? " (на старте)" : "") : "нет") +
                   (s.staged && !s.restartPending ? " · ждёт перезапуска #" + s.staged.seq + (s.staged.hot ? " горячий" : "") : ""));
        const starts = { manifest: "по манифесту", failed: "без манифеста", offline: "офлайн", timeout: "по таймауту",
                         "hot timeout": "горячий патч не дождались" };
        lines.push("Старт " + (s.startup.done ? (starts[s.startup.state] || s.startup.state) + " за " + s.startup.gateMs + " мс" : "ждёт") +
                   " · манифест " + (s.startup.manifestMs >= 0 ? s.startup.manifestMs + " мс" : "—") + " / " + s.startup.timeout + " с");
        lines.push("Проверка " + (s.checking ? "идёт" : s.lastCheckAgo >= 0 ? this.Ago(s.lastCheckAgo) : "не было") +
                   (s.nextCheckIn >= 0 ? " · следующая " + this.In(s.nextCheckIn) : "") + (s.error ? " · " + s.error : ""));
        if (s.restartPending)
            lines.push("Перезапуск при сворачивании: " +
                       s.restartReason.replace(/^patch (\d+)( \(hot\))?/, (all, n, hot) => "патч #" + n + (hot ? " горячий" : "")));

        const names = { ready: "скачан", embedded: "в билде", absent: "не нужен", queued: "ждёт манифест",
                        downloading: "качается", failed: "ошибка", unknown: "?" };
        const rows = s.packs.map((p) => p.name + (p.background ? " (фон)" : "") + " · " + (names[p.state] || p.state) +
                                        (p.deps && p.deps.length ? " · нужны " + p.deps.join(", ") : "") +
                                        (p.state == "downloading" ? " " + Math.round(p.progress*100) + "%" : "") +
                                        (p.size > 0 ? " · " + kb(p.size) : "") + (p.patched ? " · с патчем" : "") +
                                        (p.required ? "" : p.state == "ready" ? " · отпущен" : "") +
                                        (p.error ? " · " + p.error : ""));
        const ready = s.packs.filter((p) => p.state == "ready" || p.state == "embedded").length;

        let tone = "ok", title = "Пакеты: " + ready + " из " + s.packs.length + " на месте";
        if (!s.online)
            tone = "none", title = "Сервиса нет (нет LiveOps.json): только билд";
        else if (s.error)
            tone = "error", title = "Нет связи с сервисом пакетов";
        else if (s.restartPending)
            tone = "stale", title = "Обновление ждёт перезапуска";
        else if (s.packs.some((p) => p.state == "downloading" || p.state == "queued"))
            tone = "stale", title = "Пакеты качаются";

        return { tone: tone, title: title, lines: lines, list: rows.join("\n"), checking: s.checking };
    }
};
