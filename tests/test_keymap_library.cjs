const {test}=require('node:test'),assert=require('node:assert/strict'),fs=require('node:fs'),vm=require('node:vm');
const model=require('../crates/anvildroid-gui/src-frontend/keymap-drafts.js');
const source=fs.readFileSync('crates/anvildroid-gui/src-frontend/keymap-library.js','utf8');
class Element{
  constructor(tag='div'){this.tag=tag;this.children=[];this.events={};this.attributes={};this.value='';this.disabled=false;this.text='';}
  set textContent(value){this.text=String(value);this.children=[];}
  get textContent(){return this.text+this.children.map(c=>c.textContent).join(' ');}
  appendChild(child){if(child.tag==='#fragment')this.children.push(...child.children);else this.children.push(child);return child;}
  replaceChildren(...children){this.children=[];this.text='';for(const child of children)this.appendChild(child);}
  addEventListener(name,callback){this.events[name]=callback;}
  setAttribute(name,value){this.attributes[name]=value;}
}
function setup(){
  const elements=new Map(),calls=[],edits=[],exports=[],dialogs=[],states={managed:[],default:{id:'default',state:'Running'},profiles:new Map(),schemes:null,exportPath:null,exportError:null,failList:false};
  const el=id=>{if(!elements.has(id))elements.set(id,new Element());return elements.get(id);};
  const invoke=async(command,payload)=>{
    if(command==='export_keymap_scheme'){
      exports.push(payload);if(states.exportError)throw states.exportError;
      return {runtime_id:payload.id,package:payload.package,scheme_id:payload.schemeId,path:payload.path,bytes:128};
    }
    const {request}=payload;
    calls.push(request);
    if(request.op==='list'){if(states.failList)throw new Error('Controller unavailable');return states.managed;}
    if(request.op==='refresh')return states.default;
    if(request.op==='keymaps'){const report=states.profiles.get(request.id);if(report instanceof Error)throw report;return report||{runtime_id:request.id,profiles:[],invalid_count:0};}
    if(request.op==='keymap_scheme'){if(states.schemes instanceof Error)throw states.schemes;return states.schemes;}
    throw new Error('Unexpected operation');
  };
  const ctx=vm.createContext({window:{AnvilKeymapDrafts:model,AnvilAppIdentity:(runtime,pkg)=>({label:pkg==='com.test.game'?'Test Game':'',icon:null}),AnvilKeymapActions:{open:async(...args)=>edits.push(args),showApps:()=>edits.push(['apps'])},localStorage:{length:0},__TAURI__:{core:{invoke},dialog:{save:async options=>{dialogs.push(options);return states.exportPath;}}},addEventListener(){}},document:{getElementById:el,createElement:tag=>new Element(tag),createDocumentFragment:()=>new Element('#fragment')}});
  vm.runInContext(source,ctx);
  return {el,calls,edits,exports,dialogs,states,api:ctx.window.AnvilKeymapLibrary};
}
function report(runtime,pkg='com.test.game'){
  return {runtime_id:runtime,invalid_count:0,profiles:[{runtime,package:pkg,bindings:[{evdev:30,nx:100,ny:200,kind:'tap'}],source:'runtime'}]};
}
function descendants(element,tag){return element.children.flatMap(c=>[...(c.tag===tag?[c]:[]),...descendants(c,tag)]);}
const chips=element=>descendants(element,'span').filter(c=>c.className==='controls-chip');
test('Controls entry stays library-only and diagnostics/shortcuts start collapsed',()=>{
  const html=fs.readFileSync('crates/anvildroid-gui/src-frontend/index.html','utf8');
  assert.doesNotMatch(html,/id="keymap-editor-development"|src="keymap-editor.js"|Refresh saved keymaps|not active/);
  assert.match(html,/<details class="controls-details">\s*<summary>Touch diagnostics/);
  assert.match(html,/<kbd>F4<\/kbd> Show \/ hide key hints<\/span><span><kbd>Ctrl\+Shift\+Q<\/kbd> Next scheme<\/span>/);
  const {calls,edits}=setup();assert.equal(calls.length,0);assert.equal(edits.length,0);
});
test('Default Frozen profiles load alongside managed profiles, with scoped editing and filter',async()=>{
  const {api,el,states,calls,edits}=setup();states.default.state='Frozen';
  states.managed=[{id:'r-one',name:'Gaming',state:'Running'}];
  states.profiles.set('default',report('default'));states.profiles.set('r-one',report('r-one'));
  await api.refresh();
  assert.ok(calls.some(r=>r.op==='keymaps'&&r.id==='default'));
  assert.match(el('keymap-saved-list').textContent,/System Waydroid/);assert.match(el('keymap-saved-list').textContent,/Gaming/);
  assert.doesNotMatch(el('keymap-saved-list').textContent,/not active|Legacy/);
  assert.ok(el('probe-runtime').children.some(o=>o.value==='default'));
  el('probe-runtime').value='default';el('probe-runtime').events.change();assert.equal(el('install-touch-probe').disabled,false);
  el('keymap-runtime-filter').value='default';el('keymap-runtime-filter').events.change();
  assert.doesNotMatch(el('keymap-saved-list').textContent,/Gaming/);
  // Each listed app has one Edit controls button that opens the editor for exactly that app and device.
  assert.equal(edits.length,0);
  const edit=descendants(el('keymap-saved-list'),'button').filter(b=>b.textContent==='Edit controls');
  assert.equal(edit.length,1);assert.equal(edit[0].attributes['aria-label'],'Edit controls · Test Game');assert.equal(edit[0].disabled,false);
  assert.match(edit[0].className,/btn-primary/);
  await edit[0].events.click();
  assert.deepEqual(edits,[['default','com.test.game','Test Game']]);
  assert.equal(edit[0].textContent,'Edit controls');assert.equal(edit[0].disabled,false);
  assert.match(el('keymap-saved-list').textContent,/press F2 in its window/);
  assert.match(el('keymap-saved-list').textContent,/While playing, Ctrl\+Shift\+Q switches the game to its next scheme\./);
  assert.doesNotMatch(el('keymap-saved-list').textContent,/keymap/i);
});
test('Empty page explains the three steps, the in-game shortcuts and leads to Apps',async()=>{
  const {api,el,edits}=setup();await api.refresh();
  const text=el('keymap-saved-list').textContent;
  assert.match(text,/No game has controls yet/);
  for(const step of [/Open the game/,/Open the editor/,/Edit controls, or press F2 in the game window/,/Place buttons and press keys/,/then Save/])assert.match(text,step);
  assert.deepEqual(descendants(el('keymap-saved-list'),'kbd').map(k=>k.textContent),['F2','F3','F4','Ctrl+Shift+Q']);
  assert.match(text,/Ctrl\+Shift\+Q\s+Next scheme/);
  assert.match(text,/Controls on \/ off/);assert.match(text,/Show \/ hide key hints/);
  assert.doesNotMatch(text,/keymap/i);
  await descendants(el('keymap-saved-list'),'button').find(b=>b.textContent==='Choose a game').events.click();
  assert.deepEqual(edits,[['apps']]);
});
test('Managed inventory failure does not block Default, failed refresh retains profiles',async()=>{
  const {api,el,states}=setup();states.failList=true;states.profiles.set('default',report('default'));
  await api.refresh();assert.match(el('keymap-saved-list').textContent,/com.test.game/);
  states.profiles.set('default',new Error('Read timed out'));await api.refresh();
  assert.match(el('keymap-saved-list').textContent,/com.test.game/);assert.match(el('keymap-saved-list').textContent,/Read timed out/);
  states.profiles.set('default',{runtime_id:'default',profiles:[],invalid_count:0});await api.refresh();
  assert.doesNotMatch(el('keymap-saved-list').textContent,/com.test.game/);
  assert.equal(el('keymap-list-refresh').disabled,false);assert.equal(el('keymap-saved-list').attributes['aria-busy'],'false');
});
test('Cached stopped profiles remain visible, but editing is disabled',async()=>{
  const {api,el,states}=setup();states.profiles.set('default',report('default'));await api.refresh();
  states.default.state='Stopped';await api.refresh();
  assert.match(el('keymap-saved-list').textContent,/com.test.game/);
  assert.match(el('keymap-saved-list').textContent,/Stopped/);
  assert.equal(el('install-touch-probe').disabled,true);
  const edit=descendants(el('keymap-saved-list'),'button').find(b=>b.textContent==='Edit controls');
  assert.equal(edit.disabled,true);assert.match(edit.title,/Start this device/);
});
test('Invalid native scope, duplicate packages or bindings never replace cached profiles',async()=>{
  const {api,el,states}=setup();states.profiles.set('default',report('default'));await api.refresh();
  for(const mutate of [r=>r.runtime_id='r-other',r=>r.profiles[0].runtime='r-other',r=>r.profiles[0].bindings[0].nx=65536,r=>r.profiles.push(r.profiles[0])]){
    const bad=report('default','com.bad.profile');mutate(bad);states.profiles.set('default',bad);await api.refresh();
    assert.match(el('keymap-saved-list').textContent,/com.test.game/);assert.doesNotMatch(el('keymap-saved-list').textContent,/com.bad.profile/);
  }
});
test('Late refresh cannot overwrite a newer runtime snapshot',async()=>{
  const {api,el,states}=setup();let resolveOld;
  states.profiles.set('default',report('default','com.old.app'));
  // Hold only the first runtime inventory; the second refresh completes first.
  const old=states.profiles.get('default');states.profiles.set('default',new Promise(resolve=>{resolveOld=resolve;}));
  const first=api.refresh();await new Promise(resolve=>setImmediate(resolve));
  states.profiles.set('default',report('default','com.new.app'));await api.refresh();
  resolveOld(old);await first;
  assert.match(el('keymap-saved-list').textContent,/com.new.app/);assert.doesNotMatch(el('keymap-saved-list').textContent,/com.old.app/);
});

