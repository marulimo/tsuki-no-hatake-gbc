/* 月の農園 ものがたり版のルール（v5）。ブラウザと node の両方から使う。
   v4（../rules.js）の畑はそのまま: 4×4、空気を注いで実らせ、実った作物はとなりに空気を吐いて連鎖する。
   足したこと:
   - 7日間。日ごとに目標点があり、届いたらその日は終わり。タンクが空になって届かなければ、そこで終わり
   - まとめて実ったときの空気（n 株で 2n−3、上限なし）は「ボンベ」にたまる。目標に届いたときにタンクに残った分もボンベへ。タンクに戻るのはポンプの分だけ
   - 日と日のあいだに店。ボンベの空気で強化を買う
   - 裏（7日やりきったあと）: 7日めの持ち物のまま 8日めから続ける。畑が広がり（5×5、6×6）、目標が日ごとに上がる。やり直しは無く、空気が尽きたら終わり。100日めまで
   すべて種（seed）と操作の列だけで決まる。操作: 0〜15 = マス 0〜15 に注ぐ、64+i = マス i（16 から）に注ぐ、16 = 送風機を回す、32+k = 店の k 番を買う、40 = 品を入れかえる、
   48 = 店を出る、56 = 負けた日をやり直す、60 = 裏へ進む（7日やりきったあと） */
