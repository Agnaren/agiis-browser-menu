// The Player, World, Spawn and Troll pages, and what a friend with a friend link sees. The keys are the names in shared/features.h.
window.FX = {};      // the settings as the game has them now
const DO = (key, icon, label, done, x = {}) => ({ type: 'do', key, icon, label, done, ...x });
const FXS = (key, label, desc) => ({ type: 'fxSwitch', key, label, desc });
const FXR = (key, label, min, max, step, fmt, normal) => ({ type: 'fxSlider', key, label, min, max, step, fmt, normal });

// The troll buttons, for the owner's page and for guests. `car`: only while the player drives.
window.TROLL = [
  { title: 'Push them around', cols: 3, items: [
    DO('tThrow', 'up', 'Throw forward', 'Whoosh!'), DO('tThrow', 'down', 'Throw back', 'Whoosh!', { value: 1 }), DO('tThrow', 'jump', 'Launch up', 'Up they go!', { value: 2 }),
    DO('tThrow', 'left', 'Throw left', 'Whoosh!', { value: 3 }), DO('tThrow', 'right', 'Throw right', 'Whoosh!', { value: 4 }), DO('tFall', 'fall', 'Trip them', 'Oops', { foot: true }),
    DO('tClumsy', 'fall', 'Clumsy, 30 s', 'They will keep tripping'), DO('tFreeze', 'lock', 'Freeze, 4 s', 'Frozen', { foot: true }), DO('tHands', 'person', 'Hands up', 'Hands up!', { foot: true }), DO('tTurn', 'flip', 'Turn around', 'Other way!', { foot: true })] },
  { title: 'Around them', cols: 3, items: [
    DO('tField', 'field', 'Force field, 12 s', 'Everything flies away from them'), DO('tWave', 'boom', 'Shockwave', 'Boom'), DO('tDrop', 'gift', 'Drop furniture', 'Look up!', { foot: true }),
    DO('tQuake', 'quake', 'Earthquake', 'The ground shakes'), DO('tShake', 'quake', 'Shake camera', 'Dizzy'), DO('tPanic', 'person', 'Crowd panic', 'Everyone runs')] },
  { title: 'World', cols: 3, items: [
    DO('tStorm', 'cloud', 'Storm, 45 s', 'A storm rolls in'), DO('tLightning', 'bolt', 'Lightning', 'Flash!'), DO('tMidnight', 'moon', 'Midnight', 'It is midnight'),
    DO('tSlow', 'clock', 'Slow motion', 'Sloooow'), DO('tMoon', 'moon', 'Low gravity', 'Floating')] },
  { title: 'While driving', cols: 3, items: [
    DO('tSpin', 'flip', 'Spin the car', 'Round and round', { car: true }), DO('tBrake', 'stop', 'Slam brakes', 'Screech!', { car: true }), DO('tBoost', 'bolt', 'Big boost', 'Hold on!', { car: true }),
    DO('tPull', 'left', 'Pull the wheel', 'The car pulls to one side', { car: true }), DO('tDoors', 'open', 'Open all doors', 'Drafty', { car: true }), DO('tRadio', 'radio', 'Random station', 'New song', { car: true }), DO('tRoof', 'roof', 'Open or close roof', 'Fresh air', { car: true })] },
  { title: 'Rough', rough: true, cols: 3, items: [
    DO('tStars', 'star', '3 stars', 'The police are coming'), DO('tFire', 'fire', 'Set on fire', 'Hot!'), DO('tBoom', 'boom', 'Explosion', 'Boom'),
    DO('tTyre', 'close', 'Burst a tire', 'Pssst', { car: true }), DO('tEject', 'open', 'Kick out of car', 'Out!', { car: true }), DO('tAttack', 'person', 'Send a gangster', 'Someone is angry'),
    DO('tAttack', 'person', 'Send an alligator', 'Snap!', { value: 1 }), DO('tAttack', 'person', 'Send a tiger', 'Roar!', { value: 2 }), DO('tTornado', 'cloud', 'Tornado, 15 s', 'Hold on to something'), DO('tMeteors', 'fire', 'Meteors, 12 s', 'Take cover!')] },
];
const HOURS = { 7: 'Morning', 12: 'Noon', 19: 'Sunset', 0: 'Midnight' };

