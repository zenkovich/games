// The scrolled lists of the menu: their height, the scroll with its inertia, culling, taps
GameHudList = class GameHudList
{
    GetListHeight()
    {
        return this._w.menuList.GetTransform().GetHeight();
    }

    SetScroll(scroll)
    {
        const range = Math.max(0, this._contentHeight - this.GetListHeight());
        this._scroll = Math.max(-60, Math.min(range + 60, scroll));
        const layout = this._w.content.GetLayout();
        layout.SetOffsetMin(new Vec2(0, -this._contentHeight + this._scroll));
        layout.SetOffsetMax(new Vec2(0, this._scroll));

        // The list area re-checks which cards are out of its frame (those are not drawn)
        this._w.menuList.SetLayoutDirty();
        this.CullList();
    }

    // Only the items near the frame are on: a scroll then moves a few cards, not all hundred
    CullList()
    {
        const list = this._lists[this._tab];
        if (!list)
            return;

        const height = this.GetListHeight();
        const from = this._scroll - 260, to = this._scroll + height + 260;
        for (let i = 0; i < list.items.length; i++)
        {
            const item = list.items[i];
            const near = item.y + item.h >= from && item.y <= to;
            if (item.near !== near)
            {
                item.near = near;
                item.widget.SetEnabled(near);
            }
        }
    }

    // A tap without a drag picks an item; the ends spring back
    UpdateList(dt)
    {
        const area = this._list;
        if (!area || !this._open.menu || this._open.pause)
            return;

        if (this._focus && this._focus.height != this.GetListHeight() && !this._listPress)
        {
            if (this._focus.tab == this._tab)
                this.ShowTab(this._focus.tab, this._focus.id);
            else
                this._focus = null;
        }

        const pressed = area.TakePress();
        const released = area.TakeRelease();
        const width = area.GetFrameWidth();
        const height = this.GetListHeight();
        const x = (area.GetCursorX() + 1)*0.5*width;
        const y = (1 - area.GetCursorY())*0.5*height;

        if (pressed)
            this._listPress = { x: x, y: y, scroll: this._scroll, last: y, dragging: false, time: 0 };

        const press = this._listPress;
        if (press && area.IsDown())
        {
            press.time += dt;
            if (Math.abs(y - press.y) > this.dragStart)
            {
                press.dragging = true;
                this._focus = null;
            }

            if (press.dragging)
            {
                const range = Math.max(0, this._contentHeight - height);
                let target = press.scroll - (y - press.y);
                if (target < 0)
                    target *= 0.4;
                else if (target > range)
                    target = range + (target - range)*0.4;

                this._scrollSpeed = dt > 0 ? (target - this._scroll)/dt*0.6 + this._scrollSpeed*0.4 : 0;
                this.SetScroll(target);
            }
        }
        else if (!press)
        {
            const range = Math.max(0, this._contentHeight - height);
            if (this._scroll < 0 || this._scroll > range)
            {
                const edge = this._scroll < 0 ? 0 : range;
                this._scrollSpeed = 0;
                const next = this._scroll + (edge - this._scroll)*Math.min(1, dt*12);
                this.SetScroll(Math.abs(edge - next) < 0.5 ? edge : next);
            }
            else if (Math.abs(this._scrollSpeed) > 1)
            {
                this.SetScroll(this._scroll + this._scrollSpeed*dt);
                this._scrollSpeed *= Math.max(0, 1 - dt*this.listInertia);
                if (Math.abs(this._scrollSpeed) <= 1)
                    this._scrollSpeed = 0;
            }
        }

        if (released && press)
        {
            if (!press.dragging)
                this.TapList(x, y + this._scroll);

            this._listPress = null;
        }
    }

    TapList(x, y)
    {
        const list = this._lists[this._tab];
        if (!list)
            return;

        for (let i = 0; i < list.items.length; i++)
        {
            const item = list.items[i];
            const left = item.margin;
            const width = this._list.GetFrameWidth() - item.margin*2;
            if (x < left || x > left + width || y < item.y || y > item.y + item.h)
                continue;

            // An arsenal or a bank row buys by its own button
            if (this._tab == "arsenal" || this._tab == "bank")
                return;

            this.Replay(item.widget, "bump");
            if (this._handlers.card)
                this._handlers.card(this._tab, item.id);

            return;
        }
    }
};
