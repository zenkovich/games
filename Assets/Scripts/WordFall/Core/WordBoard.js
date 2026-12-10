include("Scripts/WordFall/Core/WordFallConfigs.js");
include("Scripts/WordFall/Core/WordFallRandom.js");
include("Scripts/WordFall/Core/WordDictionary.js");

// Плитка поля
WordTile = class WordTile
{
    constructor(letter)
    {
        this.letter = letter || "";   // буква (одна)
        this.value = 0;               // номинал
        this.ice = 0;                 // слоёв льда: буква видна, выбор запрещён
        this.stone = 0;               // камень: ломается только бонусами
        this.doubled = false;
        this.joker = false;
        this.powerup = "";            // "" | bomb | rocket | fireworks — бонус занимает слот вместо буквы
        this.hole = false;            // клетки нет: ничего не рисуется и не падает
        this.crate = 0;               // прочность ящика (0 — нет)
        this.chained = false;         // буква на цепи: не падает и держит колонку
        this.snow = false;            // снежок: падает, тает от слова рядом
        this.parcel = false;          // конверт: падает, доставляется на дне колонки
        this.tint = 0;                // цвет плашки по номиналу (WordBoard.TintForValue): дороже — темнее
    }
};

// Результат хода — всё, что нужно вьюхам для анимаций
WordMoveResult = class WordMoveResult
{
    constructor()
    {
        this.ok = false;
        this.reason = "";          // invalid | blocked | duplicate
        this.word = "";            // паттерн слова (с '?')
        this.wordFound = "";       // найденное этим ходом слово уровня
        this.baseScore = 0;
        this.multipliers = [];     // множитель каждой буквы слова по размеру её группы соседних букв (GroupMultiplier)
        this.clusterSize = 1;      // самая большая группа
        this.wordScore = 0;        // очки слова с множителями
        this.extraScore = 0;       // очки от бонусов
        this.gain = 0;             // всего за ход
        this.powerupEarned = "";      // первый заработанный бонус
        this.powerupsEarned = [];  // [{kind, c, r}] — все заработанные бонусы и их клетки
        this.burned = [];          // сгоревшие клетки (слово + взрывы)
        this.destroyed = [];       // уничтоженные бонусами сверх слова
        this.powerupsUsed = [];    // [{kind, c, r, targets: [{c, r}]}]
        this.activated = [];       // клетки, задетые бонусами и оставшиеся на поле
        this.iceBroken = [];
        this.moved = [];           // [{c, fromR, toR}]
        this.spawned = [];
        this.repaired = [];        // подсев страховки выполнимости
        this.crateHit = [];
        this.crateBroken = [];
        this.snowMelted = [];
        this.delivered = [];
    }
};