window.GUNS = ['Normal', 'One shot', 'Explosive', 'Push', 'Delete', 'Freeze', 'Fire'];

window.PLAYER_PAGES = [
  { id: 'player', main: 'player', label: 'Me', cheat: true, groups: [
    { cols: 4, items: [DO('aHeal', 'heart', 'Heal', 'Healed'), DO('aArmour', 'shield', 'Armor', 'Armor is full'), DO('aWash', 'drop', 'Clean up', 'Clean again'), DO('aCash', 'cash', 'Get cash', 'You got $250,000')] },
    { title: 'Protection', items: [FXS('pGod', 'God mode', 'Nothing can hurt you'), FXS('pStand', 'Never fall over', 'Also stops the tripping pranks'), FXS('pBelt', 'Never fall off a bike', 'You stay in your seat in a crash'), FXS('pUnseen', 'Invisible', 'You can still see where you go by the camera'), FXR('pRegen', 'Health comes back', 0, 10, 1, 'times0', 1)] },
    { title: 'Police and people', items: [{ type: 'stars' }, FXS('pNeverWanted', 'Never wanted', 'Stars are off'), FXS('pKeepStars', 'Keep my stars', 'Your wanted level stays as it is now'), FXS('pIgnored', 'Everyone ignores me', 'Nobody reacts to you')] },
    { title: 'Jason and Lucia', cols: 2, items: [DO('aSwitch', 'flip', 'Switch character', 'Switched', { foot: true }), DO('aFetch', 'person', 'Bring the other one', 'They are here')] },
  ] },
  { id: 'moving', main: 'player', label: 'Moving', cheat: true, groups: [
    { title: 'Flying', items: [{ type: 'fxSeg', key: 'pFly', label: 'Fly through everything', options: ['Off', 'Slow', 'Normal', 'Fast'] }, { type: 'text', text: 'Steer in the game: W A S D or the left stick. Space goes up, Ctrl goes down. On a controller, use the triggers.' }] },
    { title: 'On foot', items: [FXR('pRun', 'Running speed', 100, 300, 25, 'percent', 100), FXS('pJump', 'Super jump', 'Jump as usual, fly much higher'), FXS('pStamina', 'Never tired', 'Run and swim without a break'), FXS('pFocus', 'Endless focus', 'Slow motion never runs out'), FXS('pWater', 'Walk on water', 'Works best on calm water')] },
    { title: 'Quick', cols: 3, items: [DO('aFocus', 'bolt', 'Fill focus', 'Focus is full'), DO('aUp', 'up', 'Up 8 meters', 'Up you go'), DO('aAhead', 'jump', 'Through the wall', 'You moved ahead')] },
  ] },
  { id: 'weapons', main: 'player', label: 'Weapons', cheat: true, groups: [
    { title: 'What your shots do', items: [{ type: 'fxPick', key: 'pGun', names: 'GUNS' }] },
    { title: 'Ammo', items: [FXS('pAmmo', 'Endless ammo', 'No reloading')] },
    { title: 'Get weapons', items: [{ type: 'picks', key: 'aWeapons', names: 'WEAPON_GROUPS', icon: 'gift', done: n => `Got them: ${n}` }] },
    { items: [DO('aNoAmmo', 'close', 'Remove all my ammo', 'Your ammo is gone', { wide: true, confirm: true })] },
  ] },
  { id: 'travel', main: 'player', label: 'Travel', cheat: true, groups: [
    { cols: 3, items: [DO('aWaypoint', 'pin', 'To waypoint', 'On the way'), DO('aPartner', 'person', 'To other character', 'On the way'), DO('aBack', 'flip', 'Back again', 'On the way back')] },
    { title: 'My own spot', cols: 2, items: [DO('aKeepSpot', 'star', 'Remember this spot', 'Spot saved until you close the game'), DO('aSpot', 'pin', 'Go to my spot', 'On the way')] },
    { title: 'Places', items: [{ type: 'picks', key: 'aPlace', names: 'PLACES', icon: 'pin', done: n => `On the way to ${n}` }] },
  ] },
  { id: 'world', main: 'world', label: 'Weather', cheat: true, groups: [
    { title: 'Weather', items: [{ type: 'fxPick', key: 'wWeather', names: 'WEATHERS' }, { type: 'fxSeg', key: 'wWind', label: 'Wind', options: ['Auto', 'Calm', '1', '2', '3', 'Gale'] }] },
    { title: 'Time', cols: 4, items: Object.entries(HOURS).map(([h, n]) => DO('aHour', +h > 6 && +h < 19 ? 'bulb' : 'moon', n, `It is ${h}:00`, { value: +h })) },
    { items: [FXS('wClock', 'Stop the clock', 'The time of day stays'), FXR('wSpeed', 'Game speed', 10, 100, 10, 'percent', 100), { type: 'fxSeg', key: 'wGravity', label: 'Gravity', options: ['Normal', 'Low', 'Very low', 'None'] }] },
    { title: 'Your view', items: [FXS('wNight', 'Night vision', 'See in the dark'), FXS('wThermal', 'Heat vision', 'People glow')] },
  ] },
  { id: 'streets', main: 'world', label: 'Streets', cheat: true, groups: [
    { title: 'How busy', items: [FXR('wTraffic', 'Traffic', 0, 200, 25, 'percent', 100), FXR('wPeople', 'People', 0, 200, 25, 'percent', 100), FXS('wNoCops', 'No police on patrol', 'They still come when you are wanted'), FXS('wNoTrains', 'No trains', 'New ones stay away'), FXS('wNoBoats', 'No boats', 'New ones stay away')] },
    { title: 'What they do', items: [FXS('wStill', 'Everyone stands still', 'People and traffic near you freeze'), FXS('wPanic', 'Everyone panics', 'People run from you'), FXS('wRiot', 'Riot', 'People near you fight each other')] },
    { items: [DO('aClear', 'close', 'Clear the street around me', 'Cleared', { wide: true })] },
  ] },
  { id: 'chaos', main: 'world', label: 'Chaos', cheat: true, groups: [
    { items: [FXR('fField', 'Force field', 0, 20, 2, 'meters', 0), FXR('fQuake', 'Earthquake', 0, 10, 1, 'level', 0), FXR('wWaves', 'Waves', 0, 300, 50, 'percent', 100)] },
    { items: [FXS('wTornado', 'Tornado', 'It wanders around you and picks things up'), FXS('wMeteors', 'Meteor shower', 'Explosions around you. Turn god mode on first.'), FXS('fClumsy', 'Clumsy', 'You trip now and then')] },
  ] },
  { id: 'spawn', main: 'world', label: 'Spawn', cheat: true, groups: [
    { cols: 2, items: [DO('aGuard', 'person', 'Add a bodyguard', 'Your bodyguard is here'), DO('aRemove', 'close', 'Remove all of it', 'Removed. Vehicles stay.')] },
    { title: 'Vehicles', items: [{ type: 'models' }] },
    { title: 'People and animals', items: [{ type: 'picks', key: 'aPed', names: 'PEDS', icon: 'person', done: n => `${n} is here` }] },
    { title: 'Things', items: [{ type: 'picks', key: 'aProp', names: 'PROPS', icon: 'gift', done: n => `${n} is here` }] },
  ] },
  { id: 'troll', main: 'troll', label: 'Pranks', cheat: true, groups: window.TROLL },
  { id: 'friends', main: 'troll', label: 'Friends', cheat: true, groups: [{ items: [{ type: 'friends' }] }] },
];
// The vehicle's cheats that go through the same door as the player's.
window.CAR_FX = {
  fuel: FXS('cFuel', 'Endless fuel', 'The tank stays full'), top: FXR('cTop', 'Extra top speed', 0, 100, 10, 'plus', 0), fly: FXS('cFly', 'Flying vehicle', 'W or gas flies where the camera looks'),
  tyres: DO('aTyres', 'wrench', 'Fix tires', 'New tires'), refuel: DO('aRefuel', 'drop', 'Fill the tank', 'The tank is full'), nearest: DO('aNearest', 'car', 'Get in the nearest', 'You are in', { foot: true }), unlock: DO('aUnlock', 'unlock', 'Unlock the nearest', 'It is open, no key needed'),
  gone: DO('aDelete', 'close', 'Delete vehicle', 'It is gone', { foot: true, confirm: true }), seat: DO('aSeat', 'up', 'Ejector seat', 'Whee!', { car: true }), rotors: DO('aRotors', 'show', 'Rotors at full speed', 'Ready to lift off', { car: true }), wander: { type: 'wander' },
};