test('Advanced runtime profiles validate and show truthful type and bounded parameters',async()=>{
  const {api,el,states}=setup();
  const result=report('default');
  result.profiles[0].bindings=['wasd','swipe','repeat','skill','macro','aim'].map((kind,i)=>({
    evdev:i===0?17:101+i,nx:100,ny:200,kind,end_nx:400,end_ny:500,duration_ms:250,repeat_count:3}));
  states.profiles.set('default',result);await api.refresh();
  const titles=chips(el('keymap-saved-list')).map(c=>c.title);
  assert.deepEqual(titles,['Joystick · W A S D','Swipe · Home · takes 250 ms','Repeat tap · Up · every 250 ms while held',
    'Skill · Page Up','Macro · Left · 3 taps, 250 ms apart','Aim point · Right · left mouse fires']);
  assert.deepEqual(chips(el('keymap-saved-list')).map(c=>c.textContent),['W A S D Joystick','Home Swipe','Up Repeat tap','Page Up Skill','Left Macro','Right Aim point']);
  for(const title of titles)assert.doesNotMatch(title,/\d+, \d+|endpoint|Key \d/);
  for(const mutate of [b=>b.kind='unknown',b=>b.duration_ms=49,b=>b.duration_ms=NaN,
                      b=>b.repeat_count=21,b=>b.end_nx=65536,b=>b.duration_ms=5000]){
    const bad=report('default','com.bad.advanced');
    bad.profiles[0].bindings=[{evdev:100,nx:0,ny:0,kind:'macro',end_nx:0,end_ny:0,duration_ms:250,repeat_count:3}];
    mutate(bad.profiles[0].bindings[0]);states.profiles.set('default',bad);await api.refresh();
    assert.doesNotMatch(el('keymap-saved-list').textContent,/com.bad.advanced/);
    assert.match(el('keymap-saved-list').textContent,/com.test.game/);
  }
  const conflict=report('default','com.bad.advanced');conflict.profiles[0].bindings.push({
    evdev:17,nx:0,ny:0,kind:'wasd',end_nx:100,end_ny:100,duration_ms:250,repeat_count:3});
  states.profiles.set('default',conflict);await api.refresh();
  assert.doesNotMatch(el('keymap-saved-list').textContent,/com.bad.advanced/);
});