// Модель поля: сетка, мешок, выбор, очки, гравитация, бонусы.
// Не знает о задачах, ходах и состоянии уровня — это WordLevel
WordBoard = class WordBoard
{
    constructor()
    {
        this.config = WordFallConfigs.DefaultBoardConfig();
        this.grid = [];            // [column][row], row 0 — низ
        this.selection = [];
        this.seededCells = [];
        this.easyWords = [];       // слова упрощённого поля: [{word, cells}]
        this.easyCells = [];
        this._presetCells = [];
        this._reservedCells = [];
        this._bag = [];
        this._noJokers = false;   // решафл: вытянутый джокер заменяется буквой
        this._random = new WordFallRandom(1);
        this._pendingParcels = 0;
        this._pendingSnow = 0;
        this._rocketPriorities = WordBoard.EmptyRocketPriorities();
    }

    static EmptyRocketPriorities()
    {
        return { ice: false, crates: false, snow: false, keepLetter: "", keepCells: [] };
    }

    // Цвет плашки по номиналу: 1 очко — 0, 2 — 1, 3 — 2
    // Буква мешка, из которой выпадает джокер (config.bagJokers)
    static get JokerLetter() { return "?"; }

    static TintForValue(value)
    {
        return Math.max(0, value - 1);
    }

    Init(config, seed)
    {
        this.config = config;
        this._random = new WordFallRandom(seed);
    }

    // Новое поле: заполнение из мешка, сид слова, препятствия и предметы уровня
    // dictionary — для упрощённого варианта поля (config.easyBoard), levelWords — слова уровня, которые он закладывает первыми
    Fill(level, seededWord, dictionary, levelWords)
    {
        this.selection = [];
        this.seededCells = [];
        this.easyWords = [];
        this.easyCells = [];
        this._pendingParcels = 0;
        this._pendingSnow = 0;
        this._RefillBag();

        this.grid = [];
        for (var c = 0; c < this.config.columns; c++)
        {
            var column = [];
            for (var r = 0; r < this.config.rows; r++)
                column.push(new WordTile());
            this.grid.push(column);
        }

        var self = this;
        level.holeCells.forEach(function(cell) {
            if (self.IsValidCell(cell))
                self.grid[cell.c][cell.r].hole = true;
        });

        for (var c = 0; c < this.config.columns; c++)
        {
            for (var r = 0; r < this.config.rows; r++)
            {
                if (!this.grid[c][r].hole)
                    this.grid[c][r] = this._MakeTile(this._DrawLetter(this._NeedVowelAt(c, r)));
            }
        }

        // буквы, заданные уровнем, стоят на своих клетках; сид слова обходит их и клетки,
        // отведённые под препятствия, — иначе препятствие уступило бы слову и пропало
        this._presetCells = [];
        (level.letterCells || []).forEach(function(cell) {
            if (self.IsPlayable(cell) && cell.letter)
            {
                self.grid[cell.c][cell.r] = self._MakeTile(cell.letter);
                self._presetCells.push({ c: cell.c, r: cell.r });
            }
        });
        this._reservedCells = this._presetCells.slice();
        [level.iceCells, level.stoneCells, level.crateCells, level.chainCells, level.snowCells, level.parcelCells, level.powerupCells]
            .forEach(function(list) { list.forEach(function(cell) { self._reservedCells.push({ c: cell.c, r: cell.r }); }); });

        if (this.config.easyBoard && dictionary)
            this._PlantEasyWords(dictionary, levelWords || []);
        if (seededWord && !this.easyWords.some(function(easy) { return easy.word == seededWord; }))
            this._SeedWord(seededWord);

        var freeCell = function(cell) {
            return self.IsPlayable(cell) && !WordFallCells.Contains(self.seededCells, cell) &&
                WordBoard.IsTileUsable(self.grid[cell.c][cell.r]);
        };
        var replace = function(cell) {
            var tile = new WordTile();
            self.grid[cell.c][cell.r] = tile;
            return tile;
        };

        level.iceCells.forEach(function(cell) { if (freeCell(cell)) self.grid[cell.c][cell.r].ice = 1; });
        level.stoneCells.forEach(function(cell) { if (freeCell(cell)) self.grid[cell.c][cell.r].stone = 1; });

        level.crateCells.forEach(function(cell, i) {
            if (!freeCell(cell))
                return;
            var grade = i < level.crateGrades.length ? level.crateGrades[i] : 1;
            replace(cell).crate = Math.min(Math.max(grade, 1), 3);
        });

        level.chainCells.forEach(function(cell) { if (freeCell(cell)) self.grid[cell.c][cell.r].chained = true; });
        level.snowCells.forEach(function(cell) { if (freeCell(cell)) replace(cell).snow = true; });
        level.parcelCells.forEach(function(cell) { if (freeCell(cell)) replace(cell).parcel = true; });

        for (var i = 0; i < level.powerupCells.length && i < level.powerupKinds.length; i++)
        {
            var cell = level.powerupCells[i];
            if (freeCell(cell))
                replace(cell).powerup = level.powerupKinds[i];
        }
    }

    GetConfig() { return this.config; }
    GetColumns() { return this.config.columns; }
    GetRows() { return this.config.rows; }
    GetSelection() { return this.selection; }
    GetSeededCells() { return this.seededCells; }

    IsValidCell(cell)
    {
        return cell.c >= 0 && cell.c < this.config.columns && cell.r >= 0 && cell.r < this.config.rows;
    }

    IsHole(cell) { return this.IsValidCell(cell) && this.grid[cell.c][cell.r].hole; }
    IsPlayable(cell) { return this.IsValidCell(cell) && !this.grid[cell.c][cell.r].hole; }

    GetTile(cell) { return this.grid[cell.c][cell.r]; }

    // Что упадёт сверху при следующем заполнении: конверты и снежки уровня
    SetSpawnQueue(parcels, snow)
    {
        this._pendingParcels = parcels;
        this._pendingSnow = snow;
    }

    // Приоритеты целей ракет по задачам: цели-препятствия бьются первыми, буквы задания берегутся
    SetRocketPriorities(priorities) { this._rocketPriorities = priorities; }

    CountCrates() { return this._Count(function(t) { return t.crate > 0; }); }
    CountSnow() { return this._Count(function(t) { return t.snow; }); }
    CountParcels() { return this._Count(function(t) { return t.parcel; }); }
    CountIce() { return this._Count(function(t) { return t.ice > 0; }); }

    _Count(predicate)
    {
        var count = 0;
        for (var c = 0; c < this.grid.length; c++)
        {
            for (var r = 0; r < this.grid[c].length; r++)
                count += predicate(this.grid[c][r]) ? 1 : 0;
        }
        return count;
    }

    // Плитка пригодна для сбора слов: есть буква, нет льда, камня и бонуса
    static IsTileUsable(tile)
    {
        return tile.ice == 0 && tile.stone == 0 && !tile.powerup && tile.letter.length > 0 &&
            !tile.hole && tile.crate == 0 && !tile.snow && !tile.parcel;
    }

    // Плитка занимает клетку и падает (буква, бонус, снежок, конверт, ящик)
    static IsTileOccupied(tile)
    {
        return (tile.letter.length > 0 || tile.powerup.length > 0 || tile.snow || tile.parcel || tile.crate > 0) &&
            !WordBoard.IsTileStatic(tile);
    }

    // Клетка не двигается (дыра, цепь); колонку над собой держит только цепь — пустоту буквы пролетают
    static IsTileStatic(tile)
    {
        return tile.hole || tile.chained;
    }

    // Множитель буквы в группе из size соседних букв: growing — 1 + (1 + 2 + ... + (size - 1)), linear — size
    static GroupMultiplier(size, mode)
    {
        return mode == "linear" ? size : 1 + size*(size - 1)/2;
    }

    // Размер группы соседних (с диагоналями) клеток, в которую входит каждая клетка списка
    static GroupSizes(cells)
    {
        var sizes = new Array(cells.length).fill(0);
        for (var i = 0; i < cells.length; i++)
        {
            if (sizes[i] > 0)
                continue;

            var group = [i];
            sizes[i] = -1;
            for (var g = 0; g < group.length; g++)
            {
                var current = cells[group[g]];
                for (var j = 0; j < cells.length; j++)
                {
                    if (sizes[j] == 0 && Math.abs(cells[j].c - current.c) <= 1 && Math.abs(cells[j].r - current.r) <= 1)
                    {
                        sizes[j] = -1;
                        group.push(j);
                    }
                }
            }
            for (var g = 0; g < group.length; g++)
                sizes[group[g]] = group.length;
        }
        return sizes;
    }

    // Бонус, который выбирается в слово как любая буква (config.bonusUse == "wildcard")
    IsWildcard(tile)
    {
        return this.config.bonusUse == "wildcard" && tile.powerup.length > 0 && !tile.hole && tile.ice == 0 && tile.stone == 0;
    }

    // Плитка годится в слово: буква или бонус-джокер
    IsWordTile(tile)
    {
        return WordBoard.IsTileUsable(tile) || this.IsWildcard(tile);
    }

    // Свободный выбор: клик добавляет букву, повторный — снимает её и хвост
    ToggleSelect(cell)
    {
        var tile = this.grid[cell.c][cell.r];
        if (tile.ice > 0)
            return "iced";

        if (tile.stone > 0 || (tile.powerup && !this.IsWildcard(tile)))
            return "blocked";

        var index = WordFallCells.IndexOf(this.selection, cell);
        if (index >= 0)
        {
            this.selection.length = index;
            return "removed";
        }

        this.selection.push({ c: cell.c, r: cell.r });
        return "added";
    }

    ClearSelection()
    {
        this.selection = [];
    }

    // Текущий паттерн слова ('?' для джокеров)
    GetCurrentWord()
    {
        var word = "";
        for (var i = 0; i < this.selection.length; i++)
        {
            var tile = this.grid[this.selection[i].c][this.selection[i].r];
            word += tile.joker || tile.powerup ? "?" : tile.letter;
        }
        return word;
    }

    // Очки выбора: номинал каждой буквы × множитель её группы соседних выбранных букв (GroupMultiplier по
    // config.groupBonus); groups — размер группы каждой буквы
    ComputeSelectionScore()
    {
        var cells = this.selection;
        var groups = WordBoard.GroupSizes(cells);
        var mode = this.config.groupBonus;
        var multipliers = groups.map(function(size) { return WordBoard.GroupMultiplier(size, mode); });
        var base = 0, score = 0, cluster = 1;
        for (var i = 0; i < cells.length; i++)
        {
            var value = this._TileValue(this.grid[cells[i].c][cells[i].r]);
            base += value;
            score += value*multipliers[i];
            cluster = Math.max(cluster, groups[i]);
        }
        return { score: score, base: base, multipliers: multipliers, groups: groups, cluster: cluster };
    }

    // Принятие слова: валидация, бонусы, лёд, гравитация, спавн, заработок бонуса
    AcceptWord(dictionary)
    {
        var result = new WordMoveResult();
        result.word = this.GetCurrentWord();

        if (!dictionary.Contains(result.word))
        {
            result.reason = "invalid";
            return result;
        }

        var cells = WordFallCells.Copy(this.selection);
        var score = this.ComputeSelectionScore();
        result.wordScore = score.score;
        result.baseScore = score.base;
        result.multipliers = score.multipliers;
        result.clusterSize = score.cluster;

        var powerups = this._ActivatePowerups(cells);
        result.extraScore = powerups.extraScore;
        result.gain = result.wordScore + result.extraScore;
        result.activated = powerups.activated;
        result.destroyed = powerups.destroyed;
        result.powerupsUsed = powerups.used;

        var destroyed = cells.concat(powerups.destroyed);
        result.iceBroken = powerups.iceBroken;
        result.crateHit = powerups.crateHit;
        result.crateBroken = powerups.crateBroken;
        result.snowMelted = powerups.snowMelted;
        this._DamageAround(cells, destroyed, result);
        result.burned = destroyed;

        this._CollapseAndSpawn(destroyed.concat(result.crateBroken, result.snowMelted), result);

        result.powerupsEarned = this._EarnPowerups(cells);
        result.powerupEarned = result.powerupsEarned.length > 0 ? result.powerupsEarned[0].kind : "";

        this.selection = [];
        result.ok = true;
        return result;
    }

    // Молоток: снимает слой препятствия или плитку целиком
    RemoveTile(cell)
    {
        var result = new WordMoveResult();
        if (!this.IsValidCell(cell))
            return result;

        this.selection = [];
        var tile = this.grid[cell.c][cell.r];
        if (tile.hole || tile.parcel)
            return result;

        if (tile.crate > 1)
        {
            tile.crate--;
            result.crateHit.push({ c: cell.c, r: cell.r });
            result.ok = true;
            return result;
        }

        if (tile.crate == 1)
            result.crateBroken.push({ c: cell.c, r: cell.r });
        else if (tile.snow)
            result.snowMelted.push({ c: cell.c, r: cell.r });
        else
            result.burned.push({ c: cell.c, r: cell.r });

        tile.crate = 0;
        tile.snow = false;
        tile.chained = false;
        this._CollapseAndSpawn([{ c: cell.c, r: cell.r }], result);
        result.ok = true;
        return result;
    }

    MakeJoker(cell)
    {
        var tile = this.grid[cell.c][cell.r];
        if (!WordBoard.IsTileUsable(tile) || tile.joker)
            return false;

        tile.joker = true;
        tile.value = 0;
        return true;
    }

    // Решафл: пригодные для слов плитки получают новые буквы из полного мешка; доля stayShare из них остаётся на месте,
    // остальные меняются местами парами с соседом не дальше reach клеток (кому пары не нашлось — тоже на месте).
    // Джокер едет с плиткой, плашка берёт цвет нового номинала, буква на цепи не трогается. Возвращает перелёты [{from: {c, r}, to: {c, r}}],
    // у оставшихся from совпадает с to
    ReshuffleLetters(stayShare, reach)
    {
        var cells = [];
        for (var c = 0; c < this.config.columns; c++)
        {
            for (var r = 0; r < this.config.rows; r++)
            {
                var tile = this.grid[c][r];
                if (WordBoard.IsTileUsable(tile) && !tile.chained)
                    cells.push({ c: c, r: r });
            }
        }

        var order = cells.map(function(cell, i) { return i; });
        for (var i = order.length - 1; i > 0; i--)
        {
            var j = this._random.NextInt(i + 1);
            var tmp = order[i];
            order[i] = order[j];
            order[j] = tmp;
        }

        // source[i] — клетка, чья плитка встаёт на клетку i
        var source = cells.map(function() { return -1; });
        for (var k = 0; k < order.length; k++)
        {
            if (this._random.Next01() < stayShare)
                source[order[k]] = order[k];
        }
        for (var k = 0; k < order.length; k++)
        {
            var i = order[k];
            if (source[i] >= 0)
                continue;
            source[i] = i;
            var near = [];
            for (var j = 0; j < cells.length; j++)
            {
                if (source[j] < 0 && Math.max(Math.abs(cells[j].c - cells[i].c), Math.abs(cells[j].r - cells[i].r)) <= reach)
                    near.push(j);
            }
            if (near.length == 0)
                continue;
            var partner = near[this._random.NextInt(near.length)];
            source[i] = partner;
            source[partner] = i;
        }

        var self = this;
        var tiles = cells.map(function(cell) { return self.grid[cell.c][cell.r]; });
        var flights = [];
        for (var i = 0; i < cells.length; i++)
        {
            var tile = tiles[source[i]];
            if (!tile.joker)
                tile.letter = "";
            this.grid[cells[i].c][cells[i].r] = tile;
            flights.push({ from: { c: cells[source[i]].c, r: cells[source[i]].r }, to: { c: cells[i].c, r: cells[i].r } });
        }

        // решафл меняет буквы, джокеров не добавляет
        this._RefillBag();
        this._noJokers = true;
        for (var i = 0; i < cells.length; i++)
        {
            var tile = this.grid[cells[i].c][cells[i].r];
            if (tile.joker)
                continue;
            this._SetLetter(tile, this._DrawLetter(this._NeedVowelAt(cells[i].c, cells[i].r)));
        }

        this._noJokers = false;
        this.selection = [];
        return flights;
    }

    // Самое дорогое слово из букв поля; заполняет выбор при успехе
    SelectBestWord(dictionary)
    {
        var best = this.FindBestWord(dictionary, 0);
        if (!best)
            return false;

        this.selection = best.cells;
        return true;
    }

    // Счётчики пригодных букв поля по кодам; джокеры считаются отдельно
    _CountBoardLetters()
    {
        var counts = new Int32Array(WordDictionary.LetterCodesCount);
        var jokers = 0;
        for (var c = 0; c < this.config.columns; c++)
        {
            for (var r = 0; r < this.config.rows; r++)
            {
                var tile = this.grid[c][r];
                if (!this.IsWordTile(tile))
                    continue;

                if (tile.joker || tile.powerup)
                    jokers++;
                else
                    counts[WordDictionary.LetterCode(tile.letter)]++;
            }
        }
        return { counts: counts, jokers: jokers };
    }

    // Не хватает ли на поле больше limit букв слова codes[start..end); scratch — обнулённый буфер, остаётся обнулённым
    static _LacksLetters(codes, start, end, counts, scratch, limit)
    {
        var deficit = 0;
        var i = start;
        for (; i < end; i++)
        {
            var code = codes[i];
            if (scratch[code] >= counts[code] && ++deficit > limit)
                break;
            scratch[code]++;
        }
        for (var j = start; j < i; j++)
            scratch[codes[j]] = 0;
        return deficit > limit;
    }

    // Самое дорогое собираемое слово (опц. точной длины): {word, cells, value}, value — сумма номиналов без множителей
    FindBestWord(dictionary, requiredLength)
    {
        var bound = new Float64Array(WordSearch.maxBoundLength + 1);
        for (var length = 0; length < bound.length; length++)
            bound[length] = requiredLength > 0 && length != requiredLength ? 0 : 1;

        var found = this.FindBestWordBy(dictionary, function(word, value) {
            if (requiredLength > 0 && word.length != requiredLength)
                return 0;
            return value;
        }, { bound: bound });
        if (!found)
            return null;

        var sum = 0;
        for (var i = 0; i < found.cells.length; i++)
        {
            var tile = this.grid[found.cells[i].c][found.cells[i].r];
            sum += tile.joker ? 0 : this._TileValue(tile);
        }
        found.value = sum;
        return found;
    }

    // Есть ли собираемое слово, которое может дать minValue очков: его буквы одной группой — сумма номиналов × длина.
    // Слова длины L не дороже самых дорогих L плиток поля × L — длины, которым порог недостижим, не перебираются
    // (проверка идёт после каждого хода уровня с заданием на очки слова — перебор всего словаря был заметен в вебе)
    AnyWordWorth(dictionary, minValue)
    {
        var search = this.BeginWordSearch(dictionary, function() { return 0; }, { stopAt: 1 });
        return search.AnyWorth(minValue);
    }

    // Лучшее собираемое слово по оценщику scorer(word, value, index) -> вес (<= 0 — не подходит); при равных весах —
    // первое по словарю. Жадный подбор: каждая буква берёт самую дорогую свободную плитку с этой буквой,
    // недостача добирается джокерами в порядке поля. Опции — у WordSearch
    FindBestWordBy(dictionary, scorer, options)
    {
        var search = this.BeginWordSearch(dictionary, scorer, options);
        search.Step(Infinity);
        return search.Result();
    }

    // Тот же поиск по частям словаря (WordSearch.Step) — по снимку поля на момент начала
    BeginWordSearch(dictionary, scorer, options)
    {
        return new WordSearch(this, dictionary, scorer, options);
    }

    static _BitsCount(bits)
    {
        bits = bits - ((bits >>> 1) & 0x55555555);
        bits = (bits & 0x33333333) + ((bits >>> 2) & 0x33333333);
        return (((bits + (bits >>> 4)) & 0x0F0F0F0F)*0x01010101) >>> 24;
    }

    // Собираемо ли слово из букв поля (джокеры добирают дефицит)
    CanAssembleWord(word)
    {
        var letters = this._CountBoardLetters();
        var scratch = new Int32Array(WordDictionary.LetterCodesCount);
        var codes = WordDictionary.LetterCodes(word);
        return !WordBoard._LacksLetters(codes, 0, codes.length, letters.counts, scratch, letters.jokers);
    }

    // Существует ли собираемое слово словаря (опц. точной длины)
    AnyWordExists(dictionary, requiredLength)
    {
        var letters = this._CountBoardLetters();
        var scratch = new Int32Array(WordDictionary.LetterCodesCount);
        var codes = dictionary.GetCodes();
        var offsets = dictionary.GetOffsets();
        var indices = dictionary.GetIndices(requiredLength);
        for (var i = 0; i < indices.length; i++)
        {
            var w = indices[i];
            if (!WordBoard._LacksLetters(codes, offsets[w], offsets[w + 1], letters.counts, scratch, letters.jokers))
                return true;
        }
        return false;
    }

    RandomDictWord(dictionary, length)
    {
        var bucket = dictionary.GetWordsOfLength(length);
        return bucket.length == 0 ? "" : bucket[this._random.NextInt(bucket.length)];
    }

    // Дорогое слово для ремонта задачи на очки слова: максимум базы по выборке
    ExpensiveDictWord(dictionary)
    {
        var bucket = dictionary.GetWordsOfLength(7).length > 0 ? dictionary.GetWordsOfLength(7) : dictionary.GetWordsOfLength(6);
        if (bucket.length == 0)
            return "";

        var best = "";
        var bestBase = -1;
        for (var i = 0; i < 40; i++)
        {
            var word = bucket[this._random.NextInt(bucket.length)];
            var base = 0;
            for (var li = 0; li < word.length; li++)
                base += this._LetterValue(word[li]);
            if (base > bestBase)
            {
                bestBase = base;
                best = word;
            }
        }
        return best;
    }

    // Подсев недостающих для слова букв вместо случайных пригодных плиток
    PlantMissingLetters(word, repaired)
    {
        if (!word)
            return;

        var counts = {};
        for (var c = 0; c < this.config.columns; c++)
        {
            for (var r = 0; r < this.config.rows; r++)
            {
                var tile = this.grid[c][r];
                if (WordBoard.IsTileUsable(tile) && !tile.joker)
                    counts[tile.letter] = (counts[tile.letter] || 0) + 1;
            }
        }

        var need = {};
        for (var i = 0; i < word.length; i++)
            need[word[i]] = (need[word[i]] || 0) + 1;

        var letters = Object.keys(need).sort();
        for (var li = 0; li < letters.length; li++)
        {
            var letter = letters[li];
            var lack = need[letter] - (counts[letter] || 0);
            for (var k = 0; k < lack; k++)
            {
                var cell = null;
                for (var attempt = 0; attempt < 60 && !cell; attempt++)
                {
                    var candidate = { c: this._random.NextInt(this.config.columns), r: this._random.NextInt(this.config.rows) };
                    if (!WordBoard.IsTileUsable(this.grid[candidate.c][candidate.r]) || WordFallCells.Contains(repaired, candidate))
                        continue;
                    if (attempt < 40 && WordFallCells.Contains(this.easyCells, candidate))
                        continue;
                    cell = candidate;
                }
                if (!cell)
                    return;

                this.grid[cell.c][cell.r] = this._MakeTile(letter);
                repaired.push(cell);
            }
        }
    }

    DebugSetTile(cell, letter)
    {
        var chained = this.grid[cell.c][cell.r].chained;
        this.grid[cell.c][cell.r] = this._MakeTile(letter);
        this.grid[cell.c][cell.r].chained = chained;
    }

    DebugSetPowerup(cell, kind)
    {
        var tile = new WordTile();
        tile.powerup = kind;
        this.grid[cell.c][cell.r] = tile;
    }

    // Бонус на старт уровня: встаёт на случайную букву поля вместо неё — не на букву засеянного слова и не на
    // заданную уровнем. Возвращает клетку или null, если места нет
    PlaceBonus(kind)
    {
        var cells = [];
        for (var c = 0; c < this.config.columns; c++)
        {
            for (var r = 0; r < this.config.rows; r++)
            {
                var cell = { c: c, r: r };
                if (this.IsPlayable(cell) && WordBoard.IsTileUsable(this.grid[c][r]) && !this.grid[c][r].chained &&
                    !WordFallCells.Contains(this.seededCells, cell) && !WordFallCells.Contains(this._presetCells, cell))
                {
                    cells.push(cell);
                }
            }
        }
        if (cells.length == 0)
            return null;

        // слова упрощённого поля бонус не ломает, пока есть другие клетки
        var self = this;
        var apart = cells.filter(function(cell) { return !WordFallCells.Contains(self.easyCells, cell); });
        if (apart.length > 0)
            cells = apart;
        var target = cells[this._random.NextInt(cells.length)];
        var tile = new WordTile();
        tile.powerup = kind;
        this.grid[target.c][target.r] = tile;
        return target;
    }

    DebugSetStone(cell)
    {
        this.grid[cell.c][cell.r].stone = 1;
    }

    _IsVowel(letter)
    {
        return letter.length > 0 && this.config.vowels.indexOf(letter[0]) >= 0;
    }

    _RefillBag()
    {
        this._bag = [];
        for (var i = 0; i < this.config.letters.length; i++)
        {
            var def = this.config.letters[i];
            for (var k = 0; k < def.bagCount; k++)
                this._bag.push(def.letter);
        }
        for (var k = 0; k < (this.config.bagJokers || 0); k++)
            this._bag.push(WordBoard.JokerLetter);
    }

    _DrawLetter(forceVowel)
    {
        if (this._bag.length == 0)
            this._RefillBag();

        var index = this._random.NextInt(this._bag.length);
        if (forceVowel && !this._IsVowel(this._bag[index]))
        {
            var vowelIndexes = [];
            for (var i = 0; i < this._bag.length; i++)
            {
                if (this._IsVowel(this._bag[i]))
                    vowelIndexes.push(i);
            }
            if (vowelIndexes.length > 0)
                index = vowelIndexes[this._random.NextInt(vowelIndexes.length)];
        }

        var letter = this._bag[index];
        this._bag.splice(index, 1);
        // лишний джокер уходит из мешка, вместо него тянется буква
        if (letter == WordBoard.JokerLetter && (this._noJokers || this._JokersAtLimit()))
            return this._DrawLetter(forceVowel);
        return letter;
    }

    // На поле уже config.maxBoardJokers джокеров
    _JokersAtLimit()
    {
        var limit = this.config.maxBoardJokers || 0;
        if (limit <= 0)
            return false;

        var count = 0;
        for (var c = 0; c < this.grid.length; c++)
        {
            for (var r = 0; this.grid[c] && r < this.grid[c].length; r++)
                count += this.grid[c][r] && this.grid[c][r].joker ? 1 : 0;
        }
        return count >= limit;
    }

    // Анти-клин: среди заполненных соседей клетки две и более букв и ни одной гласной — нужна гласная
    _NeedVowelAt(column, row)
    {
        var filled = 0;
        var vowels = 0;
        for (var dc = -1; dc <= 1; dc++)
        {
            for (var dr = -1; dr <= 1; dr++)
            {
                if (dc == 0 && dr == 0)
                    continue;

                var cell = { c: column + dc, r: row + dr };
                if (!this.IsValidCell(cell) || !this.grid[cell.c] || !this.grid[cell.c][cell.r])
                    continue;

                var tile = this.grid[cell.c][cell.r];
                if (tile.letter.length == 0)
                    continue;

                filled++;
                if (this._IsVowel(tile.letter) || tile.joker)
                    vowels++;
            }
        }
        return filled >= 2 && vowels == 0;
    }

    _MakeTile(letter)
    {
        var tile = new WordTile();
        this._SetLetter(tile, letter);
        return tile;
    }

    // Буква с номиналом и цветом плашки; JokerLetter делает плитку джокером
    _SetLetter(tile, letter)
    {
        tile.letter = letter;
        tile.joker = letter == WordBoard.JokerLetter;
        tile.value = tile.joker ? 0 : this._LetterValue(letter);
        tile.tint = WordBoard.TintForValue(tile.value);
    }

    _LetterValue(letter)
    {
        for (var i = 0; i < this.config.letters.length; i++)
        {
            if (this.config.letters[i].letter == letter)
                return this.config.letters[i].value;
        }
        return 1;
    }

    _TileValue(tile)
    {
        return tile.joker || tile.powerup ? 0 : tile.value*(tile.doubled ? 2 : 1);
    }

    // Бонусы за слово: по config.bonusEarn — за длину (в клетке последней буквы) или за каждую группу соседних
    // букв (_PowerupsForGroup, каждый в клетке последней буквы своей части группы). Бонус встаёт на место
    // упавшей туда плитки; дыру, цепь, конверт и другой бонус он не занимает
    _EarnPowerups(cells)
    {
        var earned = [];
        if (this.config.bonusEarn != "group")
        {
            var kind = this._PowerupForLength(cells.length);
            if (kind)
                earned.push({ kind: kind, cells: [cells[cells.length - 1]] });
        }
        else
        {
            var done = new Array(cells.length).fill(false);
            for (var i = 0; i < cells.length; i++)
            {
                if (done[i])
                    continue;

                var group = WordBoard._GroupOf(cells, i);
                for (var g = 0; g < group.length; g++)
                    done[group[g]] = true;

                var parts = this._PowerupsForGroup(group.length);
                var start = 0;
                for (var p = 0; p < parts.length; p++)
                {
                    var members = group.slice(start, start + parts[p].size).map(function(index) { return cells[index]; });
                    start += parts[p].size;
                    earned.push({ kind: parts[p].kind, cells: members.reverse() });
                }
            }
        }

        var placed = [];
        for (var e = 0; e < earned.length; e++)
        {
            var at = null;
            for (var m = 0; m < earned[e].cells.length && !at; m++)
            {
                var cell = earned[e].cells[m];
                var tile = this.grid[cell.c][cell.r];
                if (!tile.hole && !tile.chained && !tile.parcel && !tile.powerup)
                    at = cell;
            }
            if (!at)
                continue;

            var bonusTile = new WordTile();
            bonusTile.powerup = earned[e].kind;
            this.grid[at.c][at.r] = bonusTile;
            placed.push({ kind: earned[e].kind, c: at.c, r: at.r });
        }
        return placed;
    }

    // Индексы клеток группы соседних букв, в которую входит клетка index, в порядке выбора
    static _GroupOf(cells, index)
    {
        var inGroup = new Array(cells.length).fill(false);
        inGroup[index] = true;
        var queue = [index];
        for (var q = 0; q < queue.length; q++)
        {
            for (var j = 0; j < cells.length; j++)
            {
                if (!inGroup[j] && Math.abs(cells[j].c - cells[queue[q]].c) <= 1 && Math.abs(cells[j].r - cells[queue[q]].r) <= 1)
                {
                    inGroup[j] = true;
                    queue.push(j);
                }
            }
        }
        var group = [];
        for (var j = 0; j < cells.length; j++)
        {
            if (inGroup[j])
                group.push(j);
        }
        return group;
    }

    // Бонусы группы из size букв: [{kind, size}]. Группа делится на части по bombGroupSize букв, остаток достаётся
    // последней: 3 — бомба, 4 — ракета, 5 — фейерверк, 6 — две бомбы, 7 — бомба и ракета, 8 — бомба и фейерверк,
    // 9 — три бомбы...
    _PowerupsForGroup(size)
    {
        var config = this.config;
        var chunk = Math.max(1, config.bombGroupSize);
        var count = Math.floor(size/chunk);
        var parts = [];
        for (var i = 0; i < count; i++)
        {
            var partSize = i < count - 1 ? chunk : size - chunk*(count - 1);
            var kind = partSize >= config.fireworksGroupSize ? "fireworks" : partSize >= config.rocketGroupSize ? "rocket" : "bomb";
            parts.push({ kind: kind, size: partSize });
        }
        return parts;
    }

    _PowerupForLength(length)
    {
        if (length >= this.config.fireworksWordLength)
            return "fireworks";
        if (length >= this.config.rocketWordLength)
            return "rocket";
        if (length >= this.config.bombWordLength)
            return "bomb";
        return "";
    }

    // Ценность клетки как цели ракеты. Сперва препятствия заданий уровня, затем клетки под конвертами (под тем, что
    // ближе к дну, — первыми), затем прочие блокеры: камень (его ломают только бонусы), ящик, цепь, лёд, снежок.
    // Выгодных клеток нет — любая буква, все равны: цель выберет случай. Буквы, которые уровень бережёт (засеянное
    // слово, буква задания), — в последнюю очередь. under — ценность клеток под конвертами (_UnderParcels)
    _RocketTargetScore(cell, under)
    {
        var tile = this.grid[cell.c][cell.r];
        var p = this._rocketPriorities;
        if (p.crates && tile.crate > 0)
            return 400 + tile.crate;
        if (p.ice && tile.ice > 0)
            return 380;
        if (p.snow && tile.snow)
            return 370;
        var parcel = under[cell.c*this.config.rows + cell.r] || 0;
        if (parcel > 0)
            return 300 + parcel;
        if (tile.stone > 0)
            return 250;
        if (tile.crate > 0)
            return 240 + tile.crate;
        if (tile.chained)
            return 230;
        if (tile.ice > 0)
            return 220;
        if (tile.snow)
            return 210;

        if (WordFallCells.Contains(p.keepCells, cell))
            return 0;
        if (p.keepLetter && tile.letter == p.keepLetter)
            return 5;
        return 10;
    }

    // Клетки под конвертами, удар ракеты по которым опускает конверт: плитки, которые ракета убирает с поля (буква
    // без брони, ящик, снежок), до цепи, держащей колонку, включая её саму. Ценность тем выше, чем меньше плиток
    // осталось под конвертом, — такой ракета доставит скорее; цепь на пути — на единицу ценнее: она держит всё над
    // собой. gone — ключи c*rows + r клеток, которые уже уходят с поля этим ходом
    _UnderParcels(gone)
    {
        var rows = this.config.rows;
        var under = {};
        for (var c = 0; c < this.config.columns; c++)
        {
            for (var r = 1; r < rows; r++)
            {
                if (!this.grid[c][r].parcel || gone[c*rows + r])
                    continue;

                var depth = 0, path = [], held = false;
                for (var below = r - 1; below >= 0; below--)
                {
                    var tile = this.grid[c][below];
                    if (tile.hole || gone[c*rows + below] || (!WordBoard.IsTileOccupied(tile) && !tile.chained))
                        continue;

                    depth++;
                    if (!held && tile.stone == 0 && tile.ice == 0)
                        path.push(below);
                    held = held || tile.chained;
                }

                var worth = Math.max(1, 20 - 2*depth);
                for (var i = 0; i < path.length; i++)
                {
                    var key = c*rows + path[i];
                    under[key] = Math.max(under[key] || 0, worth + (this.grid[c][path[i]].chained ? 1 : 0));
                }
            }
        }
        return under;
    }

    // Слово бьёт по соседям: лёд теряет слой, ящик — прочность, снежок тает
    _DamageAround(cells, skipCells, result)
    {
        var hit = [];
        for (var i = 0; i < cells.length; i++)
        {
            var cell = cells[i];
            for (var dc = -1; dc <= 1; dc++)
            {
                for (var dr = -1; dr <= 1; dr++)
                {
                    var target = { c: cell.c + dc, r: cell.r + dr };
                    if (!this.IsPlayable(target) || (dc == 0 && dr == 0) || WordFallCells.Contains(skipCells, target) ||
                        WordFallCells.Contains(hit, target))
                    {
                        continue;
                    }

                    var tile = this.grid[target.c][target.r];
                    if (tile.ice > 0)
                    {
                        tile.ice--;
                        if (tile.ice == 0)
                            result.iceBroken.push(target);
                    }
                    else if (tile.crate > 0)
                    {
                        tile.crate--;
                        if (tile.crate == 0)
                            result.crateBroken.push(target);
                        else
                            result.crateHit.push(target);
                    }
                    else if (tile.snow)
                    {
                        tile.snow = false;
                        result.snowMelted.push(target);
                    }
                    else
                        continue;

                    hit.push(target); // одно слово бьёт каждую клетку один раз
                }
            }
        }
    }

    _ActivatePowerups(cells)
    {
        var result = { extraScore: 0, destroyed: [], activated: [], iceBroken: [], crateHit: [], crateBroken: [],
                       snowMelted: [], used: [], targeted: [] };
        var destroyedKeys = WordFallCells.Copy(cells);

        // бонусы активируются буквой слова по соседству (8 клеток), бонусы-джокеры — тем, что они в слове
        var bonusCells = [];
        var wildcards = this.config.bonusUse == "wildcard";
        for (var i = 0; i < cells.length && wildcards; i++)
        {
            if (this.grid[cells[i].c][cells[i].r].powerup)
                bonusCells.push(cells[i]);
        }
        for (var i = 0; i < cells.length && !wildcards; i++)
        {
            for (var dc = -1; dc <= 1; dc++)
            {
                for (var dr = -1; dr <= 1; dr++)
                {
                    var target = { c: cells[i].c + dc, r: cells[i].r + dr };
                    if (!this.IsValidCell(target) || WordFallCells.Contains(bonusCells, target))
                        continue;

                    if (this.grid[target.c][target.r].powerup)
                        bonusCells.push(target);
                }
            }
        }

        for (var b = 0; b < bonusCells.length; b++)
        {
            var cell = bonusCells[b];
            var kind = this.grid[cell.c][cell.r].powerup;
            var use = { kind: kind, c: cell.c, r: cell.r, targets: [] };

            // бонус-плитка сгорает вместе с активацией
            if (!WordFallCells.Contains(destroyedKeys, cell))
            {
                destroyedKeys.push(cell);
                result.destroyed.push(cell);
            }

            if (kind == "bomb")
            {
                // 3×3: буквы взрываются, камни разбиваются (плитка остаётся)
                for (var dc = -1; dc <= 1; dc++)
                {
                    for (var dr = -1; dr <= 1; dr++)
                    {
                        var target = { c: cell.c + dc, r: cell.r + dr };
                        if (!this.IsValidCell(target) || WordFallCells.Contains(destroyedKeys, target))
                            continue;

                        var tile = this.grid[target.c][target.r];
                        if (this._HitObstacle(target, result))
                            continue;

                        if (!tile.letter && !tile.powerup)
                            continue;

                        result.extraScore += this._TileValue(tile);

                        if (tile.stone > 0)
                        {
                            tile.stone = 0;
                            if (!WordFallCells.Contains(result.activated, target))
                                result.activated.push(target);
                            continue;
                        }

                        if (tile.ice > 0)
                        {
                            tile.ice = 0;
                            result.iceBroken.push(target);
                        }

                        destroyedKeys.push(target);
                        result.destroyed.push(target);
                    }
                }
            }
            else if (kind == "rocket")
                this._FireRocket(cell, destroyedKeys, result, use);
            else if (kind == "fireworks")
            {
                // залп из десяти ракет
                for (var i = 0; i < 10; i++)
                    this._FireRocket(cell, destroyedKeys, result, use);
            }

            result.used.push(use);
        }

        return result;
    }

    // Ракета летит в самую выгодную клетку (_RocketTargetScore); среди равных — в случайную
    _FireRocket(from, destroyedKeys, result, use)
    {
        var rows = this.config.rows;
        // уходят с поля: сгоревшее, разбитые ящики и растаявшие снежки; уже задетое повторно не бьётся
        var gone = {}, skip = {};
        [destroyedKeys, result.crateBroken, result.snowMelted].forEach(function(list) {
            list.forEach(function(cell) { gone[cell.c*rows + cell.r] = skip[cell.c*rows + cell.r] = true; });
        });
        [result.targeted, result.activated].forEach(function(list) {
            list.forEach(function(cell) { skip[cell.c*rows + cell.r] = true; });
        });

        var candidates = [];
        for (var c = 0; c < this.config.columns; c++)
        {
            for (var r = 0; r < rows; r++)
            {
                var tile = this.grid[c][r];
                var obstacle = tile.crate > 0 || tile.snow;
                if ((!tile.letter && !obstacle) || skip[c*rows + r])
                    continue;
                candidates.push({ c: c, r: r });
            }
        }

        if (candidates.length == 0)
            return;

        var under = this._UnderParcels(gone);
        var best = -1e9;
        var top = [];
        for (var i = 0; i < candidates.length; i++)
        {
            var score = this._RocketTargetScore(candidates[i], under);
            if (score > best + 0.5)
            {
                best = score;
                top = [];
            }
            if (score >= best - 0.5)
                top.push(candidates[i]);
        }

        var target = top[this._random.NextInt(top.length)];
        var tile = this.grid[target.c][target.r];

        use.targets.push({ c: target.c, r: target.r });
        result.targeted.push(target);
        if (this._HitObstacle(target, result))
        {
            result.activated.push(target);
            return;
        }

        result.extraScore += this._TileValue(tile);

        if (tile.stone > 0)
        {
            tile.stone = 0;
            result.activated.push(target);
            return;
        }

        if (tile.ice > 0)
        {
            tile.ice = 0;
            result.iceBroken.push(target);
            result.activated.push(target);
            return;
        }

        destroyedKeys.push(target);
        result.destroyed.push(target);
    }

    // Удар бонуса по клетке-препятствию: true, если клетка поглотила удар.
    // Бонус ломает ящик целиком — доламывать его вторым ходом не читается
    _HitObstacle(cell, result)
    {
        var tile = this.grid[cell.c][cell.r];
        if (tile.hole || tile.parcel)
            return true;

        if (tile.crate > 0)
        {
            tile.crate = 0;
            result.crateBroken.push(cell);
            return true;
        }

        if (tile.snow)
        {
            tile.snow = false;
            result.snowMelted.push(cell);
            return true;
        }

        return false;
    }

    // Обвал колонок и спавн; доставленный конверт освобождает дно — обвал повторяется, ходы склеиваются
    _CollapseAndSpawn(removed, result)
    {
        for (var i = 0; i < removed.length; i++)
        {
            var cell = removed[i];
            if (!this.grid[cell.c][cell.r].hole)
                this.grid[cell.c][cell.r] = new WordTile();
        }

        for (var pass = 0; pass < 4; pass++)
        {
            var step = this._CollapseOnce();

            for (var m = 0; m < step.moved.length; m++)
            {
                var move = step.moved[m];
                var chained = false;
                for (var p = 0; p < result.moved.length; p++)
                {
                    var prev = result.moved[p];
                    if (prev.c == move.c && prev.toR == move.fromR)
                    {
                        prev.toR = move.toR;
                        chained = true;
                        break;
                    }
                }
                if (!chained)
                {
                    var spawnIndex = WordFallCells.IndexOf(result.spawned, { c: move.c, r: move.fromR });
                    if (spawnIndex >= 0)
                        result.spawned[spawnIndex] = { c: move.c, r: move.toR };
                    else
                        result.moved.push(move);
                }
            }
            for (var s = 0; s < step.spawned.length; s++)
                result.spawned.push(step.spawned[s]);

            var delivered = this._DeliverParcels();
            if (delivered.length == 0)
                break;

            for (var d = 0; d < delivered.length; d++)
                result.delivered.push(delivered[d]);
        }
    }

    // Колонки обваливаются по сегментам между цепями: цепь держит всё над собой, а пустые клетки поля буквы
    // пролетают насквозь, как в «три в ряд» с фигурными полями. Спавн — только в сегменты, над которыми цепей нет
    _CollapseOnce()
    {
        var moved = [];
        var spawned = [];
        var rows = this.config.rows;

        for (var c = 0; c < this.config.columns; c++)
        {
            var r = 0;
            while (r < rows)
            {
                if (this.grid[c][r].chained && !this.grid[c][r].hole)
                {
                    r++;
                    continue;
                }

                // клетки сегмента снизу вверх, без пустот
                var cells = [];
                var top = r;
                for (; top < rows && !(this.grid[c][top].chained && !this.grid[c][top].hole); top++)
                {
                    if (!this.grid[c][top].hole)
                        cells.push(top);
                }

                var stack = [];
                var fromRows = [];
                for (var i = 0; i < cells.length; i++)
                {
                    if (WordBoard.IsTileOccupied(this.grid[c][cells[i]]))
                    {
                        stack.push(this.grid[c][cells[i]]);
                        fromRows.push(cells[i]);
                    }
                }

                var fed = top >= rows;
                for (var i = 0; i < cells.length; i++)
                {
                    var row = cells[i];
                    if (i < stack.length)
                    {
                        this.grid[c][row] = stack[i];
                        if (fromRows[i] != row)
                            moved.push({ c: c, fromR: fromRows[i], toR: row });
                    }
                    else if (fed)
                    {
                        this.grid[c][row] = this._MakeTile(this._DrawLetter(this._NeedVowelAt(c, row)));
                        spawned.push({ c: c, r: row });
                    }
                    else
                        this.grid[c][row] = new WordTile();
                }

                r = top;
            }
        }

        // конверты и снежки уровня входят сверху вместо обычной буквы: по одному
        // на колонку, в самую верхнюю новую плитку колонки
        var topSpawnByColumn = [];
        for (var c = 0; c < this.config.columns; c++)
            topSpawnByColumn.push(-1);
        for (var i = 0; i < spawned.length; i++)
            topSpawnByColumn[spawned[i].c] = Math.max(topSpawnByColumn[spawned[i].c], spawned[i].r);

        var columns = [];
        for (var c = 0; c < this.config.columns; c++)
        {
            if (topSpawnByColumn[c] >= 0)
                columns.push(c);
        }

        while ((this._pendingParcels > 0 || this._pendingSnow > 0) && columns.length > 0)
        {
            var column = columns[this._random.NextInt(columns.length)];
            columns.splice(columns.indexOf(column), 1);
            var tile = new WordTile();
            if (this._pendingParcels > 0)
            {
                tile.parcel = true;
                this._pendingParcels--;
            }
            else
            {
                tile.snow = true;
                this._pendingSnow--;
            }
            this.grid[column][topSpawnByColumn[column]] = tile;
        }

        return { moved: moved, spawned: spawned };
    }

    // Конверт на самой нижней играбельной клетке колонки доставлен
    _DeliverParcels()
    {
        var delivered = [];
        for (var c = 0; c < this.config.columns; c++)
        {
            for (var r = 0; r < this.config.rows; r++)
            {
                var tile = this.grid[c][r];
                if (tile.hole)
                    continue;

                if (tile.parcel)
                {
                    this.grid[c][r] = new WordTile();
                    delivered.push({ c: c, r: r });
                }
                break;
            }
        }
        return delivered;
    }

    // Раскладывает буквы слова по случайным играбельным клеткам: слово собираемо,
    // но не бросается в глаза, как выложенное в линию
    // Клетки слова: сперва среди свободных от препятствий, а когда таких нет — среди любых
    // Упрощённый вариант поля: слова config.easyBoardWords, длинные первыми, на свободных буквах поля (не препятствия,
    // не буквы уровня). У слова подряд идущие adjacent букв встают одной группой соседей, остальные — поодиночке,
    // не касаясь её и друг друга. Слово длины из config.easyBoardLevelWordLengths — слово уровня такой длины, пока они
    // есть, потом из словаря. Слово, которому не нашлось места, пропускается
    _PlantEasyWords(dictionary, levelWords)
    {
        var levelLengths = this.config.easyBoardLevelWordLengths || [];
        var fromLevel = levelWords.filter(function(word) { return levelLengths.indexOf(word.length) >= 0; });

        var specs = [];
        (this.config.easyBoardWords || []).forEach(function(spec) {
            for (var i = 0; i < (spec.count || 0); i++)
                specs.push({ length: spec.length || 0, adjacent: Math.max(1, Math.min(spec.adjacent || 1, spec.length || 0)) });
        });
        specs.sort(function(a, b) { return b.length - a.length; });

        var free = [];
        for (var c = 0; c < this.config.columns; c++)
        {
            for (var r = 0; r < this.config.rows; r++)
            {
                var cell = { c: c, r: r };
                if (this.IsPlayable(cell) && WordBoard.IsTileUsable(this.grid[c][r]) && !WordFallCells.Contains(this._reservedCells, cell) &&
                    !WordFallCells.Contains(this.seededCells, cell))
                {
                    free.push(cell);
                }
            }
        }

        var used = {};
        for (var s = 0; s < specs.length; s++)
        {
            var spec = specs[s];
            free = free.filter(function(cell) { return !WordFallCells.Contains(this.easyCells, cell); }, this);
            var place = this._EasyCells(free, spec);
            var word = "";
            if (place)
            {
                var own = fromLevel.filter(function(candidate) { return candidate.length == spec.length && !used[candidate]; });
                word = own.length > 0 ? own[0] : this._EasyWord(dictionary, spec.length, used);
            }
            if (!word)
                continue;

            used[word] = true;
            var start = this._random.NextInt(spec.length - spec.adjacent + 1);
            var rest = 0;
            var cells = [];
            for (var i = 0; i < word.length; i++)
            {
                var inCore = i >= start && i < start + spec.adjacent;
                var cell = inCore ? place.core[i - start] : place.rest[rest++];
                this.grid[cell.c][cell.r] = this._MakeTile(word[i]);
                cells.push(cell);
                this.easyCells.push(cell);
            }
            this.easyWords.push({ word: word, cells: cells });
        }
    }

    // Клетки слова упрощённого поля из free: core — связная группа из spec.adjacent соседей, rest — spec.length - adjacent
    // клеток, не касающихся ни её, ни друг друга; null — не нашлось
    _EasyCells(free, spec)
    {
        if (free.length < spec.length)
            return null;

        var near = function(a, b) { return Math.abs(a.c - b.c) <= 1 && Math.abs(a.r - b.r) <= 1; };
        for (var attempt = 0; attempt < 40; attempt++)
        {
            var core = [free[this._random.NextInt(free.length)]];
            while (core.length < spec.adjacent)
            {
                var next = free.filter(function(cell) {
                    return !WordFallCells.Contains(core, cell) && core.some(function(other) { return near(other, cell); });
                });
                if (next.length == 0)
                    break;
                core.push(next[this._random.NextInt(next.length)]);
            }
            if (core.length < spec.adjacent)
                continue;

            var others = free.filter(function(cell) { return !core.some(function(other) { return near(other, cell); }); });
            if (others.length < spec.length - spec.adjacent)
                continue;

            // остальные буквы и друг друга не касаются: другой группы у слова нет
            var rest = [];
            while (rest.length < spec.length - spec.adjacent && others.length > 0)
            {
                var pick = others.splice(this._random.NextInt(others.length), 1)[0];
                rest.push(pick);
                others = others.filter(function(cell) { return !near(pick, cell); });
            }
            if (rest.length == spec.length - spec.adjacent)
                return { core: core, rest: rest };
        }
        return null;
    }

    // Знакомое обычное слово длины length, которого нет в used; "" — не нашлось
    _EasyWord(dictionary, length, used)
    {
        var indices = dictionary.GetIndices(length);
        if (length <= 0 || indices.length == 0)
            return "";

        var words = dictionary.GetAllWords();
        for (var attempt = 0; attempt < 300; attempt++)
        {
            var index = indices[this._random.NextInt(indices.length)];
            if (dictionary.IsCommon(index) && dictionary.GetFamiliarity(index) >= this.config.easyBoardFamiliarity && !used[words[index]])
                return words[index];
        }
        return "";
    }

    _SeedWord(word)
    {
        for (var i = 0; i < word.length; i++)
        {
            var cell = null;
            for (var attempt = 0; attempt < 120 && !cell; attempt++)
            {
                var candidate = { c: this._random.NextInt(this.config.columns), r: this._random.NextInt(this.config.rows) };
                if (WordFallCells.Contains(this.seededCells, candidate) || WordFallCells.Contains(this.easyCells, candidate) ||
                    !this.IsPlayable(candidate))
                    continue;
                if (attempt < 60 && WordFallCells.Contains(this._reservedCells, candidate))
                    continue;
                if (attempt >= 60 && WordFallCells.Contains(this._presetCells, candidate))
                    continue;
                cell = candidate;
            }
            if (!cell)
                return;

            this.grid[cell.c][cell.r] = this._MakeTile(word[i]);
            this.seededCells.push(cell);
        }
    }
};

