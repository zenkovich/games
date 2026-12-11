// The coins: the counter, the coins flying to it, the sparks
GameHudCoins = class GameHudCoins
{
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

        // A purchase in the result window shows at once, without the roll of the level's pay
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

    FitCoins(label, text)
    {
        this.FitText(label, text, 30, 14, this.coinRoom);
    }

    // From the screen point (-1..1): the coins spring out into a heap, then fly to the counter one after another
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
            const f = { index: i, flight: flights[i], coin: this.Find(flights[i], "coin"),
                        shadow: this.Find(flights[i], "shadow"),
                        rims: [1, 2, 3, 4, 5].map((r) => this.Find(flights[i], "rim " + r)),
                        trails: [this.Find(flights[i], "trail 1"), this.Find(flights[i], "trail 2")],
                        born: this._gameTime,
                        depart: this._gameTime + this.coinBurst + this.coinHold + k*this.coinStagger,
                        from: from,
                        spot: new Vec2(from.x + Math.cos(angle)*radius, from.y + Math.sin(angle)*radius*0.75),
                        to: to, bend: (Math.random() - 0.5)*260, spin: Math.random()*6.3,
                        coins: Math.ceil(amount/count), last: false };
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

    // s - 0..1 along the bend from the heap to the counter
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
                    this._coinsCredited = f.last ? this._coinsTarget :
                                          Math.min(this._coinsTarget, this._coinsCredited + f.coins);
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
            for (let r = 0; r < f.rims.length; r++)
            {
                this.PlaceCoin(f.rims[r], new Vec2(-edge*this.coinThickness*scale*(r + 1)/f.rims.length, 0), 28);
                f.rims[r].GetTransform().SetScale2D(new Vec2(scale*flip, scale));
            }

            this.PlaceCoin(f.shadow, new Vec2(6*scale, -30*scale - hop), 40);
            f.shadow.GetTransform().SetScale2D(new Vec2(scale*Math.max(flip, Math.abs(edge)*0.3),
                                                        scale*0.42*(1 - hop/160)));
            f.shadow.SetTransparency(0.85 - hop/150);
        }

        this.UpdateSparks();

        if (this._flights.length == 0)
            this._coinsCredited = this._coinsTarget;

        const d = this._coinsCredited - this._coinsShown;
        if (d != 0)
        {
            const step = Math.max(1, Math.abs(d)*Math.min(1, dt/this.rollTime*3));
            this._coinsShown = Math.abs(d) <= step ? this._coinsCredited : this._coinsShown + Math.sign(d)*step;
            this.ShowCoins(this._coinsShown);
        }
    }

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
            this._sparks.push({ index: index, widget: widget, born: this._gameTime, at: at, dx: Math.cos(angle),
                                dy: Math.sin(angle), dist: n == 0 ? 0 : 55 + Math.random()*55,
                                size: n == 0 ? 48 : 17 + Math.random()*12,
                                spin: (Math.random() - 0.5)*(n == 0 ? 60 : 400),
                                life: this.sparkTime*(n == 0 ? 0.6 : 1) });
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
};
