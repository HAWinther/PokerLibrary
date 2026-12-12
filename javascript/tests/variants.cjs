'use strict';
const assert = require('node:assert/strict');
const {GAMES, EXACT_LIMIT, lowFive, five, rank, evaluate, showdown, calculate, validate} = require('../dist/engine.js');
function cards(text) {
  if (!text) return [];
  return text.split(' ').map(c => c === '?' ? null : 'shdc'.indexOf(c[1]) * 13 + '23456789TJQKA'.indexOf(c[0]));
}
const near = (a, b, e = 1e-10) => assert(Math.abs(a - b) < e, `${a} != ${b}`);
const scenario = (game, hands, board = '') => ({game, hands: hands.map(cards), board: cards(board), dead: []});
const shares = s => showdown(s).shares;
assert.equal(Object.keys(GAMES).length, 17);

// Official Razz ordering, weakest to strongest, including paired hands.
const razzOrder = [
  '3s 3h 3d 5s 5h', 'Ks Kh 4d 3c 2s', '2s 2h 7d 6c 5s',
  'As Ah Td 9c 8s', 'Ks Qh Jd Tc 9s', 'Ks Qh Jd Tc 7s',
  '9s 8h 7d 6c 5s', '9s 7h 6d 5c 3s', '9s 7h 6d 5c As',
  '6s 5h 4d 3c 2s', '6s 4h 3d 2c As', '5s 4h 3d 2c As'
].map(c => lowFive(cards(c)));
for (let i = 1; i < razzOrder.length; i++) assert(razzOrder[i] > razzOrder[i - 1]);
assert.equal(lowFive(cards('As 2s 3s 4s 5s')), lowFive(cards('Ah 2d 3c 4h 5d')));
assert(lowFive(cards('As Ah 2d 3c 4s')) > lowFive(cards('2s 2h Ad 3c 4s')));
assert(lowFive(cards('As Ah 2d 3c 4s')) > lowFive(cards('As Ah 2d 3c 5s')));
const lowCategories = [
  'Ks Kh Kd Kc Qs', 'Ks Kh Kd Qs Qh', 'Ks Kh Kd Js Ts',
  'Ks Kh Qs Qh Js', 'Ks Kh Qs Js Ts', 'Ks Qh Jd Tc 9s'
].map(c => lowFive(cards(c)));
for (let i = 1; i < lowCategories.length; i++) assert(lowCategories[i] > lowCategories[i - 1]);
assert.equal(lowFive(cards('As 2h 3d 4c 8s'), 8) !== null, true);
assert.equal(lowFive(cards('As 2h 3d 4c 9s'), 8), null);
assert.equal(lowFive(cards('As Ah 2d 3c 4s'), 8), null);

// Stud high: five of seven, no community cards. Two pairs of aces are not a flush.
const stud = scenario('stud', ['As Ks Qs Js Ts 2h 3d', 'Ah Ad Ac Kh Kd 4c 5c']);
assert.deepEqual(shares(stud), [1, 0]);
assert.equal(rank(stud.hands[0], [], 'stud'), five(cards('As Ks Qs Js Ts')));
const studTie = scenario('stud', ['As Kh Qd Jc Ts 2h 3h', 'Ah Kd Qc Js Th 4h 5h']);
assert.deepEqual(shares(studTie), [.5, .5]);

// Razz: ace-low, no eight qualifier; an unpaired king-low beats any pair.
const razz = scenario('razz', ['As 2s 3s 4s 5s Kh Qd', 'Ah 2h 3h 4h 6h Kd Qc']);
assert.deepEqual(shares(razz), [1, 0]);
const kingRazz = scenario('razz', ['Ks Qh Jd Tc 9s Kh Qd', 'As Ah 2d 3c 4s Ad Ac']);
assert.deepEqual(shares(kingRazz), [1, 0]);
assert.deepEqual(shares({...studTie, game: 'razz'}), [1, 0]); // Both J-T-A lows; 3-2 beats 5-4.
const razzTie = scenario('razz', ['As 2s 3s 4s 5s Kh Qd', 'Ah 2h 3h 4h 5h Kd Qc']);
assert.deepEqual(shares(razzTie), [.5, .5]);