test('V3 sources display mouse, pointer and look settings and reject invalid regions',async()=>{
  const {api,el,states}=setup();
  const binding=(kind,input_source,evdev)=>({kind,input_source,evdev,nx:32768,ny:32768,end_nx:49152,end_ny:32768,
    duration_ms:250,repeat_count:3,end_mode:'release',radius:8192,ramp_ms:80,look_width:8192,look_height:8192,
    sensitivity_x:100,sensitivity_y:150,invert_y:1,activation:'capture'});
  const good=report('default');good.profiles[0].bindings=[binding('look','mouse',273),binding('mouse_touch','pointer',0),binding('tap','keyboard',273)];
  states.profiles.set('default',good);await api.refresh();
  const shown=chips(el('keymap-saved-list'));
  assert.deepEqual(shown.map(c=>c.textContent),['Right mouse Mouse camera','Mouse Mouse touch','Key 273 Tap']);
  assert.equal(shown[0].title,'Mouse camera · Right mouse · press to turn on or off · sensitivity 100% / 150% · up and down inverted');
  assert.doesNotMatch(shown[0].title,/8192|region|radius/);
  for(const mutate of [b=>b.input_source='invalid',b=>b.evdev=277,b=>b.look_width=32768,b=>b.nx=0,
    b=>b.sensitivity_y=9,b=>b.invert_y=2,b=>b.activation='invalid',b=>b.radius=255,b=>b.ramp_ms=1001]){
    const bad=report('default','com.bad.vthree');bad.profiles[0].bindings=[binding('look','mouse',273)];
    mutate(bad.profiles[0].bindings[0]);states.profiles.set('default',bad);await api.refresh();
    assert.doesNotMatch(el('keymap-saved-list').textContent,/com.bad.vthree/);
    assert.match(el('keymap-saved-list').textContent,/com.test.game/);
  }
  const duplicate=report('default','com.bad.duplicate');duplicate.profiles[0].bindings=[binding('look','mouse',273),binding('look','keyboard',17)];
  states.profiles.set('default',duplicate);await api.refresh();assert.doesNotMatch(el('keymap-saved-list').textContent,/com.bad.duplicate/);
});

