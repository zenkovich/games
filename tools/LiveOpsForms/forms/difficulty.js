// Сложность: запас выстрелов по участкам кампании, порог взятия этапа и правки отдельных уровней
O2Form.connect(function (f) {
  var h = f.h, N = Castle.levels;
  var compared = !!f.compare;
  // ShotsScale: the general factor times every range the level is in
  var scale = function (d, level) {
    d = d || {};
    var s = d.shotsScale || 1;
    (d.ranges || []).forEach(function (r) { if (level >= (r.from || 1) && level <= (r.to || 1e9)) s *= r.shotsScale || 1; });
    return s;
  };
  var points = function (d) { return Castle.range(1, N).map(function (l) { return [l, scale(d, l)]; }); };
  var times = function (n) { return '×' + (Math.round(n * 100) / 100); };

  var chart = f.chart({ height: 200, x: { min: 1, max: N, label: 'Уровень' }, y: { min: 0, max: 1.5, format: times }, series: [] });
  f.after(function () {
    var out = [{ name: 'Сейчас', color: Castle.current, step: true, points: points(f.get('difficulty')) }];
    if (compared) out.push({ name: f.compareLabel || 'Сравнение', color: Castle.other, dashed: true, step: true, points: points(f.was('difficulty')) });
    chart.update({ height: 200, x: { min: 1, max: N, label: 'Уровень' }, y: { min: 0, max: 1.5, format: times }, series: out,
                   marks: [{ x: 1, color: '#B9C6C4' }] });
  });

  // ---------------------------------------------------------------- the ranges, as rows to edit
  var ranges = f.get('difficulty.ranges') || [];
  var list = h('div', { class: 'cf-ranges' }, ranges.map(function (r, i) {
    var base = 'difficulty.ranges.' + i;
    var fresh = compared && f.was(base) === undefined, o = function (x) { x.compact = true; x.noWas = fresh; return x; };
    return h('div', { class: 'cf-range' + (f.differs(base) ? ' differs' : '') },
      h('b', null, 'Участок ' + (i + 1), fresh ? h('span', { class: 'cf-new', text: 'нет в ' + (f.compareLabel || 'сравнении') }) : null),
      f.row(base + '.from', o({ noBar: true })), f.row(base + '.to', o({ noBar: true })), f.row(base + '.shotsScale', o({})),
      f.readOnly ? null : h('button', { class: 'btn sm ghost', title: 'Убрать участок', onclick: function () { f.set('difficulty.ranges', ranges.filter(function (_, j) { return j !== i; })); f.render(); } }, '×'));
  }));
  var add = f.readOnly ? null : h('button', { class: 'btn sm', onclick: function () {
    var last = ranges[ranges.length - 1];
    var from = last ? Math.min(N, (last.to || 1) + 1) : 1;
    f.set('difficulty.ranges', ranges.concat([{ from: from, to: Math.min(N, from + 49), shotsScale: 1 }]));
    f.render();
  } }, '+ Участок');

  // ---------------------------------------------------------------- the levels' own patches
  var tweaks = f.get('levelTweaks') || {};
  var tweakRows = Object.keys(tweaks).sort(function (a, b) { return a - b; }).map(function (k) {
    var area = h('textarea', { class: 'input mono cf-json', rows: 2, readonly: f.readOnly });
    area.value = JSON.stringify(tweaks[k]);
    var bad = h('span', { class: 'of-issue' });
    area.addEventListener('change', function () {
      try { var v = JSON.parse(area.value); if (!v || typeof v !== 'object' || Array.isArray(v)) throw new Error('нужен объект'); bad.textContent = ''; f.set(['levelTweaks', k], v); }
      catch (e) { bad.textContent = 'Не JSON-объект: ' + e.message; }
    });
    return h('div', { class: 'cf-tweak' + (f.differs(['levelTweaks', k]) ? ' differs' : '') }, h('b', { text: 'Уровень ' + k }), area,
      f.readOnly ? null : h('button', { class: 'btn sm ghost', title: 'Убрать правку', onclick: function () { f.set(['levelTweaks', k], undefined); f.render(); } }, '×'), bad);
  });
  var level = h('input', { class: 'input num', type: 'number', min: 1, max: N, placeholder: 'номер' });
  var addTweak = f.readOnly ? null : h('span', { class: 'of-ctl' }, level, h('button', { class: 'btn sm', onclick: function () {
    var n = Math.round(level.valueAsNumber);
    if (!(n >= 1 && n <= N) || tweaks[n]) return;
    f.set(['levelTweaks', String(n)], { shots: 10 });
    f.render();
  } }, '+ Правка уровня'));

  document.body.replaceChildren(
    f.section({ title: 'Запас выстрелов по кампании', icon: '📈', description: 'Бюджет выстрелов уровня умножается на общий множитель и на множитель каждого участка, в который уровень попадает. Меньше ×1 — сложнее.' }, [
      chart, f.row('difficulty.shotsScale'), list, add]),
    f.section({ title: 'Взятие этапа', icon: '🎯' }, [f.row('stageGoal'), f.row('repeatFrom')]),
    f.section({ title: 'Правки уровней', icon: '🛠', pill: String(Object.keys(tweaks).length), description: 'Патч отдельного уровня по его номеру поверх Levels.json, например {"shots": 9} или {"goal": 0.7}.' }, [
      tweakRows.length ? tweakRows : h('p', { class: 'muted', text: 'Правок нет.' }), addTweak]));
});

(function () {
  var css = document.createElement('style');
  css.textContent =
    '.cf-ranges{display:flex;flex-direction:column;gap:6px;margin:8px 0}' +
    '.cf-range{display:grid;grid-template-columns:80px repeat(3,minmax(0,1fr)) 32px;align-items:center;gap:6px;border:1px solid var(--line);border-left-width:3px;border-radius:8px;padding:4px 8px}' +
    '.cf-new{display:block;font-size:10.5px;font-weight:600;color:#2A78D6}' +
    '.cf-range.differs,.cf-tweak.differs{border-left-color:#2A78D6;background:#E8F0FB}' +
    '.cf-range .of-row{grid-template-columns:70px minmax(0,1fr);padding:2px}' +
    '.cf-range .of-desc{display:none}.cf-range .of-bar{width:120px}.cf-range .input.num{width:72px}' +
    '@media (max-width:760px){.cf-range{grid-template-columns:minmax(0,1fr)}}' +
    '.cf-tweak{display:grid;grid-template-columns:100px minmax(0,1fr) 32px;gap:8px;align-items:center;border-left:3px solid transparent;padding:4px;margin-bottom:6px}' +
    '.cf-json{width:100%;height:auto;min-height:36px;padding:6px 8px;resize:vertical}' +
    '.cf-tweak .of-issue{grid-column:2}';
  document.head.appendChild(css);
})();
