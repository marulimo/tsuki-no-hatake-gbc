/* ものがたり版（rules5.js）を機械に遊ばせて、何日めまで届くかを見る。
   node story/sim5.js [回数] [設定の上書きJSON]
   打ち手: random（でたらめ）、greedy（いま実らせていちばん多く実る物）、planner（2つまで仕込んでから実らせる。空気あたりの得で選ぶ）
   店: 買える物を、安い順でなく「タンク → ポンプ → 根 → 肥料 → 金 → 雨」の順に買えるだけ買う（雨は 2 つまで）
   RETRY=1: 負けた日を 3 回までやり直す（人と同じく、その日のタンク +3 ずつ）
   URA=1: 7日やりきったら裏へ進み、空気が尽きるまで続ける（裏は planner を 1 手の仕込みまでにして速くする） */
const R = require('./rules5.js');
const GAMES = +process.argv[2] || 100;
if (require.main === module && process.argv[3]) Object.assign(R.CFG, JSON.parse(process.argv[3]));
if (require.main === module && process.argv[4]) { const keep = process.argv[4].split(','); for (const id of R.ITEM_IDS) if (!keep.some(k => id.startsWith(k))) R.ITEMS[id].max = 0; }
const POLS = process.env.POLS ? process.env.POLS.split(',') : null;
const RETRY = !!process.env.RETRY, URA = !!process.env.URA;

function tryPop(run, i) {
  const t = R.clone(run), cost = R.left(run, i);
  if (cost > t.s.tank) return null;
  let ev; for (let k = 0; k < cost; k++) ev = R.tap(t, i);
  return ev ? { t, ev, cost, i } : null;
}
const policies = {
  random(run, r) { R.tap(run, Math.floor(r() * run.s.n)); },
  greedy(run, r) {
    const N = run.s.n; let best = null;
    for (let i = 0; i < N; i++) { const p = tryPop(run, i); if (!p) continue; const v = p.ev.count * 10 - p.cost + r() * 0.1; if (!best || v > best.v) best = { v, p }; }
    if (!best) return R.tap(run, Math.floor(r() * N));
    for (let k = 0; k < best.p.cost && run.phase === 'day'; k++) R.tap(run, best.p.i);
  },
  planner(run, r) {
    const N = run.s.n, deep = N <= 16; let best = null;
    const consider = (pre, p) => {
      const cost = p.cost + pre.length, net = p.ev.refund + p.ev.over - cost;
      const v = net * 3 + p.ev.gain * 0.015 + (p.ev.clear ? 1000 + p.ev.saved * 3 : 0) + r() * 0.01;
      if (!best || v > best.v) best = { v, pre, p };
    };
    for (let i = 0; i < N; i++) { const p = tryPop(run, i); if (p) consider([], p); }
    for (let a = 0; a < N; a++) {
      if (R.left(run, a) <= 1 || run.s.tank < 2) continue;
      const t = R.clone(run); R.tap(t, a); if (t.phase !== 'day') continue;
      for (let i = 0; i < N; i++) { const p = tryPop(t, i); if (p) consider([a], p); }
      if (deep) for (let b = a; b < N; b++) {
        if (R.left(t, b) <= 1 || t.s.tank < 2) continue;
        const u = R.clone(t); R.tap(u, b); if (u.phase !== 'day') continue;
        for (let i = 0; i < N; i++) { const p = tryPop(u, i); if (p) consider([a, b], p); }
      }
    }
    if (!best) return R.tap(run, Math.floor(r() * N));
    for (const a of best.pre) { if (run.phase !== 'day') return; R.tap(run, a); }
    for (let k = 0; k < best.p.cost && run.phase === 'day'; k++) R.tap(run, best.p.i);
  },
};
const ORDER = (process.env.ORDER || 'tank,pump,root,fert,gold,rain').split(',');
function shop(run, buyIt) {
  if (buyIt) {
    for (const pre of ORDER) for (let k = 0; k < run.offers.length; k++) {
      const id = run.offers[k].id; if (!id.startsWith(pre)) continue;
      if (id === 'rain') { while (run.rain < 2 && R.canBuy(run, k)) R.buy(run, k); }
      else if (R.canBuy(run, k)) R.buy(run, k);
    }
  }
  R.leave(run);
}
function play(seed, pol, buyIt) {
  const run = R.newRun(seed), r = R.rng32(seed * 7 + 1), days = [];
  let guard = 0, tries = 0, day = 1;
  run.retries = 0;
  while (guard++ < 200000) {
    if (run.day !== day) { day = run.day; tries = 0; }
    if (run.phase === 'over' && RETRY && !run.ura && tries < 3) { tries++; run.retries++; R.apply(run, R.OP.HELP); continue; }
    if (run.phase === 'won' && URA && !run.ura) { R.apply(run, R.OP.URA); continue; }
    if (run.phase === 'day') {
      // 雨雲: タンクが3以下で、まだ目標に遠いとき
      if (run.rain > 0 && run.s.tank <= 3) { R.rain(run); continue; }
      policies[pol](run, r);
    } else if (run.phase === 'shop') { days.push({ taps: run.s.taps, bank: run.bank }); shop(run, buyIt); }
    else break;
  }
  if (run.phase !== 'shop') days.push({ taps: run.s.taps, bank: run.bank });
  return { run, days };
}
module.exports = { play, policies, shop };
if (require.main === module) {
const avg = a => a.reduce((x, y) => x + y, 0) / a.length;
console.log('目標', R.CFG.goal.slice(1).join(' / '));
for (const [pol, buyIt] of [['random', true], ['greedy', true], ['planner', false], ['planner', true]].filter(([p, b]) => !POLS || POLS.includes(p + (b ? '+' : '')))) {
  const reach = Array(R.CFG.days + 2).fill(0), taps = [], totals = [], bests = [], bankAt = [], retries = [], ura = [];
  for (let g = 1; g <= GAMES; g++) {
    const { run, days } = play(g * 7919, pol, buyIt);
    const d = run.ura || run.phase === 'won' ? R.CFG.days + 1 : run.day;
    reach[d]++; totals.push(run.total); bests.push(run.best); taps.push(...days.slice(0, 7).map(x => x.taps)); bankAt.push(days[0] ? days[0].bank : 0); retries.push(run.retries);
    if (run.ura) ura.push(run.phase === 'won' ? R.CFG.uraDays + 1 : run.day);
  }
  const line = []; let acc = GAMES;
  for (let d = 1; d <= R.CFG.days; d++) { line.push(`${d}日め ${Math.round(acc / GAMES * 100)}%`); acc -= reach[d]; }
  line.push(`7日やりきる ${Math.round(reach[R.CFG.days + 1] / GAMES * 100)}%`);
  console.log(`${pol}${buyIt ? '+店' : '　　'}  ${line.join('  ')}  | 1日の注ぎ ${avg(taps).toFixed(0)}  最多 ${avg(bests).toFixed(1)}  1日めのボンベ ${avg(bankAt).toFixed(1)}${RETRY ? `  やり直し ${avg(retries).toFixed(1)}回` : ''}`);
  if (ura.length) {
    const q = ura.slice().sort((a, b) => a - b), at = k => q[Math.min(q.length - 1, Math.floor(q.length * k))];
    console.log(`  裏で尽きた日（${ura.length}回）: 中央 ${at(0.5)}日め  上位25% ${at(0.75)}日め  上位10% ${at(0.9)}日め  最高 ${q[q.length - 1]}日め`);
  }
}
}
