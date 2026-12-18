// The cheats panel: a strip of tabs scrolled by a finger, a page per tab, coloured buttons and the state lines
GameHudCheats = class GameHudCheats
{
    InitCheats()
    {
        if (this._cheatPages)
            return;

        const w = this._w;
        this._cheatPages = {};
        this._cheatButtons = {};
        this._cheatTabs = [];
        const pages = w.cheatGrid.GetChildren();
        for (let i = 0; i < pages.length; i++)
        {
            const name = String(pages[i].GetName());
            this._cheatPages[name.replace("page_", "")] = pages[i];
            this.CollectCheatButtons(pages[i]);
        }

        this._cheatButtons.close = this.Find(w.cheats, "close");
        const tabs = w.cheatTabRow.GetChildren();
        let right = 0;
        for (let i = 0; i < tabs.length; i++)
        {
            const layout = tabs[i].GetLayout();
            const x0 = layout.GetOffsetMin().x, x1 = layout.GetOffsetMax().x;
            this._cheatTabs.push({ name: String(tabs[i].GetName()).replace("tab_", ""), widget: tabs[i], x0: x0, x1: x1 });
            right = Math.max(right, x1);
        }

        this._cheatRowWidth = right + 24;
        this._cheatScroll = 0;
        this._cheatScrollSpeed = 0;
        this._cheatPress = null;
        this._cheatPage = "";
    }

    // Buttons by name; the cards and rows come along under their names and are never bound
    CollectCheatButtons(parent)
    {
        const children = parent.GetChildren();
        for (let i = 0; i < children.length; i++)
        {
            const name = String(children[i].GetName());
            if (!this._cheatButtons[name])
                this._cheatButtons[name] = children[i];

            this.CollectCheatButtons(children[i]);
        }
    }

    BindCheatTabs(actor, area)
    {
        this._cheatTabsActor = actor;
        this._cheatTabsArea = area;
    }

    BindCheats(handlers)
    {
        this.Init();
        this.InitCheats();
        this._cheatHandlers = handlers;

        for (const name in this._cheatButtons)
        {
            const handler = handlers[name];
            if (handler)
                this._cheatButtons[name].onClick = handler;
        }

        // The test castles and the bonus levels have no tab in the menu: the cheats open their lists
        for (const tab of ["tests", "bonus"])
        {
            const button = this._cheatButtons[tab];
            if (!button || handlers[tab])
                continue;

            button.onClick = () =>
            {
                if (handlers.close)
                    handlers.close();

                if (this._handlers.map)
                    this._handlers.map();

                if (this._handlers.tab)
                    this._handlers.tab(tab);
            };
        }
    }

    ShowCheats(visible)
    {
        this.Init();
        this.InitCheats();
        this._w.cheats.SetEnabled(visible);
        if (this._cheatTabsActor && this._cheatTabsActor.IsEnabled() != visible)
            this._cheatTabsActor.SetEnabled(visible);

        this._cheatPress = null;
        this.UpdateAreas();
    }

    IsCheatsShown()
    {
        return this._w.cheats.IsEnabled();
    }

    // Shows one page and lights its tab; the strip scrolls the tab into view
    ShowCheatPage(name)
    {
        this.InitCheats();
        this._cheatPage = name;
        for (const page in this._cheatPages)
        {
            const on = page == name;
            if (this._cheatPages[page].IsEnabled() != on)
                this._cheatPages[page].SetEnabled(on);
        }

        for (const tab of this._cheatTabs)
        {
            const on = tab.name == name;
            const selected = tab.widget.GetLayer("selected");
            if (selected)
                selected.transparency = on ? 1 : 0;

            const caption = tab.widget.GetLayer("caption");
            if (caption && caption.drawable)
                caption.drawable.color = on ? new Color4(40, 26, 6, 255) : new Color4(255, 255, 255, 255);

            if (on)
                this._cheatReveal = tab;
        }

        this.RevealCheatTab();
    }

    // A panel opened for the first time has no width yet: the tab comes into view on the first frame it has one
    RevealCheatTab()
    {
        const tab = this._cheatReveal;
        const width = this.CheatStripWidth();
        if (!tab || width <= 0)
            return;

        this._cheatReveal = null;
        if (tab.x0 - 24 < this._cheatScroll)
            this.SetCheatScroll(tab.x0 - 24);
        else if (tab.x1 + 24 > this._cheatScroll + width)
            this.SetCheatScroll(tab.x1 + 24 - width);
    }

    CheatPage()
    {
        return this._cheatPage;
    }

    CheatStripWidth()
    {
        return this._w.cheatTabs.GetTransform().GetWidth();
    }

    SetCheatScroll(scroll)
    {
        const range = Math.max(0, this._cheatRowWidth - this.CheatStripWidth());
        this._cheatScroll = Math.max(-60, Math.min(range + 60, scroll));
        const layout = this._w.cheatTabRow.GetLayout();
        layout.SetOffsetMin(new Vec2(-this._cheatScroll, 0));
        layout.SetOffsetMax(new Vec2(this._cheatRowWidth - this._cheatScroll, 0));
        this._w.cheatTabs.SetLayoutDirty();
    }

    // A drag scrolls the strip with its inertia and springy ends, a tap without a drag picks the tab under it
    UpdateCheatTabs(dt)
    {
        const area = this._cheatTabsArea;
        if (!area || !this._cheatTabs || !this._w.cheats.IsEnabled())
            return;

        this.RevealCheatTab();
        const pressed = area.TakePress();
        const released = area.TakeRelease();
        const width = area.GetFrameWidth();
        const x = (area.GetCursorX() + 1)*0.5*width;
        const range = Math.max(0, this._cheatRowWidth - width);

        if (pressed)
            this._cheatPress = { x: x, scroll: this._cheatScroll, dragging: false };

        const press = this._cheatPress;
        if (press && area.IsDown())
        {
            if (Math.abs(x - press.x) > this.dragStart)
                press.dragging = true;

            if (press.dragging)
            {
                let target = press.scroll - (x - press.x);
                if (target < 0)
                    target *= 0.4;
                else if (target > range)
                    target = range + (target - range)*0.4;

                this._cheatScrollSpeed = dt > 0 ? (target - this._cheatScroll)/dt*0.6 + this._cheatScrollSpeed*0.4 : 0;
                this.SetCheatScroll(target);
            }
        }
        else if (!press)
        {
            if (this._cheatScroll < 0 || this._cheatScroll > range)
            {
                const edge = this._cheatScroll < 0 ? 0 : range;
                this._cheatScrollSpeed = 0;
                const next = this._cheatScroll + (edge - this._cheatScroll)*Math.min(1, dt*12);
                this.SetCheatScroll(Math.abs(edge - next) < 0.5 ? edge : next);
            }
            else if (Math.abs(this._cheatScrollSpeed) > 1)
            {
                this.SetCheatScroll(this._cheatScroll + this._cheatScrollSpeed*dt);
                this._cheatScrollSpeed *= Math.max(0, 1 - dt*this.listInertia);
                if (Math.abs(this._cheatScrollSpeed) <= 1)
                    this._cheatScrollSpeed = 0;
            }
        }

        // a press that is over by the frame it shows in is a tap too: no release comes after it
        if (press && (released || (pressed && !area.IsDown())))
        {
            this._cheatPress = null;
            if (press.dragging)
                return;

            const at = x + this._cheatScroll;
            for (const tab of this._cheatTabs)
            {
                if (at >= tab.x0 - 6 && at <= tab.x1 + 6 && this._cheatHandlers && this._cheatHandlers.page)
                    this._cheatHandlers.page(tab.name);
            }
        }
    }

    SetCheatInfo(text)
    {
        this.Init();
        this._w.cheatInfo.SetText(text);
    }

    // tone: the colour of a button - "action", "on", "off", "warn", "danger"
    SetCheatButton(name, caption, tone)
    {
        this.InitCheats();
        const button = this._cheatButtons[name];
        if (!button)
            return;

        if (caption !== undefined && caption !== null)
            button.SetCaption(caption);

        if (tone)
        {
            const back = button.GetLayer("back");
            if (back && back.drawable)
                back.drawable.color = this.CheatTone(tone);
        }
    }

    SetCheatCaption(name, caption)
    {
        this.SetCheatButton(name, caption, null);
    }

    CheatTone(tone)
    {
        const tones = {
            action: [52, 118, 236], on: [40, 160, 90], off: [56, 70, 108], warn: [230, 124, 36], danger: [206, 60, 60],
            ok: [92, 222, 128], stale: [255, 196, 72], error: [255, 104, 92], none: [150, 162, 186],
            override: [176, 146, 255], text: [255, 255, 255], soft: [168, 182, 212]
        };
        const c = tones[tone] || tones.text;
        return new Color4(c[0], c[1], c[2], 255);
    }

    // A text of a page: "progress info", "remote state", "saves details"...
    SetCheatText(name, text, tone)
    {
        this.InitCheats();
        const label = this.FindDeep(this._w.cheatGrid, name);
        if (!label)
            return;

        label.SetText(text);
        if (tone)
            label.SetColor(this.CheatTone(tone));
    }

    SetCheatDot(tab, tone)
    {
        this.InitCheats();
        const found = this._cheatTabs.find((t) => t.name == tab);
        const dot = found ? found.widget.GetLayer("dot") : null;
        if (dot && dot.drawable)
            dot.drawable.color = this.CheatTone(tone);
    }

    // The remote page: the configs and the A/B tests one under another as rows, the rest stays where the scene has it.
    // rows: [{ name, detail, state, tone }]
    SetCheatRows(configs, tests)
    {
        this.InitCheats();
        const page = this._cheatPages.remote;
        if (!page)
            return;

        const card = this.Find(page, "remote card");
        let y = card.GetLayout().GetOffsetMax().y - card.GetTransform().GetHeight() - 14;

        const place = (widget, height) =>
        {
            const layout = widget.GetLayout();
            layout.SetOffsetMin(new Vec2(layout.GetOffsetMin().x, y - height));
            layout.SetOffsetMax(new Vec2(layout.GetOffsetMax().x, y));
            y -= height;
        };

        const fill = (prefix, count, rows, empty, height) =>
        {
            const list = rows.length ? rows : [{ name: empty, detail: "", state: "", tone: "none" }];
            for (let i = 0; i < count; i++)
            {
                const row = this.Find(page, prefix + i);
                const item = list[i];
                row.SetEnabled(!!item);
                if (!item)
                    continue;

                place(row, height);
                y -= 8;
                this.Find(row, "name").SetText(item.name);
                this.Find(row, "name").SetColor(this.CheatTone(rows.length ? "text" : "none"));
                const detail = this.Find(row, "detail");
                if (detail)
                    detail.SetText(item.detail || "");

                const state = this.Find(row, "state");
                state.SetText(item.state || "");
                state.SetColor(this.CheatTone(item.tone || "soft"));
            }
        };

        place(this.Find(page, "configs title"), 44);
        fill("rc row ", 5, configs, "нет конфигов", 70);
        y -= 6;
        place(this.Find(page, "tests title"), 44);
        fill("ab row ", 3, tests, "игрок не в A/B-тестах", 56);
    }
};
