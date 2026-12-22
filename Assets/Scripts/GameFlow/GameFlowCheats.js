// Cheats: a long press on the corner opens a panel of tabs - the level, the progress, the remote configs, the saves, debug
GameFlowCheats = class GameFlowCheats
{
    UpdateCheatCorner(dt)
    {
        if (!this._corner)
            return;

        // The corner lies over the battle coins and takes their presses: a short one is a tap on the coins
        const presses = this._corner.GetPressCount();
        const pressed = presses != this._cornerPresses;
        this._cornerPresses = presses;
        const released = this._corner.TakeRelease();
        if (this._cheats)
        {
            this._cornerTime = -1;
            this.UpdateCheatPanel(dt);
            return;
        }

        if (pressed)
            this._cornerTime = 0;

        if (this._corner.IsDown())
        {
            if (this._cornerTime >= 0)
                this._cornerTime += dt;

            if (this._cornerTime >= this.cheatHold && this.CheatsAllowed())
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

    // A production build has no cheats; a build without o2libs.Build (made by an older kit) keeps them
    CheatsAllowed()
    {
        return typeof o2libs === "undefined" || !o2libs.Build || o2libs.Build.IsDebug();
    }

    // The services' environment: in use now and from the next start; single when LiveOps.json has one (production)
    ServicesEnvironment()
    {
        const build = typeof o2libs !== "undefined" ? o2libs.Build : null;
        if (!build)
            return null;

        let now = build.GetEnvironment();
        try
        {
            now = o2libs.RemoteConfig.GetStatus().environment || now;
        }
        catch (error) {}

        const next = build.GetEnvironmentOverride() || build.GetBuildEnvironment();
        return { now: now, next: next, other: next == "stage" ? "production" : "stage",
                 single: now != build.GetEnvironment(), switchable: build.CanSwitchEnvironment() };
    }

    ShowCheats(visible)
    {
        const opening = visible && !this._cheats;
        this._cheats = visible;
        this._hud.ShowCheats(visible);
        this.UpdateInput();

        if (!visible)
            return;

        if (opening)
            this._hud.ShowCheatPage(this._cheatPage);

        this.RefreshCheats();
    }

    // The ages and the fetch in flight change while the panel is open: its texts follow twice a second
    UpdateCheatPanel(dt)
    {
        this._cheatRefresh = (this._cheatRefresh || 0) + dt;
        if (this._cheatRefresh < 0.5)
            return;

        this._cheatRefresh = 0;
        this.RefreshCheats();
    }

    OpenCheatPage(name)
    {
        this._cheatPage = name;
        this._hud.ShowCheatPage(name);
        this.RefreshCheats();
    }

    RefreshCheats()
    {
        const hud = this._hud;
        const on = (flag) => flag ? "on" : "off";

        const stages = this._castle.GetStagesCount();
        const entry = this.CurrentEntry();
        hud.SetCheatInfo((this._mode == "test" ? "Полигон" : "Уровень " + this._level) +
                         (entry ? " «" + entry.level.name + "»" : "") + " · сид " + (this.LevelSeed(entry) + this._seedShift) +
                         "\nэтапов взято " + (stages - this.LeftCount()) + " из " + stages + " · разрушено " +
                         Math.floor(this._castle.GetDestruction()*100) + "% · кусков " + this._castle.GetPiecesCount());

        const progress = this.LoadProgress();
        hud.SetCheatText("progress info", "Монет " + (progress.coins || 0) + " · открыт уровень " + (progress.level || 1) +
                         " · куплено орудий " + Object.keys(progress.owned || {}).filter((k) => progress.owned[k]).length);
        hud.SetCheatButton("endless", "Бесконечно: " + (this._endless ? "вкл" : "выкл"), on(this._endless));
        hud.SetCheatButton("all_weapons", "Все орудия: " + (this._allWeapons ? "вкл" : "выкл"), on(this._allWeapons));

        const profiler = !!(this._look && this._look.IsProfilerShown());
        const build = typeof o2libs !== "undefined" ? o2libs.Build : null;
        hud.SetCheatText("debug info", (build ? "Версия " + build.GetVersion() + " (" + build.GetNumber() + ") · " + build.GetConfig() + " · магазин " + build.GetStore() + "\n" : "") +
                         this.QualityCaption() + " · FPS " + (this._look ? Math.round(this._look.GetFps()) : "—"));
        hud.SetCheatButton("quality", this.QualityCaption(), "off");
        hud.SetCheatButton("profiler", "Профайлер: " + (profiler ? "вкл" : "выкл"), on(profiler));
        hud.SetCheatButton("fps", "FPS: " + (this._fpsShown ? "вкл" : "выкл"), on(this._fpsShown));
        hud.SetCheatButton("stats", "Статистика: " + this.LoadPlays().records.length, "off");

        const remote = this.RemoteStatus();
        hud.SetCheatDot("remote", remote.tone);
        hud.SetCheatText("remote state", remote.title, remote.tone);
        hud.SetCheatText("remote details", remote.lines.join("\n"));
        hud.SetCheatRows(remote.configs, remote.tests);
        hud.SetCheatButton("remote_fetch", remote.fetching ? "Запрос…" : "Обновить", remote.fetching ? "off" : "action");
        hud.SetCheatButton("remote_toggle", "Remote: " + (this._remoteOff ? "выкл" : "вкл"), this._remoteOff ? "danger" : "on");
        hud.SetCheatButton("remote_apply", "Применить сейчас", remote.pending ? "warn" : "action");
        const env = this.ServicesEnvironment();
        if (!env || env.single || !env.switchable)
            hud.SetCheatButton("remote_env", "Сервисы: " + (env ? env.now + (env.single ? " · в LiveOps.json одно" : "") : "—"),
                               "off");
        else
            hud.SetCheatButton("remote_env", env.next == env.now ? "Сервисы: " + env.now + " · сменить на " + env.other :
                               "Сервисы: " + env.next + " после перезапуска", env.next == "production" ? "warn" : "off");

        const saves = this.SavesStatus();
        hud.SetCheatDot("saves", saves.tone);
        hud.SetCheatText("saves state", saves.title, saves.tone);
        hud.SetCheatText("saves details", saves.lines.join("\n"));
        hud.SetCheatButton("saves_sync", this._savesSyncing ? "Синхронизация…" : "Синхронизировать",
                           this._savesSyncing ? "off" : "action");

        const packs = this.PacksStatus();
        hud.SetCheatDot("packs", packs.tone);
        hud.SetCheatText("packs state", packs.title, packs.tone);
        hud.SetCheatText("packs details", packs.lines.join("\n"));
        hud.SetCheatText("packs list", packs.list);
        hud.SetCheatButton("packs_check", packs.checking ? "Запрос…" : "Проверить обновления", packs.checking ? "off" : "action");
        hud.SetCheatButton("packs_clear", "Сбросить скачанное", "warn");

        const shop = this.PurchasesStatus();
        const outcomes = { success: "успех", cancel: "отмена", fail: "ошибка", pending: "ожидание" };
        hud.SetCheatDot("purchases", shop.tone);
        hud.SetCheatText("purchases state", shop.title, shop.tone);
        hud.SetCheatText("purchases details", shop.lines.join("\n"));
        hud.SetCheatText("purchases list", shop.list);
        hud.SetCheatButton("iap_store", "Магазин: " + (shop.test || !shop.choice ? "тестовый" : "настоящий") +
                           (shop.restart ? " после перезапуска" : ""), shop.choice ? "action" : "off");
        hud.SetCheatButton("iap_outcome", "Исход: " + (outcomes[shop.outcome] || "—"), shop.outcome ? "action" : "off");
        hud.SetCheatButton("iap_check", "Проверить покупки", "action");
        hud.SetCheatButton("iap_clear", "Забыть тестовые", shop.outcome ? "warn" : "off");
    }

    // The cloud save as the cheats tell it: synced, waiting to go, or never reaching the service
    SavesStatus()
    {
        const saves = typeof o2libs !== "undefined" ? o2libs.Saves : null;
        if (!saves)
            return { tone: "none", title: "Сохранения только на устройстве", lines: ["o2libs.Saves нет в этой сборке"] };

        const cloud = saves.IsCloudEnabled();
        const unsynced = saves.HasUnsyncedChanges();
        const last = this._savesSync;
        const lines = ["Игрок " + saves.GetPlayerId(), "Ревизия на сервере " + saves.GetRevision() + " · сервисы " +
                       this.BuildEnvironmentName()];
        if (last)
            lines.push("Последняя синхронизация " + this.Ago(Date.now()/1000 - last.at) + ": " + (last.ok ? "успешно" : "ошибка"));

        if (!cloud)
            return { tone: "none", title: "Облако не подключено (нет LiveOps.json)", lines: lines };

        if (last && !last.ok)
            return { tone: "error", title: "Нет связи с сервером", lines: lines };

        if (unsynced)
            return { tone: "stale", title: "Есть изменения, ещё не на сервере", lines: lines };

        return { tone: "ok", title: "Синхронизировано", lines: lines };
    }

    BuildEnvironmentName()
    {
        const build = typeof o2libs !== "undefined" ? o2libs.Build : null;
        return build ? build.GetEnvironment() : "—";
    }

    Ago(seconds)
    {
        if (seconds < 0)
            return "никогда";

        if (seconds < 60)
            return Math.round(seconds) + " с назад";

        if (seconds < 3600)
            return Math.round(seconds/60) + " мин назад";

        return Math.round(seconds/3600) + " ч назад";
    }

    In(seconds)
    {
        if (seconds < 60)
            return "через " + Math.max(0, Math.round(seconds)) + " с";

        return "через " + Math.round(seconds/60) + " мин";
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
        const remote = () => typeof o2libs !== "undefined" ? o2libs.RemoteConfig : null;
        return {
            ...this.PurchasesCheats(),
            page: (name) => this.OpenCheatPage(name),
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

                if (this.HasBank())
                    this.Purchases().ClearTestPurchases();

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
            packs_check: () =>
            {
                const packs = this.Packs();
                if (packs)
                    packs.CheckForUpdates(() => this.RefreshCheats());

                this.RefreshCheats();
            },
            packs_clear: () =>
            {
                const packs = this.Packs();
                if (packs)
                    packs.ClearDownloaded();

                this._hud.ShowToast(GameFlow.T("Скачанное сбросится при перезапуске"));
                this.RefreshCheats();
            },
            remote_fetch: () =>
            {
                const rc = remote();
                if (rc && rc.Fetch && !rc.IsFetching())
                    rc.Fetch(() => this.RefreshCheats());

                this.RefreshCheats();
            },
            // The balance in play applies from the next level: this restarts the level on what is in place now
            remote_apply: () =>
            {
                this._configStale = true;
                this.ReloadConfigIfStale();
                this._offersConfig = null;
                this._bankKey = null;
                if (this._mode == "campaign")
                    this.GoToLevel(this._level);
                else
                    this.RefreshCheats();
            },
            remote_toggle: () =>
            {
                this._remoteOff = !this._remoteOff;
                this._configStale = true;
                this._offersConfig = null;
                this._bankKey = null;
                this.RefreshCheats();
            },
            remote_clear: () =>
            {
                const rc = remote();
                if (rc && rc.ClearCache)
                {
                    rc.ClearCache();
                    rc.Fetch(() => this.RefreshCheats());
                }

                this.RefreshCheats();
            },
            // Stage or production from the next start: the remote configs and the saves of the other service
            remote_env: () =>
            {
                const env = this.ServicesEnvironment();
                if (env && env.switchable && !env.single)
                    o2libs.Build.SetEnvironmentOverride(env.other);

                this.RefreshCheats();
            },
            saves_sync: () => this.SyncSavesNow(false),
            saves_reload: () => this.SyncSavesNow(true),
            close: () => this.ShowCheats(false)
        };
    }

    // reload: the service's copy is asked for even with changes here - after an edit on the portal
    SyncSavesNow(reload)
    {
        const saves = typeof o2libs !== "undefined" ? o2libs.Saves : null;
        if (!saves || !saves.Sync || this._savesSyncing)
            return;

        if (!reload)
            saves.Save();

        this._savesSyncing = true;
        saves.Sync((ok) =>
        {
            this._savesSyncing = false;
            this._savesSync = { ok: !!ok, at: Date.now()/1000 };
            if (ok && reload)
                this.RefreshMenu();

            this.RefreshCheats();
        });
        this.RefreshCheats();
    }
};
