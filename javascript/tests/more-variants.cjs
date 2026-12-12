'use strict';
const assert = require('node:assert/strict');
const {GAMES, five, lowFive, deuceSevenFive, ostfoldRanks, evaluate, showdown, calculate} = require('../dist/engine.js');
const cards = s => s.split(' ').map(c => c === '?' ? null : 'shdc'.indexOf(c[1]) * 13 + '23456789TJQKA'.indexOf(c[0]));
const near = (a,b,e=1e-10) => assert(Math.abs(a-b)<e, `${a} != ${b}`);
function choose(a, k) {
  if (!k) return [[]];
  return a.flatMap((v,i) => choose(a.slice(i+1),k-1).map(t => [v,...t]));
}
// 2–7 Razz chooses the best five of seven and penalizes aces/straights/flushes.
let s = {game:'razz27', hands:['2s 3h 4d 5c 7s Kh Qd', '2h 3d 4c 5s 8h Kd Qc'].map(cards), dead:[]};
assert.deepEqual(showdown(s).shares,[1,0]);
assert.equal(evaluate(s.hands[0],[],'razz27').low,deuceSevenFive(cards('2s 3h 4d 5c 7s')));
const seven = cards('As 2s 3s 4s 5s 6h 7d');
assert.equal(evaluate(seven,[],'razz27').low,Math.max(...choose(seven,5).map(deuceSevenFive)));
assert.notEqual(evaluate(seven,[],'razz27').low,evaluate(seven,[],'razz').low);

// No-qualifier Stud awards low even if no hand is eight-or-better.
s = {game:'stud_hilo_regular', hands:['As Ah Ad Ac Kh Kd Qd', '2s 3h 4d 9c Ts 9d Jd'].map(cards),dead:[]};
assert.deepEqual(showdown(s).shares,[.5,.5]);
assert.deepEqual(showdown({...s,game:'stud_hilo'}).shares,[1,0]);
assert.equal(calculate(s).lowAwarded,1);
assert.equal(calculate(s).stats[1].lowQualify,1);
const pairedLow = cards('As Ah Ad Ac Kh Kd Qd');
assert.notEqual(evaluate(pairedLow,[],'stud_hilo_regular').low,null);
assert.equal(evaluate(pairedLow,[],'stud_hilo').low,null);

// The 5th and 6th cards can make the winning high and qualifying low.
for (const size of [5,6]) {
  const game = `omaha${size}`, hilo = `omaha${size}_hilo`;
  const hand = cards(size===5 ? '2h 3d Qh As Ks' : '2h 3d Qh Jd As Ks');
  const board = cards('Qs Js Ts 6d 7c');
  assert.equal(evaluate(hand,board,game).high,five(cards('As Ks Qs Js Ts')));
  const lowHand = cards(size===5 ? 'Kh Kd Qh As 2s' : 'Kh Kd Qh Jd As 2s');
  const lowBoard = cards('3c 4d 8h Ks Kc');
  const score = evaluate(lowHand,lowBoard,hilo);
  assert.equal(score.low,lowFive(cards('As 2s 3c 4d 8h'),8));
  const opponent = cards(size===5?'Ah 2h Qs Jh 9d':'Ah 2h Qs Jh 9d Td');
  const out = calculate({game:hilo,hands:[lowHand,opponent],board:lowBoard,dead:[]});
  assert.deepEqual(out.stats.map(p=>p.equity),[.75,.25]);
  assert.equal(out.stats[0].highEquity,.5);
  assert.equal(out.stats[1].lowEquity,.25);
}

// Østfold: A=1,...,K=13. Each original club shifts ALL seven ranks.
const twoClubs = cards('Ac 2c 3h 4d 5s 6h 7d');
assert.deepEqual(ostfoldRanks(twoClubs),[12,13,1,2,3,4,5]);
assert.deepEqual(ostfoldRanks(cards('Ac 2s 3h 4d 5s 6h 7d')),[13,1,2,3,4,5,6]);
assert.deepEqual(ostfoldRanks(cards('Ac 2c 3c 4c 5c 6c 7c')),[7,8,9,10,11,12,13]);
const noClubs = cards('As 2s 3h 4d 5s 6h 7d');
assert.deepEqual(ostfoldRanks(noClubs),[1,2,3,4,5,6,7]);
assert.equal(evaluate(noClubs,[],'ostfold_razz').low,evaluate(noClubs,[],'razz').low);
// Both clubs are outside the selected five, yet create a wheel from 3..7.
const wheel = lowFive(cards('As 2h 3d 4s 5h'));
assert.equal(evaluate(twoClubs,[],'ostfold_razz').low,wheel);
assert.equal(evaluate(cards('Ac 2c 3c 4c 5c 6c 7c'),[],'ostfold_razz').low,lowFive(cards('7s 8h 9d Ts Jh')));
s = {game:'ostfold_razz',hands:[twoClubs,cards('Ah 2h 3d 4s 6d Kh Qh')],dead:[]};
assert.deepEqual(showdown(s).shares,[1,0]);
// Pair identity survives a bijective rank shift.
const pairHand = cards('Ac Ah Ad As 2c 3h 4s');
const shifted = ostfoldRanks(pairHand);
assert.equal(new Set(shifted.slice(0,4)).size,1);
assert.equal(shifted[0],12);
// Changing a club outside the other six affects the entire low score.
assert.notEqual(evaluate(cards('As 2s 3h 4d 6h 8d Kc'),[],'ostfold_razz').low,
  evaluate(cards('As 2s 3h 4d 6h 8d Ks'),[],'ostfold_razz').low);

// Independent rank transformation and five-card subset oracle, including
// unknown cards that change club count on the final street.
const partial = {...s,hands:s.hands.map(h=>h.slice())}; partial.hands[0][6]=null;
const known=new Set(partial.hands.flat().filter(c=>c!==null));
const remaining=Array.from({length:52},(_,i)=>i).filter(c=>!known.has(c));
function independent(hand) {
  const clubs=hand.filter(c=>c>=39).length;
  const transformed=hand.map(c=>{
    const r=(c%13===12?1:c%13+2);
    const t=1+((r-1-clubs+26)%13);
    return Math.floor(c/13)*13+(t===1?12:t-2);
  });
  return Math.max(...choose(transformed,5).map(h=>lowFive(h)));
}
let equity=0;
for(const c of remaining){
  const h=partial.hands.map(h=>h.slice());h[0][6]=c;
  const a=independent(h[0]),b=independent(h[1]);
  equity+=a>b?1:a===b?.5:0;
}
const exact=calculate(partial);
assert(exact.exact);assert.equal(exact.total,remaining.length);
near(exact.stats[0].equity,equity/remaining.length);
const before=JSON.stringify(partial);
const sampled=calculate({...partial,method:'montecarlo',samples:3000,seed:1});
near(sampled.stats[0].equity,exact.stats[0].equity,.04);
assert.equal(JSON.stringify(partial),before);
assert.deepEqual(sampled,calculate({...partial,method:'montecarlo',samples:3000,seed:1}));
for(const game of ['razz27','stud_hilo_regular','omaha5','omaha6','omaha5_hilo','omaha6_hilo','ostfold_razz']) {
  const r=GAMES[game];
  assert.throws(()=>calculate({game,hands:[Array(r.handSize+1).fill(null),Array(r.handSize).fill(null)],board:Array(r.boardSize).fill(null),dead:[]}));
}
console.log('Passed: 2–7 Razz, unqualified Stud Hi-Lo, 5/6-card Omaha High/Hi-Lo, Østfold global club shifts, wrapping, clubs outside the best five, exact oracle, and seeded sampling.');
