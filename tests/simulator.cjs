const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const html = fs.readFileSync(path.join(__dirname, '../kazan-szimulator.html'), 'utf8');
const context = vm.createContext({});
vm.runInContext(html.match(/<script id="boiler-model">([\s\S]*?)<\/script>/)[1], context);
const history = vm.runInContext(fs.readFileSync(path.join(__dirname, '..', 'meresek', 'december-23-24.js'), 'utf8') +
  '\ndecemberHistory', context);
const focus = context.replayHistory(history, false);
const night = context.replayHistory(history, true);
for (const view of [focus, night]) {
  const [first, reset, second, cooling] = view.events;
  assert.deepEqual(Array.from(view.events, e => context.logTime(view.start, e.time)),
    ['01:23:05', '01:29:04', '01:45:05', '01:49:25']);
  const early = view.rows.filter(row => row.time >= first.time && row.time < reset.time);
  assert.equal(early.filter(row => row.reason === 'cooling-lower').length, 5);
  assert(early.every(row => row.burnTrend === 'suspected-fade'));
  assert.equal(view.rows.find(row => row.time === second.time).reason, 'cooling-lower');
  assert.equal(view.rows.find(row => row.time === cooling.time).burnTrend, 'both-cooling');
  const holds = context.historyHolds(view.rows);
  assert.deepEqual(Array.from(holds, h => [h.start, h.end, h.target, h.steps.length]), [
    [first.time, reset.time, 85, 5], [second.time, cooling.time, 85, 4]
  ]);
  assert.equal(view.rows.find(row => row.time === reset.time).applied, 80);
  assert.equal(view.rows.find(row => row.time === cooling.time).applied, 81);
}
// The focus window begins between HA updates and ends during a fan data gap.
assert.deepEqual([focus.rows[0].water, focus.rows[0].gas, focus.rows[0].fan], [80, 183.5, 30]);
assert.equal(focus.rows.at(-1).fan, null);
assert.equal(focus.rows.at(-1).time, 3000);
assert.equal(context.logTime(night.start, 0), '21:06:12');
assert.equal(context.logTime(night.start, night.duration), '06:32:55');
assert.equal(night.rows.at(-1).gas, 61.25);
assert.equal(history.filter(([, update]) => update.reason === 'cooling-lower').length, 29);

const afternoon = vm.runInContext(fs.readFileSync(path.join(__dirname, '..', 'meresek', 'december-24-delutan.js'),
  'utf8') + '\ndecemberAfternoon', context);
const comparison = context.replayRearm(afternoon);
const [release] = comparison.events.map(e => comparison.rows[e.time]);
assert.equal(context.logTime(comparison.start, release.time), '16:56:17');
assert.equal(comparison.rows[release.time - 1].newTrend, 'both-cooling');
assert.equal(release.applied, 76); // The TECH readback changed after the decision.
assert.equal(release.newTrend, 'observing');
// The end of a confirmed fade keeps a reduced request instead of returning to
// 85 °C; it only follows the cooling water down.
assert(comparison.rows.slice(release.time).every(row => row.newRequest <= release.newRequest));
assert(release.newRequest < 85);

let runs = 0;
const coolingModes = [{ coolingMode: 'current' }, { coolingMode: 'hold' },
  { coolingMode: 'follow' }, { coolingMode: 'follow', confirmCooling: true }];
