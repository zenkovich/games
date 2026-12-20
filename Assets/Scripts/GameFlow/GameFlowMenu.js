// The menu, the pause and the languages
GameFlowMenu = class GameFlowMenu
{
    OpenMenu(tab)
    {
        // A battle left for the menu is over; the one waiting from the start has not begun
        if (this._state == "intro")
            this.ClearCoach();
        else
        {
            this.ForfeitStake();
            this.EndBattle();
        }

        this._tab = tab || this._tab;
        this._paused = false;
        this._hud.ShowPause(false);
        this._hud.HideResult();
        this._hud.ShowBattle(false);
        this._hud.ShowMenu(true);
        this.Music("music_menu");
        SlowReset(this._director);
        this.SetWorldDrawn(false);
        this.RefreshMenu();
        this.UpdateInput();
    }

    CloseMenu()
    {
        this.ClearCoach();
        this._hud.ShowMenu(false);
        this._hud.ShowBattle(true);
        this.SetWorldDrawn(true);
        if (this._director && this._state == "intro")
        {
            this._timer = 0;
            this.PlayIntro();
        }

        this.UpdateInput();
    }

    BuildMenu()
    {
        const count = this.CampaignCount();
        const eras = this._config.chapters || [{ title: "Средневековье", from: 1 }];
        const chapters = [];
        for (let i = 0; i < eras.length; i++)
        {
            const first = eras[i].from;
            const last = i + 1 < eras.length ? eras[i + 1].from - 1 : count;
            const cards = [];
            for (let n = first; n <= last; n++)
            {
                const entry = this.LevelConfig(n);
                cards.push({ id: n, number: n,
                             name: entry.level.name ? GameFlow.T(entry.level.name) : GameFlow.T("Замок {0}", n),
                             preview: "UI/Cards/" + entry.preview + ".png" });
            }

            chapters.push({ title: GameFlow.T("Глава {0} · {1}", i + 1, GameFlow.T(eras[i].title)),
                            sub: GameFlow.T("Замки {0}–{1}", first, last), cards: cards });
        }

        this._hud.BuildCards("campaign", chapters);

        const tests = this._config.tests || [];
        const testCards = tests.map((t, i) => ({ id: i, number: i + 1,
                                                 name: t.name ? GameFlow.T(t.name) : GameFlow.T("Тест {0}", i + 1),
                                                 preview: "UI/Cards/test_" + Pad(i + 1) + ".png" }));
        this._hud.BuildCards("tests", [{ title: GameFlow.T("Полигон"),
                                         sub: GameFlow.T("Все орудия, бесконечные выстрелы"), cards: testCards }]);

        const bonusCards = this.BonusLevels().map((n) => ({
            id: n, number: n, name: GameFlow.T(this.LevelConfig(n).level.name),
            preview: "UI/Cards/" + this.LevelConfig(n).preview + ".png" }));
        this._hud.BuildCards("bonus", [{ title: GameFlow.T("Бонусные уровни"),
                                         sub: GameFlow.T("Каждый бонусный замок по разу"), cards: bonusCards }]);

        const T = GameFlow.T;
        this._hud.BuildArsenal(T("Бонусы"), this.bonusKinds.map((kind) => ({ kind: kind, icon: this.bonusArt[kind],
                                                                              title: T(this.bonusNames[kind]),
                                                                              info: T(this.bonusDescriptions[kind]) })),
                               T("Орудия"),
                               this.ArsenalWeapons().map((i) => ({ index: i, icon: WeaponIcon(this._titles[i]) })));
    }

    // The shop's weapons by battery index, in the order they open
    ArsenalWeapons()
    {
        const out = [];
        for (let i = 0; i < this._titles.length; i++)
        {
            if (this._shop[this._titles[i]])
                out.push(i);
        }

        const from = (i) => this._shop[this._titles[i]].from || 0;
        return out.sort((a, b) => from(a) - from(b) || a - b);
    }

    RefreshMenu()
    {
        const progress = this.LoadProgress();
        const opened = progress.level || 1;
        this._hud.SetCoins(progress.coins || 0, true);

        const cards = {};
        const count = this.CampaignCount();
        const current = Math.min(opened, count);
        for (let n = 1; n <= count; n++)
            cards[n] = { locked: n > opened, current: n == current };

        this._hud.ShowCards("campaign", cards);
        this.PrefetchLevels(current);
        this._hud.ShowCards("tests", {});
        this._hud.ShowCards("bonus", {});
        const entry = this.LevelConfig(current);
        this._hud.SetPlayLevel(GameFlow.T("Уровень {0}", current) +
                               (entry && entry.level.name ? " · " + GameFlow.T(entry.level.name) : ""));

        this._hud.ShowUpgrades(this.ArsenalWeapons().map((i) => this.ShopRow(i, progress)));
        this._hud.ShowBonusRows(this.bonusKinds.map((kind) => this.BonusRow(kind, progress)));
        this.ShowBank(progress);
        this._hud.ShowTab(this._tab, this._tab == "campaign" ? current : undefined);
        this.RequireTabPacks(this._tab);
        this.MenuTutorials();
    }

    // The menu stops the 3D camera drawing; a level loaded from it is drawn once the loading screen covers it (shaders)
    SetWorldDrawn(drawn)
    {
        this._worldDrawn = drawn;
        if (drawn && this._loading && this._loading.holdWorld)
            return;

        if (this._director)
            this._director.SetDrawn(drawn);
    }

    Pause(on)
    {
        if (on && this._loading)
            return;

        if (this._hud.IsMenuShown())
        {
            this._hud.ShowPause(on, false, this.SettingsCaptions());
            return;
        }

        this._paused = on;
        if (this._director)
            this._director.SetSlowMotion("pause", on ? 0.001 : 1);

        this._hud.ShowPause(on, true, this.SettingsCaptions());
        this.UpdateInput();
    }

    QualityCaption()
    {
        const T = GameFlow.T;
        return T("Графика: {0}", this._qualityMode == "auto" ?
            T("авто") + " (" + T(this.qualityNames[this.DrawnQuality()]) + ")" : T(this.qualityNames[this._quality]));
    }

    SettingsCaptions()
    {
        const T = GameFlow.T;
        return { quality: this.QualityCaption(),
                 language: T("Язык: {0}", this._languageNames[GameFlow._language] || GameFlow._language),
                 sound: this._sounds ? !this._sounds.IsMuted() : true,
                 music: this._sounds ? this._sounds.IsMusicOn() : true,
                 haptics: this._sounds ? this._sounds.IsHapticsOn() : true };
    }

    ToggleMusic()
    {
        if (!this._sounds)
            return;

        this._sounds.SetMusicOn(!this._sounds.IsMusicOn());
        const progress = this.LoadProgress();
        progress.music = this._sounds.IsMusicOn();
        this.WriteProgress(progress);
        this._hud.SetSettingsCaptions(this.SettingsCaptions());
    }

    ToggleSound()
    {
        if (!this._sounds)
            return;

        this._sounds.SetMuted(!this._sounds.IsMuted());
        const progress = this.LoadProgress();
        progress.muted = this._sounds.IsMuted();
        this.WriteProgress(progress);
        this._hud.SetSettingsCaptions(this.SettingsCaptions());
    }

    ToggleHaptics()
    {
        if (!this._sounds)
            return;

        this._sounds.SetHapticsOn(!this._sounds.IsHapticsOn());
        const progress = this.LoadProgress();
        progress.haptics = this._sounds.IsHapticsOn();
        this.WriteProgress(progress);
        this._hud.SetSettingsCaptions(this.SettingsCaptions());
        this.Haptic("medium");
    }

    LoadLanguages()
    {
        this._languages = ["ru"];
        this._languageNames = { ru: "Русский" };
        try
        {
            const asset = new o2.AssetRefDataAsset("Config/Localization.json").Get();
            const data = asset ? JSON.parse(asset.GetJson()) : null;
            if (data)
            {
                GameFlow._strings = data.strings || {};
                this._languages = data.languages || this._languages;
                this._languageNames = data.names || this._languageNames;
            }
        }
        catch (error)
        {
            print("GameFlow: the localization is broken: " + error);
        }
    }

    // The player's choice, else the device's if the game has it, else English
    PickLanguage()
    {
        const saved = this.LoadProgress().language;
        if (saved && this._languages.indexOf(saved) >= 0)
            return saved;

        const device = this._look ? String(this._look.GetSystemLanguage()) : "en";
        if (this._languages.indexOf(device) >= 0)
            return device;

        return this._languages.indexOf("en") >= 0 ? "en" : this._languages[0];
    }

    ShowLevelTitle()
    {
        const name = this._levelName ? " · " + GameFlow.T(this._levelName) : "";
        this._hud.SetLevel(this._mode == "test" ? GameFlow.T("Полигон") + name :
                           GameFlow.T("Уровень {0}", this._level) + name);
    }

    ApplyLanguage(language)
    {
        GameFlow._language = language;
        this._hud.Translate();
        this._hud.SetWeaponNames(this._titles.map((title) => GameFlow.T(this.names[title] || title)));
        if (this._level)
        {
            this.ShowLevelTitle();
            this.ShowStages();
        }
        this.BuildMenu();
        if (this._hud.IsMenuShown())
            this.RefreshMenu();

        this._hud.SetSettingsCaptions(this.SettingsCaptions());
    }

    CycleLanguage()
    {
        const at = this._languages.indexOf(GameFlow._language);
        const next = this._languages[(at + 1) % this._languages.length];
        const progress = this.LoadProgress();
        progress.language = next;
        this.WriteProgress(progress);
        this.ApplyLanguage(next);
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
        this._hud.SetSettingsCaptions(this.SettingsCaptions());
    }
};