test('Scheme requests use exact typed scope, fresh revisions and validated response',async()=>{
  const {api,states,calls}=setup(),p={runtime:'default',package:'com.test.game'};
  const result={runtime_id:'default',package:p.package,revision:'a'.repeat(64),selected:'default',schemes:[{id:'default',name:'Default',binding_count:1,reference:null}]};
  states.schemes=result;await api.schemeRequest(p);
  assert.deepEqual(JSON.parse(JSON.stringify(calls.at(-1))),{op:'keymap_scheme',id:'default',package:p.package,action:'list',scheme_id:'',name:'',revision:'',content:''});
  await api.schemeRequest(p,'clone','default','New name');
  assert.equal(calls.at(-1).revision,result.revision);assert.equal(calls.at(-1).name,'New name');
  states.schemes={...result,package:'com.other.app',revision:'b'.repeat(64)};
  await assert.rejects(api.schemeRequest(p,'rename','default','Bad response'),/Invalid scheme response/);
  states.schemes=result;await api.schemeRequest(p,'rename','default','Good response');
  assert.equal(calls.at(-1).revision,result.revision);
  for(const bad of [{...result,selected:'missing'},{...result,schemes:[...result.schemes,...result.schemes]},
    {...result,schemes:[{...result.schemes[0],binding_count:65}]},
    {...result,schemes:[{...result.schemes[0],reference:{width:0,height:1080,orientation:'landscape'}}]}]){
    assert.throws(()=>api.validateSchemes(bad,p));
  }
});

test('Schemes live in existing app library row and load only when expanded',async()=>{
  const {api,states,el,calls}=setup();states.profiles.set('default',report('default'));
  states.schemes={runtime_id:'default',package:'com.test.game',revision:'a'.repeat(64),selected:'default',schemes:[{id:'default',name:'Default',binding_count:1,reference:null}]};
  await api.refresh();assert.ok(!calls.some(r=>r.op==='keymap_scheme'));
  const detail=descendants(el('keymap-saved-list'),'details').find(d=>d.children.some(c=>c.textContent==='Schemes'));
  assert.ok(detail);detail.open=true;detail.events.toggle();await new Promise(resolve=>setImmediate(resolve));
  assert.ok(calls.some(r=>r.op==='keymap_scheme'&&r.action==='list'));
  const tools=descendants(el('keymap-saved-list'),'tr').find(r=>r.className==='controls-scheme-row');
  assert.equal(tools.hidden,false);
  for(const label of ['Use','New','Clone','Rename','Reset…','Remove…','Export','Import…'])assert.ok(descendants(tools,'button').some(b=>b.textContent===label),label);
  assert.match(tools.textContent,/Active Default/);assert.match(tools.textContent,/add a scheme without switching to it/);
  // The active scheme is already in use; names are required before New, Clone and Rename reach the controller.
  const use=descendants(tools,'button').find(b=>b.textContent==='Use');assert.equal(use.disabled,true);assert.match(use.title,/already active/);
  const sent=calls.length;await descendants(tools,'button').find(b=>b.textContent==='New').events.click();
  assert.equal(calls.length,sent);assert.match(tools.textContent,/Type a name/);
});
test('A new scheme is announced as not in use and Use now activates it',async()=>{
  const {api,states,el,calls}=setup();states.profiles.set('default',report('default'));
  const custom='s-'+'2'.repeat(32),base={runtime_id:'default',package:'com.test.game',revision:'a'.repeat(64),selected:'default',
    schemes:[{id:'default',name:'Default',binding_count:1,reference:null}]};
  states.schemes=base;await api.refresh();
  const detail=descendants(el('keymap-saved-list'),'details').find(d=>d.children.some(c=>c.textContent==='Schemes'));
  detail.open=true;detail.events.toggle();await new Promise(resolve=>setImmediate(resolve));
  const tools=descendants(el('keymap-saved-list'),'tr').find(r=>r.className==='controls-scheme-row');
  assert.ok(!descendants(tools,'button').some(b=>b.textContent==='Use now'));
  descendants(tools,'input').find(e=>e.type==='text').value='PvP';
  states.schemes={...base,revision:'b'.repeat(64),schemes:[...base.schemes,{id:custom,name:'PvP',binding_count:0,reference:null}]};
  await descendants(tools,'button').find(b=>b.textContent==='New').events.click();
  assert.equal(calls.at(-1).action,'create');
  assert.match(tools.textContent,/Scheme “PvP” added\. It is not in use yet: “Default” is still active\./);
  assert.equal(descendants(tools,'select')[0].value,custom);
  states.schemes={...states.schemes,revision:'c'.repeat(64),selected:custom};
  await descendants(tools,'button').find(b=>b.textContent==='Use now').events.click();
  assert.deepEqual([calls.at(-1).action,calls.at(-1).scheme_id],['select',custom]);
  assert.match(tools.textContent,/Now using “PvP”/);assert.match(tools.textContent,/Active PvP/);
  assert.ok(!descendants(tools,'button').some(b=>b.textContent==='Use now'));
});
test('Reset and Remove ask before changing a scheme',async()=>{
  const {api,states,el,calls}=setup();states.profiles.set('default',report('default'));
  states.schemes={runtime_id:'default',package:'com.test.game',revision:'a'.repeat(64),selected:'default',schemes:[{id:'default',name:'Default',binding_count:1,reference:null}]};
  assert.match(source,/\['remove','reset'\]\.includes\(action\)&&typeof AppDialog!=='undefined'/);
  assert.match(source,/title:'Reset scheme'/);assert.match(source,/title:'Remove scheme'/);
  await api.refresh();assert.ok(calls.length);
});

