const assert=require('node:assert/strict'),P=require('../dist/engine.js'),R=require('../dist/razz-ranges.js');
const card=s=>'shdc'.indexOf(s[1])*13+'23456789TJQKA'.indexOf(s[0]);
const h=s=>s.match(/../g).map(card);
assert.equal(R.parse('(8-8-5)KQ').clauses[0].slots.length,5);
assert.equal(R.parse('8-').clauses[0].slots[0].length,32);
assert.equal(R.parse('3+').clauses[0].slots[0].length,44);
assert(R.matches(R.parse('(8-8-5)5').clauses[0],h('As2h5d5c')));
assert(!R.matches(R.parse('(8-8-5)').clauses[0],h('AsAh5d')));
assert(R.matches(R.parse('8-8-5').clauses[0],h('AsAh5d')));
for(const text of ['','()','(A2','A2)','((A2))','A:K','AAAAAAAA'])assert.throws(()=>R.parse(text));
assert.throws(()=>P.validate({game:'razz',hands:[h('As2h3d'),[]],ranges:['(8-8-4)','*']}));
const fixed={game:'razz',hands:[h('As2h3d4c5sKhQd'),h('6s7h8d9cTsJhKd')],ranges:['A2345KQ','6789TJK'],samples:50,seed:2};
assert.equal(P.calculate(fixed).stats[0].equity,P.showdown({...fixed,ranges:undefined}).shares[0]);
const s={game:'razz',hands:[[],[]],ranges:['(8-8-5)','**9'],samples:3000,seed:123};
const a=P.calculate(s);assert.equal(a.total,3000);assert(Math.abs(a.stats.reduce((v,t)=>v+t.equity,0)-1)<1e-10);assert.deepEqual(a,P.calculate(s));
// Duplicating a union alternative must not alter its distribution.
const b=P.calculate({...s,ranges:['(8-8-5),(8-8-5)','**9']});assert(Math.abs(a.stats[0].equity-b.stats[0].equity)<.04);
const six=P.calculate({game:'razz',hands:[[],[],[],[],[],[]],ranges:['*','*','*','*','*','*'],samples:100,seed:1});assert.equal(six.total,100);
console.log('Passed Razz syntax, group rank uniqueness, fixed-card intersection, duplicate unions, seed, conservation and six players.');
