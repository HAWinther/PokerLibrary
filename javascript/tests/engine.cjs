const assert=require('node:assert/strict'),{five,rank,calculate}=require('../dist/engine.js');
const parse=s=>s.split(' ').map(c=>'shdc'.indexOf(c[1])*13+'23456789TJQKA'.indexOf(c[0]));
let examples=['As Ks Qs Js Ts','As Ah Ad Ac Ks','As Ah Ad Ks Kh','As Js 8s 5s 2s','As 2h 3d 4c 5s','As Ah Ad 5c 2s','As Ah Kd Kc 2s','As Ah Qd 5c 2s','As Kh Qd 5c 2s'].map(x=>five(parse(x)));for(let i=1;i<examples.length;i++)assert(examples[i-1]>examples[i]);
assert(five(parse('2s 3h 4d 5c 6s'))>five(parse('As 2h 3d 4c 5s')));
const board=parse('As Ks Qs Js Ts');assert.equal(rank(parse('2h 3h'),board,'holdem'),five(board));assert(rank(parse('2h 3h 4d 5d'),board,'omaha')<five(board));
let s={game:'holdem',hands:[parse('2h 3h'),parse('4d 5d')],board,dead:[],samples:100};let result=calculate(s);assert(result.exact);assert.equal(result.total,1);assert.deepEqual(result.stats.map(x=>x.equity),[.5,.5]);assert.deepEqual(result.stats.map(x=>x.tie),[1,1]);
s.board=parse('As Ks Qs Js');s.board.push(null);s.dead=parse('9h');assert.equal(calculate(s).total,43);
s.board=Array(5).fill(null);s.hands=Array.from({length:6},()=>Array(2).fill(null));result=calculate(s);assert(Math.abs(result.stats.reduce((a,b)=>a+b.equity,0)-1)<1e-9);
assert.throws(()=>calculate({...s,hands:[parse('As As'),parse('2h 3h')]}));console.log('Passed: category ordering, wheel, Omaha restriction, split pots, dead-card runouts, six random players, duplicate rejection.');

const base={game:'holdem',hands:[parse('As Ah'),parse('Ks Kh')],board:Array(5).fill(null),dead:[],samples:10000,seed:12345};
assert.deepEqual(calculate(base),calculate(base));let mc=calculate(base);assert(mc.stats[0].equity>.79&&mc.stats[0].equity<.85);
for(const invalid of [{...base,game:'stud'},{...base,hands:[[]]},{...base,hands:[[52,1],[2,3]]},{...base,hands:[[undefined,1],[2,3]]},{...base,samples:0},{...base,dead:[null]},{...base,seed:-1},{...base,board:Array(6).fill(null)}])assert.throws(()=>calculate(invalid));
let six={game:'omaha',hands:Array.from({length:6},()=>Array(4).fill(null)),board:Array(5).fill(null),dead:[],samples:200,seed:99};let sixResult=calculate(six);assert(Math.abs(sixResult.stats.reduce((a,b)=>a+b.equity,0)-1)<1e-10);
// A royal flush on the board cannot be played in Omaha without two suited hole cards.
const omaha={game:'omaha',hands:[parse('As Ks 2h 3h'),parse('Ah Ad Kh Kd')],board:parse('Qs Js Ts 4d 5d'),dead:[],samples:1};assert.equal(calculate(omaha).stats[0].win,1);
let allDead={...base,dead:Array.from({length:52},(_,i)=>i).filter(i=>!base.hands.flat().includes(i))};assert.throws(()=>calculate(allDead));
console.log('Passed: deterministic seeds, AA/KK benchmark, invalid inputs, six-player Omaha, Omaha royal flush, deck exhaustion.');
