const {test}=require('node:test'),assert=require('node:assert/strict'),fs=require('node:fs'),vm=require('node:vm');
const source=fs.readFileSync('crates/anvildroid-gui/src-frontend/main.js','utf8');
function setup(){
 const calls=[],pending=[],toasts=[],requests=[],replies=[];
 class Element{
  constructor(){this.children=[];this.style={};this.events={};}
  setAttribute(){} addEventListener(n,f){this.events[n]=f;}
  appendChild(e){e.parent=this;this.children.push(e);}
  insertAdjacentElement(_,e){e.parent=this.parent;this.parent.children.splice(this.parent.children.indexOf(this)+1,0,e);}
  getBoundingClientRect(){return {width:220,height:this.children.length*30};}
  querySelector(){return {focus(){}};} remove(){this.removed=true;}
 }
 const ctx=vm.createContext({activeMenu:null,probeInstallBusy:false,pendingLaunch:false,pendingAppAction:false,preferenceBusy:false,
 allApps:[],library:{favorites:[]},managedPreferences:new Map(),managedSnapshots:new Map(),window:{innerWidth:1200,innerHeight:800},console,
 document:{createElement:()=>new Element(),body:new Element()},
 tauriInvoke:(cmd,args)=>{calls.push({cmd,args});return new Promise((resolve,reject)=>pending.push({resolve,reject}));},
 controllerRequest:request=>{requests.push(request);return new Promise((resolve,reject)=>replies.push({resolve,reject}));},
 showAppToast:(...args)=>toasts.push(args)});
 const start=source.indexOf('async function appMenuAction('),end=source.indexOf('async function openKeymapOverlay(');
 vm.runInContext(source.slice(start,end),ctx);
 return {ctx,calls,pending,toasts,requests,replies,items:()=>ctx.activeMenu.children.map(c=>c.textContent)};
}
const flush=()=>new Promise(resolve=>setImmediate(resolve));
test('remove option appears only for existing shortcut and targets the selected runtime',async()=>{
 const {ctx,calls,pending,items}=setup();const runtime='r-'+'a'.repeat(32);
 ctx.showContextMenu({clientX:10,clientY:780},'com.example.game','Game',runtime);
 // The editor is reachable from the app menu, next to Compatibility.
 assert.deepEqual(items().slice(items().indexOf('Edit controls'),items().indexOf('Compatibility…')+1),['Edit controls','Mouse as touch','Compatibility…']);
 assert.ok(!items().includes('Remove menu shortcut'));
 assert.equal(calls[0].cmd,'has_app_shortcut');assert.equal(calls[0].args.runtimeId,runtime);
 pending[0].resolve(true);await flush();
 const labels=items();assert.equal(labels[labels.indexOf('Create/update menu shortcut')+1],'Remove menu shortcut');
 ctx.activeMenu.children.find(c=>c.textContent==='Remove menu shortcut').events.click();
 assert.equal(ctx.activeMenu,null);assert.equal(calls[1].cmd,'remove_app_shortcut');assert.equal(calls[1].args.runtimeId,runtime);
 assert.equal(calls[1].args.package,'com.example.game');pending[1].resolve({success:true,message:'Removed'});await flush();
 assert.equal(ctx.pendingAppAction,false);
});
test('missing shortcuts and stale checks never add a remove option to the current menu',async()=>{
 const {ctx,pending,items}=setup();
 ctx.showContextMenu({clientX:10,clientY:10},'com.example.one','One');
 ctx.showContextMenu({clientX:10,clientY:10},'com.example.two','Two');
 pending[0].resolve(true);pending[1].resolve(false);await flush();
 assert.ok(!items().includes('Remove menu shortcut'));
});
test('Default removal needs no Android transition, suppresses duplicates, and reports failures',async()=>{
 const {ctx,calls,pending,toasts}=setup();
 const work=ctx.appMenuAction('remove-shortcut','com.example.game','Game');
 await ctx.appMenuAction('remove-shortcut','com.example.game','Game');
 assert.equal(calls.length,1);assert.equal(calls[0].args.runtimeId,'default');
 pending[0].reject(Error('Permission denied'));await work;
 assert.match(toasts[0][0],/Permission denied/);assert.equal(ctx.pendingAppAction,false);
 const retry=ctx.appMenuAction('remove-shortcut','com.example.game','Game');
 pending[1].resolve({success:false,message:'Foreign entry'});await retry;
 assert.equal(toasts[1][1],'error');assert.match(toasts[1][0],/Foreign entry/);
});
test('clone menus offer clone actions and never offer uninstall or shortcuts',async()=>{
 const {ctx,calls,items}=setup();const runtime='r-'+'a'.repeat(32);
 ctx.managedSnapshots.set(runtime,[{package:'com.example.game',label:'Game',launchable:true,third_party:true},
  {package:'com.example.game',label:'Game (2)',launchable:true,clone:true,user:10,third_party:true},
  {package:'com.android.settings',label:'Settings',launchable:true,third_party:false}]);
 ctx.showContextMenu({clientX:10,clientY:10},'com.example.game','Game',runtime);
 assert.ok(items().includes('Clone app…'));
 ctx.showContextMenu({clientX:10,clientY:10},'com.android.settings','Settings',runtime);
 assert.ok(!items().includes('Clone app…'),'system apps are never cloned');
 const before=calls.length;
 ctx.showContextMenu({clientX:10,clientY:10},'com.example.game','Game (2)',runtime,10);
 assert.deepEqual(items(),['Open clone','Add favorite','Compatibility (shared with original)…','Force-stop…','Rename clone…','Delete clone…']);
 assert.equal(calls.length,before,'clones do not query menu shortcuts');
});

