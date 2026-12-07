// The screens of the game over the battle: the HUD (level, destruction bar with stars, the stage track, coins, the
// weapon dock, actions, hints, banners, the cinema bars of the shows, coins flying to the counter), the result window
// with the offer of shots and the offers of the shop, the pause and the menu - one list scrolled by the finger with the
// castles, the arsenal and the test ground. It shows what GameFlow tells it and reports the presses back through the
// bound handlers. The effects are states of the widgets with their clips of UI/Effects: the code only switches them
GameHud = class GameHud extends o2.Component
{
    constructor()
    {
        super();

        this.slotSize = 124;     // Side of a weapon button
        this.slotStep = 136;     // Distance between the weapon buttons
        this.dockMargin = 26;    // Space before the first weapon button
        this.dragStart = 14;     // Units a finger moves before it scrolls instead of tapping
        this.listInertia = 4.5;  // How fast a flicked list slows down, per second
        this.cardHeight = 170;   // A card of a level: its picture on the left, the name, stars or the play button
        this.cardGap = 18;
        this.logoHeight = 190;   // The logo at the top of the list of the castles
        this.margin = 24;
        this.listWidth = 640;    // The cards and rows of the menu keep this width, centered
        this.rowHeight = 156;
        this.rowGap = 14;
        this.offerHeight = 140;  // Rows of the offers under the result
        this.chapterHeight = 120;
        this.emptyTransparency = 0.45;
        this.coinFlight = 1.05;  // Seconds of the clip a coin flies to the counter in (UI/Effects/Fly.anim)
        this.coinStagger = 0.07; // Seconds between the coins of one chest
        this.rollTime = 0.5;     // Seconds a counter rolls to its new value
        this.stageStep = 150;    // Distance between the medallions of the stage track when they fit
        this.stageSize = 112;
        this.closeTime = 0.22;   // Seconds a window takes to close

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
        this._coinsCredited = 0;
        this._coinsTarget = 0;
        this._coinsText = "";
        this._flights = [];
        this._time = 0;
        this._gameTime = 0;
        this._timers = [];
        this._tweens = [];
        this._open = { result: false, pause: false, menu: false };
        this._closing = {};
        this._stagesUsed = false;
        this._stagesKey = "";
        this._stageTrack = "";
        this._stageTaken = [];
        this._stageShare = -1;
        this._stageCurrent = -1;
        this._stageWidth = -1;
        this._resultRoll = null;
        this._resultLayout = null;
        this._placed = [];
        this._placedFor = -1;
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
            levelName: "battle/top/level/name",
            bar: "battle/top/bar", barFill: "battle/top/bar/fill", barStars: "battle/top/bar/stars",
            percent: "battle/top/bar/percent", stages: "battle/top/stages",
            coins: "battle/top/coins", coinsValue: "battle/top/coins/value",
            hint: "battle/hint", hintText: "battle/hint/text",
            release: "battle/actions/release", detonate: "battle/actions/detonate", finish: "battle/actions/finish",
            dock: "battle/dock", weaponName: "battle/weapon name", weaponNameText: "battle/weapon name/text",
            weapons: "battle/weapons", banner: "battle/banner", bannerTitle: "battle/banner/title", bannerSub: "battle/banner/sub",
            stageBanner: "battle/stage banner", stageBannerTitle: "battle/stage banner/title",
            stageBannerIcon: "battle/stage banner/icon", toast: "battle/toast", cinema: "battle/cinema",
            cinemaCaption: "battle/cinema/caption", flyCoins: "battle/fly coins",
            rays: "result/rays", confetti: "result/confetti", ribbon: "result/ribbon", resultTitle: "result/ribbon/title",
            crown: "result/ribbon/crown", resultStars: "result/stars", panel: "result/panel",
            resultPercent: "result/panel/percent", resultCoins: "result/panel/coins", resultCoinsValue: "result/panel/coins/value",
            resultChests: "result/panel/chests", resultChestsText: "result/panel/chests/text", offer: "result/panel/offer",
            offerBuy: "result/panel/offer/buy", offerPrice: "result/panel/offer/buy/price", offerNote: "result/panel/offer/note",
            offers: "result/offers", offersList: "result/offers/list",
            resultButtons: "result/buttons", resultMenu: "result/buttons/menu", resultRetry: "result/buttons/retry",
            resultNext: "result/buttons/next",
            pauseDim: "pause/dim", pauseWindow: "pause/window", pauseTitle: "pause/window/ribbon/title",
            resume: "pause/window/resume", restart: "pause/window/restart", map: "pause/window/map", quality: "pause/window/quality",
            menuList: "menu/list", content: "menu/list/content", campaign: "menu/list/content/campaign",
            arsenal: "menu/list/content/arsenal", tests: "menu/list/content/tests", menuCoins: "menu/top/coins/value",
            settings: "menu/top/settings", tabs: "menu/bottom/tabs",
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
                            weapon: this.Find(t, "weapon"), logo: this.Find(t, "logo") };

        // Advances of the letters of the font (Nunito Black), in thousandths of the height: texts are fitted to their boxes
        const font = {
            chars: " !\"#$%&'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_`abcdefghijklmnopqrstuvwxyz{|}~АБВГДЕЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯабвгдежзийклмнопрстуфхцчшщъыьэюяЁё·—–∞«»…",
 codes: "7y7kebgogoqsla7hbbbbcogo7kcd7k9pgogogogogogogogogogo7k7kgogogodaqil7jij4luh2g3krlu8oaujsg9okl2mfismfjmi3hwkskmvcjehxhdb59pb5godwb3fsh8dgh8ffb6hegu7t7zg49op2gugqh8h8c2dsbugpf2o4fwf1djc68sc6gol7j4jig3mwh2tphgl2l2jwl9oklumflnisj4hwixpwjen9k1uavwmyqlj4j4u7jqgah7gidgi1fxoef7hghggnhcjwhlh7hihqdye4fjoqgei6goo7p7i9n3fxeuo9gbh2fx7krsdwgofifimo"
        };
        this._advance = {};
        for (let i = 0; i < font.chars.length; i++)
            this._advance[font.chars[i]] = parseInt(font.codes.substr(i*2, 2), 36)/1000;
        this._factory = root.GetComponent("UiFactory");

        // The medallions and the arrows of the stage track
        this._stageItems = [];
        this._stageArrows = [];
        const parts = this._w.stages.GetChildren();
        for (let i = 0; i < parts.length; i++)
        {
            const part = parts[i];
            const name = String(part.GetName());
            if (name.indexOf("arrow") == 0)
            {
                this._stageArrows.push(part);
                continue;
            }

            this._stageItems.push({ widget: part, ring: this.Find(part, "ring"), ringBack: this.Find(part, "ring back"),
                                    icon: this.Find(part, "icon"),
                                    check: this.Find(part, "check"), name: this.Find(part, "name"),
                                    medallion: this.Find(part, "medallion"), glow: part.GetLayer("glow"),
                                    text: null, iconName: "", scale: 1 });
        }

        // A star of the bar shows its popped look until it pops again
        this._barMarks = this._w.barStars.GetChildren();
        for (let i = 0; i < this._barMarks.length; i++)
            this._barMarks[i].SetStateForcible("pop", true);

        // The bars of a show wait folded, the HUD stands shown
        this._w.cinema.SetEnabled(true);
        this._w.cinema.SetStateForcible("on", false);
        this._w.battle.SetStateForcible("away", false);
        this._w.stages.SetEnabled(false);
    }

    // handlers: weapon(index), pause(), release(), detonate(), finish(), next(), retry(), toMenu(), buy(), resume(),
    // restart(), map(), quality(), tab(name), card(tab, index), upgrade(index), offer(row), play(), settings()
    Bind(handlers)
    {
        this.Init();
        this._handlers = handlers;

        const w = this._w;
        // A press on a window that is closing is not taken: its buttons stay visible a moment longer
        const call = (name, screen) => () =>
        {
            if (screen && this._closing[screen] !== undefined)
                return;

            if (this._handlers[name])
                this._handlers[name]();
        };

        w.pauseButton.onClick = call("pause");
        this.Find(w.release, "button").onClick = call("release");
        this.Find(w.detonate, "button").onClick = call("detonate");
        this.Find(w.finish, "button").onClick = call("finish");
        w.resultNext.onClick = call("next", "result");
        w.resultRetry.onClick = call("retry", "result");
        w.resultMenu.onClick = call("toMenu", "result");
        w.offerBuy.onClick = call("buy", "result");
        w.resume.onClick = call("resume", "pause");
        w.restart.onClick = call("restart", "pause");
        w.map.onClick = call("map", "pause");
        w.quality.onClick = call("quality", "pause");
        w.settings.onClick = call("settings", "menu");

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

        // The test castles have no tab in the menu: the cheats open their list
        const tests = this.Find(this._w.cheatGrid, "tests");
        if (tests && !handlers.tests)
        {
            tests.onClick = () =>
            {
                if (handlers.close)
                    handlers.close();

                if (this._handlers.map)
                    this._handlers.map();

                if (this._handlers.tab)
                    this._handlers.tab("tests");
            };
        }
    }

    // The width of the text in its height units: the font draws a letter about 1.3 of its em at a text height (with a margin)
    TextWidth(text)
    {
        let width = 0;
        const s = String(text);
        for (let i = 0; i < s.length; i++)
            width += this._advance[s[i]] || 0.62;

        return width*1.32;
    }

    // Sets the text and the largest height up to maxHeight at which it fits the width (in steps of 2, not below
    // minHeight; below that the label's dots end it). lines - the lines a wrapped label may take: the words lose a
    // part of each line, so a wrapped text is counted wider
    FitText(label, text, maxHeight, minHeight, width, lines)
    {
        const w = width > 1 ? width : label.GetTransform().GetWidth();
        label.SetHeight(this.FitHeight(text, maxHeight, minHeight, w, lines));
        label.SetText(text);
    }

    FitHeight(text, maxHeight, minHeight, width, lines)
    {
        const em = (lines || 1) > 1 ? this.TextWidth(text)*1.18/lines : this.TextWidth(text);
        let height = maxHeight;
        while (height > minHeight && em*height > width)
            height -= 2;

        return height;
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
            this._buttons.push({ button: button, ammo: this.Find(button, "ammo"), pips: this.Find(button, "pips"), level: -1 });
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

    // The time of the game: the clips of the widgets run in it, slowed with the battle
    Update(dt)
    {
        this._gameTime += dt;
    }

    // dt - the real time of the frame: the lists, the counters and the pause window go on at their own pace in a
    // slowed or stopped battle
    Tick(dt)
    {
        this.Init();
        this._time += dt;

        this.UpdateTimers();
        this.UpdateTweens();
        this.UpdateDock();
        this.UpdateList(dt);
        this.UpdateCoins(dt);
        this.UpdateResult();
    }

    // Plays the effect of the widget from its start: a state of the widget with its clip
    Replay(widget, state)
    {
        widget.SetStateForcible(state, false);
        widget.SetState(state, true);
    }

    // The widget is switched off after the seconds of its clip, in the time of the game (a banner, a toast, a closed
    // window), or in the real time; a new call for the same widget replaces the old one
    HideLater(widget, seconds, then, real)
    {
        this._timers = this._timers.filter((t) => t.widget !== widget);
        this._timers.push({ widget: widget, at: (real ? this._time : this._gameTime) + seconds, real: !!real, then: then });
    }

    UpdateTimers()
    {
        for (let i = 0; i < this._timers.length; i++)
        {
            const t = this._timers[i];
            if ((t.real ? this._time : this._gameTime) < t.at)
                continue;

            this._timers.splice(i--, 1);
            t.widget.SetEnabled(false);
            if (t.then)
                t.then();
        }
    }

    Cancel(widget)
    {
        this._timers = this._timers.filter((t) => t.widget !== widget);
        this._tweens = this._tweens.filter((t) => t.widget !== widget);
    }

    // A pop of a widget in the real time, for the pause window over a stopped game: keys of the scale and of the
    // transparency [[time, value]...]
    Tween(widget, scaleKeys, alphaKeys)
    {
        this._tweens = this._tweens.filter((t) => t.widget !== widget);
        this._tweens.push({ widget: widget, start: this._time, scale: scaleKeys, alpha: alphaKeys });
        this.ApplyTween(this._tweens[this._tweens.length - 1], 0);
    }

    UpdateTweens()
    {
        for (let i = 0; i < this._tweens.length; i++)
        {
            const t = this._tweens[i];
            const at = this._time - t.start;
            this.ApplyTween(t, at);
            const end = Math.max(t.scale ? t.scale[t.scale.length - 1][0] : 0, t.alpha ? t.alpha[t.alpha.length - 1][0] : 0);
            if (at >= end)
                this._tweens.splice(i--, 1);
        }
    }

    ApplyTween(t, at)
    {
        const value = (keys) =>
        {
            if (at <= keys[0][0])
                return keys[0][1];

            for (let k = 1; k < keys.length; k++)
            {
                if (at <= keys[k][0])
                {
                    const f = (at - keys[k - 1][0])/(keys[k][0] - keys[k - 1][0]);
                    const e = f*f*(3 - 2*f);
                    return keys[k - 1][1] + (keys[k][1] - keys[k - 1][1])*e;
                }
            }

            return keys[keys.length - 1][1];
        };

        if (t.scale)
        {
            const s = value(t.scale);
            t.widget.GetTransform().SetScale2D(new Vec2(s, s));
        }

        if (t.alpha)
            t.widget.SetTransparency(value(t.alpha));
    }

    // A window comes in by its state clip and goes out by the same clip played back
    OpenScreen(screen, widget, parts)
    {
        delete this._closing[screen];
        this.Cancel(widget);
        this._open[screen] = true;
        widget.SetEnabled(true);
        for (let i = 0; i < parts.length; i++)
            this.Replay(parts[i].widget, parts[i].state);
    }

    CloseScreen(screen, widget, parts)
    {
        if (!this._open[screen])
            return;

        this._open[screen] = false;
        this._closing[screen] = true;
        for (let i = 0; i < parts.length; i++)
            parts[i].widget.SetState(parts[i].state, false);

        this.HideLater(widget, this.closeTime, () => { delete this._closing[screen]; });
    }


    // ---------------------------------------------------------------------------------------------------------------
    // Battle HUD

    ShowBattle(visible)
    {
        this.Init();
        this._w.battle.SetEnabled(visible);
        this.UpdateAreas();
    }

    // "Уровень 5 · Name": the level on the top line of the plate, the name under it
    SetLevel(title)
    {
        this.Init();
        this._stageTrack = "";
        const w = this._w;
        const parts = String(title).split(" · ");
        const single = parts.length < 2;
        w.levelTitle.SetEnabled(!single);
        w.levelTitle.SetText(parts[0]);
        const name = single ? parts[0] : parts.slice(1).join(" · ");
        this.FitText(w.levelName, name, 26, 18, w.levelName.GetTransform().GetWidth() > 1 ? w.levelName.GetTransform().GetWidth() : this.GetWidth() - 386);
        w.levelName.GetLayout().SetAnchorMax(new Vec2(1, single ? 1 : 0.5));
        w.levelName.GetLayout().SetOffsetMax(new Vec2(-28, single ? -8 : 6));
    }

    // stages - [{ name, kind ("wall", "defense", "buildings", "keep", "gate", "palisade"...), taken }] in the order they
    // fall, current - the index of the stage in play, share - 0..1 of the current stage to its goal. The track shows them
    // as medallions: the taken ones checked, the current one glowing with a ring of its progress; a stage taken shows
    // its banner
    SetStages(stages, current, share)
    {
        this.Init();
        this._stagesUsed = true;
        this.ShowStages(stages, current, share);
    }

    // The settlement of buildings before the stages came: a medallion for each building
    SetBuildings(taken, target)
    {
        this.Init();
        if (this._stagesUsed)
            return;

        this.ShowStages(taken.length > 1 ? taken.map((t) => ({ name: "", kind: "buildings", taken: t })) : [], target, 0);
    }

    // The marks over the buildings are gone: the stage track tells where the battle is
    SetTargets(marks)
    {
    }

    ShowStages(stages, current, share)
    {
        const w = this._w;
        const count = Math.min(stages.length, this._stageItems.length);
        w.stages.SetEnabled(count > 0);
        if (count == 0)
        {
            this._stagesKey = "";
            this._stageTaken = [];
            return;
        }

        const width = w.stages.GetTransform().GetWidth();
        let key = current + "#" + width;
        for (let i = 0; i < count; i++)
            key += "|" + stages[i].name + ":" + stages[i].kind + ":" + (stages[i].taken ? 1 : 0);

        if (key != this._stagesKey)
        {
            const track = stages.slice(0, count).map((st) => st.name + ":" + st.kind).join("|");
            const sameTrack = track == this._stageTrack;
            this._stageTrack = track;
            this._stagesKey = key;
            this.LayoutStages(stages, count, current, width);

            for (let i = 0; i < count; i++)
            {
                const taken = !!stages[i].taken;
                if (sameTrack && taken && !this._stageTaken[i])
                {
                    this.Replay(this._stageItems[i].widget, "taken");
                    this.ShowStageTaken(stages[i].name, stages[i].kind);
                }
            }

            this._stageTaken = stages.slice(0, count).map((s) => !!s.taken);
            this._stageShare = -1;
        }

        const item = current >= 0 && current < count ? this._stageItems[current] : null;
        if (item && Math.abs(share - this._stageShare) > 0.004)
        {
            this._stageShare = share;
            item.ring.GetImage().SetFill(Math.max(0, Math.min(1, share)));
        }
    }

    LayoutStages(stages, count, current, width)
    {
        const step = Math.min(this.stageStep, width/count);
        const scale = Math.min(1, (step - 6)/this.stageSize);
        const start = (width - step*count)*0.5;
        const labels = count <= 5;
        for (let i = 0; i < this._stageItems.length; i++)
        {
            const item = this._stageItems[i];
            const shown = i < count;
            item.widget.SetEnabled(shown);
            if (!shown)
                continue;

            const stage = stages[i];
            const center = start + step*(i + 0.5);
            const layout = item.widget.GetLayout();
            layout.SetOffsetMin(new Vec2(center - this.stageSize*0.5, -128));
            layout.SetOffsetMax(new Vec2(center + this.stageSize*0.5, 0));
            if (item.scale != scale)
            {
                item.scale = scale;
                item.widget.GetTransform().SetScale2D(new Vec2(scale, scale));
            }

            const icon = this.StageIcon(stage);
            if (icon != item.iconName)
            {
                item.iconName = icon;
                item.icon.SetImageName(icon);
            }

            const taken = !!stage.taken;
            const now = i == current && !taken;
            item.check.SetEnabled(taken);
            item.widget.SetStateForcible("taken", taken);
            item.ring.SetEnabled(now);
            item.ringBack.SetEnabled(now);
            item.glow.SetEnabled(now);
            item.widget.SetState("now", now);
            item.icon.SetTransparency(taken || now ? 1 : 0.72);
            item.medallion.SetTransparency(taken || now ? 1 : 0.8);

            const text = labels || now ? String(stage.name || "") : "";
            if (text != item.text)
            {
                item.text = text;
                item.name.SetText(text);
            }
        }

        for (let i = 0; i < this._stageArrows.length; i++)
        {
            const arrow = this._stageArrows[i];
            const shown = i < count - 1 && step - 88*scale >= 26;
            arrow.SetEnabled(shown);
            if (!shown)
                continue;

            const x = start + step*(i + 1);
            arrow.GetLayout().SetOffsetMin(new Vec2(x - 12, -66));
            arrow.GetLayout().SetOffsetMax(new Vec2(x + 12, -30));
        }
    }

    StageIcon(stage)
    {
        const kinds = { wall: "wall", walls: "wall", defense: "tower", defence: "tower", tower: "tower", towers: "tower",
                        buildings: "house", building: "house", house: "house", houses: "house", keep: "keep",
                        donjon: "keep", main: "keep", citadel: "keep", gate: "gate", gates: "gate", palisade: "palisade",
                        fence: "palisade" };
        let kind = kinds[String(stage.kind || "").toLowerCase()];
        if (!kind)
        {
            const name = String(stage.name || "").toLowerCase();
            const words = [["стен", "wall"], ["башн", "tower"], ["укреп", "tower"], ["ворот", "gate"], ["частокол", "palisade"],
                           ["донжон", "keep"], ["цитадел", "keep"], ["замок", "keep"]];
            const found = words.find((wd) => name.indexOf(wd[0]) >= 0);
            kind = found ? found[1] : "house";
        }

        return "UI/Kit/st_" + kind + ".png";
    }

    // The banner of a stage taken: its picture drops in over the ribbon with a check
    ShowStageTaken(name, kind)
    {
        this.Init();
        const w = this._w;
        this.FitText(w.stageBannerTitle, name || "Этап", 36, 24, 460);
        w.stageBannerIcon.SetImageName(this.StageIcon({ name: name, kind: kind }));
        w.stageBanner.SetEnabled(true);
        this.Replay(w.stageBanner, "show");
        this.HideLater(w.stageBanner, 2.25);
        w.banner.SetEnabled(false);
    }

    // share - destroyed part 0..1, thresholds - shares that give one, two and three stars (above 1 - none on the bar)
    SetProgress(share, thresholds)
    {
        this.Init();

        const w = this._w;
        const width = w.bar.GetTransform().GetWidth() - 14;
        const percent = Math.floor(share*100 + 0.001);
        const key = thresholds.join(",") + "@" + width;
        if (percent == this._percent && key == this._thresholds)
            return;

        const marks = this._barMarks;
        if (key != this._thresholds)
        {
            this._thresholds = key;
            for (let i = 0; i < marks.length; i++)
            {
                const shown = i < thresholds.length && thresholds[i] <= 1;
                marks[i].SetEnabled(shown);
                if (shown)
                {
                    const x = 7 + width*thresholds[i];
                    marks[i].GetLayout().SetOffsetMin(new Vec2(x - 30, -30));
                    marks[i].GetLayout().SetOffsetMax(new Vec2(x + 30, 30));
                }
            }
        }

        const before = this._percent;
        this._percent = percent;
        w.percent.SetText(percent + "%");
        w.barFill.SetEnabled(share > 0.02);
        w.barFill.GetLayout().SetOffsetMax(new Vec2(7 + Math.max(32, width*Math.min(1, share)), -7));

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
            if (x >= slot.x - 7 && x <= slot.x + this.slotSize + 7)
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
            this.FitText(this._w.weaponNameText, name, 24, 16, 250);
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

    // levels - the upgrade level of every weapon: gold pips on its button
    SetWeaponUpgrades(levels)
    {
        this.Init();
        for (let i = 0; i < this._buttons.length && i < levels.length; i++)
        {
            const slot = this._buttons[i];
            if (slot.level == levels[i])
                continue;

            slot.level = levels[i];
            const pips = slot.pips.GetChildren();
            for (let k = 0; k < pips.length; k++)
                pips[k].SetEnabled(k < levels[i]);
        }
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

    // A ribbon over the battle for a while: the level, the next plot. "Title · more" puts the rest under the ribbon
    ShowBanner(title)
    {
        this.Init();
        const w = this._w;
        const parts = String(title).split(" · ");
        this.FitText(w.bannerTitle, parts[0], 36, 24, 500);
        w.bannerSub.SetEnabled(parts.length > 1);
        w.bannerSub.SetText(parts.slice(1).join(" · "));
        w.banner.SetEnabled(true);
        this.Replay(w.banner, "show");
        this.HideLater(w.banner, 2.0);
    }

    // A word over the battle that rises and fades
    ShowToast(text)
    {
        this.Init();
        this._w.toast.SetText(text);
        this._w.toast.SetEnabled(true);
        this.Replay(this._w.toast, "show");
        this.HideLater(this._w.toast, 1.6);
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
        if (instantly)
        {
            this._coinsShown = this._coinsCredited = coins;
            this.ShowCoins(coins);
        }
        else if (this._flights.length == 0)
            this._coinsCredited = coins;

        this._w.menuCoins.SetText(String(coins));
    }

    ShowCoins(value)
    {
        const text = String(Math.round(value));
        if (text != this._coinsText)
        {
            this._coinsText = text;
            this._w.coinsValue.SetText(text);
        }
    }

    // Coins fly from the point of the screen (-1..1) to the counter. A flight is a frame spanned from a point near the
    // chest to the counter, its clip carries the coin and its trail across it; the counter takes the coins as they come
    FlyCoins(x, y, amount)
    {
        this.Init();
        const flights = this._w.flyCoins.GetChildren();
        const count = Math.min(8, Math.max(3, Math.round(amount/10)));
        const halfW = this.GetWidth()*0.5;
        const halfH = this.GetHeight()*0.5;
        const to = new Vec2(halfW - 192, halfH - 60);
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
            this._flights.push({ index: i, flight: flights[i], started: false,
                                 start: this._gameTime + started*this.coinStagger, coins: Math.ceil(amount/count),
                                 last: started == count });
        }

        if (started == 0)
            this._coinsCredited = this._coinsTarget;
    }

    UpdateCoins(dt)
    {
        for (let i = 0; i < this._flights.length; i++)
        {
            const f = this._flights[i];
            if (!f.started && this._gameTime >= f.start)
            {
                f.started = true;
                f.flight.SetEnabled(true);
                this.Replay(f.flight, "fly");
            }
            else if (f.started && this._gameTime >= f.start + this.coinFlight)
            {
                f.flight.SetEnabled(false);
                this._coinsCredited = f.last ? this._coinsTarget : Math.min(this._coinsTarget, this._coinsCredited + f.coins);
                this.Replay(this._w.coins, "take");
                this._flights.splice(i--, 1);
            }
        }

        // Coins not carried by a flight catch up by themselves
        if (this._flights.length == 0)
            this._coinsCredited = this._coinsTarget;

        // The counter rolls to what it was given
        const d = this._coinsCredited - this._coinsShown;
        if (d != 0)
        {
            const step = Math.max(1, Math.abs(d)*Math.min(1, dt/this.rollTime*3));
            this._coinsShown = Math.abs(d) <= step ? this._coinsCredited : this._coinsShown + Math.sign(d)*step;
            this.ShowCoins(this._coinsShown);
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
        this.FitText(w.resultTitle, win ? "Победа!" : "Замок устоял", 42, 28, 540);
        w.ribbon.GetLayer("win").SetEnabled(win);
        w.ribbon.GetLayer("lose").SetEnabled(!win);
        w.crown.SetEnabled(win);
        w.resultPercent.SetText("Разрушено " + Math.floor(share*100 + 0.001) + "%");
        w.resultCoins.SetEnabled(coins > 0);
        w.resultCoinsValue.SetText("+0");
        w.resultChests.SetEnabled(chests > 0);
        w.resultChestsText.SetText("из сундуков: +" + chests);
        w.rays.SetEnabled(win);
        w.rays.SetState("spin", win);
        w.confetti.SetEnabled(win);
        w.confetti.SetState("fall", win);
        w.offer.SetEnabled(!!offer);
        if (offer)
        {
            w.offerBuy.SetCaption("+" + offer.shots + " выстрела");
            w.offerPrice.SetText(String(offer.price));
            w.offerBuy.SetTransparency(offer.affordable ? 1 : 0.55);
            w.offerNote.SetText(offer.note || "");
        }

        // The window grows with what it holds; the buttons stand at its bottom, the offers under it
        const panelTop = 330;
        const panelHeight = offer ? 690 : chests > 0 ? 540 : 486;
        const buttonsY = panelTop - panelHeight + 70;
        w.panel.GetLayout().SetOffsetMin(new Vec2(-300, panelTop - panelHeight));
        w.panel.GetLayout().SetOffsetMax(new Vec2(300, panelTop));
        w.resultButtons.GetLayout().SetOffsetMin(new Vec2(-260, buttonsY - 48));
        w.resultButtons.GetLayout().SetOffsetMax(new Vec2(260, buttonsY + 48));
        const offersTop = panelTop - panelHeight - 22;
        w.offers.GetLayout().SetOffsetMin(new Vec2(-330, offersTop - 360));
        w.offers.GetLayout().SetOffsetMax(new Vec2(330, offersTop));
        this._resultLayout = { buttonsY: buttonsY, offersTop: offersTop };
        this.FitResult(0);

        const next = win || toMenu;
        w.resultNext.SetEnabled(next);
        w.resultNext.SetCaption(toMenu ? "В меню" : "Дальше");
        const place = (button, x) =>
        {
            button.GetLayout().SetOffsetMin(new Vec2(x, -48));
            button.GetLayout().SetOffsetMax(new Vec2(x + 96, 48));
        };
        place(w.resultMenu, next ? 0 : 150);
        place(w.resultRetry, next ? 110 : 270);
        w.resultButtons.SetEnabled(true);

        // The clip of the stars lights the ones won: the rest keep their lights off
        const starMarks = w.resultStars.GetChildren();
        for (let i = 0; i < starMarks.length; i++)
        {
            starMarks[i].GetLayer("on").SetEnabled(i < stars);
            starMarks[i].GetLayer("glow").SetEnabled(i < stars);
            this.Find(starMarks[i], "burst").SetEnabled(i < stars);
        }

        this.OpenScreen("result", w.result, [{ widget: w.result, state: "show" }, { widget: w.resultStars, state: "show" }]);
        this._resultRoll = coins > 0 ? { from: this._time + 0.55, coins: coins, shown: -1 } : null;
        this.UpdateAreas();
    }

    // The coins of the result count up while the panel comes in
    UpdateResult()
    {
        const roll = this._resultRoll;
        if (!roll)
            return;

        const k = Math.max(0, Math.min(1, (this._time - roll.from)/0.7));
        const value = Math.round(roll.coins*k*(2 - k));
        if (value != roll.shown)
        {
            roll.shown = value;
            this._w.resultCoinsValue.SetText("+" + value);
        }

        if (k >= 1)
            this._resultRoll = null;
    }

    HideResult()
    {
        this.Init();
        this._resultRoll = null;
        const w = this._w;
        w.resultButtons.SetEnabled(false);
        this.CloseScreen("result", w.result, [{ widget: w.result, state: "show" }]);
        this.UpdateAreas();
    }

    IsResultShown()
    {
        return this._open.result;
    }

    // inBattle - the pause of a battle; otherwise the settings of the menu
    ShowPause(visible, inBattle, qualityCaption)
    {
        this.Init();
        const w = this._w;
        if (visible)
        {
            w.pauseTitle.SetText(inBattle ? "Пауза" : "Настройки");
            w.resume.SetCaption(inBattle ? "Продолжить" : "Закрыть");
            w.restart.SetEnabled(inBattle);
            w.map.SetEnabled(inBattle);
            w.quality.SetCaption(qualityCaption);

            // The window holds the buttons that are on, from the top
            const rows = [w.resume, w.restart, w.map, w.quality].filter((b) => b.IsEnabled());
            for (let i = 0; i < rows.length; i++)
            {
                rows[i].GetLayout().SetOffsetMin(new Vec2(-200, -196 - i*112));
                rows[i].GetLayout().SetOffsetMax(new Vec2(200, -104 - i*112));
            }

            const height = 242 + (rows.length - 1)*112;
            w.pauseWindow.GetLayout().SetOffsetMin(new Vec2(-260, -height*0.5));
            w.pauseWindow.GetLayout().SetOffsetMax(new Vec2(260, height*0.5));

            // The game stops under the pause: the window pops in the real time
            this.OpenScreen("pause", w.pause, []);
            this.Tween(w.pauseWindow, [[0, 0.6], [0.18, 1.05], [0.28, 1]], [[0, 0], [0.1, 1]]);
            this.Tween(w.pauseDim, null, [[0, 0], [0.2, 0.78]]);
        }
        else if (this._open.pause)
        {
            this.CloseScreen("pause", w.pause, []);
            this.Tween(w.pauseWindow, [[0, 1], [0.18, 0.7]], [[0, 1], [0.18, 0]]);
            this.Tween(w.pauseDim, null, [[0, 0.78], [0.18, 0]]);
            this.HideLater(w.pause, 0.2, () => { delete this._closing.pause; }, true);
        }

        this.UpdateAreas();
    }

    SetQualityCaption(caption)
    {
        this._w.quality.SetCaption(caption);
    }

    IsPauseShown()
    {
        return this._open.pause;
    }

    // ---------------------------------------------------------------------------------------------------------------
    // Menu

    ShowMenu(visible)
    {
        this.Init();
        const w = this._w;
        if (visible)
            this.OpenScreen("menu", w.menu, [{ widget: w.menu, state: "show" }]);
        else
            this.CloseScreen("menu", w.menu, [{ widget: w.menu, state: "show" }]);

        this.UpdateAreas();
    }

    IsMenuShown()
    {
        this.Init();
        return this._open.menu;
    }

    // The level to play stands on its own card in the list now
    SetPlayLevel(text)
    {
    }

    // chapters - [{ title, sub, cards: [{ number, name, preview, hard }] }] for the campaign and for the test ground:
    // one card in a row across the list
    BuildCards(tab, chapters)
    {
        this.Init();
        const parent = this._w[tab];
        const list = { items: [], height: 0 };
        let y = 16;
        if (tab == "campaign" && this._templates.logo)
        {
            const logo = this.Make(this._templates.logo, parent, "logo");
            this.PlaceTop(logo, 0, y, null, this.logoHeight);
            y += this.logoHeight;
        }

        for (let c = 0; c < chapters.length; c++)
        {
            const chapter = this.Make(this._templates.chapter, parent, "chapter " + c);
            this.FitText(this.Find(chapter, "title"), chapters[c].title, 30, 22, 470);
            this.Find(chapter, "sub").SetText(chapters[c].sub || "");
            this.PlaceTop(chapter, 0, y, null, this.chapterHeight);
            y += this.chapterHeight + 12;

            const cards = chapters[c].cards;
            for (let i = 0; i < cards.length; i++)
            {
                const card = this.Make(this._templates.card, parent, "card " + cards[i].id);
                this.PlaceTop(card, 0, y, null, this.cardHeight);
                this.Find(card, "preview").SetImageName(cards[i].preview);
                this.Find(card, "number").SetText(String(cards[i].number));
                const name = this.Find(card, "name");
                if (this.TextWidth(cards[i].name)*26 <= 300)
                    this.FitText(name, cards[i].name, 30, 26, 300);
                else
                    this.FitText(name, cards[i].name, 26, 20, 300, 2);
                this.Find(card, "hard").SetEnabled(!!cards[i].hard);
                list.items.push({ widget: card, id: cards[i].id, x: this.margin, y: y, w: 0, h: this.cardHeight,
                                  lock: this.Find(card, "lock"), glow: this.Find(card, "glow"), stars: this.Find(card, "stars"),
                                  play: this.Find(card, "play"), name: name, state: "" });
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
        let y = 16;
        const chapter = this.Make(this._templates.chapter, parent, "chapter");
        this.FitText(this.Find(chapter, "title"), title, 30, 22, 470);
        this.FitText(this.Find(chapter, "sub"), sub, 22, 16, this.ListWidth() + 20);
        this.PlaceTop(chapter, 0, y, null, this.chapterHeight);
        y += this.chapterHeight + 12;

        for (let i = 0; i < rows.length; i++)
        {
            const row = this.Make(this._templates.row, parent, "row " + i);
            this.PlaceTop(row, this.margin, y, null, this.rowHeight);
            this.Find(row, "icon").SetImageName(rows[i].icon);
            list.items.push(this.ShopItem(row, i, y, this.rowHeight));
            y += this.rowHeight + this.rowGap;
        }

        list.height = y + 20;
        this._lists.arsenal = list;
    }

    ShopItem(row, id, y, height)
    {
        const locked = this.Find(row, "locked");
        return { widget: row, id: id, x: this.margin, y: y, w: 0, h: height, buy: this.Find(row, "buy"), max: this.Find(row, "max"),
                 title: this.Find(row, "title"), info: this.Find(row, "info"), pips: this.Find(row, "pips"),
                 locked: locked, lockText: this.Find(locked, "text"), icon: this.Find(row, "icon") };
    }

    // The width of the cards and the rows of the menu: across the screen, not wider than listWidth
    ListWidth()
    {
        return Math.min(this.listWidth, this.GetWidth() - this.margin*2);
    }

    // Puts a widget of the list at x, y from the top left of the content; width null - across the list, centered
    PlaceTop(widget, x, y, width, height)
    {
        const layout = widget.GetLayout();
        if (width === null)
        {
            const half = this.ListWidth()*0.5;
            layout.SetAnchorMin(new Vec2(0.5, 1));
            layout.SetAnchorMax(new Vec2(0.5, 1));
            layout.SetOffsetMin(new Vec2(-half, -y - height));
            layout.SetOffsetMax(new Vec2(half, -y));
            if (!this._placed.some((p) => p.widget === widget))
                this._placed.push({ widget: widget, y: y, h: height });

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
            const look = state.locked ? "locked" : state.current ? "current" : "open";
            if (look != item.state)
            {
                item.state = look;
                item.lock.SetEnabled(state.locked);
                item.glow.SetEnabled(!!state.current);
                item.play.SetEnabled(!!state.current);
                item.stars.SetEnabled(!state.locked && !state.current);
                item.widget.GetLayer("locked").SetEnabled(state.locked);
                item.name.SetColor(state.locked ? new Color4(128, 136, 150, 255) : new Color4(92, 56, 30, 255));
            }

            this.LightStars(item.stars, state.stars);
        }
    }

    // rows - for every weapon: { title, info, owned, level, maxLevel, price, affordable, locked, lockText }
    ShowUpgrades(rows)
    {
        const list = this._lists.arsenal;
        if (!list)
            return;

        // One size of the descriptions for the whole list, the one the longest fits at
        let infoHeight = 19;
        for (let i = 0; i < rows.length; i++)
            infoHeight = Math.min(infoHeight, this.FitHeight(rows[i].info, 19, 15, 276/1.18, 2));

        for (let i = 0; i < list.items.length && i < rows.length; i++)
            this.FillShopRow(list.items[i], rows[i], infoHeight);
    }

    // A row of the shop: a weapon owned shows its upgrade level and the price of the next one, a weapon for sale its
    // price, a weapon of a later level the level it comes in
    FillShopRow(item, row, infoHeight)
    {
        this.FitText(item.title, row.title, 28, 20, 276);
        if (infoHeight)
        {
            item.info.SetHeight(infoHeight);
            item.info.SetText(row.info);
        }
        else
            this.FitText(item.info, row.info, 19, 15, 276/1.18, 2);
        item.info.SetEnabled(row.info != "");
        item.pips.SetEnabled(row.owned);
        const pips = item.pips.GetChildren();
        for (let i = 0; i < pips.length; i++)
        {
            pips[i].SetEnabled(i < (row.maxLevel || 4));
            pips[i].GetLayer("on").SetEnabled(i < row.level);
        }

        const maxed = row.owned && row.level >= row.maxLevel;
        item.buy.SetEnabled(!row.locked);
        item.locked.SetEnabled(row.locked);
        item.lockText.SetText(row.lockText || "");
        item.buy.SetCaption(maxed ? "" : String(row.price));
        item.buy.GetLayer("coin").SetEnabled(!maxed);
        item.max.SetEnabled(maxed);
        item.buy.SetTransparency(maxed || !row.affordable ? 0.55 : 1.0);
        if (item.icon)
            item.icon.SetTransparency(row.locked ? 0.5 : 1);

        const lockedLayer = item.widget.GetLayer("locked");
        if (lockedLayer)
            lockedLayer.SetEnabled(!!row.locked);
    }

    // The result from the crown over the ribbon to the last row of the offers fits the height of the screen
    FitResult(offerRows)
    {
        if (!this._resultLayout)
            return;

        const top = 450;
        const bottom = offerRows > 0 ? this._resultLayout.offersTop - 58 - offerRows*(this.offerHeight + this.rowGap) :
            this._resultLayout.buttonsY - 70;
        const half = this.GetHeight()*0.5 - 12;
        const scale = Math.min(1, half/top, half/Math.max(1, -bottom));
        this._w.result.GetTransform().SetScale2D(new Vec2(scale, scale));
    }

    // The offers under the result: rows of the shop with their own buy buttons; an empty list hides them
    ShowOffers(rows)
    {
        this.Init();
        const w = this._w;
        w.offers.SetEnabled(rows.length > 0);
        this.FitResult(rows.length);
        this._offerItems = this._offerItems || [];
        for (let i = 0; i < rows.length; i++)
        {
            if (!this._offerItems[i])
            {
                const row = this.Make(this._templates.row, w.offersList, "offer " + i);
                const index = i;
                const item = this.ShopItem(row, i, 0, this.offerHeight);
                item.buy.onClick = () =>
                {
                    if (this._closing.result !== undefined)
                        return;

                    this.Replay(item.buy, "bump");
                    if (this._handlers.offer)
                        this._handlers.offer(index);
                };
                this._offerItems[i] = item;
            }

            const item = this._offerItems[i];
            this.PlaceTop(item.widget, 0, i*(this.offerHeight + this.rowGap), null, this.offerHeight);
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

        const tabs = w.tabs.GetChildren();
        for (let i = 0; i < tabs.length; i++)
        {
            const on = String(tabs[i].GetName()) == tab;
            tabs[i].GetLayer("on").SetEnabled(on);
            tabs[i].GetLayer("caption").SetEnabled(!on);
            tabs[i].GetLayer("caption on").SetEnabled(on);
        }

        const list = this._lists[tab] || { items: [], height: 0 };
        this._contentHeight = list.height;
        this._scrollSpeed = 0;

        // The list may get its final size a few frames later: the scroll to the item follows it until a finger moves it
        this._focus = { tab: tab, id: focusId, height: this.GetListHeight() };
        let scroll = 0;
        if (focusId !== undefined)
        {
            const item = list.items.find((it) => it.id == focusId);
            if (item)
                scroll = item.y - (this.GetListHeight() - item.h)*0.4;
        }

        this.SetScroll(Math.max(0, Math.min(Math.max(0, this._contentHeight - this.GetListHeight()), scroll)));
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

        // The list area checks again which cards are out of its frame: those are not drawn
        this._w.menuList.SetLayoutDirty();
    }

    // The finger drags the list, a flick lets it glide, the ends spring back; a tap without a drag picks an item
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

        if (this.GetWidth() != this._placedFor)
        {
            this._placedFor = this.GetWidth();
            for (let i = 0; i < this._placed.length; i++)
                this.PlaceTop(this._placed[i].widget, 0, this._placed[i].y, null, this._placed[i].h);

            this._w.menuList.SetLayoutDirty();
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
            const width = this.ListWidth();
            const left = (this._list.GetFrameWidth() - width)*0.5;
            if (x < left || x > left + width || y < item.y || y > item.y + item.h)
                continue;

            if (this._tab == "arsenal")
            {
                // The buy button sits at the right of the row
                if (x > left + width - 210 && item.buy.IsEnabled() && this._handlers.upgrade)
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
        const overlay = this._open.result || this._open.pause || w.cheats.IsEnabled();
        const battle = w.battle.IsEnabled() && !this._open.menu && !overlay;
        if (this._stripActor && this._stripActor.IsEnabled() != battle)
            this._stripActor.SetEnabled(battle);

        const menu = this._open.menu && !this._open.pause && !w.cheats.IsEnabled();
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
