// The dock of the weapons: its layout, the glide, the slots, their reload and upgrades
GameHudDock = class GameHudDock
{
    // available - per weapon of the battery; the others are hidden, the row scrolls when wider than the screen
    LayoutWeapons(available)
    {
        this.Init();

        this._shown = [];
        for (let i = 0; i < this._buttons.length; i++)
        {
            const visible = i < available.length && available[i];
            this._buttons[i].button.SetEnabled(visible);
            if (visible)
                this._shown.push(i);
        }

        this._dockScroll = 0;
        this._dockTarget = null;
        this._dockSpeed = 0;
        this._revealIndex = -1;
        this._ammo = [];
        this._selected = -1;
        for (const slot of this._buttons)
            slot.cooling = -1;
        this.PlaceWeapons();
    }

    PlaceWeapons()
    {
        const width = this._w.weapons.GetTransform().GetWidth();
        this._placedWidth = width;
        const row = this._shown.length*this.slotStep - (this.slotStep - this.slotSize);
        const fits = row + this.dockMargin*2 <= width;
        // On a wider screen the slots that fit spread over it (up to 1.25 of their step)
        const n = this._shown.length;
        const step = fits && n > 1 ?
            Math.min(this.slotStep*1.25, Math.max(this.slotStep, (width - this.dockMargin*2 - this.slotSize)/(n - 1))) :
            this.slotStep;
        const spread = (n - 1)*step + this.slotSize;
        const start = fits ? (width - spread)*0.5 : this.dockMargin - this._dockScroll;

        for (let k = 0; k < this._shown.length; k++)
        {
            const slot = this._buttons[this._shown[k]];
            const x = start + k*step;
            slot.x = x;
            const layout = slot.button.GetLayout();
            layout.SetOffsetMin(new Vec2(x, 0));
            layout.SetOffsetMax(new Vec2(x + this.slotSize, this.slotHeight));
        }
    }

    GetDockRange()
    {
        const width = this._w.weapons.GetTransform().GetWidth();
        const row = this._shown.length*this.slotStep - (this.slotStep - this.slotSize) + this.dockMargin*2;
        return Math.max(0, row - width);
    }

    // A drag scrolls the dock, a tap picks the weapon under it
    UpdateDock(dt)
    {
        if (!this._w.battle.IsEnabled())
            return;

        if (this._w.weapons.GetTransform().GetWidth() != this._placedWidth)
            this.PlaceWeapons();

        if (this._revealIndex >= 0)
            this.RevealSlot(this._revealIndex);

        if (this._dockTarget !== null)
        {
            const way = this._dockTarget - this._dockScroll;
            if (Math.abs(way) < 0.5)
            {
                this._dockScroll = this._dockTarget;
                this._dockTarget = null;
            }
            else
                this._dockScroll += way*Math.min(1, dt*this.dockGlide);

            this.PlaceWeapons();
        }

        const area = this._strip;
        if (!area)
            return;

        if (this.ListItemWidth() != this._namesWidth)
            this.FitListNames();

        const pressed = area.TakePress();
        const released = area.TakeRelease();
        const width = area.GetFrameWidth();
        const x = (area.GetCursorX() + 1)*0.5*width;

        if (pressed)
        {
            this._dockPress = { x: x, scroll: this._dockScroll, dragging: false, speed: 0,
                                stopped: Math.abs(this._dockSpeed) > this.dockStopSpeed };
            this._dockSpeed = 0;
        }

        const press = this._dockPress;
        if (press && area.IsDown())
        {
            const moved = x - press.x;
            if (Math.abs(moved) > this.dragStart)
                press.dragging = true;

            if (press.dragging)
            {
                this._dockTarget = null;
                const before = this._dockScroll;
                this._dockScroll = Math.min(this.GetDockRange(), Math.max(0, press.scroll - moved));
                if (dt > 0)
                    press.speed = (this._dockScroll - before)/dt*0.6 + press.speed*0.4;

                this.PlaceWeapons();
            }
        }
        else if (!press && this._dockSpeed != 0)
            this.GlideDock(dt);

        if (released && press)
        {
            if (press.dragging)
                this._dockSpeed = press.speed;
            else if (!press.stopped)
                this.TapDock(x);

            this._dockPress = null;
        }
    }

    // It stops dead at its ends
    GlideDock(dt)
    {
        const range = this.GetDockRange();
        const next = this._dockScroll + this._dockSpeed*dt;
        this._dockScroll = Math.max(0, Math.min(range, next));
        this._dockSpeed *= Math.max(0, 1 - dt*this.dockInertia);
        if (next <= 0 || next >= range || Math.abs(this._dockSpeed) < 8)
            this._dockSpeed = 0;

        this.PlaceWeapons();
    }

    TapDock(x)
    {
        for (let k = 0; k < this._shown.length; k++)
        {
            const slot = this._buttons[this._shown[k]];
            if (x >= slot.x - 7 && x <= slot.x + this.slotSize + 7)
            {
                this.Replay(slot.button, "bump");
                if (this._handlers.weapon)
                    this._handlers.weapon(this._shown[k]);

                return;
            }
        }
    }

    // selected - index of the weapon in hands, ammo - shots left per weapon, endless - shots are not spent
    SetWeapons(selected, ammo, endless)
    {
        this.Init();

        const changedEndless = this._endless != endless;
        this._endless = endless;

        for (let i = 0; i < this._buttons.length && i < ammo.length; i++)
        {
            const slot = this._buttons[i];
            if (this._ammo[i] !== ammo[i] || changedEndless)
            {
                const more = this._ammo[i] !== undefined && ammo[i] > this._ammo[i];
                this._ammo[i] = ammo[i];
                slot.ammo.SetText(endless ? "∞" : "x" + ammo[i]);
                this.ShadeSlot(i);
                if (more)
                    this.Replay(slot.ammo, "bump");
            }
        }

        if (this._selected != selected)
        {
            this._selected = selected;
            for (let i = 0; i < this._buttons.length; i++)
                this._buttons[i].button.SetState("selected", i == selected);

            this.RevealSlot(selected);
            const name = this._names[selected] || "";
            this.FitText(this._w.weaponNameText, name, 28, 16, 236, 1, true);
            this.Replay(this._w.weaponName, "pop");
        }
    }

    // While the dock has no width yet (the battle comes in with a show) it waits for it
    RevealSlot(index)
    {
        const k = this._shown.indexOf(index);
        const width = this._w.weapons.GetTransform().GetWidth();
        if (k < 0)
            return;

        if (width <= 0)
        {
            this._revealIndex = index;
            return;
        }

        this._revealIndex = -1;
        const range = this.GetDockRange();
        if (range <= 0)
            return;

        const from = this._dockTarget !== null ? this._dockTarget : this._dockScroll;
        const left = this.dockMargin + k*this.slotStep - from;
        let target = from;
        if (left < this.dockMargin)
            target = k*this.slotStep;
        else if (left + this.slotSize > width - this.dockMargin)
            target = this.dockMargin*2 + k*this.slotStep + this.slotSize - width;

        this._dockTarget = Math.max(0, Math.min(range, target));
        this._dockSpeed = 0;
    }

    // ready - the battery may fire once reloaded; reload - share of the reload still to go; the dock dims unless ready
    SetWeaponsReady(ready, reload)
    {
        this.Init();
        const blocked = !ready;
        if (blocked != this._dockBlocked)
        {
            this._dockBlocked = blocked;
            for (let i = 0; i < this._buttons.length; i++)
                this.ShadeSlot(i);
        }

        for (let i = 0; i < this._buttons.length; i++)
        {
            const slot = this._buttons[i];
            const share = i == this._selected ? Math.max(0, Math.min(1, reload)) : 0;
            const fill = share < 0.005 ? 0 : share;
            if (fill == 0 ? slot.cooling == 0 : Math.abs(fill - slot.cooling) < 0.01)
                continue;

            slot.cooling = fill;
            slot.cooldown.SetEnabled(fill > 0);
            if (fill > 0)
                slot.cooldown.GetImage().SetFill(fill);
        }
    }

    ShadeSlot(index)
    {
        const slot = this._buttons[index];
        const shots = this._endless || this._ammo[index] > 0;
        slot.button.SetTransparency((shots ? 1.0 : this.emptyTransparency)*
                                    (this._dockBlocked ? this.blockedTransparency : 1.0));
    }

    // levels - the upgrade level of every weapon, shown as gold pips
    SetWeaponUpgrades(levels)
    {
        this.Init();
        for (let i = 0; i < this._buttons.length && i < levels.length; i++)
        {
            const slot = this._buttons[i];
            if (slot.level == levels[i] || !slot.pips)
                continue;

            slot.level = levels[i];
            const pips = slot.pips.GetChildren();
            for (let k = 0; k < pips.length; k++)
                pips[k].SetEnabled(k < levels[i]);
        }
    }
};
