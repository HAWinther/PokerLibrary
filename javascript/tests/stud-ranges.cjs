const assert=require('node:assert/strict'),P=require('../dist/engine.js'),R=require('../dist/stud-ranges.js');
const games=['stud','stud_hilo','stud_hilo_regular'];
const card=s=>'shdc'.indexOf(s[1])*13+'23456789TJQKA'.indexOf(s[0]),h=s=>s.match(/../g).map(card);
assert.equal(R.parse('T+').clauses[0].slots[0].length,20);assert.equal(R.parse('8-').clauses[0].slots[0].length,28);assert(!R.parse('8-').clauses[0].slots[0].includes(card('As')));
assert.equal(R.className(h('AsKsQs')),R.className(h('AhKhQh')));assert.notEqual(R.className(h('AsKsQs')),R.className(h('AsKhQd')));
assert.equal(R.className(h('AsAh2d')),R.className(h('AcAd2h')));assert.equal(R.className(h('KsAsQs')),R.className(h('AsKsQs')));
for(const text of ['','()','(A2','A2)','((A2))','A:K','AAAAAAAA','10%,AA*'])assert.throws(()=>R.parse(text));
for(const game of games){
 const fixed={game,hands:[h('AsAhAdAc2s3h4d'),h('5s6h7d8c9sThJd')],ranges:['AA','*'],samples:20,seed:2};
 const result=P.calculate(fixed),expected=P.calculate({...fixed,ranges:undefined});
 for(let i=0;i<2;i++)for(const key of ['equity','win','tie','highEquity','lowEquity','highWin','highTie','lowWin','lowTie','lowQualify','scoop','quarter'])assert(Math.abs(result.stats[i][key]-expected.stats[i][key])<1e-10,key+' '+game);
 assert.equal(result.lowAwarded,expected.lowAwarded);
 const s={game,hands:[[],[]],ranges:['AA*,KK*','**Q'],samples:1000,seed:12},a=P.calculate(s);assert.deepEqual(a,P.calculate(s));assert(Math.abs(a.stats.reduce((v,t)=>v+t.equity,0)-1)<1e-10);for(const t of a.stats)assert(Math.abs(t.highEquity+t.lowEquity-t.equity)<1e-10);
 assert.throws(()=>P.validate({...s,hands:[h('Ks'),[]],ranges:['AA*','*']}));
 assert.equal(P.calculate({game,hands:[[],[],[],[],[],[]],ranges:['*','*','*','*','*','*'],samples:50,seed:2}).total,50);
}
// A royal flush takes high; two equal six-lows each take a quarter in Hi-Lo.
for(const game of ['stud_hilo','stud_hilo_regular']){
 const fixed={game,hands:[h('AsKsQsJsTsAcAh'),h('2h3h4h5h6d9hTh'),h('2d3d4d5d6h9dTd')],ranges:['*','*','*'],samples:10,seed:2};
 const result=P.calculate(fixed);assert.deepEqual(result.stats.map(t=>t.equity),[.5,.25,.25]);assert.deepEqual(result.stats.map(t=>t.quarter),[0,1,1]);assert.deepEqual(result.stats.map(t=>t.lowQualify),[game==='stud_hilo'?0:1,1,1]);
}
// The unqualified best A-to-five low qualifies for Stud/8 iff >= worst eight-low.
const threshold=P.lowFive([6,5,4,3,2]);let seed=123;function rand(){seed=(Math.imul(seed,1664525)+1013904223)>>>0;return seed/4294967296;}
for(let i=0;i<1000;i++){const deck=Array.from({length:52},(_,j)=>j);for(let k=0;k<7;k++){const j=k+Math.floor(rand()*(52-k));[deck[k],deck[j]]=[deck[j],deck[k]];}const hand=deck.slice(0,7),regular=P.evaluate(hand,[],'stud_hilo_regular'),eight=P.evaluate(hand,[],'stud_hilo');assert.equal(regular.low>=threshold,eight.low!==null);if(eight.low!==null)assert.equal(regular.low,eight.low);}
console.log('Passed Stud patterns, suit-isomorphic classes, rank bounds, blockers, fixed-hand high/low oracle, qualification and six players.');
