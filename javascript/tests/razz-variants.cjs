const assert=require('node:assert/strict'),P=require('../dist/engine.js'),R=require('../dist/razz-variant-ranges.js');
const h=s=>s.split(' ').map(c=>'shdc'.indexOf(c[1])*13+'23456789TJQKA'.indexOf(c[0]));
assert.equal(R.parse('8-','razz27').clauses[0].slots[0].length,28);assert.equal(R.parse('8-','ostfold_razz').clauses[0].slots[0].length,32);
assert.equal(R.className(h('As 2h 3d'),'ostfold_razz'),R.className(h('Ah 2d 3s'),'ostfold_razz'));assert.notEqual(R.className(h('Ac 2h 3d'),'ostfold_razz'),R.className(h('As 2h 3d'),'ostfold_razz'));
assert.notEqual(R.className(h('Ac 2h 3d'),'ostfold_razz'),R.className(h('As 2c 3d'),'ostfold_razz'));assert.equal(R.className(h('As 2s 3s'),'razz27'),R.className(h('Ah 2h 3h'),'razz27'));assert.notEqual(R.className(h('As 2s 3s'),'razz27'),R.className(h('As 2h 3d'),'razz27'));
for(const game of ['razz27','ostfold_razz']){
 const s={game,hands:[h('As 2h 3d 4c 5s Kh Qd'),h('Ah 2d 3c 6s 7h Kd Qc')],ranges:['A23','*'],samples:20,seed:9},out=P.calculate(s),core=P.calculate({...s,ranges:undefined});assert.deepEqual(out.stats.map(t=>t.equity),core.stats.map(t=>t.equity));
 const partial={game,hands:[[],[]],ranges:['(8-8-5)','**9'],samples:500,seed:18},a=P.calculate(partial);assert.equal(a.total,500);assert(Math.abs(a.stats[0].equity+a.stats[1].equity-1)<1e-10);assert.deepEqual(a,P.calculate(partial));
 assert.throws(()=>P.validate({...partial,hands:[h('As'),[]],ranges:['22','*']}));
 const known={...s,ranges:['*','*']};assert.equal(P.showdown(known).shares[0],core.stats[0].equity);
}
console.log('Passed variant Razz patterns: physical rank bounds, suit/club class distinctions, blockers, seeded sampling and full seven-card scoring oracle.');
