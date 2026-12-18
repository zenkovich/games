// Арсенал: когда открывается каждое оружие, сколько стоит и прокачка, какую силу выстрела оно имеет в бою
O2Form.connect(function (f) {
  var h = f.h, N = Castle.levels, money = f.money;
  var compared = !!f.compare;
  var shop = f.get('shop') || {};
  var order = Object.keys(shop).sort(function (a, b) { return (shop[a].from || 0) - (shop[b].from || 0); });
  var name = function (w) { return Castle.weapons[w] || w; };
  var fullUpgrade = function (item, up) {
    var steps = (up && up.priceSteps) || [], max = (up && up.maxLevel) || 4, total = 0;
    for (var l = 0; l < max; l++) total += Castle.upgradePrice(item, steps, l);
    return total;
  };

  // ---------------------------------------------------------------- the timeline: each weapon at the level it opens
  var timeline = h('div', { class: 'cf-timeline' });
  f.after(function () {
    var s = f.get('shop') || {}, w = f.was('shop') || {};
    var rows = [], nodes = [];
    var last = Math.max.apply(null, Object.keys(s).map(function (k) { return s[k].from || 1; }).concat(Object.keys(w).map(function (k) { return w[k].from || 1; }), [10]));
    var tick = last > 150 ? 50 : last > 60 ? 20 : 10, end = Math.min(N, Math.ceil(last * 1.08 / tick) * tick);
    var at = function (l) { return (l - 1) / (end - 1) * 100; }, ticks = [1];
    for (var t = tick; t <= end; t += tick) ticks.push(t);
    Object.keys(s).sort(function (a, b) { return (s[a].from || 0) - (s[b].from || 0); }).forEach(function (k) {
      var from = s[k].from || 1, x = at(from);
      var row = 0;
      while (rows[row] !== undefined && x - rows[row] < 4.5) row++;
      rows[row] = x;
      var moved = compared && w[k] && w[k].from !== from;
      if (moved) nodes.push(h('i', { class: 'cf-ghost', style: { left: at(w[k].from || 1) + '%', top: (row * 40 + 18) + 'px' }, title: name(k) + ': было с уровня ' + w[k].from }));
      nodes.push(h('div', { class: 'cf-pin' + (moved ? ' moved' : ''), style: { left: x + '%', top: (row * 40) + 'px' }, title: name(k) + ' — с уровня ' + from + ', ' + money(s[k].price || 0) + ' монет' },
        f.icon(Castle.weaponIcon(k)), h('span', { text: String(from) })));
    });
    timeline.style.height = (rows.length * 40 + 26) + 'px';
    nodes.push(h('div', { class: 'cf-axis' }, ticks.map(function (l) { return h('span', { style: { left: at(l) + '%' }, text: String(l) }); })));
    timeline.replaceChildren.apply(timeline, nodes);
  });

  // ---------------------------------------------------------------- the cards
  var cards = h('div', { class: 'of-cards' }, order.map(function (k) {
    var base = 'shop.' + k;
    var cost = h('span', { class: 'muted' });
    f.after(function () {
      var item = f.get(base) || {}, power = f.get('ammo.power.' + k);
      cost.textContent = 'вся прокачка ' + money(fullUpgrade(item, f.get('upgrades'))) + ' · выстрел ×' + (power === undefined ? '1.5' : power);
    });
    return h('div', { class: 'of-card' + (f.differs(base) || f.differs('ammo.power.' + k) ? ' differs' : '') },
      h('div', { class: 'of-chead' }, f.icon(Castle.weaponIcon(k), 'big'), h('div', null, h('b', { text: name(k) }), h('div', null, cost))),
      f.row(base + '.from', { compact: true, noBar: true }),
      f.row(base + '.price', { compact: true, noBar: true }),
      f.row(base + '.upgrade', { compact: true, noBar: true }),
      f.get('ammo.power.' + k) !== undefined ? f.row('ammo.power.' + k, { compact: true, title: 'Сила выстрела', noBar: true }) : null);
  }));

  // ---------------------------------------------------------------- upgrades
  var upTiles = h('div');
  f.after(function () {
    var s = f.get('shop') || {}, w = f.was('shop') || {}, up = f.get('upgrades'), wup = f.was('upgrades');
    var all = function (sh, u) { return Castle.sum(Object.keys(sh).map(function (k) { return fullUpgrade(sh[k], u) + ((sh[k] && sh[k].price) || 0); })); };
    var steps = (up && up.priceSteps) || [];
    upTiles.replaceChildren(f.tiles([
      { label: 'Купить и прокачать всё', value: money(all(s, up)), was: compared ? money(all(w, wup)) : undefined, hint: 'Все цены оружия и все шаги прокачки' },
      { label: 'Пушка: шаги прокачки', value: steps.map(function (_, i) { return money(Castle.upgradePrice(s.cannon, steps, i)); }).join(' · ') || '—' }
    ]));
  });

  document.body.replaceChildren(
    f.section({ title: 'Когда открывается оружие', icon: '🗓', description: 'Каждое оружие стоит на уровне, с которого появляется в магазине. Синие точки — где оно было в сравниваемом варианте.' }, [timeline]),
    f.section({ title: 'Оружие', icon: '🛒', pill: order.length + ' шт.', description: 'Цена покупки, база цены прокачки и сила выстрела: сколько выстрелов пушки стоит один выстрел этого оружия.' }, [cards]),
    f.section({ title: 'Прокачка', icon: '⬆️', description: 'Цена N-й прокачки = «Прокачка» оружия × множитель N, округлённо до десятков.' }, [
      h('div', { class: 'of-cols' }, h('div', null, f.row('upgrades.maxLevel'), f.row('upgrades.priceSteps')), h('div', null, f.row('upgrades.aimError'))), upTiles]),
    f.section({ title: 'Выстрелы в бою', icon: '💥', description: 'Как бюджет уровня делится между орудиями.' }, [
      h('div', { class: 'of-cols' }, h('div', null, f.row('ammo.budgetScale'), f.row('ammo.weakBias')), h('div', null, f.row('ammo.upgradePower'), f.row('ammo.joinShare')))]));
});

(function () {
  var css = document.createElement('style');
  css.textContent =
    '.cf-timeline{position:relative;margin:8px 18px 4px}' +
    '.cf-pin{position:absolute;transform:translateX(-50%);display:flex;flex-direction:column;align-items:center;width:40px}' +
    '.cf-pin .of-icon{width:30px;height:30px;filter:drop-shadow(0 1px 1px rgba(0,0,0,.25))}' +
    '.cf-pin span{font-size:10px;color:var(--ink-3);line-height:1}' +
    '.cf-pin.moved span{color:#2A78D6;font-weight:700}' +
    '.cf-ghost{position:absolute;width:8px;height:8px;margin-left:-4px;border-radius:50%;background:#2A78D6;opacity:.7}' +
    '.cf-axis{position:absolute;left:0;right:0;bottom:0;height:14px;border-top:1px solid var(--line)}' +
    '.cf-axis span{position:absolute;transform:translateX(-50%);font-size:10.5px;color:var(--ink-3);top:2px}';
  document.head.appendChild(css);
})();
