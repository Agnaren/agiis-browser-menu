// Vice Edition. Only build the owner's dashboard, never send commands on a state update.
function createVice() {
  const zones = ['Vice City','Ocean Beach','Grassrivers','Airport','Port Gellhorn','Key Lento'];
  const weather = ['Local conditions','Sunny','Clear','High pressure','Cloudy','Fog','Morning fog','Rain','Thunderstorm','Lightning','Tropical storm','Hurricane'];
  const details=['','Scattered clouds','Heavy clouds','Overcast','Haze','Misty','Thick fog','Sea fog','Sandstorm','Drizzle','Showers','Heavy rain','Building clouds','Dry'];
  const names = {sky:'Location & weather',drive:'Instruments',fm:'Radio',vitals:'Health & wallet',bond:'Relationship',stars:'Wanted level',quick:'Quick controls'};
  names.pins='Favorite cheats';
  const keys = Object.keys(names);
  let state={}, ambient='', drag, recent, start, ready=false, last={}, trip=0, peak=0, sprint, profile='';
  const stored = key => Array.isArray(prefs[key]) ? prefs[key] : [];
  const order = () => [...new Set([...stored('order').filter(k=>keys.includes(k)),...keys])];
  const button = (label,click,content=label) => el('button',{'aria-label':label,title:label,onclick:click},content);
  const text = (id,v) => { const e=document.getElementById(id); if(e && e.textContent!==String(v)) e.textContent=v; };
  const use = (node,cls,on) => { if(node.classList.contains(cls)!==!!on) node.classList.toggle(cls,!!on); };
  const deck=$('#p-dash'), edit=$('#p-arrange'), app=$('#app');
  const widget = (key,html) => {
    const item=el('section',{className:'widget w-'+key,'aria-label':names[key]});
    item.innerHTML=html; return item;
  };
  const parts = {
    sky:widget('sky','<div class="landscape"></div><div class="horizon"><div><small id="forecast"></small><b id="city"></b></div><div><b id="timeNow"></b><small id="windNow"></small></div></div>'),
    drive:widget('drive','<div class="stripe"><strong id="mode"></strong><button id="resetTrip">Reset trip</button></div><div class="cluster"><div class="meterDial"><svg viewBox="0 0 180 132" aria-hidden="true"><path id="dialBase" d="M20 123A78 78 0 1 1 160 123" pathLength="100"/><path id="dial" d="M20 123A78 78 0 1 1 160 123" pathLength="100"/></svg><div><b id="velocity"></b><small id="speedUnit"></small></div></div><div class="readings"><div><small>Trip</small><b id="distance"></b></div><div><small>Top speed</small><b id="peak"></b></div><div><small id="lowerLabel"></small><b id="lower"></b></div></div></div><div id="warning"></div><button id="goCar">Vehicle controls ›</button>'),
    fm:widget('fm',''),
    vitals:widget('vitals','<div><small>Health</small><b id="hp"></b></div><div><small>Wallet</small><b id="wallet"></b></div>'),
    bond:widget('bond','<div class="stripe"><strong>Jason &amp; Lucia</strong><b id="love"></b></div><div class="loveTrack"><i></i></div>'),
    stars:widget('stars','<div class="stripe"><strong>Wanted</strong><b id="level"></b></div>'),
    quick:widget('quick','<div class="stripe"><strong>Quick controls</strong></div><div id="fast"></div>')
  };
  parts.pins=widget('pins','<div class="stripe"><strong>Favorite cheats</strong></div><div class="pinGrid"></div>');
  const choices=$$('#p-player .switch[data-fx],#p-moving .switch[data-fx],#p-weapons .switch[data-fx],#p-cheats .switch[data-fx]');
  const pinBtns=new Map();
  for(const src of choices){
    const pin=button(src.querySelector('b').textContent,()=>{if(cheats&&link==='ok')src.click();});
    parts.pins.lastChild.append(pin);pinBtns.set(src,pin);
  }
  function layout() {
    deck.replaceChildren(...order().filter(k=>!stored('hide').includes(k)).map(k=>parts[k]));
    if(!deck.children.length)deck.append(button('Choose dashboard widgets',()=>show('arrange')));
    edit.replaceChildren(el('p',{className:'soft',textContent:'Drag to reorder, or use the arrows. Tap a name to show or hide it on this device.'}));
    for(const [i,k] of order().entries()){
      const row=el('div',{className:'arranger',draggable:true});
      const toggle=button(names[k],()=>{
        const shown=!stored('hide').includes(k);
        setPref('hide',shown?[...stored('hide'),k]:stored('hide').filter(x=>x!==k));layout();
      });
      toggle.setAttribute('aria-pressed',!stored('hide').includes(k));
      function move(from,to){
        if(from===undefined || to===from)return;
        const list=order();list.splice(to,0,...list.splice(from,1));setPref('order',list);layout();
      }
      const up=button('Move '+names[k]+' up',()=>move(i,i-1),'↑'), down=button('Move '+names[k]+' down',()=>move(i,i+1),'↓');
      up.disabled=!i;down.disabled=i===keys.length-1;
      row.append(toggle,up,down);
      row.ondragstart=e=>{drag=i;e.dataTransfer.setData('text/plain',k);};
      row.ondragover=e=>{if(drag!==undefined)e.preventDefault();};
      row.ondrop=e=>{e.preventDefault();move(drag,i);drag=undefined;};
      row.ondragend=()=>{drag=undefined;};
      edit.append(row);
    }
    edit.append(button('Done',()=>show('dash')),button('Reset layout',()=>{setPref('hide',[]);setPref('order',[]);layout();}));
    const picker=el('div',{className:'pinGrid'});
    edit.append(el('h2',{textContent:'Favorite cheats'}),picker);
    for(const [src,pin] of pinBtns){
      const key=src.dataset.fx;
      const pick=button(pin.textContent,()=>{
        const list=stored('pinned');
        setPref('pinned',list.includes(key)?list.filter(k=>k!==key):[...list,key]);
        pick.setAttribute('aria-pressed',stored('pinned').includes(key));
      });
      pick.setAttribute('aria-pressed',stored('pinned').includes(key));picker.append(pick);
    }
  }
  layout();
  const reset=()=>{last={};trip=peak=0;start=sprint=undefined;ready=false;};
  parts.drive.querySelector('#resetTrip').onclick=()=>{reset();draw();};
  parts.drive.querySelector('#goCar').onclick=()=>show('car');
  const fast=parts.quick.querySelector('#fast');
  const shortcut=button('Flip upright',()=>fast.querySelector('[data-shortcut=flip]').click(),icon('flip'));
  shortcut.append('Flip upright');
  shortcut.className='tile';
  const utilities=$('#openAll').parentElement;
  utilities.append(shortcut);
  utilities.style.setProperty('--cols',4);
  for(const [key,label,svg] of [['engine','Engine','engine'],['lights','Lights','head'],['lock','Lock','lock'],['repair','Repair','wrench'],['flip','Flip upright','flip']]){
    const b=button(label,()=>{
      if(key==='flip'&&!cheats)return toast('Enable Use cheats in Settings first.');
      $(key==='flip'?'#p-cheats [data-key=flip]':'#p-car [data-key='+key+']')?.click();
    },icon(svg));
    b.append(label);b.dataset.shortcut=key;fast.append(b);
  }
  const radio=$('.radio'), ctrl=el('div',{className:'fmTools'});
  const on=button('Turn radio on',()=>send('radio',{cmd:'radio',index:41},undefined,3500),'Turn on');
  const sid = i => String(state.stationIds?.[i] ?? stations[i]);
  const favorite=button('Favorite station',()=>{
    const id=sid(car.radio), list=stored('favorites');
    setPref('favorites',list.includes(id)?list.filter(x=>x!==id):[...list,id]);
  },'☆ Favorite');
  const readout=el('b',{id:'fmPower'});
  ctrl.append(readout,on,favorite);
  const tape=el('div',{className:'tape','aria-hidden':'true'});
  tape.innerHTML='<div><i></i><span></span><i></i></div><em></em>';
  radio.prepend(ctrl,tape);
  const mini=()=>{
    const box=el('div',{className:'mini'});
    const change=d=>()=>{if(car && stations.length)tune(car.radio<0?0:car.radio+d);};
    const title=button('Open radio',()=>{popup.hidden=true;show('radio');},el('small'));
    title.append(el('b'));
    box.append(button('Previous preset',change(-1),icon('left')),title,button('Next preset',change(1),icon('right')));
    return box;
  };
  const popup=el('div',{id:'floatingRadio',hidden:true},mini());
  const quickRadio=button('Mini player',()=>{popup.hidden=!popup.hidden;quickRadio.setAttribute('aria-expanded',!popup.hidden);},icon('radio'));
  quickRadio.id='miniKey';quickRadio.setAttribute('aria-controls','floatingRadio');
  $('#app header').append(quickRadio,popup);parts.fm.append(mini());
  document.addEventListener('pointerdown',e=>{if(!popup.hidden&&!popup.contains(e.target)&&!quickRadio.contains(e.target))popup.hidden=true;});
  document.addEventListener('keydown',e=>{if(e.key==='Escape')popup.hidden=true;});
  const dock=$('.coast');
  const caption=el('div',{className:'localTime'},el('strong'),el('span'));
  dock.append(caption);
  const motion=matchMedia('(prefers-reduced-motion:reduce)');
  motion.addEventListener?.('change',draw);
  const road=$('#vista');
  const bay=createBay([dock,road,parts.sky.firstElementChild]);
  const full=button('Enter full screen',toggleFull,'');
  full.id='fullKey';
  full.setAttribute('aria-keyshortcuts','F');
  $('#bar').append(full);
  const screenOn=()=>!!(document.fullscreenElement||document.webkitFullscreenElement);
  const general=$('#fullDisplay');
  function screenLabel(){
    const active=screenOn(),label=active?'Exit full screen':'Enter full screen';
    full.setAttribute('aria-label',label);full.title=label+' (F)';
    full.innerHTML='<svg viewBox="0 0 24 24" width="19" height="19" fill="none" stroke="currentColor" stroke-width="1.85" stroke-linecap="round" stroke-linejoin="round"><path d="'+(active?'M3 8h5V3M21 8h-5V3M3 16h5v5M21 16h-5v5':'M3 9V4h5M21 9V4h-5M3 15v5h5M21 15v5h-5')+'"/></svg>';
    if(general)general.lastChild.textContent=label;
  }
  async function toggleFull(){
    try{
      if(screenOn())await (document.exitFullscreen||document.webkitExitFullscreen).call(document);
      else{
        const root=document.documentElement,open=root.requestFullscreen||root.webkitRequestFullscreen;
        if(!open)return toast('For full screen, add this page to your Home Screen.');
        await open.call(root);
      }
    }catch{toast('Full screen was blocked by this browser.');}
    screenLabel();
  }
  screenLabel();
  for(const e of ['fullscreenchange','webkitfullscreenchange'])document.addEventListener(e,screenLabel);
  document.addEventListener('keydown',e=>{
    if(e.key.toLowerCase()==='f'&&!app.inert&&!e.repeat&&!e.metaKey&&!e.altKey&&!e.ctrlKey&&!e.target.closest('input,textarea,select,[contenteditable]')){
      e.preventDefault();toggleFull();
    }
  });
  const marks=$$('[data-mark]');
  let iconMode;
  function brand(){
    if(iconMode===prefs.mark)return;
    iconMode=prefs.mark;
    const asset=iconMode==='neon'?'neon.svg':'icon.svg';
    for(const mark of marks)mark.src=asset;
    $('link[rel=icon]').href=asset;
  }
  const zoom=button('Open vehicle controls',()=>show('car'),'');
  zoom.className='warningBadge';$('#stage').append(zoom);
  function sample(s){
    state=s;
    const c=s.car;
    if(s.link!=='ok'||!c?.inside){last={};ready=false;start=undefined;return;}
    const t=c.sample, v=c.speed;
    if(recent!==c.id){reset();recent=c.id;}
    const dt=t-last.t;
    if(dt>0&&dt<=600){
      trip+=(Math.abs(v)+Math.abs(last.v))*dt/7200000;
      if(ready && v>0 && last.v===0){start=last.t;ready=false;}
      if(start!==undefined && v>=100 && last.v<100){
        sprint=(last.t-start+dt*(100-last.v)/(v-last.v))/1000;
        start=undefined;
      }
    }else if(dt!==0){start=undefined;ready=false;}
    if(v<=0){ready=v===0;start=undefined;}
    peak=Math.max(peak,Math.abs(v)); last={t,v};
  }
  function page(){
    app.dataset.page=tab;
    if(tab==='radio'||tab==='dash')popup.hidden=true;
  }
  function draw(){
    const valid=link==='ok'||link==='paused', env=valid?state.environment:null;
    const c=car, active=c?.inside, air=active&&['plane','heli'].includes(c.kind), water=active&&['boat','jetski'].includes(c.kind);
    const now=env?.hour??18, w=env?.weather??0, zone=env?.zone??0;
    const sky=now<5||now>=20?'night':now<8||now>=17?'dusk':'day';
    const mood=!prefs.scenery||!env?'classic':env.underwater?'deep':w>=8?'storm':w===7?'rain':w>=5?'fog':sky;
    const map=mood==='classic'?0:zone;
    const animate=!!prefs.motion&&!motion.matches&&link==='ok';
    brand();
    const detail=env?.skyDetail||0;
    const forecast=env?.underwater?'Underwater':details[detail]||(sky==='night'&&w===1?'Clear night':weather[w])||'Local conditions';
    const signatureSky=[map,mood,animate,sky,w,detail,Math.floor((env?.wind||0)/15)].join('-');
    if(ambient!==signatureSky){
      ambient=signatureSky;app.dataset.mood=mood;app.dataset.daytime=sky;
      bay({zone:map,mood,animate,sky,night:sky==='night',wind:env?.wind||0,cloudy:w===4});
    }
    use(app,'roofEnabled',!!c?.roof);
    caption.hidden=!env;
    if(env){
      const time=[now,env.minute].map(n=>String(n).padStart(2,'0')).join(':');
      const name=zones[zone]??'Leonida',sub=time+'  ·  '+forecast;
      if(caption.firstChild.textContent!==name)caption.firstChild.textContent=name;
      if(caption.lastChild.textContent!==sub)caption.lastChild.textContent=sub;
    }
    use(app,'still',!animate);use(app,'pursuit',valid&&prefs.scenery&&prefs.wanted&&stars>0);
    use(app,'foot',!active);use(app,'wet',w>=7);use(app,'idle',active&&c.engine&&Math.abs(c.speed)<7);
    const shape=c?.kind!=='car'?'':/^(Bison|Bobcatxl|Yosemite|Caracara4x|Sandkingxt)$/i.test(c.name)?'pickup':
      /^(Granger|Landstalker|Baller|Patriot|Gresleyxt|Reblagts|Cavalcade)$/i.test(c.name)?'suv':
      /^(Dominator|Dominatorclassic|Infernus|Coquette|Sultan)$/i.test(c.name)?'sport':'';
    if(app.dataset.shape!==shape)app.dataset.shape=shape;
    text('city',zones[zone]??'Leonida');
    text('timeNow',env?[now,env.minute].map(x=>String(x).padStart(2,'0')).join(':'):'–');
    text('forecast',env?forecast:valid?'Waiting for game data':LINKS[link]);
    text('windNow',env?'Wind '+mph(env.wind)+' '+prefs.unit:'');
    const mode=air?'Flight':water?'Marine':active?'Drive':'On foot';
    text('mode',mode);text('velocity',active?mph(Math.abs(c.speed)):'–');text('speedUnit',active?(c.speed<0?'R · ':'')+prefs.unit:'');
    parts.drive.querySelector('#dial').style.strokeDasharray=(active?Math.min(100,Math.abs(c.speed)/(air?6:water?1.5:3)):0)+' 100';
    text('distance',(trip*(prefs.unit==='mph' ? .621371 : 1)).toFixed(2)+(prefs.unit==='mph'?' mi':' km'));
    text('peak',mph(peak)+' '+prefs.unit);
    text('lowerLabel',air?'Heading':water?'Fuel':'0–100 km/h');
    text('lower',air?(c.heading!=null?c.heading+'°':'–'):water?(c.fuel>=0?c.fuel+'%':'–'):start!==undefined?'Timing…':sprint!=null?'≈ '+sprint.toFixed(1)+' s':ready?'Ready':'–');
    const warnings=[];
    if(c?.fuel>=0&&c.fuel<=15)warnings.push('Low fuel');
    if(c&&c.health<=25)warnings.push('Engine critical');
    const broken=c?.broken||0;
    [...$$('.door'),$('.hood'),$('.trunk')].forEach((e,i)=>{
      const n=i<4?Number(e.dataset.door):i;
      use(e,'damaged',broken&(1<<n));
      if(broken&(1<<n))warnings.push(PARTS[n]+' damaged');
    });
    text('warning',warnings.join(' · '));zoom.hidden=!warnings.length;zoom.textContent=warnings[0]||'';
    const life=window.LIFE||{};
    text('hp',env?.hp<=100?env.hp+'%':'–');text('wallet',valid&&life.money?.[0]>=0?'$'+life.money[0].toLocaleString('en-US'):'–');
    text('love',valid&&life.bond>=0?life.bond+'%':'–');
    parts.bond.querySelector('i').style.width=(valid&&life.bond>=0?life.bond:0)+'%';
    text('level',valid?'★'.repeat(Math.min(6,stars))+'☆'.repeat(Math.max(0,6-stars)):'–');
    parts.stars.hidden=!prefs.wanted;
    parts.drive.hidden=!active;parts.quick.hidden=!c;
    for(const b of fast.children){
      const k=b.dataset.shortcut,source=$(k==='flip'?'#p-cheats [data-key=flip]':'#p-car [data-key='+k+']');
      b.hidden=!source||source.hidden;b.disabled=!c||source?.disabled||pending.has(k);
      if(k==='flip'){
        b.hidden=shortcut.hidden=!c||!['car','bike','quad','bicycle'].includes(c.kind);
        b.disabled=shortcut.disabled=!c||pending.has(k);
        use(b,'needsCheats',!cheats);use(shortcut,'needsCheats',!cheats);
      }
      if(k!=='repair'&&k!=='flip')b.setAttribute('aria-pressed',!!c?.[k]);
    }
    const possible=c&&c.kind!=='bicycle';
    parts.fm.hidden=quickRadio.hidden=!possible;
    if(!possible)popup.hidden=true;
    quickRadio.setAttribute('aria-expanded',!popup.hidden);
    const power=active?c.radioPower:0;
    const station=stations[c?.radio], live=power===2 && !!station;
    const status=pending.has('radio')?'Tuning…':link==='paused'?'Paused':power===1?'Radio off':live?'On air':station?'Selected':'No station';
    on.hidden=!active||power===2;on.disabled=pending.has('radio');
    readout.textContent=status;favorite.disabled=!station;
    const favorites=stored('favorites'), fav=station&&favorites.includes(sid(c.radio));
    favorite.textContent=fav?'★ Saved':'☆ Favorite';favorite.setAttribute('aria-pressed',!!fav);
    use(radio,'rolling',live);
    const hue=[...(station||'FM')].reduce((a,x)=>(31*a+x.charCodeAt(0))%360,0);
    radio.style.setProperty('--tape',String(hue));
    for(const b of $$('.mini')){
      b.querySelector('small').textContent=status;
      b.querySelector('b').textContent=station||'Radio';
      b.firstChild.disabled=b.lastChild.disabled=!stations.length||pending.has('radio');
    }
    const signature=JSON.stringify([stations,state.stationIds,favorites]);
    if(profile!==signature){
      profile=signature;
      [...$('#stations').children].forEach((b,i)=>{
        const yes=favorites.includes(sid(i));b.style.order=yes?-1:0;
        b.textContent=(yes?'★  ':'')+stations[i];
      });
    }
    $$('.tuner button').forEach(b=>b.disabled=!stations.length||pending.has('radio'));
    parts.pins.hidden=!stored('pinned').length;
    parts.pins.querySelector('strong').textContent=cheats?'Favorite cheats':'Favorite cheats · Cheats off';
    for(const [src,pin] of pinBtns){
      pin.hidden=!stored('pinned').includes(src.dataset.fx);
      pin.disabled=!cheats||link!=='ok'||src.disabled||src.classList.contains('wait')||(src.closest('#p-cheats')&&!active);
      pin.setAttribute('aria-pressed',src.classList.contains('on'));
    }
  }
  return {draw,page,sample};
}

