// What the forms share: the game's formulas (GameFlowProgress.js / GameFlowShop.js) and its names
var Castle = {
  levels: 300,
  current: '#268578',
  other: '#2A78D6',
  weapons: { cannon: 'Пушка', catapult: 'Катапульта', ballista: 'Баллиста', harpoon: 'Кошка', mortar: 'Мортира', flamethrower: 'Огнемёт',
             fire: 'Огонь', grapeshot: 'Картечь', rocket: 'Ракета', chainshot: 'Цепные ядра', gatling: 'Гатлинг', cluster: 'Кассетный',
             mine: 'Мины', tesla: 'Тесла', acid: 'Кислота', saw: 'Пила', nuke: 'Ядерная бомба' },
  weaponIcon: function (w) { return 'Assets/UI/Weapons/icon_' + w + '.png'; },

  // LevelPay: the coins of a level's first win
  pay: function (coins, level) { coins = coins || {}; return (coins.perLevel || 15) + (coins.perLevelGrowth || 0) * level; },

  // ContinuePrice: the shots on sale after a defeat, the n-th time on a level
  continuePrice: function (c, level, n) {
    c = Object.assign({ shots: 3, extra: 1, times: 2, base: 60, perLevel: 0, steps: [1, 1.5], round: 10 }, c || {});
    var steps = c.steps && c.steps.length ? c.steps : [1];
    var round = c.round || 10;
    return Math.round((c.base + c.perLevel * level) * steps[Math.min(n, steps.length - 1)] / round) * round;
  },

  // The bonus castles: "at", then every "every" after the last
  bonusLevels: function (b, upTo) {
    b = b || {};
    var at = (b.at || []).slice().sort(function (x, y) { return x - y; }), out = at.filter(function (x) { return x <= upTo; });
    var last = at.length ? at[at.length - 1] : 0;
    if (b.every > 0) for (var l = last + b.every; l <= upTo; l += b.every) out.push(l);
    return out;
  },

  // UpgradePrice: base × the step of that level, to tens
  upgradePrice: function (shop, steps, level) {
    steps = steps && steps.length ? steps : [1, 2.2, 4, 7];
    return Math.round(((shop && shop.upgrade) || 100) * steps[Math.min(level, steps.length - 1)] / 10) * 10;
  },

  range: function (a, b, step) { var out = []; for (var x = a; x <= b; x += step || 1) out.push(x); return out; },
  sum: function (list) { return list.reduce(function (a, b) { return a + b; }, 0); }
};
