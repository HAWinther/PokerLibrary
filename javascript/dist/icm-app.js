'use strict';
const $=id=>document.getElementById(id),money=v=>v.toLocaleString(undefined,{minimumFractionDigits:2,maximumFractionDigits:2}),pct=v=>(v*100).toFixed(2)+'%';
let mode='known',worker=null,generated=null,lastResult=null,lastNames=[];
const PRESETS={
 stt:{weights:[.5,.3,.2],maxPlayers:9,url:'https://www.pokerstars.com/poker/learn/lesson/an-introduction/',note:'PokerStars Learn: nine-player Sit & Go, 50% / 30% / 20%. Applies to at most nine players remaining.'},
 paper:{url:'https://arxiv.org/abs/2610.06028',note:'DE-ICM paper, Appendix E: top 15% of original entrants paid; prizes proportional to rank^−0.8. A research model, not a live operator schedule.'},
 wsop:{weights:[10000000,6000000,3750000,2750000,2250000,1750000,1500000,1250000,1000000],maxPlayers:9,url:'https://www.wsop.com/news/wsop-updates-2026-the-main-event-bubble-set-to-pop-today/',note:'Published 2026 WSOP Main Event final-nine ratios, scaled to your prize-pool input. Final nine only.'},
 custom:{note:'Enter actual payouts from your tournament lobby, first place first. Use whitespace or commas between amounts.'}
};
function stop(){if(worker)worker.terminate();worker=null;$('icmRun').disabled=false;$('icmCancel').hidden=true;$('icmProgress').hidden=true;}
function invalidate(){stop();lastResult=null;$('icmDownload').hidden=true;$('icmResults').innerHTML='<p>Inputs changed. Calculate to update results.</p>';$('icmStatus').textContent='Inputs changed. Ready to calculate.';}
function sourceNote(){
 const p=PRESETS[$('payoutPreset').value];$('payoutSource').replaceChildren();const note=document.createElement('p');note.className='hint';note.textContent=p.note;$('payoutSource').append(note);
 if(p.url){const a=document.createElement('a');a.href=p.url;a.target='_blank';a.rel='noopener';a.textContent='View payout source';$('payoutSource').append(a);}
 $('originalEntriesControl').hidden=$('payoutPreset').value!=='paper';
}
function applyPreset(){
 invalidate();sourceNote();try{
  const key=$('payoutPreset').value,p=PRESETS[key],pool=Number($('icmPool').value);if(key==='custom')return;
  if(!Number.isFinite(pool)||pool<=0)throw Error('Enter a positive prize pool.');
  const total=p.weights?.reduce((a,b)=>a+b,0),values=key==='paper'?ICM.modelPayouts(Number($('originalEntries').value),pool):p.weights.map(x=>x/total*pool);
  $('payoutInput').value=values.map(v=>Number(v.toPrecision(14))).join('\n');
 }catch(e){$('icmStatus').textContent=e.message;}
}
function getField(){
 if(mode==='known')return ICM.parseStacks($('stackInput').value);
 const n=Number($('playersLeft').value),ratio=Number($('heroRatio').value),spread=$('stackSpread').value,seed=Number($('fieldSeed').value),key=JSON.stringify([n,ratio,spread,seed]);
 if(!generated||generated.key!==key)generated={...ICM.generateField(n,ratio,spread,seed),key};
 return{stacks:generated.stacks,names:generated.stacks.map((_,i)=>i===0?'You':'Opponent '+i)};
}
function preview(){try{
 const f=getField(),n=f.stacks.length,total=f.stacks.reduce((a,b)=>a+b,0);
 $('stackSummary').textContent=n.toLocaleString()+' players · '+(n<=10?'Exact ICM':'Near-exact DE-ICM')+' · '+money(total)+' total '+(mode==='estimate'?'average-stack units':'chips');
 $('fieldNote').textContent=mode==='estimate'?'Your stack is '+generated.heroRatio+'× the actual field average. Opponents share '+money(n-generated.heroRatio)+' average-stack units. This is one assumed field; spread and seed affect the result.':'';
 }catch(e){$('stackSummary').textContent=e.message;$('fieldNote').textContent='';}}