for (const scenario of vm.runInContext('Object.keys(SCENARIOS)', context)) {
  for (const target of [185, 195, 205])
    for (const margin of [1, 1.3, 3, 4, 6])
      for (const dwell of [20, 50, 120])
        for (const [ignitionFan, runningFan] of [[70, 70], [100, 70], [100, 100]])
          for (const sigmaDelay of [5, 10])
          for (const { coolingMode, confirmCooling } of coolingModes) {
            const rows = context.simulate(scenario, { enabled: true, target, margin, dwell,
              ignitionFan, runningFan, sigmaDelay, coolingMode, confirmCooling });
            let lastStep = -Infinity;
            for (const r of rows) {
              assert(!r.early || scenario === 'open');
              assert(!r.doorOpen || r.fan === 100);
              // Burn-out sustain deliberately requests below the water.
              if (r.reason === 'burnout-sustain') assert(r.requested < r.water);
              else assert(r.requested >= Math.min(85, r.floor));
              // Suspicion may raise to undo our own Sigma throttling; confirmed cooling never raises.
              if (r.fading && r.reason === 'raise') assert.equal(r.burnTrend, 'suspected-fade');
              if (!r.sampleFresh) assert.equal(r.burnTrend, 'observing');
              if (!r.sampleFresh || r.linkOpen || r.phase !== 'run') assert.equal(r.requested, 85);
              if (['raise', 'lower', 'cooling-lower', 'fade-end-lower'].includes(r.reason)) {
                assert(r.time - lastStep >= dwell);
                lastStep = r.time;
              }
              if (r.reason === 'water-floor-raise') {
                assert.equal(r.requested, Math.min(85, r.floor));
                lastStep = r.time;
              }
              if (r.reason === 'cooling-lower') {
                assert(coolingMode === 'follow' && r.fading);
                if (confirmCooling) assert.equal(r.burnTrend, 'both-cooling');
              }
              if (r.reason === 'cooling-hold') assert(coolingMode !== 'current' && r.requested < 85);
              if (scenario === 'fade' && coolingMode === 'follow' && !confirmCooling &&
                  r.burnTrend === 'both-cooling' && r.floor < 85)
                assert(r.requested < 85);
            }
            const marked = rows.some(r => r.fading);
            if (scenario === 'fade') assert(marked);
            // 'burnout' is a real burn-out under TECH control; detecting it is correct.
            if (['controller-cooling', 'steady', 'noise', 'ignition', 'reload', 'sensor', 'recovered'].includes(scenario))
              assert(!marked, `${scenario}, target=${target}, margin=${margin}, dwell=${dwell}, mode=${coolingMode}`);
            if (scenario === 'rising') {
              assert(!rows.some(r => r.burnTrend === 'both-cooling'));
              if (margin >= 3) assert(!marked);
            }
            if (scenario === 'low-load') {
              assert(!marked);
              if (margin >= 3)
                assert(rows.some(r => r.burnTrend === 'near-setpoint' && r.gas < 190));
            }
            if (scenario === 'fade') {
              const suspect = rows.find(r => r.burnTrend === 'flue-falling');
              const cooling = rows.find(r => r.burnTrend === 'both-cooling');
              assert(suspect);
              // The legacy follow mode can reduce during suspicion and enter Sigma taper before confirmation.
              if (coolingMode !== 'follow' || confirmCooling) assert(cooling);
              if (cooling) assert(cooling.time - suspect.time >= 300);
            }
            if (scenario === 'refuel') assert(!rows.at(-1).fading);
            runs++;
          }
}
const followSettings = { enabled: true, target: 195, margin: 1.5, maxReduction: 20, dwell: 40, coolingMode: 'follow' };
const rising = context.simulate('rising', followSettings);
assert(!rising.some(row => row.burnTrend === 'suspected-fade' || row.burnTrend === 'both-cooling'));
const original = context.simulate('fade', followSettings);
const trial = context.simulate('fade', { ...followSettings, confirmCooling: true });
const suspicion = original.find(r => r.reason === 'cooling-lower');
assert.equal(suspicion.burnTrend, 'suspected-fade');
assert.equal(trial[suspicion.time].burnTrend, 'suspected-fade');
const heldRequest = original[suspicion.time - 1].requested;
assert(heldRequest <= 85);
const end = trial.find(r => r.time > suspicion.time && r.burnTrend !== 'suspected-fade');
assert(trial.slice(suspicion.time, end.time).every(r => r.requested === heldRequest));
assert.equal(end.burnTrend, 'both-cooling');
assert.equal(end.reason, 'cooling-lower');
assert.equal(end.requested, heldRequest - 1);
const replay = context.simulate('refuel', { enabled: true, target: 195, margin: 4, dwell: 50 });
const controllerCooling = context.simulate('controller-cooling', { enabled: true, target: 195,
  margin: 1.5, maxReduction: 20, dwell: 40, coolingMode: 'follow', confirmCooling: true, sigmaTaperDelta: 8 });
