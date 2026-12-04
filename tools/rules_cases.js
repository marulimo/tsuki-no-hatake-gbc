// Generate deterministic replay cases and per-operation oracles from the Web rules.
const assert = require('node:assert/strict');
const path = require('node:path');
const story = process.env.WEB_SRC ? path.resolve(process.env.WEB_SRC, 'story') : path.join(__dirname, 'oracle');
const R = require(path.join(story, 'rules5.js'));
const {policies, shop} = require(path.join(story, 'sim5.js'));
const fs = require('node:fs');
const {OP} = R;
const phase = ['day', 'shop', 'won', 'over'];
const output = process.argv[2];
const balancesFile = process.argv[3];
const coverage = new Set();
const cases = [];
let target, ops, webOps;
const originalApply = R.apply;

for (const [key, opcode] of Object.entries({
  tap: R.tapOp, rain: () => OP.RAIN, buy: i => OP.BUY + i, leave: () => OP.LEAVE,
  reroll: () => OP.REROLL,
})) {
  const original = R[key];
  R[key] = (run, arg) => {
    const id = key === 'buy' && run.offers?.[arg]?.id;
    const result = original(run, arg);
    if (result && run === target) {
      ops.push(opcode(arg));
      webOps.push(opcode(arg));
      if (id && activeCoverage) activeCoverage.add(id);
    }
    return result;
  };
}

let activeCoverage;
function start(seed, opts = {}) {
  target = R.newRun(seed, opts);
  ops = [];
  webOps = [];
  return target;
}

function apply(op) {
  assert(originalApply(target, op), 'Invalid generated operation ' + op);
  ops.push(op);
  webOps.push(op);
}

function save(name, until = ops.length) {
  cases.push({name, seed: target.seed, hard: target.hard, first: target.first, ops: ops.slice(0, until)});
}

function failed(run, tries) {
  return (tries.get(run.day) || 0) >= 3;
}

function retry(run, tries) {
  tries.set(run.day, (tries.get(run.day) || 0) + 1);
  webOps = retryOps(webOps);
  Object.assign(run, R.replay(run.seed, webOps, {hard: run.hard, first: run.first}));
  ops.push(OP.HELP);
}

// Web game.js replays everything up to dawn, retaining prior retries only.
function retryOps(log) {
  const dawn = log.lastIndexOf(OP.LEAVE) + 1;
  let at = dawn;
  while (log[at] === OP.HELP) at++;
  return log.slice(0, at).concat(OP.HELP);
}

// sim5ura.js uses this greedy step and the same pre-8 shop routine.
// Keep production goals during replays; the simulator's experimental goal overrides
// only measure daily capacity and cannot be replayed with unmodified ROM tables.
function play(seed, options, policy, limit, visitShop = run => shop(run, true)) {
  const run = start(seed, options);
  const random = R.rng32(seed * 7 + 1);
  const tries = new Map();
  for (let guard = 0; guard < 40000; guard++) {
    if (run.day >= limit) return true;
    if (run.phase === 'won') {
      if (limit === 8) return true;
      if (run.ura) return false;
      apply(OP.URA);
    } else if (run.phase === 'over') {
      if (run.ura || failed(run, tries)) return false;
      retry(run, tries);
    } else if (run.phase === 'shop') {
      visitShop(run);
    } else if (run.rain > 0 && run.s.tank <= 3) {
      assert(R.rain(run));
    } else {
      policies[policy](run, random);
    }
  }
  throw Error('Replay did not terminate');
}

const priorities = [
  'jar', 'silo', 'gold', 'basket', 'cart', 'pump2', 'lens', 'crow', 'stone',
  'bee', 'tank', 'pump', 'root', 'fert', 'dew', 'spare', 'vane', 'loam', 'net',
];
function longShop(run) {
  for (let rerolls = 0; rerolls <= 4; rerolls++) {
    for (const prefix of priorities) {
      for (const [k, offer] of run.offers.entries()) {
        if (offer.id.startsWith(prefix) && R.canBuy(run, k)) R.buy(run, k);
      }
    }
    const fan = run.offers.length - 1;
    // Spending on a fan late in the budget makes hard days more survivable.
    while (R.canBuy(run, fan) && run.bank >= 24) R.buy(run, fan);
    if (rerolls === 4 || run.bank < R.rerollPrice(run) + 35 || !R.reroll(run)) break;
  }
  R.leave(run);
}

