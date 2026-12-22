// Purchases for real money: o2libs.Purchases sells the bank's packs and the offers in the store of the build; this part
// tells it the products, writes the prices and hands out what is paid
GameFlowPurchases = class GameFlowPurchases
{
    // Null where nothing can be sold: Poki allows no purchases, a production build for no store has nobody to sell
    Purchases()
    {
        const purchases = typeof o2libs !== "undefined" ? o2libs.Purchases : null;
        return purchases && purchases.IsSupported() ? purchases : null;
    }

    HasBank()
    {
        return !!this.Purchases();
    }

    HookPurchases()
    {
        this._hud.SetBankShown(this.HasBank());
        const purchases = this.Purchases();
        if (!purchases)
            return;

        // The listeners chain up in o2libs.Purchases: one for the game, whichever GameFlow is running
        if (!GameFlow._purchasesHooked)
        {
            GameFlow._purchasesHooked = true;
            purchases.OnChanged((event, id) => GameFlow.instance && GameFlow.instance.OnPurchasesChanged(event, id));
        }

        purchases.OnPurchase((purchase) => !!GameFlow.instance && GameFlow.instance.TakePurchase(purchase));
        this.SetProducts();
    }

    // Offers with the same "product" are one product of the store with different goods
    ProductOf(offer)
    {
        return offer.product || offer.id;
    }

    // A one-time offer with a weapon is the player's for good: the store gives it back on a new device
    IsForever(offer)
    {
        return !!offer.once && !offer.product && (offer.weapons || []).length > 0;
    }

    ProductOffers()
    {
        const bank = this.BankConfig();
        return [bank.featured].concat(bank.packs || [], this.OffersConfig().offers).filter((o) => o && o.id && o.price);
    }

    SetProducts()
    {
        const purchases = this.Purchases();
        if (purchases)
            purchases.SetProducts(this.ProductOffers().map((offer) => ({
                id: this.ProductOf(offer), type: this.IsForever(offer) ? "permanent" : "consumable", price: offer.price })));
    }

    // Until the store has answered nothing is known to be missing
    IsOnSale(offer)
    {
        const purchases = this.Purchases();
        return !!purchases && (!purchases.IsReady() || purchases.IsAvailable(this.ProductOf(offer)));
    }

    // { price, oldPrice } in the player's currency
    BankPrice(offer)
    {
        const purchases = this.Purchases();
        const product = this.ProductOf(offer);
        if (!purchases || !purchases.IsReady())
            return { price: "…", oldPrice: "" };

        const amount = purchases.GetPriceAmount(product);
        const price = this._hud.PriceText(purchases.GetPrice(product), amount, purchases.GetPriceCurrency(product));
        return { price: price, oldPrice: this.OldPrice(offer, price, amount) };
    }

    // The discount of the config over the store's price, written as the store writes it: "4,99 €" - "9,99 €"
    OldPrice(offer, price, amount)
    {
        const number = (text) => parseFloat(String(text || "").replace(/[^0-9.]/g, ""));
        const ratio = number(offer.oldPrice)/number(offer.price);
        const written = price.match(/\d[\d.,' ]*\d|\d/);
        if (!(ratio > 1) || !(amount > 0) || !written)
            return "";

        // Ends as the price does: 4.99 - 9.99, 499 - 999, 79000 - 158000
        const cents = written[0].match(/[.,](\d{2})$/);
        const step = cents ? 1 : Math.max(10, Math.pow(10, String(Math.floor(amount)).length - 2));
        const tail = amount % step;
        const old = Math.round((amount*ratio - tail)/step)*step + tail;

        const whole = cents ? written[0].slice(0, -3) : written[0];
        const group = (whole.match(/[^\d]/) || [cents && cents[0][0] == "." ? "," : " "])[0];
        const parts = (cents ? old.toFixed(2) : String(Math.round(old))).split(".");
        parts[0] = parts[0].replace(/\B(?=(\d{3})+(?!\d))/g, group);
        return price.replace(written[0], parts.join(cents ? cents[0][0] : ""));
    }

    BuyBank(id)
    {
        const offer = this.BankOffer(id);
        const purchases = this.Purchases();
        if (!offer || !purchases || purchases.GetBuying())
            return;

        // What the button promises goes along: the config may change before the payment comes through
        const goods = { id: offer.id, coins: offer.coins || 0, weapons: offer.weapons || [], bonuses: offer.bonuses || {} };
        if (purchases.Buy(this.ProductOf(offer), goods))
            return;

        purchases.Refresh();
        this._hud.ShowToast(GameFlow.T("Магазин недоступен, попробуй позже"));
        this.Haptic("error");
    }

    // Returns true once the goods are in the save: only then the store is told, else it brings the purchase again
    TakePurchase(purchase)
    {
        // A fresh run keeps its progress in memory
        if (this._freshRun && !this.Purchases().IsTest())
            return false;

        const goods = purchase.payload || this.ProductOffers().find((offer) => this.ProductOf(offer) == purchase.product);
        if (!goods)
        {
            print("GameFlow: nothing to give for " + purchase.product);
            return false;
        }

        const progress = this.LoadProgress();
        const before = progress.coins || 0;
        progress.bank = progress.bank || {};
        progress.owned = progress.owned || {};
        const weapons = (goods.weapons || []).filter((title) => this._shop[title] && !progress.owned[title]);
        if (purchase.restored && progress.bank[goods.id] && !weapons.length)
            return true;

        for (const title of weapons)
            progress.owned[title] = true;

        // Coins and bonuses were spent once: only what lasts comes back
        if (!purchase.restored)
        {
            progress.coins = before + (goods.coins || 0);
            progress.bonuses = progress.bonuses || {};
            for (const kind of Object.keys(goods.bonuses || {}))
                progress.bonuses[kind] = (progress.bonuses[kind] || 0) + goods.bonuses[kind];
        }

        progress.bank[goods.id] = true;
        if (progress.offers && progress.offers.active && progress.offers.active.id == goods.id)
            delete progress.offers.active;

        this.WriteProgress(progress);
        this._restored = (this._restored || 0) + (purchase.restored ? 1 : 0);
        print("GameFlow: " + (purchase.restored ? "restored " : "purchased ") + goods.id + ", coins " + before + " -> " +
              (progress.coins || 0));

        try
        {
            this.ShowPurchase(purchase, before, progress);
        }
        catch (error)
        {
            print("GameFlow: showing the purchase: " + error);
        }

        return true;
    }

    ShowPurchase(purchase, before, progress)
    {
        this._bankKey = null;
        const inBank = !!this._bankOver || this._hud.IsMenuShown();
        if (this._bankOver)
        {
            this.ShowBankOver();
            if (this._bankOver.price > 0 && progress.coins >= this._bankOver.price)
                this._bankOver.back = this.bankReturnDelay;
        }
        else if (inBank)
            this.RefreshMenu();

        if (purchase.restored)
            return;

        this.Sound("coins", 0.8);
        this.Haptic("success");
        this._hud.CreditCoins(before, progress.coins);
        if (!inBank)
            this._hud.ShowToast(GameFlow.T("Покупка получена!"));
    }

    OnPurchasesChanged(event, id)
    {
        if (event == "pending")
            this._hud.ShowToast(GameFlow.T("Оплата обрабатывается: покупка придёт сама"));
        else if (event == "failed")
        {
            this._hud.ShowToast(GameFlow.T("Покупка не прошла"));
            this.Haptic("error");
        }

        this.RefreshBank();
    }

    RefreshBank()
    {
        const purchases = this.Purchases();
        if (this._bankOver || this._hud.IsMenuShown())
            this.ShowBank(this.LoadProgress());

        this._hud.SetBankBusy(purchases ? purchases.GetBuying() : "");
        if (this._cheats)
            this.RefreshCheats();
    }

    // The App Store asks for the button; elsewhere it repeats the check of every start
    RestorePurchases()
    {
        const purchases = this.Purchases();
        if (!purchases || this._restoring)
            return;

        this._restoring = true;
        this._restored = 0;
        this._hud.ShowToast(GameFlow.T("Проверяем покупки…"));
        purchases.Restore((ok) =>
        {
            this._restoring = false;
            this._hud.ShowToast(GameFlow.T(!ok ? "Не удалось проверить покупки" :
                                           this._restored > 0 ? "Покупки восстановлены" : "Всё купленное уже здесь"));
        });
    }

    // The store as the cheats tell it: which one, what it sells, what went wrong
    PurchasesStatus()
    {
        const purchases = typeof o2libs !== "undefined" ? o2libs.Purchases : null;
        const build = typeof o2libs !== "undefined" ? o2libs.Build : null;
        const store = build ? build.GetStore() : "none";
        const res = { tone: "none", title: "Покупок нет: магазин " + store, lines: [], list: "", outcome: "", test: true,
                      choice: false };
        if (!purchases || !purchases.IsSupported())
            return res;

        const s = purchases.GetStatus();
        const names = { appstore: "App Store", googleplay: "Google Play", yandex: "Яндекс Игры", test: "Тестовый магазин" };
        const states = { none: "товары не заданы", loading: "ждём ответа", ready: "товары получены", failed: "не отвечает" };
        const sold = s.products.filter((p) => p.available).length;
        res.title = (names[s.store] || s.store) + ": " + states[s.state];
        res.tone = s.state == "failed" ? "error" : s.state != "ready" ? "stale" : s.missing.length ? "stale" : "ok";
        res.lines.push("Продаётся " + sold + " из " + s.products.length + " · выдано " + s.done +
                       (s.waiting.length ? " · не выдано " + s.waiting.join(", ") : ""));
        if (s.buying)
            res.lines.push("Идёт покупка " + s.buying);

        if (s.error)
            res.lines.push("Ошибка: " + s.error);

        if (s.events.length)
            res.lines.push("Последнее: " + s.events[s.events.length - 1]);

        res.list = s.products.map((p) => p.storeId + (p.type == "permanent" ? " (навсегда)" : "") + " · " +
                                         (p.available ? p.price : s.state == "ready" ? "НЕТ В МАГАЗИНЕ" : "—")).join("\n");
        res.outcome = purchases.GetTestOutcome();
        res.test = purchases.IsTestStoreSet();
        res.choice = store == "appstore" || store == "googleplay" || store == "yandex";
        res.restart = res.choice && res.test != purchases.IsTest();
        return res;
    }

    PurchasesCheats()
    {
        const purchases = () => typeof o2libs !== "undefined" ? o2libs.Purchases : null;
        return {
            iap_store: () =>
            {
                if (this.PurchasesStatus().choice)
                    purchases().SetTestStore(!purchases().IsTestStoreSet());

                this.RefreshCheats();
            },
            iap_outcome: () =>
            {
                const outcomes = ["success", "cancel", "fail", "pending"];
                if (purchases() && purchases().IsTest())
                    purchases().SetTestOutcome(outcomes[(outcomes.indexOf(purchases().GetTestOutcome()) + 1) % outcomes.length]);

                this.RefreshCheats();
            },
            iap_check: () =>
            {
                if (purchases())
                    purchases().Refresh();

                this.RefreshCheats();
            },
            iap_clear: () =>
            {
                if (purchases())
                    purchases().ClearTestPurchases();

                this.RefreshCheats();
            }
        };
    }
};
