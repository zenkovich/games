// The rules of a level as it runs: the stages falling in turn, the pauses, the hints, the input, the view, the loot
GameFlowRules = class GameFlowRules
{
    // Counted by presses: the weapons take the presses themselves
    TakeFieldTap()
    {
        this._fieldDown = !!(this._field && this._field.IsDown());
        const presses = this._field ? this._field.GetPressCount() : 0;
        const tapped = this._fieldPresses !== undefined && presses > this._fieldPresses;
        this._fieldPresses = presses;
        return tapped;
    }

    // One tap skips the fly-in, falls, shows, holds and travel up to the next shot; true if a tap was taken
    HurryFlight()
    {
        const skippable = ["intro", "show", "moving", "hold", "falling"];
        if (skippable.indexOf(this._state) < 0)
            return false;

        this._skipAll = true;
        this.SkipAhead();
        return true;
    }

    SkipAhead()
    {
        if (!this._skipAll)
            return;

        if (this._state == "won" || this._state == "lost" || (this._state == "play" && this._falls.length == 0))
        {
            this._skipAll = false;
            return;
        }

        if (this._director && this._director.IsShowPlaying())
            this._director.StopShow();

        for (const fall of this._falls)
            fall.left = 0;

        if (this._state == "hold")
        {
            this._holdTimer = 0;
            this._holdTime = Math.max(this._holdTime || 0, this.holdSkip);
        }

        if (this._state == "moving" && this._move && this._move.seconds)
            this._move.time = this._move.seconds;
    }

    PlayRules(dt)
    {
        const count = this._weapons.GetWeaponsCount();
        const armed = this._weapons.GetArmedCharges();

        const selected = this._weapons.GetSelectedWeapon();
        if (this._weapons.GetAmmo(selected) == 0 && !this._weapons.IsAiming() && !this._endless)
        {
            const weakest = this.WeakestWeapon();
            if (weakest >= 0)
                this._weapons.SelectWeapon(weakest);
        }

        const controlled = String(this._weapons.GetControlHint()) != "" || this._weapons.IsFollowingShot();

        this.UpdateStages(dt, controlled);
        if (this._state != "play")
            return;

        const landed = this._weapons.GetFlyingProjectiles() - armed == 0;
        const empty = this._weapons.GetTotalAmmo() == 0 && !this._endless;

        if (empty && armed > 0)
        {
            this._chargesTimer += dt;
            if (this._chargesTimer >= this.chargesWait)
                this._weapons.DetonateCharges();
        }

        if (this.LeftCount() == 0)
        {
            this._timer += dt;
            if (this._timer >= this.winDelay && !controlled)
            {
                this._timer = -1e9;
                this.PlayShow(GameFlow.T(this._bonusLevel ? "Все сокровища наши!" : "Полный разгром"),
                              () => this.Finish(true));
            }
        }
        else if (empty && armed == 0 && (landed || this._emptyTimer >= this.lostShotWait) &&
                 this._castle.GetLitCount() == 0)
        {
            // Fire and acid go on eating the castle after the last shot: judged once it stops giving way
            const done = this.DoneShare();
            if (done > this._judgeMark + 1e-3)
            {
                this._judgeMark = done;
                this._timer = 0;
            }

            const eating = this._castle.GetBurningCount() > 0 || this._weapons.GetCorrodingPieces() > 0;
            this._timer += dt;
            // A bonus level is never lost: with the shots out, the coins taken are the prize
            if (this._timer >= (eating ? this.burnStall : this.settleDelay))
                this.Finish(this._bonusLevel);
        }
        else
        {
            this._timer = 0;
            this._judgeMark = this.DoneShare();
        }

        // A shot sent over the hills is not waited for long once the ammo is out
        this._emptyTimer = empty && armed == 0 ? this._emptyTimer + dt : 0;
    }

    // Every stage's way to its fall summed up: grows while anything still gives way
    DoneShare()
    {
        let done = 0;
        for (let k = 0; k < this._taken.length; k++)
            done += this._taken[k] ? 1 : Math.min(1, this._shares[k] || 0);

        return done;
    }

    LevelDone()
    {
        return this._taken.length > 0 && this.LeftCount() == 0;
    }

    LeftCount()
    {
        return this._taken.filter((t) => !t).length;
    }

    LevelShare()
    {
        const count = this._taken.length;
        if (count == 0)
            return 0;

        const taken = count - this.LeftCount();
        return Math.min(1, (taken + (this._taken[this._stage] ? 0 : this._share))/count);
    }

    UpdateStages(dt, controlled)
    {
        // Every standing stage counts what is knocked off it, in turn or not; the one in play shows its way
        for (let k = 0; k < this._taken.length; k++)
        {
            if (this._taken[k])
                continue;

            let progress = this._castle.GetStageProgress(k, this._goal);
            // A bonus stage with chests is taken once they are all open, whatever still stands
            const chests = this._bonusLevel ? this._castle.GetStageChests(k) : 0;
            if (chests > 0)
            {
                const left = this._castle.GetStageChestsLeft(k);
                progress = Math.max(progress, left == 0 ? 1 : 0.95*(1 - left/chests));
            }

            this._shares[k] = progress;
            if (k == this._stage)
                this._share = progress;

            if (progress >= 1 && !controlled && !this.IsFalling(k))
                this.StartFall(k);
        }
    }

    // Finished off in beats: the decisive hit plays out, the charges at its foot go off, it comes down
    StartFall(index)
    {
        this._falls.push({ stage: index, phase: "settle", left: this.settleTime });
        if (index == this._stage)
        {
            this._state = "falling";
            this.UpdateInput();
        }
    }

    IsFalling(index)
    {
        return this._falls.some((f) => f.stage == index);
    }

    UpdateStageFlash(realDt)
    {
        if (!(this._flashLeft > 0))
            return;

        this._flashLeft -= realDt;
        if (this._flashLeft > 0)
            return;

        if (this._state != "play")
        {
            this._flashLeft = 0.2;
            return;
        }

        this._castle.FlashStage(this._stage);
    }

    UpdateFalls(realDt)
    {
        for (let i = this._falls.length - 1; i >= 0; i--)
        {
            const fall = this._falls[i];
            fall.left -= realDt;
            if (fall.left > 0)
                continue;

            if (fall.phase == "settle")
            {
                fall.phase = "burst";
                fall.left = this.burstDelay;
                this._castle.BurstStage(fall.stage);
                if (this.PlayCollapse)
                    this.PlayCollapse(fall.stage);

                continue;
            }

            this._falls.splice(i, 1);
            if (this._state == "falling" && fall.stage == this._stage)
                this._state = "play";

            this.TakeStage(fall.stage);
        }
    }

    // No shots meanwhile; a tap on the field cuts the calm part short
    Hold(seconds)
    {
        this._state = "hold";
        this._holdTimer = seconds;
        this._holdTime = 0;
        this.UpdateInput();
    }

    UpdateHold(realDt, tap)
    {
        this._holdTimer -= realDt;
        this._holdTime += realDt;
        // A tornado that took the stage rages on in front of the camera till it dies down
        const tapped = tap && this._holdTime >= this.holdSkip;
        if ((this._holdTimer > 0 && !tapped) || this._castle.IsTornadoActive())
            return;

        this._state = "play";
        if (this.LeftCount() > 0)
            this.MoveToStage(this._taken.indexOf(false));
        else
            this.UpdateInput();
    }

    TakeStage(index)
    {
        if (this._taken[index])
            return;

        this._taken[index] = true;
        const wait = this._castle.CollapseStage(index);
        this.DuckMusic(2.2);
        this.Sound("stage");
        this.Haptic("success");

        const last = this.LeftCount() == 0;
        if (last)
        {
            this._timer = 0;
            this.UpdateInput();
            return;
        }

        // A stage knocked down before its turn falls where it stands; the HUD reports it when it turns taken
        if (index != this._stage)
            return;

        const info = this._stages[index] || {};
        const caption = info.fall ? GameFlow.T(info.fall) : GameFlow.T("{0} — взято!", this.StageName(info));

        // The first fall of a level is shown in slow motion; later ones are only held on
        if (this._showTimer > this.showGap && !this._weapons.IsFollowingShot())
            this.PlayShow(caption, () => this.Hold(this.holdTime), index);
        else
            this.Hold(wait + this.holdTime);
    }

    UpdateHud()
    {
        const count = this._weapons.GetWeaponsCount();
        const ammo = [];
        for (let i = 0; i < count; i++)
            ammo.push(this._weapons.GetAmmo(i));

        // The stars are for the shots left, so the bar shows no star marks
        this._hud.SetProgress(this.LevelShare(), [2, 2, 2]);
        this.ShowStages();
        this._hud.SetWeapons(this._weapons.GetSelectedWeapon(), ammo, this._endless || this._mode == "test");
        this._hud.SetWeaponsReady(!this._weapons.IsFireBlocked() || this._weapons.IsBursting(),
                                  this._weapons.GetReloadShare());
        this._hud.SetBonusesReady(this._state == "play" && !this._taken[this._stage] && !this.IsFalling(this._stage));
        this.CountShots(ammo);

        const playing = this._state == "play";
        const armed = this._weapons.GetArmedCharges();
        const control = String(this._weapons.GetControlHint());
        this._hud.SetAction("detonate", armed > 0 && playing);
        this._hud.SetAction("release", this._weapons.IsHookActive() && playing);
        this.UpdateHint(armed, control);
        if (this._coaching && this._coaching.name == "aim" && this._weapons.GetShotsFired() > 0)
            this.EndCoach("aim");

        this.UpdateInput();
    }

    ShowStages()
    {
        if (!this._hud.SetStages)
            return;

        const stages = this._stages.map((info, i) => ({ name: this.StageName(info), kind: info.kind,
                                                         taken: !!this._taken[i], share: this._shares[i] || 0 }));
        const share = this._taken[this._stage] ? 1 : this._share;
        this._hud.SetStages(stages, Math.min(this._stage, Math.max(0, stages.length - 1)), share);
    }

    // The Russian name is the table key; translated at call time
    StageName(info)
    {
        return info.name ? GameFlow.T(info.name) : GameFlow.T("Этап {0}", info.number || 1);
    }

    UpdateHint(armed, control)
    {
        let hint = "";
        if (this._state == "intro")
            hint = this.hints.tapStart;
        else if (["show", "moving", "hold", "falling"].indexOf(this._state) >= 0 && !this._skipAll)
            hint = this.hints.tapSkip;
        else if (control == "pull")
            hint = this.hints.pull;
        else if (control == "split")
            hint = this.hints.split;
        else if (armed > 0)
            hint = this.hints.charges;
        else if (this._hardHint > 0 && this._state == "play")
            hint = this.hints.hard;
        else if (this._state == "play" && this._weapons.GetShotsFired() == 0 && this._mode == "campaign")
            hint = this._level == 1 ? this.hints.start : (this._level == 2 ? this.hints.orbit : "");

        hint = hint && !this._coaching ? GameFlow.T(hint) : "";

        if (hint != this._hud.GetHint())
            this._hud.SetHint(hint);
    }

    UpdateInput()
    {
        const orbiting = this._director && this._director.IsOrbiting();
        const showing = this._director && this._director.IsShowPlaying() && this._state != "intro";
        const won = this._state == "play" && this.LevelDone();
        const free = (this._state == "play" || this._state == "intro") && !won && !this._cheats && !this._paused &&
                     !this._tapHold && !this.IsCoachWaiting() &&
                     !this._hud.IsMenuShown() && !this._hud.IsResultShown() && !orbiting && !showing;
        if (this._director)
        {
            const orbit = this._state == "play" && !this._paused && !this._weapons.IsFollowingShot();
            if (this._orbitFree !== orbit)
            {
                this._orbitFree = orbit;
                this._director.orbitEnabled = orbit;
            }
        }

        if (this._inputFree !== free)
        {
            this._inputFree = free;
            this._weapons.SetInputEnabled(free);
        }
    }

    UpdateView()
    {
        const selected = this._weapons.GetSelectedWeapon();
        if (!this._viewAnimation)
            return;

        const view = this._levelView || this.weaponViews[this._titles[selected]] || this.defaultView;
        this._lastSelected = selected;
        if (view == this._viewName)
            return;

        this._viewName = view;
        this._viewAnimation.BlendTo(view, this.viewBlend);
    }

    UpdateLoot()
    {
        if (typeof this._castle.TakeLootEvents != "function")
            return;

        const text = String(this._castle.TakeLootEvents());
        if (!text || text == "[]")
            return;

        let events = [];
        try { events = JSON.parse(text); } catch (error) { return; }

        const progress = this.LoadProgress();
        const aspect = this._hud.GetAspect();
        for (let i = 0; i < events.length; i++)
        {
            const e = events[i];
            const coins = Math.max(0, Math.round(e.coins || 0));
            progress.coins = (progress.coins || 0) + coins;
            this._chestCoins += coins;
            const x = this._director ? this._director.ProjectX(e.x, e.y, e.z, aspect) : 0;
            const y = this._director ? this._director.ProjectY(e.x, e.y, e.z, aspect) : 0;
            this._hud.SetCoins(progress.coins);
            this._hud.FlyCoins(x, y, coins);
            this._hud.ShowToast("+" + coins);
            this.Sound("chest");
            this.Sound("coins", 0.8);
            this.Haptic("success");
        }

        this.WriteProgress(progress);
    }
};
