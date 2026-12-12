'use strict';
const assert=require('node:assert/strict'),fs=require('node:fs'),vm=require('node:vm');const ICM=require('../dist/icm-engine.js');
const source=fs.readFileSync(require.resolve('../dist/icm-app.js'),'utf8'),html=fs.readFileSync(require.resolve('../dist/icm.html'),'utf8');
const ids=new Set([...html.matchAll(/id="([^"]+)"/g)].map(m=>m[1]));for(const m of source.matchAll(/\$\('([^']+)'\)/g))assert(ids.has(m[1]),'Missing UI element '+m[1]);
assert(html.indexOf('src="icm-engine.js')<html.indexOf('src="icm-app.js'));
const controls=Object.fromEntries([...ids].map(id=>[id,{value:'',textContent:'',hidden:false,setAttribute(k,v){this[k]=v;}}]));
let previewCalls=0;const context=vm.createContext({ICM,$:id=>controls[id],invalidate:()=>{},preview:()=>previewCalls++});
vm.runInContext("let mode='estimate';",context);
const start=source.indexOf("$('stackFile').onchange=async()=>"),end=source.indexOf("for(const id of ['playersLeft'",start);vm.runInContext(source.slice(start,end),context);
(async()=>{
 for(const[n,named]of [[10,false],[12,true]]){
  const text=named?'name,stack\n'+Array.from({length:n},(_,i)=>'Player '+(i+1)+','+(i+1)*1000).join('\n'):Array.from({length:n},(_,i)=>(i+1)*1000).join('\n');
  controls.stackFile.files=[{name:'test-stacks.txt',size:text.length,text:async()=>text}];await controls.stackFile.onchange();
  assert.equal(controls.stackInput.value,text);assert.equal(vm.runInContext('mode',context),'known');assert(controls.fileNote.textContent.includes(n+' players'));
  assert.equal(controls.knownMode.hidden,false);assert.equal(controls.estimateMode.hidden,true);
  const f=ICM.parseStacks(controls.stackInput.value),r=ICM.calculate(f.stacks,[500,300,200]);assert.equal(r.players,n);assert.equal(r.method,n<=10?'exact-subset':'de-icm');
 }
 const old=controls.stackInput.value;controls.stackFile.files=[{name:'bad.txt',size:3,text:async()=>'-1'}];await controls.stackFile.onchange();assert(controls.icmStatus.textContent);assert.equal(controls.stackInput.value,old);
 controls.stackFile.files=[{name:'huge.txt',size:3e6,text:async()=>{throw Error('Must not read oversized input');}}];await controls.stackFile.onchange();assert(controls.icmStatus.textContent.includes('2 MB'));assert.equal(previewCalls,2);
 console.log('Passed ICM import handler: 10/12 player files, mode switch, full field calculation, malformed/oversized input, DOM contracts.');
})().catch(e=>{console.error(e);process.exitCode=1;});
