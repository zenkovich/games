globalThis.WordFallGame = globalThis.WordFallGame || {};

// Вьюха игрового поля: плитки (буквы, лёд, пауэрапы, выделение), клики,
// анимация падения, партикловые вспышки. Данные — в сервисе WordFallGame.service.
// Подложка повторяет форму уровня: у живой клетки фон Back_c_r из четырёх четвертей с рамкой
// на внешних сторонах, дыры не рисуются.
// Координаты локальные: центр секции Board = (0,0)

WordFallBoardView = class WordFallBoardView extends o2.Component
{
    get _svc() { return WordFallGame.service; }
    get _vfx() { return WordFallGame.vfx || null; }

    constructor()
    {
        super();
        // падение считает модель WordBoardMotion в сервисе — вью только
        // отображает офсеты и видимость плиток
        this.cellSize = 96;     // шаг сетки — источник раскладки плиток
        this.cellSizeX = 0;     // шаг по горизонтали, если отличается (0 — как cellSize)
        this.tileSize = 88;     // размер плитки в ячейке
        this.boardCenterX = 0;  // центр секции Board в экранных координатах
        this.boardCenterY = -121;
        this.tileAspect = 1;    // высота плитки к ширине (у спрайта с тенью — больше 1)
        this.tintSprites = [];  // картинки плашек по цвету плитки (tint); пусто — плашка прототипа
        this.doubledSprite = ""; // плашка удвоенной буквы

        // «дыхание» бонуса на поле: плитка качает масштаб, аура — прозрачность,
        // сверху редкие искры по очереди на каждый бонус
        this.bonusPulseSpeed = 3.2;
        this.bonusPulseScale = 0.07;
        this.bonusGlowMin = 0.30;
        this.bonusGlowMax = 0.85;
        this.bonusSparkleInterval = 0.7;
        this.bonusChargeScale = 0.35; // раздувание бонуса перед срабатыванием
        this.shakeFrequency = 46;    // частота колебаний тряски поля

        // решафл: плитки поднимаются копиями-флаерами (прототип с клипом flight по своей траектории, буква и плашка
        // меняются в воздухе) и встают на поле, когда клип доиграл
        this.reshuffleLetter = new o2.AssetRefActorAsset();
        this.reshuffleFlight = 0.86;     // длина клипа flight прототипа: тогда плитка встаёт на клетку
        this.reshuffleSpread = 0.25;     // разброс стартов плиток, с
        this.reshuffleSpeedSpread = 0.15; // разброс скорости клипа у плиток: ±15% — садятся вразнобой
        this.reshuffleWarmPerFrame = 6;  // флаеров создаётся за кадр, пока открыто подтверждение
        this.reshuffleDepth = 60;        // глубина отрисовки первого флаера, следующие чуть выше

        // свет выбранных букв по размеру группы соседей (1, 2, ... 6 и больше): материал слоя glow плитки и слота
        // лотка (шейдер TileGlow) и цвет цифры очков; часы шейдера (u_time) идут заново каждые glowClockWrap секунд
        this.glowMaterial1 = new o2.AssetRefMaterialAsset();
        this.glowMaterial2 = new o2.AssetRefMaterialAsset();
        this.glowMaterial3 = new o2.AssetRefMaterialAsset();
        this.glowMaterial4 = new o2.AssetRefMaterialAsset();
        this.glowMaterial5 = new o2.AssetRefMaterialAsset();
        this.glowMaterial6 = new o2.AssetRefMaterialAsset();
        this.glowDigitColors = [new Color4(255, 214, 70, 255), new Color4(255, 150, 50, 255), new Color4(110, 200, 255, 255),
                                new Color4(110, 230, 120, 255), new Color4(90, 235, 205, 255), new Color4(255, 130, 225, 255)];
        this.glowClockWrap = 60;
        this.glowChangeTime = 0.6; // длина клипа состояния glowChange плитки и слота: после него погасший свет выключается

        this._tiles = null;
        this._collapsing = false; // модель анимирует обвал — рисуем офсеты
        this._hintQueue = [];   // клетки подсказки, выбираются по одной
        this._hintTimer = 0;
        this._pendingCollapse = null; // обвал ждёт окончания подтверждения слова
        this._lastRevision = -1;
        this._columns = 7;
        this._rows = 8;
        this._bonusCells = [];      // [{c, r, kind}] — пересобирается в SyncBoard
        this._bonusKindCount = {};  // сколько бонусов каждого вида сейчас на поле
        this._bonusTime = 0;
        this._bonusSparkleTimer = 0;
        this._bonusSparkleIndex = 0;
        this._chargeCell = null;    // бонус, который сейчас разгорается — пульс его не трогает
        this._shakeOffset = { x: 0, y: 0 };
        this._shakeTime = 0;
        this._shakeDuration = 1;
        this._shakeStrength = 0;
        this._backs = null;
        this._backShape = null; // форма поля, по которой разложена подложка
        this._kicks = [];       // толчки плиток: { c, r, dx, dy, dur, t }
        this._kickOffsets = {}; // "c,r" -> смещение от толчков в этом кадре
        this._flyers = [];      // пул флаеров решафла
        this._flyersWanted = 0;
        this._flights = [];     // идущие перелёты решафла: { flyer, c, r, start, started }
        this._flightTime = 0;
        this._glowClocks = [];  // параметры u_time материалов света
        this._glowPitched = false; // шаг клеток отдан материалам света (u_pitchX, u_pitchY) — шейдер сшивает соседей
        this._glowTime = 0;
        this._glowing = false;  // есть выбранные буквы — часы света идут
        this._glowFades = [];   // погасающий свет снятых букв: { view, at } — слой glowPrev выключается после клипа
        this._time = 0;
    }

    OnStart()
    {
        globalThis.WordFallViews = globalThis.WordFallViews || {};
        WordFallViews.board = this;


        this._columns = this._svc.GetColumns();
        this._rows = this._svc.GetRows();

        var self = this;
        this._tiles = [];
        for (var c = 0; c < this._columns; c++)
        {
            this._tiles[c] = [];
            for (var r = 0; r < this._rows; r++)
            {
                var btn = this._actor.GetChild("Tile_" + c + "_" + r);
                var glowLayer = btn.GetLayer("bonusGlow"); // старый экран без бонусных слоёв не должен ронять поле
                this._tiles[c][r] = {
                    btn: btn,
                    back: btn.GetLayer("back"),
                    letter: btn.GetLayer("letter").drawable,
                    points: btn.GetLayer("points").drawable,
                    sel: btn.GetLayer("sel"),
                    ice: btn.GetLayer("ice"),
                    stone: btn.GetLayer("stone"),
                    bomb: btn.GetLayer("bomb"),
                    rocket: btn.GetLayer("rocket"),
                    fireworks: btn.GetLayer("fireworks"),
                    wildcard: btn.GetLayer("wildcard"),
                    bonusPlate: btn.GetLayer("bonusPlate"),
                    bonusGlow: glowLayer,
                    bonusGlowDraw: glowLayer ? glowLayer.drawable : null,
                    crate: btn.GetLayer("crate"),
                    crateHit: btn.GetLayer("crateHit"),
                    chain: btn.GetLayer("chain"),
                    snow: btn.GetLayer("snow"),
                    parcel: btn.GetLayer("parcel"),
                    glow: btn.GetLayer("glow"),
                    glowPrev: btn.GetLayer("glowPrev"),
                    glowFlash: btn.GetLayer("glowFlash"),
                    glowTier: 0,
                    glowMask: 0,
                    pointsMultiplier: 0,
                    tint: -1
                };

                WordFallBoardView.MarkBounceLayer(this._tiles[c][r].glowFlash);

                (function(cc, rr) {
                    self._tiles[cc][rr].btn.onClick = function() { self.OnTileClick(cc, rr); };
                })(c, r);
            }
        }

        this._backs = [];
        for (var c = 0; c < this._columns; c++)
        {
            this._backs[c] = [];
            for (var r = 0; r < this._rows; r++)
            {
                var back = this._actor.GetChild("Back_" + c + "_" + r);
                this._backs[c][r] = back ? { widget: back, quarters: WordFallBoardView.backQuarters.map(function(q) { return back.GetLayer(q.name); }) } : null;
            }
        }

        for (var tier = 1; tier <= WordFallBoardView.glowTiers; tier++)
        {
            var material = this.GlowMaterial(tier);
            var clock = material.IsValid() ? material.Get().GetShaderParam("u_time") : null;
            if (clock)
                this._glowClocks.push({ material: material.Get(), clock: clock, pitchX: material.Get().GetShaderParam("u_pitchX"),
                                        pitchY: material.Get().GetShaderParam("u_pitchY") });
        }

        this._LayoutTiles();
        this.SyncBoard();
    }

    static get glowTiers() { return 6; }

    // Соседи клетки в выборе — биты маски шейдера TileGlow: слева, справа, снизу, сверху, затем углы
    static get glowNeighbours()
    {
        return [{ dc: -1, dr: 0 }, { dc: 1, dr: 0 }, { dc: 0, dr: -1 }, { dc: 0, dr: 1 },
                { dc: -1, dr: -1 }, { dc: 1, dr: -1 }, { dc: -1, dr: 1 }, { dc: 1, dr: 1 }];
    }

    // Уровень света группы из group соседних выбранных букв: 1..glowTiers
    GlowTier(group) { return Math.min(Math.max(group, 1), WordFallBoardView.glowTiers); }
    GlowMaterial(tier) { return this["glowMaterial" + tier]; }
    GlowDigitColor(tier) { return this.glowDigitColors[Math.min(tier, this.glowDigitColors.length) - 1]; }

    // Свет плитки или слота: group — размер группы буквы (0 — не выбрана); mask — выбранные соседи на поле (у слота лотка 0: контур
    // свой), с ними плашка сливается в одну фигуру с общим контуром. Смена света (уровень или фигура группы) идёт
    // клипом состояния glowChange виджета: прежний свет (слой glowPrev) гаснет, новый (glow) разгорается; когда группа
    // выросла, её обводка ещё и пружинит (слой glowFlash — баунс, см. MarkBounceLayer)
    PaintGlow(view, group, mask)
    {
        if (!view.glow)
            return;
        var tier = group > 0 ? this.GlowTier(group) : 0;
        mask = mask || 0;
        var fromTier = view.glowTier > 0 ? view.glowTier : 0;
        if (fromTier == tier && (tier == 0 || view.glowMask === mask))
            return;

        var fromMask = view.glowMask || 0;
        var rise = group > (view.glowGroup || 0);
        view.glowTier = tier;
        view.glowMask = mask;
        view.glowGroup = group;
        view.glow.SetEnabled(tier > 0);
        if (view.glowFlash)
            view.glowFlash.SetEnabled(tier > 0 && rise);
        if (view.glowPrev)
            view.glowPrev.SetEnabled(fromTier > 0);
        if (tier > 0)
        {
            this._PitchGlow(view);
            this._DressGlow(view.glow, tier, mask);
            this._DressGlow(view.glowFlash, tier, mask);
        }
        else if (view.glowPrev)
            this._glowFades.push({ view: view, at: this._time + this.glowChangeTime });
        if (fromTier > 0)
            this._DressGlow(view.glowPrev, fromTier, fromMask);
        var widget = view.btn || view.widget;
        widget.SetStateForcible("glowChange", false);
        widget.SetState("glowChange", true);
    }

    // Слой баунса: прямоугольник его текстуры сдвинут на свою ширину (u от 1 до 2) — так шейдер отличает его от света
    // (белая текстура слоя не в атласе и не читается). Вызывается один раз для слоя glowFlash плитки и слота
    static MarkBounceLayer(layer)
    {
        if (!layer)
            return;
        var rect = layer.drawable.textureSrcRect;
        if (rect.left == 0)
            layer.drawable.textureSrcRect = new Rect(rect.right, rect.bottom, rect.right*2, rect.top);
    }

    // Свет снятых букв догорел в клипе — его слой больше не рисуется
    _UpdateGlowFades()
    {
        if (this._glowFades.length == 0)
            return;
        var left = [];
        for (var i = 0; i < this._glowFades.length; i++)
        {
            var fade = this._glowFades[i];
            if (fade.at > this._time)
                left.push(fade);
            else if (fade.view.glowTier == 0)
                fade.view.glowPrev.SetEnabled(false);
        }
        this._glowFades = left;
    }

    // Материал уровня и цвета углов спрайта света — шейдеру: красный и зелёный — точка в квадрате, синий — маска соседей
    _DressGlow(layer, tier, mask)
    {
        if (!layer)
            return;
        var drawable = layer.drawable;
        drawable.material = this.GlowMaterial(tier);
        drawable.leftBottomColor = new Color4(0, 0, mask, 255);
        drawable.rightBottomColor = new Color4(255, 0, mask, 255);
        drawable.leftTopColor = new Color4(0, 255, mask, 255);
        drawable.rightTopColor = new Color4(255, 255, mask, 255);
        drawable.color = new Color4(255, 255, 255, 255); // цвета углов сами меш спрайта не перестраивают
    }

    // Шаг клеток поля в долях квадрата света (он больше плашки на поля ореола — раскладка слоя glow в прототипе)
    _PitchGlow(view)
    {
        var glow = view.glow.drawable.rect, back = view.back.drawable.rect;
        var plate = back.right - back.left;
        if (this._glowPitched || plate <= 0)
            return;
        this._glowPitched = true;
        var grow = (glow.right - glow.left)/plate;
        for (var i = 0; i < this._glowClocks.length; i++)
        {
            var material = this._glowClocks[i];
            if (material.pitchX && material.pitchY)
            {
                material.pitchX.SetValue((this.cellSizeX || this.cellSize)/(this.tileSize*grow));
                material.pitchY.SetValue(this.cellSize/(this.tileSize*this.tileAspect*grow));
                material.material.InvalidateHash();
            }
        }
    }

    _UpdateGlowClock(dt)
    {
        // свет есть, пока выбраны буквы (на поле и в лотке) и пока гаснет свет снятых
        if (!this._glowing && this._glowFades.length == 0)
            return;
        this._glowTime = (this._glowTime + dt) % this.glowClockWrap;
        for (var i = 0; i < this._glowClocks.length; i++)
        {
            this._glowClocks[i].clock.SetValue(this._glowTime);
            this._glowClocks[i].material.InvalidateHash();
        }
    }

    // Четверти фона клетки: угол и сторона его соседей (y вверх)
    static get backQuarters()
    {
        return [{ name: "tl", dx: -1, dy: 1 }, { name: "tr", dx: 1, dy: 1 }, { name: "bl", dx: -1, dy: -1 }, { name: "br", dx: 1, dy: -1 }];
    }

    // Кусок четверти — по тому, какие соседи её угла есть на поле: боковой (h), верхний или нижний (v),
    // диагональный (d); o — ни одного
    static BackKind(inside, c, r, dx, dy)
    {
        var kind = (inside(c + dx, r) ? "h" : "") + (inside(c, r + dy) ? "v" : "") + (inside(c + dx, r + dy) ? "d" : "");
        return kind || "o";
    }

    // Подложка по форме поля перекладывается, только когда форма сменилась
    _SyncBacking()
    {
        if (!this._backs)
            return;
        var holes = [];
        for (var c = 0; c < this._columns; c++)
            for (var r = 0; r < this._rows; r++)
                holes.push(this._svc.GetTile(c, r).hole ? 1 : 0);
        var shape = holes.join("");
        if (shape == this._backShape)
            return;
        this._backShape = shape;

        var self = this;
        var inside = function(c, r) {
            return c >= 0 && c < self._columns && r >= 0 && r < self._rows && !holes[c*self._rows + r];
        };
        var quarters = WordFallBoardView.backQuarters;
        for (var c = 0; c < this._columns; c++)
        {
            for (var r = 0; r < this._rows; r++)
            {
                var back = this._backs[c][r];
                if (!back)
                    continue;
                back.widget.SetEnabled(inside(c, r));
                if (!inside(c, r))
                    continue;
                for (var i = 0; i < quarters.length; i++)
                {
                    var q = quarters[i];
                    var piece = back.quarters[i].drawable;
                    var image = "WordFall/ScreenUI/board_" + q.name + "_" + WordFallBoardView.BackKind(inside, c, r, q.dx, q.dy) + ".png";
                    if (piece.imageName == image)
                        continue;
                    var rect = piece.rect;
                    piece.imageName = image;
                    piece.rect = rect;
                }
            }
        }
    }

    // Раскладывает сетку плиток по полям cellSize/tileSize — параметры редактируются
    // в прототипе экрана, вьюха применяет их на старте
    _LayoutTiles()
    {
        for (var c = 0; c < this._columns; c++)
        {
            for (var r = 0; r < this._rows; r++)
                this._SetTileRect(c, r, 0);
        }
    }

    // Центр плитки в локальных координатах секции Board
    TileLocalPos(c, r)
    {
        return new Vec2((c - 3)*(this.cellSizeX || this.cellSize), (r - 3.5)*this.cellSize);
    }

    // Центр плитки в экранных координатах (для флаеров и VFX)
    TileWorldPos(c, r)
    {
        var local = this.TileLocalPos(c, r);
        return new Vec2(local.x + this.boardCenterX, local.y + this.boardCenterY);
    }

    OnTileClick(c, r)
    {
        var svc = this._svc;
        if (svc.GetGameState() != "playing")
            return;

        // режим прицела бустера перехватывает клик
        var boosters = WordFallViews.boosters;
        if (boosters && boosters.HasAimMode())
        {
            var mode = boosters.ConsumeAimMode();
            var result = null;
            if (mode == "hammer")
            {
                result = svc.UseHammer(c, r);
                if (result.ok)
                    this.PlayMoveResult(result);
            }
            else if (mode == "joker")
                svc.UseJoker(c, r);
            return;
        }

        var action = svc.ToggleSelect(c, r);
        if (action == "added")
        {
            var wordPanel = WordFallViews.wordPanel;
            if (wordPanel)
            {
                var index = svc.GetSelection().length - 1;
                wordPanel.OnLetterPicked(c, r, index, this.TileWorldPos(c, r));
            }

        }
    }

    // Прячет плитку немедленно (взрыв бонуса до обвала); SyncBoard вернёт её
    HideTileVisual(c, r)
    {
        this._tiles[c][r].btn.SetEnabled(false);
    }

    // Принятое слово: свет его плиток уходит сразу, не догорая на упавших на их место буквах
    DropGlow(c, r)
    {
        var view = this._tiles[c][r];
        view.glowTier = 0;
        view.glowGroup = 0;
        [view.glow, view.glowPrev, view.glowFlash].forEach(function(layer) {
            if (layer)
                layer.SetEnabled(false);
        });
    }

    // Разгорание бонуса перед срабатыванием: k 0..1 — плитка раздувается, аура белеет
    SetBonusCharge(c, r, k)
    {
        this._chargeCell = k > 0 ? { c: c, r: r } : null;

        var view = this._tiles[c][r];
        if (!view.btn.IsEnabled())
            return;

        var offset = this._collapsing ? this._svc.GetTileFallOffset(c, r)*this.cellSize : 0;
        this._SetTileRect(c, r, offset, 1 + this.bonusChargeScale*k);
        if (view.bonusGlowDraw)
            view.bonusGlowDraw.SetTransparency(Math.min(1, this.bonusGlowMin + k));
    }

    // Тряска поля от взрыва: затухающие колебания всей раскладки плиток
    Shake(strength, duration)
    {
        this._shakeStrength = strength;
        this._shakeDuration = duration;
        this._shakeTime = duration;
    }

    _UpdateShake(dt)
    {
        if (this._shakeTime <= 0)
            return;

        this._shakeTime -= dt;
        var k = Math.max(0, this._shakeTime/this._shakeDuration);
        var amp = this._shakeStrength*k*k;
        var phase = (this._shakeDuration - this._shakeTime)*this.shakeFrequency;
        this._shakeOffset = k > 0 ? { x: Math.sin(phase)*amp, y: Math.cos(phase*0.8)*amp*0.5 }
                                  : { x: 0, y: 0 };

        if (this._collapsing)
            this._ApplyCollapseView();
        else
            this._LayoutTiles();
    }

    // Толчок плитки: отскок на (dx, dy) и обратно затухающей пружиной через delay секунд
    Kick(c, r, dx, dy, duration, delay)
    {
        this._kicks.push({ c: c, r: r, dx: dx, dy: dy, dur: duration, t: -(delay || 0) });
    }

    // Рябь от точки: плитки вокруг отталкиваются по очереди — ближние раньше и сильнее
    Ripple(x, y, radius, amplitude, speed)
    {
        for (var c = 0; c < this._columns; c++)
        {
            for (var r = 0; r < this._rows; r++)
            {
                var p = this.TileWorldPos(c, r);
                var dx = p.x - x, dy = p.y - y;
                var d = Math.sqrt(dx*dx + dy*dy);
                if (d < 1 || d > radius)
                    continue;
                var amp = amplitude*(1 - d/radius);
                this.Kick(c, r, dx/d*amp, dy/d*amp, 0.5, d/speed);
            }
        }
    }

    _UpdateKicks(dt)
    {
        if (this._kicks.length == 0)
            return;

        var touched = this._kickOffsets;
        var offsets = {};
        var alive = [];
        for (var i = 0; i < this._kicks.length; i++)
        {
            var kick = this._kicks[i];
            kick.t += dt;
            var key = kick.c + "," + kick.r;
            touched[key] = touched[key] || { x: 0, y: 0 };
            if (kick.t >= kick.dur)
                continue;
            alive.push(kick);
            if (kick.t < 0)
                continue;
            var u = kick.t/kick.dur;
            var k = Math.sin(u*Math.PI*2.2)*Math.pow(1 - u, 1.5);
            var o = offsets[key] || (offsets[key] = { x: 0, y: 0 });
            o.x += kick.dx*k;
            o.y += kick.dy*k;
        }
        this._kicks = alive;
        this._kickOffsets = offsets;

        for (var key in touched)
        {
            var parts = key.split(",");
            var c = parseInt(parts[0]), r = parseInt(parts[1]);
            var offset = this._collapsing ? this._svc.GetTileFallOffset(c, r)*this.cellSize : 0;
            this._SetTileRect(c, r, offset);
        }
    }

    // Подсказка: выбирает клетки по одной, буквы штатно улетают в лоток
    SelectAnimated(cells)
    {
        this._hintQueue = cells.slice();
        this._hintTimer = 0;
    }

    // Подсказка ещё набирает своё слово
    IsSelecting() { return this._hintQueue.length > 0; }

    // Плитки решафла ещё в полёте
    IsReshuffling() { return this._flights.length > 0; }

    // Подтверждение решафла на экране: флаеры на каждую клетку создаются заранее, по нескольку за кадр
    PrepareReshuffle()
    {
        this._flyersWanted = this._columns*this._rows;
    }

    // Решафл: сервис меняет поле, плитки снимаются со старых клеток флаерами с прежними буквами; клип флаера
    // поднимает плитку над тенью, несёт к соседу, с которым она поменялась местами (или оставляет на своей клетке),
    // меняет в воздухе букву и впечатывает плитку в клетку; плитка поля встаёт, когда клип доиграл.
    // false — бустер не сработал
    Reshuffle()
    {
        var faces = [];
        for (var c = 0; c < this._columns; c++)
        {
            faces[c] = [];
            for (var r = 0; r < this._rows; r++)
                faces[c][r] = this._TileFace(c, r);
        }

        var flights = this._svc.UseReshuffle();
        if (!flights)
            return false;

        this._lastRevision = this._svc.GetRevision();
        this.SyncBoard();
        this.SyncSelection();

        this._flightTime = 0;
        for (var i = 0; i < flights.length; i++)
        {
            var flight = flights[i];
            var flyer = this._Flyer(i);
            if (!flyer)
                break; // без прототипа флаера плитки просто встают на места

            this._DressFlyer(flyer, faces[flight.fromC][flight.fromR], this._TileFace(flight.toC, flight.toR));
            var from = this._FlyerPos(flight.fromC, flight.fromR);
            var to = this._FlyerPos(flight.toC, flight.toR);
            this._StopFlyer(flyer);
            flyer.trajectory.SetPoints(from.x, from.y, to.x, to.y);
            flyer.trajectory.SetPosition(0);
            flyer.widget.SetEnabled(true);
            var start = Math.random()*this.reshuffleSpread;
            var speed = 1 + (Math.random()*2 - 1)*this.reshuffleSpeedSpread;
            this._flights.push({ flyer: flyer, c: flight.toC, r: flight.toR, start: start, speed: speed,
                                 end: start + this.reshuffleFlight/speed, started: false });
        }
        this._HideFlying();
        return true;
    }

    // Центр клетки для флаера: дети-акторы поля отсчитываются от его точки поворота, а не от центра, как плитки
    _FlyerPos(c, r)
    {
        var transform = this._actor.GetTransform();
        var size = transform.GetSize2D(), pivot = transform.GetSizePivot();
        var local = this.TileLocalPos(c, r);
        return new Vec2(local.x + size.x*0.5 - pivot.x, local.y + size.y*0.5 - pivot.y);
    }

    // Что показывает клетка: буква, номинал, их цвета и плашка
    _TileFace(c, r)
    {
        var view = this._tiles[c][r];
        return { letter: view.letter.text, letterColor: view.letter.color, points: view.points.text,
                 pointsColor: view.points.color, image: view.back.drawable.imageName };
    }

    _Flyer(index)
    {
        while (this._flyers.length <= index)
        {
            if (!this._MakeFlyer())
                return null;
        }
        return this._flyers[index];
    }

    _MakeFlyer()
    {
        if (!this.reshuffleLetter.IsValid())
            return null;
        var root = this.reshuffleLetter.Get().Instantiate();
        if (!root)
            return null;

        this._actor.AddChild(root);
        root.SetEnabled(false);
        // тень, подложка и буквы флаера — виджеты с неизменной раскладкой под акторами, которые их двигают (трансформ
        // актора не округляется до целых единиц, как раскладка виджета); растёт при подъёме только подложка — растровый
        // текст при масштабе перерисовывается на порогах плотности; равные глубины сортируются как попало
        var depth = this.reshuffleDepth + this._flyers.length*0.01;
        var plate = root.GetChild("Lift/Plate"), face = root.GetChild("Lift/Face");
        root.GetChild("Shadow").SetDrawingDepth(depth);
        plate.SetDrawingDepth(depth + 0.003);
        face.SetDrawingDepth(depth + 0.006);
        var half = this.tileSize*0.5;
        [plate, face].forEach(function(widget) {
            var layout = widget.GetLayout();
            layout.SetOffsetMin(new Vec2(-half, -half*this.tileAspect));
            layout.SetOffsetMax(new Vec2(half, half*this.tileAspect));
        }, this);

        var flyer = {
            widget: root,
            back: plate.GetLayer("back").drawable,
            newBack: plate.GetLayer("newBack") ? plate.GetLayer("newBack").drawable : null, // плашка нового номинала
            letter: face.GetLayer("letter").drawable,
            points: face.GetLayer("points").drawable,
            newLetter: face.GetLayer("newLetter").drawable,
            newPoints: face.GetLayer("newPoints").drawable,
            trajectory: root.GetComponent("o2::FlightTrajectoryComponent"),
            anim: root.GetComponent("o2::AnimationComponent")
        };
        this._flyers.push(flyer);
        return flyer;
    }

    _DressFlyer(flyer, from, to)
    {
        // загрузка картинки сбрасывает размер спрайта к её собственному — прямоугольник слоя возвращаем
        var rect = flyer.back.rect;
        flyer.back.imageName = from.image;
        flyer.back.rect = rect;
        if (flyer.newBack)
        {
            rect = flyer.newBack.rect;
            flyer.newBack.imageName = to.image;
            flyer.newBack.rect = rect;
        }
        flyer.letter.text = from.letter;
        flyer.letter.color = from.letterColor;
        flyer.points.text = from.points;
        flyer.points.color = from.pointsColor;
        flyer.newLetter.text = to.letter;
        flyer.newLetter.color = to.letterColor;
        flyer.newPoints.text = to.points;
        flyer.newPoints.color = to.pointsColor;
    }

    // Стейт полёта глушится весом: остановленный, он каждый кадр пишет последние значения треков, а с нулевым
    // весом микшер возвращает слоям и трансформу исходные значения прототипа
    _StopFlyer(flyer)
    {
        flyer.anim.Stop("flight");
        var state = flyer.anim.GetState("flight");
        if (state)
            state.SetWeight(0);
    }

    _StartFlyer(flyer, speed)
    {
        var state = flyer.anim.GetState("flight");
        if (state)
        {
            state.SetWeight(1);
            state.SetSpeed(speed);
        }
        flyer.anim.RewindAndPlay("flight");
    }

    _Land(flight)
    {
        this._StopFlyer(flight.flyer);
        flight.flyer.widget.SetEnabled(false);
        var view = this._tiles[flight.c][flight.r];
        view.btn.SetEnabled(view.visible !== false);
    }

    // Клетки, куда плитки ещё летят, пустые до прилёта
    _HideFlying()
    {
        for (var i = 0; i < this._flights.length; i++)
            this._tiles[this._flights[i].c][this._flights[i].r].btn.SetEnabled(false);
    }

    _FinishReshuffle()
    {
        for (var i = 0; i < this._flights.length; i++)
            this._Land(this._flights[i]);
        this._flights = [];
    }

    _UpdateReshuffle(dt)
    {
        if (this._flights.length == 0)
        {
            for (var made = 0; this._flyers.length < this._flyersWanted && made < this.reshuffleWarmPerFrame; made++)
            {
                if (!this._MakeFlyer())
                    this._flyersWanted = 0;
            }
            return;
        }

        this._flightTime += dt;
        var flying = [];
        for (var i = 0; i < this._flights.length; i++)
        {
            var flight = this._flights[i];
            if (!flight.started && this._flightTime >= flight.start)
            {
                flight.started = true;
                this._StartFlyer(flight.flyer, flight.speed);
            }
            if (this._flightTime >= flight.end)
                this._Land(flight);
            else
                flying.push(flight);
        }
        this._flights = flying;
    }

    OnDisabled() { this._FinishReshuffle(); }

    // Буква и номинал, которые клетка показывает сейчас (до синка после хода)
    TileInfo(c, r)
    {
        var view = this._tiles[c][r];
        var value = parseInt(view.points.text);
        return { letter: view.letter.text, value: isNaN(value) ? 0 : value, image: view.back.drawable.imageName };
    }

    // Мгновенные анимации результата (молоток)
    PlayMoveResult(result)
    {
        this._BeginCollapseView();

        for (var i = 0; i < result.burned.length; i++)
        {
            var pos = this.TileWorldPos(result.burned[i].c, result.burned[i].r);
            if (this._vfx)
                this._vfx.PlayBurn(pos.x, pos.y);
        }
        this._PlayObstacleFx(result);
    }

    // Эффекты препятствий по результату хода: ящики, снежки, конверты
    _PlayObstacleFx(result)
    {
        if (!this._vfx)
            return;

        var self = this;
        var play = function(cells, fn) {
            if (!cells)
                return;
            for (var i = 0; i < cells.length; i++)
            {
                var pos = self.TileWorldPos(cells[i].c, cells[i].r);
                fn(pos.x, pos.y);
            }
        };
        play(result.crateHit, function(x, y) { self._vfx.PlayCrateHit(x, y); });
        play(result.crateBroken, function(x, y) { self._vfx.PlayCrateBreak(x, y); });
        play(result.snowMelted, function(x, y) { self._vfx.PlaySnowMelt(x, y); });
        play(result.delivered, function(x, y) { self._vfx.PlayDelivered(x, y); });
    }

    // Принятое слово: буквы остаются на месте до конца подтверждения,
    // обвал произойдёт по вызову ApplyPendingCollapse от секвенсора
    HoldCollapse(result)
    {
        this._pendingCollapse = { moved: result.moved, spawned: result.spawned,
                                  destroyed: result.destroyed, activated: result.activated,
                                  iceBroken: result.iceBroken, crateHit: result.crateHit,
                                  crateBroken: result.crateBroken, snowMelted: result.snowMelted,
                                  delivered: result.delivered };
    }

    ApplyPendingCollapse()
    {
        if (!this._pendingCollapse)
            return;

        var collapse = this._pendingCollapse;
        this._pendingCollapse = null;

        if (this._vfx)
        {
            // искрят только реально задетые: снятая броня и сколотый лёд;
            // буквы слова уже улетели в лоток — на их клетках эффектов нет
            for (var i = 0; i < collapse.activated.length; i++)
            {
                var pos = this.TileWorldPos(collapse.activated[i].c, collapse.activated[i].r);
                this._vfx.PlayBurn(pos.x, pos.y);
            }
            for (var i = 0; i < collapse.iceBroken.length; i++)
            {
                var pos = this.TileWorldPos(collapse.iceBroken[i].c, collapse.iceBroken[i].r);
                this._vfx.PlayBurn(pos.x, pos.y);
            }
            this._PlayObstacleFx(collapse);
        }

        // порядок важен: сначала новые буквы, затем — офсеты модели в этом же
        // кадре, чтобы плитки не показались на конечных местах
        this.SyncBoard();
        this.SyncSelection();
        this._BeginCollapseView();
    }

    SyncTile(c, r)
    {
        var tile = this._svc.GetTile(c, r);
        var view = this._tiles[c][r];
        var isBonus = tile.powerup != "";
        var isObstacle = tile.crate > 0 || tile.snow || tile.parcel;

        // дыры и пустые клетки под ящиком/цепью не рисуются вовсе
        view.visible = !tile.hole && !tile.empty;
        view.btn.SetEnabled(view.visible);
        if (!view.visible)
            return;

        this._PaintTint(view, tile.doubled && this.doubledSprite ? -2 : tile.tint);

        // бонус или препятствие занимает слот: буквы и номинала нет, крупная иконка по центру
        view.letter.text = (isBonus || isObstacle) ? "" : tile.joker ? "?" : tile.letter;
        view.letter.color = tile.joker ? new Color4(160, 90, 200, 255)
                          : tile.ice > 0 ? new Color4(44, 106, 158, 255)    // на льду синеет
                          : tile.stone > 0 ? new Color4(245, 245, 248, 255) // на камне светлеет
                          : new Color4(42, 10, 0, 255);

        this._PaintPoints(view, tile, 0);

        // бонус рисуется в своей золотой оправе поверх ауры, буквенной плашки нет;
        // конверт лежит на плашке, ящик и снежок закрывают клетку целиком
        view.back.SetEnabled(!isBonus && tile.crate == 0 && !tile.snow);
        if (view.crate)
            view.crate.SetEnabled(tile.crate > 1);
        if (view.crateHit)
            view.crateHit.SetEnabled(tile.crate == 1);
        if (view.chain)
            view.chain.SetEnabled(tile.chained);
        if (view.snow)
            view.snow.SetEnabled(tile.snow);
        if (view.parcel)
            view.parcel.SetEnabled(tile.parcel);
        view.ice.SetEnabled(tile.ice > 0);
        view.stone.SetEnabled(tile.stone > 0);
        view.bomb.SetEnabled(tile.powerup == "bomb");
        view.rocket.SetEnabled(tile.powerup == "rocket");
        view.fireworks.SetEnabled(tile.powerup == "fireworks");
        // бонус-джокер помечен звёздочкой: в слове он — любая буква
        if (view.wildcard)
            view.wildcard.SetEnabled(!!tile.wildcard);
        if (view.bonusPlate)
            view.bonusPlate.SetEnabled(isBonus);
        if (view.bonusGlow)
        {
            view.bonusGlow.SetEnabled(isBonus);
            if (isBonus)
                view.bonusGlowDraw.SetColor(this._BonusGlowColor(tile.powerup));
        }
    }

    // Цифра очков: номинал × multiplier цветом света группы из group букв, multiplier 0 — свой номинал (не выбрана)
    _PaintPoints(view, tile, multiplier, group)
    {
        var shown = tile.powerup == "" && tile.crate == 0 && !tile.snow && !tile.parcel && !tile.joker;
        view.points.text = shown ? "" + tile.value*Math.max(multiplier, 1) : "";
        // номинал рисует стиль с обводкой — цвет его только подкрашивает
        view.points.color = multiplier > 0 ? this.GlowDigitColor(this.GlowTier(group))
                          : tile.doubled ? new Color4(255, 214, 90, 255)
                          : tile.ice > 0 ? new Color4(170, 210, 245, 255)
                          : tile.stone > 0 ? new Color4(225, 225, 232, 255)
                          : new Color4(255, 255, 255, 255);
        view.pointsMultiplier = multiplier;
    }

    // Плашка цвета плитки: картинка меняется, только когда цвет сменился
    _PaintTint(view, tint)
    {
        if (!this.tintSprites || this.tintSprites.length == 0 || view.tint == tint)
            return;
        var path = tint == -2 ? this.doubledSprite : this.tintSprites[Math.min(Math.max(tint || 0, 0), this.tintSprites.length - 1)];
        // загрузка картинки сбрасывает размер спрайта к её собственному — прямоугольник слоя возвращаем
        var drawable = view.back.drawable;
        var rect = drawable.rect;
        drawable.imageName = path;
        drawable.rect = rect;
        view.tint = tint;
    }

    // Цвет плашки, которую сейчас показывает клетка (для тестов)
    GetTileTint(c, r) { return this._tiles[c][r].tint; }

    // Аура бонуса повторяет палитру его иконки
    _BonusGlowColor(kind)
    {
        if (kind == "rocket")
            return new Color4(150, 225, 255, 255);

        if (kind == "fireworks")
            return new Color4(255, 150, 220, 255);

        return new Color4(255, 190, 110, 255);
    }

    SyncBoard()
    {
        for (var c = 0; c < this._columns; c++)
        {
            for (var r = 0; r < this._rows; r++)
                this.SyncTile(c, r);
        }

        this._SyncBacking();
        this._SyncBonuses();
    }

    // Собирает бонусы поля и салютует появившимся. Обвал сдвигает бонусы по клеткам,
    // поэтому «новый» — только тот, чьих собратьев по виду стало больше
    _SyncBonuses()
    {
        var cells = [];
        var kindCount = {};
        for (var c = 0; c < this._columns; c++)
        {
            for (var r = 0; r < this._rows; r++)
            {
                var kind = this._svc.GetTile(c, r).powerup;
                if (kind == "")
                    continue;

                cells.push({ c: c, r: r, kind: kind });
                kindCount[kind] = (kindCount[kind] || 0) + 1;
            }
        }

        if (this._vfx)
        {
            for (var i = 0; i < cells.length; i++)
            {
                var cell = cells[i];
                if ((kindCount[cell.kind] || 0) <= (this._bonusKindCount[cell.kind] || 0))
                    continue;

                var known = false;
                for (var k = 0; k < this._bonusCells.length; k++)
                {
                    if (this._bonusCells[k].c == cell.c && this._bonusCells[k].r == cell.r &&
                        this._bonusCells[k].kind == cell.kind)
                    {
                        known = true;
                        break;
                    }
                }

                if (!known)
                {
                    var pos = this.TileWorldPos(cell.c, cell.r);
                    this._vfx.PlayBonusSpawn(pos.x, pos.y, cell.kind);
                }
            }
        }

        this._bonusCells = cells;
        this._bonusKindCount = kindCount;
    }

    // Пульс бонусов: масштаб плитки, яркость ауры и искры по очереди
    _UpdateBonusIdle(dt)
    {
        this._bonusTime += dt;

        if (this._bonusCells.length == 0)
            return;

        var pulse = 0.5 + 0.5*Math.sin(this._bonusTime*this.bonusPulseSpeed);
        var scale = 1 + this.bonusPulseScale*pulse;
        var glow = this.bonusGlowMin + (this.bonusGlowMax - this.bonusGlowMin)*pulse;

        for (var i = 0; i < this._bonusCells.length; i++)
        {
            var cell = this._bonusCells[i];
            if (this._chargeCell && this._chargeCell.c == cell.c && this._chargeCell.r == cell.r)
                continue;

            var view = this._tiles[cell.c][cell.r];
            if (!view.btn.IsEnabled())
                continue;

            var offset = this._collapsing ? this._svc.GetTileFallOffset(cell.c, cell.r)*this.cellSize : 0;
            this._SetTileRect(cell.c, cell.r, offset, scale);
            if (view.bonusGlowDraw)
                view.bonusGlowDraw.SetTransparency(glow);
        }

        this._bonusSparkleTimer -= dt;
        if (this._bonusSparkleTimer <= 0)
        {
            this._bonusSparkleTimer = this.bonusSparkleInterval;
            this._bonusSparkleIndex = (this._bonusSparkleIndex + 1)%this._bonusCells.length;

            var sparkling = this._bonusCells[this._bonusSparkleIndex];
            if (this._vfx && this._tiles[sparkling.c][sparkling.r].btn.IsEnabled())
            {
                var pos = this.TileWorldPos(sparkling.c, sparkling.r);
                this._vfx.PlayBonusSparkle(pos.x, pos.y, sparkling.kind);
            }
        }
    }

    // Выбранная плитка остаётся на месте и светится светом своей группы соседей (её копия улетает в лоток),
    // её цифра — номинал × множитель группы цветом света
    SyncSelection()
    {
        var selected = this._svc.GetSelection();
        var score = selected.length > 0 ? this._svc.GetSelectionScore() : { multipliers: [], groups: [] };
        var marks = {};
        for (var i = 0; i < selected.length; i++)
            marks[selected[i].c + "," + selected[i].r] = { multiplier: score.multipliers[i] || 1, group: score.groups[i] || 1 };

        for (var c = 0; c < this._columns; c++)
        {
            for (var r = 0; r < this._rows; r++)
            {
                var view = this._tiles[c][r];
                var mark = marks[c + "," + r];
                var multiplier = mark ? mark.multiplier : 0;
                var group = mark ? mark.group : 0;
                if (view.pointsMultiplier != multiplier && view.visible !== false)
                    this._PaintPoints(view, this._svc.GetTile(c, r), multiplier, group);

                var mask = 0;
                if (group > 0)
                {
                    var neighbours = WordFallBoardView.glowNeighbours;
                    for (var n = 0; n < neighbours.length; n++)
                        mask += marks[(c + neighbours[n].dc) + "," + (r + neighbours[n].dr)] ? 1 << n : 0;
                }
                this.PaintGlow(view, group, mask);
                view.btn.SetEnabled(view.visible !== false);
            }
        }
        this._glowing = selected.length > 0;
    }

    _SetTileRect(c, r, extraY, scale)
    {
        var pos = this.TileLocalPos(c, r);
        var half = this.tileSize*0.5*(scale || 1);
        var halfY = half*this.tileAspect;
        var kick = this._kickOffsets[c + "," + r];
        var x = pos.x + this._shakeOffset.x + (kick ? kick.x : 0);
        var y = pos.y + extraY + this._shakeOffset.y + (kick ? kick.y : 0);
        var layout = this._tiles[c][r].btn.GetLayout();
        layout.SetOffsetMin(new Vec2(x - half, y - halfY));
        layout.SetOffsetMax(new Vec2(x + half, y + halfY));
    }

    // Запуск отображения обвала: офсеты и видимость применяются сразу, в этом
    // же кадре — иначе новые буквы промигивают на конечных местах до падения
    _BeginCollapseView()
    {
        this._svc.StartCollapseAnimation();
        this._collapsing = true;
        this._ApplyCollapseView();
    }

    // Отображение текущего состояния модели падения
    _ApplyCollapseView()
    {
        for (var c = 0; c < this._columns; c++)
        {
            for (var r = 0; r < this._rows; r++)
            {
                var offset = this._svc.GetTileFallOffset(c, r)*this.cellSize;
                this._SetTileRect(c, r, offset);
                this._tiles[c][r].btn.SetEnabled(!this._svc.IsTileFallHidden(c, r) && this._tiles[c][r].visible !== false);
            }
        }
    }

    Update(dt)
    {
        if (!this._svc)
            return;

        var revision = this._svc.GetRevision();
        if (revision != this._lastRevision)
        {
            this._lastRevision = revision;
            // при отложенном обвале доска рисует состояние до хода
            if (!this._pendingCollapse)
            {
                this.SyncBoard();
                this.SyncSelection();
                this._HideFlying();
            }
        }
        this._UpdateReshuffle(dt);

        if (this._hintQueue.length > 0)
        {
            this._hintTimer -= dt;
            if (this._hintTimer <= 0)
            {
                var cell = this._hintQueue.shift();
                this._hintTimer = 0.14;
                var action = this._svc.ToggleSelect(cell.c, cell.r);
                if (action == "added")
                {
                    var wordPanel = WordFallViews.wordPanel;
                    if (wordPanel)
                    {
                        var index = this._svc.GetSelection().length - 1;
                        wordPanel.OnLetterPicked(cell.c, cell.r, index, this.TileWorldPos(cell.c, cell.r));
                    }
                }
            }
        }

        if (this._collapsing)
        {
            var animating = this._svc.IsCollapseAnimating();
            this._ApplyCollapseView();

            if (!animating)
            {
                this._collapsing = false;
                this.SyncBoard();
                this.SyncSelection();
            }
        }

        this._time += dt;
        this._UpdateGlowClock(dt);
        this._UpdateGlowFades();

        // после раскладки обвала: тряска двигает всё поле, пульс — плитки бонусов
        this._UpdateKicks(dt);
        this._UpdateShake(dt);
        this._UpdateBonusIdle(dt);
    }
};
