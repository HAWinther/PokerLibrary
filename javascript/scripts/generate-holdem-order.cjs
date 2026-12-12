// Reproducible ordering by estimated heads-up preflop equity vs a random hand.
const fs=require('node:fs'),Poker=require('../dist/engine.js'),R=require('../dist/holdem-ranges.js');
const samples=10000,values=[];
function rng(seed){let a=seed>>>0;return()=>{a=(a+0x6D2B79F5)>>>0;let t=a;t=Math.imul(t^(t>>>15),t|1);t^=t+Math.imul(t^(t>>>7),t|61);return((t^(t>>>14))>>>0)/4294967296;};}
for(let i=0;i<R.CLASSES.length;i++){
 const name=R.CLASSES[i],c=R.COMBOS[R.BY_CLASS[name][0]],hand=[c.a,c.b],deck=Array.from({length:52},(_,j)=>j).filter(j=>!hand.includes(j)),random=rng(1000+i);let equity=0;
 for(let t=0;t<samples;t++){
  const d=deck.slice();for(let k=0;k<7;k++){const j=k+Math.floor(random()*(d.length-k));[d[k],d[j]]=[d[j],d[k]];}
  const board=d.slice(2,7),a=Poker.rank(hand,board,'holdem'),b=Poker.rank(d.slice(0,2),board,'holdem');equity+=a>b?1:a===b?.5:0;
 }
 values.push({name,equity:equity/samples});if(i%26===0)console.log('Ranked',i+1,'/169');
}
values.sort((a,b)=>b.equity-a.equity||a.name.localeCompare(b.name));
const data={method:'Seeded heads-up equity vs random, 10,000 deals per class; approximate ordering, not GTO',samples,classes:values.map(v=>v.name),equities:values};
fs.writeFileSync('dist/holdem-order.js','(function(r){const data='+JSON.stringify(data)+';r.HoldemOrder=data;if(typeof module!=="undefined")module.exports=data;})(typeof self!=="undefined"?self:globalThis);\n');
console.log('Saved ordering for 169 classes.');
