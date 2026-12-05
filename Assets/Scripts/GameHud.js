// The battle screen: level badge, destruction bar with stars, barrier counter, weapon buttons, hints,
// the detonation button, the shade between barriers, the result window and the cheats panel. It only
// shows what GameFlow tells it and reports the presses back through the bound callbacks
GameHud = class GameHud extends o2.Component
{
    constructor()
    {
        super();

        this.levelLabel = new o2.LinkRefLabel();     // Label with the level number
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
        this.resultStars = new o2.LinkRefWidget();   // Parent of the stars of the result window, in order
        this.resultButton = new o2.LinkRefButton();

        this.cheatPanel = new o2.LinkRefWidget();    // Panel of the cheats over the whole screen
        this.cheatGrid = new o2.LinkRefWidget();     // Parent of its buttons, named by the cheats
        this.cheatInfo = new o2.LinkRefLabel();

        this.winTitle = "Замок пал!";
        this.loseTitle = "Замок устоял";
        this.nextCaption = "Дальше";
        this.retryCaption = "Ещё раз";
        this.endlessCaption = "∞";
        this.emptyWeaponTransparency = 0.45; // How faded a weapon button without ammo is
        this.buttonSize = 124;               // Side of a weapon button
        this.buttonStep = 136;               // Distance between the weapon buttons
        this.rowStep = 134;                  // Distance between the rows of weapon buttons
        this.buttonsInRow = 5;

        this._ready = false;
        this._widgets = {};
        this._onWeapon = null;
        this._onResult = null;
        this._onFinish = null;
        this._onDetonate = null;
        this._percent = -1;
        this._ammo = [];
        this._selected = -1;
        this._hintText = "";
        this._endless = false;
    }

    // onWeapon(index) - a weapon button was pressed, onResult() - the button of the result window,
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

    // available - is every weapon of the battery available in this level: their buttons stand in rows
    // of a few, centered, from the bottom up; the rest are hidden
    LayoutWeapons(available)
    {
        this.Init();

        const buttons = this._widgets.weaponBar.GetChildren();
        const shown = [];
        for (let i = 0; i < buttons.length; i++)
        {
            const visible = i < available.length && available[i];
            buttons[i].SetEnabled(visible);
            if (visible)
                shown.push(buttons[i]);
        }

        const rows = Math.ceil(shown.length/this.buttonsInRow);
        for (let i = 0; i < shown.length; i++)
        {
            const row = Math.floor(i/this.buttonsInRow);
            const inRow = Math.min(this.buttonsInRow, shown.length - row*this.buttonsInRow);
            const column = i - row*this.buttonsInRow;
            const x = (column - (inRow - 1)*0.5)*this.buttonStep - this.buttonSize*0.5;
            const y = (rows - 1 - row)*this.rowStep;

            const layout = shown[i].GetLayout();
            layout.SetOffsetMin(new Vec2(x, y));
            layout.SetOffsetMax(new Vec2(x + this.buttonSize, y + this.buttonSize));
        }

        this._ammo = [];
        this._selected = -1;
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

    ShowResult(win, stars, share)
    {
        this.Init();

        const widgets = this._widgets;
        widgets.resultTitle.SetText(win ? this.winTitle : this.loseTitle);
        widgets.resultPercent.SetText(Math.floor(share*100 + 0.001) + "%");
        widgets.resultButton.SetCaption(win ? this.nextCaption : this.retryCaption);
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

    ShowCheats(visible)
    {
        this.Init();
        this._widgets.cheatPanel.SetEnabled(visible);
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

        const links = ["levelLabel", "stageLabel", "progress", "percentLabel", "stars", "weaponBar", "finishButton",
                       "detonateButton", "hint", "hintLabel", "shade", "shadeTitle", "result", "resultTitle", "resultPercent",
                       "resultStars", "resultButton", "cheatPanel", "cheatGrid", "cheatInfo"];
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