test('Scheme names share the backend 48 Unicode code point bound in responses and authoring',async()=>{
  const {api,states,el,calls}=setup(),p={runtime:'default',package:'com.test.game'};
  states.profiles.set('default',report('default'));
  states.schemes={runtime_id:p.runtime,package:p.package,revision:'a'.repeat(64),selected:'default',
    schemes:[{id:'default',name:'🎮'.repeat(48),binding_count:1,reference:null}]};
  assert.equal(api.validateSchemes(states.schemes,p).schemes[0].name,states.schemes.schemes[0].name);
  assert.throws(()=>api.validateSchemes({...states.schemes,schemes:[{...states.schemes.schemes[0],name:'🎮'.repeat(49)}]},p));
  await api.refresh();
  const detail=descendants(el('keymap-saved-list'),'details').find(d=>d.children.some(c=>c.textContent==='Schemes'));
  detail.open=true;detail.events.toggle();await new Promise(resolve=>setImmediate(resolve));
  const tools=descendants(el('keymap-saved-list'),'tr').find(r=>r.className==='controls-scheme-row');
  const input=descendants(tools,'input').find(e=>e.type==='text');assert.equal(input.maxLength,96);
  input.value='🎮'.repeat(48);
  await descendants(tools,'button').find(b=>b.textContent==='Rename').events.click();
  assert.equal(calls.at(-1).name,'🎮'.repeat(48));
  const sent=calls.length;
  await assert.rejects(api.schemeRequest(p,'rename','default','🎮'.repeat(49)),/at most 48 characters/);
  await assert.rejects(api.schemeRequest(p,'rename','default','A'.repeat(49)),/at most 48 characters/);
  assert.equal(calls.length,sent);
});