function setMode(next){mode=next;generated=null;invalidate();$('knownMode').hidden=mode!=='known';$('estimateMode').hidden=mode!=='estimate';for(const id of ['known','estimate'])$(id+'Tab').setAttribute('aria-pressed',mode===id);if(mode==='estimate'&&['stt','wsop'].includes($('payoutPreset').value)){$('payoutPreset').value='paper';applyPreset();}preview();}
function showResults(r,names){
 lastResult=r;lastNames=names;$('icmResults').replaceChildren();
 const summary=document.createElement('div');summary.className='icm-summary';summary.innerHTML='<div><span class="label">Players</span><strong>'+r.players.toLocaleString()+'</strong></div><div><span class="label">Remaining prize pool</span><strong>'+money(r.remainingPool)+'</strong></div><div><span class="label">Paid places still in play</span><strong>'+r.paidPlaces+'</strong></div>';$('icmResults').append(summary);
 if(mode==='estimate'){const h=r.rows[0],box=document.createElement('div');box.className='hero-value';box.innerHTML='<span class="label">Your ICM value</span><strong>'+money(h.equity)+'</strong><p>'+pct(h.prizeShare)+' of prizes · '+pct(h.chipShare)+' of chips</p><div class="metrics"><span>Win '+pct(h.win)+'</span><span>Cash '+pct(h.cash)+'</span></div>';$('icmResults').append(box);}
 const scroll=document.createElement('div');scroll.className='table-scroll';const table=document.createElement('table');table.innerHTML='<thead><tr><th>Player</th><th>Stack</th><th>Chip share</th><th>ICM value</th><th>Prize share</th><th>Cash chance</th></tr></thead>';const body=document.createElement('tbody');
 r.rows.slice(0,100).forEach((p,i)=>{const row=document.createElement('tr');for(const value of [names[i]??'Player '+(i+1),money(p.stack),pct(p.chipShare),money(p.equity),pct(p.prizeShare),pct(p.cash)]){const cell=document.createElement('td');cell.textContent=value;row.append(cell);}body.append(row);});table.append(body);scroll.append(table);$('icmResults').append(scroll);
 const note=document.createElement('p');note.className='hint';note.textContent=(r.players>100?'First 100 players shown; CSV contains the entire field. ':'')+'Payouts for already eliminated places are excluded. Values use the units of your payouts.';$('icmResults').append(note);
 const detail=document.createElement('details'),title=document.createElement('summary'),info=document.createElement('p');title.textContent='Method and numerical checks';info.className='hint';info.textContent=(r.method==='exact-subset'?'Exact subset enumeration, in floating-point arithmetic. ':'Published DE-ICM Algorithm 1 and Appendix C. Deterministic quadrature; '+r.quadrature.nodes+' nodes, h='+r.quadrature.h+'. ')+'Relative prize-pool conservation error: '+r.diagnostics.relativePoolError.toExponential(2)+'. Maximum placement-column error: '+r.diagnostics.maxColumnError.toExponential(2)+'.';detail.append(title,info);$('icmResults').append(detail);$('icmDownload').hidden=false;
}
$('knownTab').onclick=()=>setMode('known');$('estimateTab').onclick=()=>setMode('estimate');$('stackInput').oninput=()=>{invalidate();preview();};
$('stackFile').onchange=async()=>{
 const file=$('stackFile').files[0];if(!file)return;invalidate();try{
  if(file.size>2e6)throw Error('Use a text file smaller than 2 MB.');const text=await file.text(),parsed=ICM.parseStacks(text);
  mode='known';$('knownMode').hidden=false;$('estimateMode').hidden=true;$('knownTab').setAttribute('aria-pressed','true');$('estimateTab').setAttribute('aria-pressed','false');
  $('stackInput').value=text;$('fileNote').textContent='Loaded '+file.name+' · '+parsed.stacks.length+' players. Your file stays on your device.';preview();
 }catch(e){$('icmStatus').textContent=e.message;}
};
for(const id of ['playersLeft','heroRatio','stackSpread','fieldSeed'])$(id).oninput=()=>{generated=null;invalidate();preview();};
$('regenerateField').onclick=()=>{$('fieldSeed').value=(Number($('fieldSeed').value)+1)>>>0;generated=null;invalidate();preview();};
$('payoutPreset').onchange=applyPreset;$('applyPayout').onclick=applyPreset;
$('payoutInput').oninput=()=>{$('payoutPreset').value='custom';sourceNote();invalidate();};
for(const id of ['icmPool','originalEntries'])$(id).oninput=()=>{$('payoutPreset').value==='custom'?invalidate():applyPreset();};
$('icmCancel').onclick=()=>{stop();$('icmStatus').textContent='Calculation cancelled.';};
$('icmRun').onclick=()=>{
 stop();let field,prizes;try{field=getField();prizes=ICM.parsePayouts($('payoutInput').value);const p=PRESETS[$('payoutPreset').value];if(p.maxPlayers&&field.stacks.length>p.maxPlayers)throw Error('This preset covers at most '+p.maxPlayers+' players. Choose the MTT model or custom payouts.');if($('payoutPreset').value==='paper'&&field.stacks.length>Number($('originalEntries').value))throw Error('Original entrants cannot be less than players remaining.');ICM.validate(field.stacks,prizes);}catch(e){$('icmStatus').textContent=e.message;return;}
 lastResult=null;$('icmDownload').hidden=true;$('icmRun').disabled=true;$('icmCancel').hidden=false;$('icmProgress').hidden=false;$('icmProgress').value=0;$('icmStatus').textContent='Calculating…';worker=new Worker('icm-worker.js?v=icm-2');
 worker.onerror=()=>{stop();$('icmStatus').textContent='Calculation failed. Check inputs or try a smaller field.';};
 worker.onmessage=e=>{if('progress'in e.data){$('icmProgress').value=e.data.progress;$('icmStatus').textContent='Calculating… '+Math.round(e.data.progress*100)+'%';return;}stop();if(e.data.error){$('icmStatus').textContent=e.data.error;return;}showResults(e.data.result,field.names);$('icmStatus').textContent='Complete · '+(e.data.result.method==='exact-subset'?'Exact ICM':'Near-exact DE-ICM');};worker.postMessage({stacks:field.stacks,prizes});
};
$('icmDownload').onclick=()=>{
 if(!lastResult)return;const quote=x=>'"'+String(typeof x==='string'&&/^[=+\-@\t\r]/.test(x)?"'"+x:x).replace(/"/g,'""')+'"';
 const rows=[['Player','Stack','Chip share','ICM value','Prize share','Win chance','Cash chance']];lastResult.rows.forEach((p,i)=>rows.push([lastNames[i]??'Player '+(i+1),p.stack,p.chipShare,p.equity,p.prizeShare,p.win,p.cash]));
 const blob=new Blob([rows.map(r=>r.map(quote).join(',')).join('\n')],{type:'text/csv;charset=utf-8'}),url=URL.createObjectURL(blob),a=document.createElement('a');a.href=url;a.download='icm-results.csv';a.click();setTimeout(()=>URL.revokeObjectURL(url),1000);
};
sourceNote();preview();
