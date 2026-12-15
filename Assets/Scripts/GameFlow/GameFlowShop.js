// Shop and bank: bank offers come from the remote config "bank" (else Config/Bank.json); purchases are test ones
GameFlowShop = class GameFlowShop
{
    IsOwned(title, progress)
    {
        const shop = this._shop[title];
        if (!shop)
            return false;

        return !shop.price || !!((progress || this.LoadProgress()).owned || {})[title];
    }

    UpgradePrice(title, level)
    {
        const steps = this.UpgradeConfig().priceSteps || [1, 2.2, 4, 7];
        const base = (this._shop[title] || {}).upgrade || 100;
        return Math.round(base*steps[Math.min(level, steps.length - 1)]/10)*10;
    }

    // Returns false when it cannot be bought now
    Buy(index)
    {
        const title = this._titles[index];
        const shop = this._shop[title];
        const progress = this.LoadProgress();
        if (!shop)
            return false;

        const owned = this.IsOwned(title, progress);
        const level = this.UpgradeLevel(index);
        if (owned && level >= (this.UpgradeConfig().maxLevel || 4))
            return false;

        if (!owned && (shop.from || 1) > (progress.level || 1))
        {
            this._hud.ShowToast(GameFlow.T("Откроется на уровне {0}", shop.from));
            return false;
        }

        const price = owned ? this.UpgradePrice(title, level) : shop.price;
        if ((progress.coins || 0) < price)
        {
            this._hud.ShowToast(GameFlow.T("Мало монет"));
            this.Haptic("error");
            return false;
        }

        progress.coins -= price;
        if (owned)
        {
            progress.upgrades = progress.upgrades || {};
            progress.upgrades[title] = level + 1;
        }
        else
        {
            progress.owned = progress.owned || {};
            progress.owned[title] = true;
        }

        this.WriteProgress(progress);
        this._weapons.SetWeaponUpgrade(index, this.UpgradeLevel(index));
        this._weapons.SetWeaponAimError(index, this.AimError(this.UpgradeLevel(index), title));
        this._hud.SetWeaponUpgrades(this._titles.map((t, i) => this.UpgradeLevel(i)));
        this._hud.SetCoins(progress.coins, true);
        this._hud.ShowToast(owned ? GameFlow.T("Улучшено!") :
                            GameFlow.T("Новое орудие: {0}!", GameFlow.T(this.names[title] || title)));
        this.Sound("confirm");
        this.Sound("coins", 0.6);
        this.Haptic("success");
        return true;
    }

    // After a level: the cheapest next upgrade of an owned weapon and the cheapest weapon open now
    Offers()
    {
        const progress = this.LoadProgress();
        const maxLevel = this.UpgradeConfig().maxLevel || 4;
        let upgrade = null;
        let weapon = null;
        for (let i = 0; i < this._titles.length; i++)
        {
            const title = this._titles[i];
            const shop = this._shop[title];
            if (!shop)
                continue;

            if (this.IsOwned(title, progress))
            {
                const level = this.UpgradeLevel(i);
                const price = this.UpgradePrice(title, level);
                if (level < maxLevel && (!upgrade || price < upgrade.price))
                    upgrade = { index: i, price: price };
            }
            else if ((shop.from || 1) <= (progress.level || 1) && (!weapon || shop.price < weapon.price))
                weapon = { index: i, price: shop.price };
        }

        return [weapon, upgrade].filter((o) => o).map((o) => this.ShopRow(o.index, progress, true));
    }

    // short - the compact form for the offers
    ShopRow(index, progress, short)
    {
        const title = this._titles[index];
        const shop = this._shop[title] || {};
        const name = GameFlow.T(this.names[title] || title);
        const maxLevel = this.UpgradeConfig().maxLevel || 4;
        const owned = this.IsOwned(title, progress);
        const level = this.UpgradeLevel(index);
        const locked = !owned && (shop.from || 1) > (progress.level || 1);
        const price = owned ? this.UpgradePrice(title, level) : (shop.price || 0);
        if (short)
        {
            return { index: index, icon: WeaponIcon(title), owned: owned, level: level, maxLevel: maxLevel,
                     price: price, affordable: (progress.coins || 0) >= price, locked: false, lockText: "", title: name,
                     info: owned ? GameFlow.T("Сильнее: ур. {0} из {1}", level + 1, maxLevel) :
                           GameFlow.T("Новое орудие!") };
        }

        return {
            index: index, icon: WeaponIcon(title), owned: owned, level: level, maxLevel: maxLevel, price: price,
            affordable: (progress.coins || 0) >= price, locked: locked, title: name,
            info: owned && level < maxLevel ? GameFlow.T("Сильнее удар, точнее, больше выстрелов") :
                  GameFlow.T(this.descriptions[title] || ""),
            lockText: locked ? GameFlow.T("Откроется\nна уровне {0}", shop.from) : ""
        };
    }

    ShowOffers()
    {
        if (this._mode == "test")
        {
            this._offerRows = [];
            this._hud.ShowOffers([]);
            return;
        }

        this._offerRows = this.Offers();
        this._hud.ShowOffers(this._offerRows);
    }

    TakeOffer(row)
    {
        const offer = this._offerRows[row];
        if (!offer || !this.Buy(offer.index))
            return;

        if (this._coaching && this._coaching.name == "upgrade_offer")
        {
            this.EndCoach("upgrade_offer");
            this.MarkTutorial("upgrade_tab");
            this.MarkTutorial("upgrade");
        }

        if (this._state == "lost")
            this.JoinBattery(offer.index);

        this.ShowOffers();
    }

    // The shots a lost level sells to finish it, or null once its "continue" times are used
    ContinueOffer(progress)
    {
        const config = this.ContinueConfig();
        if (this._state != "lost" || this._mode == "test" || this._offers >= config.times)
            return null;

        const price = this.ContinuePrice();
        const have = progress.coins || 0;
        return { shots: config.shots + config.extra, price: price, affordable: have >= price,
                 note: have >= price ? GameFlow.T("У тебя {0} монет", have) :
                                       GameFlow.T("Не хватает монет: есть {0}", have) };
    }

    // Short of coins: the bank over the result, which comes back once the shots are affordable
    BuyShots()
    {
        if (this._state != "lost")
            return;

        const progress = this.LoadProgress();
        const price = this.ContinuePrice();
        if ((progress.coins || 0) < price)
        {
            this.Haptic("error");
            this.OfferEvent("continueShort");
            this._continueShort = true;
            this.OpenBankOver(price);
            return;
        }

        progress.coins -= price;
        this.WriteProgress(progress);
        this._offers++;
        this.PlayContinued(price);

        const cannon = this._titles.indexOf("cannon");
        let strongest = -1;
        for (let i = 0; i < this._titles.length; i++)
        {
            if (this._titles[i] != "nuke" && this._weapons.IsWeaponAvailable(i) &&
                (strongest < 0 || this.ShotPower(i) > this.ShotPower(strongest)))
                strongest = i;
        }

        const config = this.ContinueConfig();
        const given = [];
        for (let k = 0; k < config.shots; k++)
            given.push(cannon >= 0 && this._weapons.IsWeaponAvailable(cannon) ? cannon : strongest);

        for (let k = 0; k < config.extra; k++)
            given.push(strongest);
        for (const index of given)
        {
            if (index < 0)
                continue;

            this._weapons.SetWeaponAmmo(index, this._weapons.GetAmmo(index) + 1);
            this._ammoTotal++;
        }

        this._hud.HideResult();
        this._hud.SetCoins(progress.coins, true);
        this._hud.ShowToast(GameFlow.T("+{0} выстрела!", given.filter((i) => i >= 0).length));
        this._state = "play";
        this._timer = 0;
        this._chargesTimer = 0;
        const weakest = this.WeakestWeapon();
        if (weakest >= 0)
            this._weapons.SelectWeapon(weakest);

        this.UpdateInput();
    }

    NextLevel()
    {
        if (this._mode == "test")
        {
            this.OpenMenu("tests");
            return;
        }

        // From the bonus list a win leads to the next bonus level, the last back to the list
        if (this._bonusList && this._state == "won")
        {
            const next = this.BonusLevels().find((n) => n > this._level);
            if (!next)
            {
                this.OpenMenu("bonus");
                return;
            }

            this._level = next;
            this.StartLevel();
            return;
        }

        if (this._state == "won")
            this._level++;

        this.StartLevel();
    }

    BankConfig()
    {
        if (typeof o2libs !== "undefined" && o2libs.RemoteConfig)
        {
            try
            {
                const remote = o2libs.RemoteConfig.Get("bank");
                if (remote && Array.isArray(remote.packs))
                    return remote;
            }
            catch (error)
            {
                print("GameFlow: remote bank config is broken: " + error);
            }
        }

        try
        {
            const asset = new o2.AssetRefDataAsset("Config/Bank.json").Get();
            return asset ? JSON.parse(asset.GetJson()) : { packs: [] };
        }
        catch (error)
        {
            print("GameFlow: bank config is broken: " + error);
            return { packs: [] };
        }
    }

    // 12000 as the language writes it: 12,000 / 12 000 / 12.000
    FormatNumber(value)
    {
        const separator = { en: ",", ru: " ", fr: " " }[GameFlow._language] || ".";
        return String(Math.round(value)).replace(/\B(?=(\d{3})+(?!\d))/g, separator);
    }

    BankOffer(id)
    {
        const config = this.BankConfig();
        if (config.featured && config.featured.id == id)
            return config.featured;

        const offer = this.OffersConfig().offers.find((o) => o.id == id);
        if (offer)
            return offer;

        return (config.packs || []).find((pack) => pack.id == id) || null;
    }

    ShowBank(progress)
    {
        const T = GameFlow.T;
        const config = this.BankConfig();
        const bought = progress.bank || {};
        const active = this.ActiveOffer(progress);
        let featured = active || (config.featured && !(config.featured.once && bought[config.featured.id]) ?
                                  config.featured : null);
        const missing = this._bankOver ? this._bankOver.price - (progress.coins || 0) : 0;
        const sub = missing > 0 ? T("Не хватает монет: {0}", this.FormatNumber(missing)) :
                    active ? this.OfferTimeText(active) : T("Тестовые покупки: без оплаты");
        const key = JSON.stringify(config) + "|" + (featured ? 1 : 0) + "|" + GameFlow._language + "|" + sub;
        if (key == this._bankKey)
            return;

        this._bankKey = key;
        const tags = { popular: "Популярное", best: "Выгоднее всего" };
        if (featured)
        {
            // "{0}" of a title: the chapter of an era's offer, else the weapon it brings
            const weapon = (featured.weapons || [])[0];
            const arg = featured.chapter ? T(featured.chapter) : weapon ? T(this.names[weapon] || weapon) : "";
            featured = { id: featured.id, title: T(featured.title || "Особое предложение", arg),
                         image: featured.image || "UI/Bank/bank_offer.png",
                         coinsText: this.FormatNumber(featured.coins || 0), price: featured.price,
                         oldPrice: featured.oldPrice,
                         tag: featured.tag ? T(tags[featured.tag] || featured.tag) : "",
                         items: (featured.weapons || []).filter((title) => this._shop[title])
                                                        .map((title) => WeaponIcon(title))
                                                        .concat(Object.keys(featured.bonuses || {})
                                                                .filter((kind) => this.bonusIcons[kind])
                                                                .map((kind) => this.bonusIcons[kind]))
                                                        .slice(0, 4) };
        }

        const packs = (config.packs || []).map((pack) => ({
            id: pack.id, image: pack.image, coinsText: this.FormatNumber(pack.coins || 0), price: pack.price,
            bonus: pack.bonus ? T("+{0}% бонус", pack.bonus) : "",
            tag: pack.tag ? T(tags[pack.tag] || pack.tag) : "" }));
        this._hud.BuildBank(T("Банк"), sub, featured, packs);
    }

    BuyBank(id)
    {
        const offer = this.BankOffer(id);
        if (!offer)
            return;

        const progress = this.LoadProgress();
        const before = progress.coins || 0;
        progress.coins = before + (offer.coins || 0);
        progress.owned = progress.owned || {};
        for (const title of offer.weapons || [])
        {
            if (this._shop[title])
                progress.owned[title] = true;
        }

        progress.bonuses = progress.bonuses || {};
        for (const kind of Object.keys(offer.bonuses || {}))
            progress.bonuses[kind] = (progress.bonuses[kind] || 0) + offer.bonuses[kind];

        progress.bank = progress.bank || {};
        progress.bank[id] = true;
        if (progress.offers && progress.offers.active && progress.offers.active.id == id)
            delete progress.offers.active;

        this.WriteProgress(progress);
        this._bankKey = null;
        print("GameFlow: test purchase " + id + ", +" + (offer.coins || 0) + " coins");
        this.Sound("coins", 0.8);
        this.Haptic("success");
        if (this._bankOver)
        {
            this.ShowBankOver();
            if (this._bankOver.price > 0 && progress.coins >= this._bankOver.price)
                this._bankOver.back = this.bankReturnDelay;
        }
        else
            this.RefreshMenu();

        this._hud.CreditCoins(before, progress.coins);
    }
};