(function (root) {
  const CFG = {
    w: 4, h: 4, days: 7,
    tank: 15, tankMax: 15,                          // 1日に注げる空気（タンク）。大きいタンクで +3 ずつ
    pt: 10,                                         // 丸1つの点
    goal: [500, 700, 1200, 2000, 3300, 5300, 8000, 12000],   // 添字 0 は「あそびかた」から開く練習の畑
    /* はじめての人の1日め（と練習の畑）は決まった畑から始める。5 のレタスに2回注ぐと実り、10 に1つ注ぐと 10、11、14、15 の4株がいっしょに実る */
    first: { kind: [3, 2, 3, 4, 2, 1, 2, 3, 3, 2, 1, 1, 4, 3, 1, 2], fill: { 10: 1, 11: 1, 14: 1, 15: 2 }, steps: [5, 10] },
    needOf: [0, 2, 3, 4, 5],
    mix: [[5, 4, 2, 0], [4, 4, 3, 1], [3, 4, 3, 2], [2, 3, 4, 3], [1, 3, 4, 4], [1, 2, 4, 5]],
    mixStep: 16,
    offers: 4,                                      // 店に並ぶ数（送風機のほか）
    refundTo: 'bank',                               // まとめて実った分の空気の行き先（'tank' は v4 と同じくタンクへ）
    helpStep: 3, helpMax: 9,                        // 負けた日をやり直すと、その日だけタンク +3（やり直すたびに足す、+9 まで）
    hardGoal: 1.5,                                  // むずかしい（7日やりきると出る）: 目標が 1.5 倍
    uraDays: 100,                                   // 裏の最後の日
    uraSide: [[8, 5], [15, 6]],                     // 裏の畑の一辺: 8日めから 5×5、15日めから 6×6
    /* 裏の目標: [この日から, その日の目標, 1日ごとの倍率]。上から 3 けたに丸める。
       8日めから畑が 5×5 になり店の品が増えるので速く上げ、15日め（6×6）でもう一段上げ、品がそろう 21日めからはゆっくり */
    uraGoal: [[8, 26000, 1.3], [15, 380000, 1.27], [21, 1300000, 1.035]],
  };
  const refundOf = n => n < 2 ? 0 : 2 * n - 3;
  const CROPS = [null,
    { name: 'レタス', art: 'lettuce0' }, { name: 'カブ', art: 'turnip1' }, { name: 'トマト', art: 'tomato0' }, { name: 'かぼちゃ', art: 'pumpkin0' }];
  /* 店の品。lv はいまの段、max は買える段の上限 */
  const ITEMS = {
    tank:  { name: '大きいタンク', max: 3, price: lv => 8 + 5 * lv, text: '1日に注げる空気 +3' },
    pump:  { name: 'ポンプ', max: 2, price: lv => 6 + 4 * lv, text: '3株以上まとめて実ると、タンクに空気が戻る。1段ごとに1つ' },
    gold:  { name: '金の種', max: 3, price: lv => 7 + 4 * lv, text: '金色の作物が出る。金色は丸が2倍の点' },
    rain:  { name: '送風機', max: 1, price: () => 14, text: '好きなときに回す。ドームの風で、畑の全部の作物に空気が1つずつ入る' },
    fert1: { name: 'レタスの肥料', max: 1, price: () => 7, crop: 1, group: 'fert', text: 'レタスが実るのに要る空気 −1。肥料は2種類まで' },
    fert2: { name: 'カブの肥料', max: 1, price: () => 8, crop: 2, group: 'fert', text: 'カブが実るのに要る空気 −1。肥料は2種類まで' },
    fert3: { name: 'トマトの肥料', max: 1, price: () => 9, crop: 3, group: 'fert', text: 'トマトが実るのに要る空気 −1。肥料は2種類まで' },
    fert4: { name: 'かぼちゃの肥料', max: 1, price: () => 10, crop: 4, group: 'fert', text: 'かぼちゃが実るのに要る空気 −1。肥料は2種類まで' },
    root1: { name: 'レタスの長い根', max: 1, price: () => 9, crop: 1, group: 'root', text: 'レタスが実ると、斜めのとなりにも空気を吐く。長い根は1種類だけ' },
    root2: { name: 'カブの長い根', max: 1, price: () => 10, crop: 2, group: 'root', text: 'カブが実ると、斜めのとなりにも空気を吐く。長い根は1種類だけ' },
    root3: { name: 'トマトの長い根', max: 1, price: () => 11, crop: 3, group: 'root', text: 'トマトが実ると、斜めのとなりにも空気を吐く。長い根は1種類だけ' },
    root4: { name: 'かぼちゃの長い根', max: 1, price: () => 12, crop: 4, group: 'root', text: 'かぼちゃが実ると、斜めのとなりにも空気を吐く。長い根は1種類だけ' },
    spare:  { name: '予備のボンベ', max: 2, price: lv => 7 + 5 * lv, text: 'タンクが空になったら、その日1度だけ空気 +5（2段めで +10）' },
    dew:    { name: '朝つゆ', max: 1, price: () => 18, text: '日のはじめ、どの作物にも空気が1つ入っている' },
    basket: { name: '収穫かご', max: 2, price: lv => 8 + 5 * lv, text: 'いちどに5株以上実ると、点が1.5倍（2段めで2倍）' },
    jar:    { name: 'ちょ金びん', max: 2, price: lv => 6 + 4 * lv, text: '店に来るたび、ボンベの空気が2割ふえる（2段めで4割。少なくとも2）' },
    lens:   { name: '虫めがね', max: 1, price: () => 10, needs: 'gold', text: '金色の作物の丸が3倍の点（ふつうは2倍）。金の種を持っているときだけ並ぶ' },
    /* ここから下は、月で百日（8日めから）の店にだけ並ぶ（ura: true）。7日めまでの店の並びは変わらない */
    silo:  { name: '空気の倉', ura: true, max: 2, price: lv => 16 + 10 * lv, text: '1日に注げる空気 +5' },
    pump2: { name: '二連ポンプ', ura: true, max: 2, price: lv => 14 + 8 * lv, text: '6株以上まとめて実ると、タンクに空気が2つ戻る。1日に3回まで（2段めで6回）' },
    bee:   { name: 'ミツバチの巣箱', ura: true, max: 2, price: lv => 14 + 8 * lv, text: '3株以上まとめて実ると、いちばん実りに近い作物に空気が1つ入る。1日に5回まで（2段めで10回）' },
    crow:  { name: 'かかし', ura: true, max: 1, price: () => 18, text: '畑の四すみの作物は、丸が2倍の点' },
    cart:  { name: '荷車', ura: true, max: 2, price: lv => 16 + 10 * lv, text: 'いちどに10株以上実ると、点が2倍（2段めで3倍）。収穫かごの分にかけ合わさる' },
    vane:  { name: '風ぐるま', ura: true, max: 1, price: () => 20, text: '送風機を2つまで持てる' },
    loam:  { name: 'ふかふかの土', ura: true, max: 1, price: lv => 14 + 8 * lv, text: '肥料を、もう1種類買える' },
    net:   { name: '根っこの網', ura: true, max: 1, price: lv => 16 + 8 * lv, text: '長い根を、もう1種類買える' },
    stone: { name: '月の石', ura: true, max: 2, price: lv => 12 + 8 * lv, needs: 'gold', text: '金色の作物が実るたび、ボンベに空気 +1（2段めで +2）。金の種を持っているときだけ並ぶ' },
  };
  const ITEM_IDS = Object.keys(ITEMS);
  const GROUP_MAX = { fert: 2, root: 1 };           // 肥料は2種類まで、長い根は1種類まで（月で百日の「ふかふかの土」「根っこの網」で増える）
  const groupMax = (run, g) => GROUP_MAX[g] + (g === 'fert' ? lv(run, 'loam') : g === 'root' ? lv(run, 'net') : 0);
  const rainMax = run => ITEMS.rain.max + lv(run, 'vane');
  const PRICE_STEP = 2;                             // 強化を1つ買うごとに、ほかの強化も高くなる
  const OP = { RAIN: 16, BUY: 32, REROLL: 40, LEAVE: 48, HELP: 56, URA: 60, TAP_HI: 64 };   // HELP: 負けた日をやり直す（その日のタンク +3、+9 まで。畑はその日のはじめに戻る）。URA: 裏へ進む
  /* マスに注ぐ操作の数。0〜15 はそのまま、16 から先は 64+i（ほかの操作の数と重ならないように） */
  const tapOp = i => i < 16 ? i : OP.TAP_HI + i;
  const opTap = op => op >= 0 && op < 16 ? op : op >= OP.TAP_HI + 16 && op < 256 ? op - OP.TAP_HI : -1;

  function rng32(seed) {
    let a = seed >>> 0;
    return function () {
      a |= 0; a = a + 0x6D2B79F5 | 0;
      let t = Math.imul(a ^ a >>> 15, 1 | a);
      t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t;
      return ((t ^ t >>> 14) >>> 0) / 4294967296;
    };
  }
  const N = CFG.w * CFG.h;                         // 7日めまでの畑のマスの数（裏では日ごとに sideOf で決まる）
  const lv = (run, id) => run.up[id] || 0;
  const needOf = (run, k) => Math.max(1, CFG.needOf[k] - lv(run, 'fert' + k));
  /* その日の畑の一辺 */
  function sideOf(d) { let w = CFG.w; for (const [from, side] of CFG.uraSide) if (d >= from) w = side; return w; }
  const tankStart = run => CFG.tank + 3 * lv(run, 'tank') + 5 * lv(run, 'silo') + (run.help || 0);
  const lastDay = run => run.ura ? CFG.uraDays : CFG.days;
  /* 目標の点。裏は 8日めから日ごとに上がる */
  function baseGoal(d) {
    if (d <= CFG.days) return CFG.goal[d];
    let seg = CFG.uraGoal[0]; for (const g of CFG.uraGoal) if (d >= g[0]) seg = g;
    const v = seg[1] * Math.pow(seg[2], d - seg[0]), unit = Math.pow(10, Math.max(1, Math.floor(Math.log10(v)) - 2));
    return Math.round(v / unit) * unit;
  }
  const goalOf = (run, d = run.day) => run.hard ? Math.round(baseGoal(d) * CFG.hardGoal / 50) * 50 : baseGoal(d);
  const tankMax = run => CFG.refundTo === 'bank' ? tankStart(run) : CFG.tankMax + 4 * lv(run, 'tank');
  function stage(run) { const s = run.s; return Math.min(CFG.mix.length - 1, Math.floor(s.pops / CFG.mixStep) + Math.max(0, (run.day - 1) >> 1)); }
  /* その日の n 番目に出る作物（種、日、番号だけで決まる） */
  function draw(run) {
    const s = run.s;
    const r = rng32(Math.imul(run.seed + 1, 2654435761) ^ Math.imul(s.drawn + 1, 40503) ^ Math.imul(run.day, 374761393)); r(); s.drawn++;
    const m = CFG.mix[stage(run)], tot = m.reduce((a, b) => a + b, 0);
    let x = r() * tot, k = 4;
    for (let i = 0; i < 4; i++) { x -= m[i]; if (x < 0) { k = i + 1; break; } }
    const gold = r() < 0.1 * lv(run, 'gold');
    return { k, gold };
  }
  function plant(run, i) { const s = run.s, d = draw(run); s.kind[i] = d.k; s.gold[i] = d.gold; s.need[i] = needOf(run, d.k); s.fill[i] = 0; return d; }
  function startDay(run) {
    const w = sideOf(run.day);
    run.s = { w, h: w, n: w * w, drawn: 0, kind: [], need: [], fill: [], gold: [], tank: tankStart(run), score: 0, pops: 0, taps: 0, best: 0, chains: 0 };
    for (let i = 0; i < run.s.n; i++) plant(run, i);
    if (run.first && run.day <= 1) for (let i = 0; i < N; i++) {
      const k = CFG.first.kind[i]; run.s.kind[i] = k; run.s.need[i] = needOf(run, k); run.s.fill[i] = CFG.first.fill[i] || 0; run.s.gold[i] = false;
    }
    if (lv(run, 'dew')) for (let i = 0; i < run.s.n; i++) run.s.fill[i] = Math.min(1, run.s.need[i] - 1);
    run.phase = 'day'; run.offers = null;
  }
  function newRun(seed, opts = {}) {
    const run = { seed, hard: !!opts.hard, first: !!opts.first, help: 0, day: 1, bank: 0, total: 0, up: {}, rain: 0, phase: 'day', s: null, offers: null, best: 0, pops: 0, taps: 0, ops: 0, ura: false };
    startDay(run);
    return run;
  }
  function clone(run) {
    const s = run.s;
    return Object.assign({}, run, { up: Object.assign({}, run.up), offers: run.offers && run.offers.map(o => Object.assign({}, o)),
      s: Object.assign({}, s, { kind: s.kind.slice(), need: s.need.slice(), fill: s.fill.slice(), gold: s.gold.slice() }) });
  }
  function neighbors(run, i) {
    const W = run.s.w, H = run.s.h, x = i % W, y = Math.floor(i / W), out = [];
    const diag = lv(run, 'root' + run.s.kind[i]) > 0;
    for (let dy = -1; dy <= 1; dy++) for (let dx = -1; dx <= 1; dx++) {
      if (!dx && !dy) continue;
      if (dx && dy && !diag) continue;
      const nx = x + dx, ny = y + dy;
      if (nx >= 0 && nx < W && ny >= 0 && ny < H) out.push(ny * W + nx);
    }
    return out;
  }
  const left = (run, i) => run.s.need[i] - run.s.fill[i];

  /* 実るマスの最初の波から、連鎖を最後まで進める（tap と送風機で共通）。起きたことを ev に書く */
  function resolve(run, ev, first) {
    const s = run.s, gone = new Set();
    let wave = first;
    while (wave.length) {
      ev.waves.push(wave); wave.forEach(c => gone.add(c));
      const puffs = [], next = [];
      for (const c of wave) for (const n of neighbors(run, c)) {
        if (gone.has(n)) continue;
        puffs.push({ from: c, to: n }); s.fill[n]++;
        if (left(run, n) <= 0 && !next.includes(n) && !wave.includes(n)) next.push(n);
      }
      ev.puffs.push(puffs); wave = next;
    }
    ev.count = gone.size;
    if (!ev.count) return;
    const corner = c => lv(run, 'crow') && (c % s.w === 0 || c % s.w === s.w - 1) && (c < s.w || c >= s.n - s.w);
    for (const c of gone) { ev.base += s.need[c] * (s.gold[c] ? 2 + lv(run, 'lens') : 1) * (corner(c) ? 2 : 1); if (s.gold[c]) ev.golds++; }
    ev.bonus = (ev.count >= 5 ? 1 + 0.5 * lv(run, 'basket') : 1) * (ev.count >= 10 ? 1 + lv(run, 'cart') : 1);
    ev.gain = Math.round(CFG.pt * ev.base * ev.count * ev.bonus);
    s.score += ev.gain; run.total += ev.gain; s.pops += ev.count; run.pops += ev.count; s.chains++;
    if (ev.count > s.best) s.best = ev.count;
    if (ev.count > run.best) run.best = ev.count;
    if (CFG.refundTo === 'bank') {
      /* まとめて実った分の空気はボンベへ。タンクに戻るのはポンプの分だけ */
      ev.over = refundOf(ev.count);
      ev.refund = Math.min(tankMax(run) - s.tank, (ev.count >= 3 ? lv(run, 'pump') : 0) + (ev.count >= 6 && (s.p2 || 0) < 3 * lv(run, 'pump2') ? 2 : 0));
      if (ev.count >= 6 && (s.p2 || 0) < 3 * lv(run, 'pump2')) s.p2 = (s.p2 || 0) + 1;
      ev.stone = ev.golds * lv(run, 'stone');
      s.tank += ev.refund; run.bank += ev.over + ev.stone;
    } else {
      ev.refund = refundOf(ev.count) + (ev.count >= 3 ? lv(run, 'pump') : 0);
      const room = tankMax(run) - s.tank, into = Math.min(room, ev.refund);
      s.tank += into; ev.over = ev.refund - into; run.bank += ev.over;
    }
    for (const c of [...gone].sort((a, b) => a - b)) { const d = plant(run, c); ev.fresh.push({ i: c, kind: d.k, gold: d.gold, need: s.need[c] }); }
    /* ミツバチ: 植えかえたあとの畑で、あと2つ以上で実る作物のうち、いちばん実りに近い物（同じなら番号の小さいほう）に1つ。実らせはしない */
    if (ev.count >= 3 && (s.bee || 0) < 5 * lv(run, 'bee')) {
      s.bee = (s.bee || 0) + 1;
      let at = -1; for (let i = 0; i < s.n; i++) if (left(run, i) >= 2 && (at < 0 || left(run, i) < left(run, at))) at = i;
      if (at >= 0) { s.fill[at]++; ev.bees.push(at); }
    }
  }
  /* 日の終わりを決める: 目標に届いたら、残りの空気をボンベへ。届かずにタンクが空なら、ここで終わり */
  function closeDay(run, ev) {
    const s = run.s;
    if (s.score >= goalOf(run)) {
      ev.clear = true; ev.saved = s.tank; run.bank += s.tank;
      if (run.day >= lastDay(run)) run.phase = 'won';
      else {
        run.interest = lv(run, 'jar') ? Math.max(2, Math.floor(run.bank * 0.2 * lv(run, 'jar'))) : 0; run.bank += run.interest;
        run.phase = 'shop'; run.rerolls = 0; run.offers = makeOffers(run);
      }
    } else if (s.tank <= 0) {
      const sp = 5 * lv(run, 'spare');
      if (sp && !s.spared) { s.spared = true; s.tank += sp; ev.spare = sp; }
      else { run.phase = 'over'; ev.lost = true; }
    }
  }
  const newEv = (i) => ({ i, waves: [], puffs: [], count: 0, base: 0, golds: 0, bonus: 1, gain: 0, refund: 0, over: 0, fresh: [], clear: false, saved: 0, lost: false, spare: 0, bees: [], stone: 0 });
  /* マス i に空気を1つ注ぐ */
  function tap(run, i) {
    if (run.phase !== 'day' || !(i >= 0 && i < run.s.n)) return null;
    const s = run.s; if (s.tank < 1) return null;
    const ev = newEv(i);
    s.tank--; s.taps++; run.taps++; run.ops++; s.fill[i]++;
    resolve(run, ev, left(run, i) <= 0 ? [i] : []);
    closeDay(run, ev);
    return ev;
  }
  /* 送風機（中の名前は rain のまま）: 全部の作物に空気を1つずつ。タンクの空気は使わない */
  function rain(run) {
    if (run.phase !== 'day' || run.rain < 1) return null;
    const s = run.s, ev = newEv(-1); ev.rain = true;
    run.rain--; run.ops++;
    for (let i = 0; i < s.n; i++) s.fill[i]++;
    const first = []; for (let i = 0; i < s.n; i++) if (left(run, i) <= 0) first.push(i);
    resolve(run, ev, first);
    closeDay(run, ev);
    return ev;
  }
  /* 店に並ぶ品（種と日で決まる）。上限まで買った物は出さない。送風機は毎回いちばん下に出す */
  function makeOffers(run, avoid) {
    const r = rng32(Math.imul(run.seed + 7, 2246822519) ^ Math.imul(run.day + 1, 3266489917) ^ Math.imul((run.rerolls || 0) + 1, 668265263));
    const all = ITEM_IDS.filter(id => id !== 'rain' && open(run, id)), out = [];
    /* 引く順: ①さっき並んでいなかった品で、まだ並べていない仲間 ②さっき並んでいなかった品 ③残り */
    const fam = id => ITEMS[id].group || id;
    const tiers = [id => !(avoid && avoid.has(id)) && !out.some(o => fam(o.id) === fam(id)), id => !(avoid && avoid.has(id)), () => true];
    for (const ok of tiers) {
      let pool = all.filter(id => ok(id) && !out.some(o => o.id === id));
      while (out.length < CFG.offers && pool.length) {
        const k = Math.floor(r() * pool.length); out.push({ id: pool[k], sold: false });
        pool = all.filter(id => ok(id) && !out.some(o => o.id === id));
      }
    }
    out.push({ id: 'rain', sold: false });
    return out;
  }
  const owned = run => ITEM_IDS.reduce((a, id) => a + (id === 'rain' ? 0 : lv(run, id)), 0);
  const groupCount = (run, g) => ITEM_IDS.filter(id => ITEMS[id].group === g && lv(run, id) > 0).length;
  /* まだ買える品か（段の上限と、仲間の数の上限） */
  function open(run, id) {
    const it = ITEMS[id];
    if (lv(run, id) >= it.max) return false;
    if (it.ura && !run.ura) return false;
    if (it.group && lv(run, id) === 0 && groupCount(run, it.group) >= groupMax(run, it.group)) return false;
    if (it.needs && !lv(run, it.needs)) return false;
    return true;
  }
  function priceOf(run, id) { return id === 'rain' ? ITEMS.rain.price() : ITEMS[id].price(lv(run, id)) + PRICE_STEP * owned(run); }
  function canBuy(run, k) {
    if (run.phase !== 'shop' || !run.offers || !run.offers[k]) return false;
    const o = run.offers[k], id = o.id;
    if (o.sold) return false;
    if (id === 'rain' ? run.rain >= rainMax(run) : !open(run, id)) return false;
    return run.bank >= priceOf(run, id);
  }
  function buy(run, k) {
    if (!canBuy(run, k)) return false;
    const o = run.offers[k], id = o.id;
    run.bank -= priceOf(run, id); run.ops++;
    if (id === 'rain') run.rain++; else { run.up[id] = lv(run, id) + 1; o.sold = true; }
    return true;
  }
  /* 品を入れかえる（買っていない品が新しくなる。送風機はそのまま）。1回ごとに高くなる。
     いま並んでいない品で、まだ買える物が無いときは入れかえられない */
  const rerollPrice = run => 3 + 2 * (run.rerolls || 0);
  function canReroll(run) {
    if (run.phase !== 'shop' || !run.offers) return false;
    const shown = new Set(run.offers.filter(o => !o.sold).map(o => o.id));
    return ITEM_IDS.some(id => id !== 'rain' && open(run, id) && !shown.has(id));
  }
  function reroll(run) {
    if (!canReroll(run) || run.bank < rerollPrice(run)) return false;
    run.bank -= rerollPrice(run); run.rerolls = (run.rerolls || 0) + 1; run.ops++;
    const rain = run.offers.find(o => o.id === 'rain'), shown = new Set(run.offers.filter(o => !o.sold).map(o => o.id));
    run.offers = makeOffers(run, shown); if (rain) run.offers[run.offers.length - 1] = rain;
    return true;
  }
  /* 負けた日のやり直し。操作の列に入れて残す（つぎの日へ進んだあとも、なぞり直すと同じ回になるように） */
  function help(run) {
    if (run.ura || run.phase !== 'day' && run.phase !== 'over') return false;      // 裏はやり直せない
    run.help = Math.min(CFG.helpMax, (run.help || 0) + CFG.helpStep); startDay(run);
    return true;
  }
  /* 裏へ進む: 7日やりきった回を、持ち物そのままで続ける。まず店から（8日めの前） */
  function ura(run) {
    if (run.ura || run.phase !== 'won' || run.day !== CFG.days) return false;
    run.ura = true; run.ops++;
    run.interest = lv(run, 'jar') ? Math.max(2, Math.floor(run.bank * 0.2 * lv(run, 'jar'))) : 0; run.bank += run.interest;
    run.phase = 'shop'; run.rerolls = 0; run.offers = makeOffers(run);
    return true;
  }
  function leave(run) {
    if (run.phase !== 'shop') return false;
    run.day++; run.ops++; run.help = 0; startDay(run);
    return true;
  }
  /* 操作の列（数の配列）で最初から遊び直す。ルールどおりでない並びなら null */
  function apply(run, op) {
    const i = opTap(op);
    if (i >= 0) return !!tap(run, i);
    if (op === OP.RAIN) return !!rain(run);
    if (op >= OP.BUY && op < OP.BUY + 8) return buy(run, op - OP.BUY);
    if (op === OP.REROLL) return reroll(run);
    if (op === OP.LEAVE) return leave(run);
    if (op === OP.HELP) return help(run);
    if (op === OP.URA) return ura(run);
    return false;
  }
  /* opts.hard: むずかしい。opts.first: 1日めを決まった畑で始める（はじめての人）。opts.help（前の形の保存だけ。いまは OP.HELP を列に入れる）: いまの日（最後の「店を出る」の後）をやり直したときの、足したタンク */
  function replay(seed, ops, opts = {}) {
    const run = newRun(seed, opts), k = ops.lastIndexOf(OP.LEAVE);
    for (let j = 0; j <= k; j++) if (!apply(run, ops[j])) return null;
    if (opts.help) { run.help = opts.help; startDay(run); }
    for (let j = k + 1; j < ops.length; j++) if (!apply(run, ops[j])) return null;
    return run;
  }
  /* マス i が実るまで注いだら、いちどに何株 実るか（先を読む。状態は変えない） */
  function preview(run, i) {
    const t = clone(run), cost = left(run, i);
    if (cost > t.s.tank) return { cost, count: 0, can: false };
    let ev; for (let k = 0; k < cost; k++) ev = tap(t, i);
    return { cost, count: ev ? ev.count : 0, gain: ev ? ev.gain : 0, can: !!ev };
  }
  const api = { CFG, CROPS, ITEMS, ITEM_IDS, OP, N, newRun, startDay, clone, tap, rain, buy, canBuy, priceOf, leave, reroll, rerollPrice, canReroll, apply, replay, preview,
    neighbors, left, stage, rng32, refundOf, tankMax, tankStart, groupMax, rainMax, goalOf, needOf, lv, open, owned, ura, sideOf, lastDay, tapOp, opTap };
  if (typeof module !== 'undefined' && module.exports) module.exports = api; else root.Rules5 = api;
})(typeof self !== 'undefined' ? self : this);