assert(!controllerCooling.some(row => row.burnTrend === 'suspected-fade' || row.burnTrend === 'both-cooling'));
assert(controllerCooling.some(row => row.reason === 'raise' && row.fan < 35));
for (const maxSetpoint of [70, 80, 85, 86]) {
  const rows = context.simulate('steady', { enabled: true, maxSetpoint, target: 195, margin: 1.5,
    maxReduction: 20, dwell: 40, sigmaTaperDelta: 8, coolingMode: 'follow', confirmCooling: true });
  assert.equal(rows[0].requested, maxSetpoint);
  assert(rows.every(row => row.requested <= maxSetpoint));
  assert(rows.every(row => row.requested >= Math.min(maxSetpoint, row.floor)));
}
const dacOff = context.simulate('steady', { dacEnabled: false, maxSetpoint: 85, target: 195,
  margin: 1.5, maxReduction: 20, dwell: 40, sigmaTaperDelta: 8, coolingMode: 'follow', confirmCooling: true });
assert(dacOff.every(row => row.applied === 65));
assert(dacOff.some(row => row.requested !== row.applied));
const earlyTrendTimes = [170, 185, 195, 205].map(target => {
  const rows = context.simulate('fade', { enabled: true, target, margin: 4, dwell: 50, coolingMode: 'follow' });
  return rows.find(row => row.burnTrend === 'flue-falling')?.time;
});
// Lower targets detect later; 195 and 205 share the 190 °C ceiling.
assert(earlyTrendTimes[0] > earlyTrendTimes[1]);
assert(earlyTrendTimes[1] > earlyTrendTimes[2]);
assert.equal(earlyTrendTimes[2], earlyTrendTimes[3]);
const waiting = replay[311];
assert.equal(waiting.reason, 'hot-water-limit');
assert.equal(waiting.requested, waiting.floor);
const markedPoint = replay[385];
assert(markedPoint.gas > 200);
assert.equal(markedPoint.requested, markedPoint.floor);
assert.equal(markedPoint.reason, 'hot-water-limit');
const baseSettings = { enabled: true, target: 195, margin: 4, dwell: 50 };
const held = context.simulate('refuel', { ...baseSettings, coolingMode: 'hold' });
const followed = context.simulate('refuel', { ...baseSettings, coolingMode: 'follow' });
for (const rows of [held, followed]) {
  const renewed = rows.find(row => row.time >= 1000 && row.burnTrend === 'observing');
  assert(renewed && renewed.time <= 1040);
  assert(!renewed.fading);
}
const fadeHeld = context.simulate('fade', { ...baseSettings, coolingMode: 'hold' });
const fadeFollowed = context.simulate('fade', { ...baseSettings, coolingMode: 'follow' });
// The hold mode raises until Sigma is at full demand again, then holds. The
// early anticipation on the initial rise lowers further first.
assert.equal(fadeHeld[1240].requested, 83);
assert(fadeHeld.slice(0, 200).some(row => row.reason === 'anticipate-lower'));
assert(fadeFollowed[1240].requested < fadeHeld[1240].requested);
// Near the end the flue is within 25 °C of the water: TECH keeps embers with
// the fan stopped, and the request stays below the water.
const burnoutStart = fadeFollowed.find(row => row.reason === 'burnout-sustain');
assert(burnoutStart && burnoutStart.gas - burnoutStart.water <= 25);
assert.equal(fadeFollowed.at(-1).reason, 'burnout-sustain');
assert.equal(fadeFollowed.at(-1).fan, 0);
assert(fadeFollowed.at(-1).requested < fadeFollowed.at(-1).water);
for (const maxReduction of [8, 12, 15, 20]) {
  for (const scenario of ['fade', 'refuel', 'rising', 'sensor', 'recovered', 'open']) {
    const rows = context.simulate(scenario, { ...baseSettings, coolingMode: 'follow', maxReduction });
    for (const row of rows) {
      if (row.reason !== 'burnout-sustain') assert(row.requested >= Math.min(85, row.floor));
      assert(!row.early || scenario === 'open');
      if (!row.sampleFresh || row.linkOpen) assert.equal(row.requested, 85);
    }
    if (scenario === 'fade') assert(rows[1500].requested >= rows[1500].floor || rows[1500].reason === 'burnout-sustain');
  }
}
console.log(`${runs} simulator runs passed.`);