// Omaha Hi-Lo: independent high and low hole-card pairs. A wheel board
// alone does not make a low; the player must use exactly two hole cards.
const independent = scenario('omaha_hilo', ['As 2s Kh Kd', 'Ah 6h Qs Jd'], '3c 4d 8h Ks Kc');
let out = showdown(independent);
assert.deepEqual(out.shares, [1, 0]);
assert.equal(out.scores[0].high, five(cards('Kh Kd Ks Kc 8h')));
assert.equal(out.scores[0].low, lowFive(cards('As 2s 3c 4d 8h'), 8));
const boardLowOnly = scenario('omaha_hilo', ['Kh Kd Qh Qd', 'Jh Jd Th Td'], 'As 2s 3c 4c 5h');
assert.equal(showdown(boardLowOnly).lowWinners.length, 0);
const oneLowHole = scenario('omaha_hilo', ['As Kh Qh Jh', 'Kd Qd Jd Td'], '2s 3s 4c 5c 8h');
assert.equal(showdown(oneLowHole).lowWinners.length, 0);

// One player wins high, both tie low: 3/4 versus 1/4. No renormalizing
// the low half and no treating a high-only win as a full-pot win.
const quartered = scenario('omaha_hilo', ['As 2s Kh Kd', 'Ah 2h Qs Jd'], '3c 4d 8h Ks Kc');
out = showdown(quartered);
assert.deepEqual(out.highWinners, [0]);
assert.deepEqual(out.lowWinners, [0, 1]);
assert.deepEqual(out.highShares, [.5, 0]);
assert.deepEqual(out.lowShares, [.25, .25]);
assert.deepEqual(out.shares, [.75, .25]);
let result = calculate(quartered);
assert.equal(result.exact, true);
assert.equal(result.stats[1].quarter, 1);
assert.equal(result.stats[0].scoop, 0);
assert.equal(result.stats[0].tie, 1);
assert.equal(result.stats[0].highWin, 1);
assert.equal(result.stats[0].lowTie, 1);
assert.equal(result.lowAwarded, 1);

// High and low go to different players.
const split = scenario('omaha_hilo', ['Kh Kd Qh Jd', 'As 2s Qs Jh'], '3c 4d 8h Ks Kc');
assert.deepEqual(shares(split), [.5, .5]);
const noLow = {...split, board: cards('3c 9d Th Ks Kc')};
out = showdown(noLow);
assert.deepEqual(out.shares, [1, 0]);
assert.deepEqual(out.lowWinners, []);
result = calculate(noLow);
assert.equal(result.lowAwarded, 0);
assert.equal(result.stats[0].scoop, 1);
assert.equal(result.stats[0].highEquity, 1);

// Three-way low ties: winner of high gets 2/3, others 1/6 each.
const thirds = scenario('omaha_hilo', ['As 2s Kh Kd', 'Ah 2h Qs Jd', 'Ad 2d Qh Jh'], '3c 4d 8h Ks Kc');
out = showdown(thirds);
near(out.shares[0], 2 / 3); near(out.shares[1], 1 / 6); near(out.shares[2], 1 / 6);

// Stud Hi-Lo allows different five-card subsets for high and low.
const studScoop = scenario('stud_hilo', ['As 2s 3s 4s 5s Kh Kd', 'Ah Ad Ac Qh Qd 9h Td']);
assert.deepEqual(shares(studScoop), [1, 0]);
const studSplit = scenario('stud_hilo', ['As Ah Ad Ac Kh Kd Qd', '2s 3h 4d 5c 7s 9d Jd']);
assert.deepEqual(shares(studSplit), [.5, .5]);
const studNoLow = scenario('stud_hilo', ['As Ah Ad Ac Kh Kd Qd', '2s 3h 4d 9c Ts 9d Jd']);
assert.deepEqual(shares(studNoLow), [1, 0]);
assert.equal(calculate(studNoLow).lowAwarded, 0);
const studIndependent = scenario('stud_hilo', ['As Ah Ad 2s 3s 4s 8s', 'Ks Kh Kd Qs Qh 9d Td']);
out = showdown(studIndependent);
assert.deepEqual(out.highWinners, [1]);
assert.deepEqual(out.lowWinners, [0]);
assert.deepEqual(out.shares, [.5, .5]);

// Identical rankings on both halves yield equal shares.
const bothTie = scenario('stud_hilo', ['As 2s 3s 4s 5s Kh Qd', 'Ah 2h 3h 4h 5h Kd Qc']);
assert.deepEqual(shares(bothTie), [.5, .5]);

