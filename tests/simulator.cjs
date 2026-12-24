const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const html = fs.readFileSync(path.join(__dirname, '../kazan-szimulator.html'), 'utf8');
const context = vm.createContext({});
vm.runInContext(html.match(/<script id="boiler-model">([\s\S]*?)<\/script>/)[1], context);
let runs = 0;
const coolingModes = ['current', 'hold', 'follow'];
for (const scenario of vm.runInContext('Object.keys(SCENARIOS)', context)) {
  for (const target of [185, 195, 205])
    for (const margin of [1, 1.3, 3, 4, 6])
      for (const dwell of [20, 50, 120])
        for (const [ignitionFan, runningFan] of [[70, 70], [100, 70], [100, 100]])
          for (const sigmaDelay of [5, 10])
          for (const coolingMode of coolingModes) {
            const rows = context.simulate(scenario, { enabled: true, target, margin, dwell,
              ignitionFan, runningFan, sigmaDelay, coolingMode });
            let lastStep = -Infinity;
            for (const r of rows) {
              assert(!r.early || scenario === 'open');
              assert(!r.doorOpen || r.fan === 100);
              assert(r.requested >= Math.min(85, r.floor));
              assert(!r.fading || r.reason !== 'raise');
              if (!r.sampleFresh) assert.equal(r.burnTrend, 'observing');
              if (!r.sampleFresh || r.linkOpen || r.phase !== 'run') assert.equal(r.requested, 85);
              if (['raise', 'lower', 'cooling-lower'].includes(r.reason)) {
                assert(r.time - lastStep >= Math.max(70, dwell));
                lastStep = r.time;
              }
              if (r.reason === 'water-floor-raise') {
                assert.equal(r.requested, Math.min(85, r.floor));
                lastStep = r.time;
              }
              if (r.reason === 'cooling-lower') assert(coolingMode === 'follow' && r.fading);
              if (r.reason === 'cooling-hold') assert(coolingMode !== 'current' && r.requested < 85);
              if (scenario === 'fade' && coolingMode === 'follow' && r.fading && r.floor < 85)
                assert(r.requested < 85);
            }
            const marked = rows.some(r => r.fading);
            if (['fade', 'refuel', 'burnout'].includes(scenario)) assert(marked);
            if (['steady', 'noise', 'ignition', 'reload', 'sensor', 'recovered'].includes(scenario)) assert(!marked);
            if (scenario === 'rising') {
              assert(!rows.some(r => r.burnTrend === 'both-cooling'));
              if (margin >= 3) assert(!marked);
            }
            if (scenario === 'low-load') {
              assert(!marked);
              if (margin >= 3)
                assert(rows.some(r => r.burnTrend === 'near-setpoint' && r.gas < 190));
            }
            if (scenario === 'fade' || scenario === 'refuel') {
              const suspect = rows.find(r => r.burnTrend === 'flue-falling');
              const cooling = rows.find(r => r.burnTrend === 'both-cooling');
              assert(suspect);
              if (scenario === 'fade') assert(cooling);
              if (cooling) assert(cooling.time - suspect.time >= 300);
            }
            if (scenario === 'refuel') assert(!rows.at(-1).fading);
            runs++;
          }
}
const replay = context.simulate('refuel', { enabled: true, target: 195, margin: 4, dwell: 50 });
const earlyTrendTimes = [170, 185, 195, 205].map(target => {
  const rows = context.simulate('fade', { enabled: true, target, margin: 4, dwell: 50, coolingMode: 'follow' });
  return rows.find(row => row.burnTrend === 'flue-falling').time;
});
assert(earlyTrendTimes[0] > earlyTrendTimes[1]);
assert(earlyTrendTimes[1] > earlyTrendTimes[2]);
assert.equal(earlyTrendTimes[2], earlyTrendTimes[3]);
const waiting = replay[311];
assert.equal(waiting.reason, 'hot-wait');
assert.equal(waiting.wait, 69);
const markedPoint = replay[385];
assert.equal(markedPoint.gas.toFixed(1), '214.3');
assert.equal(markedPoint.requested, 81);
assert.equal(markedPoint.floor, 81);
assert.equal(markedPoint.reason, 'hot-water-limit');
const trialAt = 960;
const baseSettings = { enabled: true, target: 195, margin: 4, dwell: 50 };
const held = context.simulate('refuel', { ...baseSettings, coolingMode: 'hold' });
const followed = context.simulate('refuel', { ...baseSettings, coolingMode: 'follow' });
assert.deepEqual([replay, held, followed].map(rows => Math.round(rows[trialAt].fan)), [70, 61, 51]);
assert.deepEqual([replay, held, followed].map(rows => rows[trialAt].requested), [85, 80, 77]);
for (const rows of [held, followed]) {
  const renewed = rows.find(row => row.time >= 1000 && row.burnTrend === 'observing');
  assert(renewed && renewed.time <= 1040);
  assert.equal(renewed.requested, 85);
}
for (const [coolingMode, expected] of [['hold', 80], ['follow', 77]]) {
  const rows = context.simulate('fade', { ...baseSettings, coolingMode });
  assert(rows[1240].water - 0.3 < 70);
  assert.equal(rows[1240].requested, expected);
  assert.equal(rows.at(-1).requested, expected);
}
for (const maxReduction of [8, 12, 15, 20]) {
  for (const scenario of ['fade', 'refuel', 'rising', 'sensor', 'recovered', 'open']) {
    const rows = context.simulate(scenario, { ...baseSettings, coolingMode: 'follow', maxReduction });
    for (const row of rows) {
      assert(row.requested >= Math.min(85, row.floor));
      assert(!row.early || scenario === 'open');
      if (!row.sampleFresh || row.linkOpen) assert.equal(row.requested, 85);
    }
    if (scenario === 'fade' && maxReduction === 15) {
      assert.equal(rows[1500].requested, 72);
      assert.equal(Math.round(rows[1500].fan), 51);
    }
  }
}
console.log(`${runs} simulator runs passed.`);
