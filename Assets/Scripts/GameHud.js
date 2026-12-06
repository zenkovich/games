// The battle screen: level badge, destruction bar with stars, barrier counter, the strip of the weapons that
// scrolls under a finger, hints, the detonation button, the shade between barriers, the result window, the menu
// with the castles and the upgrades, the cheats panel. It only shows what GameFlow tells it and reports the
// presses back through the bound callbacks
GameHud = class GameHud extends o2.Component
{
    constructor()
    {
        super();

        this.levelLabel = new o2.LinkRefLabel();     // Label with the level number
        this.badgeButton = new o2.LinkRefButton();   // The level badge: opens the menu
        this.stageLabel = new o2.LinkRefLabel();     // Label with the barrier counter
        this.progress = new o2.LinkRefHorizontalProgress(); // Bar of the destruction
        this.percentLabel = new o2.LinkRefLabel();   // Label with the destruction percent
        this.stars = new o2.LinkRefWidget();         // Parent of the star marks on the bar, in order
        this.weaponBar = new o2.LinkRefWidget();     // Parent of the weapon buttons, in the order of the weapons
        this.finishButton = new o2.LinkRefButton();  // Button that ends a won level early
        this.detonateButton = new o2.LinkRefButton(); // Button that sets the stuck charges off
        this.hint = new o2.LinkRefWidget();          // Widget of the hint
        this.hintLabel = new o2.LinkRefLabel();      // Its text
        this.shade = new o2.LinkRefWidget();         // Shade played over the move to the next barrier
        this.shadeTitle = new o2.LinkRefLabel();

        this.result = new o2.LinkRefWidget();        // The result window
        this.resultTitle = new o2.LinkRefLabel();
        this.resultPercent = new o2.LinkRefLabel();
        this.resultCoins = new o2.LinkRefLabel();
        this.resultStars = new o2.LinkRefWidget();   // Parent of the stars of the result window, in order
        this.resultButton = new o2.LinkRefButton();

        this.menu = new o2.LinkRefWidget();          // The menu over the whole screen
        this.menuTitle = new o2.LinkRefLabel();
        this.menuCoins = new o2.LinkRefLabel();
        this.tabs = new o2.LinkRefWidget();          // Parent of the tab buttons, named by the tabs
        this.campaignCards = new o2.LinkRefWidget(); // Parent of the cards of the campaign castles, in order
        this.testCards = new o2.LinkRefWidget();     // Parent of the cards of the test ground castles, in order
        this.upgradeRows = new o2.LinkRefWidget();   // Parent of the rows of the upgrades, in the order of the weapons
        this.pagePrev = new o2.LinkRefButton();
        this.pageNext = new o2.LinkRefButton();
        this.pageLabel = new o2.LinkRefLabel();
        this.playButton = new o2.LinkRefButton();

        this.cheatPanel = new o2.LinkRefWidget();    // Panel of the cheats over the whole screen
        this.cheatGrid = new o2.LinkRefWidget();     // Parent of its buttons, named by the cheats
        this.cheatInfo = new o2.LinkRefLabel();

        this.winTitle = "Замок пал!";
        this.loseTitle = "Замок устоял";
        this.nextCaption = "Дальше";
        this.retryCaption = "Ещё раз";
        this.menuCaption = "В меню";
        this.endlessCaption = "∞";
        this.maxCaption = "МАКС";
        this.tabTitles = { campaign: "Замки", tests: "Полигон", upgrades: "Орудия" };
        this.emptyWeaponTransparency = 0.45; // How faded a weapon button without ammo is
        this.buttonSize = 128;               // Side of a weapon button
        this.buttonStep = 136;               // Distance between the weapon buttons
        this.stripMargin = 20;               // Space before the first weapon button
        this.dragStart = 14;                 // Units a finger moves on the strip before it scrolls instead of tapping

        this._ready = false;
        this._widgets = {};
        this._onWeapon = null;
        this._onResult = null;
        this._onFinish = null;
        this._onDetonate = null;
        this._menuHandlers = null;
        this._strip = null;
        this._stripActor = null;
        this._percent = -1;
        this._ammo = [];
        this._selected = -1;
        this._hintText = "";
        this._endless = false;
        this._shown = [];
        this._scroll = 0;
        this._press = null;
        this._placedWidth = -1;
    }

    // onWeapon(index) - a weapon was picked, onResult() - the button of the result window,
    // onFinish() - the early finish button, onDetonate() - the detonation button
    Bind(onWeapon, onResult, onFinish, onDetonate)
    {
        this.Init();

        this._onWeapon = onWeapon;
        this._onResult = onResult;
        this._onFinish = onFinish;
        this._onDetonate = onDetonate;

        const buttons = this._widgets.weaponBar.GetChildren();
        for (let i = 0; i < buttons.length; i++)
        {
            const index = i;
            buttons[i].onClick = () => { if (this._onWeapon) this._onWeapon(index); };
        }

        this._widgets.resultButton.onClick = () => { if (this._onResult) this._onResult(); };
        this._widgets.finishButton.onClick = () => { if (this._onFinish) this._onFinish(); };
        this._widgets.detonateButton.onClick = () => { if (this._onDetonate) this._onDetonate(); };
    }

    // area - the AimArea over the weapon strip, on the actor that carries it
    BindStrip(actor, area)
    {
        this._stripActor = actor;
        this._strip = area;
    }

    // handlers: open(), tab(name), page(delta), card(tab, index), upgrade(index), play()
    BindMenu(handlers)
    {
        this.Init();
        this._menuHandlers = handlers;

        const w = this._widgets;
        w.badgeButton.onClick = () => handlers.open();
        w.pagePrev.onClick = () => handlers.page(-1);
        w.pageNext.onClick = () => handlers.page(1);
        w.playButton.onClick = () => handlers.play();

        const tabs = w.tabs.GetChildren();
        for (let i = 0; i < tabs.length; i++)
        {
            const name = String(tabs[i].GetName());
            tabs[i].onClick = () => handlers.tab(name);
        }

        const lists = { campaign: w.campaignCards, tests: w.testCards };
        for (const tab in lists)
        {
            const cards = lists[tab].GetChildren();
            for (let i = 0; i < cards.length; i++)
            {
                const index = i;
                cards[i].onClick = () => handlers.card(tab, index);
            }
        }

        const rows = w.upgradeRows.GetChildren();
        for (let i = 0; i < rows.length; i++)
        {
            const index = i;
            const buy = this.FindByName(rows[i], "buy");
            if (buy)
                buy.onClick = () => handlers.upgrade(index);
        }
    }

    // handlers - functions by the names of the cheat buttons
    BindCheats(handlers)
    {
        this.Init();

        const buttons = this._widgets.cheatGrid.GetChildren();
        for (let i = 0; i < buttons.length; i++)
        {
            const handler = handlers[buttons[i].GetName()];
            if (handler)
                buttons[i].onClick = handler;
        }
    }

    // Returns width to height of the screen area the HUD takes
    GetAspect()
    {
        const frame = this._actor.GetTransform();
        return frame.GetHeight() > 1 ? frame.GetWidth()/frame.GetHeight() : 0.46;
    }

    SetLevel(level)
    {
        this.Init();
        this._widgets.levelLabel.SetText(String(level));
    }

    // stage - index of the barrier, count - number of them
    SetStage(stage, count)
    {
        this.Init();
        this._widgets.stageLabel.SetText(count > 1 ? "Этап " + (stage + 1) + " из " + count : "");
    }

    // share - destroyed part 0..1, thresholds - shares that give one, two and three stars
    SetProgress(share, thresholds)
    {
        this.Init();

        const percent = Math.floor(share*100 + 0.001);
        if (percent == this._percent)
            return;

        this._percent = percent;
        this._widgets.progress.SetValue(share);
        this._widgets.percentLabel.SetText(percent + "%");
        this.LightStars(this._widgets.stars, this.CountStars(share, thresholds));
    }

    // available - is every weapon of the battery available in this level: their buttons stand in one row that
    // scrolls when it is wider than the screen; the rest are hidden
    LayoutWeapons(available)
    {
        this.Init();

        const buttons = this._widgets.weaponBar.GetChildren();
        this._shown = [];
        for (let i = 0; i < buttons.length; i++)
        {
            const visible = i < available.length && available[i];
            buttons[i].SetEnabled(visible);
            if (visible)
                this._shown.push(i);
        }

        this._scroll = 0;
        this.PlaceWeapons();
        this._ammo = [];
        this._selected = -1;
    }

    // A narrow row stands in the middle, a wide one from the left edge moved by the scroll
    PlaceWeapons()
    {
        const buttons = this._widgets.weaponBar.GetChildren();
        const width = this._widgets.weaponBar.GetTransform().GetWidth();
        this._placedWidth = width;
        const row = this._shown.length*this.buttonStep - (this.buttonStep - this.buttonSize);
        const start = row + this.stripMargin*2 <= width ? (width - row)*0.5 : this.stripMargin - this._scroll;

        for (let k = 0; k < this._shown.length; k++)
        {
            const x = start + k*this.buttonStep;
            const layout = buttons[this._shown[k]].GetLayout();
            layout.SetOffsetMin(new Vec2(x, 0));
            layout.SetOffsetMax(new Vec2(x + this.buttonSize, this.buttonSize));
        }
    }

    GetScrollRange()
    {
        const width = this._widgets.weaponBar.GetTransform().GetWidth();
        const row = this._shown.length*this.buttonStep - (this.buttonStep - this.buttonSize) + this.stripMargin*2;
        return Math.max(0, row - width);
    }

    // A finger dragged along the strip scrolls it, a tap picks the weapon under it
    UpdateStrip()
    {
        // The width of the strip is known a frame after the screen is laid out
        if (this._widgets.weaponBar.GetTransform().GetWidth() != this._placedWidth)
            this.PlaceWeapons();

        const area = this._strip;
        if (!area)
            return;

        const pressed = area.TakePress();
        const released = area.TakeRelease();
        const width = area.GetFrameWidth();
        const x = (area.GetCursorX() + 1)*0.5*width;

        if (pressed)
            this._press = { x: x, scroll: this._scroll, dragging: false };

        if (this._press && area.IsDown())
        {
            const moved = x - this._press.x;
            if (Math.abs(moved) > this.dragStart)
                this._press.dragging = true;

            if (this._press.dragging)
            {
                this._scroll = Math.min(this.GetScrollRange(), Math.max(0, this._press.scroll - moved));
                this.PlaceWeapons();
            }
        }

        if (released && this._press)
        {
            if (!this._press.dragging)
                this.TapStrip(x);

            this._press = null;
        }
    }

    TapStrip(x)
    {
        const buttons = this._widgets.weaponBar.GetChildren();
        for (let k = 0; k < this._shown.length; k++)
        {
            const offset = buttons[this._shown[k]].GetLayout().GetOffsetMin();
            if (x >= offset.x && x <= offset.x + this.buttonSize)
            {
                if (this._onWeapon)
                    this._onWeapon(this._shown[k]);

                return;
            }
        }
    }

    // selected - index of the weapon in hands, ammo - shots left per weapon, endless - shots are not spent
    SetWeapons(selected, ammo, endless)
    {
        this.Init();

        const buttons = this._widgets.weaponBar.GetChildren();
        const changedEndless = this._endless != endless;
        this._endless = endless;

        for (let i = 0; i < buttons.length && i < ammo.length; i++)
        {
            if (this._ammo[i] !== ammo[i] || changedEndless)
            {
                this._ammo[i] = ammo[i];
                buttons[i].SetCaption(endless ? this.endlessCaption : String(ammo[i]));
                buttons[i].SetTransparency(ammo[i] > 0 || endless ? 1.0 : this.emptyWeaponTransparency);
            }

            if (this._selected != selected)
                buttons[i].GetLayer("selected").SetEnabled(i == selected);
        }

        this._selected = selected;
    }

    // levels - the upgrade level of every weapon: shown on its button
    SetWeaponUpgrades(levels)
    {
        this.Init();

        const buttons = this._widgets.weaponBar.GetChildren();
        for (let i = 0; i < buttons.length && i < levels.length; i++)
        {
            const label = this.FindByName(buttons[i], "upgrade");
            if (label)
                label.SetText(levels[i] > 0 ? "+" + levels[i] : "");
        }
    }

    SetFinishVisible(visible)
    {
        this.Init();
        this._widgets.finishButton.SetEnabled(visible);
    }

    SetDetonateVisible(visible)
    {
        this.Init();
        if (this._widgets.detonateButton.IsEnabled() != visible)
            this._widgets.detonateButton.SetEnabled(visible);
    }

    // An empty text hides the hint
    SetHint(text)
    {
        this.Init();

        this._hintText = text;
        this._widgets.hint.SetEnabled(text != "");
        if (text != "")
            this._widgets.hintLabel.SetText(text);
    }

    GetHint()
    {
        return this._hintText;
    }

    // Plays the shade over the move to the next barrier with the title on it
    ShowStageShade(title)
    {
        this.Init();

        this._widgets.shadeTitle.SetText(title);
        this._widgets.shade.SetEnabled(true);

        const animation = this._widgets.shade.GetComponent("o2::AnimationComponent");
        if (animation)
            animation.RewindAndPlay("show");
    }

    // coins - earned by the level, shown when above zero; toMenu - the button leads back to the menu
    ShowResult(win, stars, share, coins, toMenu)
    {
        this.Init();

        const widgets = this._widgets;
        widgets.resultTitle.SetText(win ? this.winTitle : this.loseTitle);
        widgets.resultPercent.SetText(Math.floor(share*100 + 0.001) + "%");
        widgets.resultCoins.SetText("+" + (coins || 0));
        widgets.resultCoins.SetEnabled(coins > 0);
        const coin = this.FindByName(widgets.result, "coin");
        if (coin)
            coin.SetEnabled(coins > 0);

        widgets.resultButton.SetCaption(toMenu ? this.menuCaption : (win ? this.nextCaption : this.retryCaption));
        widgets.resultButton.GetLayer("win").SetEnabled(win);
        widgets.resultButton.GetLayer("lose").SetEnabled(!win);
        this.LightStars(widgets.resultStars, stars);
        widgets.result.SetEnabled(true);

        const animation = widgets.result.GetComponent("o2::AnimationComponent");
        if (animation)
            animation.RewindAndPlay("show");
    }

    HideResult()
    {
        this.Init();
        this._widgets.result.SetEnabled(false);
    }

    // The strip takes no presses under a panel over the screen
    UpdateStripListener()
    {
        if (!this._stripActor)
            return;

        const free = !this._widgets.menu.IsEnabled() && !this._widgets.cheatPanel.IsEnabled();
        if (this._stripActor.IsEnabled() != free)
            this._stripActor.SetEnabled(free);
    }

    ShowMenu(visible)
    {
        this.Init();
        this._widgets.menu.SetEnabled(visible);
        this.UpdateStripListener();
    }

    IsMenuShown()
    {
        this.Init();
        return this._widgets.menu.IsEnabled();
    }

    SetCoins(coins)
    {
        this.Init();
        this._widgets.menuCoins.SetText(String(coins));
    }

    // tab - campaign, tests or upgrades; page and pages of it
    ShowTab(tab, page, pages)
    {
        this.Init();

        const w = this._widgets;
        w.menuTitle.SetText(this.tabTitles[tab] || "");
        w.pageLabel.SetText((page + 1) + " / " + Math.max(1, pages));
        w.pagePrev.SetEnabled(page > 0);
        w.pageNext.SetEnabled(page + 1 < pages);

        const tabs = w.tabs.GetChildren();
        for (let i = 0; i < tabs.length; i++)
            tabs[i].GetLayer("on").SetEnabled(String(tabs[i].GetName()) == tab);

        w.campaignCards.SetEnabled(tab == "campaign");
        w.testCards.SetEnabled(tab == "tests");
        w.upgradeRows.SetEnabled(tab == "upgrades");
    }

    // cards - for every castle of the list: { stars, locked }; the ones of the page are shown
    ShowCards(tab, page, perPage, cards)
    {
        this.Init();

        const list = (tab == "tests" ? this._widgets.testCards : this._widgets.campaignCards).GetChildren();
        for (let i = 0; i < list.length; i++)
        {
            const shown = i < cards.length && Math.floor(i/perPage) == page;
            list[i].SetEnabled(shown);
            if (!shown)
                continue;

            this.FindByName(list[i], "lock").SetEnabled(cards[i].locked);
            this.LightStars(this.FindByName(list[i], "stars"), cards[i].stars);
        }
    }

    // rows - for every weapon: { title, info, level, maxLevel, price, affordable, locked }
    ShowUpgrades(page, perPage, rows)
    {
        this.Init();

        const list = this._widgets.upgradeRows.GetChildren();
        for (let i = 0; i < list.length; i++)
        {
            const shown = i < rows.length && Math.floor(i/perPage) == page;
            list[i].SetEnabled(shown);
            if (!shown)
                continue;

            const row = rows[i];
            this.FindByName(list[i], "title").SetText(row.title);
            this.FindByName(list[i], "info").SetText(row.info);
            this.LightStars(this.FindByName(list[i], "pips"), row.level);

            const buy = this.FindByName(list[i], "buy");
            const maxed = row.level >= row.maxLevel;
            buy.SetCaption(maxed ? this.maxCaption : String(row.price));
            buy.GetLayer("coin").SetEnabled(!maxed);
            buy.SetTransparency(maxed || !row.affordable ? 0.5 : 1.0);
        }
    }

    ShowCheats(visible)
    {
        this.Init();
        this._widgets.cheatPanel.SetEnabled(visible);
        this.UpdateStripListener();
    }

    SetCheatInfo(text)
    {
        this.Init();
        this._widgets.cheatInfo.SetText(text);
    }

    SetCheatCaption(name, caption)
    {
        this.Init();

        const buttons = this._widgets.cheatGrid.GetChildren();
        for (let i = 0; i < buttons.length; i++)
        {
            if (buttons[i].GetName() == name)
                buttons[i].SetCaption(caption);
        }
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

    Init()
    {
        if (this._ready)
            return;

        this._ready = true;

        const links = ["levelLabel", "badgeButton", "stageLabel", "progress", "percentLabel", "stars", "weaponBar",
                       "finishButton", "detonateButton", "hint", "hintLabel", "shade", "shadeTitle", "result", "resultTitle",
                       "resultPercent", "resultCoins", "resultStars", "resultButton", "menu", "menuTitle", "menuCoins", "tabs",
                       "campaignCards", "testCards", "upgradeRows", "pagePrev", "pageNext", "pageLabel", "playButton",
                       "cheatPanel", "cheatGrid", "cheatInfo"];
        for (let i = 0; i < links.length; i++)
            this._widgets[links[i]] = this.Resolve(this[links[i]]);
    }

    // A link hands its actor over as a plain Actor, without the methods of a label or a button.
    // The same actor found through its parents comes with its real type: it is marked by name for the search
    Resolve(link)
    {
        const actor = link.Get();
        const name = actor.GetName();
        const mark = "#resolving#";

        actor.SetName(mark);
        const typed = this.FindByName(this._actor, mark);
        actor.SetName(name);

        return typed ? typed : actor;
    }

    FindByName(parent, name)
    {
        const children = parent.GetChildren();
        for (let i = 0; i < children.length; i++)
        {
            if (children[i].GetName() == name)
                return children[i];

            const found = this.FindByName(children[i], name);
            if (found)
                return found;
        }

        return null;
    }
}
