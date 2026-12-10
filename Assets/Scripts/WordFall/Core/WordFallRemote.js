globalThis.WordFallGame = globalThis.WordFallGame || {};

// Баланс из Live-ops (o2libs.RemoteConfig, конфиг "wordfall_balance"): длины слов для бонусов,
// серия согласных, скорость падения; правила поля (конфиг "wordfall_rules"): очки группы, бонусы, джокеры, длинные
// слова, упрощённое поле. Значения из сцены — умолчания; удалённые перекрывают их только когда проходят проверку.
// Без модуля o2libs или без сети игра идёт на умолчаниях
WordFallRemote = class WordFallRemote
{
    static get ConfigKey() { return "wordfall_balance"; }
    static get RulesKey() { return "wordfall_rules"; }
    static get Experiment() { return "bomb_length"; }

    // Поля конфига поля, которыми можно управлять удалённо: [мин, макс]
    static get BoardRanges()
    {
        return { bombWordLength: [3, 8], rocketWordLength: [4, 9], fireworksWordLength: [5, 10], maxConsonantRun: [2, 6] };
    }

    // Правила поля из "wordfall_rules" (см. DefaultBoardConfig): values — допустимые строки, range — [мин, макс]
    // целого, flag — true/false, lengths — список длин слов в [мин, макс], words — состав упрощённого поля
    static get RuleFields()
    {
        return {
            groupBonus: { values: ["growing", "linear"] },
            bonusEarn: { values: ["group", "wordLength"] },
            bombGroupSize: { range: [2, 8] },
            rocketGroupSize: { range: [3, 9] },
            fireworksGroupSize: { range: [4, 10] },
            bonusUse: { values: ["wildcard", "nearby"] },
            bagJokers: { range: [0, 10] },
            maxBoardJokers: { range: [0, 10] },
            longWords: { flag: true },
            easyBoard: { flag: true },
            easyBoardWords: { words: true },
            easyBoardLevelWordLengths: { lengths: [3, 16] },
            easyBoardFamiliarity: { range: [1, 9] }
        };
    }

    static IsAvailable()
    {
        return typeof o2libs !== "undefined" && !!o2libs.RemoteConfig;
    }

    // Весь удалённый конфиг баланса или null
    static Balance() { return WordFallRemote._Config(WordFallRemote.ConfigKey); }

    // Весь удалённый конфиг правил поля или null
    static Rules() { return WordFallRemote._Config(WordFallRemote.RulesKey); }

    static _Config(key)
    {
        if (!WordFallRemote.IsAvailable())
            return null;

        var config = o2libs.RemoteConfig.Get(key);
        return config && typeof config === "object" && !Array.isArray(config) ? config : null;
    }

    static _InRange(value, range)
    {
        return typeof value === "number" && isFinite(value) && Math.floor(value) === value && value >= range[0] && value <= range[1];
    }

    // Значение правила field проходит проверку RuleFields
    static IsRuleValid(field, value)
    {
        var spec = WordFallRemote.RuleFields[field];
        if (!spec)
            return false;
        if (spec.values)
            return spec.values.indexOf(value) >= 0;
        if (spec.range)
            return WordFallRemote._InRange(value, spec.range);
        if (spec.flag)
            return typeof value === "boolean";
        if (spec.lengths)
            return Array.isArray(value) && value.length <= 16 && value.every(function(length) { return WordFallRemote._InRange(length, spec.lengths); });
        return WordFallRemote._IsEasyBoardWords(value);
    }

    // Состав упрощённого поля: до 10 строк {length 3..16, adjacent 1..length, count 0..10}
    static _IsEasyBoardWords(list)
    {
        return Array.isArray(list) && list.length <= 10 && list.every(function(spec) {
            return spec && typeof spec === "object" && !Array.isArray(spec) && WordFallRemote._InRange(spec.length, [3, 16]) &&
                WordFallRemote._InRange(spec.adjacent, [1, spec.length]) && WordFallRemote._InRange(spec.count, [0, 10]);
        });
    }

    static _CopyRule(value)
    {
        if (!Array.isArray(value))
            return value;
        return value.map(function(spec) { return typeof spec === "number" ? spec : { length: spec.length, adjacent: spec.adjacent, count: spec.count }; });
    }

    // Конфиг поля с удалёнными значениями поверх; исходный не меняется
    static ApplyBoard(config)
    {
        var result = {};
        for (var key in config)
            result[key] = config[key];

        var balance = WordFallRemote.Balance();
        var applied = {};
        if (balance)
        {
            var ranges = WordFallRemote.BoardRanges;
            for (var field in ranges)
            {
                if (WordFallRemote._InRange(balance[field], ranges[field]))
                {
                    result[field] = balance[field];
                    applied[field] = balance[field];
                }
            }

            // Бонусы идут по возрастанию длины слова; конфиг, который это ломает, не применяется вовсе
            if (!(result.bombWordLength < result.rocketWordLength && result.rocketWordLength < result.fireworksWordLength))
            {
                for (var reverted in applied)
                    result[reverted] = config[reverted];
                applied = {};
            }
        }

        var rules = WordFallRemote.Rules();
        if (rules)
            WordFallRemote._ApplyRules(rules, result, applied);

        WordFallGame.remote = { source: balance || rules ? "remote" : "defaults", applied: applied, group: WordFallRemote.Group() };
        return result;
    }

    // Правила поля поверх result; неверное значение пропускается, а размеры групп на бонусы — только все вместе
    // по возрастанию, как длины слов
    static _ApplyRules(rules, result, applied)
    {
        var fields = WordFallRemote.RuleFields;
        var sizes = ["bombGroupSize", "rocketGroupSize", "fireworksGroupSize"];
        var taken = {};
        for (var field in fields)
        {
            if (WordFallRemote.IsRuleValid(field, rules[field]))
                taken[field] = WordFallRemote._CopyRule(rules[field]);
        }

        var size = function(name) { return taken[name] !== undefined ? taken[name] : result[name]; };
        if (!(size(sizes[0]) < size(sizes[1]) && size(sizes[1]) < size(sizes[2])))
            sizes.forEach(function(name) { delete taken[name]; });

        for (var key in taken)
        {
            result[key] = taken[key];
            applied[key] = taken[key];
        }
    }

    static FallSpeed(defaultSpeed)
    {
        var balance = WordFallRemote.Balance();
        var speed = balance ? balance.fallSpeedCells : undefined;
        return typeof speed === "number" && isFinite(speed) && speed >= 2 && speed <= 30 ? speed : defaultSpeed;
    }

    // Группа игрока в A/B-тесте длины слова для бомбы; "" — не в тесте
    static Group()
    {
        return WordFallRemote.IsAvailable() ? o2libs.RemoteConfig.GetGroup(WordFallRemote.Experiment) : "";
    }

    static get LevelsKey() { return "wordfall_levels"; }

    // Уровень кампании из удалённого конфига "wordfall_levels" ({levels: {id: уровень}}: его шлёт в билды LevelLab
    // на портале) поверх собранного в билд; null — такого там нет или это не уровень
    static Level(id)
    {
        if (!id || !WordFallRemote.IsAvailable())
            return null;

        var data = o2libs.RemoteConfig.Get(WordFallRemote.LevelsKey);
        var levels = data && typeof data === "object" && data.levels && typeof data.levels === "object" ? data.levels : null;
        var level = levels ? levels[id] : null;
        if (!level || typeof level !== "object" || Array.isArray(level))
            return null;

        try
        {
            var normalized = WordFallConfigs.NormalizeLevel(WordFallConfigs.UpgradeFileLevel(level));
            normalized.id = id;
            return normalized;
        }
        catch (e)
        {
            print("WordFall: remote level " + id + " is broken: " + e);
            return null;
        }
    }

    // Зовёт callback, когда конфиги обновились (докачались или началось событие по расписанию)
    static OnChanged(callback)
    {
        if (WordFallRemote.IsAvailable())
            o2libs.RemoteConfig.OnChanged(callback);
    }
};
