// The screens of the game over the battle: the HUD (level, destruction bar with stars, plots, coins, the weapon
// dock, actions, hints, banners, the cinema bars of the shows, coins flying to the counter), the result window with
// the offer of shots and the offers of the shop, the pause and the menu - one list scrolled by the finger with the
// castles, the arsenal and the test ground. It shows what GameFlow tells it and reports the presses back through the
// bound handlers. The effects are states of the widgets with their clips of UI/Effects: the code only switches them
GameHud = class GameHud extends o2.Component
{
    constructor()
    {
        super();

        this.slotSize = 120;     // Side of a weapon button
        this.slotStep = 132;     // Distance between the weapon buttons
        this.dockMargin = 22;    // Space before the first weapon button
        this.dragStart = 14;     // Units a finger moves before it scrolls instead of tapping
        this.listInertia = 4.5;  // How fast a flicked list slows down, per second
        this.cardHeight = 430;   // A card of a level takes the width of the list, one in a row
        this.cardGap = 24;
        this.margin = 24;
        this.rowHeight = 172;
        this.rowGap = 16;
        this.offerHeight = 140;  // Rows of the offers under the result
        this.chapterHeight = 110;
        this.emptyTransparency = 0.45;
        this.coinFlight = 0.95;  // Seconds of the clip a coin flies to the counter in (UI/Effects/Fly.anim)
        this.coinStagger = 0.06; // Seconds between the coins of one chest
        this.targetSize = 104;   // Side of the mark over a building
        this.targetLift = 10;    // The plate of the mark stands this much over the top of the building

        this._ready = false;
        this._w = {};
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
        this._flights = [];
        this._targets = [];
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
            overview: "battle/actions/overview", targets: "battle/targets",
            dock: "battle/dock", weaponName: "battle/weapon name", weapons: "battle/weapons", banner: "battle/banner",
            bannerTitle: "battle/banner/title", toast: "battle/toast", cinema: "battle/cinema", cinemaTop: "battle/cinema/bar top",
            cinemaBottom: "battle/cinema/bar bottom", cinemaCaption: "battle/cinema/caption", vignette: "battle/cinema/vignette",
            flyCoins: "battle/fly coins",
            resultDim: "result/dim", rays: "result/rays", ribbon: "result/ribbon", resultTitle: "result/ribbon/title",
            resultStars: "result/stars", panel: "result/panel", resultPercent: "result/panel/percent", resultCoins: "result/panel/coins",
            resultCoinsValue: "result/panel/coins/value", resultChests: "result/panel/chests", offer: "result/panel/offer",
            offerBuy: "result/panel/offer/buy", offerPrice: "result/panel/offer/buy/price", offerNote: "result/panel/offer/note",
            offers: "result/offers", offersList: "result/offers/list",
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
                            weapon: this.Find(t, "weapon"), target: this.Find(t, "target") };
        this._factory = root.GetComponent("UiFactory");

        // The bars of a show wait folded, the HUD stands shown
        this._w.cinema.SetEnabled(true);
        this._w.cinema.SetStateForcible("on", false);
        this._w.battle.SetStateForcible("away", false);
    }

    // handlers: weapon(index), pause(), release(), detonate(), finish(), overview(), target(index), next(), retry(),
    // toMenu(), buy(), resume(), restart(), map(), quality(), tab(name), card(tab, index), upgrade(index), offer(row),
    // play(), settings()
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
        this.Find(w.overview, "button").onClick = call("overview");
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
            button.GetLayer("selected").SetEnabled(true);
            button.SetStateForcible("selected", false);
            const index = i;
            button.onClick = () => { if (this._handlers.weapon) this._handlers.weapon(index); };
            this._buttons.push({ button: button, ammo: this.Find(button, "ammo"), upgrade: this.Find(button, "upgrade") });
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

    // dt - the real time of the frame: the screens go on at their own pace in a slowed battle
    Tick(dt)
    {
        this.Init();
        this._time += dt;

        this.UpdateDock();
        this.UpdateList(dt);
        this.UpdateCoins();
    }

    // Plays the effect of the widget from its start: a state of the widget with its clip
    Replay(widget, state)
    {
        widget.SetStateForcible(state, false);
        widget.SetState(state, true);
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

    // taken - for every building of the settlement whether it is taken, target - the one the battery stands at
    SetBuildings(taken, target)
    {
        this.Init();

        const w = this._w;
        const count = taken.length;
        w.stages.SetEnabled(count > 1);
        if (count <= 1)
            return;

        const done = taken.filter((t) => t).length;
        const text = "Взято " + done + " из " + count;
        if (text != this._buildingsText)
        {
            this._buildingsText = text;
            w.stageLabel.SetText(text);
        }

        const dots = w.stageDots.GetChildren();
        for (let i = 0; i < dots.length; i++)
        {
            dots[i].SetEnabled(i < count);
            dots[i].GetLayer("done").SetEnabled(i < count && taken[i]);
            dots[i].GetLayer("now").SetEnabled(i == target && !taken[i]);
        }
    }

    // marks - for every building null (no mark) or { x, y (-1..1 across the view), percent, current }: a mark over it
    // picks it as the target
    SetTargets(marks)
    {
        this.Init();
        const halfW = this.GetWidth()*0.5;
        const halfH = this.GetHeight()*0.5;
        for (let i = 0; i < Math.max(marks.length, this._targets.length); i++)
        {
            const mark = i < marks.length ? marks[i] : null;
            if (!mark)
            {
                if (this._targets[i] && this._targets[i].widget.IsEnabled())
                    this._targets[i].widget.SetEnabled(false);

                continue;
            }

            if (!this._targets[i])
            {
                const widget = this.Make(this._templates.target, this._w.targets, "target " + i);
                if (widget.GetStateObject("pop"))
                    widget.SetStateForcible("pop", true);

                const index = i;
                widget.onClick = () => { if (this._handlers.target) this._handlers.target(index); };
                this._targets[i] = { widget: widget, percent: this.Find(widget, "percent"), text: "", current: null };
            }

            const target = this._targets[i];
            target.widget.SetEnabled(true);
            const x = mark.x*halfW;
            const y = Math.min(mark.y*halfH + this.targetLift + 44, halfH - 300);
            const half = this.targetSize*0.5;
            const layout = target.widget.GetLayout();
            layout.SetOffsetMin(new Vec2(x - half, y));
            layout.SetOffsetMax(new Vec2(x + half, y + this.targetSize));

            const text = mark.percent + "%";
            if (text != target.text)
            {
                target.text = text;
                target.percent.SetText(text);
            }

            if (target.current !== mark.current)
            {
                target.current = mark.current;
                target.widget.GetLayer("current").SetEnabled(mark.current);
            }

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
                    this.Replay(marks[i], "pop");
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
            layout.SetOffsetMin(new Vec2(x, 0));
            layout.SetOffsetMax(new Vec2(x + this.slotSize, this.slotSize));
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
                slot.ammo.SetText(endless ? "∞" : String(ammo[i]));
                slot.button.SetTransparency(ammo[i] > 0 || endless ? 1.0 : this.emptyTransparency);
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
            this._w.weaponName.SetText(name);
            this.Replay(this._w.weaponName, "pop");
        }
    }

    // The dock scrolls so that the weapon in hands is in view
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

        this._dockScroll = Math.max(0, Math.min(range, target));
        this.PlaceWeapons();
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
            this.Replay(widget, "pop");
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
        this.Replay(hint, "pop");
    }

    GetHint()
    {
        return this._hint;
    }

    // A ribbon over the battle for a while: the level, the next plot
    ShowBanner(title)
    {
        this.Init();
        this._w.bannerTitle.SetText(title);
        this._w.banner.SetEnabled(true);
        this.Replay(this._w.banner, "show");
    }

    // A word over the battle that rises and fades
    ShowToast(text)
    {
        this.Init();
        this._w.toast.SetText(text);
        this._w.toast.SetEnabled(true);
        this.Replay(this._w.toast, "show");
    }

    // The cinema bars and the vignette of a show come in and the HUD fades away; caption above
    SetCinema(on, caption)
    {
        this.Init();
        if (on)
            this._w.cinemaCaption.SetText(caption || "");

        this._w.cinema.SetState("on", on);
        this._w.battle.SetState("away", on);
    }

    // Coins: the counter of the battle rolls to the value
    SetCoins(coins, instantly)
    {
        this.Init();
        this._coinsTarget = coins;
        if (instantly || (this._coinsShown == 0 && this._flights.length == 0))
        {
            this._coinsShown = coins;
            this._w.coinsValue.SetText(String(coins));
        }

        this._w.menuCoins.SetText(String(coins));
    }

    // Coins fly from the point of the screen (-1..1) to the counter. A flight is a frame spanned from a point near the
    // chest to the counter, the clip of its coin carries the coin across it; the counter takes the coins as they arrive
    FlyCoins(x, y, amount)
    {
        this.Init();
        const flights = this._w.flyCoins.GetChildren();
        const count = Math.min(8, Math.max(3, Math.round(amount/10)));
        const halfW = this.GetWidth()*0.5;
        const halfH = this.GetHeight()*0.5;
        const to = new Vec2(halfW - 170, halfH - 56);
        let started = 0;
        for (let i = 0; i < flights.length && started < count; i++)
        {
            if (this._flights.some((f) => f.index == i))
                continue;

            started++;

            // The coin crosses its frame from the bottom left corner to the top right one: the start stays below and
            // to the left of the counter
            const from = new Vec2(Math.min(x*halfW + (Math.random() - 0.5)*160, to.x - 40),
                                  Math.min(y*halfH + (Math.random() - 0.2)*140, to.y - 40));
            const layout = flights[i].GetLayout();
            layout.SetOffsetMin(from);
            layout.SetOffsetMax(to);
            this._flights.push({ index: i, flight: flights[i], coin: this.Find(flights[i], "coin"), started: false,
                                 start: this._time + started*this.coinStagger, coins: Math.ceil(amount/count),
                                 last: started == count });
        }

        if (started == 0)
            this.SetCoins(this._coinsTarget, true);
    }

    UpdateCoins()
    {
        for (let i = 0; i < this._flights.length; i++)
        {
            const f = this._flights[i];
            if (!f.started && this._time >= f.start)
            {
                f.started = true;
                f.flight.SetEnabled(true);
                this.Replay(f.coin, "fly");
            }
            else if (f.started && this._time >= f.start + this.coinFlight)
            {
                f.flight.SetEnabled(false);
                this._coinsShown = f.last ? this._coinsTarget : Math.min(this._coinsTarget, this._coinsShown + f.coins);
                this._w.coinsValue.SetText(String(this._coinsShown));
                this.Replay(this._w.coinsIcon, "bump");
                this._flights.splice(i--, 1);
            }
        }

        // Coins not carried by a flight catch up by themselves
        if (this._coinsShown < this._coinsTarget && this._flights.length == 0)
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
        w.resultCoinsValue.SetText("+" + coins);
        w.resultChests.SetEnabled(chests > 0);
        w.resultChests.SetText("из сундуков: +" + chests);
        w.rays.SetEnabled(win);
        w.rays.SetState("spin", win);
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

        // The clip of the stars lights the ones won: the rest keep their lights off
        const starMarks = w.resultStars.GetChildren();
        for (let i = 0; i < starMarks.length; i++)
        {
            starMarks[i].GetLayer("on").SetEnabled(i < stars);
            starMarks[i].GetLayer("glow").SetEnabled(i < stars);
        }

        this.Replay(w.result, "show");
        this.Replay(w.resultStars, "show");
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
            this.Replay(w.pauseWindow, "pop");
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
            this.Replay(this._w.menu, "show");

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

    // chapters - [{ title, sub, cards: [{ number, name, preview, hard }] }] for the campaign and for the test ground:
    // one card in a row across the list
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
                const card = this.Make(this._templates.card, parent, "card " + cards[i].id);
                this.PlaceTop(card, 0, y, null, this.cardHeight);
                this.Find(card, "preview").SetImageName(cards[i].preview);
                this.Find(card, "number").SetText(String(cards[i].number));
                this.Find(card, "name").SetText(cards[i].name);
                this.Find(card, "hard").SetEnabled(!!cards[i].hard);
                list.items.push({ widget: card, id: cards[i].id, x: this.margin, y: y, w: 0, h: this.cardHeight,
                                  lock: this.Find(card, "lock"), glow: this.Find(card, "glow"), stars: this.Find(card, "stars") });
                y += this.cardHeight + this.cardGap;
            }

            y += 10;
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
            list.items.push({ widget: row, id: i, x: this.margin, y: y, w: 0, h: this.rowHeight,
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

    // rows - for every weapon: { title, info, owned, level, maxLevel, price, affordable, locked, lockText }
    ShowUpgrades(rows)
    {
        const list = this._lists.arsenal;
        if (!list)
            return;

        for (let i = 0; i < list.items.length && i < rows.length; i++)
            this.FillShopRow(list.items[i], rows[i]);
    }

    // A row of the shop: a weapon owned shows its upgrade level and the price of the next one, a weapon for sale its
    // price, a weapon of a later level the level it comes in
    FillShopRow(item, row)
    {
        item.title.SetText(row.title);
        item.info.SetText(row.info);
        item.info.SetEnabled(row.info != "");
        item.pips.SetEnabled(row.owned);
        this.LightStars(item.pips, row.level);
        const maxed = row.owned && row.level >= row.maxLevel;
        item.buy.SetEnabled(!row.locked);
        item.locked.SetEnabled(row.locked);
        item.locked.SetText(row.lockText || "");
        item.buy.SetCaption(maxed ? "МАКС" : String(row.price));
        item.buy.GetLayer("coin").SetEnabled(!maxed);
        item.buy.SetTransparency(maxed || !row.affordable ? 0.55 : 1.0);
        item.widget.SetTransparency(row.locked ? 0.7 : 1);
    }

    // The offers under the result: rows of the shop with their own buy buttons; an empty list hides them
    ShowOffers(rows)
    {
        this.Init();
        const w = this._w;
        w.offers.SetEnabled(rows.length > 0);
        this._offerItems = this._offerItems || [];
        for (let i = 0; i < rows.length; i++)
        {
            if (!this._offerItems[i])
            {
                const row = this.Make(this._templates.row, w.offersList, "offer " + i);
                const index = i;
                const buy = this.Find(row, "buy");
                buy.onClick = () => { this.Replay(buy, "bump"); if (this._handlers.offer) this._handlers.offer(index); };
                this._offerItems[i] = { widget: row, buy: buy, title: this.Find(row, "title"), info: this.Find(row, "info"),
                                        pips: this.Find(row, "pips"), locked: this.Find(row, "locked"), icon: this.Find(row, "icon") };
            }

            const item = this._offerItems[i];
            this.PlaceTop(item.widget, 0, i*(this.offerHeight + this.rowGap*0.75), null, this.offerHeight);
            item.icon.SetImageName(rows[i].icon);
            this.FillShopRow(item, rows[i]);
            item.widget.SetEnabled(true);
        }

        for (let i = rows.length; i < this._offerItems.length; i++)
            this._offerItems[i].widget.SetEnabled(false);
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
            const width = this._list.GetFrameWidth() - this.margin*2;
            if (x < item.x || x > item.x + width || y < item.y || y > item.y + item.h)
                continue;

            if (this._tab == "arsenal")
            {
                // The buy button sits at the right of the row
                if (x > item.x + width - 200 && item.buy.IsEnabled() && this._handlers.upgrade)
                {
                    this.Replay(item.buy, "bump");
                    this._handlers.upgrade(item.id);
                }

                return;
            }

            this.Replay(item.widget, "bump");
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
