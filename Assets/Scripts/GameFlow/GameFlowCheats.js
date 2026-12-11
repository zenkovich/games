// Cheats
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
            return;
        }

        if (pressed)
            this._cornerTime = 0;

        if (this._corner.IsDown())
        {
            if (this._cornerTime >= 0)
                this._cornerTime += dt;

            if (this._cornerTime >= this.cheatHold)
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
                                   (stages - this.LeftCount()) + " из " + stages + ", сид " +
                                   (this._level*this.seedStep + this._seedShift) +
                                   "\nразрушено " + Math.floor(this._castle.GetDestruction()*100) + "%, кусков " +
                                   this._castle.GetPiecesCount() + ", монет " + (this.LoadProgress().coins || 0));
            this._hud.SetCheatCaption("endless", "Бесконечно: " + (this._endless ? "вкл" : "выкл"));
            this._hud.SetCheatCaption("all_weapons", "Все орудия: " + (this._allWeapons ? "вкл" : "выкл"));
            this._hud.SetCheatCaption("quality", this.QualityCaption());
            this._hud.SetCheatCaption("stats", "Статистика: " + this.LoadPlays().records.length);
            this._hud.SetCheatCaption("profiler",
                                      "Профайлер: " + (this._look && this._look.IsProfilerShown() ? "вкл" : "выкл"));
            this._hud.SetCheatCaption("fps", "FPS: " + (this._fpsShown ? "вкл" : "выкл"));
        }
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
            close: () => this.ShowCheats(false)
        };
    }
};
