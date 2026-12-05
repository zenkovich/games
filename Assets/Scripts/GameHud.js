// The battle screen: level badge, destruction bar with stars, weapon buttons, the result window.
// It only shows what GameFlow tells it and reports the presses back through the bound callbacks
GameHud = class GameHud extends o2.Component
{
    constructor()
    {
        super();

        this.levelLabel = new o2.LinkRefLabel();     // Label with the level number
        this.progress = new o2.LinkRefHorizontalProgress(); // Bar of the destruction
        this.percentLabel = new o2.LinkRefLabel();   // Label with the destruction percent
        this.stars = new o2.LinkRefWidget();         // Parent of the star marks on the bar, in order
        this.weaponBar = new o2.LinkRefWidget();     // Parent of the weapon buttons, in the order of the weapons
        this.finishButton = new o2.LinkRefButton();  // Button that ends a won level early
        this.hint = new o2.LinkRefWidget();          // Shown until the first shot

        this.result = new o2.LinkRefWidget();        // The result window
        this.resultTitle = new o2.LinkRefLabel();
        this.resultPercent = new o2.LinkRefLabel();
        this.resultStars = new o2.LinkRefWidget();   // Parent of the stars of the result window, in order
        this.resultButton = new o2.LinkRefButton();

        this.winTitle = "Замок пал!";
        this.loseTitle = "Замок устоял";
        this.nextCaption = "Дальше";
        this.retryCaption = "Ещё раз";
        this.emptyWeaponTransparency = 0.45; // How faded a weapon button without ammo is

        this._ready = false;
        this._widgets = {};
        this._onWeapon = null;
        this._onResult = null;
        this._onFinish = null;
        this._percent = -1;
        this._ammo = [];
        this._selected = -1;
    }

    // onWeapon(index) - a weapon button was pressed, onResult() - the button of the result window,
    // onFinish() - the early finish button
    Bind(onWeapon, onResult, onFinish)
    {
        this.Init();

        this._onWeapon = onWeapon;
        this._onResult = onResult;
        this._onFinish = onFinish;

        const buttons = this._widgets.weaponBar.GetChildren();
        for (let i = 0; i < buttons.length; i++)
        {
            const index = i;
            buttons[i].onClick = () => { if (this._onWeapon) this._onWeapon(index); };
        }

        this._widgets.resultButton.onClick = () => { if (this._onResult) this._onResult(); };
        this._widgets.finishButton.onClick = () => { if (this._onFinish) this._onFinish(); };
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

    // share - destroyed part of the castle 0..1, thresholds - shares that give one, two and three stars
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

    // selected - index of the weapon in hands, ammo - shots left per weapon
    SetWeapons(selected, ammo)
    {
        this.Init();

        const buttons = this._widgets.weaponBar.GetChildren();
        for (let i = 0; i < buttons.length && i < ammo.length; i++)
        {
            if (this._ammo[i] !== ammo[i])
            {
                this._ammo[i] = ammo[i];
                buttons[i].SetCaption(String(ammo[i]));
                buttons[i].SetTransparency(ammo[i] > 0 ? 1.0 : this.emptyWeaponTransparency);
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

    SetHintVisible(visible)
    {
        this.Init();
        this._widgets.hint.SetEnabled(visible);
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

        const links = ["levelLabel", "progress", "percentLabel", "stars", "weaponBar", "finishButton", "hint",
                       "result", "resultTitle", "resultPercent", "resultStars", "resultButton"];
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
