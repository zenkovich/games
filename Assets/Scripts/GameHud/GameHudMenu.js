// The menu: the screens, the cards of the levels, the arsenal, the rows of the bonuses
GameHudMenu = class GameHudMenu
{
    IsPauseShown()
    {
        return this._open.pause;
    }

    ShowMenu(visible, real)
    {
        this.Init();
        const w = this._w;
        if (visible)
            this.OpenScreen("menu", w.menu, [{ widget: w.menu, state: "show" }]);
        else
            this.CloseScreen("menu", w.menu, [{ widget: w.menu, state: "show" }], real);

        this.UpdateAreas();
    }

    // The bank alone (no tabs, a cross back to the battle); keepMenu - opened over the menu, which stays on close
    ShowBankOver(on, keepMenu)
    {
        this.Init();
        const w = this._w;
        w.menuBack.SetEnabled(on);
        w.settings.SetEnabled(!on);
        w.tabs.SetEnabled(!on);
        if (on)
            this.ShowTab("bank");

        // The result window waits hidden under the bank and comes back as it was
        if (on && !keepMenu && this._open.result)
        {
            this._resultUnderBank = true;
            w.result.SetEnabled(false);
        }
        else if (!on && this._resultUnderBank)
        {
            this._resultUnderBank = false;
            w.result.SetEnabled(true);
        }

        if (!keepMenu)
            this.ShowMenu(on, true);
    }

    IsMenuShown()
    {
        this.Init();
        return this._open.menu;
    }

    SetPlayLevel(text)
    {
        this.Init();
        this._w.menuPlayLevel.SetText(text);
    }

    // chapters - [{ title, sub, cards: [{ number, name, preview }] }]; the campaign starts with its cards (c_menu)
    BuildCards(tab, chapters)
    {
        this.Init();
        const parent = this._w[tab];
        // A rebuild (a new language) must drop the old cards, or they double the list
        this.DestroyChildren(parent);
        this._pendingPreviews[tab] = [];
        const list = { items: [], height: 0 };
        let y = this.listTop;
        for (let c = 0; c < chapters.length; c++)
        {
            if (c > 0 || tab != "campaign")
            {
                const chapter = this.Make(this._templates.chapter, parent, "chapter " + c);
                this.FitText(this.Find(chapter, "title"), chapters[c].title, 40, 20, 470, 1, true);
                this.FitText(this.Find(chapter, "sub"), chapters[c].sub || "", 20, 16, 560);
                this.PlaceTop(chapter, y, this.chapterHeight, this.sideMargin);
                y += this.chapterHeight + 14;
            }

            const cards = chapters[c].cards;
            for (let i = 0; i < cards.length; i++)
            {
                const card = this.Make(this._templates.card, parent, "card " + cards[i].id);
                this.PlaceTop(card, y, this.cardHeight, this.sideMargin);
                this.SetPreview(this.Find(card, "preview"), cards[i].preview, tab);
                this.FitText(this.Find(card, "badge/number"), String(cards[i].number), 30, 18, this.cardNumberWidth);
                if (i == 0 && c == 0)
                    this._badgeCaption = this.FitHeight(GameFlow.T("Уровень"), 11, 7, 48);
                this.Find(card, "badge/caption").SetHeight(this._badgeCaption);
                const name = this.Find(card, "name");
                const room = this.ListItemWidth() - this.cardNameInset;
                if (this.TextWidth(cards[i].name)*30 <= room)
                    this.FitText(name, cards[i].name, 30, 30, room);
                else
                    this.FitText(name, cards[i].name, 30, 17, room, 2);
                list.items.push({ widget: card, id: cards[i].id, y: y, margin: this.sideMargin,
                                  h: this.cardHeight, nameText: cards[i].name,
                                  frame: this.Find(card, "frame"), frameLocked: this.Find(card, "frame locked"),
                                  lock: this.Find(card, "lock"), padlock: this.Find(card, "padlock"),
                                  glow: this.Find(card, "glow"),
                                  name: name,
                                  badge: this.Find(card, "badge"), preview: this.Find(card, "preview"), state: "" });
                y += this.cardHeight + this.cardGap;
            }
        }

        list.height = y + (tab == "campaign" ? this.playRoom : 24);
        this._lists[tab] = list;
    }

    // UI/Cards pictures are cut out of the previews by Work/castle/levels/cut_cards.py; a card whose content pack has
    // not come shows cardPending until RefreshPreviews finds it here
    SetPreview(image, path, tab)
    {
        const packs = typeof o2libs !== "undefined" && o2libs.Packs ? o2libs.Packs : null;
        if (packs && !packs.IsAssetReady(path))
        {
            image.SetImageAsset(this.cardPending);
            this._pendingPreviews[tab].push({ image: image, path: path });
            return;
        }

        image.SetImageName(path);
    }

    RefreshPreviews()
    {
        for (const tab of Object.keys(this._pendingPreviews))
        {
            const pending = this._pendingPreviews[tab];
            this._pendingPreviews[tab] = [];
            for (const card of pending)
                this.SetPreview(card.image, card.path, tab);
        }
    }

    // bonuses - [{ kind, icon, title, info }] (template "bonus row"), weapons - [{ index, icon }]
    BuildArsenal(bonusTitle, bonuses, weaponTitle, weapons)
    {
        this.Init();
        const parent = this._w.arsenal;
        this.DestroyChildren(parent);
        const list = { items: [], height: 0, weapons: [], bonuses: {} };
        let y = 0;
        const header = (name, title) =>
        {
            const chapter = this.Make(this._templates.chapter, parent, name);
            this.FitText(this.Find(chapter, "title"), title, 40, 26, 460, 1, true);
            this.Find(chapter, "sub").SetEnabled(false);
            const half = this.DrawnWidth(title, this.FitHeight(title, 40, 26, 460, 1, true), true)*0.5 + 14;
            this.Find(chapter, "dot left").GetLayout().SetOffsetMin(new Vec2(-half - 14, -38));
            this.Find(chapter, "dot left").GetLayout().SetOffsetMax(new Vec2(-half, -24));
            this.Find(chapter, "dot right").GetLayout().SetOffsetMin(new Vec2(half, -38));
            this.Find(chapter, "dot right").GetLayout().SetOffsetMax(new Vec2(half + 14, -24));
            this.PlaceTop(chapter, y + this.listTop - 14, 72, this.sideMargin);
            list.items.push({ widget: chapter, id: name, y: y + this.listTop - 14, margin: this.sideMargin, h: 72 });
            y += this.listTop - 14 + 72;
        };

        // An o2 button swallows the press, so the list never sees a tap on it: buy buttons take their own presses
        const pressed = (button, handler) =>
        {
            button.onClick = () =>
            {
                if (this._tab != "arsenal" || !button.IsEnabled())
                    return;

                this.Replay(button, "bump");
                handler();
            };
        };

        if (bonuses.length > 0)
        {
            header("bonuses", bonusTitle);
            // One text size for all the bonuses: the longest decides
            const infoWidth = this.ListItemWidth() - 381;
            const infoHeight = Math.min(...bonuses.map((bonus) => this.FitHeight(bonus.info, 19, 13, infoWidth, 2)));
            for (const bonus of bonuses)
            {
                const row = this.Make(this._templates.bonusRow, parent, "bonus " + bonus.kind);
                this.PlaceTop(row, y, this.rowHeight, this.sideMargin);
                this.Find(row, "slot/icon").SetImageName(bonus.icon);
                this.FitText(this.Find(row, "title"), bonus.title, 34, 22, this.ListItemWidth() - 381, 1, true);
                this.FitText(this.Find(row, "info"), bonus.info, infoHeight, infoHeight, infoWidth, 2);
                const item = { widget: row, id: "bonus " + bonus.kind, y: y, margin: this.sideMargin, h: this.rowHeight,
                               buy: this.Find(row, "buy"), badge: this.Find(row, "slot/badge"),
                               locked: this.Find(row, "locked"),
                               lockText: this.Find(row, "locked/text"), icon: this.Find(row, "slot/icon") };
                pressed(item.buy, () => { if (this._handlers.bonusShop) this._handlers.bonusShop(bonus.kind); });
                list.items.push(item);
                list.bonuses[bonus.kind] = item;
                y += this.rowHeight + this.rowGap;
            }

            y += 10;
        }

        header("weapons", weaponTitle);
        for (const weapon of weapons)
        {
            const row = this.Make(this._templates.row, parent, "row " + weapon.index);
            this.PlaceTop(row, y, this.rowHeight, this.sideMargin);
            this.Find(row, "icon").SetImageName(weapon.icon);
            const item = this.ShopItem(row, weapon.index, y, this.sideMargin, this.rowHeight);
            pressed(item.buy, () => { if (this._handlers.upgrade) this._handlers.upgrade(weapon.index); });
            list.items.push(item);
            list.weapons.push(item);
            y += this.rowHeight + this.rowGap;
        }

        list.height = y + 24;
        this._lists.arsenal = list;
    }

    BumpBonusRow(kind)
    {
        const list = this._lists.arsenal;
        const item = list ? list.bonuses[kind] : null;
        if (item && item.badge.IsEnabled())
            this.Replay(item.badge, "bump");
    }

    // rows - per bonus: { kind, count, price, affordable, locked, lockText }; a locked one shows its padlock and level
    ShowBonusRows(rows)
    {
        const list = this._lists.arsenal;
        if (!list)
            return;

        for (const row of rows)
        {
            const item = list.bonuses[row.kind];
            if (!item)
                continue;

            item.buy.SetEnabled(!row.locked);
            item.buy.SetCaption(String(row.price));
            item.buy.GetLayer("coin").SetEnabled(true);
            item.buy.SetTransparency(row.affordable ? 1 : 0.6);
            item.locked.SetEnabled(!!row.locked);
            this.FitText(item.lockText, (row.lockText || "").replace("\n", " "), 20, 15, 175, 2, true);
            item.badge.SetEnabled(!row.locked && row.count > 0);
            item.badge.SetText("x" + row.count);
            item.icon.SetTransparency(row.locked ? 0.8 : 1);
            const layer = item.widget.GetLayer("locked");
            if (layer)
                layer.SetEnabled(!!row.locked);
        }
    }
};
