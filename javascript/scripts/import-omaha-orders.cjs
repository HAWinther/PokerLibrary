// Adapt CC BY 4.0 equity order data. Run with a Korttimestari checkout path.
const fs=require('node:fs'),path=require('node:path'),R=require('../dist/stud-ranges.js');
const source=process.argv[2];if(!source)throw Error('Pass the source checkout path.');
const data={source:'Korttimestari preflop equity tables, (c) 2026 Riku',url:'https://github.com/rikuxi/korttimestari',license:'CC BY 4.0',licenseUrl:'https://creativecommons.org/licenses/by/4.0/',changes:'Adapted to suit-isomorphic keys; stored order and combo counts only',orders:{}};
for(const [game,file] of [['omaha','preflop-omaha-2max-exact.json'],['omaha_hilo','preflop-omahahilo-2max-exact.json'],['omaha5','preflop-omaha5-2max-hybrid.json']]){
 const input=JSON.parse(fs.readFileSync(path.join(source,'data',file))),rows=input.hands.sort((a,b)=>a.rank-b.rank).map(row=>[R.className(row.key.match(/../g).map(c=>'shdc'.indexOf(c[1])*13+'23456789TJQKA'.indexOf(c[0]))),row.combos]);
 data.orders[game]={method:input.meta.exact?'Source heads-up equity enumeration':'Source heads-up hybrid equity estimates',total:rows.reduce((v,r)=>v+r[1],0),classes:rows};console.log(game,rows.length,'classes');
}
fs.writeFileSync('dist/omaha-order.js','(function(r){const data='+JSON.stringify(data)+';r.OmahaOrder=data;if(typeof module!=="undefined")module.exports=data;})(typeof self!=="undefined"?self:globalThis);\n');
