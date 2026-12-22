// Bonuses and the shells of the stock
GameFlowBonuses = class GameFlowBonuses
{
    // Config: { from: { kind: level }, gift, price, pack, packPrice, rewards: { from, every, cycle, count } }
    BonusConfig()
    {
        const config = (this._config && this._config.bonuses) || {};
        const from = config.from !== undefined ? config.from : { saboteur: 3, tornado: 6, nuke: 9 };
        const opens = {};
        for (const kind of this.bonusKinds)
            opens[kind] = typeof from == "object" ? from[kind] || 1 : from;

        return { from: opens, first: Math.min(...this.bonusKinds.map((kind) => opens[kind])),
                 gift: config.gift !== undefined ? config.gift : 1,
                 price: config.price || { saboteur: 200, tornado: 300, nuke: 500 }, pack: config.pack || 3,
                 packPrice: config.packPrice || { saboteur: 500, tornado: 750, nuke: 1250 },
                 rewards: config.rewards || { from: 3, every: 3, cycle: ["saboteur", "tornado", "nuke"], count: 1 } };
    }

    BonusOpen(kind, progress)
    {
        return this._mode == "test" || ((progress || this.LoadProgress()).level || 1) >= this.BonusConfig().from[kind];
    }

    BonusCharges(kind, progress)
    {
        return Math.max(0, ((progress || this.LoadProgress()).bonuses || {})[kind] || 0);
    }

    AddBonus(kind, count)
    {
        const progress = this.LoadProgress();
        progress.bonuses = progress.bonuses || {};
        progress.bonuses[kind] = Math.max(0, (progress.bonuses[kind] || 0) + count);
        this.WriteProgress(progress);
    }

    ShowBonuses()
    {
        const test = this._mode == "test";
        const progress = this.LoadProgress();
        const config = this.BonusConfig();
        const shown = test || (progress.level || 1) >= config.first ||
                      this.bonusKinds.some((kind) => this.BonusCharges(kind, progress) > 0);
        this._hud.SetBonuses(shown ? this.bonusKinds.map((kind) => ({
            kind: kind, icon: this.bonusIcons[kind], count: test ? -1 : this.BonusCharges(kind, progress),
            active: kind == "nuke" && !!this._bonusNuke, locked: !this.BonusOpen(kind, progress),
            from: config.from[kind] })) : []);
    }

    UseBonus(kind)
    {
        const test = this._mode == "test";
        if (!this.BonusOpen(kind))
        {
            this._hud.ShowToast(GameFlow.T("Откроется на уровне {0}", this.BonusConfig().from[kind]));
            this.Haptic("error");
            return;
        }

        if (!test && this.BonusCharges(kind) <= 0)
        {
            this.OpenBonusShop(kind);
            return;
        }

        // A camera flight or a falling stage is hurried like a tap on the field; the bonus acts after it
        if (!this._paused && !this.IsCoachWaiting() && this.HurryFlight())
        {
            this._bonusQueued = kind;
            this.Haptic("light");
            return;
        }

        if (this._state != "play" || this._paused || this.IsCoachWaiting() || this._taken[this._stage] ||
            this.IsFalling(this._stage))
        {
            this._hud.ShowToast(GameFlow.T("Сейчас нельзя"));
            this.Haptic("error");
            return;
        }

        if (kind == "nuke")
        {
            this.ArmNuke();
            return;
        }

        if (kind == "tornado" && this._castle.IsTornadoActive())
        {
            this._hud.ShowToast(GameFlow.T("Смерч ещё бушует"));
            return;
        }

        const used = kind == "saboteur" ? this._castle.Sabotage(this._stage) : this._castle.SummonTornado(this._stage);
        if (!used)
            return;

        if (!test)
            this.AddBonus(kind, -1);

        this.CountBonus(kind);

        this._hud.ShowToast(GameFlow.T("{0}!", GameFlow.T(this.bonusNames[kind])));
        this.Haptic("heavy");
        this.ShowBonuses();
    }

    // The charge goes with the shot; an unfired nuke comes back when the battle ends
    ArmNuke()
    {
        const index = this._titles.indexOf("nuke");
        if (index < 0)
            return;

        // The test ground and the endless cheat pay nothing, but the nuke must be in the battery to be taken in hand
        if ((this._endless || this._mode == "test") &&
            (!this._weapons.IsWeaponAvailable(index) || this._weapons.GetAmmo(index) == 0))
        {
            const had = this._weapons.IsWeaponAvailable(index);
            this._weapons.SetWeaponAvailable(index, true);
            this._weapons.SetWeaponAmmo(index, 1);
            if (!had)
                this._hud.LayoutWeapons(this._titles.map((t, i) => this._weapons.IsWeaponAvailable(i)));
        }

        if (!this._bonusNuke && !this._endless && this._mode != "test")
        {
            const had = this._weapons.IsWeaponAvailable(index);
            const ammo = had ? this._weapons.GetAmmo(index) : 0;
            this._weapons.SetWeaponAvailable(index, true);
            this._weapons.SetWeaponAmmo(index, ammo + 1);
            this._bonusNuke = { index: index, ammo: ammo + 1, had: had };
            if (!had)
                this._hud.LayoutWeapons(this._titles.map((t, i) => this._weapons.IsWeaponAvailable(i)));
        }

        this._weapons.SelectWeapon(index);
        this.Sound("confirm");
        this.Haptic("medium");
        this.ShowBonuses();
    }

    DisarmNuke()
    {
        const nuke = this._bonusNuke;
        this._bonusNuke = null;
        if (!nuke)
            return;

        const ammo = Math.max(0, this._weapons.GetAmmo(nuke.index) - 1);
        this._weapons.SetWeaponAmmo(nuke.index, ammo);
        if (!nuke.had && ammo == 0)
            this._weapons.SetWeaponAvailable(nuke.index, false);
    }

    UpdateBonuses(dt)
    {
        if (this._bonusQueued && (this._state == "won" || this._state == "lost"))
            this._bonusQueued = null;

        if (this._bonusQueued && this._state == "play" && this._falls.length == 0 && !this._paused &&
            !this.IsCoachWaiting())
        {
            const kind = this._bonusQueued;
            this._bonusQueued = null;
            this.UseBonus(kind);
        }

        if (this._bonusCoach && this._state == "play" && !this._coaching)
        {
            const kind = this._bonusCoach;
            this._bonusCoach = null;
            this.CoachBonus(kind);
        }

        const nuke = this._bonusNuke;
        if (nuke && !this._weapons.IsWeaponAvailable(nuke.index))
            this._bonusNuke = null;
        else if (nuke)
        {
            const ammo = this._weapons.GetAmmo(nuke.index);
            if (ammo < nuke.ammo)
            {
                this._bonusNuke = null;
                this.AddBonus("nuke", -1);
                this.CountBonus("nuke");
                this.ShowBonuses();

                if (this._director)
                    this._director.PlayCrane(this.nukeShow.seconds, 0, this.nukeShow.closer, this.nukeShow.rise, 0.9);

                this._nukeWatch = this.nukeShow.seconds;
            }
            else
                nuke.ammo = ammo;
        }

        if (this._nukeWatch > 0 && this._castle)
        {
            this._nukeWatch -= dt;
            if (this._castle.TakeBigBlast(500) > 0)
            {
                this._nukeWatch = 0;
                this._nukeSlowLeft = this.nukeShow.slowSeconds;
                if (this._director)
                    this._director.SetSlowMotion("nuke", this.nukeShow.slow);
            }
        }

        if (this._nukeSlowLeft > 0)
        {
            this._nukeSlowLeft -= this._director ? this._director.GetRealDelta() : dt;
            if (this._nukeSlowLeft <= 0 && this._director)
                this._director.SetSlowMotion("nuke", 1);
        }

    }

    // The purchase window of a bonus stops the battle as the pause does
    OpenBonusShop(kind)
    {
        if (this._bonusShop || this._paused || this._hud.IsMenuShown() || this._hud.IsResultShown() ||
            !this.BonusOpen(kind))
            return;

        this._bonusShop = kind;
        this._paused = true;
        if (this._director)
            this._director.SetSlowMotion("pause", 0.001);

        this._hud.ShowBonusShop(this.BonusShopInfo(kind));
        this.UpdateInput();
    }

    BonusShopInfo(kind)
    {
        const T = GameFlow.T;
        const config = this.BonusConfig();
        const progress = this.LoadProgress();
        const coins = progress.coins || 0;
        const one = config.price[kind] || 0, pack = config.packPrice[kind] || 0;
        const saving = one > 0 ? Math.round((1 - pack/(one*config.pack))*100) : 0;
        return { kind: kind, title: T(this.bonusNames[kind]), text: T(this.bonusDescriptions[kind]),
                 art: this.bonusArt[kind],
                 have: T("Сейчас у тебя: {0}", this.BonusCharges(kind, progress)), coins: coins,
                 one: { count: 1, price: one, affordable: coins >= one },
                 pack: { count: config.pack, price: pack, affordable: coins >= pack,
                         tag: saving > 0 ? T("Выгода {0}%", saving) : "" } };
    }

    // The window closes after the purchase; the bonus waits for a tap
    BuyBonus(pack)
    {
        const kind = this._bonusShop;
        if (!kind)
            return;

        const config = this.BonusConfig();
        const price = (pack ? config.packPrice[kind] : config.price[kind]) || 0;
        const count = pack ? config.pack : 1;
        const progress = this.LoadProgress();
        if ((progress.coins || 0) < price)
        {
            this._hud.ShowBonusShopShort();
            this.Haptic("error");
            this.OpenBankOver(price);
            return;
        }

        this.SpendCoins(progress, price);
        progress.bonuses = progress.bonuses || {};
        progress.bonuses[kind] = (progress.bonuses[kind] || 0) + count;
        this.WriteProgress(progress);
        this._hud.SetCoins(progress.coins, true);
        this.Sound("confirm");
        this.Sound("coins", 0.6);
        this.Haptic("success");
        this.CloseBonusShop();
        this._hud.ShowToast(GameFlow.T("+{0} · {1}", count, GameFlow.T(this.bonusNames[kind])));
        this.ShowBonuses();
        this._hud.BumpBonus(kind);
        this._bonusCoach = kind;
    }

    CoachBonus(kind)
    {
        if (!this._hud.BonusButton(kind) || this.BonusCharges(kind) <= 0)
            return;

        this.Coach({ name: "bonus_" + kind, again: true, wait: false, pad: 6,
                     text: GameFlow.T("Нажми, чтобы применить"),
                     target: () => this._hud.BonusButton(kind) });
    }

    CloseBonusShop()
    {
        if (!this._bonusShop)
            return;

        if (this._bankOver)
            this.CloseBankOver(false);

        this._bonusShop = null;
        this._paused = false;
        if (this._director)
            this._director.SetSlowMotion("pause", 1);

        this._hud.HideBonusShop();
        this.UpdateInput();
    }

    // A coin plate opens the bank: its menu tab, or over the paused battle (over a bonus's purchase window if open)
    OpenBank()
    {
        if (this._bankOver || this._hud.IsPauseShown() || !this.HasBank())
            return;

        if (this._hud.IsMenuShown())
        {
            this._tab = "bank";
            this.RefreshMenu();
            return;
        }

        const pause = !this._bonusShop;
        if (pause)
        {
            this._paused = true;
            if (this._director)
                this._director.SetSlowMotion("pause", 0.001);
        }

        this.OpenBankOver(0);
        if (this._bankOver)
            this._bankOver.pause = pause;
    }

    // menu - opened from the arsenal, the bank goes back to it; price 0 - opened by a tap on the coins, no auto-return
    OpenBankOver(price, menu)
    {
        if (this._bankOver)
            return;

        if (!this.HasBank())
        {
            this._hud.ShowToast(GameFlow.T("Мало монет"));
            return;
        }

        this._bankOver = { price: price, back: -1, menu: !!menu };
        if (!menu && this._bonusShop)
            this._hud.HideBonusShop();

        this.ShowBankOver();
        this._hud.ShowBankOver(true, !!menu);
        if (!menu)
            this.SetWorldDrawn(false);

        this.UpdateInput();
    }

    ShowBankOver()
    {
        const progress = this.LoadProgress();
        this._hud.SetCoins(progress.coins || 0, true);
        this.ShowBank(progress);
        this._hud.ShowTab("bank");
    }

    // back - the bonus purchase window comes back over the battle
    CloseBankOver(back)
    {
        const over = this._bankOver;
        if (!over)
            return;

        this._bankOver = null;
        this._bankKey = null;
        this._hud.ShowBankOver(false, over.menu);
        if (over.menu)
        {
            this.RefreshMenu();
            return;
        }

        this.SetWorldDrawn(true);
        const progress = this.LoadProgress();
        this._hud.SetCoins(progress.coins || 0, true);
        if (this._continueShort)
        {
            this._continueShort = false;
            this._hud.UpdateOffer(this.ContinueOffer(progress));
        }

        if (back && this._bonusShop)
            this._hud.ShowBonusShop(this.BonusShopInfo(this._bonusShop));

        if (over.pause)
        {
            this._paused = false;
            if (this._director)
                this._director.SetSlowMotion("pause", 1);
        }

        this.UpdateInput();
    }

    BuyBonusInMenu(kind)
    {
        const progress = this.LoadProgress();
        const config = this.BonusConfig();
        if (!this.BonusOpen(kind, progress))
            return;

        const price = config.price[kind] || 0;
        if ((progress.coins || 0) < price)
        {
            this.Haptic("error");
            this.OpenBankOver(price, true);
            return;
        }

        this.SpendCoins(progress, price);
        progress.bonuses = progress.bonuses || {};
        progress.bonuses[kind] = (progress.bonuses[kind] || 0) + 1;
        this.WriteProgress(progress);
        this.Sound("confirm");
        this.Sound("coins", 0.6);
        this.Haptic("success");
        this.RefreshMenu();
        this._hud.BumpBonusRow(kind);
    }

    BonusRow(kind, progress)
    {
        const config = this.BonusConfig();
        const price = config.price[kind] || 0;
        const locked = !this.BonusOpen(kind, progress);
        return { kind: kind, count: this.BonusCharges(kind, progress), price: price,
                 affordable: (progress.coins || 0) >= price,
                 locked: locked, lockText: locked ? GameFlow.T("Откроется\nна уровне {0}", config.from[kind]) : "" };
    }

    UpdateBankOver(realDt)
    {
        const over = this._bankOver;
        if (!over || over.back < 0)
            return;

        over.back -= realDt;
        if (over.back <= 0)
            this.CloseBankOver(true);
    }
};
