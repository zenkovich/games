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

        this.slotSize = 125;     // Width of a weapon button
        this.slotHeight = 128;
        this.slotStep = 138;     // Distance between the weapon buttons
        this.dockMargin = 23;    // Space before the first weapon button
        this.dragStart = 14;     // Units a finger moves before it scrolls instead of tapping
        this.listInertia = 4.5;  // How fast a flicked list slows down, per second
        this.cardHeight = 167;   // A card of a level (c_menu): its picture on the left, the badge, the name, stars, play
        this.cardGap = 22;
        this.cardWidth = 585;    // (c_menu's width; the cards stretch with the screen less sideMargin at both sides)
        this.sideMargin = 20;
        this.rowWidth = 591;     // A row of the arsenal (c_arsenal)
        this.listTop = 30;       // Space over the first card or row in the list
        this.rowHeight = 169;
        this.rowGap = 15;
        this.offerHeight = 97;   // Rows of the offers under the result after a win (c_result)
        this.offerTallHeight = 147; // ... and after a loss (c_defeat)
        this.offerGap = 12;
        this.chapterHeight = 90;
        this.emptyTransparency = 0.45;
        this.coinFlight = 1.05;  // Seconds of the clip a coin flies to the counter in (UI/Effects/Fly.anim)
        this.coinStagger = 0.07; // Seconds between the coins of one chest
        this.rollTime = 0.5;     // Seconds a counter rolls to its new value
        this.stageStep = 152;    // Distance between the medallions of the stage track when they fit
        this.stageSize = 125;
        this.closeTime = 0.22;   // Seconds a window takes to close
        this.drawnEm = 1.32;     // The em the fonts draw at a text height, in that height (Alegreya SC measured on the
        this.drawnEmSerif = 1.27; // screen: "Арсенал" at 40 is 198 units wide)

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
            resultCoinsAmount: "result/panel/coins/amount", resultCoinsIcon: "result/panel/coins/icon", pausePlate: "pause/window/plate",
            pausePlateText: "pause/window/plate/text",
            resultChests: "result/panel/chests", resultChestsText: "result/panel/chests/text", offer: "result/panel/offer",
            offerBuy: "result/panel/offer/buy", offerPrice: "result/panel/offer/buy/price", offerNote: "result/panel/offer/note",
            offers: "result/offers", offersList: "result/offers/list",
            resultButtons: "result/buttons", resultMenu: "result/buttons/menu", resultRetry: "result/buttons/retry",
            resultNext: "result/buttons/next", resultRetryWide: "result/buttons/retry wide",
            resultBar: "result/panel/bar", resultBarFill: "result/panel/bar/fill", resultDivider: "result/panel/divider",
            offerLabel: "result/panel/offer/label", offerTitle: "result/panel/offer/title",
            offerDivider1: "result/panel/offer/divider 1", offerDivider2: "result/panel/offer/divider 2",
            offersTitle: "result/offers/title", offersTitleText: "result/offers/title/text", offersPanel: "result/offers/panel",
            pauseClose: "pause/close",
            pauseDim: "pause/dim", pauseWindow: "pause/window", pauseTitle: "pause/window/ribbon/title",
            resume: "pause/window/resume", restart: "pause/window/restart", map: "pause/window/map", quality: "pause/window/quality",
            menuList: "menu/list", content: "menu/list/content", campaign: "menu/list/content/campaign",
            arsenal: "menu/list/content/arsenal", tests: "menu/list/content/tests", menuCoins: "menu/top/coins/value",
            settings: "menu/top/settings", tabs: "menu/bottom/tabs", menuBg: "menu/bg", menuPaper: "menu/paper",
            menuBgArsenal: "menu/bg arsenal", menuPaperArsenal: "menu/paper arsenal",
            menuCover: "menu/cover", menuPaperCap: "menu/paper cap",
            menuArc: "menu/top/arc", menuArcArsenal: "menu/top/arc arsenal",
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
                            weapon: this.Find(t, "weapon"), offer: this.Find(t, "offer") };

        // Advances of the letters of the fonts (Nunito Black; serif: Alegreya SC Bold), in thousandths of the em: texts are fitted to their boxes
        const font = {
            chars: " !\"#$%&'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_`abcdefghijklmnopqrstuvwxyz{|}~АБВГДЕЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯабвгдежзийклмнопрстуфхцчшщъыьэюяЁё·—–∞«»…",
 codes: "7y7kebgogoqsla7hbbbbcogo7kcd7k9pgogogogogogogogogogo7k7kgogogodaqil7jij4luh2g3krlu8oaujsg9okl2mfismfjmi3hwkskmvcjehxhdb59pb5godwb3fsh8dgh8ffb6hegu7t7zg49op2gugqh8h8c2dsbugpf2o4fwf1djc68sc6gol7j4jig3mwh2tphgl2l2jwl9oklumflnisj4hwixpwjen9k1uavwmyqlj4j4u7jqgah7gidgi1fxoef7hghggnhcjwhlh7hihqdye4fjoqgei6goo7p7i9n3fxeuo9gbh2fx7krsdwgofifimo"
        };
        const serif = "4u7c8welcyjqjn4w8282bje27h9v7n95dz9ydfbyd2bvczbvdccv6m6md4e2d48lnxhdhfh4jagkeri6kra598i9eqndk8irg0iwhtezfri9hcqqixgig48t958tdmclb2f4f2ekgce8csffhl8w86frcsjqh9fvdvfzfecxdnfeewmrgaehdv8x9c8xe2hdhfhfejj0gkqsf8kvkviiilndkrirk3g0h4frgfktixkdhqtztsinp4ghh5ryhof4f1f2cng5e8mwd5hohofxfxjqhlfvh4dvekdnehhygahhfcpapbg7lsebeonkf7gke86moeeweachchis";
        this._advance = {};
        this._advanceSerif = {};
        for (let i = 0; i < font.chars.length; i++)
        {
            this._advance[font.chars[i]] = parseInt(font.codes.substr(i*2, 2), 36)/1000;
            this._advanceSerif[font.chars[i]] = parseInt(serif.substr(i*2, 2), 36)/1000;
        }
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
                                    medallion: this.Find(part, "medallion"), now: this.Find(part, "now"), glow: part.GetLayer("glow"),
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
        w.resultRetryWide.onClick = call("retry", "result");
        w.resultMenu.onClick = call("toMenu", "result");
        w.offerBuy.onClick = call("buy", "result");
        w.resume.onClick = call("resume", "pause");
        w.pauseClose.onClick = call("resume", "pause");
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
    TextWidth(text, serif)
    {
        const table = serif ? this._advanceSerif : this._advance;
        let width = 0;
        const s = String(text);
        for (let i = 0; i < s.length; i++)
            width += table[s[i]] || 0.62;

        return width*1.32;
    }

    // The width the font draws a text at a height: its advances times the em the engine draws at that height
    DrawnWidth(text, height, serif)
    {
        return this.TextWidth(text, serif)/1.32*height*(serif ? this.drawnEmSerif : this.drawnEm);
    }

    // Sets the text and the largest height up to maxHeight at which it fits the width (in steps of 2, not below
    // minHeight; below that the label's dots end it). lines - the lines a wrapped label may take: the words lose a
    // part of each line, so a wrapped text is counted wider
    FitText(label, text, maxHeight, minHeight, width, lines, serif)
    {
        const w = width > 1 ? width : label.GetTransform().GetWidth();
        label.SetHeight(this.FitHeight(text, maxHeight, minHeight, w, lines, serif));
        label.SetText(text);
    }

    FitHeight(text, maxHeight, minHeight, width, lines, serif)
    {
        const wrapped = (lines || 1) > 1;
        const em = wrapped ? this.TextWidth(text, serif)*1.18/lines : this.TextWidth(text, serif);
        // A wrapped text keeps its words whole: the longest one fits a line
        const word = wrapped ? Math.max(...String(text).split(" ").map((w) => this.TextWidth(w, serif))) : 0;
        let height = maxHeight;
        while (height > minHeight && (em*height > width || word*height > width))
            height -= 1;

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
        this.FitText(w.levelName, name, 34, 17, 288);
        w.levelName.GetLayout().SetAnchorMax(new Vec2(1, single ? 1 : 0.5));
        w.levelName.GetLayout().SetOffsetMax(new Vec2(-16, single ? -8 : 6));
        this._levelText = parts[0];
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
            layout.SetOffsetMin(new Vec2(center - this.stageSize*0.5, -125));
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
            item.glow.SetEnabled(false);
            item.now.SetEnabled(now);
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
            const shown = i < count - 1 && step - 114*scale >= 24;
            arrow.SetEnabled(shown);
            if (!shown)
                continue;

            const x = start + step*(i + 1);
            arrow.GetLayout().SetOffsetMin(new Vec2(x - 9, -77));
            arrow.GetLayout().SetOffsetMax(new Vec2(x + 9, -49));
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
        this.FitText(w.stageBannerTitle, name || "Этап", 40, 24, 480, 1, true);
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
        const width = w.bar.GetTransform().GetWidth() - 16;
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
        w.barFill.GetLayout().SetOffsetMax(new Vec2(8 + Math.max(24, width*Math.min(1, share)), -8));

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
        const fits = row + this.dockMargin*2 <= width;
        // On a wider screen the slots that fit spread over it (up to 1.25 of their step), as the dock stretches
        const n = this._shown.length;
        const step = fits && n > 1 ? Math.min(this.slotStep*1.25, Math.max(this.slotStep, (width - this.dockMargin*2 - this.slotSize)/(n - 1))) :
            this.slotStep;
        const spread = (n - 1)*step + this.slotSize;
        const start = fits ? (width - spread)*0.5 : this.dockMargin - this._dockScroll;

        for (let k = 0; k < this._shown.length; k++)
        {
            const slot = this._buttons[this._shown[k]];
            const x = start + k*step;
            slot.x = x;
            const layout = slot.button.GetLayout();
            layout.SetOffsetMin(new Vec2(x, 0));
            layout.SetOffsetMax(new Vec2(x + this.slotSize, this.slotHeight));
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

        if (this.ListItemWidth() != this._namesWidth)
            this.FitListNames();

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
                slot.ammo.SetText(endless ? "∞" : "x" + ammo[i]);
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
            this.FitText(this._w.weaponNameText, name, 28, 16, 236, 1, true);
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
            if (slot.level == levels[i] || !slot.pips)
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
        this.FitText(w.bannerTitle, parts[0], 40, 24, 520, 1, true);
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
        const to = new Vec2(halfW - 169, halfH - 61);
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
        this.FitText(w.resultTitle, win ? "Победа!" : "Замок устоял", 40, 26, 500, 1, true);
        w.crown.SetEnabled(win);
        w.resultPercent.SetText("Разрушено " + Math.floor(share*100 + 0.001) + "%");
        const fill = Math.max(0, Math.min(1, share));
        w.resultBarFill.SetEnabled(fill > 0.04);
        w.resultBarFill.GetLayout().SetOffsetMax(new Vec2(5 + Math.max(26, 430*fill), -3));
        this.SetResultCoins(0);
        w.resultChestsText.SetText("из сундуков: +" + chests);
        // c_result has no rays behind its crown
        w.rays.SetEnabled(false);
        w.confetti.SetEnabled(win);
        w.confetti.SetState("fall", win);

        // The rows of the window from the bar down (c_result, c_defeat; concept units, top-left of the screen)
        let y = 417;
        const coinsRow = win || coins > 0;
        w.resultCoins.SetEnabled(coinsRow);
        if (coinsRow)
        {
            this.PlaceIn(w.resultCoins, 120, y + 17, 480, 42);
            y += 59;
        }

        w.resultChests.SetEnabled(chests > 0);
        if (chests > 0)
        {
            this.PlaceIn(w.resultChests, 102, y, 517, 30);
            y += 32;
        }

        w.offer.SetEnabled(!!offer);
        w.resultDivider.SetEnabled(!offer);
        if (offer)
        {
            this.PlaceIn(w.offerLabel, 200, y + 23, 320, 31);
            this.PlaceIn(w.offerDivider1, 98, y + 55, 525, 9);
            this.PlaceIn(w.offerTitle, 118, y + 78, 272, 64);
            this.PlaceIn(w.offerBuy, 420, y + 77, 180, 66);
            this.PlaceIn(w.offerNote, 110, y + 160, 500, 28);
            this.PlaceIn(w.offerDivider2, 98, y + 199, 525, 9);
            this.FitText(w.offerTitle, "Ещё +" + offer.shots + " выстрела: добей замок!", 24, 16, 272, 2, true);
            w.offerPrice.SetText(String(offer.price));
            w.offerBuy.SetTransparency(offer.affordable ? 1 : 0.55);
            this.FitText(w.offerNote, offer.note || "", 19, 14, 420, 1, true);
            y += 202;
        }
        else
        {
            y += 18;
            this.PlaceIn(w.resultDivider, 98, y - 3, 525, 9);
        }

        const buttonsY = y + 22;
        const panelBottom = buttonsY + 99 + 32;
        this.PlaceSides(w.panel, 67, 175, panelBottom - 175);
        this.PlaceMid(w.resultButtons, 102, buttonsY, 517, 99);
        this._resultLayout = { win: win, offersTop: win ? Math.max(726, panelBottom + 79) : Math.max(822, panelBottom + 49), bottom: panelBottom };

        const next = win || toMenu;
        w.resultNext.SetEnabled(next);
        w.resultNext.SetCaption(toMenu ? "В меню" : "Дальше");
        w.resultNext.GetLayer("star").SetEnabled(!toMenu);
        w.resultRetryWide.SetEnabled(!next);
        w.resultButtons.SetEnabled(true);
        this.FitResult(0);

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

    // "Монеты: +N" and the coin after it, the three together in the middle of the row (c_result)
    SetResultCoins(value)
    {
        const w = this._w;
        const amount = "+" + value;
        const unit = 27;
        const w1 = this.TextWidth("Монеты:", true)*unit, w2 = this.TextWidth(amount, true)*unit;
        const left = 240 - (w1 + 10 + w2 + 8 + 37)*0.5;
        const place = (widget, x, width, half) =>
        {
            widget.GetLayout().SetOffsetMin(new Vec2(x, -half));
            widget.GetLayout().SetOffsetMax(new Vec2(x + width, half));
        };
        w.resultCoinsValue.SetText("Монеты:");
        w.resultCoinsAmount.SetText(amount);
        place(w.resultCoinsValue, left, w1 + 30, 21);
        place(w.resultCoinsAmount, left + w1 + 10, w2 + 30, 21);
        place(w.resultCoinsIcon, left + w1 + 10 + w2 + 8, 37, 19);
    }

    // Puts a widget of the result panel (anchored at the middle of its top: the panel stretches with the screen) at a
    // box of the concept screen (720 x 1290 units)
    PlaceIn(widget, x, y, width, height)
    {
        const layout = widget.GetLayout();
        layout.SetOffsetMin(new Vec2(x - 360, -(y - 175 + height)));
        layout.SetOffsetMax(new Vec2(x - 360 + width, -(y - 175)));
    }

    // Puts a widget anchored at both sides of the screen (it stretches with a wider screen, keeping the side margin of
    // the concept) at the height of a box of the concept screen
    PlaceSides(widget, margin, y, height)
    {
        const layout = widget.GetLayout();
        layout.SetOffsetMin(new Vec2(margin, 645 - y - height));
        layout.SetOffsetMax(new Vec2(-margin, 645 - y));
    }

    // Puts a widget anchored at the middle of the screen at a box of the concept screen
    PlaceMid(widget, x, y, width, height)
    {
        const layout = widget.GetLayout();
        layout.SetOffsetMin(new Vec2(x - 360, 645 - y - height));
        layout.SetOffsetMax(new Vec2(x - 360 + width, 645 - y));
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
            this.SetResultCoins(value);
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
            w.pausePlate.SetEnabled(inBattle && !!this._levelText);
            this.FitText(w.pausePlateText, this._levelText || "", 24, 16, 200, 1, true);
            w.resume.SetCaption(inBattle ? "Продолжить" : "Закрыть");
            w.restart.SetEnabled(inBattle);
            w.map.SetEnabled(inBattle);
            w.quality.SetCaption(qualityCaption);

            // The window holds the buttons that are on, from the top (c_pause: 344 x 102 every 152 units)
            const rows = [w.resume, w.restart, w.map, w.quality].filter((b) => b.IsEnabled());
            // The settings of the menu have no level plate under the buttons: a shorter window, its buttons closer to the ribbon
            const first = inBattle ? 151 : 121;
            for (let i = 0; i < rows.length; i++)
            {
                rows[i].GetLayout().SetOffsetMin(new Vec2(120, -(first + i*152.3) - 102));
                rows[i].GetLayout().SetOffsetMax(new Vec2(464, -(first + i*152.3)));
            }

            const height = first + (rows.length - 1)*152.3 + 102 + (inBattle && this._levelText ? 143 : 82);
            const top = 680.5 - height*0.5;
            this.PlaceMid(w.pauseWindow, 67, top, 588, height);
            // c_pause: the close button stands at the right end of the ribbon, over its top edge
            this.PlaceMid(w.pauseClose, 608, top - 136, 71, 71);

            // The game stops under the pause: the window pops in the real time
            this.OpenScreen("pause", w.pause, []);
            this.Tween(w.pauseWindow, [[0, 0.6], [0.18, 1.05], [0.28, 1]], [[0, 0], [0.1, 1]]);
            this.Tween(w.pauseClose, [[0, 0.6], [0.18, 1.05], [0.28, 1]], [[0, 0], [0.1, 1]]);
            this.Tween(w.pauseDim, null, [[0, 0], [0.2, 0.55]]);
        }
        else if (this._open.pause)
        {
            this.CloseScreen("pause", w.pause, []);
            this.Tween(w.pauseWindow, [[0, 1], [0.18, 0.7]], [[0, 1], [0.18, 0]]);
            this.Tween(w.pauseClose, [[0, 1], [0.18, 0.7]], [[0, 1], [0.18, 0]]);
            this.Tween(w.pauseDim, null, [[0, 0.55], [0.18, 0]]);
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
    // one card in a row across the list. The campaign starts with its cards (c_menu); a later chapter has its divider
    BuildCards(tab, chapters)
    {
        this.Init();
        const parent = this._w[tab];
        const list = { items: [], height: 0 };
        let y = this.listTop;
        for (let c = 0; c < chapters.length; c++)
        {
            if (c > 0 || tab != "campaign")
            {
                const chapter = this.Make(this._templates.chapter, parent, "chapter " + c);
                this.FitText(this.Find(chapter, "title"), chapters[c].title, 40, 20, 470, 1, true);
                this.FitText(this.Find(chapter, "sub"), chapters[c].sub || "", 20, 16, 560);
                this.PlaceTop(chapter, y, this.chapterHeight, this.sideMargin);
                y += this.chapterHeight + 14;
            }

            const cards = chapters[c].cards;
            for (let i = 0; i < cards.length; i++)
            {
                const card = this.Make(this._templates.card, parent, "card " + cards[i].id);
                this.PlaceTop(card, y, this.cardHeight, this.sideMargin);
                this.SetPreview(this.Find(card, "preview"), cards[i].preview);
                this.Find(card, "badge/number").SetText(String(cards[i].number));
                if (i == 0 && c == 0)
                    this._badgeCaption = this.FitHeight("Уровень", 11, 7, 48);
                this.Find(card, "badge/caption").SetHeight(this._badgeCaption);
                const name = this.Find(card, "name");
                const room = this.ListItemWidth() - 392;
                if (this.TextWidth(cards[i].name)*30 <= room)
                    this.FitText(name, cards[i].name, 30, 30, room);
                else
                    this.FitText(name, cards[i].name, 30, 17, room, 2);
                this.Find(card, "hard").SetEnabled(!!cards[i].hard);
                list.items.push({ widget: card, id: cards[i].id, y: y, margin: this.sideMargin, h: this.cardHeight, nameText: cards[i].name,
                                  frame: this.Find(card, "frame"), frameLocked: this.Find(card, "frame locked"),
                                  lock: this.Find(card, "lock"), padlock: this.Find(card, "padlock"), glow: this.Find(card, "glow"),
                                  stars: this.Find(card, "stars"), play: this.Find(card, "play"), name: name,
                                  badge: this.Find(card, "badge"), preview: this.Find(card, "preview"), state: "" });
                y += this.cardHeight + this.cardGap;
            }
        }

        list.height = y + 24;
        this._lists[tab] = list;
    }

    // A preview of a castle (640 x 320) shows its middle at the proportions of the picture box of the card
    SetPreview(image, path)
    {
        image.SetImageName(path);
        const width = Math.round(320*161/138);
        try
        {
            image.GetImage().textureSrcRect = { left: (640 - width)*0.5, bottom: 0, right: (640 + width)*0.5, top: 320 };
        }
        catch (e)
        {
            print("GameHud: no preview crop " + e);
        }
    }

    // rows - [{ name, icon }] of the weapons
    BuildArsenal(title, sub, rows)
    {
        this.Init();
        const parent = this._w.arsenal;
        const list = { items: [], height: 0 };
        let y = 0;
        const chapter = this.Make(this._templates.chapter, parent, "chapter");
        const titleLabel = this.Find(chapter, "title");
        this.FitText(titleLabel, title, 40, 26, 460, 1, true);
        this.Find(chapter, "sub").SetEnabled(false);
        // The gold dots stand at the ends of the title (c_arsenal)
        const half = this.DrawnWidth(title, this.FitHeight(title, 40, 26, 460, 1, true), true)*0.5 + 14;
        this.Find(chapter, "dot left").GetLayout().SetOffsetMin(new Vec2(-half - 14, -38));
        this.Find(chapter, "dot left").GetLayout().SetOffsetMax(new Vec2(-half, -24));
        this.Find(chapter, "dot right").GetLayout().SetOffsetMin(new Vec2(half, -38));
        this.Find(chapter, "dot right").GetLayout().SetOffsetMax(new Vec2(half + 14, -24));
        this.PlaceTop(chapter, y + this.listTop - 14, 72, this.sideMargin);
        y += this.listTop - 14 + 72;

        for (let i = 0; i < rows.length; i++)
        {
            const row = this.Make(this._templates.row, parent, "row " + i);
            this.PlaceTop(row, y, this.rowHeight, this.sideMargin);
            this.Find(row, "icon").SetImageName(rows[i].icon);
            list.items.push(this.ShopItem(row, i, y, this.sideMargin, this.rowHeight));
            y += this.rowHeight + this.rowGap;
        }

        list.height = y + 24;
        this._lists.arsenal = list;
    }

    ShopItem(row, id, y, margin, height)
    {
        const locked = this.Find(row, "locked");
        return { widget: row, id: id, y: y, margin: margin, h: height, buy: this.Find(row, "buy"), max: this.Find(row, "max"),
                 title: this.Find(row, "title"), info: this.Find(row, "info"), pips: this.Find(row, "pips"),
                 level: this.Find(row, "pips/level"), locked: locked, lockText: this.Find(locked, "text"), icon: this.Find(row, "icon") };
    }

    // Puts a widget of a list at y from the top of the content, across it with a margin at both sides (it stretches
    // with the screen)
    PlaceTop(widget, y, height, margin)
    {
        const layout = widget.GetLayout();
        layout.SetAnchorMin(new Vec2(0, 1));
        layout.SetAnchorMax(new Vec2(1, 1));
        layout.SetOffsetMin(new Vec2(margin, -y - height));
        layout.SetOffsetMax(new Vec2(-margin, -y));
    }

    // The width of the cards and the rows: the screen less the side margins
    ListItemWidth()
    {
        const width = this.GetWidth();
        return (width > 1 ? width : 720) - this.sideMargin*2;
    }

    // The names of the cards and the rows take the width the screen leaves them
    FitListNames()
    {
        const width = this.ListItemWidth();
        const cards = [].concat((this._lists.campaign || { items: [] }).items, (this._lists.tests || { items: [] }).items);
        for (let i = 0; i < cards.length; i++)
        {
            const item = cards[i];
            const room = width - 392;
            if (this.TextWidth(item.nameText)*30 <= room)
                this.FitText(item.name, item.nameText, 30, 30, room);
            else
                this.FitText(item.name, item.nameText, 30, 17, room, 2);
        }

        this._namesWidth = width;
        if (this._lastRows)
            this.ShowUpgrades(this._lastRows);
    }

    // cards - by the id of the card: { stars, locked, current }. Every card shows its stars; the current one its play
    // button, a locked one its padlock (c_menu)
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
                item.frame.SetEnabled(!state.locked);
                item.frameLocked.SetEnabled(state.locked);
                item.padlock.SetEnabled(state.locked);
                item.glow.SetEnabled(!!state.current);
                item.play.SetEnabled(!!state.current);
                item.badge.SetTransparency(state.locked ? 0.6 : 1);
                item.stars.SetTransparency(state.locked ? 0.7 : 1);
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

        this._lastRows = rows;
        for (let i = 0; i < list.items.length && i < rows.length; i++)
            this.FillShopRow(list.items[i], rows[i], false);
    }

    // A row of the shop (c_arsenal): a weapon owned shows its level and the price of its next upgrade on the green
    // button, a weapon for sale its price on the orange one, a weapon of a later level the padlock and the level it
    // comes in. offer - a row of the offers under the result (c_result): the name and the orange price only
    FillShopRow(item, row, offer)
    {
        if (offer)
            this.FitText(item.title, row.title, 30, 20, 250, 2, true);
        else
        {
            this.FitText(item.title, row.title, 34, 22, this.ListItemWidth() - 381, 1, true);
            item.title.SetColor(row.locked ? new Color4(128, 136, 150, 255) : new Color4(112, 72, 44, 255));
        }

        item.pips.SetEnabled(!offer && row.owned && !row.locked);
        if (item.level && !offer)
            item.level.SetText("ур. " + (row.level + 1));

        const maxed = row.owned && row.level >= row.maxLevel;
        item.buy.SetEnabled(!row.locked);
        item.locked.SetEnabled(!!row.locked);
        this.FitText(item.lockText, (row.lockText || "").replace("\n", " "), 20, 15, 175, 2, true);
        item.buy.SetCaption(maxed ? "" : String(row.price));
        item.buy.GetLayer("coin").SetEnabled(!maxed);
        const green = item.buy.GetLayer("green");
        if (green)
            green.SetEnabled(row.owned && !maxed);
        item.max.SetEnabled(maxed);
        item.buy.SetTransparency(maxed || !row.affordable ? 0.6 : 1.0);
        if (item.icon)
            item.icon.SetTransparency(row.locked ? 0.45 : 1);

        const lockedLayer = item.widget.GetLayer("locked");
        if (lockedLayer)
            lockedLayer.SetEnabled(!!row.locked);
    }

    // The result from the crown over the ribbon to the last row of the offers fits the height of the screen
    FitResult(offerRows)
    {
        const layout = this._resultLayout;
        if (!layout)
            return;

        const pitch = layout.win ? this.offerHeight + this.offerGap : this.offerTallHeight + this.offerGap;
        const bottom = offerRows > 0 ? layout.offersTop + 76 + offerRows*pitch - this.offerGap + 28 : layout.bottom;
        const need = Math.max(645 - 40, bottom - 645) + 8;
        const scale = Math.min(1, this.GetHeight()*0.5/need);
        this._w.result.GetTransform().SetScale2D(new Vec2(scale, scale));
        return bottom;
    }

    // The offers under the result (c_result: rows of 95 units; c_defeat: rows of 147): an empty list hides them
    ShowOffers(rows)
    {
        this.Init();
        const w = this._w;
        const layout = this._resultLayout || { win: true, offersTop: 726 };
        w.offers.SetEnabled(rows.length > 0);
        const bottom = this.FitResult(rows.length);
        if (rows.length > 0)
            this.PlaceSides(w.offers, 59, layout.offersTop, bottom - layout.offersTop);

        const height = layout.win ? this.offerHeight : this.offerTallHeight;
        this._offerItems = this._offerItems || [];
        for (let i = 0; i < rows.length; i++)
        {
            if (!this._offerItems[i])
            {
                const row = this.Make(this._templates.offer, w.offersList, "offer " + i);
                const index = i;
                const item = this.ShopItem(row, i, 0, 0, height);
                item.slot = this.Find(row, "slot");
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
            this.PlaceTop(item.widget, i*(height + this.offerGap), height, 0);
            const slot = item.slot.GetLayout();
            slot.SetOffsetMin(new Vec2(layout.win ? 0 : 10, layout.win ? -49 : -62));
            slot.SetOffsetMax(new Vec2(layout.win ? 105 : 127, layout.win ? 49 : 61));
            item.icon.SetImageName(rows[i].icon);
            this.FillShopRow(item, rows[i], true);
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
        // One header and one frame for both tabs (c_menu): switching tabs changes only the list
        w.menuBg.SetEnabled(true);
        w.menuPaper.SetEnabled(true);
        w.menuCover.SetEnabled(false);
        w.menuPaperCap.SetEnabled(false);
        w.menuArc.SetEnabled(true);
        w.menuArcArsenal.SetEnabled(false);
        w.menuBgArsenal.SetEnabled(false);
        w.menuPaperArsenal.SetEnabled(false);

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
            const left = item.margin;
            const width = this._list.GetFrameWidth() - item.margin*2;
            if (x < left || x > left + width || y < item.y || y > item.y + item.h)
                continue;

            if (this._tab == "arsenal")
            {
                // The buy button sits at the right of the row
                if (x > left + 380 && item.buy.IsEnabled() && this._handlers.upgrade)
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
