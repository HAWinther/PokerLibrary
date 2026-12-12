'use strict';
const assert = require('node:assert/strict');
const {GAMES, five, deuceSevenFive, chooseKeep, simulateDraw, showdown, calculate} = require('../dist/engine.js');
const cards = s => s.split(' ').map(c => c === '?' ? null : 'shdc'.indexOf(c[1]) * 13 + '23456789TJQKA'.indexOf(c[0]));
const near = (a, b, e = 1e-10) => assert(Math.abs(a - b) < e, `${a} != ${b}`);
const boards = ['2c 3d 7h Js Qd', 'Kc 6d 8h Ts Qc'].map(cards);
for (let size = 4; size <= 6; size++) {
  const h = size === 4 ? ['As Ah 4s 5h', 'Ks Kh 4h 5s'] : size === 5 ?
    ['As Ah 4s 5h 8c', 'Ks Kh 4h 5s 8d'] : ['As Ah 4s 5h 8c 9c', 'Ks Kh 4h 5s 8d 9d'];
  const s = {game: `omaha${size}_doubleboard`, hands: h.map(cards), boards, dead: []};
  const before = JSON.stringify(s), out = showdown(s), result = calculate(s);
  assert.equal(result.exact, true);
  assert.deepEqual(out.shares, [.5, .5]);
  assert.deepEqual(out.boards.map(b => b.winners), [[0], [1]]);
  assert.deepEqual(result.stats.map(p => p.boardEquity), [[1, 0], [0, 1]]);
  assert.equal(JSON.stringify(s), before);
  // Both boards share a deck and block cards from the other board.
  const missing = {...s, boards: [boards[0].slice(), boards[1].slice()]};
  missing.boards[0][4] = null; missing.boards[1][4] = null;
  const remaining = 52 - size * 2 - 8;
  const exact = calculate(missing);
  assert.equal(exact.total, remaining * (remaining - 1));
  near(exact.stats.reduce((a, p) => a + p.equity, 0), 1);
  exact.stats.forEach(p => near((p.boardEquity[0] + p.boardEquity[1]) / 2, p.equity));
  assert.throws(() => calculate({...s, boards: [boards[0], boards[0]]}));
  assert.throws(() => calculate({...s, boards: [boards[0]]}));
  assert.throws(() => calculate({...s, board: boards[0]}));
}
// Every possible hole pair, including the 5th/6th cards, participates.
for (const size of [5, 6]) {
  const hand = cards(size === 5 ? '2h 3d Qh As Ks' : '2h 3d Qh Jd As Ks');
  const s = {game: `omaha${size}_doubleboard`, hands: [hand, cards(size === 5 ? 'Ah Ad Kh Kd 4c' : 'Ah Ad Kh Kd 4c 5c')],
    boards: ['Qs Js Ts 6d 7c', '2c 3c 4h 8d 9h'].map(cards), dead: []};
  assert.equal(showdown(s).boards[0].scores[0], five(cards('As Ks Qs Js Ts')));
}
// Board 1 ties, board 2 has a sole winner: quartering is accounted for.
const quarter = {game: 'omaha4_doubleboard', hands: ['As Ah 4s 5h', 'Ad Ac Ks Kh'].map(cards),
  boards: ['2c 3d 7h Js Qd', 'Kc 6d 8h Ts Qc'].map(cards), dead: []};
assert.deepEqual(showdown(quarter).shares, [.25, .75]);
assert.equal(calculate(quarter).stats[0].quarter, 1);

// Official Deuce-to-Seven order. Mixed suits unless a flush is intended.
const order = ['Js 7s 4s 3s 2s', '8s 7h 6d 5c 4s', '7s 6h 5d 4c 3s', '5s 5h 5d 6c 3s',
  '2s 2h 7d 6c 5s', 'As 9h 6d 4c 2s', 'As 8h 7d 4c 2s', 'As 5h 4d 3c 2s',
  'Ks Jh 8d 7c 4s', 'Ts 7h 5d 4c 3s', 'Ts 6h 5d 4c 3s', 'Ts 6h 5d 4c 2s',
  '9s 7h 6d 4c 3s', '8s 6h 4d 3c 2s', '7s 6h 4d 3c 2s', '7s 5h 4d 3c 2s'].map(s => deuceSevenFive(cards(s)));