const compatibility=(effective,inherited=false)=>({revision:'a'.repeat(64),settings:{fake_wifi:{explicit:true,inherited:false,effective:true},
 mouse_as_touch:{explicit:effective&&!inherited,inherited,effective}}});
test('Mouse as touch is one click in the app menu and keeps the other setting',async()=>{
 const {ctx,requests,replies,toasts,items}=setup();const runtime='r-'+'b'.repeat(32);
 ctx.showContextMenu({clientX:10,clientY:10},'com.example.game','Game',runtime);
 assert.deepEqual(JSON.parse(JSON.stringify(requests[0])),{op:'compatibility_get',id:runtime,package:'com.example.game'});
 // In place from the start, so a late reply moves nothing under the pointer; dead until its state is known.
 assert.equal(items()[items().indexOf('Edit controls')+1],'Mouse as touch');
 const placed=ctx.activeMenu.children.find(c=>c.textContent==='Mouse as touch');assert.equal(placed.disabled,true);assert.equal(placed.events.click,undefined);
 const order=items().join('|');
 replies[0].resolve(compatibility(false));await flush();
 assert.equal(items().join('|'),order);assert.equal(placed.disabled,false);
 ctx.activeMenu.children.find(c=>c.textContent==='Mouse as touch').events.click();
 assert.equal(ctx.activeMenu,null);
 assert.deepEqual(JSON.parse(JSON.stringify(requests[1])),{op:'compatibility_set',id:runtime,package:'com.example.game',revision:'a'.repeat(64),
  settings:{fake_wifi:true,mouse_as_touch:true}});
 replies[1].resolve({changed:true});await flush();
 assert.match(toasts[0][0],/Mouse as touch on for Game/);assert.equal(toasts[0][1],'success');
});
test('Mouse as touch shows its state, cannot undo a device-wide setting, and ignores stale or bad replies',async()=>{
 let {ctx,requests,replies,toasts,items}=setup();
 ctx.showContextMenu({clientX:10,clientY:10},'com.example.game','Game');
 replies[0].resolve(compatibility(true));await flush();
 const on=ctx.activeMenu.children.find(c=>c.textContent==='✓ Mouse as touch');assert.ok(on);assert.ok(!on.disabled);
 on.events.click();assert.equal(requests[1].settings.mouse_as_touch,false);
 replies[1].reject(new Error('Device changed'));await flush();assert.equal(toasts[0][1],'error');
 ({ctx,replies,items}=setup());
 ctx.showContextMenu({clientX:10,clientY:10},'com.example.game','Game');
 replies[0].resolve(compatibility(true,true));await flush();
 assert.equal(ctx.activeMenu.children.find(c=>c.textContent==='✓ Mouse as touch').disabled,true);
 ({ctx,replies,items}=setup());
 ctx.showContextMenu({clientX:10,clientY:10},'com.example.one','One');
 ctx.showContextMenu({clientX:10,clientY:10},'com.example.two','Two');
 replies[0].resolve(compatibility(true));replies[1].resolve({settings:{}});await flush();
 const dead=ctx.activeMenu.children.find(c=>c.textContent.includes('Mouse as touch'));
 assert.equal(dead.textContent,'Mouse as touch');assert.equal(dead.disabled,true);assert.equal(dead.events.click,undefined);
 ({ctx,replies,items}=setup());
 ctx.showContextMenu({clientX:10,clientY:10},'org.anvildroid.desktop','Waydroid');
 assert.equal(replies.length,0);
});