function shopCoverage(run) {
  if (!run.ura) return shop(run, true);
  for (let rerolls = 0; rerolls <= 6; rerolls++) {
    for (let k = 0; k < run.offers.length; k++) {
      const id = run.offers[k].id;
      if ((!coverage.has(id) || !activeCoverage.has(id)) && R.canBuy(run, k)) R.buy(run, k);
    }
    if (rerolls === 6 || run.bank < R.rerollPrice(run) + 35 || !R.reroll(run)) break;
  }
  R.leave(run);
}

function snap(run, ok) {
  const s = run.s;
  return [
    ok ? 1 : 0, run.phase === 'shop' ? R.rerollPrice(run) : 0,
    ...Array.from({length: 36}, (_, i) =>
      [s.kind[i] || 0, s.need[i] || 0, s.fill[i] || 0, s.gold[i] ? 1 : 0]).flat(),
    s.score, s.drawn, s.pops, s.taps, s.chains, s.w, s.n, s.tank, s.best,
    s.p2 || 0, s.bee || 0, s.spared ? 1 : 0,
    run.seed >>> 0, run.total, run.bank, run.interest || 0, run.pops, run.taps, run.ops, run.rerolls || 0,
    run.day, phase.indexOf(run.phase), +run.hard, +run.first, +run.ura, run.help, run.rain, run.best,
    ...R.ITEM_IDS.map(id => run.up[id] || 0),
    ...Array.from({length: 5}, (_, i) => {
      const offer = run.offers?.[i];
      return offer ? [R.ITEM_IDS.indexOf(offer.id), +offer.sold, R.priceOf(run, offer.id), +R.canBuy(run, i)] :
        [255, 0, 0, 0];
    }).flat(),
    run.offers?.length || 0,
  ];
}

for (let i = 1; i <= 200; i++) {
  const seed = i * 2654435761 >>> 0;
  const random = R.rng32(seed ^ 0xBEEFDA00);
  const run = start(seed, {first: i % 4 === 0, hard: i % 3 === 0});
  for (;;) {
    if (run.phase === 'day') policies.random(run, random);
    else if (run.phase === 'shop') shop(run, true);
    else break;
  }
  save('random');
}
for (const [hard, count] of [[false, 15], [true, 5]]) {
  let wins = 0;
  for (let i = 1; wins < count && i <= 80; i++) {
    if (play(i * 7919, {hard, first: i % 3 === 0}, 'planner', 8)) {
      save(hard ? 'planner-hard' : 'planner');
      wins++;
    }
  }
  assert.equal(wins, count, '7-day wins');
}
let longWins = 0;
for (let i = 1; longWins < 5 && i <= 240; i++) {
  const seed = i * 7919;
  activeCoverage = new Set();
  const reached = play(seed, {}, 'greedy', 31, run => {
    if (run.ura) longShop(run);
    else shop(run, true);
  });
  if (reached) {
    save('hundred-day');
    longWins++;
    for (const id of activeCoverage) coverage.add(id);
  }
}
assert.equal(longWins, 5, '100-day mode replays through day 30');
for (let i = 1; i <= 10; i++) {
  const run = start(0xACE10000 + i, {first: true});
  const tries = new Map();
  for (let attempt = 0; attempt < 5; attempt++) {
    for (const at of [5, 5, 10]) assert(R.tap(run, at));
    assert.equal(run.total, 380);
    assert.equal(run.bank, 5);
    while (run.phase === 'day') {
      const at = run.s.need.findIndex((need, cell) => need - run.s.fill[cell] > 1);
      assert(at >= 0 && R.tap(run, at));
    }
    assert.equal(run.phase, 'over');
    retry(run, tries);
    assert.equal(run.total, 0);
    assert.equal(run.bank, 0);
    assert.equal(run.s.tank, 15 + Math.min(3 * (attempt + 1), 9));
  }
  save('loss-retry');
}

for (let i = 1, added = 0; (!added || coverage.size < R.ITEM_IDS.length) && i <= 140; i++) {
  const seed = 900001 + i * 7919;
  activeCoverage = new Set();
  play(seed, {}, 'greedy', 35, shopCoverage);
  if (ops.includes(OP.REROLL) && (!added || [...activeCoverage].some(id => !coverage.has(id)))) {
    save('shop-coverage');
    added++;
    for (const id of activeCoverage) coverage.add(id);
  }
}
assert.equal(coverage.size, R.ITEM_IDS.length, 'missing purchases: ' + R.ITEM_IDS.filter(id => !coverage.has(id)));

