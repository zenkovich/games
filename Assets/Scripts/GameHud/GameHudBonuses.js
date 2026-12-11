// The bonuses: their column, the shop of them, the buttons of the weapons and the offers
GameHudBonuses = class GameHudBonuses
{
    // rows - [{ kind, icon, count (-1 - free), active }]; an empty list hides the row; an empty bonus shows a plus
    SetBonuses(rows)
    {
        this.Init();
        const w = this._w;
        this._bonusRows = rows.length;
        w.bonuses.SetEnabled(rows.length > 0 && !this._bonusesHidden);
        for (const row of rows)
        {
            const item = this._bonusButtons[row.kind];
            if (!item)
                continue;

            const empty = row.count == 0;
            item.plus.SetEnabled(empty && !row.locked);
            item.count.SetEnabled(!empty && !row.locked);
            if (item.locked !== !!row.locked || item.from !== row.from)
            {
                item.locked = !!row.locked;
                item.from = row.from;
                item.lock.SetEnabled(item.locked);
                if (item.locked)
                    this.FitText(item.lockLevel, GameFlow.T("ур. {0}", row.from), 20, 13, 50, 1);
            }

            const text = row.count < 0 ? "∞" : String(row.count);
            if (text != item.text)
            {
                const more = item.text !== "" && row.count > parseInt(item.text);
                item.text = text;
                item.count.SetText(text);
                if (more)
                    this.Replay(item.count, "bump");
            }

            if (item.armed != !!row.active)
            {
                item.armed = !!row.active;
                item.active.SetEnabled(item.armed);
                if (item.armed)
                    this.Replay(item.active, "glow");
            }
        }

        this.PlaceActions();
    }

    // A weapon tutorial's hole spans the whole field, so the column steps aside
    SetBonusesHidden(hidden)
    {
        this.Init();
        if (this._bonusesHidden === hidden)
            return;

        this._bonusesHidden = hidden;
        this._w.bonuses.SetEnabled(!hidden && (this._bonusRows || 0) > 0);
        this.PlaceActions();
    }

    // The action buttons stand bottom right, left of the bonus column when it is shown
    PlaceActions()
    {
        const w = this._w;
        const shift = w.bonuses.IsEnabled() ? -w.bonuses.GetTransform().GetWidth() - 12 : 0;
        if (this._actionShift === shift)
            return;

        this._actionShift = shift;
        for (const action of [w.release, w.detonate])
        {
            const layout = action.GetLayout();
            layout.SetOffsetMin(new Vec2(-136 + shift, 250));
            layout.SetOffsetMax(new Vec2(-16 + shift, 390));
        }
    }

    // ready - the bonuses can be used now; between stages the column dims as the dock does
    SetBonusesReady(ready)
    {
        if (this._bonusesReady === ready)
            return;

        this._bonusesReady = ready;
        for (const kind in this._bonusButtons)
            this._bonusButtons[kind].button.SetTransparency(ready ? 1 : this.blockedTransparency);
    }

    // The cheat corner lies over the coins, so it forwards their tap; false - no coins shown (windows have their own)
    TapCoins()
    {
        const w = this._w;
        const plate = this._open.result ? w.resultTopCoins : this._open.menu ? w.menuCoinsPill :
                      w.battle.IsEnabled() ? w.coins : null;
        if (!plate || this._open.pause || this._open.bonusShop || this.IsCoachWaiting())
            return false;

        this.Replay(plate, "take");
        return true;
    }

    BonusButton(kind)
    {
        const item = this._bonusButtons[kind];
        return item && this._w.bonuses.IsEnabled() ? item.button : null;
    }

    // The left edge of the column of the bonuses from the middle of the HUD when it is shown, else null
    BonusColumnLeft(mx)
    {
        const w = this._w;
        return w.bonuses.IsEnabled() ? w.bonuses.GetTransform().GetWorldRect().left - mx : null;
    }

    BumpBonus(kind)
    {
        const item = this._bonusButtons[kind];
        if (item)
            this.Replay(item.button, "bump");
    }

    DockTop()
    {
        return this._w.weaponName.GetTransform().GetWorldRect().top;
    }

    // info - { title, text, art, have, coins, one: { count, price, affordable }, pack: { ..., tag } }
    ShowBonusShop(info)
    {
        this.Init();
        const w = this._w;
        this.FitText(w.shopTitle, info.title, 40, 24, 420, 1, true);
        w.shopArt.SetImageName(info.art);
        w.shopText.SetText(info.text);
        w.shopHave.SetText(info.have);
        w.shopCoinsValue.SetText(String(info.coins));
        for (const [button, offer] of [[w.shopOne, info.one], [w.shopPack, info.pack]])
        {
            button.SetCaption("x" + offer.count);
            this.Find(button, "price").SetText(String(offer.price));
            button.SetTransparency(offer.affordable ? 1 : 0.6);
        }

        w.shopPackTag.SetEnabled(!!info.pack.tag);
        const tag = w.shopPackTag.GetLayer("text");
        if (tag && tag.drawable)
            tag.drawable.text = info.pack.tag || "";

        delete this._closing.bonusShop;
        this.Cancel(w.bonusShop);
        this._open.bonusShop = true;
        w.bonusShop.SetEnabled(true);
        this.Replay(w.bonusShop, "show");
        this.UpdateAreas();
    }

    HideBonusShop()
    {
        const w = this._w;
        if (!this._open.bonusShop)
            return;

        this._open.bonusShop = false;
        this._closing.bonusShop = true;
        w.bonusShop.SetState("show", false);
        this.HideLater(w.bonusShop, 0.24, () => { delete this._closing.bonusShop; }, true);
        this.UpdateAreas();
    }

    ShopPressed(pack)
    {
        if (!this._open.bonusShop)
            return;

        if (this._handlers.bonusBuy)
            this._handlers.bonusBuy(pack);
    }

    ShowBonusShopShort()
    {
        this.Replay(this._w.shopCoins, "take");
    }

    WeaponButton(index)
    {
        const slot = this._buttons[index];
        return slot && slot.button.IsEnabled() ? slot.button : null;
    }

    OfferButton(row)
    {
        const item = (this._offerItems || [])[row];
        return item && item.widget.IsEnabled() ? item.buy : null;
    }
};
