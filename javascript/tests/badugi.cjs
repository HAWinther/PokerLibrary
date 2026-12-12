const assert=require('node:assert/strict'),P=require('../dist/engine.js');
const h=s=>s.split(' ').map(c=>'shdc'.indexOf(c[1])*13+'23456789TJQKA'.indexOf(c[0]));
const nuts=P.badugi(h('As 2h 3d 4c'));
assert(nuts>P.badugi(h('2s 3h 4d 5c')));assert(P.badugi(h('Ts Jh Qd Kc'))>P.badugi(h('As 2h 3d 4s')));
assert.equal(P.bestBadugi(h('As Ah Ad Ac')).count,1);assert.equal(P.bestBadugi(h('Ad As 2d 2c')).count,2);assert.equal(P.bestBadugi(h('Qd Jd 8d 4d')).count,1);
assert.equal(P.badugi(h('As 2s Ah 3d 4c')),nuts); // greedy same-suit removal fails here
assert.equal(P.badugi(h('As 2s Ah 3d 4c Kh Qh')),nuts);assert.equal(P.badugi(h('Ah 2d 3c 4s')),nuts);
assert(P.badugi(h('As 2h 3d'))>P.badugi(h('As 2h')));assert(P.badugi(h('As 2h'))>P.badugi(h('As')));
for(const hand of [[],[0,0],[52],[null],Array.from({length:8},(_,i)=>i)])assert.throws(()=>P.bestBadugi(hand));
// Independent oracle: one card (or none) per suit, with tuple comparison.
function oracle(hand){const suits=Array.from({length:4},(_,s)=>hand.filter(c=>Math.floor(c/13)===s));let best=[];
 function go(i,cards){if(i===4){const rs=cards.map(c=>c%13===12?1:c%13+2).sort((a,b)=>b-a);if(new Set(rs).size<rs.length)return;if(rs.length>best.length||rs.length===best.length&&rs.some((r,j)=>r!==best[j]&&rs.slice(0,j).every((v,k)=>v===best[k])&&r<best[j]))best=rs;return;}go(i+1,cards);for(const c of suits[i])go(i+1,[...cards,c]);}go(0,[]);return best;}
let seed=81;function random(){seed=(Math.imul(seed,1664525)+1013904223)>>>0;return seed/4294967296;}
for(let t=0;t<2000;t++){const d=Array.from({length:52},(_,i)=>i),n=4+t%4;for(let i=0;i<n;i++){const j=i+Math.floor(random()*(52-i));[d[i],d[j]]=[d[j],d[i]];}const hand=d.slice(0,n),got=P.bestBadugi(hand);assert.deepEqual(got.ranks,oracle(hand));assert.equal(P.badugi(hand),P.badugi(hand.slice().reverse()));assert.equal(P.rank(hand,[],'badugi'),got.score);}
for(let n=4;n<=7;n++){const s={game:'badugi',handSize:n,hands:[[],[]],samples:100,seed:55};assert.equal(P.normalizeScenario(s).hands[0].length,n);const out=P.calculate(s);assert.equal(out.total,100);assert(Math.abs(out.stats[0].equity+out.stats[1].equity-1)<1e-10);assert.deepEqual(out,P.calculate(s));assert.equal(P.calculate({...s,hands:Array.from({length:6},()=>[]),samples:20}).total,20);}
assert.equal(P.normalizeScenario({game:'badugi',hands:[Array(7).fill(null),[]]}).handSize,7);
for(const handSize of [0,3,8,4.5,'7'])assert.throws(()=>P.validate({game:'badugi',handSize,hands:[[],[]]}));
const tie=P.showdown({game:'badugi',hands:[h('As 2h 3d 4c'),h('Ah 2d 3c 4s')]});assert.deepEqual(tie.shares,[.5,.5]);
const s={game:'badugi',hands:[h('As 2h 3d'),h('Ah 2d 3c 5s')],method:'exact'};const normalized=P.normalizeScenario(s),used=new Set(normalized.hands.flat().filter(c=>c!==null));let total=0,equity=0;for(let c=0;c<52;c++)if(!used.has(c)){equity+=P.showdown({...s,hands:[[...s.hands[0],c],s.hands[1]]}).shares[0];total++;}const exact=P.calculate(s);assert.equal(exact.total,total);assert.equal(exact.stats[0].equity,equity/total);
console.log('Passed Badugi: independent suit-choice oracle, greedy trap, ties, 4–7 pools, inferred/explicit sizes, exact runouts, seeded six-player equity and invalid cards.');
