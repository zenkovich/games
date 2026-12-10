globalThis.WordFallGame = globalThis.WordFallGame || {};

// Читы: кнопка «ЧИТЫ» рядом с кнопкой языка (тап или долгий тап) открывает экран действий над
// уровнем, ресурсами, полем, обучением, языком и сохранением игрока; отсюда же открывается редактор уровней.
// Группы — вкладками сверху (листаются пальцем), действия группы — в прокручиваемом списке.
// Вкладка «ПРАВИЛА» листает правила поля (WordFallCheatsView.Rules) поверх сцены и Live-ops.
// Отладочная кнопка LangToggle на главном экране переключает язык одним тапом — с телефона

WordFallCheatsView = class WordFallCheatsView extends o2.Component
{
    get _svc() { return WordFallGame.service; }

    constructor()
    {
        super();
        this._open = false;
        this._tab = 0;
    }

    OnStart()
    {
        globalThis.WordFallViews = globalThis.WordFallViews || {};
        WordFallViews.cheats = this;

        this._panel = this._actor.GetChild("Panel");
        this._toggle = this._actor.GetChild("Toggle");
        this._langToggle = this._actor.GetChild("LangToggle/Btn");
        this._content = this._panel.GetChild("Content");

        var self = this;
        this._toggle.onClick = function() { self.Toggle(); };
        this._toggle.onLongPress = function() { self.Toggle(); };
        if (this._langToggle)
            this._langToggle.onClick = function() { self.Close(); self.SwitchLanguage(); };
        this._UpdateLanguageCaption();

        var actions = {
            WinBtn: function() { self._svc.DebugCompleteTasks(); self._svc.DebugAddScore(Math.max(0, self._svc.GetTargetScore() - self._svc.GetScore())); },
            LoseBtn: function() { self._svc.DebugLoseLevel(); },
            NextBtn: function() { self._FinishFx(); self._svc.StartLevel((self._svc.GetLevelIndex() + 1) % self._svc.GetLevelCount()); },
            RestartBtn: function() { self._FinishFx(); self._svc.RestartLevel(); },
            MovesBtn: function() { self._svc.DebugAddMoves(5); },
            ScoreBtn: function() { self._svc.DebugAddScore(100); },
            ChargesBtn: function() { self._svc.DebugAddCharges(3); },
            PowerupBtn: function() { self._svc.DebugSpawnRandomPowerup(); },
            TutorialBtn: function() { self._svc.ResetTutorials(); var t = WordFallViews.tutorial; if (t) t.Restart(); },
            LangBtn: function() { self.SwitchLanguage(); },
            EditorBtn: function() { if (WordFallGame.screens) WordFallGame.screens.ShowEditor(); },
            CloseBtn: function() {}
        };
        var reset = this._Button("ResetProgressBtn");
        if (reset)
            reset.onClick = function() { self.Close(); self.ResetProgress(); };
        var sync = this._Button("SyncBtn");
        if (sync)
            sync.onClick = function() { self.SyncProgress(); };
        this._saveInfo = this._panel.FindChild("Info");

        for (var name in actions)
        {
            (function(action, button) {
                if (button)
                    button.onClick = function() { action(); self.Close(); };
            })(actions[name], this._Button(name));
        }

        this._ruleButtons = {};
        var rules = WordFallCheatsView.Rules;
        for (var rule in rules)
        {
            (function(name) {
                var button = self._Button(name);
                if (button)
                {
                    self._ruleButtons[name] = button;
                    button.onClick = function() { self.NextRule(name); };
                }
            })(rule);
        }
        var resetRules = this._Button("ResetRulesBtn");
        if (resetRules)
            resetRules.onClick = function() { self._FinishFx(); self._svc.DebugResetRules(); self._UpdateRules(); };
        this._UpdateRules();

        this._tabs = [];
        this._pages = [];
        for (var i = 0; this._panel.GetChild("Tabs/Tab" + i); i++)
        {
            (function(index) {
                var tab = self._panel.GetChild("Tabs/Tab" + index + "/Btn");
                tab.onClick = function() { self.SelectTab(index); };
                self._tabs.push(tab);
                self._pages.push(self._content.GetChild("Page" + index));
            })(i);
        }
        this.SelectTab(0);
    }

    // Вкладка группы: видна её страница, список с начала, сама вкладка подсвечена
    SelectTab(index)
    {
        this._tab = index;
        for (var i = 0; i < this._tabs.length; i++)
        {
            this._pages[i].SetEnabled(i == index);
            var active = i == index;
            this._tabs[i].GetLayer("back").drawable.color = active ? new Color4(238, 132, 38, 255) : new Color4(58, 64, 92, 255);
        }
        this._content.ScrollToStart();
        this._UpdateSaveInfo("");
    }

    GetTab() { return this._tab; }

    // Правила поля вкладки «ПРАВИЛА» по именам кнопок: values — значения по кругу (поля конфига поля), text —
    // подпись действующего значения
    static get Rules()
    {
        var each = function(field, list) { return list.map(function(value) { var rule = {}; rule[field] = value; return rule; }); };
        var onOff = function(field) { return function(c) { return c[field] ? "ВКЛ" : "ВЫКЛ"; }; };
        var triple = function(fields, list) {
            return list.map(function(values) { var rule = {}; fields.forEach(function(f, i) { rule[f] = values[i]; }); return rule; });
        };
        var sizes = ["bombGroupSize", "rocketGroupSize", "fireworksGroupSize"];
        var lengths = ["bombWordLength", "rocketWordLength", "fireworksWordLength"];
        return {
            GroupBonusBtn: { name: "ОЧКИ ГРУППЫ", values: each("groupBonus", ["growing", "linear"]),
                text: function(c) { return c.groupBonus == "linear" ? "x1 x2 x3 x4" : "x1 x2 x4 x7"; } },
            BonusEarnBtn: { name: "БОНУСЫ", values: each("bonusEarn", ["group", "wordLength"]),
                text: function(c) { return c.bonusEarn == "group" ? "ЗА ГРУППУ СОСЕДЕЙ" : "ЗА ДЛИНУ СЛОВА"; } },
            GroupSizesBtn: { name: "БОНУСЫ ЗА ГРУППУ ИЗ", values: triple(sizes, [[3, 4, 5], [2, 3, 4], [4, 5, 6]]),
                text: function(c) { return sizes.map(function(f) { return c[f]; }).join("/"); } },
            WordLengthsBtn: { name: "БОНУСЫ ЗА СЛОВО ИЗ", values: triple(lengths, [[5, 6, 7], [4, 5, 6], [6, 7, 8]]),
                text: function(c) { return lengths.map(function(f) { return c[f]; }).join("/"); } },
            BonusUseBtn: { name: "БОНУС", values: each("bonusUse", ["wildcard", "nearby"]),
                text: function(c) { return c.bonusUse == "wildcard" ? "ЛЮБОЙ БУКВОЙ" : "ОТ СЛОВА РЯДОМ"; } },
            BagJokersBtn: { name: "ДЖОКЕРОВ В МЕШКЕ", values: each("bagJokers", [0, 1, 2, 3, 4]),
                text: function(c) { return String(c.bagJokers); } },
            BoardJokersBtn: { name: "ДЖОКЕРОВ НА ПОЛЕ", values: each("maxBoardJokers", [1, 2, 3, 4, 0]),
                text: function(c) { return c.maxBoardJokers ? "НЕ БОЛЬШЕ " + c.maxBoardJokers : "БЕЗ ПРЕДЕЛА"; } },
            LongWordsBtn: { name: "ДЛИННЫЕ СЛОВА", values: each("longWords", [true, false]), text: onOff("longWords") },
            EasyBoardBtn: { name: "УПРОЩЁННОЕ ПОЛЕ", values: each("easyBoard", [true, false]), text: onOff("easyBoard") },
            EasyWordsBtn: { name: "СЛОВА ПОЛЯ", values: each("easyBoardWords", [
                    [{ length: 6, adjacent: 3, count: 1 }, { length: 5, adjacent: 3, count: 2 }, { length: 4, adjacent: 3, count: 3 }],
                    [{ length: 6, adjacent: 4, count: 1 }, { length: 5, adjacent: 3, count: 3 }, { length: 4, adjacent: 3, count: 4 }],
                    [{ length: 5, adjacent: 3, count: 1 }, { length: 4, adjacent: 3, count: 2 }]]),
                text: function(c) {
                    var words = c.easyBoardWords || [];
                    var adjacent = words.map(function(s) { return s.adjacent; }).filter(function(n, i, all) { return all.indexOf(n) == i; });
                    return words.map(function(s) { return s.length + "×" + s.count; }).join(" ") + " · РЯДОМ " + adjacent.join("/");
                } },
            FamiliarityBtn: { name: "ЗНАКОМОСТЬ СЛОВ", values: each("easyBoardFamiliarity", [5, 6, 7, 8, 9]),
                text: function(c) { return "ОТ " + c.easyBoardFamiliarity; } }
        };
    }

    // Следующее по кругу значение правила; действующее не из списка — первое. Уровень начинается заново
    NextRule(name)
    {
        var rule = WordFallCheatsView.Rules[name];
        var config = this._svc.GetBoardRules();
        var current = rule.values.findIndex(function(values) {
            for (var field in values)
            {
                if (JSON.stringify(values[field]) !== JSON.stringify(config[field]))
                    return false;
            }
            return true;
        });
        this._FinishFx();
        this._svc.DebugSetRules(rule.values[(current + 1) % rule.values.length]);
        this._UpdateRules();
    }

    // Подписи кнопок правил по действующему конфигу поля; изменённые читом — оранжевые
    _UpdateRules()
    {
        if (!this._svc || !this._ruleButtons)
            return;

        var config = this._svc.GetBoardRules();
        var rules = WordFallCheatsView.Rules;
        for (var name in this._ruleButtons)
        {
            var rule = rules[name];
            var cheated = false;
            for (var field in rule.values[0])
                cheated = cheated || this._svc.IsRuleCheated(field);
            var button = this._ruleButtons[name];
            button.SetCaption(rule.name + ": " + rule.text(config));
            button.GetLayer("back").drawable.color = cheated ? new Color4(238, 132, 38, 255) : new Color4(58, 64, 92, 255);
        }
    }

    // Кнопка действия по имени обёртки (страницы групп лежат в прокрутке)
    _Button(name)
    {
        var wrapper = this._panel.FindChild(name);
        return wrapper ? wrapper.GetChild("Btn") : null;
    }

    IsOpen() { return this._open; }

    Toggle()
    {
        this._open = !this._open;
        this._panel.SetEnabled(this._open);
        if (this._open)
        {
            this._UpdateLanguageCaption();
            this._UpdateRules();
            this._UpdateSaveInfo("");
        }
    }

    // Прогресс с нуля: новый игрок с первого уровня, обучение заново, главный экран
    ResetProgress()
    {
        this._FinishFx();
        this._svc.ResetProgress();
        var t = WordFallViews.tutorial;
        if (t) t.Restart();
        var screens = WordFallGame.screens;
        if (screens && screens.IsMetaFlow())
            screens.ShowMain();
        print("WordFall: progress reset by the cheat");
    }

    // Сохранение - в сервис сейчас; панель остаётся открытой и показывает, чем кончилось
    SyncProgress()
    {
        var self = this;
        this._UpdateSaveInfo("ОТПРАВКА...");
        this._svc.SyncProgress(function(ok) { self._UpdateSaveInfo(ok ? "ОТПРАВЛЕНО" : "СЕРВЕР НЕДОСТУПЕН"); });
    }

    // id игрока - по нему сохранение находится на вкладке Saves портала
    _UpdateSaveInfo(note)
    {
        if (!this._saveInfo || !this._svc)
            return;

        var status = this._svc.GetSaveStatus();
        var lines = [];
        if (status.file)
            lines.push("ФАЙЛ: " + status.file);
        else
        {
            lines.push("ИГРОК: " + status.player);
            lines.push(!status.cloud ? "СЕРВЕР: НЕ ПОДКЛЮЧЁН, ТОЛЬКО НА УСТРОЙСТВЕ"
                : "СЕРВЕР: РЕВИЗИЯ " + status.revision + (status.unsynced ? ", ЕСТЬ НЕОТПРАВЛЕННОЕ" : ", ВСЁ ОТПРАВЛЕНО"));
        }
        if (note)
            lines.push(note);
        this._saveInfo.SetText(lines.join("\n"));
    }

    Close()
    {
        this._open = false;
        this._panel.SetEnabled(false);
    }

    // Следующий язык по кругу: уровень и обучение перезапускаются на новом алфавите
    SwitchLanguage()
    {
        this._FinishFx();
        this._svc.SetLanguage(WordFallLanguages.Next(this._svc.GetLanguage()));
        var t = WordFallViews.tutorial;
        if (t) t.Restart();
        this._UpdateLanguageCaption();
    }

    _UpdateLanguageCaption()
    {
        if (!this._svc)
            return;

        var code = this._svc.GetLanguage();
        var language = WordFallLanguages.Get(code);
        var button = this._Button("LangBtn");
        if (button)
            button.SetCaption("ЯЗЫК: " + (language ? language.name : code).toUpperCase());
        if (this._langToggle)
            this._langToggle.SetCaption(code.toUpperCase());
    }

    _FinishFx()
    {
        var fx = WordFallViews.fx;
        if (fx)
            fx.Finish();
    }
};
