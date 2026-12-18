// Экономика: награда за уровни, цена продолжения боя и бонусные замки - поля с графиками по всей кампании
O2Form.connect(function (f) {
  var h = f.h, N = Castle.levels;
  var compared = !!f.compare;
  var line = function (fn, of) { return Castle.range(1, N).map(function (l) { return [l, fn(of, l)]; }); };
  var series = function (fn, path, name) {
    var out = [{ name: name || 'Сейчас', color: Castle.current, points: line(fn, f.get(path)) }];
    if (compared) out.push({ name: f.compareLabel || 'Сравнение', color: Castle.other, dashed: true, points: line(fn, f.was(path)) });
    return out;
  };
  var bonusMarks = function () { return Castle.bonusLevels(f.get('bonusLevels'), N).map(function (l) { return { x: l, color: '#E0A12B' }; }); };
  var campaign = function (coins, bonus) {
    var total = Castle.sum(Castle.range(1, N).map(function (l) { return Castle.pay(coins, l); }));
    var b = bonus || {};
    Castle.bonusLevels(b, N).forEach(function (l) { total += Castle.pay(coins, l) * ((b.pay || 1) + (b.loot || 0)); });
    return Math.round(total);
  };
  var money = f.money;

  // ---------------------------------------------------------------- coins
  var payChart = f.chart({ height: 210, x: { min: 1, max: N, label: 'Уровень' }, y: { min: 0 }, series: [] });
  var payTiles = h('div');
  f.after(function () {
    payChart.update({ height: 210, x: { min: 1, max: N, label: 'Уровень' }, y: { min: 0 }, series: series(Castle.pay, 'coins', 'Награда за победу'), marks: bonusMarks() });
    var c = f.get('coins'), w = f.was('coins'), b = f.get('bonusLevels'), wb = f.was('bonusLevels');
    var tile = function (label, fn) { return { label: label, value: money(fn(c, b)), was: compared ? money(fn(w, wb)) : undefined }; };
    payTiles.replaceChildren(f.tiles([
      tile('Уровень 1', function (x) { return Castle.pay(x, 1); }),
      tile('Уровень 50', function (x) { return Castle.pay(x, 50); }),
      tile('Уровень 150', function (x) { return Castle.pay(x, 150); }),
      tile('Уровень 300', function (x) { return Castle.pay(x, 300); }),
      { label: '≈ за всю кампанию', value: money(campaign(c, b)), was: compared ? money(campaign(w, wb)) : undefined, hint: 'Первые победы на 300 уровнях и бонусные замки с сундуками' }
    ]));
  });

  // ---------------------------------------------------------------- continue
  var priceChart = f.chart({ height: 190, x: { min: 1, max: N, label: 'Уровень' }, y: { min: 0 }, series: [] });
  var priceTiles = h('div');
  f.after(function () {
    var c = f.get('continue'), w = f.was('continue');
    var out = [{ name: '1-я покупка', color: Castle.current, points: line(function (x, l) { return Castle.continuePrice(x, l, 0); }, c) },
               { name: '2-я покупка', color: '#C07A12', points: line(function (x, l) { return Castle.continuePrice(x, l, 1); }, c) }];
    if (compared) out.push({ name: '1-я · ' + (f.compareLabel || 'сравнение'), color: Castle.other, dashed: true, points: line(function (x, l) { return Castle.continuePrice(x, l, 0); }, w) });
    priceChart.update({ height: 190, x: { min: 1, max: N, label: 'Уровень' }, y: { min: 0 }, series: out });
    // the price in wins of that level: what a player weighs it against
    var wins = function (x, coins, l) { return (Castle.continuePrice(x, l, 0) / Castle.pay(coins, l)).toFixed(1) + ' побед'; };
    var coins = f.get('coins'), wc = f.was('coins');
    priceTiles.replaceChildren(f.tiles([10, 50, 150, 300].map(function (l) {
      return { label: 'Ур. ' + l + ': ' + money(Castle.continuePrice(c, l, 0)) + ' монет', value: wins(c, coins, l), was: compared ? wins(w, wc, l) : undefined, hint: 'Цена первой покупки в наградах за победу на этом уровне' };
    })));
  });

  // ---------------------------------------------------------------- bonus castles
  var strip = h('div', { class: 'of-strip' });
  var bonusTiles = h('div');
  f.after(function () {
    var at = Castle.bonusLevels(f.get('bonusLevels'), N);
    var was = compared ? Castle.bonusLevels(f.was('bonusLevels'), N) : [];
    strip.replaceChildren.apply(strip, was.filter(function (l) { return at.indexOf(l) < 0; }).map(function (l) {
      return h('i', { style: { left: (l - 1) / (N - 1) * 100 + '%', background: Castle.other, opacity: 0.6 }, title: 'было: уровень ' + l });
    }).concat(at.map(function (l) {
      return h('i', { style: { left: (l - 1) / (N - 1) * 100 + '%', background: '#E0A12B' }, title: 'Бонусный замок после уровня ' + l });
    })).concat([1, 50, 100, 150, 200, 250, 300].map(function (l) { return h('span', { style: { left: (l - 1) / (N - 1) * 100 + '%' }, text: String(l) }); })));
    var b = f.get('bonusLevels') || {}, coins = f.get('coins');
    bonusTiles.replaceChildren(f.tiles([
      { label: 'Бонусных замков', value: String(at.length), was: compared ? String(was.length) : undefined },
      { label: 'Замок на ур. 75', value: money(Castle.pay(coins, 75) * ((b.pay || 1) + (b.loot || 0))) + ' монет', hint: 'Награда × множитель и сундуки' },
      { label: 'Замок на ур. 225', value: money(Castle.pay(coins, 225) * ((b.pay || 1) + (b.loot || 0))) + ' монет' }
    ]));
  });

  document.body.replaceChildren(
    f.section({ title: 'Награда за уровень', icon: '🪙', description: 'Первая победа на уровне N приносит «База + Рост × N» монет. Оранжевые линии — бонусные замки.' }, [
      h('div', { class: 'of-cols' }, h('div', null, f.row('coins.perLevel'), f.row('coins.perLevelGrowth')), h('div', null, f.row('coins.replayShare'), f.row('coins.lossShare'))),
      payTiles, payChart]),
    f.section({ title: 'Продолжение боя', icon: '🔁', description: 'После поражения можно докупить выстрелы. Цена растёт с уровнем и с каждой покупкой на нём.' }, [
      h('div', { class: 'of-cols' }, h('div', null, f.row('continue.base'), f.row('continue.perLevel'), f.row('continue.steps')),
        h('div', null, f.row('continue.shots'), f.row('continue.extra'), f.row('continue.times'))),
      priceTiles, priceChart]),
    f.section({ title: 'Бонусные замки', icon: '🎁', description: 'Особые уровни с сундуками монет: после уровней из списка и дальше через равные промежутки.' }, [
      strip, h('div', { style: { height: '14px' } }),
      h('div', { class: 'of-cols' }, h('div', null, f.row('bonusLevels.at'), f.row('bonusLevels.every')), h('div', null, f.row('bonusLevels.pay'), f.row('bonusLevels.loot'))),
      bonusTiles]));
});