test('Zoom chips read "Scroll Zoom" or "Ctrl + Scroll Zoom" and explain themselves in plain words',async()=>{
  const {api,el,states}=setup();
  const base={nx:20000,ny:30000,end_nx:36384,end_ny:30000,duration_ms:250,repeat_count:3,input_source:'pointer',end_mode:'legacy',radius:0,ramp_ms:0,
    look_width:0,look_height:0,sensitivity_x:100,sensitivity_y:0,invert_y:0,activation:'hold',evdev:0,
    up_key:0,left_key:0,down_key:0,right_key:0,walk_key:0,walk_radius:0,suspend_key:0,drag_shot:0,skill_mode:0,cancel_key:0,cancel_x:0,cancel_y:0};
  const zoom={...base,kind:'zoom',zoom_trigger:'scroll',zoom_centre:'pointer'};
  const show=async bindings=>{const r=report('default');r.profiles[0].bindings=bindings;states.profiles.set('default',r);await api.refresh();return chips(el('keymap-saved-list'));};
  // Zoom and Mouse touch both have no key; they still sit side by side.
  let shown=await show([zoom,{...base,kind:'mouse_touch'},{evdev:30,nx:100,ny:200,kind:'tap'}]);
  assert.equal(shown.length,3);
  assert.equal(shown[0].textContent.trim().replace(/\s+/g,' '),'Scroll Zoom');
  assert.equal(shown[0].title,'Zoom · Scroll · the mouse wheel pinches with two fingers · zooms where the mouse points · speed 100%');
  shown=await show([{...zoom,activation:'capture',zoom_trigger:'ctrl_scroll',invert_y:1,zoom_centre:'spot',sensitivity_x:250}]);
  assert.equal(shown[0].textContent.trim().replace(/\s+/g,' '),'Ctrl + Scroll Zoom');
  assert.equal(shown[0].title,'Zoom · Ctrl + Scroll · the mouse wheel pinches with two fingers · zooms around its spot on the game · speed 250%');
  assert.doesNotMatch(shown[0].title,/\d{4,}|nx|ny/); // no coordinates
  const r=report('default');r.profiles[0].bindings=[zoom];
  for(const mutate of [b=>b.evdev=30,b=>b.input_source='keyboard',b=>b.sensitivity_x=9,b=>b.activation='auto',b=>b.zoom_trigger='ctrl_scroll',
      b=>b.zoom_centre='spot',b=>delete b.zoom_trigger,b=>delete b.zoom_centre,b=>delete b.up_key,b=>b.kind='pinch']){
    const bad=JSON.parse(JSON.stringify(r));bad.profiles[0].package='com.bad.zoom';mutate(bad.profiles[0].bindings[0]);
    states.profiles.set('default',bad);await api.refresh();assert.doesNotMatch(el('keymap-saved-list').textContent,/com.bad.zoom/);
  }
  const twice=JSON.parse(JSON.stringify(r));twice.profiles[0].package='com.bad.zoom';twice.profiles[0].bindings.push({...zoom});
  states.profiles.set('default',twice);await api.refresh();assert.doesNotMatch(el('keymap-saved-list').textContent,/com.bad.zoom/);
  // The zoom names belong to Zoom alone.
  const stray=JSON.parse(JSON.stringify(r));stray.profiles[0].package='com.bad.zoom';stray.profiles[0].bindings=[{...base,kind:'mouse_touch',zoom_trigger:'scroll',zoom_centre:'pointer'}];
  states.profiles.set('default',stray);await api.refresh();assert.doesNotMatch(el('keymap-saved-list').textContent,/com.bad.zoom/);
});

test('V4 custom directions, walk modifier, suspend, skill cancel and pointer walk validate',async()=>{
  const {api,el,states}=setup();
  const base={nx:32768,ny:32768,end_nx:40000,end_ny:40000,duration_ms:250,repeat_count:1,input_source:'keyboard',end_mode:'release',radius:8192,ramp_ms:80,
    look_width:8192,look_height:8192,sensitivity_x:100,sensitivity_y:100,invert_y:0,activation:'hold',
    up_key:0,left_key:0,down_key:0,right_key:0,walk_key:0,walk_radius:0,suspend_key:0,drag_shot:0,skill_mode:0,cancel_key:0,cancel_x:0,cancel_y:0};
  const r=report('default');r.profiles[0].bindings=[{...base,kind:'wasd',evdev:103,up_key:103,left_key:105,down_key:108,right_key:106,walk_key:42,walk_radius:40},
    {...base,kind:'look',evdev:57,activation:'capture',suspend_key:56},
    {...base,kind:'skill',evdev:16,skill_mode:2,cancel_key:18,cancel_x:0,cancel_y:0},
    {...base,kind:'walk',input_source:'mouse',evdev:273}];
  states.profiles.set('default',r);await api.refresh();
  const titles=chips(el('keymap-saved-list')).map(c=>c.title);
  assert.match(titles[0],/^Joystick · Arrow keys · Left Shift walks slowly \(40%\)$/);
  assert.match(titles[1],/Left Alt shows the cursor/);assert.match(titles[2],/^Skill · Q · press again to cast · E cancels$/);assert.match(titles[3],/^Right-click move · Right mouse$/);
  for(const mutate of [b=>b.left_key=103,b=>b.walk_key=60,b=>b.walk_radius=9,b=>b.suspend_key=56,b=>delete b.right_key]){
    const bad=JSON.parse(JSON.stringify(r));bad.profiles[0].package='com.bad.vfour';mutate(bad.profiles[0].bindings[0]);
    states.profiles.set('default',bad);await api.refresh();assert.doesNotMatch(el('keymap-saved-list').textContent,/com.bad.vfour/);
  }
});

