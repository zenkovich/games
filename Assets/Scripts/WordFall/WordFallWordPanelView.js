globalThis.WordFallGame = globalThis.WordFallGame || {};

// Вьюха панели слова: слоты-плитки набираемого слова в лотке, перелёт копии буквы
// с поля по безье, кнопки ПРИНЯТЬ и сброс, справа в лотке — очки слова. Слот светится светом группы соседей
// своей буквы на поле, его цифра — номинал × множитель группы (свет и цвета — у вьюхи поля).
// Лоток всегда на экране — между полосой прогресса и полем.
// Слоты — в локальных координатах лотка (центр = (0,0)), флаеры — в Screen
// (экранные координаты)

WordFallWordPanelView = class WordFallWordPanelView extends o2.Component
{
    get _svc() { return WordFallGame.service; }

    constructor()
    {
        super();
        this.flightDuration = 0.38; // время перелёта буквы, с
        this.arcHeight = 110;       // высота дуги перелёта
        this.slotSize = 64;
        this.slotGap = 6;
        this.trayCenterX = 0;       // центр зоны плашек (локально в лотке)
        this.trayWidth = 470;       // ширина зоны плашек в лотке
        this.tileSize = 88;         // стартовый размер летящей буквы

        this.maxSlots = 8;          // плашек в лотке; у слова длиннее первая показывает «+N» — сколько начальных букв скрыто
        this.moreTint = 2;          // цвет плашки «+N» (индекс tintSprites)
        this.moreColor = new Color4(255, 248, 230, 255); // цвет текста «+N»

        this.slotSlideSpeed = 14; // скорость плавного сдвига слотов, 1/с
        this.slotAspect = 1;      // высота слота к ширине (спрайт плашки с тенью)
        this.tintSprites = [];    // плашки по цвету плитки — буква в лотке того же цвета, что на поле
        this.doubledSprite = "";  // плашка удвоенной буквы
        this.scoreColor = new Color4(255, 214, 102, 255);      // очки слова из словаря
        this.scoreColorDraft = new Color4(196, 170, 140, 255); // очки набора, которого нет в словаре

        this._slots = [];
        this._flyers = [];
        this._flights = [];
        this._gainTimer = 0;
        this._lastRevision = -1;
    }

    OnStart()
    {
        globalThis.WordFallViews = globalThis.WordFallViews || {};
        WordFallViews.wordPanel = this;


        var self = this;
        for (var i = 0; i < 8; i++)
        {
            var slot = this._actor.GetChild("Tray/Slot" + i);
            this._slots.push({
                widget: slot,
                letter: slot.GetLayer("letter").drawable,
                points: slot.GetLayer("points").drawable,
                back: slot.GetLayer("back"),
                glow: slot.GetLayer("glow"),
                glowPrev: slot.GetLayer("glowPrev"),
                glowFlash: slot.GetLayer("glowFlash"),
                glowTier: 0,
                tint: -1,
                x: 0,
                targetX: 0,
                placed: false
            });

            WordFallBoardView.MarkBounceLayer(this._slots[i].glowFlash);

            // клик по слоту снимает выбор с этой буквы и хвоста — буквы возвращаются на поле
            (function(index) {
                slot.onClick = function() { self.OnSlotClick(index); };
            })(i);
        }

        // флаеры живут в Screen (сиблинг WordBar)
        for (var i = 0; i < 4; i++)
        {
            var flyer = this._actor.GetChild("../Flyer" + i);
            this._flyers.push({
                widget: flyer,
                letter: flyer.GetLayer("letter").drawable,
                points: flyer.GetLayer("points").drawable,
                back: flyer.GetLayer("back"),
                tint: -1,
                busy: false
            });
        }

        this._gainLabel = this._actor.GetChild("Tray/GainLabel");
        this._tray = this._actor.GetChild("Tray");
        this._actor.GetChild("AcceptBtn/Btn").onClick = function() { self.OnAccept(); };
        this._actor.GetChild("ClearBtn/Btn").onClick = function() { self.OnClear(); };
    }

    // Экранный центр лотка: от него отсчитываются слоты
    _TrayCenter()
    {
        var r = this._tray.GetLayout().GetWorldRect();
        return new Vec2((r.left + r.right)*0.5, (r.bottom + r.top)*0.5);
    }

    // Плашек на экране для слова из count букв
    _Shown(count)
    {
        return Math.min(count, Math.min(this.maxSlots, this._slots.length));
    }

    // Сколько начальных букв слова скрыто за плашкой «+N» (0 — слово влезает целиком)
    _Hidden(count)
    {
        var shown = this._Shown(count);
        return count > shown ? count - shown + 1 : 0;
    }

    // Плашка буквы index слова из count букв: скрытые буквы — на плашке «+N» (0)
    _SlotOf(index, count)
    {
        var hidden = this._Hidden(count);
        return hidden > 0 ? Math.max(0, index - hidden + 1) : index;
    }

    // Буква слова на плашке slot, -1 — плашка «+N»
    _LetterOf(slot, count)
    {
        var hidden = this._Hidden(count);
        return hidden == 0 ? slot : slot == 0 ? -1 : hidden + slot - 1;
    }

    // Место буквы index слова из count букв в лотке
    _LetterPos(index, count)
    {
        return this._SlotPos(this._SlotOf(index, count), this._Shown(count));
    }

    _SlotPos(index, count)
    {
        // длинное слово ужимается, чтобы не вылезать из лотка
        var step = this.slotSize + this.slotGap;
        if (count > 1)
            step = Math.min(step, (this.trayWidth - this.slotSize)/(count - 1));
        var total = step*(count - 1) + this.slotSize;
        return new Vec2(this.trayCenterX - total*0.5 + this.slotSize*0.5 + index*step, 0);
    }

    _SetRect(widget, x, y, size)
    {
        var half = size*0.5;
        var halfY = half*this.slotAspect;
        var layout = widget.GetLayout();
        layout.SetOffsetMin(new Vec2(x - half, y - halfY));
        layout.SetOffsetMax(new Vec2(x + half, y + halfY));
    }

    // multiplier и group — множитель и размер группы буквы в слове (0 — флаер: свой номинал без света)
    _FillLetterView(view, tile, multiplier, group)
    {
        var board = WordFallViews.board;
        view.letter.text = tile.joker ? "?" : tile.powerup ? "*" : tile.letter;
        view.points.text = tile.joker || tile.powerup ? "" : ("" + tile.value*Math.max(multiplier || 0, 1));
        view.points.color = multiplier > 0 && board ? board.GlowDigitColor(board.GlowTier(group)) : new Color4(255, 255, 255, 255);
        if (board && view.glow)
            board.PaintGlow(view, group || 0, 0);
        var tint = tile.doubled && this.doubledSprite ? -2 : tile.tint;
        if (this.tintSprites && this.tintSprites.length > 0 && view.back && view.tint !== tint)
        {
            var drawable = view.back.drawable;
            var rect = drawable.rect;
            drawable.imageName = tint == -2 ? this.doubledSprite : this.tintSprites[Math.min(Math.max(tint || 0, 0), this.tintSprites.length - 1)];
            drawable.rect = rect;
            view.tint = tint;
        }
    }

    OnSlotClick(index)
    {
        var selected = this._svc.GetSelection();
        var letter = this._LetterOf(index, selected.length);
        if (letter < 0 || letter >= selected.length)
            return;

        this._svc.ToggleSelect(selected[letter].c, selected[letter].r);
    }

    // Board сообщает о добавленной букве — запускаем перелёт
    OnLetterPicked(c, r, slotIndex, worldPos)
    {
        var flyer = null;
        for (var i = 0; i < this._flyers.length; i++)
        {
            if (!this._flyers[i].busy)
            {
                flyer = this._flyers[i];
                break;
            }
        }
        if (!flyer)
            return; // все флаеры заняты — слот просто появится

        this._FillLetterView(flyer, this._svc.GetTile(c, r));
        flyer.letter.color = new Color4(74, 48, 34, 255);
        flyer.busy = true;
        flyer.widget.SetEnabled(true);
        this._SetRect(flyer.widget, worldPos.x, worldPos.y, this.tileSize);

        this._flights.push({ flyer: flyer, slot: slotIndex, t: 0, from: worldPos });
    }

    SetGainText(text)
    {
        this._gainLabel.SetText(text);
    }

    ShowMessage(text) { this._ShowMessage(text); }

    // Короткое сообщение на плашке поверх полосы прогресса (дубль слова, нет в словаре)
    _ShowMessage(text)
    {
        if (!this._message)
            this._message = this._actor.GetChild("Tray/Message");
        if (!this._message || !text)
            return;
        this._message.SetText(text);
        this._message.SetTransparency(1);
        this._message.SetEnabled(true);
        this._messageTimer = 1.6;
    }

    OnAccept()
    {
        var svc = this._svc;
        var board = WordFallViews.board;
        var fx = WordFallViews.fx;

        // добить предыдущую последовательность, пока модель со старым счётом
        if (fx)
            fx.Finish();

        // буквы и позиции слотов лотка — для полёта в прогресс-бар
        var slots = [];
        var selected = svc.GetSelection();
        var multipliers = svc.GetSelectionScore().multipliers;
        var count = selected.length;
        var centre = this._TrayCenter();
        for (var i = 0; i < count; i++)
        {
            var tile = svc.GetTile(selected[i].c, selected[i].r);
            var pos = this._LetterPos(i, count);
            var slot = this._slots[this._SlotOf(i, count)];
            var board = WordFallViews.board;
            slots.push({ letter: tile.joker ? "?" : tile.powerup ? "*" : tile.letter,
                         value: tile.joker || tile.powerup ? 0 : tile.value*multipliers[i],
                         x: centre.x + pos.x, y: centre.y + pos.y,
                         image: slot.back.drawable.imageName,
                         pointsColor: board ? board.GlowDigitColor(board.GlowTier(svc.GetSelectionScore().groups[i] || 1)) : slot.points.color });
        }

        var result = svc.AcceptWord();
        if (!result.ok)
        {
            if (result.reason == "invalid" || result.reason == "duplicate")
                this._flashTimer = 0.7;
            this._ShowMessage(result.reason == "duplicate" ? "Это слово уже было на уровне" :
                              result.reason == "invalid" ? "Такого слова нет в словаре" : "");
            this.SyncSlots();
            return;
        }

        this._CancelFlights();

        // слоты пустеют сразу — их буквы подхватывает секвенсор; светящиеся плитки слова уходят с поля
        for (var i = 0; i < this._slots.length; i++)
            this._slots[i].widget.SetEnabled(false);
        if (board)
        {
            for (var i = 0; i < count; i++)
            {
                board.HideTileVisual(selected[i].c, selected[i].r);
                board.DropGlow(selected[i].c, selected[i].r);
            }
        }

        if (board)
            board.HoldCollapse(result);
        if (fx)
            fx.PlayAccept(slots, result);
        else if (board)
            board.ApplyPendingCollapse();
    }

    OnClear()
    {
        this._svc.ClearSelection();
        this._CancelFlights();
        var boosters = WordFallViews.boosters;
        if (boosters)
            boosters.CancelAimMode();
    }

    SyncSlots()
    {
        var svc = this._svc;
        var selected = svc.GetSelection();
        var valid = svc.IsCurrentWordValid();
        var count = selected.length;
        var score = svc.GetSelectionScore();

        this._gainLabel.SetText(count > 0 ? "+" + score.score : "");
        this._gainLabel.GetLayer("text").drawable.color = valid ? this.scoreColor : this.scoreColorDraft;

        var letterColor = this._flashTimer > 0 ? new Color4(200, 60, 40, 255)
                        : valid ? new Color4(56, 142, 60, 255) : new Color4(74, 48, 34, 255);

        var shown = this._Shown(count);
        var hidden = this._Hidden(count);
        for (var i = 0; i < this._slots.length; i++)
        {
            var slot = this._slots[i];
            if (i >= shown)
            {
                slot.widget.SetEnabled(false);
                slot.placed = false;
                if (WordFallViews.board)
                    WordFallViews.board.PaintGlow(slot, 0, 0); // новая буква в этом слоте разгорится заново
                continue;
            }

            var letter = this._LetterOf(i, count);
            if (letter < 0)
                this._FillMoreView(slot, hidden);
            else
            {
                this._FillLetterView(slot, svc.GetTile(selected[letter].c, selected[letter].r), score.multipliers[letter] || 1, score.groups[letter] || 1);
                slot.letter.color = letterColor;
            }

            // ранее стоявшие слоты съезжают на новые места плавно (в Update),
            // впервые появившийся — сразу на своём месте
            var pos = this._SlotPos(i, shown);
            slot.targetX = pos.x;
            if (!slot.placed)
            {
                slot.placed = true;
                slot.x = pos.x;
                this._SetRect(slot.widget, slot.x, 0, this.slotSize);
            }

            // пока буква летит в этот слот — слот скрыт
            var flying = false;
            for (var f = 0; f < this._flights.length; f++)
            {
                if (letter >= 0 && this._flights[f].slot == letter)
                    flying = true;
            }
            slot.widget.SetEnabled(!flying);
        }
    }

    // Плашка «+N»: hidden начальных букв слова скрыто за ней
    _FillMoreView(view, hidden)
    {
        view.letter.text = "+" + hidden;
        view.letter.color = this.moreColor;
        view.points.text = "";
        if (WordFallViews.board && view.glow)
            WordFallViews.board.PaintGlow(view, 0, 0);
        if (this.tintSprites && this.tintSprites.length > 0 && view.tint !== -3)
        {
            var drawable = view.back.drawable;
            var rect = drawable.rect;
            drawable.imageName = this.tintSprites[Math.min(Math.max(this.moreTint, 0), this.tintSprites.length - 1)];
            drawable.rect = rect;
            view.tint = -3;
        }
    }

    _FinishFlight(flight)
    {
        flight.flyer.busy = false;
        flight.flyer.widget.SetEnabled(false);
    }

    _CancelFlights()
    {
        for (var i = 0; i < this._flights.length; i++)
            this._FinishFlight(this._flights[i]);
        this._flights = [];
    }

    _UpdateFlights(dt)
    {
        if (this._flights.length == 0)
            return;

        var count = this._svc.GetSelection().length;
        var centre = this._TrayCenter();
        var alive = [];
        for (var i = 0; i < this._flights.length; i++)
        {
            var f = this._flights[i];
            f.t += dt/this.flightDuration;

            // буква снята с выбора, пока летела — гасим перелёт
            if (f.slot >= count)
            {
                this._FinishFlight(f);
                continue;
            }

            var toLocal = this._LetterPos(f.slot, count);
            var to = new Vec2(centre.x + toLocal.x, centre.y + toLocal.y);
            var t = Math.min(f.t, 1);
            var e = t*t*(3 - 2*t); // smoothstep

            // квадратичное безье: контрольная точка выше и сбоку от середины
            var cx = (f.from.x + to.x)*0.5 + (to.x - f.from.x)*0.18;
            var cy = Math.max(f.from.y, to.y) + this.arcHeight;
            var inv = 1 - e;
            var x = inv*inv*f.from.x + 2*inv*e*cx + e*e*to.x;
            var y = inv*inv*f.from.y + 2*inv*e*cy + e*e*to.y;

            // размер: от плитки к слоту, с лёгким «вспуханием» по дороге
            var size = this.tileSize + (this.slotSize - this.tileSize)*e + 10*Math.sin(Math.PI*e);
            this._SetRect(f.flyer.widget, x, y, size);

            if (f.t >= 1)
                this._FinishFlight(f);
            else
                alive.push(f);
        }

        var landed = alive.length != this._flights.length;
        this._flights = alive;
        if (landed)
            this.SyncSlots(); // открыть слоты приземлившихся букв
    }

    Update(dt)
    {
        if (!this._svc)
            return;

        this._UpdateFlights(dt);

        // плавный сдвиг слотов к целевым местам
        for (var i = 0; i < this._slots.length; i++)
        {
            var slot = this._slots[i];
            if (!slot.placed || Math.abs(slot.targetX - slot.x) < 0.5)
                continue;

            slot.x += (slot.targetX - slot.x)*Math.min(1, this.slotSlideSpeed*dt);
            this._SetRect(slot.widget, slot.x, 0, this.slotSize);
        }

        var revision = this._svc.GetRevision();
        if (revision != this._lastRevision)
        {
            this._lastRevision = revision;
            this.SyncSlots();
        }

        if (this._gainTimer > 0)
        {
            this._gainTimer -= dt;
            if (this._gainTimer <= 0)
                this._gainLabel.SetText("");
        }

        if (this._flashTimer > 0)
        {
            this._flashTimer -= dt;
            if (this._flashTimer <= 0)
                this.SyncSlots();
        }
        if (this._messageTimer > 0)
        {
            this._messageTimer -= dt;
            if (this._message)
                this._message.SetTransparency(Math.min(1, this._messageTimer/0.4));
            if (this._messageTimer <= 0 && this._message)
                this._message.SetEnabled(false);
        }
    }
};
