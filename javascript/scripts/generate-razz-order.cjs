// Offline, reproducible third-street equity ranking. Suits do not affect Razz.
const fs=require('node:fs'),P=require('../dist/engine.js');
const ranks='A23456789TJQK',samples=5000,values=[];
function rng(seed){return()=>{seed=(seed+0x6D2B79F5)>>>0;let t=seed;t=Math.imul(t^(t>>>15),t|1);t^=t+Math.imul(t^(t>>>7),t|61);return((t^(t>>>14))>>>0)/4294967296;};}
for(let a=0;a<13;a++)for(let b=a;b<13;b++)for(let c=b;c<13;c++){
 const rs=[a,b,c],seen={},hand=rs.map(r=>(seen[r]=(seen[r]??-1)+1)*13+(r===0?12:r-1)),deck=Array.from({length:52},(_,i)=>i).filter(i=>!hand.includes(i)),random=rng(58000+values.length);let equity=0;
 for(let t=0;t<samples;t++){const d=deck.slice();for(let k=0;k<11;k++){const j=k+Math.floor(random()*(d.length-k));[d[k],d[j]]=[d[j],d[k]];}const x=P.rank([...hand,...d.slice(0,4)],[],'razz'),y=P.rank(d.slice(4,11),[],'razz');equity+=x>y?1:x===y?.5:0;}
 const count=a===c?4:a===b||b===c?24:64;values.push({name:rs.map(r=>ranks[r]).join(''),equity:equity/samples,count});if(values.length%65===0)console.log('Ranked',values.length,'/455');
}
values.sort((a,b)=>b.equity-a.equity||a.name.localeCompare(b.name));
const data={method:'Estimated third-street heads-up equity vs random, 5,000 seeded deals per rank class; not ProPokerTools ordering or GTO',samples,total:22100,classes:values};
fs.writeFileSync('dist/razz-order.js','(function(r){const data='+JSON.stringify(data)+';r.RazzOrder=data;if(typeof module!=="undefined")module.exports=data;})(typeof self!=="undefined"?self:globalThis);\n');console.log('Saved 455 Razz classes.');
