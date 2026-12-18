// The result of a level: the panel, the reward
GameHudResult = class GameHudResult
{
    // The price and the note of the shots on sale, the window's layout kept
    UpdateOffer(offer)
    {
        this.Init();
        const w = this._w;
        if (!offer)
            return;

        w.offerPrice.SetText(String(offer.price));
        w.offerBuy.SetTransparency(offer.affordable ? 1 : 0.55);
        this.FitText(w.offerNote, offer.note || "", 19, 14, 420, 1, true);
    }

    // share - destroyed 0..1 (coins taken in a bonus), offer - null or { shots, price, affordable, note },
    // reward - [{ icon, count, name }]
    // info - { title, text, leave, stay }; onLeave runs once "leave" is pressed
    ShowConfirm(info, onLeave)
    {
        this.Init();
        const w = this._w;
        this._onLeave = onLeave;
        this.FitText(w.confirmTitle, info.title, 40, 24, 420, 1, true);
        w.confirmText.SetText(info.text);
        w.confirmLeave.SetCaption(info.leave);
        w.confirmStay.SetCaption(info.stay);
        delete this._closing.confirm;
        this.Cancel(w.confirm);
        this._open.confirm = true;
        w.confirm.SetEnabled(true);
        this.Replay(w.confirm, "show");
        this.UpdateAreas();
    }

    AnswerConfirm(leave)
    {
        const w = this._w;
        if (!this._open.confirm)
            return;

        const onLeave = leave ? this._onLeave : null;
        this._onLeave = null;
        this._open.confirm = false;
        this._closing.confirm = true;
        w.confirm.SetState("show", false);
        this.HideLater(w.confirm, 0.24, () => { delete this._closing.confirm; }, true);
        this.UpdateAreas();
        if (onLeave)
            onLeave();
    }

    ShowResult(win, share, coins, chests, toMenu, offer, reward, bonus)
    {
        this.Init();

        const w = this._w;
        this.FitText(w.resultTitle, GameFlow.T(win ? "Победа!" : "Замок устоял"), 40, 26, 500, 1, true);
        w.crown.SetEnabled(win);
        w.resultPercent.SetText(GameFlow.T(bonus ? "Собрано монет: {0}%" : "Разрушено {0}%", Math.floor(share*100 + 0.001)));
        const fill = Math.max(0, Math.min(1, share));
        w.resultBarFill.SetEnabled(fill > 0.04);
        w.resultBarFill.GetLayout().SetOffsetMax(new Vec2(5 + Math.max(26, 430*fill), -3));
        this.SetResultCoins(0);
        w.resultChestsText.SetText(win ? GameFlow.T("из сундуков: +{0}", chests) :
                                   GameFlow.T("Сгорят при выходе: {0}", chests));
        w.rays.SetEnabled(false);
        w.confetti.SetEnabled(win);
        w.confetti.SetState("fall", win);

        // Rows from the bar down (c_result, c_defeat; concept units from the screen's top left)
        let y = 417;
        const coinsRow = win || coins > 0;
        w.resultCoins.SetEnabled(coinsRow);
        if (coinsRow)
        {
            this.PlaceIn(w.resultCoins, 120, y + 17, 480, 42);
            y += 59;
        }

        w.resultChests.SetEnabled(chests > 0);
        if (chests > 0)
        {
            this.PlaceIn(w.resultChests, 102, y, 517, 30);
            y += 32;
        }

        const rewards = reward || [];
        w.resultReward.SetEnabled(rewards.length > 0);
        if (rewards.length > 0)
        {
            this.PlaceIn(w.resultReward, 102, y + 4, 517, 56);
            this.ShowReward(rewards);
            y += 62;
        }

        w.offer.SetEnabled(!!offer);
        w.resultDivider.SetEnabled(!offer);
        if (offer)
        {
            this.PlaceIn(w.offerLabel, 200, y + 23, 320, 31);
            this.PlaceIn(w.offerDivider1, 98, y + 55, 525, 9);
            this.PlaceIn(w.offerTitle, 118, y + 78, 272, 64);
            this.PlaceIn(w.offerBuy, 420, y + 77, 180, 66);
            this.PlaceIn(w.offerNote, 110, y + 160, 500, 28);
            this.PlaceIn(w.offerDivider2, 98, y + 199, 525, 9);
            this.FitText(w.offerTitle, GameFlow.T("Ещё +{0} выстрела: добей замок!", offer.shots), 24, 16, 272, 2,
                         true);
            this.UpdateOffer(offer);
            y += 202;
        }
        else
        {
            y += 18;
            this.PlaceIn(w.resultDivider, 98, y - 3, 525, 9);
        }

        const buttonsY = y + 22;
        const panelBottom = buttonsY + 99 + 32;
        this.PlaceSides(w.panel, 67, 175, panelBottom - 175);
        this.PlaceMid(w.resultButtons, 102, buttonsY, 517, 99);
        this._resultLayout = { win: win, offersTop: win ? Math.max(726, panelBottom + 79) :
                               Math.max(822, panelBottom + 49), bottom: panelBottom };

        const next = win || toMenu;
        w.resultNext.SetEnabled(next);
        w.resultNext.SetCaption(GameFlow.T(toMenu ? "В меню" : "Дальше"));
        w.resultNext.GetLayer("star").SetEnabled(!toMenu);
        w.resultRetryWide.SetEnabled(!next);
        w.resultButtons.SetEnabled(true);
        this.FitResult(0);

        // A victory shows the crown and heralds, a defeat the castle that stood
        w.heralds.SetEnabled(win);
        this.ShowLayer(w.emblem, "image", win);
        this.ShowLayer(w.emblem, "glow", win);
        this.ShowLayer(w.emblem, "castle", !win);
        const sparkles = w.emblem.GetChildren();
        for (let i = 0; i < sparkles.length; i++)
            sparkles[i].SetEnabled(win);

        const parts = [{ widget: w.result, state: "show" }, { widget: w.emblem, state: win ? "show" : "stood" }];
        if (win)
            parts.push({ widget: w.heralds, state: "show" });

        this.OpenScreen("result", w.result, parts);

        const total = this._coinsTarget;
        this.FitCoins(w.resultTopCoinsValue, String(coins > 0 ? total - coins : total));
        this._resultRoll = coins > 0 ? { from: this._time + 0.55, coins: coins, shown: -1, base: total - coins } : null;
        this.UpdateAreas();
    }

    // "Награда:" and the bonuses stand together in the middle of the row; each pops in after the window
    ShowReward(rewards)
    {
        const w = this._w;
        const unit = 26;
        const label = GameFlow.T("Награда:");
        w.resultRewardLabel.SetText(label);
        const items = w.resultReward.GetChildren().filter((c) => String(c.GetName()).indexOf("item") == 0);
        const parts = rewards.slice(0, items.length).map((r) => ({ reward: r, text: "x" + r.count + " " + r.name }));
        const labelWidth = this.TextWidth(label, true)*unit;
        const widths = parts.map((p) => 52 + 6 + this.TextWidth(p.text, true)*unit);
        const total = labelWidth + widths.reduce((a, b) => a + b + 18, 0);
        let x = 258 - total*0.5;
        const place = (widget, left, width, half) =>
        {
            widget.GetLayout().SetOffsetMin(new Vec2(left, -half));
            widget.GetLayout().SetOffsetMax(new Vec2(left + width, half));
        };
        place(w.resultRewardLabel, x, labelWidth + 20, 22);
        x += labelWidth + 18;
        for (let i = 0; i < items.length; i++)
        {
            items[i].SetEnabled(i < parts.length);
            if (i >= parts.length)
                continue;

            place(items[i], x, widths[i], 28);
            this.Find(items[i], "icon").SetImageName(parts[i].reward.icon);
            const count = this.Find(items[i], "count");
            count.SetText(parts[i].text);
            place(count, 58, widths[i] - 58 + 20, 22);
            this.Replay(items[i], "pop");
            x += widths[i] + 18;
        }
    }

    SetResultCoins(value)
    {
        const w = this._w;
        const amount = "+" + value;
        const unit = 27;
        const w1 = this.TextWidth(GameFlow.T("Монеты:"), true)*unit, w2 = this.TextWidth(amount, true)*unit;
        const left = 240 - (w1 + 10 + w2 + 8 + 37)*0.5;
        const place = (widget, x, width, half) =>
        {
            widget.GetLayout().SetOffsetMin(new Vec2(x, -half));
            widget.GetLayout().SetOffsetMax(new Vec2(x + width, half));
        };
        w.resultCoinsValue.SetText(GameFlow.T("Монеты:"));
        w.resultCoinsAmount.SetText(amount);
        place(w.resultCoinsValue, left, w1 + 30, 21);
        place(w.resultCoinsAmount, left + w1 + 10, w2 + 30, 21);
        place(w.resultCoinsIcon, left + w1 + 10 + w2 + 8, 37, 19);
    }

    // Anchored at the middle of the panel top (it stretches with the screen); box in concept units (720 x 1290)
    PlaceIn(widget, x, y, width, height)
    {
        const layout = widget.GetLayout();
        layout.SetOffsetMin(new Vec2(x - 360, -(y - 175 + height)));
        layout.SetOffsetMax(new Vec2(x - 360 + width, -(y - 175)));
    }

    // Anchored at both sides (stretches with a wider screen, keeping the concept margin); only the height is placed
    PlaceSides(widget, margin, y, height)
    {
        const layout = widget.GetLayout();
        layout.SetOffsetMin(new Vec2(margin, 645 - y - height));
        layout.SetOffsetMax(new Vec2(-margin, 645 - y));
    }

    // Anchored at the middle of the screen
    PlaceMid(widget, x, y, width, height)
    {
        const layout = widget.GetLayout();
        layout.SetOffsetMin(new Vec2(x - 360, 645 - y - height));
        layout.SetOffsetMax(new Vec2(x - 360 + width, 645 - y));
    }

    UpdateResult()
    {
        const roll = this._resultRoll;
        if (!roll)
            return;

        const k = Math.max(0, Math.min(1, (this._time - roll.from)/0.7));
        const value = Math.round(roll.coins*k*(2 - k));
        if (value != roll.shown)
        {
            roll.shown = value;
            this.SetResultCoins(value);
            if (roll.base !== null)
                this.FitCoins(this._w.resultTopCoinsValue, String(roll.base + value));
        }

        if (k >= 1)
        {
            if (roll.base !== null)
                this.Replay(this._w.resultTopCoins, "take");
            this._resultRoll = null;
        }
    }

    HideResult()
    {
        this.Init();
        this._resultRoll = null;
        const w = this._w;
        w.resultButtons.SetEnabled(false);
        this.CloseScreen("result", w.result, [{ widget: w.result, state: "show" }]);
        this.UpdateAreas();
    }

    IsResultShown()
    {
        return this._open.result;
    }

};