// ---- Building them. app.js calls these; el, icon, toast, send and pending are its own ----
const fxKey = c => c.key + (c.value ?? 0);
async function doIt(c, value, done) {
  if (link !== 'ok') return toast(link === 'paused' ? 'Go back to the game first.' : 'Start the game first.');
  return send(c.key + value, { cmd: 'do', key: c.key, value }, done, 9500);
}
// Asks for a second tap before something that can't be undone.
function twice(b, c, go, again = 'Tap again') {
  const label = b.lastChild, off = () => { clearTimeout(b.armed); b.armed = 0; label.textContent = c.label; b.classList.remove('armed'); };
  if (!c.confirm) return go();
  if (b.armed) { off(); return go(); }
  label.textContent = again; b.classList.add('armed'); b.armed = setTimeout(off, 3000);
}
window.PLAYER_BUILD = {
  do(c) {
    const b = el('button', { className: 'tile' + (c.wide ? ' wide' : ''), onclick: () => c.car && !car?.inside ? toast('That one needs you in a vehicle.') : c.foot && car?.inside ? toast('That one works on foot.') : twice(b, c, () => doIt(c, c.value ?? 0, c.done)) }, icon(c.icon), el('span', { textContent: c.label }));
    b.dataset.do = fxKey(c);
    return b;
  },
  fxSwitch(c) {
    const b = el('button', { className: 'switch', onclick: () => doIt(c, window.FX[c.key] ? 0 : 1) }, el('span', {}, el('b', { textContent: c.label }), el('small', { textContent: c.desc })), el('i'));
    b.dataset.fx = c.key;
    b.sync = v => { b.classList.toggle('on', !!v); b.setAttribute('aria-pressed', !!v); b.classList.toggle('wait', pending.has(c.key + '0') || pending.has(c.key + '1')); };
    return b;
  },
  fxSlider(c) {
    const input = el('input', { type: 'range', min: c.min, max: c.max, step: c.step, 'aria-label': c.label }), out = el('output');
    const wrap = el('div', { className: 'slider' }, el('b', { textContent: c.label }), out, input);
    const text = { percent: v => v === c.normal ? 'Normal' : v + '%', times0: v => v === 1 ? 'Normal' : v ? v + 'x' : 'Never', meters: v => v ? v + ' m' : 'Off', level: v => v || 'Off', plus: v => v ? `+${v}%` : 'Normal' }[c.fmt];
    const paint = () => { out.textContent = text(+input.value); input.style.setProperty('--at', (input.value - c.min) / (c.max - c.min) * 100 + '%'); };
    wrap.dataset.fx = c.key;
    wrap.sync = v => { if (!wrap.held) input.value = v ?? c.normal; paint(); };
    input.oninput = () => { wrap.held = true; paint(); };
    input.onchange = async () => { await doIt(c, +input.value); wrap.held = false; wrap.sync(window.FX[c.key]); };
    return wrap;
  },
  text: c => el('p', { className: 'soft', textContent: c.text }),
  wander() {
    const b = el('button', { className: 'switch', id: 'wander', onclick: () => car?.inside ? doIt({ key: 'aWander' }, car.wander ? 0 : 1) : toast('That one needs you in a vehicle.') }, el('span', {}, el('b', { textContent: 'Drive around by itself' }), el('small', { textContent: 'No goal, just cruising' })), el('i'));
    return b;
  },
  fxSeg(c) {
    const row = el('div', { className: 'seg' }, ...c.options.map((n, i) => el('button', { textContent: n, onclick: () => doIt(c, i) })));
    const box = el('div', { className: 'labeled' }, el('b', { textContent: c.label }), row);
    box.dataset.fx = c.key;
    box.sync = v => [...row.children].forEach((b, i) => { b.classList.toggle('on', i === v); b.setAttribute('aria-pressed', i === v); });
    return box;
  },
  fxPick(c) {
    const box = el('div', { className: 'picks' }, ...window[c.names].map((n, i) => el('button', { className: 'tile', textContent: n, onclick: () => doIt(c, i) })));
    box.dataset.fx = c.key;
    box.sync = v => [...box.children].forEach((b, i) => { b.classList.toggle('on', i === v); b.classList.toggle('wait', pending.has(c.key + i)); b.setAttribute('aria-pressed', i === v); });
    return box;
  },
  picks(c) {
    return el('div', { className: 'picks' }, ...window[c.names].map((n, i) => {
      const b = el('button', { className: 'tile', textContent: n, onclick: () => doIt(c, i, c.done(n)) });
      b.dataset.do = c.key + i;
      return b;
    }));
  },
  stars() {
    const row = el('div', { className: 'seg' }, ...['None', 1, 2, 3, 4, 5, 6].map((n, i) => el('button', { textContent: n, 'aria-label': i ? `${i} stars` : 'No stars', onclick: () => doIt({ key: 'aStars' }, i, i ? `${i} ${i > 1 ? 'stars' : 'star'}` : 'Wanted level cleared') })));
    const box = el('div', { className: 'labeled', id: 'starRow' }, el('b', { textContent: 'Wanted level' }), row);
    return box;
  },
  // Every vehicle of the game, by name and kind. The list comes from the PC the first time.
  models() {
    const KINDS = { '': 'All', car: 'Cars', bike: 'Bikes', plane: 'Planes', heli: 'Helicopters', boat: 'Boats', train: 'Trains' };
    const same = { bicycle: 'bike', quad: 'bike', jetski: 'boat' };
    const input = el('input', { className: 'text', type: 'search', placeholder: 'Search all vehicles', 'aria-label': 'Search all vehicles', autocomplete: 'off', enterKeyHint: 'search' });
    const list = el('div', { className: 'picks' }), more = el('p', { className: 'soft' });
    let all, kind = '';
    const chips = el('div', { className: 'chips' }, ...Object.entries(KINDS).map(([k, n]) => el('button', { textContent: n, onclick() { kind = k; draw(); } })));
    const draw = async () => {
      if (!all && (all = await net.models())) {  // the game has some names more than once: number those
        const seen = {};
        all = all.map(([n, k]) => [(seen[n] = (seen[n] ?? 0) + 1) > 1 ? `${n} ${seen[n]}` : n, k]);
      }
      [...chips.children].forEach((b, i) => { const on = Object.keys(KINDS)[i] === kind; b.classList.toggle('on', on); b.setAttribute('aria-pressed', on); });
      if (!all) return void (more.textContent = 'The list is not here yet. Open this page again.');
      const want = input.value.trim().toLowerCase(), hits = all.map(([n, k], i) => [n, i, same[k] ?? k]).filter(([n, , k]) => n.toLowerCase().includes(want) && (!kind || k === kind)).sort((a, b) => a[0].localeCompare(b[0]));
      list.replaceChildren(...hits.slice(0, 24).map(([n, i]) => el('button', { className: 'tile', textContent: n, async onclick() {
        if (link !== 'ok') return toast('Go back to the game first.');
        if (car?.inside) return toast('Get out of your vehicle first.');
        toast(`Getting ${n}…`);
        const r = await net.car('new ' + i);
        toast(r.text === 'done' ? `${n} is here` : "The game didn't make that one. Try again or pick another.");
      } })));
      more.textContent = hits.length > 24 ? `${hits.length - 24} more. Type a name to find them.` : hits.length ? '' : 'No vehicle with that name.';
    };
    input.oninput = draw;
    const box = el('div', { className: 'stack', id: 'models' }, chips, input, list, more);
    box.draw = draw;
    return box;
  },
  friends() {
    const text = el('p', { className: 'soft' }), out = el('div', { className: 'stack', hidden: true });
    const make = el('button', { className: 'tile wide' }, icon('plus'), el('span', { textContent: 'Make a friend link' }));
    const gone = el('button', { className: 'tile wide' }, icon('close'), el('span'));
    const show = (title, url) => {
      const f = el('textarea', { className: 'text code', readOnly: true, rows: 3, value: url, 'aria-label': title, onfocus: e => e.target.select() });
      return [el('b', { textContent: title }), f, el('button', { className: 'tile wide', async onclick() {
        try { await navigator.clipboard.writeText(url); }
        catch { f.focus(); f.select(); if (!document.execCommand('copy')) return toast('Select the link and copy it.'); }
        toast('Link copied');
      } }, el('span', { textContent: 'Copy the link' }))];
    };
    make.onclick = async () => {
      const code = await net.guests('new');
      if (!code) return toast("Your PC didn't answer. Try again.");
      const tail = /^100\.(6[4-9]|[7-9]\d|1[01]\d|12[0-7])\./.test(address);
      out.replaceChildren(
        ...(awayPort && address ? [...show(tail ? 'Friends in your Tailscale network' : 'Friends anywhere', `https://${address}:${awayPort}/#guest=${code}`), el('p', { className: 'soft', textContent: 'Their browser shows a certificate warning first. That is expected.' })] : []),
        ...(homePlace ? show('Friends on your Wi-Fi', `http://${homePlace}/#guest=${code}`) : []),
        ...(awayPort ? [] : [el('p', { className: 'soft', textContent: 'For friends who are not at your home: press I in the Agii’s Browser Menu window on your PC, then make a new link.' })]),
        el('p', { className: 'soft', textContent: 'Works for one hour and up to 10 friends. Making a new link stops the old one.' }));
      out.hidden = false;
    };
    gone.onclick = async () => { if (await net.guests('remove') != null) out.hidden = true, toast('No friend can troll you now'); };
    const box = el('div', { className: 'stack', id: 'friends' }, window.PLAYER_BUILD.fxSwitch(FXS('guests', 'Friends can troll me', 'Off stops every prank at once')),
      window.PLAYER_BUILD.fxSwitch(FXS('guestsRough', 'Allow the rough ones', 'Fire, explosions, police and attackers')), text, make, out, gone);
    box.sync2 = () => {
      text.textContent = 'Friends only get the troll buttons below. They can press one every 3 seconds, and never reach your car, cheats or settings.';
      gone.hidden = !guestCount;
      gone.lastChild.textContent = `Remove all friends (${guestCount})`;
    };
    return box;
  },
};
window.playerRender = () => {
  for (const id of ['stats', 'guns', 'story']) if (!$('#p-' + id.replace('guns', 'weapons')).hidden) $('#' + id).sync();
  $$('[data-fx]').forEach(x => x.sync(window.FX[x.dataset.fx]));
  $$('[data-do]').forEach(b => b.classList.toggle('wait', pending.has(b.dataset.do)));
  $$('#starRow button').forEach((b, i) => { b.classList.toggle('on', i === stars); b.setAttribute('aria-pressed', i === stars); });
  $('#friends').sync2();
  $('#wander').classList.toggle('on', !!car?.wander);
  $('#wander').setAttribute('aria-pressed', !!car?.wander);
};

