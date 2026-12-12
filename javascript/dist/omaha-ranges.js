/* Unordered Omaha range patterns. Shared-deck, independent joint conditioning. */
(function(root){
'use strict';
const Poker=root.Poker||(typeof require==='function'?require('./engine.js'):null),Ranks='23456789TJQKA',Suits='shdc';
const Model=root.OmahaModel||(typeof require==='function'?require('./omaha-model.js'):null),Canonical=root.StudRanges||(typeof require==='function'?require('./stud-ranges.js'):null);
const tables=()=>root.OmahaOrder||(typeof require==='function'?require('./omaha-order.js'):null),models=()=>root.OmahaModelOrder||(typeof require==='function'?require('./omaha-model-order.js'):null);
function key(game){const r=Poker.GAMES[game];if(!r||r.handSize<4||r.boardSize!==5)throw Error('Omaha ranges require an Omaha variant.');return 'omaha'+(r.handSize===4?'':r.handSize)+(r.low?'_hilo':'');}
function percentile(percent,game){
 if(!Number.isFinite(percent)||percent<0||percent>100)throw Error('Percentage must be from 0 to 100.');const k=key(game);
 if(percent===100)return()=>1;if(percent===0)return()=>0;
 const table=tables().orders[k];if(table){const weights=new Map();let remaining=table.total*percent/100;for(const [name,count] of table.classes){if(remaining<=1e-9)break;const w=Math.min(1,remaining/count);weights.set(name,w);remaining-=w*count;}return cards=>weights.get(Canonical.className(cards))??0;}
 const model=models().models[k];if(!model)throw Error('No percentage ranking for '+game);let remaining=models().referenceSamples*percent/100,cut=0,boundary=0;
 for(let i=model.histogram.length-1;i>=0;i--){const [bin,count]=model.histogram[i];if(remaining<=count){cut=bin;boundary=remaining/count;break;}remaining-=count;}
 return cards=>{const bin=Math.round(Model.score(cards,model.weights)*10000);return bin>cut?1:bin===cut?boundary:0;};
}
function info(percent,game){const k=key(game),table=tables().orders[k],n=Poker.GAMES[game].handSize;return{percent,model:!table,total:choose(52,n),weightedCombos:choose(52,n)*percent/100,source:table?'Korttimestari heads-up equity order':'Approximate structural model; sample-calibrated percentile'};}
function choose(n,k){let x=1;for(let i=1;i<=k;i++)x=x*(n-i+1)/i;return Math.round(x);}
const all=Array.from({length:52},(_,i)=>i);
function cardDomain(raw){
 const m=raw.match(/^([2-9TJQKA])([shdc])?$/i);if(!m)throw Error('Invalid bracket item '+raw);const r=Ranks.indexOf(m[1].toUpperCase());return all.filter(c=>c%13===r&&(!m[2]||Math.floor(c/13)===Suits.indexOf(m[2].toLowerCase())));
}
function pattern(raw,n){
 const span=raw.match(/^([2-9TJQKA])\1-([2-9TJQKA])\2$/i);if(span){const a=Ranks.indexOf(span[1].toUpperCase()),b=Ranks.indexOf(span[2].toUpperCase());const parts=[];for(let r=Math.min(a,b);r<=Math.max(a,b);r++)parts.push(pattern(Ranks[r]+Ranks[r],n));return{fn:c=>parts.some(p=>p.fn(c))?1:0,required:[],anchor:null};}
 const tokens=[];let i=0;
 while(i<raw.length){let domain=all,rv=null,sv=null;const ch=raw[i++];
  if(ch==='['){const end=raw.indexOf(']',i);if(end<0)throw Error('Unclosed bracket.');const content=raw.slice(i,end);i=end+1;let selected=[];for(const item of content.split(',')){const m=item.match(/^([2-9TJQKA])-([2-9TJQKA])$/i);if(m){const a=Ranks.indexOf(m[1].toUpperCase()),b=Ranks.indexOf(m[2].toUpperCase());selected.push(...all.filter(c=>c%13>=Math.min(a,b)&&c%13<=Math.max(a,b)));}else selected.push(...cardDomain(item));}domain=[...new Set(selected)];}
  else if(ch==='*'||ch==='?'){}
  else if('RON'.includes(ch))rv=ch;
  else if('xyzw'.includes(ch))sv=ch;
  else if(Suits.includes(ch))domain=all.filter(c=>Math.floor(c/13)===Suits.indexOf(ch));
  else if(Ranks.includes(ch.toUpperCase())){const r=Ranks.indexOf(ch.toUpperCase());domain=all.filter(c=>c%13===r);if(raw[i]==='+'||raw[i]==='-'){const lower=raw[i++]==='-';domain=all.filter(c=>lower?c%13<=r:c%13>=r);}}
  else throw Error('Unsupported Omaha pattern near '+raw.slice(i-1));
  if(!sv&&'xyzw'.includes(raw[i])&&raw[i])sv=raw[i++];
  else if(Suits.includes(raw[i])&&raw[i]){const s=Suits.indexOf(raw[i++]);domain=domain.filter(c=>Math.floor(c/13)===s);}
  tokens.push({domain,rv,sv});if(tokens.length>n)throw Error('Pattern has more than '+n+' cards.');
 }
 if(!tokens.length)throw Error('Empty pattern.');
 const required=tokens.filter(t=>t.domain.length===1).map(t=>t.domain[0]);
 function fn(cards){const used=new Set(),rmap={},smap={};
  function go(index){if(index===tokens.length)return true;const t=tokens[index];for(const c of cards){if(used.has(c)||!t.domain.includes(c))continue;const r=c%13,s=Math.floor(c/13),oldR=t.rv?rmap[t.rv]:undefined,oldS=t.sv?smap[t.sv]:undefined;
   if(t.rv&&(oldR!==undefined?oldR!==r:Object.values(rmap).includes(r)))continue;if(t.sv&&(oldS!==undefined?oldS!==s:Object.values(smap).includes(s)))continue;
   if(t.rv)rmap[t.rv]=r;if(t.sv)smap[t.sv]=s;used.add(c);if(go(index+1))return true;used.delete(c);if(t.rv&&oldR===undefined)delete rmap[t.rv];if(t.sv&&oldS===undefined)delete smap[t.sv];
  }return false;}return go(0)?1:0;
 }
 return{fn,required,anchor:tokens.length===n&&tokens.reduce((p,t)=>p*t.domain.length,1)<=200000?tokens.map(t=>t.domain):null};
}
function macro(name,n){return cards=>{const ranks=Array(13).fill(0),suits=Array(4).fill(0);for(const c of cards){ranks[c%13]++;suits[Math.floor(c/13)]++;}const shape=suits.filter(Boolean).sort((a,b)=>b-a).join(''),pairs=ranks.filter(x=>x===2).length;
 switch(name){case 'ds':return shape===(n===4?'22':n===5?'221':'2211')?1:0;case 'ss':return shape===(n===4?'211':n===5?'2111':'__')?1:0;case 'ts':return n===6&&shape==='222'?1:0;case 'np':return ranks.every(x=>x<=1)?1:0;case 'nt':return ranks.every(x=>x<=2)?1:0;case 'op':return pairs===1&&ranks.every(x=>x<=2)?1:0;case 'tp':return pairs===2&&ranks.every(x=>x<=2)?1:0;case 'r':return suits.every(x=>x<=1)?1:0;default:throw Error('Unsupported modifier $'+name);}
 };}
function parse(text,game='omaha'){
 const n=Poker.GAMES[game]?.handSize;key(game);if(typeof text!=='string'||!text.trim()||text.length>4000)throw Error('Enter an Omaha range under 4 KB.');text=text.replace(/\s/g,'');let i=0,nodes=0,depth=0;
 function atom(){if(++nodes>200)throw Error('Range is too complex.');if(text[i]==='('){if(++depth>24)throw Error('Too many nested groups.');i++;const node=union();if(text[i++]!==')')throw Error('Unclosed group.');depth--;return node;}
  if(text[i]==='!'){i++;const a=atom();return{fn:c=>a.fn(c)>0?0:1,required:[],anchor:null};}
  const start=i;let brackets=0;while(i<text.length){const c=text[i];if(c==='[')brackets++;if(c===']')brackets--;if(!brackets&&',:!()'.includes(c))break;i++;}if(brackets)throw Error('Unclosed bracket.');const token=text.slice(start,i);if(!token)throw Error('Missing range term.');
  const pct=token.match(/^(\d+(?:\.\d+)?)%(?:-(\d+(?:\.\d+)?)%)?$/);if(pct){const lo=pct[2]===undefined?0:Number(pct[1]),hi=Number(pct[2]??pct[1]);if(lo>hi)throw Error('Percentile band must run low to high.');const upper=percentile(hi,game),lower=percentile(lo,game);return{fn:c=>Math.max(0,upper(c)-lower(c)),required:[],anchor:null};}
  if(token[0]==='$'){const name=token.slice(1);if(!['ds','ss','ts','np','nt','op','tp','r'].includes(name))throw Error('Unsupported modifier '+token);if(name==='ss'&&n===6)throw Error('$ss is undefined for six cards; use an explicit suit pattern such as xxyzw.');return{fn:macro(name,n),required:[],anchor:null};}
  return pattern(token,n);
 }
 function and(){let a=atom();while(text[i]===':'||text[i]==='!'){const op=text[i++],b=atom(),left=a;a={fn:c=>op===':'?Math.min(left.fn(c),b.fn(c)):b.fn(c)>0?0:left.fn(c),required:op===':'?[...new Set([...left.required,...b.required])]:left.required,anchor:left.anchor??(op===':'?b.anchor:null),branches:left.branches??(op===':'?b.branches:null)};}return a;}
 function union(){let a=and();while(text[i]===','){i++;const b=and(),left=a;a={fn:c=>Math.max(left.fn(c),b.fn(c)),required:left.required.filter(c=>b.required.includes(c)),anchor:null,branches:(left.anchor||left.branches)&&(b.anchor||b.branches)?[...(left.anchor?[left.anchor]:left.branches),...(b.anchor?[b.anchor]:b.branches)]:null};}return a;}
 const out=union();if(i!==text.length)throw Error('Unexpected range text: '+text.slice(i));const single=text.match(/^(\d+(?:\.\d+)?)%$/);return{...out,text,...(single?{percent:Number(single[1])}:{})};
}
function prepare(input){const s=Poker.normalizeScenario(input),k=key(s.game),n=Poker.GAMES[s.game].handSize;if(!Array.isArray(s.ranges)||s.ranges.length!==s.hands.length)throw Error('Specify one range or null per player.');
 const boards=Poker.GAMES[s.game].boardCount===2?s.boards:[s.board],boardKnown=boards.flat().filter(c=>c!==null),knownAll=s.hands.flat().filter(c=>c!==null);
 const players=s.hands.map((h,p)=>{const own=h.filter(c=>c!==null),blocked=new Set([...s.dead,...boardKnown,...knownAll.filter(c=>!own.includes(c))]),range=parse(s.ranges[p]??'*',s.game),fixed=[...new Set([...own,...range.required])];if(fixed.length>n||fixed.some(c=>blocked.has(c)))throw Error('Player '+(p+1)+' range conflicts with fixed/dead/board cards.');
  const deck=all.filter(c=>!blocked.has(c)&&!fixed.includes(c));let list=null,mass=0;
  if(range.anchor||range.branches||fixed.length===n){const seen=new Set();list=[];function add(cards){const sorted=cards.slice().sort((a,b)=>a-b),id=sorted.join(',');if(seen.has(id)||new Set(sorted).size!==n||fixed.some(c=>!sorted.includes(c))||sorted.some(c=>blocked.has(c)))return;seen.add(id);const weight=range.fn(sorted);if(weight>0)list.push({cards:sorted,cumulative:mass+=weight});}
   if(fixed.length===n)add(fixed);else{for(const anchor of range.anchor?[range.anchor]:range.branches){const picked=[];function go(j){if(j===n){add(picked);return;}for(const c of anchor[j]){picked.push(c);go(j+1);picked.pop();}}go(0);}}
   if(!list.length)throw Error('Player '+(p+1)+' has no unblocked combinations.');
  }
  if(/^0(?:\.0+)?%$/.test(range.text))throw Error('Player '+(p+1)+' has an empty percentage range.');return{range,fixed,deck,list,mass,unrestricted:/^(?:\*+|\?+|100(?:\.0+)?%)$/.test(range.text)};
 });return{s,n,boards,players};}
function calculate(input,progress=()=>{}){
 const{s,n,boards,players}=prepare(input);if(s.method==='exact')throw Error('Omaha ranges currently use Monte Carlo.');let seed=s.seed>>>0;const random=s.seed===undefined?Math.random:()=>{seed=(seed+0x6D2B79F5)>>>0;let t=seed;t=Math.imul(t^(t>>>15),t|1);t^=t+Math.imul(t^(t>>>7),t|61);return((t^(t>>>14))>>>0)/4294967296;};
 const samples=s.samples??50000,stats=players.map(()=>({equity:0,square:0,win:0,tie:0,quarter:0,highEquity:0,lowEquity:0,highWin:0,highTie:0,lowWin:0,lowTie:0,lowQualify:0}));let total=0,attempts=0,proposals=0,lowAwarded=0;
 function draw(p){if(p.list){const x=random()*p.mass;let a=0,b=p.list.length-1;while(a<b){const mid=(a+b)>>1;if(x<p.list[mid].cumulative)b=mid;else a=mid+1;}return p.list[a].cards;}
  for(let t=0;t<2000000;t++){if(++proposals>Math.max(2000000,Math.min(100000000,samples*10000)))throw Error('Range is too restrictive or impossible after blockers. Narrow with specific cards, or broaden the range.');const d=p.deck.slice();for(let i=0;i<n-p.fixed.length;i++){const j=i+Math.floor(random()*(d.length-i));[d[i],d[j]]=[d[j],d[i]];}const hand=[...p.fixed,...d.slice(0,n-p.fixed.length)];if(random()<p.range.fn(hand))return hand;}throw Error('Could not sample a legal hand from this range.');}
 while(total<samples){if(++attempts>Math.max(100000,Math.min(10000000,samples*500)))throw Error('Ranges overlap too heavily or cannot be dealt together.');const hands=players.map(p=>p.unrestricted?p.fixed.slice():draw(p)),used=new Set([...s.dead,...boards.flat().filter(c=>c!==null)]);let valid=true;for(const h of hands)for(const c of h){if(used.has(c))valid=false;used.add(c);}if(!valid)continue;
  const deck=all.filter(c=>!used.has(c));let pos=0;
  function nextCard(){const j=pos+Math.floor(random()*(deck.length-pos));[deck[pos],deck[j]]=[deck[j],deck[pos]];return deck[pos++];}
  for(let i=0;i<players.length;i++)if(players[i].unrestricted)while(hands[i].length<n)hands[i].push(nextCard());
  const completed=boards.map(b=>b.map(c=>c===null?nextCard():c));
  const scenario={game:s.game,hands,dead:[]};if(boards.length===2)scenario.boards=completed;else scenario.board=completed[0];const outcome=Poker.showdown(scenario);if(outcome.lowWinners.length)lowAwarded++;
  for(let i=0;i<hands.length;i++){const share=outcome.shares[i],t=stats[i];t.equity+=share;t.square+=share*share;t.highEquity+=outcome.highShares[i];t.lowEquity+=outcome.lowShares[i];if(share===1)t.win++;else if(share>0)t.tie++;if(share===.25)t.quarter++;if(outcome.highShares[i]>0)t[outcome.highWinners.length===1?'highWin':'highTie']++;if(outcome.lowShares[i]>0)t[outcome.lowWinners.length===1?'lowWin':'lowTie']++;if(outcome.scores[i].low!==null)t.lowQualify++;}
  total++;if(total%100===0)progress(total/samples);
 }
 progress(1);return{exact:false,total,rangeMode:true,attempts,proposals,lowAwarded:lowAwarded/total,rankingModel:!tables().orders[key(s.game)],stats:stats.map(t=>{const out={};for(const [k,v] of Object.entries(t))if(k!=='square')out[k]=v/total;out.scoop=out.win;out.error=1.96*Math.sqrt(Math.max(0,t.square/total-out.equity*out.equity)/total);return out;})};
}
const api={parse,prepare,calculate,percentile,info};root.OmahaRanges=api;if(typeof module!=='undefined')module.exports=api;
})(typeof self!=='undefined'?self:globalThis);
