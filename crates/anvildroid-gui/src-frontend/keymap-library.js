(function(){
  'use strict';
  const panel=document.getElementById('keymap-saved-list'),model=window.AnvilKeymapDrafts;
  if(!panel||!model)return;
  const filter=document.getElementById('keymap-runtime-filter'),refreshButton=document.getElementById('keymap-list-refresh');
  const inventory=new Map();
  const schemeCache=new Map();
  let epoch=0,records=new Map([['default',{id:'default',name:'System Waydroid',state:'Unavailable'}]]),drafts=[],failures=[];
  function node(tag,text,className){
    const item=document.createElement(tag);
    if(text!==undefined)item.textContent=text;
    if(className)item.className=className;
    return item;
  }
  // Keys are shown the way they are printed on a keyboard or mouse, never as codes.
  const KEY_NAMES={57:'Space',28:'Enter',15:'Tab',14:'Backspace',1:'Esc',58:'Caps Lock',103:'Up',108:'Down',105:'Left',106:'Right',
    29:'Left Ctrl',97:'Right Ctrl',42:'Left Shift',54:'Right Shift',56:'Left Alt',100:'Right Alt',125:'Left Super',126:'Right Super',127:'Menu',
    59:'F1',60:'F2',61:'F3',62:'F4',63:'F5',64:'F6',65:'F7',66:'F8',67:'F9',68:'F10',87:'F11',88:'F12',
    12:'-',13:'=',26:'[',27:']',39:';',40:"'",41:'`',43:'\\',51:',',52:'.',53:'/',86:'<',
    102:'Home',107:'End',104:'Page Up',109:'Page Down',110:'Insert',111:'Delete',99:'Print Screen',70:'Scroll Lock',119:'Pause',69:'Num Lock',
    71:'Num 7',72:'Num 8',73:'Num 9',74:'Num -',75:'Num 4',76:'Num 5',77:'Num 6',78:'Num +',79:'Num 1',80:'Num 2',81:'Num 3',82:'Num 0',83:'Num .',
    55:'Num *',96:'Num Enter',98:'Num /'};
  const MOUSE_NAMES={272:'Left mouse',273:'Right mouse',274:'Middle mouse',275:'Mouse back',276:'Mouse forward'};
  function physicalLabel(key,source){
    if(source==='pointer')return 'Mouse';
    if(source==='mouse')return MOUSE_NAMES[key];
    const codes=[16,17,18,19,20,21,22,23,24,25,30,31,32,33,34,35,36,37,38,44,45,46,47,48,49,50];
    const at=codes.indexOf(key);if(at>=0)return 'QWERTYUIOPASDFGHJKLZXCVBNM'[at];
    if(key>=2&&key<=11)return '1234567890'[key-2];
    return KEY_NAMES[key]||`Key ${key}`;
  }
  // What the chip shows for one control: a joystick lists its four direction keys.
  function keyLabel(b){
    if(b.kind==='zoom')return b.zoom_trigger==='ctrl_scroll'?'Ctrl + Scroll':'Scroll';
    if(b.kind!=='wasd')return physicalLabel(b.evdev,b.input_source);
    if(!b.up_key)return 'W A S D';
    const keys=[b.up_key,b.left_key,b.down_key,b.right_key];
    return keys.join()==='103,105,108,106'?'Arrow keys':keys.map(k=>physicalLabel(k)).join(' ');
  }
  // A control's optional name ("Jump"). It is typed by whoever made the profile,
  // so it is checked here and only ever shown as text (textContent, title).
  const validLabel=label=>label===undefined||(typeof label==='string'&&label.length<=12&&/^[\x20-\x7e]*$/.test(label));
  const validOpacity=value=>value===undefined||(Number.isInteger(value)&&value>=10&&value<=100);
  const bindingLabel=b=>typeof b.label==='string'?b.label.trim():'';
  function validateInventory(result,id){
    if(result?.runtime_id!==id||!Array.isArray(result.profiles)||result.profiles.length>128||
       !Number.isInteger(result.invalid_count)||result.invalid_count<0)throw new Error('Invalid controls list');
    const packages=new Set();
    return result.profiles.map(p=>{
      if(p.runtime!==id||typeof p.package!=='string'||p.package.length>240||
         !/^[A-Za-z0-9_]+(?:\.[A-Za-z0-9_]+)+$/.test(p.package)||packages.has(p.package)||
         !Array.isArray(p.bindings)||p.bindings.length>64||!validOpacity(p.hint_opacity))throw new Error('Invalid controls profile');
      packages.add(p.package);const keys=new Set(),reserved=new Set();
      for(const b of p.bindings){
        const source=b?.input_source||'keyboard',v3=b?.input_source!==undefined;
        const bindingKey=b?.kind==='zoom'?'zoom:0':`${source}:${b?.evdev}`;
        if(!b||!['keyboard','mouse','pointer'].includes(source)||!Number.isInteger(b.evdev)||
           (source==='keyboard'&&(b.evdev<2||b.evdev>767))||(source==='mouse'&&(b.evdev<272||b.evdev>276))||
           ((source==='pointer')!==['mouse_touch','zoom'].includes(b.kind))||(source==='pointer'&&b.evdev!==0)||keys.has(bindingKey)||
           !['tap','hold','wasd','swipe','repeat','skill','macro','aim','mouse_touch','look','walk','zoom'].includes(b.kind)||!['nx','ny'].every(k=>Number.isInteger(b[k])&&b[k]>=0&&b[k]<=65535))throw new Error('Invalid control');
        if(!validLabel(b.label))throw new Error('Invalid control label');
        if(!['tap','hold'].includes(b.kind)&&
           (!['end_nx','end_ny'].every(k=>Number.isInteger(b[k])&&b[k]>=0&&b[k]<=65535)||
            !Number.isInteger(b.duration_ms)||b.duration_ms<50||b.duration_ms>5000||
            !Number.isInteger(b.repeat_count)||b.repeat_count<1||b.repeat_count>20||
            (b.kind==='macro'&&b.duration_ms*b.repeat_count*2>10000)||
            (b.kind==='wasd'&&(b.evdev!==(b.up_key||17)||source!=='keyboard'))))throw new Error('Invalid advanced control');
        if((['mouse_touch','look'].includes(b.kind)&&!v3)||(v3&&(
           !['legacy','release','hold'].includes(b.end_mode)||!['hold','capture','auto'].includes(b.activation)||
           (b.activation==='auto'&&b.kind!=='look')||
           !Number.isInteger(b.invert_y)||![0,1].includes(b.invert_y)||
           !Number.isInteger(b.radius)||(b.radius!==0&&(b.radius<256||b.radius>32767))||
           !Number.isInteger(b.ramp_ms)||b.ramp_ms<0||b.ramp_ms>1000||
           !['look_width','look_height'].every(k=>Number.isInteger(b[k])&&b[k]>=0&&b[k]<=32767)||
           !['sensitivity_x','sensitivity_y'].every(k=>Number.isInteger(b[k])&&b[k]>=0&&b[k]<=1000)||
           (b.kind==='look'&&(b.look_width<256||b.look_height<256||b.nx<b.look_width||b.nx+b.look_width>65535||
             b.ny<b.look_height||b.ny+b.look_height>65535||b.sensitivity_x<10||b.sensitivity_y<10))
        )))throw new Error('Invalid V3 control');
        const v4=b.up_key!==undefined,fields=['up_key','left_key','down_key','right_key','walk_key','walk_radius','suspend_key','drag_shot','skill_mode','cancel_key','cancel_x','cancel_y'];
        if(fields.some(k=>b[k]!==undefined)!==v4||(v4&&(!v3||!fields.every(k=>Number.isInteger(b[k])&&b[k]>=0&&b[k]<=65535))))throw new Error('Invalid V4 control fields');
        const directions=[b.up_key||0,b.left_key||0,b.down_key||0,b.right_key||0];
        if(v4&&((directions.some(Boolean)&&(b.kind!=='wasd'||!directions.every(Boolean)))||
          (b.walk_key&&b.kind!=='wasd')||(b.walk_radius&&(!b.walk_key||b.walk_radius<10||b.walk_radius>100))||
          (b.suspend_key&&(b.kind!=='look'||!['capture','auto'].includes(b.activation)))||![0,1].includes(b.drag_shot)||
          (b.drag_shot&&(b.kind!=='hold'||source!=='mouse'||b.end_mode==='release'))||b.skill_mode>2||
          ([b.skill_mode,b.cancel_key,b.cancel_x,b.cancel_y].some(Boolean)&&b.kind!=='skill')||
          ((b.cancel_x||b.cancel_y)&&!b.cancel_key)))throw new Error('Invalid V4 control');
        if(b.kind==='walk'&&(!v4||source!=='mouse'||b.evdev!==273||!b.radius))throw new Error('Invalid pointer movement');
        // Zoom reuses three fields; the two zoom_* names must say the same thing.
        if((b.kind==='zoom')!==(b.zoom_trigger!==undefined)||(b.kind==='zoom')!==(b.zoom_centre!==undefined)||(b.kind==='zoom'&&(!v4||b.sensitivity_x<10||
          b.zoom_trigger!==({hold:'scroll',capture:'ctrl_scroll'})[b.activation]||b.zoom_centre!==['pointer','spot'][b.invert_y])))throw new Error('Invalid zoom control');
        const claims=b.kind==='wasd'?(b.up_key?directions:[17,30,31,32]):source==='keyboard'?[b.evdev]:[];
        claims.push(...[b.walk_key,b.suspend_key,b.cancel_key].filter(Boolean));
        if(new Set(claims).size!==claims.length||claims.some(k=>k<2||k>767||[60,61,62].includes(k)||reserved.has(k)))throw new Error('Conflicting keyboard controls');
        for(const k of claims)reserved.add(k);
        keys.add(bindingKey);
      }
      if(p.bindings.reduce((n,b)=>n+(b.drag_shot||0),0)>1)throw new Error('Duplicate drag shot controls');
      if(['mouse_touch','look','zoom'].some(kind=>p.bindings.filter(b=>b.kind===kind).length>1)||
         (p.bindings.some(b=>b.kind==='aim')&&keys.has('mouse:272')))throw new Error('Conflicting pointer controls');
      return {...p,source:'runtime'};
    });
  }
  // The same control names as the editor in the app window.
  const KIND_NAMES={tap:'Tap',hold:'Hold',wasd:'Joystick',swipe:'Swipe',repeat:'Repeat tap',skill:'Skill',macro:'Macro',
    aim:'Aim point',mouse_touch:'Mouse touch',look:'Mouse camera',walk:'Right-click move',zoom:'Zoom'};
  // Tooltip: control name, its key, then settings in plain words. No screen coordinates.
  function bindingTitle(b){
    const parts=[`${KIND_NAMES[b.kind]} · ${keyLabel(b)}`],label=bindingLabel(b);
    if(label)parts.unshift(`“${label}”`);
    if(b.kind==='swipe')parts.push(`takes ${b.duration_ms} ms`);
    if(b.kind==='repeat')parts.push(`every ${b.duration_ms} ms while held`);
    if(b.kind==='macro')parts.push(`${b.repeat_count} taps, ${b.duration_ms} ms apart`);
    if(b.kind==='aim')parts.push('left mouse fires');
    if(b.kind==='look'){
      parts.push(({hold:'works while held',capture:'press to turn on or off',auto:'always on; press to lock or unlock the mouse'})[b.activation]);
      parts.push(`sensitivity ${b.sensitivity_x}% / ${b.sensitivity_y}%`);
      if(b.invert_y)parts.push('up and down inverted');
    }
    if(b.kind==='zoom'){
      parts.push('the mouse wheel pinches with two fingers');
      parts.push(b.zoom_centre==='spot'?'zooms around its spot on the game':'zooms where the mouse points');
      parts.push(`speed ${b.sensitivity_x}%`);
    }
    if(b.walk_key)parts.push(`${physicalLabel(b.walk_key)} walks slowly (${b.walk_radius||40}%)`);
    if(b.suspend_key)parts.push(`${physicalLabel(b.suspend_key)} shows the cursor`);
    if(b.drag_shot)parts.push('drag to aim while firing');
    if(b.skill_mode)parts.push(b.skill_mode===1?'casts on key press':'press again to cast');
    if(b.cancel_key)parts.push(`${physicalLabel(b.cancel_key)} cancels`);
    return parts.join(' · ');
  }
  function available(r){return ['Running','Frozen'].includes(r?.state)&&!r.error;}
  function validateSchemes(result,p){
    if(result?.runtime_id!==p.runtime||result.package!==p.package||!/^[0-9a-f]{64}$/.test(result.revision)||
       !Array.isArray(result.schemes)||!result.schemes.length||result.schemes.length>16)throw new Error('Invalid scheme response');
    const ids=new Set();
    for(const s of result.schemes){
      if(!s||typeof s.id!=='string'||!(s.id==='default'||/^s-[0-9a-f]{32}$/.test(s.id))||ids.has(s.id)||
         typeof s.name!=='string'||!s.name.length||[...s.name].length>48||/[\x00-\x1f\x7f]/.test(s.name)||
         !Number.isInteger(s.binding_count)||s.binding_count<0||s.binding_count>64)throw new Error('Invalid scheme metadata');
      if(s.reference!==null&&s.reference!==undefined&&(!s.reference||
         !['width','height'].every(k=>Number.isInteger(s.reference[k])&&s.reference[k]>=1&&s.reference[k]<=8192)||
         !['portrait','landscape'].includes(s.reference.orientation)))throw new Error('Invalid scheme dimensions');
      ids.add(s.id);
    }
    if(!ids.has('default')||!ids.has(result.selected))throw new Error('Invalid active scheme');
    if(result.bindings!==undefined)validateInventory({runtime_id:p.runtime,invalid_count:0,profiles:[{runtime:p.runtime,package:p.package,bindings:result.bindings,hint_opacity:result.hint_opacity}]},p.runtime);
    return result;
  }
  async function schemeRequest(p,action='list',scheme_id='',name='',content=''){
    if(typeof name!=='string'||[...name].length>48)throw new Error('Scheme names may contain at most 48 characters');
    const key=JSON.stringify([p.runtime,p.package]),cached=schemeCache.get(key);
    const request={op:'keymap_scheme',id:p.runtime,package:p.package,action,scheme_id,name,
      revision:action==='list'?'':cached?.revision||'',content};
    const result=validateSchemes(await window.__TAURI__.core.invoke('runtime_controller',{request}),p);
    schemeCache.set(key,result);return result;
  }
  function schemeControls(p,updated){
    const details=node('details',undefined,'controls-schemes'),summary=node('summary','Schemes');details.appendChild(summary);
    const body=node('div',undefined,'controls-scheme-body'),status=node('p','Open to load schemes.','hint');status.setAttribute('role','status');
    body.appendChild(status); // shown in its own full-width row under the app (render)
    let result=null,busy=false,loaded=false;
    // Errors also raise a toast: the status line sits at the bottom of the panel.
    const showError=error=>{const message=error.message||String(error);status.textContent=message;
      if(typeof showAppToast==='function')showAppToast(`Scheme: ${message}`,'error');};
    let syncButtons=()=>{};
    async function run(action,scheme='',name='',content=''){
      if(busy||!available(records.get(p.runtime)))return;
      if(['create','clone','rename'].includes(action)&&!name.trim()){status.textContent='Type a name in “New name” first.';return;}
      if(['remove','reset'].includes(action)&&typeof AppDialog!=='undefined'){
        const label=result?.schemes.find(s=>s.id===scheme)?.name||'this scheme';
        const ask=action==='remove'?[`Remove the scheme “${label}” from ${p.package}? Its controls are deleted.`,{title:'Remove scheme',kind:'warning',okLabel:'Remove'}]
          :[`Clear every control in the scheme “${label}” of ${p.package}? The scheme itself is kept. This cannot be undone.`,{title:'Reset scheme',kind:'warning',okLabel:'Reset'}];
        if(!await AppDialog.confirm(...ask))return;
      }
      busy=true;body.setAttribute('aria-busy','true');
      for(const b of buttons)b.disabled=true;
      try{
        if(action==='export'){
          const path=await window.__TAURI__.dialog.save({defaultPath:`${p.package}-${scheme}.anvildroid.json`,
            title:'Export controls scheme',filters:[{name:'AnvilDroid scheme JSON',extensions:['json']}]});
          if(!path){status.textContent='Export cancelled.';return;}
          const saved=await window.__TAURI__.core.invoke('export_keymap_scheme',{id:p.runtime,package:p.package,schemeId:scheme,revision:result.revision,path});
          if(saved?.runtime_id!==p.runtime||saved.package!==p.package||saved.scheme_id!==scheme||saved.path!==path||
             !Number.isSafeInteger(saved.bytes)||saved.bytes<=0||saved.bytes>24577)throw new Error('Scheme export was not confirmed');
          status.textContent='Scheme file saved. Existing files are preserved.';
        }else{
          const known=new Set(result?.schemes.map(s=>s.id));
          result=await schemeRequest(p,action,scheme,name,content);loaded=true;
          if(result.bindings){p.bindings=result.bindings;p.hint_opacity=result.hint_opacity;updated();}
          // A new, cloned or imported scheme is not the one in use: offer to switch right away.
          const added=['create','clone','import'].includes(action)?result.schemes.find(s=>!known.has(s.id)&&s.id!==result.selected):null;
          draw(added);
          const active=result.schemes.find(s=>s.id===result.selected).name;
          if(added)status.textContent=`Scheme “${added.name}” added. It is not in use yet: “${active}” is still active.`;
          else if(action!=='list')status.textContent=({select:`Now using “${active}”. Switch to the app window to play.`,remove:'Scheme removed.',reset:'All controls in the scheme were cleared.',rename:'Scheme renamed.'})[action]||'Scheme saved.';
        }
      }catch(error){showError(error);}
      finally{busy=false;body.setAttribute('aria-busy','false');for(const b of buttons)b.disabled=!available(records.get(p.runtime));syncButtons();}
    }
    let buttons=[];
    function draw(added){
      buttons=[];body.replaceChildren();
      const select=node('select');select.setAttribute('aria-label',`Scheme · ${p.package}`);
      for(const s of result.schemes){const o=node('option',`${s.name}${s.id===result.selected?' (active)':''} · ${s.binding_count} ${s.binding_count===1?'control':'controls'}`);o.value=s.id;select.appendChild(o);}
      select.value=added?.id||result.selected;
      const current=node('p',undefined,'controls-scheme-active');current.appendChild(node('span','Active','controls-badge'));
      current.appendChild(node('strong',result.schemes.find(s=>s.id===result.selected).name));
      current.appendChild(node('span','The app uses this scheme, and the editor saves to it.','hint'));body.appendChild(current);
      const name=node('input');name.type='text';name.maxLength=96;name.placeholder='Scheme name';name.setAttribute('aria-label','Scheme name');
      // Three groups: pick the active scheme · name-based actions · scheme file.
      const tools=node('div',undefined,'controls-scheme-tools');
      const group=label=>{const g=node('div',undefined,'controls-scheme-group');g.appendChild(node('span',label,'controls-scheme-label'));
        const row=node('div',undefined,'controls-scheme-row-tools');g.appendChild(row);tools.appendChild(g);return row;};
      const pick=group('Scheme'),naming=group('New name'),files=group('Manage');
      pick.appendChild(select);naming.appendChild(name);
      function button(label,action,tip,where){const b=node('button',label,'btn');b.type='button';b.title=tip||label;b.disabled=!available(records.get(p.runtime));
        b.addEventListener('click',()=>run(action,action==='create'?'':select.value,['create','clone','rename'].includes(action)?name.value:''));where.appendChild(b);buttons.push(b);return b;}
      const use=button('Use','select','Make the selected scheme the active one',pick);use.className+=' btn-primary';
      button('New','create','Create an empty scheme with the name typed here',naming);button('Clone','clone','Copy the selected scheme under the name typed here',naming);
      button('Rename','rename','Give the selected scheme the name typed here',naming);
      button('Export','export','Save the selected scheme as a file',files);
      const file=node('input');file.type='file';file.accept='.json,application/json';file.hidden=true;file.setAttribute('aria-label','Import AnvilDroid scheme JSON');
      const importButton=node('button','Import…','btn');importButton.type='button';importButton.title='Add a scheme from a file (uses the typed name if set)';
      importButton.disabled=!available(records.get(p.runtime));importButton.addEventListener('click',()=>file.click());files.appendChild(importButton);
      file.addEventListener('change',async()=>{const source=file.files?.[0];if(!source)return;
        if(source.size>24576){showError(new Error('Scheme file exceeds 24 KiB'));return;}
        try{await run('import','',name.value,await source.text());}catch(error){showError(error);}finally{file.value='';}});
      button('Reset…','reset','Clear every control in the selected scheme (asks first)',files).className+=' btn-warning';
      const remove=button('Remove…','remove','Remove this scheme',files);remove.className+=' btn-danger';
      // Default and the active scheme cannot be removed, and the active one is
      // already in use: say why instead of failing.
      syncButtons=()=>{const id=select.value,off=busy||!available(records.get(p.runtime));
        const reason=id==='default'?'The Default scheme cannot be removed':id===result.selected?'Use another scheme first, then remove this one':'';
        remove.disabled=Boolean(reason)||off;remove.title=reason||'Remove this scheme (asks first)';
        use.disabled=id===result.selected||off;use.title=id===result.selected?'This scheme is already active':'Make the selected scheme the active one';};
      select.addEventListener('change',syncButtons);
      files.appendChild(file);buttons.push(file,importButton,select,name);body.appendChild(tools);
      status.textContent='';
      if(added){
        const notice=node('div',undefined,'controls-scheme-notice');notice.appendChild(status);
        const now=node('button','Use now','btn btn-primary');now.type='button';now.title=`Make “${added.name}” the active scheme`;
        now.disabled=!available(records.get(p.runtime));now.addEventListener('click',()=>run('select',added.id));
        notice.appendChild(now);buttons.push(now);body.appendChild(notice);
      }else body.appendChild(status);
      body.appendChild(node('p','New, Clone and Import add a scheme without switching to it: choose it and press Use. Close the editor in the app window (Save or Cancel) before changing schemes.','hint'));
      syncButtons();
    }
    details.addEventListener('toggle',()=>{details.onSchemesToggle?.(details.open);if(details.open&&!loaded)run('list');});
    return {details,body};
  }
  // Icon + app name, package underneath. Icons that fail to load fall back to
  // the app's initial; names are set with textContent (they come from Android).
  function appHeader(p){
    const info=window.AnvilAppIdentity?.(p.runtime,p.package)||{label:'',icon:null};
    const head=node('div',undefined,'controls-app'),frame=node('span',undefined,'controls-app-icon');
    const initial=()=>node('span',String(info.label||p.package.split('.').pop()||'?').charAt(0).toUpperCase(),'app-initial');
    if(info.icon){const img=node('img');img.alt='';img.loading='lazy';img.decoding='async';img.src=info.icon;
      img.addEventListener('error',()=>img.replaceWith(initial()),{once:true});frame.appendChild(img);}
    else frame.appendChild(initial());
    const text=node('span',undefined,'controls-app-text');
    if(info.label){text.appendChild(node('strong',info.label,'controls-app-name'));text.appendChild(node('span',p.package,'controls-package hint'));}
    else text.appendChild(node('span',p.package,'controls-package'));
    head.appendChild(frame);head.appendChild(text);return head;
  }
  function updateSelectors(){
    const selected=filter.value||'all';filter.replaceChildren(node('option','All devices'));filter.children[0].value='all';
    for(const r of records.values()){const option=node('option',r.name);option.value=r.id;filter.appendChild(option);}
    filter.value=records.has(selected)?selected:'all';
    const probe=document.getElementById('probe-runtime');
    if(probe&&!probe.disabled){
      const previous=probe.value;probe.replaceChildren(node('option','Select device'));probe.children[0].value='';
      for(const r of records.values())if(available(r)){const option=node('option',`${r.name} · ${r.state}`);option.value=r.id;probe.appendChild(option);}
      probe.value=available(records.get(previous))?previous:'';
      updateDiagnostics();
    }
  }
  function updateDiagnostics(){
    const r=records.get(document.getElementById('probe-runtime')?.value);
    document.getElementById('install-touch-probe').disabled=!available(r);
    document.getElementById('probe-open-waydroid').disabled=!available(r);
  }
  function render(){
    const selected=filter.value||'all',rows=[];
    for(const [id,profiles] of inventory)for(const p of profiles)if(selected==='all'||id===selected)rows.push(p);
    rows.sort((a,b)=>a.package.localeCompare(b.package)||a.runtime.localeCompare(b.runtime));
    const content=document.createDocumentFragment();
    if(!rows.length){
      const empty=node('div',undefined,'controls-empty');empty.appendChild(node('p','No game has controls yet'));
      empty.appendChild(node('span','Play touch games with your keyboard and mouse. Set it up once per game:','hint'));
      const steps=node('ol',undefined,'controls-steps');
      for(const [title,detail] of [['Open the game','Start it from the Apps page so it has a window.'],
        ['Open the editor','Right-click the game on the Apps page and choose Edit controls, or press F2 in the game window.'],
        ['Place buttons and press keys','Put a control on each on-screen button, press the key for it, then Save.']]){
        const step=node('li');step.appendChild(node('strong',title));step.appendChild(node('span',detail,'hint'));steps.appendChild(step);
      }
      empty.appendChild(steps);
      const shortcuts=node('div',undefined,'controls-shortcuts');
      for(const [key,label] of [['F2','Edit controls'],['F3','Controls on / off'],['F4','Show / hide key hints'],['Ctrl+Shift+Q','Next scheme']]){
        const item=node('span');item.appendChild(node('kbd',key));item.appendChild(node('span',` ${label}`));shortcuts.appendChild(item);
      }
      empty.appendChild(node('span','In the game window:','hint'));empty.appendChild(shortcuts);
      const go=node('button','Choose a game','btn btn-primary');go.type='button';
      go.addEventListener('click',()=>window.AnvilKeymapActions?.showApps?.());empty.appendChild(go);
      const scoped=selected==='all'?[...records.values()]:[records.get(selected)];
      if(scoped.some(r=>r&&!available(r)))empty.appendChild(node('span','Devices that are not running do not show their saved controls. Start the device, then press Refresh.','hint'));
      content.appendChild(empty);
    }else{
      const wrapper=node('div',undefined,'runtime-table-scroll controls-table-scroll'),table=node('table',undefined,'runtime-table controls-table');
      const head=node('thead'),header=node('tr');
      for(const title of ['App','Device','Controls'])header.appendChild(node('th',title));
      const actionsHead=node('th');actionsHead.setAttribute('aria-label','Actions');header.appendChild(actionsHead);
      head.appendChild(header);table.appendChild(head);
      const body=node('tbody');
      for(const p of rows){
        const r=records.get(p.runtime),row=node('tr'),app=node('td'),runtime=node('td'),keys=node('td'),actions=node('td');
        app.appendChild(appHeader(p));
        runtime.appendChild(node('span',r?.name||p.runtime,'controls-runtime-name'));
        runtime.appendChild(node('span',r?.state||'Unavailable','controls-runtime-state'));
        if(!available(r))runtime.title='Controls as last loaded';
        const chips=node('div',undefined,'controls-key-chips');
        const updateKeys=()=>{chips.replaceChildren();for(const b of p.bindings){
            const chip=node('span',undefined,'controls-chip');chip.title=bindingTitle(b);
            chip.appendChild(node('kbd',keyLabel(b)));chip.appendChild(node('span',KIND_NAMES[b.kind],'controls-chip-kind'));
            if(bindingLabel(b))chip.appendChild(node('span',`– ${bindingLabel(b)}`,'controls-chip-label'));chips.appendChild(chip);}
          if(!p.bindings.length)chips.appendChild(node('span','No controls yet','hint'));};
        const scheme=schemeControls(p,updateKeys);updateKeys();app.appendChild(scheme.details);
        keys.appendChild(chips);
        // The editor runs in the app's own window, on top of the game: this opens it there.
        const name=window.AnvilAppIdentity?.(p.runtime,p.package)?.label||p.package;
        const edit=node('button','Edit controls','btn btn-primary controls-edit');edit.type='button';
        edit.setAttribute('aria-label',`Edit controls · ${name}`);
        edit.disabled=!available(r)||!window.AnvilKeymapActions?.open;
        edit.title=available(r)?'Open this app and edit its controls in the app window':'Start this device to edit its controls';
        edit.addEventListener('click',async()=>{
          if(edit.disabled)return;
          edit.disabled=true;edit.textContent='Opening…';
          try{await window.AnvilKeymapActions.open(p.runtime,p.package,name);}
          finally{edit.textContent='Edit controls';edit.disabled=!available(records.get(p.runtime));}
        });
        actions.appendChild(edit);
        for(const cell of [app,runtime,keys,actions])row.appendChild(cell);body.appendChild(row);
        // Scheme tools span the whole table width under their app, while "Schemes" is open.
        const schemeRow=node('tr',undefined,'controls-scheme-row'),schemeCell=node('td');schemeCell.colSpan=4;
        schemeCell.appendChild(scheme.body);schemeRow.appendChild(schemeCell);schemeRow.hidden=true;row.className='controls-app-row';
        scheme.details.onSchemesToggle=open=>{schemeRow.hidden=!open;row.className=open?'controls-app-row schemes-open':'controls-app-row';};
        body.appendChild(schemeRow);
      }
      table.appendChild(body);wrapper.appendChild(table);content.appendChild(wrapper);
      content.appendChild(node('p','Edit controls opens the app and its editor. For a game that is not listed, right-click it on the Apps page and choose Edit controls, or press F2 in its window. While playing, Ctrl+Shift+Q switches the game to its next scheme.','hint controls-edit-hint'));
    }
    const legacy=drafts.filter(p=>selected==='all'||p.runtime===selected);
    if(legacy.length){
      const details=node('details',undefined,'controls-details');details.appendChild(node('summary',`Legacy drafts (${legacy.length})`));
      details.appendChild(node('p','Drafts from an older version are kept but not used. Use Edit controls to set up controls.','hint'));
      for(const p of legacy)details.appendChild(node('p',`${p.package} · ${records.get(p.runtime)?.name||p.runtime} · ${p.bindings.length} keys`));
      content.appendChild(details);
    }
    if(failures.length){
      const details=node('details',undefined,'controls-details controls-errors');details.appendChild(node('summary',`Could not load all controls (${failures.length})`));
      for(const failure of failures)details.appendChild(node('p',failure));content.appendChild(details);
    }
    panel.replaceChildren(content);
  }
  async function refresh(){
    const request=++epoch;refreshButton.disabled=true;panel.setAttribute('aria-busy','true');
    const nextFailures=[];let nextDrafts=[];
    try{
      const saved=model.listSaved(window.localStorage);nextDrafts=saved.profiles;
      if(saved.errors.length)nextFailures.push(`${saved.errors.length} invalid legacy drafts preserved.`);
    }catch(error){nextFailures.push(`Legacy drafts: ${error.message||error}`);}
    try{
      const invoke=window.__TAURI__?.core?.invoke;
      let nextRecords=new Map(records),updates=[];
      if(invoke){
        const [managed,existing]=await Promise.allSettled([
          invoke('runtime_controller',{request:{op:'list'}}),
          invoke('runtime_controller',{request:{op:'refresh',id:'default'}})
        ]);
        if(managed.status==='fulfilled'&&Array.isArray(managed.value)){
          nextRecords=new Map(records.has('default')?[['default',records.get('default')]]:[]);
          for(const r of managed.value)if(r&&typeof r.id==='string'&&r.id!=='default')nextRecords.set(r.id,{...r,name:r.name||r.id});
        }else{
          for(const [id,r] of nextRecords)if(id!=='default')nextRecords.set(id,{...r,state:'Unavailable'});
          nextFailures.push(`Devices: ${managed.reason?.message||managed.reason||'Invalid device list'}`);
        }
        if(existing.status==='fulfilled'&&existing.value?.id==='default'){if(existing.value.state==='Uninitialized')nextRecords.delete('default');else nextRecords.set('default',{...existing.value,name:'System Waydroid'});}
        else{nextRecords.set('default',{id:'default',name:'System Waydroid',state:'Unavailable'});nextFailures.push(`System Waydroid: ${existing.reason?.message||existing.reason||'Unavailable'}`);}
        updates=await Promise.all([...nextRecords.values()].filter(r=>available(r)).map(async r=>{
          try{
            const result=await invoke('runtime_controller',{request:{op:'keymaps',id:r.id}}),profiles=validateInventory(result,r.id);
            return {id:r.id,profiles,invalid:result.invalid_count};
          }catch(error){return {id:r.id,error:`${r.name}: ${error.message||error}`};}
        }));
      }
      if(request!==epoch)return;
      records=nextRecords;drafts=nextDrafts;
      for(const id of inventory.keys())if(!records.has(id))inventory.delete(id);
      for(const update of updates){
        if(update.error)nextFailures.push(update.error);
        else{inventory.set(update.id,update.profiles);if(update.invalid)nextFailures.push(`${records.get(update.id).name}: ${update.invalid} invalid profiles preserved.`);}
      }
      failures=nextFailures;updateSelectors();render();
    }finally{
      if(request===epoch){refreshButton.disabled=false;panel.setAttribute('aria-busy','false');}
    }
  }
  refreshButton.addEventListener('click',refresh);
  filter.addEventListener('change',render);
  document.getElementById('probe-runtime')?.addEventListener('change',updateDiagnostics);
  window.addEventListener('storage',event=>{if(!event.key||event.key.includes('anvildroid-keymap-v1'))refresh();});
  window.AnvilKeymapLibrary={refresh,record:id=>records.get(id),updateDiagnostics,schemeRequest,validateSchemes};
})();
