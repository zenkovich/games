// The screens over the battle: HUD, result, pause, menu and shops; shows what GameFlow tells it, reports presses back.

include("Scripts/GameHud/GameHudBattle.js");
include("Scripts/GameHud/GameHudDock.js");
include("Scripts/GameHud/GameHudBonuses.js");
include("Scripts/GameHud/GameHudCoins.js");
include("Scripts/GameHud/GameHudResult.js");
include("Scripts/GameHud/GameHudPause.js");
include("Scripts/GameHud/GameHudCoach.js");
include("Scripts/GameHud/GameHudMenu.js");
include("Scripts/GameHud/GameHudShop.js");
include("Scripts/GameHud/GameHudList.js");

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
        this.cardHeight = 167;   // A level card (c_menu)
        this.cardGap = 22;
        this.cardWidth = 585;    // c_menu's width; cards stretch with the screen less sideMargin on both sides
        this.sideMargin = 20;
        this.cardNameInset = 394; // A card's width less its name's (the number badge and the picture before it)
        this.cardNumberWidth = 80;
        this.rowWidth = 591;     // A row of the arsenal (c_arsenal)
        this.listTop = 30;       // Space over the first card or row in the list
        this.rowHeight = 169;
        this.rowGap = 15;
        this.playRoom = 200;     // Room under the last castle card for the big "to battle" button
        this.bankOfferHeight = 312;
        this.offerHeight = 97;   // Rows of the offers under the result after a win (c_result)
        this.offerTallHeight = 147; // ... and after a loss (c_defeat)
        this.offerGap = 12;
        this.chapterHeight = 90;
        this.emptyTransparency = 0.45;
        this.blockedTransparency = 0.5; // The dock while the battery cannot fire
        this.cooldownTransparency = 0.5; // The shade of a weapon reloading
        this.dockGlide = 9;      // How fast the dock scrolls to the weapon in hands, the share of the way a second
        this.dockInertia = 4;    // How fast a flicked dock slows down, per second
        this.dockStopSpeed = 120; // A finger on a dock gliding faster than this (units/s) stops it, picks nothing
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
        this.drawnEm = 1.32;     // The em the fonts draw at a text height, measured ("Арсенал" at 40 is 198 wide)
        this.drawnEmSerif = 1.27;
        this.pauseButtonWidth = 440; // Pause buttons: icon and caption stand together in the middle ...
        this.pauseSide = 30;         // ... at least this far from the sides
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
            weapons: "battle/weapons", banner: "battle/banner", bannerTitle: "battle/banner/title",
            bannerSub: "battle/banner/sub",
            stageBanner: "battle/stage banner", stageBannerTitle: "battle/stage banner/title",
            stageBannerIcon: "battle/stage banner/icon", toast: "battle/toast", cinema: "battle/cinema",
            cinemaCaption: "battle/cinema/caption", flyCoins: "battle/fly coins",
            rays: "result/rays", confetti: "result/confetti", ribbon: "result/window/ribbon",
            resultTitle: "result/window/ribbon/title", crown: "result/window/ribbon/crown",
            resultStars: "result/window/stars", panel: "result/window/panel", emblem: "result/window/emblem",
            heralds: "result/window/ribbon/heralds", resultWindow: "result/window",
            coach: "coach", coachDimTop: "coach/dim top", coachDimBottom: "coach/dim bottom",
            coachDimLeft: "coach/dim left", coachDimRight: "coach/dim right", coachHole: "coach/hole",
            coachFrame: "coach/frame", coachTap: "coach/tap",
            coachBubble: "coach/bubble", coachIcon: "coach/bubble/icon", coachTitle: "coach/bubble/title",
            coachText: "coach/bubble/text", coachNext: "coach/bubble/next", tabArsenal: "menu/bottom/tabs/arsenal",
            resultPercent: "result/window/panel/percent", resultCoins: "result/window/panel/coins",
            resultCoinsValue: "result/window/panel/coins/value",
            resultCoinsAmount: "result/window/panel/coins/amount",
            resultCoinsIcon: "result/window/panel/coins/icon", pausePlate: "pause/window/plate",
            resultTopCoins: "result/top/coins", resultTopCoinsValue: "result/top/coins/value",
            pausePlateText: "pause/window/plate/text",
            resultChests: "result/window/panel/chests", resultChestsText: "result/window/panel/chests/text",
            offer: "result/window/panel/offer", offerBuy: "result/window/panel/offer/buy",
            offerPrice: "result/window/panel/offer/buy/price", offerNote: "result/window/panel/offer/note",
            offers: "result/window/offers", offersList: "result/window/offers/list",
            resultButtons: "result/window/buttons", resultMenu: "result/window/buttons/menu",
            resultRetry: "result/window/buttons/retry",
            resultNext: "result/window/buttons/next", resultRetryWide: "result/window/buttons/retry wide",
            resultBar: "result/window/panel/bar", resultBarFill: "result/window/panel/bar/fill",
            resultDivider: "result/window/panel/divider",
            offerLabel: "result/window/panel/offer/label", offerTitle: "result/window/panel/offer/title",
            offerDivider1: "result/window/panel/offer/divider 1", offerDivider2: "result/window/panel/offer/divider 2",
            offersTitle: "result/window/offers/title", offersTitleText: "result/window/offers/title/text",
            offersPanel: "result/window/offers/panel",
            pauseClose: "pause/window/close",
            pauseDim: "pause/dim", pauseWindow: "pause/window", pauseTitle: "pause/window/ribbon/title",
            resume: "pause/window/resume", restart: "pause/window/restart", map: "pause/window/map",
            quality: "pause/window/quality",
            language: "pause/window/language", sound: "pause/window/sound", music: "pause/window/music",
            haptics: "pause/window/haptics",
            menuList: "menu/list", content: "menu/list/content", campaign: "menu/list/content/campaign",
            arsenal: "menu/list/content/arsenal", tests: "menu/list/content/tests", bonus: "menu/list/content/bonus",
            bank: "menu/list/content/bank",
            menuCoins: "menu/top/coins/value", menuCoinsPill: "menu/top/coins", menuPlay: "menu/play",
            menuPlayLevel: "menu/play/level",
            settings: "menu/top/settings", tabs: "menu/bottom/tabs", menuBg: "menu/bg", menuPaper: "menu/paper",
            menuBgArsenal: "menu/bg arsenal", menuPaperArsenal: "menu/paper arsenal",
            menuCover: "menu/cover", menuPaperCap: "menu/paper cap",
            menuArc: "menu/top/arc", menuArcArsenal: "menu/top/arc arsenal",
            cheats: "cheats", cheatGrid: "cheats/grid", cheatInfo: "cheats/info",
            bonuses: "battle/bonuses", bonusShop: "bonus shop", shopWindow: "bonus shop/window",
            shopTitle: "bonus shop/window/ribbon/title",
            shopArt: "bonus shop/window/art", shopText: "bonus shop/window/text", shopHave: "bonus shop/window/have",
            shopOne: "bonus shop/window/one", shopPack: "bonus shop/window/pack",
            shopPackTag: "bonus shop/window/pack/tag", shopCoins: "bonus shop/window/coins",
            shopCoinsValue: "bonus shop/window/coins/value", shopClose: "bonus shop/window/close",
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
                            weapon: this.Find(t, "weapon"), offer: this.Find(t, "offer"),
                            bankRow: this.Find(t, "bank row"), bankOffer: this.Find(t, "bank offer") };

        // Letter advances (Nunito Black; serif: Alegreya SC Bold), in thousandths of the em, to fit texts to boxes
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
                                    medallion: this.Find(part, "medallion"), now: this.Find(part, "now"),
                                    glow: part.GetLayer("glow"), text: null, iconName: "", scale: 1, fill: -1 });
        }

        this._barMarks = this._w.barStars.GetChildren();
        for (let i = 0; i < this._barMarks.length; i++)
            this._barMarks[i].SetStateForcible("pop", true);

        this._w.cinema.SetEnabled(true);
        this._w.cinema.SetStateForcible("on", false);
        this._w.battle.SetStateForcible("away", false);
        this._w.stages.SetEnabled(false);
    }

    // handlers: callbacks named after the buttons, e.g. weapon(index), tab(name), card(tab, index), offer(row)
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
            this._bonusButtons[kind] = { button: button, count: this.Find(button, "count"),
                                         plus: this.Find(button, "plus"), active: this.Find(button, "active"),
                                         lock: this.Find(button, "lock"),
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

    // Text width in height units; a letter is drawn about 1.3 em wide at a text height (with a margin)
    TextWidth(text, serif)
    {
        const table = serif ? this._advanceSerif : this._advance;
        let width = 0;
        const s = String(text);
        for (let i = 0; i < s.length; i++)
            width += table[s[i]] || 0.62;

        return width*1.32;
    }

    DrawnWidth(text, height, serif)
    {
        return this.TextWidth(text, serif)/1.32*height*(serif ? this.drawnEmSerif : this.drawnEm);
    }

    // Largest height from maxHeight down (steps of 2, not below minHeight) at which the text fits; lines - wrap limit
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

        // Words are laid out line by line as the label does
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

    BindAreas(stripActor, strip, listActor, list)
    {
        this._stripActor = stripActor;
        this._strip = strip;
        this._listActor = listActor;
        this._list = list;
    }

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

    // The time of the game: widget clips run in it, slowed with the battle
    Update(dt)
    {
        this._gameTime += dt;
    }

    // dt is real time: lists, counters and the pause window keep their pace in a slowed or stopped battle
    Tick(dt)
    {
        this.Init();
        this._time += dt;

        this.UpdateTimers();
        this.UpdateDock(dt);
        this.UpdateList(dt);
        this.PlaceCoach();
        this.UpdateCoins(dt);
        this.UpdateResult();
    }

    Replay(widget, state)
    {
        widget.SetStateForcible(state, false);
        widget.SetState(state, true);
    }

    // Game time, or real time when real; a new call for the same widget replaces the old timer
    HideLater(widget, seconds, then, real)
    {
        this._timers = this._timers.filter((t) => t.widget !== widget);
        this._timers.push({ widget: widget, at: (real ? this._time : this._gameTime) + seconds, real: !!real,
                            then: then });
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
    }

    OpenScreen(screen, widget, parts)
    {
        delete this._closing[screen];
        this.Cancel(widget);
        this._open[screen] = true;
        widget.SetEnabled(true);
        for (let i = 0; i < parts.length; i++)
            this.Replay(parts[i].widget, parts[i].state);
    }

    // real: closes in real time, over a paused battle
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

            this.OpenScreen("loading", w.loading,
                            [{ widget: w.loading, state: "show" }, { widget: w.loadingSpinner, state: "spin" }]);
        }
        else
            this.CloseScreen("loading", w.loading, [{ widget: w.loading, state: "show" }], true);
    }

    IsLoadingCovering()
    {
        const w = this._w;
        return !!(w.loading && this._open.loading && w.loading.GetTransparency() >= 0.999);
    }

    ShowCheats(visible)
    {
        this.Init();
        this._w.cheats.SetEnabled(visible);
        this.UpdateAreas();
    }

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

    // The press areas listen only while their screens are on top
    UpdateAreas()
    {
        const w = this._w;
        const overlay = this._open.result || this._open.pause || this._open.bonusShop || w.cheats.IsEnabled() ||
                        this.IsCoachWaiting();
        const battle = w.battle.IsEnabled() && !this._open.menu && !overlay;
        if (this._stripActor && this._stripActor.IsEnabled() != battle)
            this._stripActor.SetEnabled(battle);

        const menu = this._open.menu && !this._open.pause && !w.cheats.IsEnabled() && !this.IsCoachWaiting();
        if (this._listActor && this._listActor.IsEnabled() != menu)
            this._listActor.SetEnabled(menu);
    }

    // Found through the children, so it comes with its real type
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

// The methods of its parts in Scripts/GameHud/, copied the way the class has its own
for (const part of [GameHudBattle, GameHudDock, GameHudBonuses, GameHudCoins, GameHudResult, GameHudPause, GameHudCoach,
                    GameHudMenu, GameHudShop, GameHudList])
{
    for (const name of Object.getOwnPropertyNames(part.prototype))
    {
        if (name !== "constructor")
            Object.defineProperty(GameHud.prototype, name, Object.getOwnPropertyDescriptor(part.prototype, name));
    }
}
