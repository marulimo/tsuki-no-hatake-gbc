// Derive button sequences from the unmodified Web policies and rules.
const assert = require('node:assert/strict');
const path = require('node:path');
const dir = path.join(__dirname, 'oracle');
const R = require(path.join(dir, 'rules5.js'));
const {policies, shop} = require(path.join(dir, 'sim5.js'));
const [seed, last, first = '1'] = process.argv.slice(2).map(Number);
const random = R.rng32(seed * 7 + 1);
const run = R.newRun(seed, {first: Boolean(first)});
const phases = ['day', 'shop', 'won', 'over'];
const operations = [];
let log = [];
function apply(op) {
  const before = [run.day, phases.indexOf(run.phase), run.s.best, run.s.score];
  if (op === R.OP.HELP) {
    // Match the Web result screen: remove today's failed attempt.
    let at = log.lastIndexOf(R.OP.LEAVE) + 1;
    while (log[at] === R.OP.HELP) at++;
    log = log.slice(0, at).concat(R.OP.HELP);
    Object.assign(run, R.replay(seed, log, {first: Boolean(first)}));
  } else {
    assert(R.apply(run, op), 'Operation rejected: ' + op);
    log.push(op);
  }
  operations.push([op, ...before, run.day, phases.indexOf(run.phase), run.s.best, run.s.score, run.s.tank]);
}

for (const [key, code] of Object.entries({
  tap: R.tapOp, rain: () => R.OP.RAIN, buy: i => R.OP.BUY + i,
  leave: () => R.OP.LEAVE, reroll: () => R.OP.REROLL,
})) {
  const original = R[key];
  R[key] = (state, arg) => state === run ? apply(code(arg)) : original(state, arg);
}

if (first) for (const at of [5, 5, 10]) R.tap(run, at);
function visitLongShop() {
  const priorities = ['jar', 'silo', 'gold', 'basket', 'cart', 'pump2', 'lens', 'crow', 'stone',
    'bee', 'tank', 'pump', 'root', 'fert', 'dew', 'spare', 'vane', 'loam', 'net'];
  for (let rerolls = 0; rerolls <= 4; ++rerolls) {
    for (const prefix of priorities) for (const [i, offer] of run.offers.entries()) {
      if (offer.id.startsWith(prefix) && R.canBuy(run, i)) R.buy(run, i);
    }
    const fan = run.offers.length - 1;
    while (R.canBuy(run, fan) && run.bank >= 24) R.buy(run, fan);
    if (rerolls === 4 || run.bank < R.rerollPrice(run) + 35 || !R.canReroll(run)) break;
    R.reroll(run);
  }
  R.leave(run);
}

for (let i = 0; i < 10000; ++i) {
  if (run.day === last && last > 7) break;
  if (run.phase === 'won') {
    if (run.day >= last) break;
    apply(R.OP.URA);
  } else if (run.phase === 'over') {
    if (run.ura || run.help === R.CFG.helpMax) throw Error('Replay lost on day ' + run.day);
    apply(R.OP.HELP);
  } else if (run.phase === 'shop') {
    if (run.ura) visitLongShop();
    else shop(run, true);
  } else if (run.rain && run.s.tank <= 3) {
    R.rain(run);
  } else {
    policies[run.ura ? 'greedy' : 'planner'](run, random);
  }
}
assert.equal(run.day, last);
process.stdout.write(JSON.stringify(operations));