// Поиск лучшего слова поля по словарю (см. WordBoard.FindBestWordBy). options.bound[длина] — во сколько раз вес
// может превзойти value: слова, которые даже так не обгонят лучшее, не оцениваются; options.special — слова, которым
// оценщик даёт вес сверх границы, они оцениваются первыми; options.stopAt — перебор заканчивается на таком весе
WordSearch = class WordSearch
{
    // Длина слова, до которой задаются границы оценщика (более длинные слова оцениваются всегда)
    static get maxBoundLength() { return 16; }

    constructor(board, dictionary, scorer, options)
    {
        var pool = [];
        for (var c = 0; c < board.config.columns; c++)
        {
            for (var r = 0; r < board.config.rows; r++)
            {
                var tile = board.grid[c][r];
                if (board.IsWordTile(tile))
                {
                    var joker = tile.joker || tile.powerup.length > 0;
                    pool.push({ cell: { c: c, r: r }, code: tile.powerup ? 0 : WordDictionary.LetterCode(tile.letter), value: board._TileValue(tile), joker: joker });
                }
            }
        }
        pool.sort(function(a, b) { return b.value - a.value; });

        var codesCount = WordDictionary.LetterCodesCount;
        var byLetter = [];
        for (var i = 0; i < codesCount; i++)
            byLetter.push([]);
        var jokers = [];
        for (var p = 0; p < pool.length; p++)
        {
            if (pool[p].joker)
                jokers.push(p);
            else
                byLetter[pool[p].code].push(p);
        }

        // номиналы плиток буквы подряд от дорогих: values[first[code] + k] — k-я плитка буквы
        this._counts = new Int32Array(codesCount);
        this._first = new Int32Array(codesCount);
        this._values = new Float64Array(pool.length);
        this._presentLo = 0;
        this._presentHi = 0;
        for (var code = 0, at = 0; code < codesCount; code++)
        {
            var tiles = byLetter[code];
            this._counts[code] = tiles.length;
            this._first[code] = at;
            for (var k = 0; k < tiles.length; k++)
                this._values[at++] = pool[tiles[k]].value;
            if (tiles.length > 0)
            {
                if (code < 32)
                    this._presentLo |= 1 << code;
                else
                    this._presentHi |= 1 << (code - 32);
            }
        }

        this._pool = pool;
        this._byLetter = byLetter;
        this._jokers = jokers;
        this._dictionary = dictionary;
        this._groupBonus = board.config.groupBonus;
        this._scorer = scorer;
        this._bound = options && options.bound ? options.bound : null;
        this._stopAt = options && options.stopAt !== undefined ? options.stopAt : Infinity;
        this._cursor = new Int32Array(codesCount);
        this._next = 0;
        this._bestIndex = -1;
        this._bestValue = -1;

        var special = options && options.special ? options.special : [];
        for (var i = 0; i < special.length && !this.IsDone(); i++)
        {
            var index = dictionary.IndexOf(special[i]);
            var value = index >= 0 ? this._Value(index) : -1;
            if (value >= 0)
                this._Consider(index, value);
        }
    }

    IsDone() { return this._next >= this._dictionary.GetWordsCount() || this._bestValue >= this._stopAt; }

    // Проверяет следующие count слов словаря; true — перебор закончен
    Step(count)
    {
        var dictionary = this._dictionary;
        var offsets = dictionary.GetOffsets();
        var total = dictionary.GetWordsCount();
        var end = Math.min(total, this._next + count);
        var bound = this._bound, maxLength = WordSearch.maxBoundLength;

        for (var w = this._next; w < end && this._bestValue < this._stopAt; w++)
        {
            var value = this._Value(w);
            if (value < 0)
                continue;

            // запас на округление: лишний раз оценить дешевле, чем пропустить лучшее
            var length = offsets[w + 1] - offsets[w];
            if (bound && this._bestIndex >= 0 && length <= maxLength && value*bound[length]*1.000001 < this._bestValue)
                continue;

            this._Consider(w, value);
        }
        this._next = this._bestValue >= this._stopAt ? total : end;
        return this.IsDone();
    }

    // Есть ли слово, которое одной группой букв (value × множитель группы из всех его букв) даёт не меньше minValue.
    // Верхняя граница слова длины L — сумма L самых дорогих плиток × тот же множитель: длины ниже порога пропускаются
    AnyWorth(minValue)
    {
        var dictionary = this._dictionary;
        var top = 0;
        for (var length = 1; length <= this._pool.length; length++)
        {
            top += this._pool[length - 1].value;
            var multiplier = WordBoard.GroupMultiplier(length, this._groupBonus);
            if (top*multiplier < minValue)
                continue;

            var indices = dictionary.GetIndices(length);
            for (var i = 0; i < indices.length; i++)
            {
                var value = this._Value(indices[i]);
                if (value >= 0 && value*multiplier >= minValue)
                    return true;
            }
        }
        return false;
    }

    // {word, cells} лучшего слова или null; перебор должен быть закончен
    Result()
    {
        if (this._bestIndex < 0)
            return null;

        var codes = this._dictionary.GetCodes(), offsets = this._dictionary.GetOffsets();
        var cursor = new Int32Array(WordDictionary.LetterCodesCount);
        var cells = [];
        var nextJoker = 0;
        for (var i = offsets[this._bestIndex]; i < offsets[this._bestIndex + 1]; i++)
        {
            var code = codes[i];
            var index = cursor[code] < this._counts[code] ? this._byLetter[code][cursor[code]] : this._jokers[nextJoker++];
            cursor[code]++;
            cells.push({ c: this._pool[index].cell.c, r: this._pool[index].cell.r });
        }
        return { word: this._dictionary.GetAllWords()[this._bestIndex], cells: cells };
    }

    // value слова w (сумма номиналов его плиток) или -1, если букв поля не хватает
    _Value(w)
    {
        var masks = this._dictionary.GetLetterMasks();
        var jokers = this._jokers.length;
        var missingLo = masks.lo[w] & ~this._presentLo, missingHi = masks.hi[w] & ~this._presentHi;
        if ((missingLo | missingHi) != 0 && (jokers == 0 || WordBoard._BitsCount(missingLo) + WordBoard._BitsCount(missingHi) > jokers))
            return -1;

        var codes = this._dictionary.GetCodes(), offsets = this._dictionary.GetOffsets();
        var counts = this._counts, first = this._first, values = this._values, cursor = this._cursor;
        var start = offsets[w], end = offsets[w + 1];
        var sum = 0, deficit = 0, i = start;
        for (; i < end; i++)
        {
            var code = codes[i], k = cursor[code];
            if (k < counts[code])
                sum += values[first[code] + k];
            else if (++deficit > jokers)
                break;
            cursor[code] = k + 1;
        }
        for (var j = start; j < i; j++)
            cursor[codes[j]] = 0;
        if (deficit > jokers)
            return -1;
        return sum;
    }

    _Consider(w, value)
    {
        var weight = this._scorer(this._dictionary.GetAllWords()[w], value, w);
        if (weight > 0 && (weight > this._bestValue || (weight == this._bestValue && w < this._bestIndex)))
        {
            this._bestValue = weight;
            this._bestIndex = w;
        }
    }
};