test('Export uses native Save dialog and bounded Rust file command; cancel and errors are truthful',async()=>{
  const {api,states,el,exports,dialogs}=setup();states.profiles.set('default',report('default'));
  states.schemes={runtime_id:'default',package:'com.test.game',revision:'a'.repeat(64),selected:'default',schemes:[{id:'default',name:'Default',binding_count:1,reference:null}]};
  await api.refresh();const detail=descendants(el('keymap-saved-list'),'details').find(d=>d.children.some(c=>c.textContent==='Schemes'));
  detail.open=true;detail.events.toggle();await new Promise(resolve=>setImmediate(resolve));
  const tools=descendants(el('keymap-saved-list'),'tr').find(r=>r.className==='controls-scheme-row');
  const save=descendants(tools,'button').find(b=>b.textContent==='Export');
  await save.events.click();assert.equal(exports.length,0);assert.match(tools.textContent,/Export cancelled/);
  assert.match(dialogs[0].defaultPath,/com.test.game-default.anvildroid.json$/);
  states.exportPath='/tmp/my-controls.json';await save.events.click();assert.equal(exports.length,1);
  assert.deepEqual(JSON.parse(JSON.stringify(exports[0])),{id:'default',package:'com.test.game',schemeId:'default',revision:'a'.repeat(64),path:states.exportPath});
  assert.match(tools.textContent,/Scheme file saved/);
  states.exportError=new Error('Choose a new scheme export filename');await save.events.click();
  assert.match(tools.textContent,/Choose a new scheme export filename/);assert.doesNotMatch(tools.textContent,/Scheme file saved/);
  assert.doesNotMatch(source,/createObjectURL|revokeObjectURL|link.download/);
  const rust=fs.readFileSync('crates/anvildroid-gui/src/main.rs','utf8');
  assert.match(rust,/async fn export_keymap_scheme/);assert.match(rust,/export_runtime_diagnostics,\s*export_keymap_scheme,/);
});

