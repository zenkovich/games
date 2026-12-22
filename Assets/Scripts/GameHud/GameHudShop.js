// The bank and the shop of the menu: the offers, the upgrades, the tabs
GameHudShop = class GameHudShop
{
    // featured - { id, title, image, coins, items, price, oldPrice, tag } or null; packs - [{ id, image, coins, ... }]
    BuildBank(title, sub, featured, packs, restore)
    {
        this.Init();
        const parent = this._w.bank;
        this.DestroyChildren(parent);
        const list = { items: [], height: 0 };
        let y = this.listTop - 14;
        const chapter = this.Make(this._templates.chapter, parent, "chapter");
        this.FitText(this.Find(chapter, "title"), title, 40, 26, 460, 1, true);
        this.FitText(this.Find(chapter, "sub"), sub, 20, 14, 560);
        const half = this.DrawnWidth(title, this.FitHeight(title, 40, 26, 460, 1, true), true)*0.5 + 14;
        this.Find(chapter, "dot left").GetLayout().SetOffsetMin(new Vec2(-half - 14, -38));
        this.Find(chapter, "dot left").GetLayout().SetOffsetMax(new Vec2(-half, -24));
        this.Find(chapter, "dot right").GetLayout().SetOffsetMin(new Vec2(half, -38));
        this.Find(chapter, "dot right").GetLayout().SetOffsetMax(new Vec2(half + 14, -24));
        this.PlaceTop(chapter, y, 96, this.sideMargin);
        y += 96 + 34;

        const buyBy = (button, id) =>
        {
            button.onClick = () =>
            {
                if (this._tab != "bank")
                    return;

                if (this._handlers.bank)
                    this._handlers.bank(id);
            };
        };

        if (featured)
        {
            y += 40;
            const card = this.Make(this._templates.bankOffer, parent, "offer");
            this.PlaceTop(card, y, this.bankOfferHeight, this.sideMargin);
            this.Find(card, "art").SetImageName(featured.image);
            this.FitText(this.Find(card, "ribbon/title"), featured.title, 34, 20, 380, 1, true);
            this.FitText(this.Find(card, "coins"), featured.coinsText, 42, 26, this.ListItemWidth() - 364, 1, true);
            const items = this.Find(card, "items").GetChildren();
            for (let i = 0; i < items.length; i++)
            {
                items[i].SetEnabled(i < featured.items.length);
                if (i < featured.items.length)
                    items[i].SetImageName(featured.items[i]);
            }

            const buy = this.Find(card, "buy");
            this.SetPrice(buy, featured.price, this._templates.bankOffer);
            buyBy(buy, featured.id);
            const old = this.Find(card, "old");
            old.SetEnabled(!!featured.oldPrice);
            old.SetText(featured.oldPrice || "");
            const strike = this.DrawnWidth(featured.oldPrice || "", 30, true) + 8;
            this.Find(old, "strike").GetLayout().SetOffsetMin(new Vec2(-strike, -2));
            const tag = this.Find(card, "tag");
            tag.SetEnabled(!!featured.tag);
            tag.SetText(featured.tag || "");
            list.items.push({ widget: card, id: featured.id, product: featured.product, price: featured.price, y: y,
                              margin: this.sideMargin, h: this.bankOfferHeight, buy: buy,
                              template: this._templates.bankOffer });
            y += this.bankOfferHeight + 34;
        }

        for (let i = 0; i < packs.length; i++)
        {
            const pack = packs[i];
            const row = this.Make(this._templates.bankRow, parent, "pack " + i);
            this.PlaceTop(row, y, this.rowHeight, this.sideMargin);
            this.Find(row, "icon").SetImageName(pack.image);
            this.FitText(this.Find(row, "title"), pack.coinsText, 38, 24, this.ListItemWidth() - 431, 1, true);
            this.FitText(this.Find(row, "info"), pack.bonus || "", 22, 16, this.ListItemWidth() - 385, 1);
            const buy = this.Find(row, "buy");
            this.SetPrice(buy, pack.price, this._templates.bankRow);
            buyBy(buy, pack.id);
            const tag = this.Find(row, "tag");
            tag.SetEnabled(!!pack.tag);
            tag.SetText(pack.tag || "");
            list.items.push({ widget: row, id: pack.id, product: pack.product, price: pack.price, y: y,
                              margin: this.sideMargin, h: this.rowHeight, buy: buy, template: this._templates.bankRow });
            y += this.rowHeight + this.rowGap;
        }

        const link = this.Make(this._templates.bankRestore, parent, "restore");
        link.SetCaption(restore);
        this.PlaceTop(link, y + 6, this.bankRestoreHeight, this.sideMargin + 90);
        link.onClick = () =>
        {
            if (this._tab != "bank")
                return;

            if (this._handlers.bankRestore)
                this._handlers.bankRestore();
        };
        list.items.push({ widget: link, id: "restore", y: y + 6, margin: this.sideMargin + 90, h: this.bankRestoreHeight });
        y += this.bankRestoreHeight + 12;

        list.height = y + 48;
        this._lists.bank = list;
        if (this._tab == "bank")
            this._contentHeight = list.height;
    }

    // A price takes its button whole: "$4.99" in full, "1 299 000 ₫" smaller
    SetPrice(button, price, template)
    {
        const own = this.Find(template, "buy");
        const room = own.GetLayout().GetOffsetMax().x - own.GetLayout().GetOffsetMin().x - 30;
        button.GetLayer("caption").drawable.height =
            this.FitHeight(price, own.GetLayer("caption").drawable.height, 14, room, 1, true);
        button.SetCaption(price);
    }

    // The price in letters both fonts have: a store's narrow spaces become plain ones, a sign without a letter gives way
    // to the currency code
    PriceText(price, amount, currency)
    {
        const text = String(price).replace(/[\u00a0\u202f\u2009]/g, " ").replace(/[\u200e\u200f\u061c]/g, "").trim();
        for (const letter of text)
        {
            if (this._advance[letter] === undefined)
                return (amount % 1 > 0.001 ? amount.toFixed(2) : String(Math.round(amount))) + " " + currency;
        }

        return text;
    }

    // product - the one being bought: its price gives way to dots, the others wait
    SetBankBusy(product)
    {
        const list = this._lists ? this._lists.bank : null;
        for (const item of list ? list.items : [])
        {
            if (!item.product)
                continue;

            this.SetPrice(item.buy, product && item.product == product ? "…" : item.price, item.template);
            item.buy.SetTransparency(product && item.product != product ? 0.6 : 1);
        }
    }

    // Without purchases the menu has two tabs
    SetBankShown(shown)
    {
        this.Init();
        const tabs = this._w.tabs.GetChildren();
        const names = [];
        for (let i = 0; i < tabs.length; i++)
        {
            const bank = String(tabs[i].GetName()) == "bank";
            if (bank)
                tabs[i].SetEnabled(shown);

            if (shown || !bank)
                names.push(tabs[i]);
        }

        for (let i = 0; i < names.length; i++)
        {
            const layout = names[i].GetLayout();
            layout.SetAnchorMin(new Vec2(i/names.length, 0));
            layout.SetAnchorMax(new Vec2((i + 1)/names.length, 1));
        }
    }

    CreditCoins(from, to)
    {
        this.SetCoins(from, true);
        this.SetCoins(to, false);
        this.Replay(this._w.menuCoinsPill, "take");
    }

    ShopItem(row, id, y, margin, height)
    {
        const locked = this.Find(row, "locked");
        return { widget: row, id: id, y: y, margin: margin, h: height, buy: this.Find(row, "buy"),
                 max: this.Find(row, "max"), title: this.Find(row, "title"), info: this.Find(row, "info"),
                 pips: this.Find(row, "pips"), level: this.Find(row, "pips/level"), locked: locked,
                 lockText: this.Find(locked, "text"), icon: this.Find(row, "icon") };
    }

    PlaceTop(widget, y, height, margin)
    {
        const layout = widget.GetLayout();
        layout.SetAnchorMin(new Vec2(0, 1));
        layout.SetAnchorMax(new Vec2(1, 1));
        layout.SetOffsetMin(new Vec2(margin, -y - height));
        layout.SetOffsetMax(new Vec2(-margin, -y));
    }

    ListItemWidth()
    {
        const width = this.GetWidth();
        return (width > 1 ? width : 720) - this.sideMargin*2;
    }

    FitListNames()
    {
        const width = this.ListItemWidth();
        const cards = [].concat((this._lists.campaign || { items: [] }).items,
                                (this._lists.tests || { items: [] }).items);
        for (let i = 0; i < cards.length; i++)
        {
            const item = cards[i];
            const room = width - this.cardNameInset;
            if (this.TextWidth(item.nameText)*30 <= room)
                this.FitText(item.name, item.nameText, 30, 30, room);
            else
                this.FitText(item.name, item.nameText, 30, 17, room, 2);
        }

        this._namesWidth = width;
        if (this._lastRows)
            this.ShowUpgrades(this._lastRows);
    }

    // cards - by card id: { locked, current }; the current card glows (the "to battle" button starts it)
    ShowCards(tab, cards)
    {
        const list = this._lists[tab];
        if (!list)
            return;

        for (let i = 0; i < list.items.length; i++)
        {
            const item = list.items[i];
            const state = cards[item.id] || { locked: false, current: false };
            const look = state.locked ? "locked" : state.current ? "current" : "open";
            if (look != item.state)
            {
                item.state = look;
                item.lock.SetEnabled(state.locked);
                item.frame.SetEnabled(!state.locked);
                item.frameLocked.SetEnabled(state.locked);
                item.padlock.SetEnabled(state.locked);
                item.glow.SetEnabled(!!state.current);
                item.badge.SetTransparency(state.locked ? 0.6 : 1);
                item.widget.GetLayer("locked").SetEnabled(state.locked);
                item.name.SetColor(state.locked ? new Color4(128, 136, 150, 255) : new Color4(92, 56, 30, 255));
            }

        }
    }

    // rows - per weapon: { title, info, owned, level, maxLevel, price, affordable, locked, lockText }
    ShowUpgrades(rows)
    {
        const list = this._lists.arsenal;
        if (!list)
            return;

        this._lastRows = rows;
        for (let i = 0; i < list.weapons.length && i < rows.length; i++)
            this.FillShopRow(list.weapons[i], rows[i], false);
    }

    // Owned: level and next upgrade price on the green button; for sale: orange price; offer - a result offer row
    FillShopRow(item, row, offer)
    {
        if (offer)
            this.FitText(item.title, row.title, 30, 20, 250, 2, true);
        else
        {
            this.FitText(item.title, row.title, 34, 22, this.ListItemWidth() - 381, 1, true);
            item.title.SetColor(row.locked ? new Color4(128, 136, 150, 255) : new Color4(112, 72, 44, 255));
        }

        item.pips.SetEnabled(!offer && row.owned && !row.locked);
        if (item.level && !offer)
            item.level.SetText(GameFlow.T("ур. {0}", row.level + 1));

        const maxed = row.owned && row.level >= row.maxLevel;
        item.buy.SetEnabled(!row.locked);
        item.locked.SetEnabled(!!row.locked);
        this.FitText(item.lockText, (row.lockText || "").replace("\n", " "), 20, 15, 175, 2, true);
        item.buy.SetCaption(maxed ? "" : String(row.price));
        item.buy.GetLayer("coin").SetEnabled(!maxed);
        const green = item.buy.GetLayer("green");
        if (green)
            green.SetEnabled(row.owned && !maxed);
        item.max.SetEnabled(maxed);
        item.buy.SetTransparency(maxed || !row.affordable ? 0.6 : 1.0);
        if (item.icon)
            item.icon.SetTransparency(row.locked ? 0.45 : 1);

        const lockedLayer = item.widget.GetLayer("locked");
        if (lockedLayer)
            lockedLayer.SetEnabled(!!row.locked);
    }

    FitResult(offerRows)
    {
        const layout = this._resultLayout;
        if (!layout)
            return;

        const pitch = layout.win ? this.offerHeight + this.offerGap : this.offerTallHeight + this.offerGap;
        const bottom = offerRows > 0 ? layout.offersTop + 76 + offerRows*pitch - this.offerGap + 28 : layout.bottom;
        const need = Math.max(645 - 40, bottom - 645) + 8;
        const scale = Math.min(1, this.GetHeight()*0.5/need);
        this._w.result.GetTransform().SetScale2D(new Vec2(scale, scale));

        // On a tall screen the window stands in the middle under the top band: spare room goes above and below
        const half = this.GetHeight()*0.5/scale;
        const top = 23, band = 120;
        const centre = (top + bottom)*0.5;
        const wanted = 645 - centre + band*0.5;
        const lowest = 645 - bottom + half - 30;
        const highest = Math.max(0, 645 - top - half + band);
        const shift = Math.max(highest, Math.min(wanted, lowest));
        const windowLayout = this._w.resultWindow.GetLayout();
        windowLayout.SetOffsetMin(new Vec2(0, -shift));
        windowLayout.SetOffsetMax(new Vec2(0, -shift));
        return bottom;
    }

    // c_result rows are 95 units, c_defeat 147; an empty list hides them
    ShowOffers(rows)
    {
        this.Init();
        const w = this._w;
        const layout = this._resultLayout || { win: true, offersTop: 726 };
        w.offers.SetEnabled(rows.length > 0);
        const bottom = this.FitResult(rows.length);
        if (rows.length > 0)
            this.PlaceSides(w.offers, 59, layout.offersTop, bottom - layout.offersTop);

        const height = layout.win ? this.offerHeight : this.offerTallHeight;
        this._offerItems = this._offerItems || [];
        for (let i = 0; i < rows.length; i++)
        {
            if (!this._offerItems[i])
            {
                const row = this.Make(this._templates.offer, w.offersList, "offer " + i);
                const index = i;
                const item = this.ShopItem(row, i, 0, 0, height);
                item.slot = this.Find(row, "slot");
                item.buy.onClick = () =>
                {
                    if (this._closing.result !== undefined)
                        return;

                    this.Replay(item.buy, "bump");
                    if (this._handlers.offer)
                        this._handlers.offer(index);
                };
                this._offerItems[i] = item;
            }

            const item = this._offerItems[i];
            this.PlaceTop(item.widget, i*(height + this.offerGap), height, 0);
            const slot = item.slot.GetLayout();
            slot.SetOffsetMin(new Vec2(layout.win ? 0 : 10, layout.win ? -49 : -62));
            slot.SetOffsetMax(new Vec2(layout.win ? 105 : 127, layout.win ? 49 : 61));
            item.icon.SetImageName(rows[i].icon);
            this.FillShopRow(item, rows[i], true);
            const tag = this.Find(item.widget, "new");
            if (tag)
            {
                tag.SetEnabled(!rows[i].owned);
                const text = tag.GetLayer("text");
                if (text && text.drawable)
                    text.drawable.text = GameFlow.T("Новое!");
            }
            item.widget.SetEnabled(true);
        }

        for (let i = rows.length; i < this._offerItems.length; i++)
            this._offerItems[i].widget.SetEnabled(false);
    }

    // Scrolls to the item of focusId, or to the top
    ShowTab(tab, focusId)
    {
        this.Init();
        this._tab = tab;
        const w = this._w;
        w.campaign.SetEnabled(tab == "campaign");
        w.arsenal.SetEnabled(tab == "arsenal");
        w.tests.SetEnabled(tab == "tests");
        w.bonus.SetEnabled(tab == "bonus");
        w.bank.SetEnabled(tab == "bank");
        w.menuPlay.SetEnabled(tab == "campaign");
        // One header and one frame for all tabs (c_menu): switching changes only the list
        w.menuBg.SetEnabled(true);
        w.menuPaper.SetEnabled(true);
        w.menuCover.SetEnabled(false);
        w.menuPaperCap.SetEnabled(false);
        w.menuArc.SetEnabled(true);
        w.menuArcArsenal.SetEnabled(false);
        w.menuBgArsenal.SetEnabled(false);
        w.menuPaperArsenal.SetEnabled(false);

        const tabs = w.tabs.GetChildren();
        for (let i = 0; i < tabs.length; i++)
        {
            const on = String(tabs[i].GetName()) == tab;
            tabs[i].GetLayer("on").SetEnabled(on);
            tabs[i].GetLayer("caption").SetEnabled(!on);
            tabs[i].GetLayer("caption on").SetEnabled(on);
        }

        const list = this._lists[tab] || { items: [], height: 0 };
        this._contentHeight = list.height;
        this._scrollSpeed = 0;

        // The list gets its final size a few frames later: the scroll follows it until a finger moves it
        this._focus = { tab: tab, id: focusId, height: this.GetListHeight() };
        let scroll = 0;
        if (focusId !== undefined)
        {
            const item = list.items.find((it) => it.id == focusId);
            if (item)
                scroll = item.y - (this.GetListHeight() - item.h)*0.4;
        }

        this.SetScroll(Math.max(0, Math.min(Math.max(0, this._contentHeight - this.GetListHeight()), scroll)));
    }
};