// Exact Stud river completions match a separate ordered-loop oracle.
const river = scenario('stud_hilo', ['As 2s 3s 4s Kh Qd ?', 'Ah 2h 3h 5h Kd Qc ?']);
river.dead = cards('9s Ts');
const known = new Set([...river.hands.flat(), ...river.dead].filter(c => c !== null));
const deck = Array.from({length: 52}, (_, i) => i).filter(c => !known.has(c));
const sum = [0, 0];
let lows = 0;
for (const a of deck) for (const b of deck) if (a !== b) {
  const h = river.hands.map(x => x.slice()); h[0][6] = a; h[1][6] = b;
  const deal = showdown({...river, hands: h});
  deal.shares.forEach((v, i) => { sum[i] += v; });
  if (deal.lowWinners.length) lows++;
}
result = calculate(river);
assert.equal(result.exact, true);
assert.equal(result.total, deck.length * (deck.length - 1));
near(result.stats[0].equity, sum[0] / result.total);
near(result.stats[1].equity, sum[1] / result.total);
near(result.lowAwarded, lows / result.total);
assert.equal(result.stats[0].error, 0);

// Two unknown cards within one hand are unordered, not two players' slots.
const twoInOne = scenario('stud', ['As Ks Qs Js Ts ? ?', 'Ah Ad Ac Kh Kd 4c 5c']);
result = calculate(twoInOne);
assert.equal(result.total, 40 * 39 / 2);
assert.equal(result.stats[0].equity, 1);
// A constrained deck can be dealt in full; intermediate binomial factors
// must not incorrectly trigger the exact-enumeration cap.
const lastThirteen = scenario('stud', ['As ? ? ? ? ? ?', '? ? ? ? ? ? ?']);
lastThirteen.dead = Array.from({length: 52}, (_, i) => i).filter(c => c !== 12).slice(0, 38);
result = calculate(lastThirteen);
assert.equal(result.exact, true);
assert.equal(result.total, 1716);

// Monte Carlo agrees with an exact split-pot result within sampling noise.
const sampled = calculate({...river, method: 'montecarlo', samples: 6000, seed: 123});
const exact = calculate(river);
near(sampled.stats[0].equity, exact.stats[0].equity, .035);
assert.deepEqual(sampled, calculate({...river, method: 'montecarlo', samples: 6000, seed: 123}));

// Shared sampling/settlement works for all six games and six random hands.
for (const [game, rule] of Object.entries(GAMES)) {
  const s = {game, hands: Array.from({length: 6}, () => Array(rule.handSize).fill(null)),
    board: Array(rule.boardSize).fill(null), dead: [51, 50], samples: 80, seed: 7};
  if (rule.boardCount === 2) { delete s.board; s.boards = [Array(5).fill(null), Array(5).fill(null)]; }
  const before = JSON.stringify(s), progress = [];
  const res = calculate(s, p => progress.push(p));
  assert.equal(res.exact, false);
  assert.equal(JSON.stringify(s), before);
  assert.equal(progress.at(-1), 1);
  near(res.stats.reduce((v, x) => v + x.equity, 0), 1);
  res.stats.forEach(x => {
    near(x.highEquity + x.lowEquity, x.equity);
    assert(x.scoop >= 0 && x.scoop <= 1);
    assert(x.win + x.tie <= 1 + 1e-10);
    if (!rule.high) { assert.equal(x.highEquity, 0); assert.equal(x.lowQualify, 1); }
    if (!rule.low) assert.equal(x.lowEquity, 0);
  });
}

// Reject impossible decks, boards in Stud, malformed/sparse hands, and
// exact requests above the documented budget. No silent game fallback.
const invalid = [
  {...stud, board: Array(5).fill(null)}, {...stud, hands: [cards('As 2s 3s 4s 5s 6s 7s 8s'), stud.hands[1]]},
  {...stud, game: 'toString'}, {...stud, method: 'magic'}, {...stud, hands: [Array(7), stud.hands[1]]},
  {...stud, hands: Array(2)}, {...stud, dead: [stud.hands[0][0]]},
  {...stud, dead: Array(40).fill(1)}, {...stud, board: null},
  {...stud, hands: stud.hands.map(() => Array(7).fill(null)), method: 'exact'},
  {...quartered, hands: quartered.hands.map(() => Array(4).fill(null)), method: 'exact'}
];
for (const s of invalid) assert.throws(() => calculate(s));
const noBoard = {...stud}; delete noBoard.board; assert.doesNotThrow(() => validate(noBoard));
assert.deepEqual(shares(noBoard), [1, 0]);
assert.throws(() => showdown(river));
assert.throws(() => rank(cards('As 2s'), [], 'unknown'));
assert.equal(EXACT_LIMIT, 50000);
console.log('Passed: all variants, lowball rankings, qualifiers, independent high/low selection, scoops, quartering, multiway ties, exact Stud runouts, seeded Monte Carlo, six players, and validation.');
