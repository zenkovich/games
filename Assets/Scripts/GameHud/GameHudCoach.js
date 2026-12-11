// The tutorial coach: a dimmed screen with a hole over the target and a bubble; without step.wait the hole passes taps
GameHudCoach = class GameHudCoach
{
    ShowCoach(step, onDone)
    {
        this.Init();
        const w = this._w;
        const T = GameFlow.T;
        this._coach = { step: step, done: onDone, shown: this._time, hole: undefined, textHeight: 0 };
        w.coach.SetEnabled(true);
        w.coachIcon.SetEnabled(!!step.icon);
        if (step.icon)
            w.coachIcon.SetImageName(step.icon);

        w.coachTitle.SetEnabled(!!step.title);
        w.coachText.SetText(step.text || "");
        w.coachNext.SetEnabled(!!step.wait);
        w.coachNext.SetText(T("Нажми, чтобы продолжить"));
        this.SetBonusesHidden(!!step.hideBonuses);
        this.PlaceCoach();
        this.Replay(w.coach, "show");
        this.UpdateAreas();
    }

    HideCoach()
    {
        if (!this._w || !this._coach)
            return;

        this._coach = null;
        this._w.coach.SetEnabled(false);
        this.SetBonusesHidden(false);
        this.UpdateAreas();
    }

    IsCoachWaiting()
    {
        return !!(this._coach && !this._coach.step.free);
    }

    CoachTapped(inHole)
    {
        const coach = this._coach;
        if (!coach || this._time - coach.shown < 0.4)
            return;

        if (!coach.step.wait)
        {
            if (!inHole)
                this.Replay(this._w.coachBubble, "bump");

            return;
        }

        this.HideCoach();
        if (coach.done)
            coach.done();
    }

    SetCoachBox(widget, left, bottom, right, top)
    {
        const layout = widget.GetLayout();
        layout.SetOffsetMin(new Vec2(left, bottom));
        layout.SetOffsetMax(new Vec2(right, top));
    }

    // { left, bottom, right, top } from the HUD middle round the target, over the field, or null for a card
    CoachHole(step, mx, my, halfWidth, halfHeight)
    {
        let target = typeof step.target == "function" ? step.target() : step.target;
        if (target && !Array.isArray(target))
            target = [target];

        if (target && target.length > 0)
        {
            const pad = step.pad !== undefined ? step.pad : 12;
            let hole = null;
            for (const widget of target)
            {
                const r = widget.GetTransform().GetWorldRect();
                if (!hole)
                    hole = { left: r.left, bottom: r.bottom, right: r.right, top: r.top };
                hole.left = Math.min(hole.left, r.left);
                hole.bottom = Math.min(hole.bottom, r.bottom);
                hole.right = Math.max(hole.right, r.right);
                hole.top = Math.max(hole.top, r.top);
            }

            return { left: hole.left - mx - pad, bottom: hole.bottom - my - pad, right: hole.right - mx + pad,
                     top: hole.top - my + pad };
        }

        if (step.area == "field")
        {
            const bottom = this.DockTop() - my + 10;
            const column = this.BonusColumnLeft(mx);
            const right = column !== null ? Math.min(halfWidth - 20, column - 14) : halfWidth - 20;
            let top = bottom + halfHeight*0.62;
            const aim = step.aim ? step.aim() : null;
            if (aim)
                top = Math.min(halfHeight - 335, Math.max(top, aim.top*halfHeight + 100));

            return { left: -halfWidth + 20, bottom: bottom, right: right, top: top };
        }

        return null;
    }

    // Every frame while shown: the hole follows its target, the bubble takes the side with room
    PlaceCoach()
    {
        const coach = this._coach;
        if (!coach)
            return;

        const w = this._w;
        const step = coach.step;
        const frame = this._actor.GetTransform().GetWorldRect();
        const mx = (frame.left + frame.right)*0.5, my = (frame.bottom + frame.top)*0.5;
        const halfWidth = (frame.right - frame.left)*0.5, halfHeight = (frame.top - frame.bottom)*0.5;
        const hole = this.CoachHole(step, mx, my, halfWidth, halfHeight);

        // The dims reach far past the screen and its safe area; the hole pictures have a dim rim of 16
        const far = 5000, rim = 16;
        if (coach.hole !== !!hole)
        {
            coach.hole = !!hole;
            for (const part of [w.coachDimBottom, w.coachDimLeft, w.coachDimRight, w.coachHole, w.coachFrame])
                part.SetEnabled(!!hole);

            w.coachTap.SetEnabled(!!hole && !!step.wait);
            if (hole)
                this.Replay(w.coachFrame, "glow");
        }

        if (hole)
        {
            // Even units: the layout rounds middle and size apart, and a half unit left a pixel gap by the hole
            const even = (v) => Math.round(v*0.5)*2;
            const l = even(hole.left - rim), b = even(hole.bottom - rim), r = even(hole.right + rim),
                t = even(hole.top + rim);
            this.SetCoachBox(w.coachDimTop, -far, t, far, far);
            this.SetCoachBox(w.coachDimBottom, -far, -far, far, b);
            this.SetCoachBox(w.coachDimLeft, -far, b, l, t);
            this.SetCoachBox(w.coachDimRight, r, b, far, t);
            this.SetCoachBox(w.coachHole, l, b, r, t);
            this.SetCoachBox(w.coachFrame, l, b, r, t);
            this.SetCoachBox(w.coachTap, l + rim, b + rim, r - rim, t - rim);
        }
        else
            this.SetCoachBox(w.coachDimTop, -far, -far, far, far);

        // The bubble's picture frame takes about 22 inside its box at the sides and top, 10 at the foot
        const width = Math.min(620, halfWidth*2 - 48);
        const left = step.icon ? 156 : 46, right = 46;
        const titleHeight = step.title ? 52 : 0;
        const top = 38, foot = step.wait ? 62 : 34;
        if (step.title && coach.titleWidth !== width)
        {
            coach.titleWidth = width;
            this.FitText(w.coachTitle, step.title, 34, 22, width - left - right, 1, true);
        }

        const text = w.coachText.GetLayer("text");
        const measured = text && text.drawable ? text.drawable.GetRealSize().y : 0;
        if (measured > 0)
            coach.textHeight = measured;

        const textHeight = Math.max(coach.textHeight, 30);
        const height = Math.max(step.icon ? 176 : 0, top + titleHeight + textHeight + foot);
        this.SetCoachBox(w.coachTitle, left, -top - titleHeight + 6, -right, -top + 4);
        this.SetCoachBox(w.coachText, left, foot, -right, -top - titleHeight);
        this.SetCoachBox(w.coachNext, 0, 18, 0, 46);
        this.SetCoachBox(w.coachIcon, 30, -58, 146, 58);

        let bottom = -height*0.5 + 40;
        if (hole)
        {
            // step.side "below" - under the hole whatever the room above: the field over the dock is for aiming
            const gap = 26;
            const above = halfHeight - (hole.top + rim + gap), below = (hole.bottom - rim - gap) + halfHeight;
            if (step.side != "below" && (above >= height + 20 || above >= below))
                bottom = Math.min(hole.top + rim + gap, halfHeight - 20 - height);
            else
                bottom = Math.max(hole.bottom - rim - gap - height, -halfHeight + 20);
        }

        this.SetCoachBox(w.coachBubble, -width*0.5, bottom, width*0.5, bottom + height);
    }

    ShopButton(index)
    {
        const list = this._lists.arsenal;
        const item = list ? list.weapons.find((it) => it.id == index) : null;
        return item ? item.buy : null;
    }

    StageMarks()
    {
        return this._stageItems.filter((item) => item.widget.IsEnabled()).map((item) => item.widget);
    }

    WeaponButtons()
    {
        return this._buttons.filter((b) => b.button.IsEnabled()).map((b) => b.button);
    }

    ShowLayer(widget, name, shown)
    {
        const layer = widget ? widget.GetLayer(name) : null;
        if (layer)
            layer.transparency = shown ? 1 : 0;
    }
};