// One animated panorama is shared by the map, sidebar and weather card.
// Draw the expensive skyline, lights and palms once per environment change.
function createBay(hosts){
  const W=960,H=552,sea=343,tau=Math.PI*2;
  const layer=()=>el('canvas',{width:W,height:H,'aria-hidden':'true'});
  const sky=layer(),town=layer(),frame=layer(),wash=layer(),mirror=layer();
  const panels=hosts.map(host=>{
    const canvas=layer(); canvas.className='bay';host.prepend(canvas);
    return {canvas,ctx:canvas.getContext('2d'),visible:true};
  });
  let mode='',zone=0,night=false,cloudy=false,animate=false,raf=0,prior=0,fade=0,wind=0;
  let seed,stars,rain,lights,crests,trees;
  const rand=n=>(seed=seed*16807%2147483647)/2147483647*n;
  const arr=(n,fn)=>Array.from({length:n},(_,i)=>fn(i));
  let g;
  function box(x,y,w,h,c){g.fillStyle=c;g.fillRect(x,y,w,h);}
  function disk(x,y,r,c){g.fillStyle=c;g.beginPath();g.arc(x,y,r,0,tau);g.fill();}
  function stroke(p,color,width=1){
    g.strokeStyle=color;g.lineWidth=width;g.stroke(new Path2D(p));
  }
  function fill(p,color){g.fillStyle=color;g.fill(new Path2D(p));}
  function grad(top,bottom,...colors){
    const l=g.createLinearGradient(0,top,0,bottom);
    colors.forEach((c,i)=>l.addColorStop(i/(colors.length-1),c));
    return l;
  }
  function glow(x,y,r,c){
    const a=g.createRadialGradient(x,y,0,x,y,r);
    a.addColorStop(0,c);a.addColorStop(1,c.slice(0,7)+'00');disk(x,y,r,a);
  }
  const palettes={
    night:['#060822','#221854','#87438b','#f16394','#321a59','#061025'],
    day:['#1561b9','#379fdf','#75e8f7','#ffe7b1','#14a9c3','#123966'],
    dusk:['#230835','#7c236a','#fd5298','#ffa164','#b63280','#191049'],
    fog:['#3b4363','#686b8d','#a0a8c1','#f9d0b9','#8376a3','#182348'],
    rain:['#151633','#3c3a74','#697fb1','#dda3bd','#446994','#171332'],
    storm:['#070922','#25184e','#64458c','#c382bd','#452f78','#090829'],
    deep:['#3ebccc','#177e9d','#124676','#072248','#071a38','#071128']
  };
  const frond=new Path2D('M0 0Q34 -45 91 -7Q68 -16 62 -12L57 -18L58 -12L48 -18L51 -13L44 -14L39 -20L40 -14L32 -14L29 -18L29 -13L21 -12L18 -14L18 -10Q6 -6 0 0Z');
  function palm(x,y,size,direction,phase){
    g.save();g.translate(x,y);g.scale(size*direction,size);
    g.fillStyle='#090922';
    for(const deg of [-150,-115,-70,-29,4,36,65,124,161]){
      g.save();g.rotate(deg*.01745+.053*Math.sin(phase+deg));
      g.scale(deg===-70?.63:1,1);g.fill(frond);g.restore();
    }
    disk(0,0,6,'#090922');g.restore();
  }
  function paintBase(q){
    const colors=palettes[mode],dusk=q.sky==='dusk',wet=mode==='storm'||mode==='rain';
    g=sky.getContext('2d');
    box(0,0,W,sea,grad(0,sea,...colors.slice(0,4)));
    if(night&&wet)box(0,0,W,sea,'#08052952');
    const x=mode==='day'?401:482,y=night?143:dusk?233:131;
    const sun=night?43:dusk?118:76;
    if(mode!=='deep'&&!wet&&mode!=='fog'){
      const glowColor=night?'#a48cff99':'#ffbd5daa';
      glow(x,y,sun*2.9,glowColor);glow(x,y,sun*1.4,night?'#8ce2ffc0':'#ffcc6dbc');
      g.save();g.beginPath();g.arc(x,y,sun,0,tau);g.clip();
      const disc=night?grad(y-sun,y+sun,'#fffaff','#b9e3ff'):grad(y-sun,y+sun,'#fffcd7','#ffc477','#ff317c');
      if(!night&&dusk){
        box(x-sun,y-sun,sun*2,109,disc);
        for(let i=0;i<8;i++)box(x-sun,y-7+i*16,sun*2,13-i,disc);
      }else box(x-sun,y-sun,sun*2,2*sun,disc);
      g.restore();
    }
    box(0,sea,W,H-sea,grad(sea,H,colors[4],colors[5]));
    if(mode==='deep'){
      for(let i=0;i<14;i++){const k=rand(W+300);fill('M'+k+' 0l-280 540 360-540Z','#c1ffff14');}
    }
    seed=371+zone;
    lights=[];trees=[];
    g=town.getContext('2d');g.clearRect(0,0,W,H);
    if(mode==='deep')return;
    const silhouette='#100e31',far=night?'#281c50':'#362062',bw=zone===0?1:.55;
    const lamp=(x,y,c)=>{lights.push({x,y,c});disk(x,y,2,c);glow(x,y,16,c+'96');};
    if(zone===0||zone===3||zone===4){
      for(let row=0;row<3;row++){
        g.globalAlpha=[.32,.65,1][row];
        for(let x=-8;x<W;){
          const w=19+~~rand(39),h=17+rand(75)+bw*Math.min(1,Math.abs(x-465)/185)*rand(138),y=~~(sea-h*(row===2?.78:1));
          const c=rand(3)<1?'#5aebff':rand(2)<1?'#ff5da8':'#ffc189';
          box(x,y,w,sea-y,row===2?silhouette:far);
          box(x+2,y+3,~~(w*.2),sea-y-4,'#a88aff16');
          if(h>130){box(x+7,y-11,w/2,11,silhouette);box(x+12,y-35,2,28,silhouette);lamp(x+13,y-35,'#ff487d');}
          if(row>0){
            box(x,y,w,2,c);if(rand(3)>2)box(x+w-3,y,2,sea-y,c+'88');
            for(let j=x+4;j<x+w-6;j+=7)for(let i=y+9;i<sea-6;i+=9)
              if(rand(3)<1.22)box(j,i,3,rand(2)<1?4:2,c+(night?'cc':'8c'));
          }
          x+=w+~~rand(7);
        }
      }
      g.globalAlpha=1;
    }else{
      fill('M0 343V274Q116 278 220 300T490 302T785 300T960 279V343Z',far+'b8');
      for(let i=0;i<134;i++)disk(rand(W),sea-7-rand(16),10+rand(21),silhouette);
    }
    if(zone===0){
      // Three stepped towers above the bay.
      for(let [x,h] of [[284,165],[352,205],[612,186]]){
        const y=sea-h;
        box(x,y,52,h,silhouette);box(x+7,y-12,38,13,silhouette);
        box(x+14,y-23,24,13,silhouette);box(x+25,y-40,2,19,silhouette);
        lamp(x+26,y-41,'#ff4776');
        const neon=x===352?'#ff479c':'#43e7f7';
        for(let k=0;k<3;k++)box(x+7*k,y-11*k,52-14*k,2,neon);
        for(let k=0;k<6;k++)box(x+5+k*8,y+5,3,h-6,k===0||k===5?neon:neon+'44');
      }
    }
    if(zone===1){
      fill('M310 339l22-61h7l-12 61h88l-12-61h7l22 61h-13v4H310ZM312 278v-53h119v53ZM294 221l76-43 73 43Z',silhouette);
      box(320,232,101,21,'#ff9175');box(319,259,119,4,'#ff65b7');
      for(let x=327;x<424;x+=22)box(x,228,4,27,silhouette);
      stroke('M302 218L371 179L444 218','#ff599d',4);
      stroke('M425 218V149',silhouette,3);fill('M427 150l46 11-46 13Z','#fe418f');
    }
    if(zone===2){
      for(let x=0;x<W;x+=19){
        const y=190+rand(125);box(x,y,6,343-y,silhouette);disk(x,y,rand(26)+10,silhouette);
        for(let k=0;k<6;k++)box(x-18+rand(33),y,2,rand(62),silhouette);
      }
    }
    if(zone===3){
      fill('M383 343V204L354 178V144H456V178L428 204V343Z M402 144V85H406V144Z',silhouette);
      box(356,151,99,19,'#56e6ff');for(let i=365;i<452;i+=17)box(i,151,3,20,far);
      lamp(404,85,'#ff5577');
    }
    if(zone===4){
      for(const x of [328,573,782]){
        g.save();g.translate(x,0);
        stroke('M-42 343L-16 212H16L55 343M-23 241H21M-32 289H36M-65 212H167M-65 201H167M-2 201V135L15 201',silhouette,7);
        stroke('M-63 199L-2 133L163 201M-2 133L92 202M112 211v50h5v-50',silhouette,3);
        for(let i=-63;i<159;i+=14)stroke('M'+i+' 212l7 -11 7 11',silhouette,2);
        box(96,262,38,17,silhouette);g.restore();lamp(x-2,133,'#ff3964');
      }
    }
    if(zone===5){
      fill('M0 305L628 253L960 285V300L628 269L0 320Z',silhouette);
      for(let x=0;x<W;x+=70){
        const y=305-Math.min(x,628)/12+Math.max(0,x-628)/10;box(x,y,13,sea-y,silhouette);box(x,y-29,2,29,silhouette);lamp(x,y-29,'#ffbe8d');
      }
    }
    box(0,sea-4,W,5,'#140f33');
    for(let x=7;x<W;x+=22+rand(44))lamp(x,sea-5,rand(2)<1?'#ffc591':'#69ffff');
    if(zone!==2&&zone!==3)for(let [x,y,s,dir] of [[85,140,1.46,1],[195,205,.86,-1],[872,105,1.37,-1],[750,182,1.11,1]]){
      fill('M'+x+' '+y+'q'+(dir*33)+' 96 '+(-dir*30)+' 272h'+(dir*22)+'Q'+(x+dir*37)+' '+(y+105)+' '+x+' '+y,'#090922');
      trees.push({x,y,s,dir});
    }
  }
  function render(t){
    g=frame.getContext('2d');g.drawImage(sky,0,0);
    const wet=mode==='rain'||mode==='storm',storm=mode==='storm';
    const breeze=wind*.12+3;
    if(mode==='deep'){
      for(const p of stars){const y=H-((p.y*3+t*23)%H);g.strokeStyle='#acffff85';g.beginPath();g.arc(p.x+9*Math.sin(y*.06),y,p.r*2.5,0,tau);g.stroke();}
      for(let i=0;i<12;i++){g.save();g.translate((i*197+21*t)%1080-64,180+(i*79)%275+6*Math.sin(t+i));fill('M0 0Q12-14 36 0Q12 13 0 0L-9 8V-8Z','#092b4d');g.restore();}
      return;
    }
    if(night&&!wet)for(const p of stars){g.globalAlpha=.56+.4*Math.sin(t*1.5+p.x);disk(p.x,p.y,p.r,'#fcffff');}
    g.globalAlpha=1;
    for(let i=0;i<(wet||cloudy?22:7);i++){
      const x=((i*161+t*breeze*(1+i%3))%1510)-300,y=49+(i*173)%185;
      g.save();g.translate(x,y);g.scale(1.27,.26+i%4*.05);
      glow(0,0,192,wet?'#070b27ba':cloudy?'#ffe8fb80':'#ffebfa35');g.restore();
    }
    const time=(t+3.4)%8.5;
    if(storm&&time>6.7&&time<7.25){
      g.globalAlpha=Math.max(0,1-(time-6.7)*2);
      glow(478,127,280,'#cfdaffcc');
      stroke('M506 0L448 92L482 81L425 174L447 161L406 283M451 92L403 127L345 120L331 144M426 176L493 156L523 198','#e2efff',3);
      g.globalAlpha=1;
    }
    if(zone===3){
      g.save();g.translate((t*54)%1250-120,174-((t*54)%1250)*.09);fill('M0 0L-94 0L-125 -23L-111 -23L-80 -8L-53 -9L-77 -43L-64 -43L-30 -9L0 -8L9 -2Z','#0d153c');g.restore();
    }else if(!wet&&!night){
      for(let i=0;i<4;i++){
        const x=(t*17+i*27)%1100-75,y=118+11*Math.sin(i*2+t*.4),wing=5*Math.sin(t*4+i);
        stroke('M'+x+' '+y+'q5 '+wing+' 10 1q5 '+(wing-1)+' 10 -2','#1c2148',2);
      }
    }
    g.drawImage(town,0,0);
    if(mode==='fog'){g.save();g.translate(490+Math.sin(t*.3)*158,265);g.scale(1,.2);glow(0,0,675,'#faf1ffb4');g.restore();}
    // Reflections are sampled in moving scan lines with progressively wider ripples.
    mirror.getContext('2d').drawImage(frame,0,sea-160,W,160,0,sea-160,W,160);
    g.globalAlpha=.38;
    for(let j=1;j<210;j+=3){
      const dx=Math.sin(j*12.41+t*2.25)*(1+j*.079);
      g.drawImage(mirror,20,sea-2-j*.74,W-40,2,dx-24,sea+j,W+48,3);
    }
    g.globalAlpha=1;
    for(const p of crests){
      const a=.25+.18*Math.sin(t*2+p.y);box(p.x+Math.sin(t*.68+p.y)*9,p.y,p.r*13,1.7,'rgba(174,235,255,'+a+')');
    }
    for(const {x,c} of lights)if(x%3<1.4){
      for(let i=0;i<7;i++){g.globalAlpha=.52-i*.067;box(x-6+3*Math.cos(t*1.7+x+i),sea+2+i*i*1.85,8+i,2+i*.36,c);}
    }
    g.globalAlpha=1;
    if(zone!==3&&zone!==2){
      const x=(t*21+499)%1150-65,y=373+Math.sin(t*1.3)*2;
      g.save();g.translate(x,y);
      fill('M-39 0H40L29 8H-28Z M-5-5V-62L-32-5Z M-1-49L27-5H-1Z','#110f30');
      stroke('M-3 -60V0','#0e0f2a',2);glow(-3,-60,9,'#fff6c8');disk(-3,-60,1.75,'#fffce6');
      stroke('M-32 7L-112 12M-37 9L-67 14','#eccfff66',2);g.restore();
    }
    for(const p of trees)palm(p.x,p.y,p.s,p.dir,t*(.85+wind*.011)+p.x);
    if(wet){
      g.strokeStyle='#d4dfff50';g.lineWidth=1;g.beginPath();
      for(const p of rain){
        const y=(p.y+t*(360+65*p.r))%628-43,x=1060-(p.x+t*(360+p.r*65)*.23)%1140;
        g.moveTo(x,y);g.lineTo(x-2-p.r*2,y+8+9*p.r);
      }
      g.stroke();
    }
  }
  function refresh(now){
    raf=0;
    if(document.hidden||mode==='classic'||!mode||panels.every(p=>!p.visible))return;
    if(!animate||now-prior>=31){
      render(animate?now/1000:0);prior=now;
      const blend=animate?Math.max(0,1-(now-fade)/720):0;
      for(const p of panels)if(p.visible){
        p.ctx.drawImage(frame,0,0);
        if(blend>0){p.ctx.globalAlpha=blend;p.ctx.drawImage(wash,0,0);p.ctx.globalAlpha=1;}
      }
    }
    if(animate)raf=requestAnimationFrame(refresh);
  }
  function queue(){if(!raf)raf=requestAnimationFrame(refresh);}
  if(window.IntersectionObserver){
    const visible=new IntersectionObserver(entries=>{
      for(const e of entries)panels.find(p=>p.canvas===e.target).visible=e.isIntersecting;
      queue();
    });
    panels.forEach(p=>visible.observe(p.canvas));
  }
  document.addEventListener('visibilitychange',queue);
  return q=>{
    const old=mode;
    ({zone,night,cloudy,animate,wind}=q);
    mode=q.mood;
    for(let p of panels)p.canvas.hidden=mode==='classic';
    if(mode==='classic')return;
    if(old&&old!=='classic'&&animate){
      wash.getContext('2d').drawImage(frame,0,0);fade=performance.now();
    }else fade=-1000;
    seed=312+zone;
    stars=arr(95,()=>({x:rand(W),y:rand(234),r:.6+rand(1.35)}));
    rain=arr(250,()=>({x:rand(1140),y:rand(628),r:rand(2.3)}));
    crests=arr(180,()=>({x:rand(W),y:sea+rand(209),r:rand(2.6)}));
    paintBase(q);prior=-1000;queue();
  };
}