for (let i = 1; i < order.length; i++) assert(order[i] > order[i - 1]);
assert(deuceSevenFive(cards('As 2h 3d 4c 5s')) > deuceSevenFive(cards('2s 3h 4d 5c 6s')));
assert(deuceSevenFive(cards('As 2s 3s 4s 5s')) > deuceSevenFive(cards('2h 3h 4h 5h 6h')));
// Thresholds are rank based, re-evaluated on the actual hand, and discard pairs.
for (const strategy of ['threshold', 'lowdraw']) {
  const hand = cards('2s 2h 3d 7c Kh');
  const keep = chooseKeep(hand, {strategy, maxRank: 7});
  assert.equal(keep.length, 3);
  assert.deepEqual(keep.map(i => hand[i] % 13 + 2).sort((a,b) => a-b), [2, 3, 7]);
}
assert.equal(chooseKeep(cards('2s 3h 4d 5c 6s'), {strategy: 'threshold', maxRank: 8}).length, 5);
assert.equal(chooseKeep(cards('2s 3h 4d 5c 6s'), {strategy: 'lowdraw', maxRank: 8}).length, 4);
assert.equal(chooseKeep(cards('2s 3s 4s 5s 7s'), {strategy: 'lowdraw', maxRank: 8}).length, 4);
assert.equal(chooseKeep(cards('As 2h 3d 4c 5s'), {strategy: 'lowdraw', maxRank: 14}).length, 5);
assert.deepEqual(chooseKeep(cards('2s 3h 4d 7c Kh'), {strategy: 'pat'}), [0, 1, 2, 3, 4]);
assert.deepEqual(chooseKeep(cards('2s 3h 4d 7c Kh'), {strategy: 'discardAll'}), []);

const policies = (strategy, maxRank = 8) => Array.from({length: 3}, () => ({strategy, maxRank}));
const base = {game: 'triple_draw27', hands: ['2s 3h 4d 5c 7s', '2h 3d 4c 5s 8h'].map(cards), dead: [],
  drawRules: [policies('pat'), policies('threshold', 7)], startDraw: 3, seed: 123};
// On the last draw, only player 2 draws one card. Compare MC to enumerating
// every remaining card, respecting all ten original cards as blockers.
const known = new Set(base.hands.flat()), deck = Array.from({length: 52}, (_, i) => i).filter(c => !known.has(c));
let oracle = 0;
for (const c of deck) {
  const h = base.hands.map(h => h.slice()); h[1][4] = c;
  oracle += showdown({...base, hands: h, startDraw: 4}).shares[0];
}
const result = calculate({...base, samples: 12000});
near(result.stats[0].equity, oracle / deck.length, .02);
assert.deepEqual(result.stats.map(p => p.drawCounts), [[0,0,0], [0,0,1]]);
assert.deepEqual(result, calculate({...base, samples: 12000}));
assert.throws(() => calculate({...base, method: 'exact'}));
assert.equal(calculate({...base, startDraw: 4}).exact, true);

// Draw history verifies dynamic thresholds and prevents self-redraw across
// multiple forced reshuffles, while preserving physical deck uniqueness.
const heavy = {game: 'triple_draw27', hands: Array.from({length: 6}, () => Array(5).fill(null)), dead: [51, 50],
  drawRules: Array.from({length: 6}, () => policies('discardAll')), seed: 14};
const before = JSON.stringify(heavy), trace = simulateDraw(heavy);
assert(trace.reshuffles > 0); assert.equal(trace.draws.length, 18);
const history = Array.from({length: 6}, () => new Set());
const current = trace.initialHands.map(h => h.slice());
for (const event of trace.draws) {
  event.discarded.forEach(c => history[event.player].add(c));
  event.drawn.forEach(c => assert(!history[event.player].has(c)));
  current[event.player] = event.hand;
  assert.equal(new Set(current.flat()).size, 30);
  current.flat().forEach(c => assert(!heavy.dead.includes(c)));
}
assert.equal(JSON.stringify(heavy), before);
assert.deepEqual(trace, simulateDraw(heavy));
const stages = {...base, startDraw: 1, seed: 7,
  drawRules: [policies('pat'), [{strategy:'threshold',maxRank:5},{strategy:'threshold',maxRank:7},{strategy:'threshold',maxRank:8}]]};
const dynamic = simulateDraw(stages);
for (const event of dynamic.draws) {
  if (event.player === 0) continue;
  const held = event.draw === 1 ? dynamic.initialHands[1] : dynamic.draws.find(e => e.player === 1 && e.draw === event.draw - 1).hand;
  const keptRanks = event.kept.map(i => held[i] % 13 + 2);
  assert.equal(new Set(keptRanks).size, keptRanks.length);
  assert(keptRanks.every(r => r <= stages.drawRules[1][event.draw - 1].maxRank));
}
for (const invalid of [
  {...base, startDraw:0}, {...base, startDraw:5}, {...base, drawRules:[]},
  {...base, drawRules:[policies('magic'),policies('pat')]},
  {...base, drawRules:[policies('threshold',1),policies('pat')]}
]) assert.throws(() => calculate(invalid));
console.log('Passed: 4/5/6-card double boards, shared deck blocking, last-hole-card pairs, quartering, 2–7 rankings, pair removal, per-draw rank thresholds, Monte Carlo benchmark, seeded traces, and reshuffles.');
