/* 裏（8日めから）で、機械が 1日に取れる点を測る。目標の上がり方を決めるため。
   node story/sim5ura.js [回数] [打ち手] [最後の日]
   7日めまでは sim5.js と同じく遊ぶ（やり直しあり）。8日めからは、日ごとに「目標なしで空気が尽きるまで」遊んだ点（その日の力）を測り、
   本当の回はその 7 割を目標にして進める（日が進むほど、持ち物と畑の広さで力がどう伸びるかを見る） */
const R = require('./rules5.js');
const { policies, shop } = require('./sim5.js');
const GAMES = +process.argv[2] || 20, POL = process.argv[3] || 'greedy', LAST = +process.argv[4] || 40;
R.CFG.goal = process.env.GOALS ? JSON.parse(process.env.GOALS) : [500, 700, 1200, 2000, 3300, 5300, 8000, 12000];
if (process.env.SIDE) R.CFG.uraSide = JSON.parse(process.env.SIDE);
if (process.env.TANK) R.CFG.uraTank = JSON.parse(process.env.TANK);
const base = R.CFG.uraGoal;
const step = (run, r) => {
  if (run.rain > 0 && run.s.tank <= 3) return R.rain(run);
  policies[POL](run, r);
};
const cap = {};      // 日 → その日の力の並び
let cleared = 0;
for (let g = 1; g <= GAMES; g++) {
  const seed = g * 7919, run = R.newRun(seed), r = R.rng32(seed * 7 + 1);
  let tries = 0, day = 1, guard = 0;
  while (run.phase !== 'won' && guard++ < 100000) {
    if (run.day !== day) { day = run.day; tries = 0; }
    if (run.phase === 'over') { if (tries++ < 3) { R.apply(run, R.OP.HELP); continue; } break; }
    if (run.phase === 'day') step(run, r); else if (run.phase === 'shop') shop(run, true);
  }
  if (run.phase !== 'won') continue;
  cleared++;
  R.apply(run, R.OP.URA);
  while (run.day < LAST && guard++ < 400000) {
    if (run.phase === 'shop') { shop(run, true); continue; }
    if (run.phase !== 'day') break;
    // その日の力: 目標をとても高くして、尽きるまで
    R.CFG.uraGoal = [[8, 1e12, 1]];
    const t = R.clone(run), rt = R.rng32(seed * 13 + run.day);
    while (t.phase === 'day') step(t, rt);
    const c = t.s.score;
    (cap[run.day] = cap[run.day] || []).push(c);
    // 本当の回は、その日の力の 7 割を目標に
    // （倍率を 1 にすると、baseGoal はどの日も最初の値になる）
    R.CFG.uraGoal = [[8, Math.max(50, Math.floor(c * 0.7 / 50) * 50), 1]];
    const d0 = run.day;
    while (run.phase === 'day') step(run, r);
    R.CFG.uraGoal = base;
    if (run.phase !== 'shop' || run.day !== d0) break;
  }
}
console.log(`${POL}: 7日やりきった ${cleared}/${GAMES}`);
const q = (a, k) => { const s = a.slice().sort((x, y) => x - y); return s[Math.min(s.length - 1, Math.floor(s.length * k))]; };
for (const d of Object.keys(cap).map(Number).sort((a, b) => a - b)) {
  const a = cap[d];
  console.log(`${d}日め（${R.sideOf(d)}×${R.sideOf(d)}、${a.length}回）: 下位25% ${q(a, 0.25)}  中央 ${q(a, 0.5)}  上位25% ${q(a, 0.75)}  上位10% ${q(a, 0.9)}`);
}