// ---- A friend's screen ----
window.guestRender = s => {
  const root = $('#guest');
  $('#app').hidden = true;
  root.hidden = false;
  if (!root.built) {
    root.built = true;
    const list = el('div', { className: 'guestList' });
    for (const g of window.TROLL) {
      const box = el('div', { className: 'group' }, ...g.items.map(c => {
        const b = el('button', { className: 'tile' }, icon(c.icon), el('span', { textContent: c.label }));
        b.item = c;
        b.onclick = async () => {
          root.until = Date.now() + 3000;
          root.classList.add('cooling');
          setTimeout(() => root.classList.remove('cooling'), 3000);
          const r = await net.prank(c.key, c.value ?? 0);
          toast(r === 'done' ? c.done : r === 'slow' ? 'Someone else was faster. Wait a moment.' : r === 'closed' ? 'They turned trolling off.' : 'That one is not possible right now.');
        };
        return b;
      }));
      box.style.setProperty('--cols', g.cols);
      list.append(el('section', {}, el('h2', { textContent: g.title }), box));
      list.lastChild.rough = !!g.rough;
    }
    root.append(el('header', {}, el('h1', { textContent: 'Troll your friend' }), el('p', { id: 'guestNote', role: 'status' })), el('div', { className: 'cool' }), list);
  }
  const why = s.link === 'lost' ? 'Connection lost. Reconnecting…' : s.link === 'nogame' ? 'They are not playing right now.' : s.link === 'paused' ? 'They paused the game.' : !s.open ? 'They have trolling turned off.' : '';
  $('#guestNote').textContent = why || 'One prank every 3 seconds. Be creative.';
  root.classList.toggle('shut', !!why);
  root.querySelectorAll('section').forEach(x => { if (x.rough) x.hidden = !s.rough; });
  root.querySelectorAll('.tile').forEach(b => (b.disabled = !!why || (b.item.car && !s.driving) || (b.item.foot && s.driving)));
};
