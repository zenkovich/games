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
        this.playRoom = 200;     // Room under the last card of the castles for the big "to battle" button over the list
        this.bankOfferHeight = 312;
        this.offerHeight = 97;   // Rows of the offers under the result after a win (c_result)
        this.offerTallHeight = 147; // ... and after a loss (c_defeat)
        this.offerGap = 12;
        this.chapterHeight = 90;
        this.emptyTransparency = 0.45;
        this.blockedTransparency = 0.5; // The dock while the battery cannot fire: a show, a shot that obeys the finger...
        this.cooldownTransparency = 0.5; // The shade of a weapon reloading
        this.dockGlide = 9;      // How fast the dock scrolls to the weapon in hands, the share of the way a second
        this.dockInertia = 4;    // How fast a flicked dock slows down, per second
        this.dockStopSpeed = 120; // A finger on a dock gliding faster than this (units a second) stops it and picks nothing
        this.coinBurst = 0.32;   // Seconds the coins of a chest spring out into a heap ...
        this.coinHold = 0.22;    // ... stay there ...
        this.coinStagger = 0.08; // ... then leave one after another ...
        this.coinFlight = 0.62;  // ... and fly this long to the counter
        this.coinSpin = 9;       // Radians a second a coin turns over in flight
        this.coinThickness = 9;  // Width of a coin's edge seen side on
        this.sparkTime = 0.55;   // Seconds a spark of a coin taken by the counter lives
        this.rollTime = 0.5;     // Seconds a counter rolls to its new value
        this.stageStep = 128;    // Distance between the medallions of the stage track when they fit
        this.stageSize = 125;
        this.stageScale = 0.8;   // The medallions are drawn this much smaller than their box ...
        this.stageLift = 24;     // ... and this much higher in the track
        this.stageRing = 51;     // Outer radius of the ring of destruction round a medallion ...
        this.stageRingNow = 67;  // ... and round the bigger one of the stage in play
        this.closeTime = 0.22;   // Seconds a window takes to close
        this.drawnEm = 1.32;     // The em the fonts draw at a text height, in that height (Alegreya SC measured on the
        this.drawnEmSerif = 1.27; // screen: "Арсенал" at 40 is 198 units wide)
        this.pauseButtonWidth = 440; // The buttons of the pause: the icon and the caption stand together in the middle,
        this.pauseSide = 30;         // this far at least from the sides
        this.pauseIcon = 58;
        this.coinRoom = 122;     // The width the number of a coin plate (c_hud: 200 wide) may take right of the coin
        this.coinTarget = 206;   // The coins fly to the coin of the plate this far from the right edge of the screen
        this.pauseIconShift = { restart: 7 }; // The ring of the retry arrow stands left of its picture's middle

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
        this._dockTarget = null;  // The scroll the dock glides to, to the weapon in hands
        this._revealIndex = -1;   // The weapon to bring into view once the dock has its width
        this._dockBlocked = false;
        this._dockPress = null;
        this._dockSpeed = 0;      // Units a second a flicked dock glides on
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
        this._sparks = [];
        this._time = 0;
        this._gameTime = 0;
        this._timers = [];
        this._tweens = [];
        this._open = { result: false, pause: false, menu: false, bonusShop: false, loading: false };
        this._closing = {};
        this._stagesUsed = false;
        this._stagesKey = "";
        this._stageTrack = "";
        this._stageTaken = [];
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
            rays: "result/rays", confetti: "result/confetti", ribbon: "result/window/ribbon", resultTitle: "result/window/ribbon/title",
            crown: "result/window/ribbon/crown", resultStars: "result/window/stars", panel: "result/window/panel", emblem: "result/window/emblem",
            heralds: "result/window/ribbon/heralds", resultWindow: "result/window",
            coach: "coach", coachDimTop: "coach/dim top", coachDimBottom: "coach/dim bottom", coachDimLeft: "coach/dim left",
            coachDimRight: "coach/dim right", coachHole: "coach/hole", coachFrame: "coach/frame", coachTap: "coach/tap",
            coachBubble: "coach/bubble", coachIcon: "coach/bubble/icon", coachTitle: "coach/bubble/title",
            coachText: "coach/bubble/text", coachNext: "coach/bubble/next", tabArsenal: "menu/bottom/tabs/arsenal",
            resultPercent: "result/window/panel/percent", resultCoins: "result/window/panel/coins", resultCoinsValue: "result/window/panel/coins/value",
            resultCoinsAmount: "result/window/panel/coins/amount", resultCoinsIcon: "result/window/panel/coins/icon", pausePlate: "pause/window/plate",
            resultTopCoins: "result/top/coins", resultTopCoinsValue: "result/top/coins/value",
            pausePlateText: "pause/window/plate/text",
            resultChests: "result/window/panel/chests", resultChestsText: "result/window/panel/chests/text", offer: "result/window/panel/offer",
            offerBuy: "result/window/panel/offer/buy", offerPrice: "result/window/panel/offer/buy/price", offerNote: "result/window/panel/offer/note",
            offers: "result/window/offers", offersList: "result/window/offers/list",
            resultButtons: "result/window/buttons", resultMenu: "result/window/buttons/menu", resultRetry: "result/window/buttons/retry",
            resultNext: "result/window/buttons/next", resultRetryWide: "result/window/buttons/retry wide",
            resultBar: "result/window/panel/bar", resultBarFill: "result/window/panel/bar/fill", resultDivider: "result/window/panel/divider",
            offerLabel: "result/window/panel/offer/label", offerTitle: "result/window/panel/offer/title",
            offerDivider1: "result/window/panel/offer/divider 1", offerDivider2: "result/window/panel/offer/divider 2",
            offersTitle: "result/window/offers/title", offersTitleText: "result/window/offers/title/text", offersPanel: "result/window/offers/panel",
            pauseClose: "pause/window/close",
            pauseDim: "pause/dim", pauseWindow: "pause/window", pauseTitle: "pause/window/ribbon/title",
            resume: "pause/window/resume", restart: "pause/window/restart", map: "pause/window/map", quality: "pause/window/quality",
            language: "pause/window/language", sound: "pause/window/sound", music: "pause/window/music",
            haptics: "pause/window/haptics",
            menuList: "menu/list", content: "menu/list/content", campaign: "menu/list/content/campaign",
            arsenal: "menu/list/content/arsenal", tests: "menu/list/content/tests", bonus: "menu/list/content/bonus",
            bank: "menu/list/content/bank",
            menuCoins: "menu/top/coins/value", menuCoinsPill: "menu/top/coins", menuPlay: "menu/play", menuPlayLevel: "menu/play/level",
            settings: "menu/top/settings", tabs: "menu/bottom/tabs", menuBg: "menu/bg", menuPaper: "menu/paper",
            menuBgArsenal: "menu/bg arsenal", menuPaperArsenal: "menu/paper arsenal",
            menuCover: "menu/cover", menuPaperCap: "menu/paper cap",
            menuArc: "menu/top/arc", menuArcArsenal: "menu/top/arc arsenal",
            cheats: "cheats", cheatGrid: "cheats/grid", cheatInfo: "cheats/info",
            bonuses: "battle/bonuses", bonusShop: "bonus shop", shopWindow: "bonus shop/window", shopTitle: "bonus shop/window/ribbon/title",
            shopArt: "bonus shop/window/art", shopText: "bonus shop/window/text", shopHave: "bonus shop/window/have",
            shopOne: "bonus shop/window/one", shopPack: "bonus shop/window/pack", shopPackTag: "bonus shop/window/pack/tag",
            shopCoins: "bonus shop/window/coins", shopCoinsValue: "bonus shop/window/coins/value", shopClose: "bonus shop/window/close",
            resultReward: "result/window/panel/reward", resultRewardLabel: "result/window/panel/reward/label",
            menuBack: "menu/top/back", fps: "fps",
            loading: "loading", loadingSpinner: "loading/spinner", loadingCaption: "loading/caption"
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
                            bonusRow: this.Find(t, "bonus row"),
                            weapon: this.Find(t, "weapon"), offer: this.Find(t, "offer"), bankRow: this.Find(t, "bank row"),
                            bankOffer: this.Find(t, "bank offer") };

        // Advances of the letters of the fonts (Nunito Black; serif: Alegreya SC Bold), in thousandths of the em: texts are fitted to their boxes
        const font = {
            chars: " !\"#$%&'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_`abcdefghijklmnopqrstuvwxyz{|}~АБВГДЕЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯабвгдежзийклмнопрстуфхцчшщъыьэюяЁё·—–∞«»…ÀÁÂÃÄÅÆÇÈÉÊËÌÍÎÏÑÒÓÔÕÖØÙÚÛÜÝßàáâãäåæçèéêëìíîïñòóôõöøùúûüýÿ¿¡ºª’‘“”",
 codes: "7y7kebgogoqsla7hbbbbcogo7kcd7k9pgogogogogogogogogogo7k7kgogogodaqil7jij4luh2g3krlu8oaujsg9okl2mfismfjmi3hwkskmvcjehxhdb59pb5godwb3fsh8dgh8ffb6hegu7t7zg49op2gugqh8h8c2dsbugpf2o4fwf1djc68sc6gol7j4jig3mwh2tphgl2l2jwl9oklumflnisj4hwixpwjen9k1uavwmyqlj4j4u7jqgah7gidgi1fxoef7hghggnhcjwhlh7hihqdye4fjoqgei6goo7p7i9n3fxeuo9gbh2fx7krsdwgofifimol7l7l7l7l7l7ryj4h2h2h2h28o8o8o8ol2mfmfmfmfmfmfkskskskshxjgfsfsfsfsfsfso6dgffffffff7t7t7t7tgugqgqgqgqgqgqgpgpgpgpf1f1da7kaa9u7k7kdydy"
        };
        const serif = "4u7c8welcyjqjn4w8282bje27h9v7n95dz9ydfbyd2bvczbvdccv6m6md4e2d48lnxhdhfh4jagkeri6kra598i9eqndk8irg0iwhtezfri9hcqqixgig48t958tdmclb2f4f2ekgce8csffhl8w86frcsjqh9fvdvfzfecxdnfeewmrgaehdv8x9c8xe2hdhfhfejj0gkqsf8kvkviiilndkrirk3g0h4frgfktixkdhqtztsinp4ghh5ryhof4f1f2cng5e8mwd5hohofxfxjqhlfvh4dvekdnehhygahhfcpapbg7lsebeonkf7gke86moeeweachchishdhdhdhdhdhdo4h4gkgkgkgka5a5a5a5k8iriririririri9i9i9i9gij1f4f4f4f4f4f4kseke8e8e8e88w8w8w8wh9fvfvfvfvfvfvfefefefeeheh8l7c9t9g5z5zb1b1";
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
                                    text: null, iconName: "", scale: 1, fill: -1 });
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
        w.language.onClick = call("language", "pause");
        w.sound.onClick = call("sound", "pause");
        w.music.onClick = call("music", "pause");
        w.haptics.onClick = call("haptics", "pause");
        w.settings.onClick = call("settings", "menu");
        w.menuBack.onClick = call("bankClose", "menu");
        // A tap on a coin plate opens the bank: the press area over the plate, the plate flashes
        for (const plate of [w.coins, w.menuCoinsPill, w.resultTopCoins, w.shopCoins])
        {
            const tap = this.Find(plate, "tap");
            if (!tap)
                continue;

            tap.onClick = () =>
            {
                this.Replay(plate, "take");
                if (this._handlers.coins)
                    this._handlers.coins();
            };
        }
        w.shopClose.onClick = call("bonusClose", "bonusShop");
        w.shopOne.onClick = () => this.ShopPressed(false);
        w.shopPack.onClick = () => this.ShopPressed(true);
        this._bonusButtons = {};
        const bonuses = w.bonuses.GetChildren();
        for (let i = 0; i < bonuses.length; i++)
        {
            const kind = String(bonuses[i].GetName());
            const button = bonuses[i];
            this._bonusButtons[kind] = { button: button, count: this.Find(button, "count"), plus: this.Find(button, "plus"),
                                         active: this.Find(button, "active"), lock: this.Find(button, "lock"),
                                         lockLevel: this.Find(button, "lock/pill/level"), armed: false, text: "" };
            button.onClick = () =>
            {
                if (this._open.bonusShop)
                    return;

                this.Replay(button, "bump");
                if (this._handlers.bonus)
                    this._handlers.bonus(kind);
            };
        }

        for (const dim of [w.coachDimTop, w.coachDimBottom, w.coachDimLeft, w.coachDimRight])
            dim.onClick = () => this.CoachTapped(false);
        w.coachTap.onClick = () => this.CoachTapped(true);

        const tabs = w.tabs.GetChildren();
        for (let i = 0; i < tabs.length; i++)
        {
            const name = String(tabs[i].GetName());
            tabs[i].onClick = () => { if (this._handlers.tab) this._handlers.tab(name); };
        }

        w.menuPlay.onClick = () =>
        {
            if (this._handlers.play)
                this._handlers.play();
        };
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

        // The test castles and the bonus levels have no tab in the menu: the cheats open their lists
        for (const tab of ["tests", "bonus"])
        {
            const button = this.Find(this._w.cheatGrid, tab);
            if (!button || handlers[tab])
                continue;

            button.onClick = () =>
            {
                if (handlers.close)
                    handlers.close();

                if (this._handlers.map)
                    this._handlers.map();

                if (this._handlers.tab)
                    this._handlers.tab(tab);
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
    // minHeight; below that the label's dots end it). lines - the lines a wrapped label may take
    FitText(label, text, maxHeight, minHeight, width, lines, serif)
    {
        const w = width > 1 ? width : label.GetTransform().GetWidth();
        label.SetHeight(this.FitHeight(text, maxHeight, minHeight, w, lines, serif));
        label.SetText(text);
    }

    FitHeight(text, maxHeight, minHeight, width, lines, serif)
    {
        let height = maxHeight;
        if ((lines || 1) <= 1)
        {
            const em = this.TextWidth(text, serif);
            while (height > minHeight && em*height > width)
                height -= 1;

            return height;
        }

        // A wrapped text breaks between whole words: they are laid out line by line as the label does
        const words = String(text).split(" ").map((w) => this.TextWidth(w, serif)*1.04);
        const space = this.TextWidth(" ", serif);
        const fits = (h) =>
        {
            let count = 1, line = 0;
            for (const w of words)
            {
                if (w*h > width)
                    return false;

                const next = line > 0 ? line + space + w : w;
                if (next*h > width)
                {
                    count++;
                    line = w;
                }
                else
                    line = next;
            }

            return count <= lines;
        };

        while (height > minHeight && !fits(height))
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
            const cooldown = this.Find(button, "cooldown");
            cooldown.SetTransparency(this.cooldownTransparency);
            this._buttons.push({ button: button, ammo: this.Find(button, "ammo"), pips: this.Find(button, "pips"),
                                 cooldown: cooldown, cooling: -1, level: -1 });
        }
    }

    Make(template, parent, name)
    {
        return this._factory.Make(template, parent, name);
    }

    DestroyChildren(parent)
    {
        const old = parent.GetChildren();
        for (let i = old.length - 1; i >= 0; i--)
            old[i].Destroy();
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
        this.UpdateDock(dt);
        this.UpdateList(dt);
        this.PlaceCoach();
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

    // real - the window goes away in the real time: it closes over a paused battle
    CloseScreen(screen, widget, parts, real)
    {
        if (!this._open[screen])
            return;

        this._open[screen] = false;
        this._closing[screen] = true;
        for (let i = 0; i < parts.length; i++)
            parts[i].widget.SetState(parts[i].state, false);

        this.HideLater(widget, this.closeTime, () => { delete this._closing[screen]; }, real);
    }


    // ---------------------------------------------------------------------------------------------------------------
    // Loading

    // The loading screen over everything while a level is built: it fades in, its arc turns until it fades out
    ShowLoading(visible)
    {
        this.Init();
        const w = this._w;
        if (!w.loading)
            return;

        if (visible)
        {
            if (w.loadingCaption)
                w.loadingCaption.SetText(GameFlow.T("Загрузка..."));

            this.OpenScreen("loading", w.loading, [{ widget: w.loading, state: "show" }, { widget: w.loadingSpinner, state: "spin" }]);
        }
        else
            this.CloseScreen("loading", w.loading, [{ widget: w.loading, state: "show" }], true);
    }

    // Whether the loading screen covers the screen whole: shown and faded in
    IsLoadingCovering()
    {
        const w = this._w;
        return !!(w.loading && this._open.loading && w.loading.GetTransparency() >= 0.999);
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
        this.FitText(w.levelName, name, 34, 17, 236);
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
            for (let i = 0; i < count; i++)
                this._stageItems[i].fill = -1;
        }

        // The rings show how far every stage is knocked down, the ones waiting for their turn too
        for (let i = 0; i < count; i++)
        {
            const item = this._stageItems[i];
            const taken = !!stages[i].taken;
            const fill = taken ? 1 : Math.max(0, Math.min(1, i == current ? share : stages[i].share || 0));
            if (Math.abs(fill - item.fill) <= 0.004)
                continue;

            item.fill = fill;
            item.ring.SetEnabled(taken || i == current || fill > 0.004);
            item.ring.GetImage().SetFill(fill);
        }
    }

    // Every medallion wears a ring of the destruction of its stage round its disc, filling up to its goal - the one in
    // play and the ones ahead hit before their turn; a taken one full. The disc of the one in play is bigger
    PlaceStageRing(item, now, taken)
    {
        const radius = now ? this.stageRingNow : this.stageRing;
        for (const ring of [item.ringBack, item.ring])
        {
            const layout = ring.GetLayout();
            layout.SetOffsetMin(new Vec2(-radius, -radius));
            layout.SetOffsetMax(new Vec2(radius, radius));
        }

        item.ringBack.SetEnabled(true);
        item.ring.SetEnabled(now || taken || item.fill > 0.004);
    }

    LayoutStages(stages, count, current, width)
    {
        const step = Math.min(this.stageStep, width/count);
        const scale = Math.min(this.stageScale, (step - 6)/this.stageSize);
        const lift = this.stageLift;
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
            layout.SetOffsetMin(new Vec2(center - this.stageSize*0.5, -125 + lift));
            layout.SetOffsetMax(new Vec2(center + this.stageSize*0.5, lift));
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
            this.PlaceStageRing(item, now, taken);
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
            arrow.GetLayout().SetOffsetMin(new Vec2(x - 8, -75 + lift));
            arrow.GetLayout().SetOffsetMax(new Vec2(x + 8, -51 + lift));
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
        this.FitText(w.stageBannerTitle, name || GameFlow.T("Этап"), 40, 24, 480, 1, true);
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
        this._dockTarget = null;
        this._dockSpeed = 0;
        this._revealIndex = -1;
        this._ammo = [];
        this._selected = -1;
        for (const slot of this._buttons)
            slot.cooling = -1;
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

    // A finger dragged along the dock scrolls it, a tap picks the weapon under it; the dock glides to the weapon in hands
    UpdateDock(dt)
    {
        if (!this._w.battle.IsEnabled())
            return;

        if (this._w.weapons.GetTransform().GetWidth() != this._placedWidth)
            this.PlaceWeapons();

        if (this._revealIndex >= 0)
            this.RevealSlot(this._revealIndex);

        if (this._dockTarget !== null)
        {
            const way = this._dockTarget - this._dockScroll;
            if (Math.abs(way) < 0.5)
            {
                this._dockScroll = this._dockTarget;
                this._dockTarget = null;
            }
            else
                this._dockScroll += way*Math.min(1, dt*this.dockGlide);

            this.PlaceWeapons();
        }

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
        {
            this._dockPress = { x: x, scroll: this._dockScroll, dragging: false, speed: 0,
                                stopped: Math.abs(this._dockSpeed) > this.dockStopSpeed };
            this._dockSpeed = 0;
        }

        const press = this._dockPress;
        if (press && area.IsDown())
        {
            const moved = x - press.x;
            if (Math.abs(moved) > this.dragStart)
                press.dragging = true;

            if (press.dragging)
            {
                this._dockTarget = null;
                const before = this._dockScroll;
                this._dockScroll = Math.min(this.GetDockRange(), Math.max(0, press.scroll - moved));
                if (dt > 0)
                    press.speed = (this._dockScroll - before)/dt*0.6 + press.speed*0.4;

                this.PlaceWeapons();
            }
        }
        else if (!press && this._dockSpeed != 0)
            this.GlideDock(dt);

        if (released && press)
        {
            if (press.dragging)
                this._dockSpeed = press.speed;
            else if (!press.stopped)
                this.TapDock(x);

            this._dockPress = null;
        }
    }

    // The dock flicked by a finger goes on and slows down; it stops dead at its ends
    GlideDock(dt)
    {
        const range = this.GetDockRange();
        const next = this._dockScroll + this._dockSpeed*dt;
        this._dockScroll = Math.max(0, Math.min(range, next));
        this._dockSpeed *= Math.max(0, 1 - dt*this.dockInertia);
        if (next <= 0 || next >= range || Math.abs(this._dockSpeed) < 8)
            this._dockSpeed = 0;

        this.PlaceWeapons();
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
                this.ShadeSlot(i);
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

    // The dock glides so that the weapon in hands comes into view; while the dock has no width yet (the battle comes in
    // with a show) it waits for it
    RevealSlot(index)
    {
        const k = this._shown.indexOf(index);
        const width = this._w.weapons.GetTransform().GetWidth();
        if (k < 0)
            return;

        if (width <= 0)
        {
            this._revealIndex = index;
            return;
        }

        this._revealIndex = -1;
        const range = this.GetDockRange();
        if (range <= 0)
            return;

        const from = this._dockTarget !== null ? this._dockTarget : this._dockScroll;
        const left = this.dockMargin + k*this.slotStep - from;
        let target = from;
        if (left < this.dockMargin)
            target = k*this.slotStep;
        else if (left + this.slotSize > width - this.dockMargin)
            target = this.dockMargin*2 + k*this.slotStep + this.slotSize - width;

        this._dockTarget = Math.max(0, Math.min(range, target));
        this._dockSpeed = 0;
    }

    // ready - the battery may fire once reloaded; reload - the share of the reload of the weapon in hands still to go.
    // While the battery cannot fire the dock dims; the weapon reloading wears a shade that turns away round its button
    SetWeaponsReady(ready, reload)
    {
        this.Init();
        const blocked = !ready;
        if (blocked != this._dockBlocked)
        {
            this._dockBlocked = blocked;
            for (let i = 0; i < this._buttons.length; i++)
                this.ShadeSlot(i);
        }

        for (let i = 0; i < this._buttons.length; i++)
        {
            const slot = this._buttons[i];
            const share = i == this._selected ? Math.max(0, Math.min(1, reload)) : 0;
            const fill = share < 0.005 ? 0 : share;
            if (fill == 0 ? slot.cooling == 0 : Math.abs(fill - slot.cooling) < 0.01)
                continue;

            slot.cooling = fill;
            slot.cooldown.SetEnabled(fill > 0);
            if (fill > 0)
                slot.cooldown.GetImage().SetFill(fill);
        }
    }

    // A button of the dock: dim without shots, dimmer while the battery cannot fire
    ShadeSlot(index)
    {
        const slot = this._buttons[index];
        const shots = this._endless || this._ammo[index] > 0;
        slot.button.SetTransparency((shots ? 1.0 : this.emptyTransparency)*(this._dockBlocked ? this.blockedTransparency : 1.0));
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

    // ---------------------------------------------------------------------------------------------------------------
    // Bonuses

    // rows - [{ kind, icon, count (-1 - free), active }] of the row over the dock; an empty list hides it. A bonus with
    // charges shows them on its badge, an empty one a plus: a tap buys it; the armed one wears a breathing gold ring
    SetBonuses(rows)
    {
        this.Init();
        const w = this._w;
        this._bonusRows = rows.length;
        w.bonuses.SetEnabled(rows.length > 0 && !this._bonusesHidden);
        for (const row of rows)
        {
            const item = this._bonusButtons[row.kind];
            if (!item)
                continue;

            const empty = row.count == 0;
            item.plus.SetEnabled(empty && !row.locked);
            item.count.SetEnabled(!empty && !row.locked);
            if (item.locked !== !!row.locked || item.from !== row.from)
            {
                item.locked = !!row.locked;
                item.from = row.from;
                item.lock.SetEnabled(item.locked);
                if (item.locked)
                    this.FitText(item.lockLevel, GameFlow.T("ур. {0}", row.from), 20, 13, 50, 1);
            }

            const text = row.count < 0 ? "∞" : String(row.count);
            if (text != item.text)
            {
                const more = item.text !== "" && row.count > parseInt(item.text);
                item.text = text;
                item.count.SetText(text);
                if (more)
                    this.Replay(item.count, "bump");
            }

            if (item.armed != !!row.active)
            {
                item.armed = !!row.active;
                item.active.SetEnabled(item.armed);
                if (item.armed)
                    this.Replay(item.active, "glow");
            }
        }

        this.PlaceActions();
    }

    // The column of the bonuses steps aside while a tutorial of a weapon has the screen: its hole spans the whole field
    SetBonusesHidden(hidden)
    {
        this.Init();
        if (this._bonusesHidden === hidden)
            return;

        this._bonusesHidden = hidden;
        this._w.bonuses.SetEnabled(!hidden && (this._bonusRows || 0) > 0);
        this.PlaceActions();
    }

    // The buttons of the actions (release the hook, set the charges off) stand at the bottom right; the column of the
    // bonuses takes that place, they stand left of it then
    PlaceActions()
    {
        const w = this._w;
        const shift = w.bonuses.IsEnabled() ? -w.bonuses.GetTransform().GetWidth() - 12 : 0;
        if (this._actionShift === shift)
            return;

        this._actionShift = shift;
        for (const action of [w.release, w.detonate])
        {
            const layout = action.GetLayout();
            layout.SetOffsetMin(new Vec2(-136 + shift, 250));
            layout.SetOffsetMax(new Vec2(-16 + shift, 390));
        }
    }

    // ready - the bonuses can be used now: between the stages (a fall, its show, the move of the battery) the column
    // dims as the dock does
    SetBonusesReady(ready)
    {
        if (this._bonusesReady === ready)
            return;

        this._bonusesReady = ready;
        for (const kind in this._bonusButtons)
            this._bonusButtons[kind].button.SetTransparency(ready ? 1 : this.blockedTransparency);
    }

    // A tap on the coins taken by the corner of the cheats over them: the coins shown there flash; false - none are
    // shown (the windows over the battle have their own)
    TapCoins()
    {
        const w = this._w;
        const plate = this._open.result ? w.resultTopCoins : this._open.menu ? w.menuCoinsPill : w.battle.IsEnabled() ? w.coins : null;
        if (!plate || this._open.pause || this._open.bonusShop || this.IsCoachWaiting())
            return false;

        this.Replay(plate, "take");
        return true;
    }

    // The button of a bonus in the column, for the coach after its purchase
    BonusButton(kind)
    {
        const item = this._bonusButtons[kind];
        return item && this._w.bonuses.IsEnabled() ? item.button : null;
    }

    // The left edge of the column of the bonuses from the middle of the HUD when it is shown, else null
    BonusColumnLeft(mx)
    {
        const w = this._w;
        return w.bonuses.IsEnabled() ? w.bonuses.GetTransform().GetWorldRect().left - mx : null;
    }

    BumpBonus(kind)
    {
        const item = this._bonusButtons[kind];
        if (item)
            this.Replay(item.button, "bump");
    }

    // The top of the dock with the name of the weapon over it, for the coach of the field
    DockTop()
    {
        return this._w.weaponName.GetTransform().GetWorldRect().top;
    }

    // The purchase window of a bonus over the paused battle (bonus shop): info - { title, text, art, have, coins,
    // one: { count, price, affordable }, pack: { count, price, affordable, tag } }
    ShowBonusShop(info)
    {
        this.Init();
        const w = this._w;
        this.FitText(w.shopTitle, info.title, 40, 24, 420, 1, true);
        w.shopArt.SetImageName(info.art);
        w.shopText.SetText(info.text);
        w.shopHave.SetText(info.have);
        w.shopCoinsValue.SetText(String(info.coins));
        for (const [button, offer] of [[w.shopOne, info.one], [w.shopPack, info.pack]])
        {
            button.SetCaption("x" + offer.count);
            this.Find(button, "price").SetText(String(offer.price));
            button.SetTransparency(offer.affordable ? 1 : 0.6);
        }

        w.shopPackTag.SetEnabled(!!info.pack.tag);
        const tag = w.shopPackTag.GetLayer("text");
        if (tag && tag.drawable)
            tag.drawable.text = info.pack.tag || "";

        delete this._closing.bonusShop;
        this.Cancel(w.bonusShop);
        this._open.bonusShop = true;
        w.bonusShop.SetEnabled(true);
        this.Replay(w.bonusShop, "show");
        this.UpdateAreas();
    }

    HideBonusShop()
    {
        const w = this._w;
        if (!this._open.bonusShop)
            return;

        this._open.bonusShop = false;
        this._closing.bonusShop = true;
        w.bonusShop.SetState("show", false);
        this.HideLater(w.bonusShop, 0.24, () => { delete this._closing.bonusShop; }, true);
        this.UpdateAreas();
    }

    IsBonusShopShown()
    {
        return this._open.bonusShop;
    }

    ShopPressed(pack)
    {
        if (!this._open.bonusShop)
            return;

        if (this._handlers.bonusBuy)
            this._handlers.bonusBuy(pack);
    }

    // Not enough coins for the purchase: the coins of the window flash
    ShowBonusShopShort()
    {
        this.Replay(this._w.shopCoins, "take");
    }

    // The button of a weapon in the dock, for the coach of a new weapon
    WeaponButton(index)
    {
        const slot = this._buttons[index];
        return slot && slot.button.IsEnabled() ? slot.button : null;
    }

    // The buy button of a row of the offers under the result, for the coach of the upgrade
    OfferButton(row)
    {
        const item = (this._offerItems || [])[row];
        return item && item.widget.IsEnabled() ? item.buy : null;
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

        this.FitCoins(this._w.menuCoins, String(coins));

        // The counter of the result window: a purchase there shows at once, without the roll of the level's pay
        if (this._resultRoll)
            this._resultRoll.base = null;
        this.FitCoins(this._w.resultTopCoinsValue, String(coins));
    }

    ShowCoins(value)
    {
        const text = String(Math.round(value));
        if (text != this._coinsText)
        {
            this._coinsText = text;
            this.FitCoins(this._w.coinsValue, text);
        }
    }

    // The number of a coin plate takes the room right of the coin, smaller as it grows longer
    FitCoins(label, text)
    {
        this.FitText(label, text, 30, 14, this.coinRoom);
    }

    // Coins fly from the point of the screen (-1..1) to the counter: they spring out into a heap around it, turning
    // over, then leave one after another along a bend and the counter takes each with a burst of sparks
    FlyCoins(x, y, amount)
    {
        this.Init();
        const flights = this._w.flyCoins.GetChildren().filter((c) => String(c.GetName()).indexOf("flight") == 0);
        const count = Math.min(10, Math.max(4, Math.round(amount/8)));
        const halfW = this.GetWidth()*0.5;
        const halfH = this.GetHeight()*0.5;
        const to = new Vec2(halfW - this.coinTarget, halfH - 61);
        const from = new Vec2(x*halfW, y*halfH);
        const batch = [];
        for (let i = 0; i < flights.length && batch.length < count; i++)
        {
            if (this._flights.some((f) => f.index == i))
                continue;

            const k = batch.length;
            const angle = k/count*Math.PI*2 + Math.random()*0.5;
            const radius = 40 + Math.random()*70;
            const f = { index: i, flight: flights[i], coin: this.Find(flights[i], "coin"), shadow: this.Find(flights[i], "shadow"),
                        rims: [1, 2, 3, 4, 5].map((r) => this.Find(flights[i], "rim " + r)),
                        trails: [this.Find(flights[i], "trail 1"), this.Find(flights[i], "trail 2")],
                        born: this._gameTime, depart: this._gameTime + this.coinBurst + this.coinHold + k*this.coinStagger,
                        from: from, spot: new Vec2(from.x + Math.cos(angle)*radius, from.y + Math.sin(angle)*radius*0.75),
                        to: to, bend: (Math.random() - 0.5)*260, spin: Math.random()*6.3, coins: Math.ceil(amount/count),
                        last: false };
            f.flight.GetLayout().SetOffsetMin(from);
            f.flight.GetLayout().SetOffsetMax(from);
            for (const part of [f.coin, f.shadow].concat(f.rims))
                part.GetTransform().SetScale2D(new Vec2(0.35, 0.35));
            f.flight.SetEnabled(true);
            for (const trail of f.trails)
                trail.SetTransparency(0);

            batch.push(f);
            this._flights.push(f);
        }

        if (batch.length == 0)
            this._coinsCredited = this._coinsTarget;
        else
            batch[batch.length - 1].last = true;
    }

    // The place of a coin on its way at s (0..1): a bend out to the side and up from the heap to the counter
    CoinAt(f, s)
    {
        const mx = (f.spot.x + f.to.x)*0.5, my = (f.spot.y + f.to.y)*0.5;
        const dx = f.to.x - f.spot.x, dy = f.to.y - f.spot.y;
        const length = Math.max(1, Math.sqrt(dx*dx + dy*dy));
        const cx = mx - dy/length*f.bend, cy = my + dx/length*f.bend + 80;
        const a = (1 - s)*(1 - s), b = 2*s*(1 - s), c = s*s;
        return new Vec2(a*f.spot.x + b*cx + c*f.to.x, a*f.spot.y + b*cy + c*f.to.y);
    }

    PlaceCoin(widget, at, size)
    {
        const layout = widget.GetLayout();
        layout.SetOffsetMin(new Vec2(at.x - size, at.y - size));
        layout.SetOffsetMax(new Vec2(at.x + size, at.y + size));
    }

    UpdateCoins(dt)
    {
        const now = this._gameTime;
        for (let i = 0; i < this._flights.length; i++)
        {
            const f = this._flights[i];
            const age = now - f.born;
            // A coin turns over: its face narrows with the cosine of the turn and its edge widens with the sine
            const turn = f.spin + age*this.coinSpin;
            const flip = Math.max(0.08, Math.abs(Math.cos(turn)));
            const edge = Math.sin(turn)*Math.sign(Math.cos(turn) || 1);
            let at, scale, hop = 0;
            if (now < f.depart)
            {
                const k = Math.min(1, age/this.coinBurst);
                const out = 1 - Math.pow(1 - k, 3);
                hop = Math.sin(k*Math.PI)*40;
                at = new Vec2(f.from.x + (f.spot.x - f.from.x)*out, f.from.y + (f.spot.y - f.from.y)*out + hop +
                              Math.sin(age*7 + f.spin)*3);
                // Springs up a little over its size and settles
                scale = k < 1 ? 0.35 + 0.65*k + Math.sin(k*Math.PI)*0.35 : 1;
                for (const trail of f.trails)
                    trail.SetTransparency(0);
            }
            else
            {
                const k = Math.min(1, (now - f.depart)/this.coinFlight);
                const s = k*k*(1.7 - 0.7*k);
                at = this.CoinAt(f, s);
                scale = 1 - 0.28*s;
                for (let t = 0; t < f.trails.length; t++)
                {
                    const back = Math.max(0, s - 0.07*(t + 1));
                    const trailAt = this.CoinAt(f, back);
                    this.PlaceCoin(f.trails[t], new Vec2(trailAt.x - at.x, trailAt.y - at.y), 22 - t*3);
                    f.trails[t].SetTransparency(s > 0.05 ? 0.45 - t*0.2 : 0);
                }

                if (k >= 1)
                {
                    f.flight.SetEnabled(false);
                    this._coinsCredited = f.last ? this._coinsTarget : Math.min(this._coinsTarget, this._coinsCredited + f.coins);
                    this.Replay(this._w.coins, "take");
                    this.Sparkle(f.to, 5);
                    this._flights.splice(i--, 1);
                    continue;
                }
            }

            const layout = f.flight.GetLayout();
            layout.SetOffsetMin(at);
            layout.SetOffsetMax(at);
            f.coin.GetTransform().SetScale2D(new Vec2(scale*flip, scale));
            f.coin.SetTransparency(1);
            // The edge: darker copies of the coin stepping back to its thickness, behind the face
            for (let r = 0; r < f.rims.length; r++)
            {
                this.PlaceCoin(f.rims[r], new Vec2(-edge*this.coinThickness*scale*(r + 1)/f.rims.length, 0), 28);
                f.rims[r].GetTransform().SetScale2D(new Vec2(scale*flip, scale));
            }

            // A soft shadow under it, left behind on the ground while the coin hops out of the heap
            this.PlaceCoin(f.shadow, new Vec2(6*scale, -30*scale - hop), 40);
            f.shadow.GetTransform().SetScale2D(new Vec2(scale*Math.max(flip, Math.abs(edge)*0.3), scale*0.42*(1 - hop/160)));
            f.shadow.SetTransparency(0.85 - hop/150);
        }

        this.UpdateSparks();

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

    // A burst of star sparks where a coin is taken: one flashes on the spot, the others fly apart turning and fade
    Sparkle(at, count)
    {
        if (!this._sparkPool)
            this._sparkPool = this._w.flyCoins.GetChildren().filter((c) => String(c.GetName()).indexOf("spark") == 0);

        const pool = this._sparkPool;
        for (let n = 0; n < count && pool.length > 0; n++)
        {
            let index = pool.findIndex((w, i) => !this._sparks.some((s) => s.index == i));
            if (index < 0)
                index = this._sparks.shift().index;

            const widget = pool[index];
            const angle = Math.random()*Math.PI*2;
            this._sparks.push({ index: index, widget: widget, born: this._gameTime, at: at, dx: Math.cos(angle), dy: Math.sin(angle),
                                dist: n == 0 ? 0 : 55 + Math.random()*55, size: n == 0 ? 48 : 17 + Math.random()*12,
                                spin: (Math.random() - 0.5)*(n == 0 ? 60 : 400), life: this.sparkTime*(n == 0 ? 0.6 : 1) });
            widget.SetEnabled(true);
        }
    }

    UpdateSparks()
    {
        for (let i = 0; i < this._sparks.length; i++)
        {
            const s = this._sparks[i];
            const k = (this._gameTime - s.born)/s.life;
            if (k >= 1)
            {
                s.widget.SetEnabled(false);
                this._sparks.splice(i--, 1);
                continue;
            }

            const out = s.dist*(1 - (1 - k)*(1 - k));
            const size = s.size*(k < 0.2 ? 0.4 + 0.6*k/0.2 : 1 - (k - 0.2)/0.8*0.75);
            this.PlaceCoin(s.widget, new Vec2(s.at.x + s.dx*out, s.at.y + s.dy*out), size);
            s.widget.GetTransform().SetAngleDegrees(s.spin*k);
            s.widget.SetTransparency(k < 0.55 ? 1 : 1 - (k - 0.55)/0.45);
        }
    }

    // ---------------------------------------------------------------------------------------------------------------
    // Result and pause

    // win, stars, share - destroyed 0..1, coins - paid by the level, chests - coins of the chests, toMenu - the next
    // button leads back to the menu; offer: null or { shots, price, affordable, note }; reward - the bonuses the level
    // gives: [{ icon, count, name }]
    ShowResult(win, stars, share, coins, chests, toMenu, offer, reward)
    {
        this.Init();

        const w = this._w;
        this.FitText(w.resultTitle, GameFlow.T(win ? "Победа!" : "Замок устоял"), 40, 26, 500, 1, true);
        w.crown.SetEnabled(win);
        w.resultPercent.SetText(GameFlow.T("Разрушено {0}%", Math.floor(share*100 + 0.001)));
        const fill = Math.max(0, Math.min(1, share));
        w.resultBarFill.SetEnabled(fill > 0.04);
        w.resultBarFill.GetLayout().SetOffsetMax(new Vec2(5 + Math.max(26, 430*fill), -3));
        this.SetResultCoins(0);
        w.resultChestsText.SetText(GameFlow.T("из сундуков: +{0}", chests));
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

        const rewards = reward || [];
        w.resultReward.SetEnabled(rewards.length > 0);
        if (rewards.length > 0)
        {
            this.PlaceIn(w.resultReward, 102, y + 4, 517, 56);
            this.ShowReward(rewards);
            y += 62;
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
            this.FitText(w.offerTitle, GameFlow.T("Ещё +{0} выстрела: добей замок!", offer.shots), 24, 16, 272, 2, true);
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
        w.resultNext.SetCaption(GameFlow.T(toMenu ? "В меню" : "Дальше"));
        w.resultNext.GetLayer("star").SetEnabled(!toMenu);
        w.resultRetryWide.SetEnabled(!next);
        w.resultButtons.SetEnabled(true);
        this.FitResult(0);

        // No stars: a victory brings the crown with its glow and the herald trumpets, a defeat the castle that stood
        w.resultStars.SetEnabled(false);
        w.heralds.SetEnabled(win);
        this.ShowLayer(w.emblem, "image", win);
        this.ShowLayer(w.emblem, "glow", win);
        this.ShowLayer(w.emblem, "castle", !win);
        const sparkles = w.emblem.GetChildren();
        for (let i = 0; i < sparkles.length; i++)
            sparkles[i].SetEnabled(win);

        const parts = [{ widget: w.result, state: "show" }, { widget: w.emblem, state: win ? "show" : "stood" }];
        if (win)
            parts.push({ widget: w.heralds, state: "show" });

        this.OpenScreen("result", w.result, parts);

        // The pay of the level rolls into the counter of the window from what the player had before it
        const total = this._coinsTarget;
        this.FitCoins(w.resultTopCoinsValue, String(coins > 0 ? total - coins : total));
        this._resultRoll = coins > 0 ? { from: this._time + 0.55, coins: coins, shown: -1, base: total - coins } : null;
        this.UpdateAreas();
    }

    // "Награда:" and the bonuses with their counts, together in the middle of the row; each pops in after the window
    ShowReward(rewards)
    {
        const w = this._w;
        const unit = 26;
        const label = GameFlow.T("Награда:");
        w.resultRewardLabel.SetText(label);
        const items = w.resultReward.GetChildren().filter((c) => String(c.GetName()).indexOf("item") == 0);
        const parts = rewards.slice(0, items.length).map((r) => ({ reward: r, text: "x" + r.count + " " + r.name }));
        const labelWidth = this.TextWidth(label, true)*unit;
        const widths = parts.map((p) => 52 + 6 + this.TextWidth(p.text, true)*unit);
        const total = labelWidth + widths.reduce((a, b) => a + b + 18, 0);
        let x = 258 - total*0.5;
        const place = (widget, left, width, half) =>
        {
            widget.GetLayout().SetOffsetMin(new Vec2(left, -half));
            widget.GetLayout().SetOffsetMax(new Vec2(left + width, half));
        };
        place(w.resultRewardLabel, x, labelWidth + 20, 22);
        x += labelWidth + 18;
        for (let i = 0; i < items.length; i++)
        {
            items[i].SetEnabled(i < parts.length);
            if (i >= parts.length)
                continue;

            place(items[i], x, widths[i], 28);
            this.Find(items[i], "icon").SetImageName(parts[i].reward.icon);
            const count = this.Find(items[i], "count");
            count.SetText(parts[i].text);
            place(count, 58, widths[i] - 58 + 20, 22);
            this.Replay(items[i], "pop");
            x += widths[i] + 18;
        }
    }

    // "Монеты: +N" and the coin after it, the three together in the middle of the row (c_result)
    SetResultCoins(value)
    {
        const w = this._w;
        const amount = "+" + value;
        const unit = 27;
        const w1 = this.TextWidth(GameFlow.T("Монеты:"), true)*unit, w2 = this.TextWidth(amount, true)*unit;
        const left = 240 - (w1 + 10 + w2 + 8 + 37)*0.5;
        const place = (widget, x, width, half) =>
        {
            widget.GetLayout().SetOffsetMin(new Vec2(x, -half));
            widget.GetLayout().SetOffsetMax(new Vec2(x + width, half));
        };
        w.resultCoinsValue.SetText(GameFlow.T("Монеты:"));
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
            if (roll.base !== null)
                this.FitCoins(this._w.resultTopCoinsValue, String(roll.base + value));
        }

        if (k >= 1)
        {
            if (roll.base !== null)
                this.Replay(this._w.resultTopCoins, "take");
            this._resultRoll = null;
        }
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

    // inBattle - the pause of a battle; otherwise the settings of the menu, where the language is chosen too. captions -
    // { quality, language } of the setting buttons and { sound, music, haptics } on or off of the toggles
    ShowPause(visible, inBattle, captions)
    {
        this.Init();
        const w = this._w;
        if (visible)
        {
            this._pauseInBattle = inBattle;
            this.TranslatePause();
            w.pausePlate.SetEnabled(inBattle && !!this._levelText);
            this.FitText(w.pausePlateText, this._levelText || "", 24, 16, 200, 1, true);
            // The settings of the menu close by the cross alone; the pause goes on with the green button too
            w.resume.SetEnabled(inBattle);
            w.restart.SetEnabled(inBattle);
            w.map.SetEnabled(inBattle);
            w.language.SetEnabled(!inBattle);
            this.SetSettingsCaptions(captions);

            // The window holds the buttons that are on, from the top (c_pause: 344 x 102 every 152 units), and under them
            // the toggles of the sound, the music and the haptics in one row of the same width
            const rows = [w.resume, w.restart, w.map, w.quality, w.language].filter((b) => b.IsEnabled());
            // The settings of the menu have no level plate under the buttons: a shorter window, its buttons closer to the ribbon
            const first = inBattle ? 151 : 131;
            const left = (588 - this.pauseButtonWidth)*0.5;
            for (let i = 0; i < rows.length; i++)
            {
                rows[i].GetLayout().SetOffsetMin(new Vec2(left, -(first + i*152.3) - 102));
                rows[i].GetLayout().SetOffsetMax(new Vec2(left + this.pauseButtonWidth, -(first + i*152.3)));
            }

            const toggles = [w.sound, w.music, w.haptics];
            const toggleTop = first + rows.length*152.3;
            for (let i = 0; i < toggles.length; i++)
            {
                const x = 294 + (i - 1)*124;
                toggles[i].GetLayout().SetOffsetMin(new Vec2(x - 50, -toggleTop - 102));
                toggles[i].GetLayout().SetOffsetMax(new Vec2(x + 50, -toggleTop));
            }

            const height = first + rows.length*152.3 + 102 + (inBattle && this._levelText ? 143 : 82);
            const top = 680.5 - height*0.5;
            this.PlaceMid(w.pauseWindow, 67, top, 588, height);

            // The window comes by its clip (WindowShow), the cross in it; the interface keeps the real time in the pause
            delete this._closing.pause;
            this.Cancel(w.pause);
            this._open.pause = true;
            w.pause.SetEnabled(true);
            this.Replay(w.pause, "show");
        }
        else if (this._open.pause)
        {
            this._open.pause = false;
            this._closing.pause = true;
            w.pause.SetState("show", false);
            this.HideLater(w.pause, 0.24, () => { delete this._closing.pause; }, true);
        }

        this.UpdateAreas();
    }

    // The texts laid in the scene, in the language chosen (GameFlow.T): the static labels and captions of the screens
    // and of the templates of the lists; the others are set by the code in the language as they are shown
    Translate()
    {
        this.Init();
        const T = GameFlow.T;
        const labels = { "battle/actions/release/caption": "Отпустить", "battle/actions/detonate/caption": "Взорвать",
                         "battle/actions/finish/caption": "Готово", "battle/stage banner/sub": "этап пройден!",
                         "result/window/panel/offer/label": "Предложение:", "result/window/offers/title/text": "Совет арсенала",
                         "templates/row/buy/max": "МАКС", "templates/offer/buy/max": "МАКС",
                         "templates/card/badge/caption": "Уровень" };
        this._badgeCaption = undefined;
        for (const path of Object.keys(labels))
        {
            const label = this.Find(this._actor, path);
            if (label)
                label.SetText(T(labels[path]));
        }

        const retryWide = this.Find(this._actor, "result/window/buttons/retry wide");
        if (retryWide)
            retryWide.SetCaption(T("Заново"));

        if (this._open.pause)
            this.TranslatePause();

        this._w.menuPlay.SetCaption(T("В бой!"));

        // The captions of the tabs under their icons
        for (const [name, text] of [["bank", "Банк"], ["campaign", "Бой"], ["arsenal", "Арсенал"]])
        {
            const tab = this.Find(this._actor, "menu/bottom/tabs/" + name);
            for (const part of ["caption", "caption on"])
            {
                const caption = tab ? tab.GetLayer(part) : null;
                if (caption && caption.drawable)
                    caption.drawable.text = T(text);
            }
        }
    }

    SetQualityCaption(caption)
    {
        this.FitCaption(this._w.quality, caption);
    }

    // The gold dots of a title (its children "dot left", "dot right" in its middle): beside the text as it is drawn
    PlaceTitleDots(label, title, maxHeight, minHeight, width)
    {
        const left = this.Find(label, "dot left"), right = this.Find(label, "dot right");
        if (!left || !right)
            return;

        const half = this.DrawnWidth(title, this.FitHeight(title, maxHeight, minHeight, width, 1, true), true)*0.5 + 16;
        left.GetLayout().SetOffsetMin(new Vec2(-half - 14, -7));
        left.GetLayout().SetOffsetMax(new Vec2(-half, 7));
        right.GetLayout().SetOffsetMin(new Vec2(half, -7));
        right.GetLayout().SetOffsetMax(new Vec2(half + 14, 7));
    }

    TranslatePause()
    {
        const w = this._w;
        const T = GameFlow.T;
        const inBattle = !!this._pauseInBattle;
        const title = T(inBattle ? "Пауза" : "Настройки");
        this.FitText(w.pauseTitle, title, 42, 24, 400, 1, true);
        this.PlaceTitleDots(w.pauseTitle, title, 42, 24, 400);
        this.FitCaption(w.resume, T("Продолжить"));
        this.FitCaption(w.restart, T("Заново"));
        this.FitCaption(w.map, T("К замкам"));
    }

    SetWeaponNames(names)
    {
        this._names = names;
        if (this._selected >= 0 && this._w.weaponNameText)
            this.FitText(this._w.weaponNameText, names[this._selected] || "", 28, 16, 236, 1, true);
    }

    SetSettingsCaptions(captions)
    {
        const w = this._w;
        this.FitCaption(w.quality, captions.quality || "");
        this.FitCaption(w.language, captions.language || "");
        for (const name of ["sound", "music", "haptics"])
        {
            const on = captions[name] !== false;
            this.ShowLayer(w[name], "icon", on);
            this.ShowLayer(w[name], "icon off", !on);
        }
    }

    // The caption of a button of the pause and its icon stand together in the middle between the flourishes at its
    // sides; a long caption gets smaller to stay between them
    FitCaption(button, text)
    {
        const caption = this.Find(button, "caption");
        const icon = this.Find(button, "icon");
        if (!caption || !icon)
        {
            button.SetCaption(text);
            return;
        }

        const gap = 12;
        const shift = this.pauseIconShift[String(button.GetName())] || 0;
        const room = this.pauseButtonWidth - this.pauseSide*2 - this.pauseIcon - shift - gap;
        const height = this.FitHeight(text, 30, 16, room, 1, true);
        caption.SetHeight(height);
        caption.SetText(text);
        // The engine measures the text as it draws it: the table of the advances is a little off at some sizes
        const measured = this._factory ? this._factory.MeasureText(caption, text, height) : 0;
        const width = Math.min(room, measured > 0 ? measured : this.DrawnWidth(text, height, true));
        const left = (this.pauseButtonWidth - (this.pauseIcon + shift + gap + width))*0.5;
        icon.GetLayout().SetOffsetMin(new Vec2(left + shift, -25));
        icon.GetLayout().SetOffsetMax(new Vec2(left + shift + this.pauseIcon, 33));

        // The caption's box a little wider than its text, centred where the text goes
        const middle = left + this.pauseIcon + shift + gap + width*0.5;
        caption.GetLayout().SetOffsetMin(new Vec2(middle - width*0.5 - 14, 8));
        caption.GetLayout().SetOffsetMax(new Vec2(middle + width*0.5 + 14, 0));
    }

    // ---------------------------------------------------------------------------------------------------------------
    // The coach of the tutorials: the screen dims but for a hole over what to use, a bubble beside the hole tells
    // what to do. step.wait - a tap anywhere goes on (the hole shows a thing to look at); without it the hole lets the
    // fingers through to what is under it and the game ends the step when it sees that used (GameFlow.EndCoach).
    // No target - the whole screen dims (a card). step.free - the game keeps its input (the aim on the field)

    ShowCoach(step, onDone)
    {
        this.Init();
        const w = this._w;
        const T = GameFlow.T;
        this._coach = { step: step, done: onDone, shown: this._time, hole: undefined, textHeight: 0 };
        w.coach.SetEnabled(true);
        w.coachIcon.SetEnabled(!!step.icon);
        if (step.icon)
            w.coachIcon.SetImageName(step.icon);

        w.coachTitle.SetEnabled(!!step.title);
        w.coachText.SetText(step.text || "");
        w.coachNext.SetEnabled(!!step.wait);
        w.coachNext.SetText(T("Нажми, чтобы продолжить"));
        this.SetBonusesHidden(!!step.hideBonuses);
        this.PlaceCoach();
        this.Replay(w.coach, "show");
        this.UpdateAreas();
    }

    HideCoach()
    {
        if (!this._w || !this._coach)
            return;

        this._coach = null;
        this._w.coach.SetEnabled(false);
        this.SetBonusesHidden(false);
        this.UpdateAreas();
    }

    // The coach takes the input of the game: all its steps but the free ones
    IsCoachWaiting()
    {
        return !!(this._coach && !this._coach.step.free);
    }

    CoachTapped(inHole)
    {
        const coach = this._coach;
        if (!coach || this._time - coach.shown < 0.4)
            return;

        if (!coach.step.wait)
        {
            if (!inHole)
                this.Replay(this._w.coachBubble, "bump");

            return;
        }

        this.HideCoach();
        if (coach.done)
            coach.done();
    }

    SetCoachBox(widget, left, bottom, right, top)
    {
        const layout = widget.GetLayout();
        layout.SetOffsetMin(new Vec2(left, bottom));
        layout.SetOffsetMax(new Vec2(right, top));
    }

    // The hole of the step from the middle of the HUD: { left, bottom, right, top } round its target, over the field
    // above the dock, or null for a card. The field left of the column of the bonuses; step.aim gives the box of the
    // target on the screen (-1..1 from the middle): the hole reaches over it, wherever the camera has put it
    CoachHole(step, mx, my, halfWidth, halfHeight)
    {
        let target = typeof step.target == "function" ? step.target() : step.target;
        if (target && !Array.isArray(target))
            target = [target];

        if (target && target.length > 0)
        {
            const pad = step.pad !== undefined ? step.pad : 12;
            let hole = null;
            for (const widget of target)
            {
                const r = widget.GetTransform().GetWorldRect();
                if (!hole)
                    hole = { left: r.left, bottom: r.bottom, right: r.right, top: r.top };
                hole.left = Math.min(hole.left, r.left);
                hole.bottom = Math.min(hole.bottom, r.bottom);
                hole.right = Math.max(hole.right, r.right);
                hole.top = Math.max(hole.top, r.top);
            }

            return { left: hole.left - mx - pad, bottom: hole.bottom - my - pad, right: hole.right - mx + pad, top: hole.top - my + pad };
        }

        if (step.area == "field")
        {
            const bottom = this.DockTop() - my + 10;
            const column = this.BonusColumnLeft(mx);
            const right = column !== null ? Math.min(halfWidth - 20, column - 14) : halfWidth - 20;
            let top = bottom + halfHeight*0.62;
            const aim = step.aim ? step.aim() : null;
            if (aim)
                top = Math.min(halfHeight - 335, Math.max(top, aim.top*halfHeight + 100));

            return { left: -halfWidth + 20, bottom: bottom, right: right, top: top };
        }

        return null;
    }

    // Every frame while shown: the hole follows its target (a list scrolls, a dock fills), the bubble takes the side of
    // the hole with the room, sized to its text as the font wraps it
    PlaceCoach()
    {
        const coach = this._coach;
        if (!coach)
            return;

        const w = this._w;
        const step = coach.step;
        const frame = this._actor.GetTransform().GetWorldRect();
        const mx = (frame.left + frame.right)*0.5, my = (frame.bottom + frame.top)*0.5;
        const halfWidth = (frame.right - frame.left)*0.5, halfHeight = (frame.top - frame.bottom)*0.5;
        const hole = this.CoachHole(step, mx, my, halfWidth, halfHeight);

        // The dims reach far past the screen and its safe area; the pictures of the hole have a dim rim of 16
        const far = 5000, rim = 16;
        if (coach.hole !== !!hole)
        {
            coach.hole = !!hole;
            for (const part of [w.coachDimBottom, w.coachDimLeft, w.coachDimRight, w.coachHole, w.coachFrame])
                part.SetEnabled(!!hole);

            w.coachTap.SetEnabled(!!hole && !!step.wait);
            if (hole)
                this.Replay(w.coachFrame, "glow");
        }

        if (hole)
        {
            // Even units from the middle: the layout rounds each widget's middle and size apart, and a half unit left a
            // gap of a pixel between a dim and the hole
            const even = (v) => Math.round(v*0.5)*2;
            const l = even(hole.left - rim), b = even(hole.bottom - rim), r = even(hole.right + rim), t = even(hole.top + rim);
            this.SetCoachBox(w.coachDimTop, -far, t, far, far);
            this.SetCoachBox(w.coachDimBottom, -far, -far, far, b);
            this.SetCoachBox(w.coachDimLeft, -far, b, l, t);
            this.SetCoachBox(w.coachDimRight, r, b, far, t);
            this.SetCoachBox(w.coachHole, l, b, r, t);
            this.SetCoachBox(w.coachFrame, l, b, r, t);
            this.SetCoachBox(w.coachTap, l + rim, b + rim, r - rim, t - rim);
        }
        else
            this.SetCoachBox(w.coachDimTop, -far, -far, far, far);

        // The bubble: the icon at the left, the title, the text measured as drawn, "tap to continue" at the foot
        // The frame of the bubble's picture takes about 22 inside its box at the sides and the top, 10 at the foot
        const width = Math.min(620, halfWidth*2 - 48);
        const left = step.icon ? 156 : 46, right = 46;
        const titleHeight = step.title ? 52 : 0;
        const top = 38, foot = step.wait ? 62 : 34;
        if (step.title && coach.titleWidth !== width)
        {
            coach.titleWidth = width;
            this.FitText(w.coachTitle, step.title, 34, 22, width - left - right, 1, true);
        }

        const text = w.coachText.GetLayer("text");
        const measured = text && text.drawable ? text.drawable.GetRealSize().y : 0;
        if (measured > 0)
            coach.textHeight = measured;

        const textHeight = Math.max(coach.textHeight, 30);
        const height = Math.max(step.icon ? 176 : 0, top + titleHeight + textHeight + foot);
        this.SetCoachBox(w.coachTitle, left, -top - titleHeight + 6, -right, -top + 4);
        this.SetCoachBox(w.coachText, left, foot, -right, -top - titleHeight);
        this.SetCoachBox(w.coachNext, 0, 18, 0, 46);
        this.SetCoachBox(w.coachIcon, 30, -58, 146, 58);

        let bottom = -height*0.5 + 40;
        if (hole)
        {
            // step.side "below" - under the hole whatever the room above it: the field over the dock is for aiming
            const gap = 26;
            const above = halfHeight - (hole.top + rim + gap), below = (hole.bottom - rim - gap) + halfHeight;
            if (step.side != "below" && (above >= height + 20 || above >= below))
                bottom = Math.min(hole.top + rim + gap, halfHeight - 20 - height);
            else
                bottom = Math.max(hole.bottom - rim - gap - height, -halfHeight + 20);
        }

        this.SetCoachBox(w.coachBubble, -width*0.5, bottom, width*0.5, bottom + height);
    }

    // The buy button of the weapon (by its index in the battery) in the arsenal, for the tutorial of the upgrades
    ShopButton(index)
    {
        const list = this._lists.arsenal;
        const item = list ? list.weapons.find((it) => it.id == index) : null;
        return item ? item.buy : null;
    }

    // The medallions of the stage track now shown
    StageMarks()
    {
        return this._stageItems.filter((item) => item.widget.IsEnabled()).map((item) => item.widget);
    }

    // The buttons of the dock now in it
    WeaponButtons()
    {
        return this._buttons.filter((b) => b.button.IsEnabled()).map((b) => b.button);
    }

    // Shows or hides a layer of the widget, the icon of a state
    ShowLayer(widget, name, shown)
    {
        const layer = widget ? widget.GetLayer(name) : null;
        if (layer)
            layer.transparency = shown ? 1 : 0;
    }

    IsPauseShown()
    {
        return this._open.pause;
    }

    // ---------------------------------------------------------------------------------------------------------------
    // Menu

    ShowMenu(visible, real)
    {
        this.Init();
        const w = this._w;
        if (visible)
            this.OpenScreen("menu", w.menu, [{ widget: w.menu, state: "show" }]);
        else
            this.CloseScreen("menu", w.menu, [{ widget: w.menu, state: "show" }], real);

        this.UpdateAreas();
    }

    // The bank over a paused battle: the menu with the list of the bank alone - no tabs, a cross in place of the
    // settings that leads back to the battle
    // keepMenu - it was opened over the menu: the menu stays when it closes
    ShowBankOver(on, keepMenu)
    {
        this.Init();
        const w = this._w;
        w.menuBack.SetEnabled(on);
        w.settings.SetEnabled(!on);
        w.tabs.SetEnabled(!on);
        if (on)
            this.ShowTab("bank");

        // The result window stands over the menu: it waits hidden under the bank and comes back as it was
        if (on && !keepMenu && this._open.result)
        {
            this._resultUnderBank = true;
            w.result.SetEnabled(false);
        }
        else if (!on && this._resultUnderBank)
        {
            this._resultUnderBank = false;
            w.result.SetEnabled(true);
        }

        if (!keepMenu)
            this.ShowMenu(on, true);
    }

    IsMenuShown()
    {
        this.Init();
        return this._open.menu;
    }

    // The level to play stands on its own card in the list now
    SetPlayLevel(text)
    {
        this.Init();
        this._w.menuPlayLevel.SetText(text);
    }

    // chapters - [{ title, sub, cards: [{ number, name, preview }] }] for the campaign and for the test ground:
    // one card in a row across the list. The campaign starts with its cards (c_menu); a later chapter has its divider
    BuildCards(tab, chapters)
    {
        this.Init();
        const parent = this._w[tab];
        // A rebuild (a new language) replaces the cards: the old ones would stay under the new and double the list
        this.DestroyChildren(parent);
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
                    this._badgeCaption = this.FitHeight(GameFlow.T("Уровень"), 11, 7, 48);
                this.Find(card, "badge/caption").SetHeight(this._badgeCaption);
                const name = this.Find(card, "name");
                const room = this.ListItemWidth() - 402;
                if (this.TextWidth(cards[i].name)*30 <= room)
                    this.FitText(name, cards[i].name, 30, 30, room);
                else
                    this.FitText(name, cards[i].name, 30, 17, room, 2);
                list.items.push({ widget: card, id: cards[i].id, y: y, margin: this.sideMargin, h: this.cardHeight, nameText: cards[i].name,
                                  frame: this.Find(card, "frame"), frameLocked: this.Find(card, "frame locked"),
                                  lock: this.Find(card, "lock"), padlock: this.Find(card, "padlock"), glow: this.Find(card, "glow"),
                                  stars: this.Find(card, "stars"), name: name,
                                  badge: this.Find(card, "badge"), preview: this.Find(card, "preview"), state: "" });
                y += this.cardHeight + this.cardGap;
            }
        }

        list.height = y + (tab == "campaign" ? this.playRoom : 24);
        this._lists[tab] = list;
    }

    // The picture of a castle on its card (UI/Cards, cut out of its preview by Work/castle/levels/cut_cards.py)
    SetPreview(image, path)
    {
        image.SetImageName(path);
    }

    // The arsenal: the bonuses on top (c_arsenal rows of the template "bonus row"), then the weapons for sale.
    // bonuses - [{ kind, icon, title, info }], weapons - [{ index (of the battery), icon }]
    BuildArsenal(bonusTitle, bonuses, weaponTitle, weapons)
    {
        this.Init();
        const parent = this._w.arsenal;
        this.DestroyChildren(parent);
        const list = { items: [], height: 0, weapons: [], bonuses: {} };
        let y = 0;
        const header = (name, title) =>
        {
            const chapter = this.Make(this._templates.chapter, parent, name);
            this.FitText(this.Find(chapter, "title"), title, 40, 26, 460, 1, true);
            this.Find(chapter, "sub").SetEnabled(false);
            // The gold dots stand at the ends of the title (c_arsenal)
            const half = this.DrawnWidth(title, this.FitHeight(title, 40, 26, 460, 1, true), true)*0.5 + 14;
            this.Find(chapter, "dot left").GetLayout().SetOffsetMin(new Vec2(-half - 14, -38));
            this.Find(chapter, "dot left").GetLayout().SetOffsetMax(new Vec2(-half, -24));
            this.Find(chapter, "dot right").GetLayout().SetOffsetMin(new Vec2(half, -38));
            this.Find(chapter, "dot right").GetLayout().SetOffsetMax(new Vec2(half + 14, -24));
            this.PlaceTop(chapter, y + this.listTop - 14, 72, this.sideMargin);
            list.items.push({ widget: chapter, id: name, y: y + this.listTop - 14, margin: this.sideMargin, h: 72 });
            y += this.listTop - 14 + 72;
        };

        // The buy buttons take their own presses (an o2 button swallows it under the finger, so the list never saw a
        // tap on it - only a tap below the button bought); the rest of the row scrolls the list
        const pressed = (button, handler) =>
        {
            button.onClick = () =>
            {
                if (this._tab != "arsenal" || !button.IsEnabled())
                    return;

                this.Replay(button, "bump");
                handler();
            };
        };

        if (bonuses.length > 0)
        {
            header("bonuses", bonusTitle);
            // One size of the texts for all the bonuses: the longest decides it
            const infoWidth = this.ListItemWidth() - 381;
            const infoHeight = Math.min(...bonuses.map((bonus) => this.FitHeight(bonus.info, 19, 13, infoWidth, 2)));
            for (const bonus of bonuses)
            {
                const row = this.Make(this._templates.bonusRow, parent, "bonus " + bonus.kind);
                this.PlaceTop(row, y, this.rowHeight, this.sideMargin);
                this.Find(row, "slot/icon").SetImageName(bonus.icon);
                this.FitText(this.Find(row, "title"), bonus.title, 34, 22, this.ListItemWidth() - 381, 1, true);
                this.FitText(this.Find(row, "info"), bonus.info, infoHeight, infoHeight, infoWidth, 2);
                const item = { widget: row, id: "bonus " + bonus.kind, y: y, margin: this.sideMargin, h: this.rowHeight,
                               buy: this.Find(row, "buy"), badge: this.Find(row, "slot/badge"), locked: this.Find(row, "locked"),
                               lockText: this.Find(row, "locked/text"), icon: this.Find(row, "slot/icon") };
                pressed(item.buy, () => { if (this._handlers.bonusShop) this._handlers.bonusShop(bonus.kind); });
                list.items.push(item);
                list.bonuses[bonus.kind] = item;
                y += this.rowHeight + this.rowGap;
            }

            y += 10;
        }

        header("weapons", weaponTitle);
        for (const weapon of weapons)
        {
            const row = this.Make(this._templates.row, parent, "row " + weapon.index);
            this.PlaceTop(row, y, this.rowHeight, this.sideMargin);
            this.Find(row, "icon").SetImageName(weapon.icon);
            const item = this.ShopItem(row, weapon.index, y, this.sideMargin, this.rowHeight);
            pressed(item.buy, () => { if (this._handlers.upgrade) this._handlers.upgrade(weapon.index); });
            list.items.push(item);
            list.weapons.push(item);
            y += this.rowHeight + this.rowGap;
        }

        list.height = y + 24;
        this._lists.arsenal = list;
    }

    // A charge of the bonus just bought in the arsenal: its badge bumps
    BumpBonusRow(kind)
    {
        const list = this._lists.arsenal;
        const item = list ? list.bonuses[kind] : null;
        if (item && item.badge.IsEnabled())
            this.Replay(item.badge, "bump");
    }

    // rows - for every bonus of the arsenal: { kind, count, price, affordable, locked, lockText }. The count on the badge
    // of its picture, the price on the green button; a locked one its padlock and the level it comes in
    ShowBonusRows(rows)
    {
        const list = this._lists.arsenal;
        if (!list)
            return;

        for (const row of rows)
        {
            const item = list.bonuses[row.kind];
            if (!item)
                continue;

            item.buy.SetEnabled(!row.locked);
            item.buy.SetCaption(String(row.price));
            item.buy.GetLayer("coin").SetEnabled(true);
            item.buy.SetTransparency(row.affordable ? 1 : 0.6);
            item.locked.SetEnabled(!!row.locked);
            this.FitText(item.lockText, (row.lockText || "").replace("\n", " "), 20, 15, 175, 2, true);
            item.badge.SetEnabled(!row.locked && row.count > 0);
            item.badge.SetText("x" + row.count);
            item.icon.SetTransparency(row.locked ? 0.8 : 1);
            const layer = item.widget.GetLayer("locked");
            if (layer)
                layer.SetEnabled(!!row.locked);
        }
    }

    // The bank: the featured offer (when there is one) and the packs of coins, each bought by its own button.
    // featured - { id, title, image, coins, items: [icons], price, oldPrice, tag } or null; packs - [{ id, image, coins,
    // bonus (text), price, tag (text) }]
    BuildBank(title, sub, featured, packs)
    {
        this.Init();
        const parent = this._w.bank;
        this.DestroyChildren(parent);
        const list = { items: [], height: 0 };
        let y = this.listTop - 14;
        const chapter = this.Make(this._templates.chapter, parent, "chapter");
        this.FitText(this.Find(chapter, "title"), title, 40, 26, 460, 1, true);
        this.FitText(this.Find(chapter, "sub"), sub, 20, 14, 560);
        const half = this.DrawnWidth(title, this.FitHeight(title, 40, 26, 460, 1, true), true)*0.5 + 14;
        this.Find(chapter, "dot left").GetLayout().SetOffsetMin(new Vec2(-half - 14, -38));
        this.Find(chapter, "dot left").GetLayout().SetOffsetMax(new Vec2(-half, -24));
        this.Find(chapter, "dot right").GetLayout().SetOffsetMin(new Vec2(half, -38));
        this.Find(chapter, "dot right").GetLayout().SetOffsetMax(new Vec2(half + 14, -24));
        this.PlaceTop(chapter, y, 96, this.sideMargin);
        y += 96 + 34;

        const buyBy = (button, id) =>
        {
            button.onClick = () =>
            {
                if (this._tab != "bank")
                    return;

                this.Replay(button, "pressed");
                if (this._handlers.bank)
                    this._handlers.bank(id);
            };
        };

        if (featured)
        {
            // The ribbon of the offer stands out over the card's top
            y += 40;
            const card = this.Make(this._templates.bankOffer, parent, "offer");
            this.PlaceTop(card, y, this.bankOfferHeight, this.sideMargin);
            this.Find(card, "art").SetImageName(featured.image);
            this.FitText(this.Find(card, "ribbon/title"), featured.title, 34, 20, 380, 1, true);
            this.FitText(this.Find(card, "coins"), featured.coinsText, 42, 26, this.ListItemWidth() - 364, 1, true);
            const items = this.Find(card, "items").GetChildren();
            for (let i = 0; i < items.length; i++)
            {
                items[i].SetEnabled(i < featured.items.length);
                if (i < featured.items.length)
                    items[i].SetImageName(featured.items[i]);
            }

            const buy = this.Find(card, "buy");
            buy.SetCaption(featured.price);
            buyBy(buy, featured.id);
            const old = this.Find(card, "old");
            old.SetEnabled(!!featured.oldPrice);
            old.SetText(featured.oldPrice || "");
            const strike = this.DrawnWidth(featured.oldPrice || "", 30, true) + 8;
            this.Find(old, "strike").GetLayout().SetOffsetMin(new Vec2(-strike, -2));
            const tag = this.Find(card, "tag");
            tag.SetEnabled(!!featured.tag);
            tag.SetText(featured.tag || "");
            list.items.push({ widget: card, id: featured.id, y: y, margin: this.sideMargin, h: this.bankOfferHeight, buy: buy });
            y += this.bankOfferHeight + 34;
        }

        for (let i = 0; i < packs.length; i++)
        {
            const pack = packs[i];
            const row = this.Make(this._templates.bankRow, parent, "pack " + i);
            this.PlaceTop(row, y, this.rowHeight, this.sideMargin);
            this.Find(row, "icon").SetImageName(pack.image);
            this.FitText(this.Find(row, "title"), pack.coinsText, 38, 24, this.ListItemWidth() - 431, 1, true);
            this.FitText(this.Find(row, "info"), pack.bonus || "", 22, 16, this.ListItemWidth() - 385, 1);
            const buy = this.Find(row, "buy");
            buy.SetCaption(pack.price);
            buyBy(buy, pack.id);
            const tag = this.Find(row, "tag");
            tag.SetEnabled(!!pack.tag);
            tag.SetText(pack.tag || "");
            list.items.push({ widget: row, id: pack.id, y: y, margin: this.sideMargin, h: this.rowHeight, buy: buy });
            y += this.rowHeight + this.rowGap;
        }

        list.height = y + 24;
        this._lists.bank = list;
        if (this._tab == "bank")
            this._contentHeight = list.height;
    }

    // The coins of the menu flash and roll from the old sum to the new one: a purchase in the bank
    CreditCoins(from, to)
    {
        this.SetCoins(from, true);
        this.SetCoins(to, false);
        this.Replay(this._w.menuCoinsPill, "take");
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
            const room = width - 402;
            if (this.TextWidth(item.nameText)*30 <= room)
                this.FitText(item.name, item.nameText, 30, 30, room);
            else
                this.FitText(item.name, item.nameText, 30, 17, room, 2);
        }

        this._namesWidth = width;
        if (this._lastRows)
            this.ShowUpgrades(this._lastRows);
    }

    // cards - by the id of the card: { stars, locked, current }. The current card glows (the big "to battle" button
    // starts it), a locked one shows its padlock (c_menu)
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
                item.badge.SetTransparency(state.locked ? 0.6 : 1);
                item.stars.SetEnabled(false);
                item.widget.GetLayer("locked").SetEnabled(state.locked);
                item.name.SetColor(state.locked ? new Color4(128, 136, 150, 255) : new Color4(92, 56, 30, 255));
            }

        }
    }

    // rows - for every weapon of the arsenal, in its order: { title, info, owned, level, maxLevel, price, affordable,
    // locked, lockText }
    ShowUpgrades(rows)
    {
        const list = this._lists.arsenal;
        if (!list)
            return;

        this._lastRows = rows;
        for (let i = 0; i < list.weapons.length && i < rows.length; i++)
            this.FillShopRow(list.weapons[i], rows[i], false);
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
            item.level.SetText(GameFlow.T("ур. {0}", row.level + 1));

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

        // The window and its offers stand in the middle of the screen under its top band, not at its top: the room a
        // tall screen has above them goes over them as well as under them
        const half = this.GetHeight()*0.5/scale;
        const top = 23, band = 120;
        const centre = (top + bottom)*0.5;
        const wanted = 645 - centre + band*0.5;
        const lowest = 645 - bottom + half - 30;
        const highest = Math.max(0, 645 - top - half + band);
        const shift = Math.max(highest, Math.min(wanted, lowest));
        const windowLayout = this._w.resultWindow.GetLayout();
        windowLayout.SetOffsetMin(new Vec2(0, -shift));
        windowLayout.SetOffsetMax(new Vec2(0, -shift));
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
            // A weapon the player has not got yet wears a tag: it is a new one to try
            const tag = this.Find(item.widget, "new");
            if (tag)
            {
                tag.SetEnabled(!rows[i].owned);
                const text = tag.GetLayer("text");
                if (text && text.drawable)
                    text.drawable.text = GameFlow.T("Новое!");
            }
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
        w.bonus.SetEnabled(tab == "bonus");
        w.bank.SetEnabled(tab == "bank");
        // The big button to the next castle stands over the list of the castles: the list ends with room for it
        w.menuPlay.SetEnabled(tab == "campaign");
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
        this.CullList();
    }

    // Only the items near the frame of the list are on: a scroll moves a few cards, not all the hundred of them with
    // their pictures, texts and buttons
    CullList()
    {
        const list = this._lists[this._tab];
        if (!list)
            return;

        const height = this.GetListHeight();
        const from = this._scroll - 260, to = this._scroll + height + 260;
        for (let i = 0; i < list.items.length; i++)
        {
            const item = list.items[i];
            const near = item.y + item.h >= from && item.y <= to;
            if (item.near !== near)
            {
                item.near = near;
                item.widget.SetEnabled(near);
            }
        }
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

            // An arsenal or a bank row buys by its own button
            if (this._tab == "arsenal" || this._tab == "bank")
                return;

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

    // The counter of the frames a second in the top left corner
    SetFps(text)
    {
        this.Init();
        this._w.fps.SetText(text);
    }

    ShowFps(visible)
    {
        this.Init();
        this._w.fps.SetEnabled(visible);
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
        const overlay = this._open.result || this._open.pause || this._open.bonusShop || w.cheats.IsEnabled() || this.IsCoachWaiting();
        const battle = w.battle.IsEnabled() && !this._open.menu && !overlay;
        if (this._stripActor && this._stripActor.IsEnabled() != battle)
            this._stripActor.SetEnabled(battle);

        const menu = this._open.menu && !this._open.pause && !w.cheats.IsEnabled() && !this.IsCoachWaiting();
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
