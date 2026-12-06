// The screens of the game over the battle: the HUD (level, destruction bar with stars, barriers, coins, the weapon
// dock, actions, hints, banners, the cinema bars of the shows, coins flying to the counter), the result window with
// the offer of shots, the pause and the menu - one list scrolled by the finger with the castles, the arsenal and the
// test ground. It shows what GameFlow tells it, animates in real time (the battle may run in slow motion) and reports
// the presses back through the bound handlers
GameHud = class GameHud extends o2.Component
{
    constructor()
    {
        super();

        this.slotSize = 120;     // Side of a weapon button
        this.slotStep = 132;     // Distance between the weapon buttons
        this.slotRaise = 14;     // The weapon in hands stands this much higher
        this.dockMargin = 22;    // Space before the first weapon button
        this.dragStart = 14;     // Units a finger moves before it scrolls instead of tapping
        this.listInertia = 4.5;  // How fast a flicked list slows down, per second
        this.cardWidth = 324;
        this.cardHeight = 306;
        this.cardGap = 24;
        this.margin = 24;
        this.rowHeight = 172;
        this.rowGap = 16;
        this.chapterHeight = 110;
        this.emptyTransparency = 0.45;

        this._ready = false;
        this._w = {};
        this._tweens = [];
        this._handlers = {};
        this._strip = null;
        this._stripActor = null;
        this._list = null;
        this._listActor = null;
        this._shown = [];
        this._buttons = [];
        this._names = [];
        this._ammo = [];
        this._selected = -1;
        this._endless = false;
        this._dockScroll = 0;
        this._dockPress = null;
        this._placedWidth = -1;
        this._percent = -1;
        this._thresholds = [];
        this._hint = "";
        this._tab = "campaign";
        this._lists = {};
        this._scroll = 0;
        this._scrollSpeed = 0;
        this._listPress = null;
        this._contentHeight = 0;
        this._coinsShown = 0;
        this._coinsTarget = 0;
        this._flights = 0;
        this._raysAngle = 0;
        this._cinema = 0;
        this._cinemaTarget = 0;
        this._time = 0;
    }

    // ---------------------------------------------------------------------------------------------------------------
    // Setup

    Init()
    {
        if (this._ready)
            return;

        this._ready = true;
        const root = this._actor;
        const paths = {
            battle: "battle", pause: "pause", result: "result", menu: "menu", templates: "templates",
            top: "battle/top", pauseButton: "battle/top/pause", levelTitle: "battle/top/level/title",
            bar: "battle/top/level/bar", barFill: "battle/top/level/bar/fill", barStars: "battle/top/level/bar/stars",
            percent: "battle/top/level/bar/percent", stages: "battle/top/level/stages", stageLabel: "battle/top/level/stages/label",
            stageDots: "battle/top/level/stages/dots", coins: "battle/top/coins", coinsValue: "battle/top/coins/value",
            coinsIcon: "battle/top/coins/icon", hint: "battle/hint", hintText: "battle/hint/text",
            release: "battle/actions/release", detonate: "battle/actions/detonate", finish: "battle/actions/finish",
            dock: "battle/dock", weaponName: "battle/weapon name", weapons: "battle/weapons", banner: "battle/banner",
            bannerTitle: "battle/banner/title", toast: "battle/toast", cinema: "battle/cinema", cinemaTop: "battle/cinema/bar top",
            cinemaBottom: "battle/cinema/bar bottom", cinemaCaption: "battle/cinema/caption", vignette: "battle/cinema/vignette",
            flyCoins: "battle/fly coins",
            resultDim: "result/dim", rays: "result/rays", ribbon: "result/ribbon", resultTitle: "result/ribbon/title",
            resultStars: "result/stars", panel: "result/panel", resultPercent: "result/panel/percent", resultCoins: "result/panel/coins",
            resultCoinsValue: "result/panel/coins/value", resultChests: "result/panel/chests", offer: "result/panel/offer",
            offerBuy: "result/panel/offer/buy", offerPrice: "result/panel/offer/buy/price", offerNote: "result/panel/offer/note",
            resultButtons: "result/buttons", resultMenu: "result/buttons/menu", resultRetry: "result/buttons/retry",
            resultNext: "result/buttons/next",
            pauseWindow: "pause/window", pauseTitle: "pause/window/title", resume: "pause/window/resume",
            restart: "pause/window/restart", map: "pause/window/map", quality: "pause/window/quality",
            menuList: "menu/list", content: "menu/list/content", campaign: "menu/list/content/campaign",
            arsenal: "menu/list/content/arsenal", tests: "menu/list/content/tests", menuCoins: "menu/top/coins/value",
            settings: "menu/top/settings", play: "menu/bottom/play", playLevel: "menu/bottom/play/level", tabs: "menu/bottom/tabs",
            cheats: "cheats", cheatGrid: "cheats/grid", cheatInfo: "cheats/info"
        };

        for (const key in paths)
        {
            const found = this.Find(root, paths[key]);
            if (!found)
                print("GameHud: no widget " + paths[key]);

            this._w[key] = found;
        }

        const t = this._w.templates;
        this._templates = { card: this.Find(t, "card"), chapter: this.Find(t, "chapter"), row: this.Find(t, "row"),
                            weapon: this.Find(t, "weapon") };
        this._factory = root.GetComponent("UiFactory");
    }

    // handlers: weapon(index), pause(), release(), detonate(), finish(), next(), retry(), toMenu(), buy(), resume(),
    // restart(), map(), quality(), tab(name), card(tab, index), upgrade(index), play(), settings()
    Bind(handlers)
    {
        this.Init();
        this._handlers = handlers;

        const w = this._w;
        const call = (name) => () => { if (this._handlers[name]) this._handlers[name](); };
        w.pauseButton.onClick = call("pause");
        this.Find(w.release, "button").onClick = call("release");
        this.Find(w.detonate, "button").onClick = call("detonate");
        this.Find(w.finish, "button").onClick = call("finish");
        w.resultNext.onClick = call("next");
        w.resultRetry.onClick = call("retry");
        w.resultMenu.onClick = call("toMenu");
        w.offerBuy.onClick = call("buy");
        w.resume.onClick = call("resume");
        w.restart.onClick = call("restart");
        w.map.onClick = call("map");
        w.quality.onClick = call("quality");
        w.play.onClick = call("play");
        w.settings.onClick = call("settings");

        const tabs = w.tabs.GetChildren();
        for (let i = 0; i < tabs.length; i++)
        {
            const name = String(tabs[i].GetName());
            tabs[i].onClick = () => { if (this._handlers.tab) this._handlers.tab(name); };
        }
    }

    BindCheats(handlers)
    {
        this.Init();

        const buttons = this._w.cheatGrid.GetChildren();
        for (let i = 0; i < buttons.length; i++)
        {
            const handler = handlers[buttons[i].GetName()];
            if (handler)
                buttons[i].onClick = handler;
        }
    }

    // The press areas of the dock and of the menu list, on the actors that carry them
    BindAreas(stripActor, strip, listActor, list)
    {
        this._stripActor = stripActor;
        this._strip = strip;
        this._listActor = listActor;
        this._list = list;
    }

    // names - the shown names of all the weapons of the battery, icons - their icons: a button is made for each
    MakeWeapons(names, icons)
    {
        this.Init();
        this._names = names;
        const parent = this._w.weapons;
        for (let i = 0; i < names.length; i++)
        {
            const button = this.Make(this._templates.weapon, parent, "weapon " + i);
            this.Find(button, "icon").SetImageName(icons[i]);
            const index = i;
            button.onClick = () => { if (this._handlers.weapon) this._handlers.weapon(index); };
            this._buttons.push({ button: button, ammo: this.Find(button, "ammo"), upgrade: this.Find(button, "upgrade"),
                                 raise: 0 });
        }
    }

    Make(template, parent, name)
    {
        return this._factory.Make(template, parent, name);
    }

    GetAspect()
    {
        const frame = this._actor.GetTransform();
        return frame.GetHeight() > 1 ? frame.GetWidth()/frame.GetHeight() : 0.46;
    }

    GetWidth()
    {
        return this._actor.GetTransform().GetWidth();
    }

    GetHeight()
    {
        return this._actor.GetTransform().GetHeight();
    }

    // ---------------------------------------------------------------------------------------------------------------
    // Frame

    // dt - the real time of the frame: the screens move at their own pace in a slowed battle
    Tick(dt)
    {
        this.Init();
        this._time += dt;

        for (let i = 0; i < this._tweens.length; i++)
        {
            const tween = this._tweens[i];
            if (tween.delay > 0)
            {
                tween.delay -= dt;
                continue;
            }

            tween.time += dt;
            const k = Math.min(1, tween.time/tween.duration);
            tween.step(k);
            if (k >= 1)
            {
                this._tweens.splice(i--, 1);
                if (tween.done)
                    tween.done();
            }
        }

        this.UpdateDock();
        this.UpdateList(dt);
        this.UpdateCoins(dt);
        this.UpdateCinema(dt);

        if (this._w.result.IsEnabled())
        {
            this._raysAngle += dt*14;
            this._w.rays.GetTransform().SetAngleDegrees(this._raysAngle);
        }
    }

    // Plays step(k) for k from 0 to 1 over the seconds; a tween with the same key replaces the running one
    Tween(key, seconds, step, done, delay)
    {
        if (key)
            this._tweens = this._tweens.filter((t) => t.key != key);

        this._tweens.push({ key: key, duration: Math.max(0.001, seconds), time: 0, step: step, done: done, delay: delay || 0 });
    }

    // Easings
    Out(k) { return 1 - (1 - k)*(1 - k)*(1 - k); }
    Back(k) { const c = 1.9; return 1 + (c + 1)*Math.pow(k - 1, 3) + c*Math.pow(k - 1, 2); }
    InOut(k) { return k < 0.5 ? 4*k*k*k : 1 - Math.pow(-2*k + 2, 3)/2; }

    Pop(widget, delay, from)
    {
        const transform = widget.GetTransform();
        transform.SetScale2D(new Vec2(from || 0.2, from || 0.2));
        widget.SetTransparency(0);
        this.Tween(null, 0.38, (k) =>
        {
            const s = (from || 0.2) + (1 - (from || 0.2))*this.Back(k);
            transform.SetScale2D(new Vec2(s, s));
            widget.SetTransparency(Math.min(1, k*3));
        }, null, delay);
    }

    Fade(widget, to, seconds, delay, done)
    {
        const from = widget.GetTransparency();
        this.Tween(null, seconds, (k) => widget.SetTransparency(from + (to - from)*k), done, delay);
    }

    // ---------------------------------------------------------------------------------------------------------------
    // Battle HUD

    ShowBattle(visible)
    {
        this.Init();
        this._w.battle.SetEnabled(visible);
        this.UpdateAreas();
    }

    SetLevel(title)
    {
        this.Init();
        this._w.levelTitle.SetText(title);
    }

    // stage - index of the barrier, count - number of them
    SetStage(stage, count)
    {
        this.Init();

        const w = this._w;
        w.stages.SetEnabled(count > 1);
        if (count <= 1)
            return;

        w.stageLabel.SetText("Этап " + (stage + 1) + " из " + count);
        const dots = w.stageDots.GetChildren();
        for (let i = 0; i < dots.length; i++)
        {
            dots[i].SetEnabled(i < count);
            dots[i].GetLayer("done").SetEnabled(i < stage);
            dots[i].GetLayer("now").SetEnabled(i == stage);
        }
    }

    // share - destroyed part 0..1, thresholds - shares that give one, two and three stars (above 1 - none on the bar)
    SetProgress(share, thresholds)
    {
        this.Init();

        const percent = Math.floor(share*100 + 0.001);
        const key = thresholds.join(",");
        if (percent == this._percent && key == this._thresholds)
            return;

        const w = this._w;
        const width = w.bar.GetTransform().GetWidth() - 12;
        if (key != this._thresholds)
        {
            this._thresholds = key;
            const marks = w.barStars.GetChildren();
            for (let i = 0; i < marks.length; i++)
            {
                const shown = i < thresholds.length && thresholds[i] <= 1;
                marks[i].SetEnabled(shown);
                if (shown)
                {
                    const x = 6 + width*thresholds[i];
                    marks[i].GetLayout().SetOffsetMin(new Vec2(x - 24, -24));
                    marks[i].GetLayout().SetOffsetMax(new Vec2(x + 24, 24));
                }
            }
        }

        const before = this._percent;
        this._percent = percent;
        w.percent.SetText(percent + "%");
        w.barFill.SetEnabled(share > 0.02);
        w.barFill.GetLayout().SetOffsetMax(new Vec2(6 + Math.max(34, width*Math.min(1, share)), -7));

        const marks = w.barStars.GetChildren();
        for (let i = 0; i < marks.length && i < thresholds.length; i++)
        {
            const lit = share >= thresholds[i];
            const layer = marks[i].GetLayer("on");
            if (layer.IsEnabled() != lit)
            {
                layer.SetEnabled(lit);
                if (lit && before >= 0)
                    this.Pop(marks[i], 0, 0.4);
            }
        }
    }

    // available - is every weapon of the battery available in this level: their buttons stand in one row that
    // scrolls when it is wider than the screen; the rest are hidden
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
        this._ammo = [];
        this._selected = -1;
        this.PlaceWeapons();
    }

    PlaceWeapons()
    {
        const width = this._w.weapons.GetTransform().GetWidth();
        this._placedWidth = width;
        const row = this._shown.length*this.slotStep - (this.slotStep - this.slotSize);
        const start = row + this.dockMargin*2 <= width ? (width - row)*0.5 : this.dockMargin - this._dockScroll;

        for (let k = 0; k < this._shown.length; k++)
        {
            const slot = this._buttons[this._shown[k]];
            const x = start + k*this.slotStep;
            slot.x = x;
            const layout = slot.button.GetLayout();
            layout.SetOffsetMin(new Vec2(x, slot.raise));
            layout.SetOffsetMax(new Vec2(x + this.slotSize, this.slotSize + slot.raise));
        }
    }

    GetDockRange()
    {
        const width = this._w.weapons.GetTransform().GetWidth();
        const row = this._shown.length*this.slotStep - (this.slotStep - this.slotSize) + this.dockMargin*2;
        return Math.max(0, row - width);
    }

    // A finger dragged along the dock scrolls it, a tap picks the weapon under it
    UpdateDock()
    {
        if (!this._w.battle.IsEnabled())
            return;

        if (this._w.weapons.GetTransform().GetWidth() != this._placedWidth)
            this.PlaceWeapons();

        const area = this._strip;
        if (!area)
            return;

        const pressed = area.TakePress();
        const released = area.TakeRelease();
        const width = area.GetFrameWidth();
        const x = (area.GetCursorX() + 1)*0.5*width;

        if (pressed)
            this._dockPress = { x: x, scroll: this._dockScroll, dragging: false };

        if (this._dockPress && area.IsDown())
        {
            const moved = x - this._dockPress.x;
            if (Math.abs(moved) > this.dragStart)
                this._dockPress.dragging = true;

            if (this._dockPress.dragging)
            {
                this._dockScroll = Math.min(this.GetDockRange(), Math.max(0, this._dockPress.scroll - moved));
                this.PlaceWeapons();
            }
        }

        if (released && this._dockPress)
        {
            if (!this._dockPress.dragging)
                this.TapDock(x);

            this._dockPress = null;
        }
    }

    TapDock(x)
    {
        for (let k = 0; k < this._shown.length; k++)
        {
            const slot = this._buttons[this._shown[k]];
            if (x >= slot.x - 6 && x <= slot.x + this.slotSize + 6)
            {
                this.Pop(slot.button, 0, 0.85);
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
                slot.ammo.SetText(endless ? "∞" : String(ammo[i]));
                slot.button.SetTransparency(ammo[i] > 0 || endless ? 1.0 : this.emptyTransparency);
                if (more)
                    this.Pop(slot.ammo, 0, 0.3);
            }
        }

        if (this._selected != selected)
        {
            this._selected = selected;
            for (let i = 0; i < this._buttons.length; i++)
            {
                const slot = this._buttons[i];
                const on = i == selected;
                slot.button.GetLayer("selected").SetEnabled(on);
                const from = slot.raise;
                const to = on ? this.slotRaise : 0;
                if (from != to)
                    this.Tween("raise " + i, 0.18, (k) => { slot.raise = from + (to - from)*this.Out(k); this.PlaceWeapons(); });
            }

            this.RevealSlot(selected);
            const name = this._names[selected] || "";
            this._w.weaponName.SetText(name);
            this.Pop(this._w.weaponName, 0, 0.7);
        }
    }

    // The dock glides so that the weapon in hands is in view
    RevealSlot(index)
    {
        const k = this._shown.indexOf(index);
        const width = this._w.weapons.GetTransform().GetWidth();
        const range = this.GetDockRange();
        if (k < 0 || range <= 0 || width <= 0)
            return;

        const left = this.dockMargin + k*this.slotStep - this._dockScroll;
        let target = this._dockScroll;
        if (left < this.dockMargin)
            target = this.dockMargin + k*this.slotStep - this.dockMargin;
        else if (left + this.slotSize > width - this.dockMargin)
            target = this.dockMargin + k*this.slotStep + this.slotSize - width + this.dockMargin;

        target = Math.max(0, Math.min(range, target));
        const from = this._dockScroll;
        if (Math.abs(target - from) > 1)
            this.Tween("dock", 0.3, (e) => { this._dockScroll = from + (target - from)*this.Out(e); this.PlaceWeapons(); });
    }

    // levels - the upgrade level of every weapon: shown on its button
    SetWeaponUpgrades(levels)
    {
        this.Init();
        for (let i = 0; i < this._buttons.length && i < levels.length; i++)
            this._buttons[i].upgrade.SetText(levels[i] > 0 ? "+" + levels[i] : "");
    }

    // The action buttons: release the hook, set the charges off, finish a won level early
    SetAction(name, visible)
    {
        this.Init();
        const widget = this._w[name];
        if (!widget || widget.IsEnabled() == visible)
            return;

        widget.SetEnabled(visible);
        if (visible)
            this.Pop(widget, 0, 0.3);
    }

    // An empty text hides the hint
    SetHint(text)
    {
        this.Init();
        if (text == this._hint)
            return;

        this._hint = text;
        const hint = this._w.hint;
        if (text == "")
        {
            hint.SetEnabled(false);
            return;
        }

        this._w.hintText.SetText(text);
        hint.SetEnabled(true);
        this.Pop(hint, 0, 0.85);
    }

    GetHint()
    {
        return this._hint;
    }

    // A ribbon over the battle for a while: the barrier taken, the next one ahead
    ShowBanner(title, seconds)
    {
        this.Init();
        const banner = this._w.banner;
        this._w.bannerTitle.SetText(title);
        banner.SetEnabled(true);
        this.Pop(banner, 0, 0.3);
        this.Tween("banner", 0.3, (k) => banner.SetTransparency(1 - k), () => banner.SetEnabled(false), seconds || 1.6);
    }

    // A word over the battle that rises and fades
    ShowToast(text)
    {
        this.Init();
        const toast = this._w.toast;
        toast.SetText(text);
        toast.SetEnabled(true);
        const layout = toast.GetLayout();
        this.Pop(toast, 0, 0.5);
        this.Tween("toast", 1.4, (k) =>
        {
            layout.SetOffsetMin(new Vec2(-320, 20 + k*60));
            layout.SetOffsetMax(new Vec2(320, 100 + k*60));
            toast.SetTransparency(k < 0.7 ? 1 : 1 - (k - 0.7)/0.3);
        }, () => toast.SetEnabled(false), 0.15);
    }

    // The cinema bars and the vignette of a show; caption above
    SetCinema(on, caption)
    {
        this.Init();
        this._cinemaTarget = on ? 1 : 0;
        if (on)
        {
            this._w.cinema.SetEnabled(true);
            this._w.cinemaCaption.SetText(caption || "");
        }
    }

    UpdateCinema(dt)
    {
        if (this._cinema == this._cinemaTarget)
            return;

        const step = dt*3.5;
        this._cinema = this._cinemaTarget > this._cinema ? Math.min(this._cinemaTarget, this._cinema + step) :
                                                           Math.max(this._cinemaTarget, this._cinema - step);
        const k = this.InOut(this._cinema);
        const w = this._w;
        w.cinemaTop.GetLayout().SetOffsetMin(new Vec2(-40, -130*k));
        w.cinemaTop.GetLayout().SetOffsetMax(new Vec2(40, 130 - 130*k));
        w.cinemaBottom.GetLayout().SetOffsetMin(new Vec2(-40, -130 + 130*k));
        w.cinemaBottom.GetLayout().SetOffsetMax(new Vec2(40, 130*k));
        w.vignette.SetTransparency(0.85*k);
        w.cinemaCaption.SetTransparency(k);
        w.top.SetTransparency(1 - k);
        w.dock.SetTransparency(1 - k);
        w.weapons.SetTransparency(1 - k);
        w.weaponName.SetTransparency(1 - k);
        if (this._cinema == 0)
            w.cinema.SetEnabled(false);
    }

    // Coins: the counter of the battle rolls to the value
    SetCoins(coins, instantly)
    {
        this.Init();
        this._coinsTarget = coins;
        if (instantly || this._coinsShown == 0)
        {
            this._coinsShown = coins;
            this._w.coinsValue.SetText(String(coins));
        }

        this._w.menuCoins.SetText(String(coins));
    }

    // Coins fly from the point of the screen (-1..1) to the counter; the counter takes them on arrival
    FlyCoins(x, y, amount)
    {
        this.Init();
        const coins = this._w.flyCoins.GetChildren();
        const count = Math.min(8, Math.max(3, Math.round(amount/10)));
        const halfW = this.GetWidth()*0.5;
        const halfH = this.GetHeight()*0.5;
        const from = new Vec2(x*halfW, y*halfH);
        const to = new Vec2(halfW - 170, halfH - 56);
        let started = 0;
        for (let i = 0; i < coins.length && started < count; i++)
        {
            const coin = coins[i];
            if (coin.IsEnabled())
                continue;

            started++;
            this._flights++;
            const delay = started*0.06;
            const spread = new Vec2((Math.random() - 0.5)*160, (Math.random() - 0.2)*140);
            const last = started == count;
            coin.SetEnabled(true);
            coin.SetTransparency(1);
            const layout = coin.GetLayout();
            const place = (p, s) =>
            {
                layout.SetOffsetMin(new Vec2(p.x - 28*s, p.y - 28*s));
                layout.SetOffsetMax(new Vec2(p.x + 28*s, p.y + 28*s));
            };
            place(from, 0.2);
            this.Tween(null, 0.95, (k) =>
            {
                const burst = Math.min(1, k/0.3);
                const flight = Math.max(0, (k - 0.3)/0.7);
                const mid = new Vec2(from.x + spread.x*this.Out(burst), from.y + spread.y*this.Out(burst));
                const f = flight*flight;
                place(new Vec2(mid.x + (to.x - mid.x)*f, mid.y + (to.y - mid.y)*f), 0.6 + 0.6*this.Out(burst) - 0.4*f);
            }, () =>
            {
                this._flights--;
                coin.SetEnabled(false);
                this._coinsShown = Math.min(this._coinsTarget, this._coinsShown + Math.ceil(amount/count));
                if (last)
                    this._coinsShown = this._coinsTarget;

                this._w.coinsValue.SetText(String(this._coinsShown));
                this.Pop(this._w.coinsIcon, 0, 0.7);
            }, delay);
        }

        if (started == 0)
            this.SetCoins(this._coinsTarget, true);
    }

    UpdateCoins(dt)
    {
        // Coins not carried by a flight catch up by themselves
        if (this._coinsShown < this._coinsTarget && this._flights == 0)
        {
            this._coinsShown = this._coinsTarget;
            this._w.coinsValue.SetText(String(this._coinsShown));
        }
    }

    // ---------------------------------------------------------------------------------------------------------------
    // Result and pause

    // win, stars, share - destroyed 0..1, coins - paid by the level, chests - coins of the chests, toMenu - the next
    // button leads back to the menu; offer: null or { shots, price, affordable, note }
    ShowResult(win, stars, share, coins, chests, toMenu, offer)
    {
        this.Init();

        const w = this._w;
        w.result.SetEnabled(true);
        w.resultTitle.SetText(win ? "Победа!" : "Замок устоял");
        w.ribbon.GetLayer("win").SetEnabled(win);
        w.ribbon.GetLayer("lose").SetEnabled(!win);
        w.resultPercent.SetText("Разрушено " + Math.floor(share*100 + 0.001) + "%");
        w.resultCoins.SetEnabled(coins > 0);
        w.resultCoinsValue.SetText("+0");
        w.resultChests.SetEnabled(chests > 0);
        w.resultChests.SetText("из сундуков: +" + chests);
        w.rays.SetEnabled(win);
        w.offer.SetEnabled(!!offer);
        if (offer)
        {
            w.offerBuy.SetCaption("+" + offer.shots + " выстрела");
            w.offerPrice.SetText(String(offer.price));
            w.offerBuy.SetTransparency(offer.affordable ? 1 : 0.55);
            w.offerNote.SetText(offer.note || "");
        }

        const next = win || toMenu;
        w.resultNext.SetEnabled(next);
        w.resultNext.SetCaption(toMenu ? "В меню" : "Дальше");
        const place = (button, x) =>
        {
            button.GetLayout().SetOffsetMin(new Vec2(x, -53));
            button.GetLayout().SetOffsetMax(new Vec2(x + 100, 53));
        };
        place(w.resultMenu, next ? 0 : 170);
        place(w.resultRetry, next ? 116 : 310);

        const starMarks = w.resultStars.GetChildren();
        for (let i = 0; i < starMarks.length; i++)
        {
            starMarks[i].GetLayer("on").SetEnabled(false);
            starMarks[i].SetTransparency(0);
        }

        w.resultDim.SetTransparency(0);
        this.Fade(w.resultDim, 0.75, 0.3);
        this.Pop(w.ribbon, 0.05, 0.3);
        for (let i = 0; i < starMarks.length; i++)
        {
            const mark = starMarks[i];
            const lit = i < stars;
            this.Pop(mark, 0.25 + i*0.22, 0.1);
            mark.GetLayer("glow").SetEnabled(false);
            if (lit)
                this.Tween(null, 0.01, () => { mark.GetLayer("on").SetEnabled(true); mark.GetLayer("glow").SetEnabled(true); },
                           null, 0.35 + i*0.22);
        }

        this.Pop(w.panel, 0.4, 0.6);
        this.Pop(w.resultButtons, 0.9, 0.6);
        if (coins > 0)
            this.Tween("result coins", 0.8, (k) => w.resultCoinsValue.SetText("+" + Math.round(coins*this.Out(k))), null, 0.7);

        this.UpdateAreas();
    }

    HideResult()
    {
        this.Init();
        this._w.result.SetEnabled(false);
        this.UpdateAreas();
    }

    IsResultShown()
    {
        return this._w.result.IsEnabled();
    }

    // inBattle - the pause of a battle; otherwise the settings of the menu
    ShowPause(visible, inBattle, qualityCaption)
    {
        this.Init();
        const w = this._w;
        w.pause.SetEnabled(visible);
        if (visible)
        {
            w.pauseTitle.SetText(inBattle ? "Пауза" : "Настройки");
            w.resume.SetCaption(inBattle ? "Продолжить" : "Закрыть");
            w.restart.SetEnabled(inBattle);
            w.map.SetEnabled(inBattle);
            w.quality.SetCaption(qualityCaption);
            this.Pop(w.pauseWindow, 0, 0.7);
        }

        this.UpdateAreas();
    }

    SetQualityCaption(caption)
    {
        this._w.quality.SetCaption(caption);
    }

    IsPauseShown()
    {
        return this._w.pause.IsEnabled();
    }

    // ---------------------------------------------------------------------------------------------------------------
    // Menu

    ShowMenu(visible)
    {
        this.Init();
        this._w.menu.SetEnabled(visible);
        if (visible)
        {
            this._w.menu.SetTransparency(0);
            this.Fade(this._w.menu, 1, 0.25);
        }

        this.UpdateAreas();
    }

    IsMenuShown()
    {
        this.Init();
        return this._w.menu.IsEnabled();
    }

    SetPlayLevel(text)
    {
        this.Init();
        this._w.playLevel.SetText(text);
    }

    // chapters - [{ title, sub, cards: [{ number, name, preview }] }] for the campaign and for the test ground
    BuildCards(tab, chapters)
    {
        this.Init();
        const parent = this._w[tab];
        const list = { items: [], height: 0 };
        let y = 12;
        for (let c = 0; c < chapters.length; c++)
        {
            const chapter = this.Make(this._templates.chapter, parent, "chapter " + c);
            this.Find(chapter, "title").SetText(chapters[c].title);
            this.Find(chapter, "sub").SetText(chapters[c].sub || "");
            this.PlaceTop(chapter, 0, y, null, this.chapterHeight);
            y += this.chapterHeight + 8;

            const cards = chapters[c].cards;
            for (let i = 0; i < cards.length; i++)
            {
                const column = i%2;
                if (column == 0 && i > 0)
                    y += this.cardHeight + this.cardGap;

                const card = this.Make(this._templates.card, parent, "card " + cards[i].id);
                const x = this.margin + column*(this.cardWidth + this.cardGap);
                this.PlaceTop(card, x, y, this.cardWidth, this.cardHeight);
                this.Find(card, "preview").SetImageName(cards[i].preview);
                this.Find(card, "number").SetText(String(cards[i].number));
                this.Find(card, "name").SetText(cards[i].name);
                list.items.push({ widget: card, id: cards[i].id, x: x, y: y, w: this.cardWidth, h: this.cardHeight,
                                  lock: this.Find(card, "lock"), glow: this.Find(card, "glow"), stars: this.Find(card, "stars") });
            }

            y += this.cardHeight + this.cardGap + 10;
        }

        list.height = y + 20;
        this._lists[tab] = list;
    }

    // rows - [{ name, icon }] of the weapons
    BuildArsenal(title, sub, rows)
    {
        this.Init();
        const parent = this._w.arsenal;
        const list = { items: [], height: 0 };
        let y = 12;
        const chapter = this.Make(this._templates.chapter, parent, "chapter");
        this.Find(chapter, "title").SetText(title);
        this.Find(chapter, "sub").SetText(sub);
        this.PlaceTop(chapter, 0, y, null, this.chapterHeight);
        y += this.chapterHeight + 8;

        for (let i = 0; i < rows.length; i++)
        {
            const row = this.Make(this._templates.row, parent, "row " + i);
            this.PlaceTop(row, this.margin, y, null, this.rowHeight);
            this.Find(row, "icon").SetImageName(rows[i].icon);
            const buy = this.Find(row, "buy");
            list.items.push({ widget: row, id: i, x: this.margin, y: y, w: this.GetWidth() - this.margin*2, h: this.rowHeight,
                              buy: buy, title: this.Find(row, "title"), info: this.Find(row, "info"), pips: this.Find(row, "pips"),
                              locked: this.Find(row, "locked") });
            y += this.rowHeight + this.rowGap;
        }

        list.height = y + 20;
        this._lists.arsenal = list;
    }

    // Puts a widget of the list at x, y from the top left of the content; width null - across the list
    PlaceTop(widget, x, y, width, height)
    {
        const layout = widget.GetLayout();
        if (width === null)
        {
            layout.SetAnchorMin(new Vec2(0, 1));
            layout.SetAnchorMax(new Vec2(1, 1));
            layout.SetOffsetMin(new Vec2(this.margin, -y - height));
            layout.SetOffsetMax(new Vec2(-this.margin, -y));
            return;
        }

        layout.SetAnchorMin(new Vec2(0, 1));
        layout.SetAnchorMax(new Vec2(0, 1));
        layout.SetOffsetMin(new Vec2(x, -y - height));
        layout.SetOffsetMax(new Vec2(x + width, -y));
    }

    // cards - by the id of the card: { stars, locked, current }
    ShowCards(tab, cards)
    {
        const list = this._lists[tab];
        if (!list)
            return;

        for (let i = 0; i < list.items.length; i++)
        {
            const item = list.items[i];
            const state = cards[item.id] || { stars: 0, locked: false, current: false };
            item.lock.SetEnabled(state.locked);
            item.glow.SetEnabled(!!state.current);
            item.stars.SetEnabled(!state.locked);
            this.LightStars(item.stars, state.stars);
            item.widget.SetTransparency(state.locked ? 0.85 : 1);
        }
    }

    // rows - for every weapon: { title, info, level, maxLevel, price, affordable, locked, lockText }
    ShowUpgrades(rows)
    {
        const list = this._lists.arsenal;
        if (!list)
            return;

        for (let i = 0; i < list.items.length && i < rows.length; i++)
        {
            const item = list.items[i];
            const row = rows[i];
            item.title.SetText(row.title);
            item.info.SetText(row.info);
            this.LightStars(item.pips, row.level);
            const maxed = row.level >= row.maxLevel;
            item.buy.SetEnabled(!row.locked);
            item.locked.SetEnabled(row.locked);
            item.locked.SetText(row.lockText || "");
            item.buy.SetCaption(maxed ? "МАКС" : String(row.price));
            item.buy.GetLayer("coin").SetEnabled(!maxed);
            item.buy.SetTransparency(maxed || !row.affordable ? 0.55 : 1.0);
            item.widget.SetTransparency(row.locked ? 0.7 : 1);
        }
    }

    // Shows the list of the tab and scrolls it to the item of the id (or to the top)
    ShowTab(tab, focusId)
    {
        this.Init();
        this._tab = tab;
        const w = this._w;
        w.campaign.SetEnabled(tab == "campaign");
        w.arsenal.SetEnabled(tab == "arsenal");
        w.tests.SetEnabled(tab == "tests");
        w.play.SetEnabled(tab == "campaign");

        const tabs = w.tabs.GetChildren();
        for (let i = 0; i < tabs.length; i++)
            tabs[i].GetLayer("on").SetEnabled(String(tabs[i].GetName()) == tab);

        const list = this._lists[tab] || { items: [], height: 0 };
        this._contentHeight = list.height;
        this._scrollSpeed = 0;
        let scroll = 0;
        if (focusId !== undefined)
        {
            const item = list.items.find((it) => it.id == focusId);
            if (item)
                scroll = item.y - this.GetListHeight()*0.35;
        }

        this.SetScroll(scroll);
    }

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
    }

    // The finger drags the list, a flick lets it glide, the ends spring back; a tap without a drag picks an item
    UpdateList(dt)
    {
        const area = this._list;
        if (!area || !this._w.menu.IsEnabled() || this._w.pause.IsEnabled())
            return;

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
                press.dragging = true;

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
                this.SetScroll(this._scroll + (edge - this._scroll)*Math.min(1, dt*12));
            }
            else if (Math.abs(this._scrollSpeed) > 1)
            {
                this.SetScroll(this._scroll + this._scrollSpeed*dt);
                this._scrollSpeed *= Math.max(0, 1 - dt*this.listInertia);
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
            if (x < item.x || x > item.x + item.w || y < item.y || y > item.y + item.h)
                continue;

            if (this._tab == "arsenal")
            {
                // The buy button sits at the right of the row
                if (x > item.x + item.w - 200 && this._handlers.upgrade)
                {
                    this.Pop(item.buy, 0, 0.8);
                    this._handlers.upgrade(item.id);
                }

                return;
            }

            this.Pop(item.widget, 0, 0.9);
            if (this._handlers.card)
                this._handlers.card(this._tab, item.id);

            return;
        }
    }

    // ---------------------------------------------------------------------------------------------------------------
    // Cheats

    ShowCheats(visible)
    {
        this.Init();
        this._w.cheats.SetEnabled(visible);
        this.UpdateAreas();
    }

    IsCheatsShown()
    {
        return this._w.cheats.IsEnabled();
    }

    SetCheatInfo(text)
    {
        this.Init();
        this._w.cheatInfo.SetText(text);
    }

    SetCheatCaption(name, caption)
    {
        this.Init();
        const buttons = this._w.cheatGrid.GetChildren();
        for (let i = 0; i < buttons.length; i++)
        {
            if (buttons[i].GetName() == name)
                buttons[i].SetCaption(caption);
        }
    }

    // ---------------------------------------------------------------------------------------------------------------

    // The press areas listen only while their screens are on top
    UpdateAreas()
    {
        const w = this._w;
        const overlay = w.result.IsEnabled() || w.pause.IsEnabled() || w.cheats.IsEnabled();
        const battle = w.battle.IsEnabled() && !w.menu.IsEnabled() && !overlay;
        if (this._stripActor && this._stripActor.IsEnabled() != battle)
            this._stripActor.SetEnabled(battle);

        const menu = w.menu.IsEnabled() && !w.pause.IsEnabled() && !w.cheats.IsEnabled();
        if (this._listActor && this._listActor.IsEnabled() != menu)
            this._listActor.SetEnabled(menu);
    }

    CountStars(share, thresholds)
    {
        let stars = 0;
        for (let i = 0; i < thresholds.length; i++)
        {
            if (share >= thresholds[i])
                stars++;
        }

        return stars;
    }

    LightStars(parent, count)
    {
        const marks = parent.GetChildren();
        for (let i = 0; i < marks.length; i++)
            marks[i].GetLayer("on").SetEnabled(i < count);
    }

    // The child at the path of names; found through the children, it comes with its real type
    Find(parent, path)
    {
        if (!parent)
            return null;

        const names = String(path).split("/");
        let node = parent;
        for (let i = 0; i < names.length && node; i++)
        {
            const children = node.GetChildren();
            let next = null;
            for (let k = 0; k < children.length; k++)
            {
                if (children[k].GetName() == names[i])
                {
                    next = children[k];
                    break;
                }
            }

            if (!next && names.length == 1)
                return this.FindDeep(parent, names[0]);

            node = next;
        }

        return node;
    }

    FindDeep(parent, name)
    {
        const children = parent.GetChildren();
        for (let i = 0; i < children.length; i++)
        {
            if (children[i].GetName() == name)
                return children[i];

            const found = this.FindDeep(children[i], name);
            if (found)
                return found;
        }

        return null;
    }
}
