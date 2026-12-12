const assert=require('node:assert/strict'),P=require('../dist/engine.js'),R=require('../dist/razz-variant-ranges.js'),O=require('../dist/razz-variant-order.js');
for(const game of ['razz27','ostfold_razz']){const counts={};for(let a=0;a<52;a++)for(let b=a+1;b<52;b++)for(let c=b+1;c<52;c++){const name=R.className([a,b,c],game);counts[name]=(counts[name]??0)+1;}
 const classes=O[game].classes;assert.equal(classes.length,game==='razz27'?1755:2938);assert.equal(classes.reduce((sum,c)=>sum+c.count,0),22100);for(const c of classes)assert.equal(counts[c.name],c.count);
 for(const pct of [0,.001,.1,1,10,50,99.9,100]){const w=R.fromPercent(pct,game);assert(Math.abs(classes.reduce((sum,c)=>sum+(w[c.name]??0)*c.count,0)-221*pct)<1e-7);assert.equal(R.parse(pct+'%',game).percent,pct);}
 const s={game,hands:[[],[]],ranges:['10%','20%'],samples:1000,seed:31},a=P.calculate(s);assert.equal(a.total,1000);assert.deepEqual(a,P.calculate(s));assert(Math.abs(a.stats[0].equity+a.stats[1].equity-1)<1e-10);
 const p=R.prepare({...s,ranges:['100%','*'],hands:[[12,null,0,null,1],[]],dead:[2]}).players[0];assert.equal(p.list.length,48);assert(p.list.every(c=>c.cards.includes(12)&&c.cards.includes(0)&&!c.cards.includes(1)&&!c.cards.includes(2)));
 assert.throws(()=>P.validate({...s,ranges:['0%','*']}));const six=P.calculate({game,hands:[[],[],[],[],[],[]],ranges:['*','*','*','*','*','*'],samples:20,seed:1});assert.equal(six.total,20);
}
console.log('Passed both variant Razz percentage orders: exact physical-combo coverage, all class counts, fixed/dead cards, reproducibility and six players.');