test('Automatic FPS camera inventory keeps F5 and Alt, rejects auto on other controls',async()=>{
  const {api,states,el}=setup();
  const r=report('default');
  r.profiles[0].bindings=[{kind:'look',evdev:63,input_source:'keyboard',nx:32768,ny:32768,
    end_nx:49152,end_ny:32768,duration_ms:250,repeat_count:3,end_mode:'release',radius:0,ramp_ms:0,
    look_width:8192,look_height:8192,sensitivity_x:100,sensitivity_y:100,invert_y:0,activation:'auto',
    up_key:0,left_key:0,down_key:0,right_key:0,walk_key:0,walk_radius:0,suspend_key:56,
    drag_shot:0,skill_mode:0,cancel_key:0,cancel_x:0,cancel_y:0}];
  states.profiles.set('default',r);await api.refresh();
  const chip=chips(el('keymap-saved-list'))[0];
  assert.equal(chip.textContent,'F5 Mouse camera');assert.match(chip.title,/always on.*Left Alt shows the cursor/);
  const bad=JSON.parse(JSON.stringify(r));bad.profiles[0].package='com.bad.auto';
  bad.profiles[0].bindings[0].kind='swipe';bad.profiles[0].bindings[0].suspend_key=0;
  states.profiles.set('default',bad);await api.refresh();
  assert.doesNotMatch(el('keymap-saved-list').textContent,/com.bad.auto/);
});
test('A control with a label shows it on the chip and in the tooltip, always as plain text',async()=>{
  const {api,el,states}=setup();
  const show=async(bindings,extra={})=>{const r=report('default');Object.assign(r.profiles[0],extra);r.profiles[0].bindings=bindings;
    states.profiles.set('default',r);await api.refresh();return chips(el('keymap-saved-list'));};
  const text=chip=>chip.textContent.trim().replace(/\s+/g,' ');
  let shown=await show([{evdev:57,nx:100,ny:200,kind:'tap',label:'Jump'},{evdev:19,nx:300,ny:400,kind:'hold',label:''},{evdev:30,nx:1,ny:2,kind:'tap'}],{hint_opacity:60});
  assert.deepEqual(shown.map(text),['Space Tap – Jump','R Hold','A Tap']);
  assert.deepEqual(shown.map(c=>c.title),['“Jump” · Tap · Space','Hold · R','Tap · A']);
  assert.deepEqual(shown.map(c=>c.children.length),[3,2,2]);
  assert.equal(shown[0].children[2].className,'controls-chip-label');
  // Markup in a label is data: it becomes the text of one span, never elements.
  const hostile='<b onload>&"';assert.equal(hostile.length,12);
  shown=await show([{evdev:57,nx:100,ny:200,kind:'tap',label:hostile},{evdev:19,nx:300,ny:400,kind:'tap',label:'   '}]);
  assert.equal(shown[0].children[2].text,`– ${hostile}`);assert.equal(shown[0].children[2].children.length,0);
  assert.equal(descendants(el('keymap-saved-list'),'img').length,0);
  assert.equal(shown[0].title,`“${hostile}” · Tap · Space`);
  assert.equal(text(shown[1]),'R Tap'); // a label of spaces is no label
  assert.doesNotMatch(source,/innerHTML|insertAdjacentHTML|outerHTML|document\.write/);
  // Labels and opacity outside what the format allows hide the whole profile.
  const good=report('default');good.profiles[0].bindings[0].label='Jump';
  for(const mutate of [p=>p.bindings[0].label='A'.repeat(13),p=>p.bindings[0].label='caf\u00e9',p=>p.bindings[0].label='a\nb',p=>p.bindings[0].label='a\tb',
      p=>p.bindings[0].label='\x7f',p=>p.bindings[0].label=7,p=>p.bindings[0].label=null,p=>p.bindings[0].label=['Jump'],p=>p.bindings[0].label={toString:()=>'x'},
      p=>p.hint_opacity=9,p=>p.hint_opacity=101,p=>p.hint_opacity=60.5,p=>p.hint_opacity='60',p=>p.hint_opacity=null]){
    const bad=JSON.parse(JSON.stringify(good));bad.profiles[0].package='com.bad.label';mutate(bad.profiles[0]);
    states.profiles.set('default',bad);await api.refresh();assert.doesNotMatch(el('keymap-saved-list').textContent,/com.bad.label/);
  }
  for(const fine of [p=>p.bindings[0].label='A'.repeat(12),p=>p.bindings[0].label=' ~',p=>p.hint_opacity=10,p=>p.hint_opacity=100]){
    const ok=JSON.parse(JSON.stringify(good));ok.profiles[0].package='com.fine.label';fine(ok.profiles[0]);
    states.profiles.set('default',ok);await api.refresh();assert.match(el('keymap-saved-list').textContent,/com.fine.label/);
  }
});
test('Switching scheme updates the labels on the chips, and a bad label in the reply is refused',async()=>{
  const {api,states,el}=setup();states.profiles.set('default',report('default'));
  const reply=bindings=>({runtime_id:'default',package:'com.test.game',revision:'a'.repeat(64),selected:'default',hint_opacity:40,bindings,
    schemes:[{id:'default',name:'Default',binding_count:bindings.length,reference:null}]});
  states.schemes=reply([{evdev:57,nx:100,ny:200,kind:'tap',label:'Jump'}]);
  await api.refresh();
  assert.equal(chips(el('keymap-saved-list'))[0].textContent,'A Tap');
  const detail=descendants(el('keymap-saved-list'),'details').find(d=>d.children.some(c=>c.textContent==='Schemes'));
  detail.open=true;detail.events.toggle();await new Promise(resolve=>setImmediate(resolve));
  assert.equal(chips(el('keymap-saved-list'))[0].textContent.replace(/\s+/g,' '),'Space Tap – Jump');
  const p={runtime:'default',package:'com.test.game'};
  for(const bad of [reply([{evdev:57,nx:100,ny:200,kind:'tap',label:'x'.repeat(13)}]),reply([{evdev:57,nx:100,ny:200,kind:'tap',label:'\u0000'}]),
      {...reply([]),hint_opacity:0}])assert.throws(()=>api.validateSchemes(bad,p),/Invalid/);
  assert.equal(api.validateSchemes(reply([{evdev:57,nx:100,ny:200,kind:'tap',label:'Jump'}]),p).hint_opacity,40);
});
test('Remove is disabled for Default and the active scheme, enabled for an inactive one',async()=>{
  const {api,states,el,calls}=setup();states.profiles.set('default',report('default'));
  const custom='s-'+'1'.repeat(32);
  states.schemes={runtime_id:'default',package:'com.test.game',revision:'a'.repeat(64),selected:'default',
    schemes:[{id:'default',name:'Default',binding_count:1,reference:null},{id:custom,name:'PvP',binding_count:0,reference:null}]};
  await api.refresh();
  const detail=descendants(el('keymap-saved-list'),'details').find(d=>d.children.some(c=>c.textContent==='Schemes'));
  detail.open=true;detail.events.toggle();await new Promise(resolve=>setImmediate(resolve));
  const tools=descendants(el('keymap-saved-list'),'tr').find(r=>r.className==='controls-scheme-row');
  const remove=descendants(tools,'button').find(b=>b.textContent==='Remove…'),select=descendants(tools,'select')[0];
  assert.equal(remove.disabled,true);assert.match(remove.title,/Default scheme cannot be removed/);
  select.value=custom;select.events.change();
  assert.equal(remove.disabled,false);
  await remove.events.click();
  assert.deepEqual([calls.at(-1).action,calls.at(-1).scheme_id],['remove',custom]);
});