const fd = fs.openSync(output, 'w');
const stats = {};
let rerolls = 0;
let maxBank = 0;
for (const item of cases) {
  let run = R.newRun(item.seed, item);
  let log = [];
  const rows = [snap(run, true)];
  for (const op of item.ops) {
    if (op === OP.HELP) {
      assert.equal(run.phase, 'over');
      log = retryOps(log);
      run = R.replay(item.seed, log, item);
      assert(run, 'Web retry failed in ' + item.name);
    } else {
      assert(originalApply(run, op), 'replay failed in ' + item.name);
      log.push(op);
    }
    if (op === OP.REROLL) rerolls++;
    rows.push(snap(run, true));
    maxBank = Math.max(maxBank, run.bank);
  }
  // Test rejected input and unchanged state at the end of every replay.
  item.ops.push(255);
  rows.push(snap(run, originalApply(run, 255)));
  stats[item.name] = (stats[item.name] || 0) + 1;
  fs.writeSync(fd, JSON.stringify({...item, rows}) + '\n');
}
fs.closeSync(fd);
if (balancesFile) {
  const inputs = new Set([0n, 1n, 4n, 5n, 100000n, 347839n, 0xffffffffn, 0x100000000n]);
  for (const scale of [1n, 5n]) for (let k = 47n; k <= 61n; k++) {
    const center = scale << k;
    for (let d = -19n; d <= 19n; d++) inputs.add(center + d);
  }
  const random = R.rng32(0x1556AE01);
  for (let n = 0; n < 100; n++) {
    const hi = BigInt(Math.floor(random() * 0x80000000));
    const lo = BigInt(Math.floor(random() * 0x100000000));
    inputs.add((hi << 32n) + lo);
  }
  const rows = [...inputs].map(input => {
    const balance = Number(input);
    return [input, BigInt(balance), ...[1, 2].map(lv => BigInt(Math.max(2, Math.floor(balance * 0.2 * lv))))]
      .map(String);
  });
  fs.writeFileSync(balancesFile, JSON.stringify(rows));
}
console.log('Web cases: ' + Object.entries(stats).map(([k,v]) => k + '=' + v).join(', '));
console.log('Shop: ' + coverage.size + '/' + R.ITEM_IDS.length + ' item types bought; ' + rerolls + ' rerolls');
console.log('Maximum oracle bank: ' + maxBank);

// A day ends at the first goal crossing. Its final harvest can add at most
// 5 dots per cell, tripled by gold + lens, and doubled for four corners only
// once crow is available. Basket and cart multiply by at most 2 and 3.
let maxScore = 0;
for (let day = 1; day <= R.CFG.uraDays; day++) {
  const n = R.sideOf(day) ** 2;
  const maxDots = Math.max(...R.CFG.needOf) * (2 + R.ITEMS.lens.max) *
    (n + (day > R.CFG.days ? 4 * R.ITEMS.crow.max : 0));
  const maxBonus = (1 + R.ITEMS.basket.max / 2) * (day > R.CFG.days ? 1 + R.ITEMS.cart.max : 1);
  maxScore += R.goalOf({day, hard: true}) + R.CFG.pt * maxDots * n * maxBonus;
}
assert.equal(maxScore, 942089250);
assert(maxScore < 2 ** 32);
console.log('PASS hard + hundred days score upper bound: ' + maxScore);

// Before the winning harvest, earnings are at most 1/5 of the score:
// a single crop earns at most 2, and n >= 2 earns at most 4*n-3
// against at least 10*n*n points. The final harvest and tank are separate.
// Ignore all spending, give every shop the maximum jar interest (including
// the shop after day 7), and bound binary64 rounding upward. Once an integer
// is representable, adding a positive integer delta advances it by at most
// 2*delta, so double daily earnings if they could go beyond 2^53.
const tank = R.tankStart({up: {tank: R.ITEMS.tank.max, silo: R.ITEMS.silo.max}, help: R.CFG.helpMax});
let bankBound = 0n;
for (let day = 1; day < R.CFG.uraDays; day++) {
  const n = R.sideOf(day) ** 2;
  const income = BigInt(Math.ceil(R.goalOf({day, hard: true}) / 5) + n * (2 + R.ITEMS.stone.max) + tank);
  bankBound += bankBound + income > 2n ** 53n ? income * 2n : income;
  // 1.400000000000002 covers rounding the interest and the final sum;
  // the jar's minimum is 2.
  bankBound = (bankBound * 1400000000000002n + 999999999999999n) / 1000000000000000n + 2n;
}
assert(bankBound < 2n ** 62n);
// Below 2^62, binary64 subtraction rounds by at most 256. Charge the
// entire series 3,5,... with that discount at each step to bound the count.
const n = 2100000000n;
assert(n * (n + 2n - 256n) > bankBound);
assert(2n * n + 3n < 2n ** 32n);
console.log('PASS funded rerolls in one shop: fewer than ' + n + '; bank upper bound ' + bankBound);
