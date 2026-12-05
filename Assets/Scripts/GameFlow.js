// Rules of the battle: builds the castle of the level, frames it with the camera, watches the
// destruction and the ammo, decides the win or the defeat and moves to the next level
GameFlow = class GameFlow extends o2.Component
{
    constructor()
    {
        super();

        this.castle = new o2.LinkRefActor();  // Actor with the Castle component
        this.battery = new o2.LinkRefActor(); // Actor with the WeaponController component
        this.player = new o2.LinkRefActor();  // Root of the camera and the battery, moved to frame the castle
        this.hud = new o2.LinkRefActor();     // Actor with the GameHud script

        this.startLevel = 1;
        this.startSeed = 1;
        this.seedStep = 7919;        // Added to the seed with every won level

        this.winShare = 0.5;         // Destroyed share of the castle that wins the level and gives a star
        this.twoStarsShare = 0.7;
        this.threeStarsShare = 0.9;
        this.settleDelay = 3.0;      // Seconds after the last shot has landed before the level is judged
        this.winDelay = 1.5;         // Seconds the full destruction is shown before the result window

        this.cameraFov = 64;         // Vertical view angle of the 3D camera, degrees
        this.cameraBack = 800;       // How far behind the player root the camera stands
        this.cameraHeight = 320;     // Height of the camera above the ground
        this.viewMargin = 1.15;      // The view at the castle front is this much wider than the castle
        this.topViewAngle = 27;      // Angle above the horizon the castle top may reach, degrees
        this.minDistance = 1900;     // Closest the camera comes to the castle front
        this.maxDistance = 3200;

        this._level = 1;
        this._seed = 1;
        this._state = "play";
        this._timer = 0;
        this._castle = null;
        this._weapons = null;
        this._hud = null;
    }

    OnStart()
    {
        this._castle = this.castle.Get().GetComponent("Castle");
        this._weapons = this.battery.Get().GetComponent("WeaponController");
        this._hud = this.hud.Get().GetComponent(GameHud).GetInstance();

        this._hud.Bind((index) => this.SelectWeapon(index), () => this.NextLevel(), () => this.Finish(true));

        this._level = this.startLevel;
        this._seed = this.startSeed;
        this.StartLevel();
    }

    Update(dt)
    {
        const share = this._castle.GetDestruction();
        const count = this._weapons.GetWeaponsCount();

        let ammo = [];
        for (let i = 0; i < count; i++)
            ammo.push(this._weapons.GetAmmo(i));

        this._hud.SetProgress(share, [this.winShare, this.twoStarsShare, this.threeStarsShare]);
        this._hud.SetWeapons(this._weapons.GetSelectedWeapon(), ammo);

        if (this._state != "play")
            return;

        if (this._weapons.GetShotsFired() > 0)
            this._hud.SetHintVisible(false);

        this._hud.SetFinishVisible(share >= this.winShare);

        // An empty weapon hands over to the next loaded one
        if (ammo[this._weapons.GetSelectedWeapon()] == 0 && !this._weapons.IsAiming())
        {
            for (let i = 0; i < count; i++)
            {
                if (ammo[i] > 0)
                {
                    this._weapons.SelectWeapon(i);
                    break;
                }
            }
        }

        const landed = this._weapons.GetFlyingProjectiles() == 0;
        if (share >= this.threeStarsShare)
        {
            this._timer += dt;
            if (this._timer >= this.winDelay)
                this.Finish(true);
        }
        else if (this._weapons.GetTotalAmmo() == 0 && landed)
        {
            this._timer += dt;
            if (this._timer >= this.settleDelay)
                this.Finish(share >= this.winShare);
        }
        else
            this._timer = 0;
    }

    SelectWeapon(index)
    {
        if (this._state == "play" && this._weapons.GetAmmo(index) > 0)
            this._weapons.SelectWeapon(index);
    }

    StartLevel()
    {
        this._castle.Generate(this._seed, this._level);

        this._weapons.ClearProjectiles();
        this._weapons.RefillAmmo();
        this._weapons.SelectWeapon(0);
        this._weapons.SetInputEnabled(true);

        this._hud.HideResult();
        this._hud.SetFinishVisible(false);
        this._hud.SetHintVisible(this._level == this.startLevel);
        this._hud.SetLevel(this._level);

        this.FrameCastle();

        this._state = "play";
        this._timer = 0;
    }

    Finish(win)
    {
        if (this._state != "play")
            return;

        this._state = win ? "won" : "lost";
        this._weapons.SetInputEnabled(false);
        this._hud.SetFinishVisible(false);
        this._hud.SetHintVisible(false);

        const share = this._castle.GetDestruction();
        const stars = this._hud.CountStars(share, [this.winShare, this.twoStarsShare, this.threeStarsShare]);
        this._hud.ShowResult(win, stars, share);
    }

    // The button of the result window: a won level leads to a new castle, a lost one is replayed
    NextLevel()
    {
        if (this._state == "play")
            return;

        if (this._state == "won")
        {
            this._level++;
            this._seed += this.seedStep;
        }

        this.StartLevel();
    }

    // Moves the player back until the castle fits the view by its width and by its height
    FrameCastle()
    {
        const halfWidthTan = Math.tan(this.cameraFov*0.5*Math.PI/180)*this._hud.GetAspect();

        const byWidth = this._castle.GetWidth()*0.5*this.viewMargin/halfWidthTan;
        const byHeight = (this._castle.GetHeight() - this.cameraHeight)/Math.tan(this.topViewAngle*Math.PI/180);
        const distance = Math.min(this.maxDistance, Math.max(this.minDistance, byWidth, byHeight));

        const front = this.castle.Get().GetTransform().GetPositionY() - this._castle.GetDepth()*0.5;
        this.player.Get().GetTransform().SetPositionY(front - distance + this.cameraBack);
    }
}
