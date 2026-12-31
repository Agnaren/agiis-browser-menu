// Every page and control in the app. `cheat: true` marks what the game must refuse while cheats are off.
const tile = (key, icon, label, x = {}) => ({ type: 'tile', key, icon, label, ...x });
const sw = (key, label, desc, x = {}) => ({ type: 'switch', key, label, desc, ...x });
const slider = (key, label, min, max, step, fmt, x = {}) => ({ type: 'slider', key, label, min, max, step, fmt, ...x });
const once = (key, icon, label, done, x = {}) => tile(key, icon, label, { once: true, done, ...x });
const C = { cheat: true };

// What a kind of vehicle has. No vehicle yet: the page shows what a car has.
const kind = c => c?.kind ?? 'car';
const is = (...k) => c => k.includes(kind(c)), not = (...k) => c => !k.includes(kind(c));
const F = window.CAR_FX;

// The five places in the menu. Each has a few pages (`main`), shown as small tabs.
window.MAIN = [
  { id: 'dash', label: 'Home', icon: 'home' },
  { id: 'vehicle', label: 'Vehicle', icon: 'car' }, { id: 'player', label: 'Player', icon: 'person' }, { id: 'world', label: 'World', icon: 'globe' },
  { id: 'troll', label: 'Troll', icon: 'troll' }, { id: 'settings', label: 'Settings', icon: 'more' },
];
// `when`: shown only for vehicles that have it.
window.PAGES = [
  { id: 'dash', main: 'dash', label: 'Dashboard', groups: [] },
  { id: 'arrange', main: 'dash', label: 'Customize', groups: [] },
  { id: 'car', main: 'vehicle', label: 'Controls', groups: [
    { title: 'Quick controls', cols: 4, items: [tile('engine', 'engine', 'Engine', { when: not('bicycle') }), tile('lock', 'unlock', 'Unlocked', { when: not('bike', 'bicycle', 'quad', 'jetski') }), tile('hazard', 'hazard', 'Hazards', { amber: true, when: is('car', 'bike', 'quad') }), tile('lights', 'head', 'Lights', { when: not('bicycle') })] },
    { cols: 2, when: c => !!(c?.roof || c?.gear || is('boat', 'jetski')(c)), items: [tile('roof', 'roof', 'Open roof', { wide: true, full: true, when: c => !!c?.roof }), tile('gear', 'gear', 'Wheels up', { wide: true, full: true, when: c => !!c?.gear }), tile('anchor', 'anchor', 'Anchor', { wide: true, full: true, when: is('boat', 'jetski') })] },
    { when: c => !!(c?.hasSiren || c?.siren), items: [{ type: 'siren' }] },
    { cols: 3, when: c => kind(c) === 'car' || (is('plane', 'heli', 'train')(c) && c.doorCount > 0), items: [{ type: 'local', id: 'openAll', icon: 'open', label: 'Open all' }, { type: 'local', id: 'closeAll', icon: 'close', label: 'Close all' }, once('find', 'find', 'Find car', 'Your car is flashing its lights', { when: is('car') })] },
    { title: 'Windows', cols: 4, small: true, when: is('car'), items: ['Front left', 'Front right', 'Rear left', 'Rear right'].map((n, i) => ({ type: 'window', key: 'window' + i, label: n, when: c => i<2 || !c?.twoDoor })) },
    { title: 'Care', cols: 2, items: [once('repair', 'wrench', 'Repair', 'Repaired'), once('clean', 'drop', 'Clean', 'Cleaned')] },
    { title: 'Speed limit', when: not('plane', 'heli', 'train', 'bicycle'), items: [slider('limit', 'Top speed', 0, 200, 10, 'speed')] },
    { title: 'When I get out', when: not('bicycle'), items: [sw('autoLock', 'Lock the doors', 'Locks once you are outside'), sw('keepEngine', 'Keep the engine running', 'Off: the game decides'), sw('autoLights', 'Turn the lights off', 'Headlights and signals')] },
  ] },
  { id: 'lights', main: 'vehicle', label: 'Lights', when: not('bicycle'), groups: [
    { cols: 3, big: true, when: is('car', 'bike', 'quad'), items: [tile('left', 'left', 'Left', { amber: true }), tile('hazard', 'hazard', 'Hazards', { amber: true }), tile('right', 'right', 'Right', { amber: true })] },
    { cols: 4, items: [tile('lights', 'head', 'Headlights'), tile('highbeam', 'beam', 'High beam'), tile('interior', 'bulb', 'Interior', { when: is('car', 'plane', 'heli') }), tile('show', 'show', 'Light show', { when: is('car', 'bike', 'quad') })] },
  ] },
  { id: 'radio', main: 'vehicle', label: 'Radio', when: not('bicycle'), groups: [{ items: [{ type: 'radio' }] }] },
  { id: 'garage', main: 'vehicle', label: 'Garage', groups: [
    { items: [{ type: 'garageView' }] },
    { view: 'mine', items: [{ type: 'mycars' }] },
    { view: 'car', title: 'Main color', items: [{ type: 'swatches', key: 'paint', index: 0 }] },
    { view: 'car', title: 'Second color', items: [{ type: 'swatches', key: 'paint2', index: 1 }] },
    { view: 'car', items: [{ type: 'garage' }] },
  ] },
  { id: 'cheats', main: 'vehicle', label: 'Cheats', cheat: true, groups: [
    { cols: 4, items: [once('boost', 'bolt', 'Boost', 'Boost!', C), once('jump', 'jump', 'Jump', 'Jump!', C), once('flip', 'flip', 'Flip upright', 'Upright again', C), once('stop', 'stop', 'Stop now', 'Stopped', C)] },
    { title: 'Protection', items: [sw('god', 'Indestructible', 'No damage and no burst tires', C), sw('autoRepair', 'Auto repair', 'Fixes damage as it happens', C), sw('invisible', 'Invisible vehicle', 'You can still drive it', C), sw('noPolice', 'Police ignore me', 'They do not react to you', C)] },
    { title: 'Performance', items: [slider('power', 'Engine power', 1, 10, 1, 'times', C), { ...F.top, when: not('plane', 'heli') }, { ...slider('grip', 'Grip', 50, 200, 10, 'percent', C), when: is('car', 'bike', 'quad') }, F.fuel, F.fly] },
    { cols: 2, items: [F.tyres, F.refuel] },
    { title: 'Drives by itself', when: not('plane', 'heli', 'train'), items: [sw('autodrive', 'Drive to my waypoint', 'Set one on the map first', C), F.wander] },
    { title: 'Getting one', cols: 3, items: [once('bring', 'pin', 'Bring to me', 'It is here', C), F.nearest, F.unlock] },
    { title: 'Getting out', cols: 3, items: [F.seat, { ...F.rotors, when: is('heli') }, F.gone, once('explode', 'boom', 'Explode', 'Boom', { ...C, confirm: true })] },
  ] },
  ...window.PLAYER_PAGES,
  { id: 'settings', main: 'settings', label: 'General', groups: [
    { title: 'Cheats', items: [{ type: 'cheats' }, { type: 'local', id: 'reset', icon: 'flip', label: 'Turn everything off', wide: true }] },
    { title: 'Speed', items: [{ type: 'seg', pref: 'unit', options: { 'km/h': 'km/h', mph: 'mph' } }] },
    { title: 'Open the app on', items: [{ type: 'seg', pref: 'home', options: { dash: 'Home', car: 'Controls', lights: 'Lights', garage: 'Garage', radio: 'Radio' } }] },
    { title: 'This device', items: [{ type: 'local', id: 'unpair', label: 'Unpair this device', wide: true }] },
    { items: [{ type: 'about', label: 'Version' }] },
    ...(window.CarLinkTransport?.demo ? [{ title: 'Pretend situations (design preview only)', items: [{ type: 'demo' }] }] : []),
  ] },
  { id: 'look', main: 'settings', label: 'Look', groups: [
    { title: 'Display', items: [{ type:'local',id:'fullDisplay',label:'Enter full screen',wide:true }] },
    { title: 'ViceLink icon', items: [{ type:'seg',pref:'mark',options:{script:'Script',neon:'Neon'} }] },
    { title: 'Scenery', items: [{ type: 'pref', pref: 'scenery', label: 'Live themes', desc: 'Follow your location, time and weather' }, { type: 'pref', pref: 'motion', label: 'Ambient motion', desc: 'Rain, waves, exhaust and radio reels' }] },
    { title: 'App color', items: [{ type: 'seg', pref: 'theme', options: { pink: 'Pink', cyan: 'Ocean', sunset: 'Sunset' } }] },
    { title: 'Buttons', items: [{ type: 'pref', pref: 'glow', label: 'Neon glow', desc: 'Turn off to save battery' }, { type: 'pref', pref: 'big', label: 'Bigger buttons', desc: 'Easier to hit without looking' }, { type: 'pref', pref: 'vibrate', label: 'Vibrate on tap', desc: 'Android only, iPhone browsers block it' }] },
    { title: 'At the top', items: [{ type: 'pref', pref: 'health', label: 'Engine health', desc: 'Next to your speed' }, { type: 'pref', pref: 'fuel', label: 'Fuel, or height when you fly', desc: 'When the game tells it' }, { type: 'pref', pref: 'wanted', label: 'Wanted level', desc: 'Stars above your vehicle' }] },
  ] },
  { id: 'far', main: 'settings', label: 'Away from home', groups: [{ items: [{ type: 'away' }] }] },
];
window.PAINTS = { '#efe9f7': 'Pearl white', '#ff4f9e': 'Hot pink', '#25cfd6': 'Aqua', '#ffc93d': 'Taxi yellow', '#e02f3f': 'Red', '#2b2440': 'Midnight' };
