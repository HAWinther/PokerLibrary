/* Structural features for an explicitly approximate Omaha strength model. */
(function(root){
function features(cards){
 const n=cards.length,counts=Array(15).fill(0),suits=Array.from({length:4},()=>[]);let sum=0,sq=0;
 for(const c of cards){const r=c%13+2;counts[r]++;suits[Math.floor(c/13)].push(r);sum+=r/14;sq+=(r/14)**2;}
 let pairs=0,trips=0,quads=0,highPairs=0,low=0,adj=0,near=0,nut=0,suitPairs=0,crowded=0,broadway=0;
 for(let r=2;r<=14;r++){pairs+=counts[r]*(counts[r]-1)/2;if(counts[r]>=3)trips++;if(counts[r]===4)quads++;if(r>=10&&counts[r]>=2)highPairs++;if((r<=8||r===14)&&counts[r])low++;if(r>=10)broadway+=counts[r];}
 const distinct=counts.map((v,r)=>v?r:0).filter(Boolean),wheel=distinct.includes(14)?[1,...distinct.filter(r=>r!==14)]:distinct;
 for(let i=0;i<distinct.length;i++)for(let j=i+1;j<distinct.length;j++){const d=distinct[j]-distinct[i];if(d===1)adj++;if(d<=4)near+=1/d;}
 for(let i=0;i<wheel.length;i++)for(let j=i+1;j<wheel.length;j++)if(wheel[i]===1&&wheel[j]<=5)near+=1/(wheel[j]-1);
 for(const s of suits){suitPairs+=s.length*(s.length-1)/2;if(s.includes(14)&&s.length>1)nut++;crowded+=Math.max(0,s.length-2);}
 const norm=n*(n-1)/2,A=counts[14]>0?1:0,two=counts[2]>0?1:0,three=counts[3]>0?1:0,four=counts[4]>0?1:0,acePair=counts[14]>=2?1:0,lp=low/n,conn=near/norm,sp=suitPairs/norm;
 return[1,n/6,sum/n,sq/n,pairs/norm,acePair,counts[13]>=2?1:0,highPairs/n,trips/n,quads/n,sp,nut/n,crowded/n,Math.max(...suits.map(s=>s.length))/n,adj/n,conn,lp,A,two,three,A*two,A*three,two*three,A*two*three,A*two*four,broadway/n,distinct.length/n,sp*conn,acePair*sp,lp*sp,lp*conn,A*two*sp,(sum/n)*sp];
}
function score(cards,weights){const x=features(cards);return Math.max(0,Math.min(1,x.reduce((v,f,i)=>v+f*weights[i],0)));}
const api={features,score};root.OmahaModel=api;if(typeof module!=='undefined')module.exports=api;
})(typeof self!=='undefined'?self:globalThis);
