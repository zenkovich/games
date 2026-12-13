Orchard = class Orchard extends o2.Component {
    OnStart() {
        this._time = 0;
        this._x = this._y = 0;
        this._destination = null;
        this._money = this._revenue = this._sales = this._picked = 0;
        this._stages = [0, 0, 0];
        this._open = [true, true, false, false];
        this._prices = [[24, 48], [36, 72], [108, 150]];
        this._toast = "";
        this._toastUntil = 0;
        this._won = this._finished = false;
        this._delivery = {x: -60, y: 343};
        this._stock = [];
        this._events = [];
        this._customers = [0, 1, 2, 3].map(i => ({x: -62 + i*134, needs: 4 + i, paid: 0}));
        this._checkout = 0;
        this._crops = [];
        this._beds = [];
        for (let i = 0; i < 4; i++) {
            let x = i%2 === 0 ? -234 : 234, y = i < 2 ? 88 : -330;
            this._beds.push({x, y});
            for (let j = 0; j < 12; j++) {
                this._crops.push({bed:i, x:x + (j%4 - 1.5)*88, y:y + (Math.floor(j/4) - 1)*98,
                                  ready:i < 2 ? 0 : Infinity, value:3});
            }
        }
        this._team = [12, 5, 5, 12].map((capacity, i) => ({
            x:[0, -95, 95, 0][i], y:-122, facing:0, stride:0, speed:0, capacity, load:[],
            returning:false, cooldown:0, count:0, delivered:0, active:i === 0
        }));
        globalThis.orchard = this;
    }

    OnDisabled() {
        if (globalThis.orchard === this) globalThis.orchard = null;
    }

    price(i) { return this._prices[i][this._stages[i]] || 0; }

    message(text, duration) {
        this._toast = text;
        this._toastUntil = this._time + duration;
    }

    buy(i, plot = this._open.indexOf(false)) {
        if (this._won || !(i >= 0 && i < 3)) return;
        const cost = this.price(i);
        if (!cost) return;
        if (this._money < cost) {
            this.message("Нужно ещё " + (cost - this._money) + " монет", 1.15);
            return;
        }
        this._money -= cost;
        let level = ++this._stages[i];
        if (i === 0) {
            this._open[plot] = true;
            for (const crop of this._crops) {
                if (crop.bed !== plot) continue;
                crop.ready = this._time + .55;
                crop.value = 3 + 2*level;
            }
        } else if (i === 1) {
            this._team[level].active = true;
        } else {
            this._team[3].active = true;
            if (level === 2) this._team[3].capacity = 20;
        }
        const names = [["Сиреневые мозги по 5", "Золотые мозги по 7"], ["Робот вышел на смену", "Второй робот в деле"],
                     ["Комбайн запущен", "Турборежим включён"]];
        this.message(names[i][level-1], 1.5);
        this._events.push({kind:2, x:0, y:-100});
        if (this._stages.every(n => n === 2)) this._finishAt = this._sales + 40;
    }

    walkTo(x,y) {
        if (this._won) return;
        const plot = this._beds.findIndex((bed,i) => !this._open[i] && Math.hypot(x-bed.x,y-bed.y) < 82);
        if (plot >= 0) { this.buy(0,plot); return; }
        if (y > 273) this._destination = this._delivery;
        else this._destination = {x:Math.max(-421,Math.min(421,x)),y:Math.max(-566,y)};
    }

    advance(unit, dx, dy, speed, dt) {
        const length = Math.hypot(dx,dy);
        unit.speed = Math.min(length/dt, speed);
        if (length < .01) return;
        let step = unit.speed*dt/length;
        unit.x = Math.max(-421, Math.min(421, unit.x + dx*step));
        unit.y = Math.max(-566, Math.min(365, unit.y + dy*step));
        unit.stride += unit.speed*dt*.032;
        const delta = Math.atan2(dx,-dy) - unit.facing;
        unit.facing += Math.atan2(Math.sin(delta),Math.cos(delta))*Math.min(1,dt*15);
    }

    target(unit, id) {
        let best, score = Infinity;
        for (const c of this._crops) {
            if (c.ready > this._time) continue;
            let d = Math.hypot(unit.x-c.x, unit.y-c.y);
            if (id && (id === 1 ? c.x > 0 : id === 2 ? c.x < 0 : c.bed < 2)) d += 260;
            if (d < score) { best = c; score = d; }
        }
        return best;
    }

    work(unit, id, dt) {
        unit.cooldown -= dt;
        const item = this.target(unit, id);
        const vehicle = id === 3, turbo = vehicle && this._stages[2] > 1;
        const home = this._delivery;
        if (!id) {
            if (this._x || this._y) this._destination = null;
            if (this._destination) {
                const d = this._destination;
                this.advance(unit, d.x-unit.x, d.y-unit.y, 500, dt);
                if (Math.hypot(unit.x-d.x, unit.y-d.y)<2) this._destination = null;
            } else {
                this.advance(unit, this._x*500*dt, this._y*500*dt, 500, dt);
            }
            unit.idle = unit.speed > 2 ? 0 : (unit.idle || 0)+dt;
            if (unit.idle > .28) {
                const turn = Math.atan2(Math.sin(unit.facing), Math.cos(unit.facing));
                unit.facing -= turn*Math.min(1,dt*7);
            }
        } else {
            if (unit.load.length === unit.capacity || (!item && unit.load.length)) unit.returning = true;
            const goal = unit.returning ? home : item;
            const offset = unit.returning ? [-1, -98, 88, 10][id] : 0;
            this.advance(unit, goal ? goal.x+offset-unit.x : 0, goal ? goal.y-unit.y : 0,
                         vehicle ? (turbo ? 565 : 405) : 262, dt);
        }

        if (unit.cooldown > 0) return;
        if (unit.load.length && (!id || unit.returning) &&
            Math.abs(unit.x-home.x) <= 146 && unit.y >= 272) {
            if (this._stock.length === 24) return;
            let value = unit.load.pop();
            this._stock.push(value);
            unit.delivered++;
            unit.cooldown = .038;
            if (!unit.load.length) unit.returning = false;
            this._events.push({kind:1, x:unit.x, y:unit.y, value});
            return;
        }
        if (unit.returning || !item || unit.load.length >= unit.capacity ||
            Math.hypot(unit.x-item.x, unit.y-item.y) > (vehicle ? 157 : id ? 68 : 117)) return;
        item.ready = this._time + (this._stages[2] === 2 ? 3 : 5.2);
        unit.load.push(item.value);
        unit.count++;
        unit.cooldown = vehicle ? (turbo ? .02 : .044) : id ? .22 : .065;
        this._picked++;
        this._events.push({kind:0, x:item.x, y:item.y, id, value:item.value});
    }

    trade(dt) {
        this._checkout -= dt;
        const position = -62;
        for (const client of this._customers) {
            if (!client.needs) {
                client.x -= dt*338;
                if (client.x < -600) {
                    client.x = Math.max(560, ...this._customers.map(other => other.x+134));
                    client.needs = 4 + (this._sales%5);
                    client.paid = 0;
                }
                continue;
            }
            const goal = this._customers.filter(c => c.needs && c.x < client.x).length;
            client.x = Math.max(position+134*goal, client.x - dt*355);
            if (goal || client.x > position || !this._stock.length || this._checkout > 0) continue;
            let value = this._stock.shift();
            client.needs--;
            client.paid += value;
            this._sales++;
            this._money += value;
            this._revenue += value;
            this._checkout = .095;
            this._events.push({kind:3, x:client.x, y:570, value});
        }
    }

    Update(dt) {
        if (this._won || !(dt > 0)) return;
        if (this._events.length > 64) this._events.length = 0;
        dt = Math.min(dt, .06);
        this._time += dt;
        for (let i=0; i<this._team.length; i++)
            if (this._team[i].active) this.work(this._team[i], i, dt);
        this.trade(dt);
        if (!this._finished && this._sales >= this._finishAt) {
            this._won = this._finished = true;
            this._events.push({kind:2,x:0,y:0});
        }
        this._costs = this._stages.map((_,i) => this.price(i));
        const player = this._team[0];
        this._showDrop = player.load.length > 0 && (!this._sales || player.load.length >= player.capacity) && player.y < 271;
        if (this._time < this._toastUntil) this._hint = this._toast;
        else if (!this._picked) this._hint = "Коснись грядки для сбора";
        else if (this._finished) this._hint = "Ферма работает сама!";
        else if (this._finishAt) this._hint = "Финальный заказ: " + (this._finishAt - this._sales);
        else if (this._showDrop || (!this._sales && player.load.length)) this._hint = "Отнеси мозги к прилавку";
        else if (this._costs.some(n => n && n <= this._money)) this._hint = "Выбери улучшение внизу";
        else this._hint = "Собирай мозги и корми зомби";
    }
}
