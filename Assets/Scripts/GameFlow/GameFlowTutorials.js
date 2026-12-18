// Tutorials: each shown once, kept in the progress; one at a time, the next waits in the queue
GameFlowTutorials = class GameFlowTutorials
{
    TutorialDone(name)
    {
        return !!(this.LoadProgress().tutorials || {})[name];
    }

    MarkTutorial(name)
    {
        const progress = this.LoadProgress();
        progress.tutorials = progress.tutorials || {};
        progress.tutorials[name] = true;
        this.WriteProgress(progress);
    }

    // step: { name, title, text, icon, target | area, wait, free, then, again, aim, side ("below"), show, hideBonuses }
    Coach(step)
    {
        if ((!step.again && this.TutorialDone(step.name)) || (this._coaching && this._coaching.name == step.name) ||
            this._coachQueue.some((s) => s.name == step.name))
            return;

        this._coachQueue.push(step);
        this.NextCoach();
    }

    NextCoach()
    {
        if (this._coaching || this._coachQueue.length == 0)
            return;

        const step = this._coachQueue.shift();
        this._coaching = step;
        if (step.show)
            step.show();

        this._hud.ShowCoach(step, () =>
        {
            this._coaching = null;
            if (!step.again)
                this.MarkTutorial(step.name);
            if (step.then)
                step.then();

            this.UpdateInput();
            this.NextCoach();
        });
        this.UpdateInput();
    }

    EndCoach(name)
    {
        if (!this._coaching || this._coaching.name != name)
            return;

        const step = this._coaching;
        this._hud.HideCoach();
        this._coaching = null;
        if (!step.again)
            this.MarkTutorial(name);

        this.UpdateInput();
        this.NextCoach();
    }

    ClearCoach()
    {
        this._coachQueue = [];
        this._delayedCoach = null;
        if (this._coaching)
            this._hud.HideCoach();

        this._coaching = null;
    }

    // Every step but the free ones takes the game's input
    IsCoachWaiting()
    {
        return !!(this._coaching && !this._coaching.free);
    }

    BattleTutorials()
    {
        if (this._mode != "campaign")
            return;

        const T = GameFlow.T;
        const w = this._hud._w;
        if (this._level == 1)
            this.Coach({ name: "aim", text: T("Потяни назад, прицелься и отпусти — ядро полетит в замок"),
                         area: "field", free: true, wait: false });

        if (this._stages.length >= 2)
            this.Coach({ name: "stages", title: T("Этапы"), target: () => this._hud.StageMarks(), wait: true,
                text: T("Замок берут по этапам. Разрушь подсвеченные строения — и орудие двинется к следующим") });

        const available = [];
        for (let i = 0; i < this._titles.length; i++)
        {
            if (this._weapons.IsWeaponAvailable(i) && this._weapons.GetAmmo(i) > 0)
                available.push(i);
        }

        if (available.length >= 2 && this.NewWeapon() < 0)
            this.Coach({ name: "select", title: T("Орудия"), target: () => this._hud.WeaponButtons(), wait: false,
                         text: T("Здесь все твои орудия. Нажми на любое, чтобы выстрелить им") });

        // A new bonus waits for a calm moment: see UpdateBonusCoach
        this._coachCalm = 0;
        this._weaponTaught = false;
        this.WeaponTutorials();
    }

    // Without charges the bonus gets the config gift, and the tap uses it
    BonusTutorials()
    {
        if (this._mode != "campaign")
            return;

        const T = GameFlow.T;
        const config = this.BonusConfig();
        const kinds = this.bonusKinds.filter((kind) => this.BonusOpen(kind) && !this.TutorialDone("bonus_new_" + kind))
            .sort((a, b) => config.from[a] - config.from[b]);
        for (const kind of kinds)
        {
            const gift = this.BonusCharges(kind) <= 0 ? config.gift : 0;
            this.Coach({ name: "bonus_new_" + kind, title: T("Новый бонус: {0}!", T(this.bonusNames[kind])),
                         icon: this.bonusArt[kind], wait: false, target: () => this._hud.BonusButton(kind),
                         show: () =>
                         {
                             if (gift > 0 && this.BonusCharges(kind) <= 0)
                                 this.AddBonus(kind, gift);

                             this.ShowBonuses();
                         },
                         text: T(this.bonusDescriptions[kind]) + ". " +
                               T(gift > 0 ? "Держи в подарок — нажми, чтобы применить" : "Нажми, чтобы применить") });
        }
    }

    // First weapon bought and not learned yet, with shots, -1 if none; a lent one is not taught until it is bought, the
    // bonus nuke is taught by its button
    NewWeapon()
    {
        if (this._mode != "campaign" || this._allWeapons)
            return -1;

        // Asked every frame: learned weapons are cached to skip reading the saves
        this._learned = this._learned || {};
        let tutorials = null;
        for (let i = 0; i < this._titles.length; i++)
        {
            const title = this._titles[i];
            if (title == "cannon" || this._learned[title] || (this._bonusNuke && this._bonusNuke.index == i) ||
                (this._trial && this._trial[title]) || !this._weapons.IsWeaponAvailable(i) ||
                this._weapons.GetAmmo(i) <= 0)
                continue;

            tutorials = tutorials || this.LoadProgress().tutorials || {};
            if (tutorials["fire_" + title] || tutorials["weapon_" + title])
            {
                this._learned[title] = true;
                continue;
            }

            return i;
        }

        return -1;
    }

    // Dock button first, then the field for a shot; each step ends when the player has done it
    WeaponTutorials()
    {
        const index = this.NewWeapon();
        if (index < 0 || this._state != "play")
            return;

        const T = GameFlow.T;
        const title = this._titles[index];
        const name = T(this.names[title] || title);
        const how = { harpoon: "Держи палец — лебёдка тянет, тап по орудию отпускает",
                      cluster: "Тапни в полёте — снаряд разлетится",
                      mine: "Мины липнут к стенам: жми «Взорвать»", gatling: "Держи палец — орудие бьёт очередью",
                      flamethrower: "Держи палец — струя огня" };
        this._weaponTaught = true;
        this.Coach({ name: "pick_" + title, title: T("Новое орудие: {0}!", name),
                     icon: WeaponIcon(title), wait: false,
                     hideBonuses: true,
                     target: () => this._hud.WeaponButton(index), show: () => this._hud.RevealSlot(index),
                     text: T(this.descriptions[title] || "") + ". " + T("Нажми на него, чтобы взять в руки") });

        const fire = { name: "fire_" + title, area: "field", free: true, wait: false, index: index, side: "below",
                       hideBonuses: true, aim: () => this.AimBox(),
                       text: T("Теперь выстрели: потяни, прицелься и отпусти") +
                             (how[title] ? ". " + T(how[title]) : "") };
        fire.show = () =>
        {
            // Picked before, in a battle left halfway: it is in the hands again
            if (this._weapons.GetSelectedWeapon() != index)
                this._weapons.SelectWeapon(index);

            this.MarkTutorial("select");

            fire.ammo = this._weapons.GetAmmo(index);
        };
        this.Coach(fire);
    }

    // Stage box on screen, -1..1 from the middle; a lobbing weapon's high camera puts it elsewhere than the low one
    AimBox()
    {
        if (!this._director || !this._castle || this._stage === undefined || this._stage < 0)
            return null;

        const b = this.TargetBox(this._stage);
        const aspect = this._hud.GetAspect();
        const box = { left: 1e9, bottom: 1e9, right: -1e9, top: -1e9 };
        for (const x of [b.x - b.width*0.5, b.x + b.width*0.5])
            for (const y of [b.front, b.back])
                for (const z of [b.base, b.base + b.height])
                {
                    const px = this._director.ProjectX(x, y, z, aspect), py = this._director.ProjectY(x, y, z, aspect);
                    box.left = Math.min(box.left, px);
                    box.right = Math.max(box.right, px);
                    box.bottom = Math.min(box.bottom, py);
                    box.top = Math.max(box.top, py);
                }

        return box;
    }

    UpdateLearning(realDt)
    {
        const step = this._coaching;
        if (!step)
        {
            if (this._state == "play" && this._coachQueue.length == 0 && this.NewWeapon() >= 0)
                this.WeaponTutorials();
            else
                this.UpdateBonusCoach(realDt);

            return;
        }

        this._coachCalm = 0;

        if (step.name.indexOf("pick_") == 0)
        {
            const index = this._titles.indexOf(step.name.substr(5));
            if (index >= 0 && this._weapons.GetSelectedWeapon() == index && this._state == "play")
                this.EndCoach(step.name);
        }
        else if (step.name.indexOf("fire_") == 0 && step.ammo !== undefined &&
                 this._weapons.GetAmmo(step.index) < step.ammo)
            this.EndCoach(step.name);
    }

    // Taught after a shot once the battle is calm (no shot in the air, move or show); later after a weapon tutorial
    UpdateBonusCoach(realDt)
    {
        if (this._mode != "campaign" || this._state != "play" || this._coachQueue.length > 0)
            return;

        const w = this._weapons;
        const busy = this._paused || this._move || w.GetShotsFired() == 0 || w.IsFollowingShot() || w.IsBursting() ||
            w.GetFlyingProjectiles() - w.GetArmedCharges() > 0 || (this._director && this._director.IsShowPlaying());
        if (busy)
        {
            this._coachCalm = 0;
            return;
        }

        this._coachCalm = (this._coachCalm || 0) + realDt;
        if (this._coachCalm < (this._weaponTaught ? this.bonusCoachAfterWeapon : this.bonusCoachDelay))
            return;

        if (this.bonusKinds.some((kind) => this.BonusOpen(kind) && !this.TutorialDone("bonus_new_" + kind)))
            this.BonusTutorials();
    }

    // The hole over an offer's button waits for the purchase: the first upgrade from the first win on, then the first
    // weapon to buy
    OfferTutorial(win)
    {
        if (!win || this._mode != "campaign")
            return;

        const T = GameFlow.T;
        let row = -1;
        let step = null;
        if (!this.TutorialDone("upgrade_offer") && !this.TutorialDone("upgrade"))
        {
            row = this._offerRows.findIndex((o) => o.owned && o.affordable && o.level < o.maxLevel);
            step = { name: "upgrade_offer", title: T("Улучшение"),
                     text: T("Монет хватает на улучшение. Нажми: сильнее удар, точнее и больше выстрелов") };
        }

        if (row < 0 && !this.TutorialDone("buy_offer"))
        {
            row = this._offerRows.findIndex((o) => !o.owned && o.affordable);
            step = { name: "buy_offer", title: T("Новое орудие!"),
                     text: T("Монет хватает на новое орудие. Нажми, чтобы купить") };
        }

        if (row < 0)
            return;

        const at = row;
        step.wait = false;
        step.icon = this._offerRows[at].icon;
        step.target = () => this._hud.OfferButton(at);
        this._delayedCoach = { left: this.offerCoachDelay, step: step };
    }

    // A purchase from the offers is what their tutorial asks for, shown yet or not
    LearnOffer(upgrade)
    {
        const names = upgrade ? ["upgrade_offer", "upgrade_tab", "upgrade"] : ["buy_offer"];
        if (this._delayedCoach && names.includes(this._delayedCoach.step.name))
            this._delayedCoach = null;

        if (this._coaching && names.includes(this._coaching.name))
            this.EndCoach(this._coaching.name);

        for (const name of names)
            this.MarkTutorial(name);
    }

    UpdateDelayedCoach(realDt)
    {
        const delayed = this._delayedCoach;
        if (!delayed)
            return;

        delayed.left -= realDt;
        if (delayed.left > 0)
            return;

        this._delayedCoach = null;
        if (this._state == "won" && this._hud.IsResultShown())
            this.Coach(delayed.step);
    }

    MenuTutorials()
    {
        const progress = this.LoadProgress();
        if (this.TutorialDone("upgrade") || (progress.level || 1) < 2)
            return;

        let row = -1;
        for (let i = 0; i < this._titles.length && row < 0; i++)
        {
            const shop = this.ShopRow(i, progress);
            if (shop.owned && shop.level < shop.maxLevel && shop.affordable)
                row = i;
        }

        if (row < 0)
            return;

        const T = GameFlow.T;
        if (this._tab != "arsenal")
        {
            this.Coach({ name: "upgrade_tab", target: this._hud._w.tabArsenal, wait: false,
                         text: T("Монет хватает на улучшение. Открой Арсенал") });
            return;
        }

        this.EndCoach("upgrade_tab");
        this.MarkTutorial("upgrade_tab");
        this.Coach({ name: "upgrade", target: () => this._hud.ShopButton(row), wait: false,
                     text: T("Нажми, чтобы улучшить: сильнее удар и больше выстрелов") });
    }
};
