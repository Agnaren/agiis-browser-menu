const $ = s => document.querySelector(s), $$ = s => [...document.querySelectorAll(s)];
const net = window.CarLinkTransport;
const PARTS = ['Front left door', 'Front right door', 'Rear left door', 'Rear right door', 'Hood', 'Trunk'];
const pending = new Map(), later = new Set();  // later: pressed while the game was paused
const LATER = 'The game is paused. This happens when you go back to it.';
let car = null, stations = [], link = 'connecting', cheats = false, awayPort = 0, address = '', tab = 'car', toastTimer, around = [], savedStamp = 0, garageView = 'car', stars = 0, guestCount = 0, homePlace = '';

const prefs = { mark:'script', unit: 'km/h', theme: 'pink', glow: true, big: false, vibrate: true, health: true, fuel: true, wanted: true, home: 'dash', scenery: true, motion: true };
try { Object.assign(prefs, JSON.parse(localStorage.getItem('carlink') || '{}')); } catch { /* damaged or blocked storage: use the defaults */ }
function setPref(k, v) {
  prefs[k] = v;
  try { localStorage.setItem('carlink', JSON.stringify(prefs)); } catch { /* private mode: not remembered */ }
  render();
}

function el(tag, props = {}, ...kids) {
  const e = document.createElement(tag);
  for (const [k, v] of Object.entries(props)) k in e ? (e[k] = v) : e.setAttribute(k, v);
  e.append(...kids.filter(k => k != null));
  return e;
}
function icon(name) {
  const box = el('i');
  box.innerHTML = `<svg aria-hidden="true"><use href="#i-${name}"/></svg>`;
  return box.firstChild;
}

function toast(text) {
  $('#toast').textContent = text;
  $('#toast').classList.add('show');
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => $('#toast').classList.remove('show'), 2400);
}

// A control waits for the game to confirm. It never pretends that a tap worked.
async function send(key, msg, doneText, wait = 2500) {
  if ((!car && !['cheats', 'cheatsReset', 'do', 'stat', 'statBack', 'bond', 'money', 'give', 'story', 'mission', 'armClear', 'saveCopy', 'saveRestore', 'saveCancel'].includes(msg.cmd)) || pending.has(key)) return false;
  if (prefs.vibrate) navigator.vibrate?.(12);
  const token = {};
  pending.set(key, token);
  render();
  const timeout = new Promise(r => setTimeout(r, wait, 'timeout'));
  const result = await Promise.race([net.send(msg), timeout]);
  if (pending.get(key) !== token) return false;
  pending.delete(key);
  render();
  if (result === 'later') later.add(key), toast(LATER), render();
  else if (result === 'timeout') toast("The game didn't answer. Try again.");
  else if (result === false) toast("The game didn't allow that right now.");
  else if (doneText) toast(doneText);
  return result === true || result === 'later';
}

const SIGNALS = ['left', 'right', 'hazard'];
const isOn = k => !!car && (SIGNALS.includes(k) ? car.signal === k : k.startsWith('window') ? car.windows[+k.slice(6)] : k === 'roof' || k === 'gear' ? car[k] === 'down' : car[k] === true);
function tap(k) {
  if (!car) return;
  const on = !isOn(k);
  if (k.startsWith('window')) return send(k, { cmd: 'window', index: +k.slice(6), down: on });
  if (SIGNALS.includes(k)) return send(k, { cmd: 'signal', mode: on ? k : 'off' });
  send(k, { cmd: k, on });
}
const absentRear = i => car?.twoDoor && (i===2||i===3);
const door = i => car && !absentRear(i) && send('door' + i, { cmd: 'door', index: i, open: !car.doors[i] });
// Shared protocol RADIO_ON = 41, RADIO_TUNE = 42. Preserve exterior tuning.
const tune = i => car && stations.length && send('radio', { cmd: 'radio', index: car.inside ? 42 : 0, station: (i + stations.length) % stations.length });
const mph = v => Math.round(v * (prefs.unit === 'mph' ? 0.621371 : 1));
const FORMAT = { times: v => (v === 1 ? 'Normal' : v + 'x'), percent: v => (v === 100 ? 'Normal' : v + '%'), speed: v => (v ? `${mph(v)} ${prefs.unit}` : 'No limit') };

const LOCAL = {
  openAll() { car?.doors.forEach((o, i) => o || door(i)); },
  closeAll() { car?.doors.forEach((o, i) => o && door(i)); car?.windows.forEach((d, i) => d && !absentRear(i) && tap('window' + i)); },
  reset() { cheats ? send('cheatsReset', { cmd: 'cheatsReset' }, 'Everything is back to normal') : toast('Nothing to turn off: cheats are off.'); },
  unpair() { net.unpair(); },
  fullDisplay(){ $('#fullKey').click(); },
};

const BUILD = {
  about() { return el('p', { className: 'soft', textContent: 'Agii’s Browser Menu · ViceLink 1.0.1' }); },
  tile(c) {
    const b = el('button', { className: 'tile' + (c.amber ? ' amber' : '') + (c.wide ? ' wide' : '') }, icon(c.icon), el('span', { textContent: c.label }));
    b.dataset.key = c.key;
    if (c.full) b.classList.add('full');
    let armed;
    b.onclick = () => {
      if (!c.once) return tap(c.key);
      if (c.confirm && !armed) {
        b.lastChild.textContent = 'Tap again';
        b.classList.add('armed');
        armed = setTimeout(disarm, 3000);
        return;
      }
      if (armed) disarm();
      send(c.key, { cmd: c.key }, c.done);
    };
    function disarm() { clearTimeout(armed); armed = null; b.lastChild.textContent = c.label; b.classList.remove('armed'); }
    return b;
  },
  local(c) {
    const b = el('button', { id: c.id, className: 'tile' + (c.wide ? ' wide' : ''), onclick: LOCAL[c.id] }, c.icon ? icon(c.icon) : null, el('span', { textContent: c.label }));
    return b;
  },
  window(c) {
    const b = el('button', { className: 'tile', onclick: () => tap(c.key) }, el('span', { textContent: c.label }), el('em'));
    b.dataset.key = c.key;
    return b;
  },
  switch(c) {
    const b = el('button', { className: 'switch', onclick: () => tap(c.key) }, el('span', {}, el('b', { textContent: c.label }), el('small', { textContent: c.desc })), el('i'));
    b.dataset.key = c.key;
    return b;
  },
  pref(c) {
    const b = el('button', { className: 'switch', onclick: () => setPref(c.pref, !prefs[c.pref]) }, el('span', {}, el('b', { textContent: c.label }), el('small', { textContent: c.desc })), el('i'));
    b.dataset.pref = c.pref;
    return b;
  },
  siren() {
    const box = el('div', { className: 'labeled', id: 'siren' }, el('b', { textContent: 'Siren' }), el('div', { className: 'seg' }, ...['Off', 'Lights only', 'With sound'].map((n, i) => el('button', { textContent: n, onclick: () => send('siren', { cmd: 'siren', value: i }) }))));
    return box;
  },
  cheats() {
    return el('button', { className: 'switch cheatSwitch', onclick() {
      if (link !== 'ok' && link !== 'paused') return toast('Connect to the game first.');
      send('cheats', { cmd: 'cheats', on: !cheats }, cheats ? 'Cheats are off' : 'Cheats are on');
    } }, el('span', {}, el('b', { textContent: 'Use cheats' }), el('small', { textContent: 'For your vehicle, player, world and pranks. Story mode only.' })), el('i'));
  },
  slider(c) {
    const input = el('input', { type: 'range', min: c.min, max: c.max, step: c.step, 'aria-label': c.label });
    const out = el('output');
    const wrap = el('div', { className: 'slider' }, el('b', { textContent: c.label }), out, input);
    wrap.dataset.slider = c.key;
    wrap.format = FORMAT[c.fmt];
    const paint = () => { out.textContent = wrap.format(+input.value); input.style.setProperty('--at', (input.value - c.min) / (c.max - c.min) * 100 + '%'); };
    wrap.sync = v => { if (!wrap.held && !pending.has(c.key)) input.value = v; paint(); };
    input.oninput = () => { wrap.held = true; paint(); };
    input.onchange = () => { send(c.key, { cmd: c.key, value: +input.value }); wrap.held = false; };
    return wrap;
  },
  swatches(c) {
    const box = el('div', { className: 'swatches' }), paint = hex => send(c.key, { cmd: 'paint', index: c.index, value: hex });
    box.dataset.wait = c.key;
    for (const [hex, name] of Object.entries(window.PAINTS)) {
      const b = el('button', { title: name, 'aria-label': name, onclick: () => paint(hex) });
      b.dataset.paint = hex;
      b.dataset.of = c.key;
      b.style.setProperty('--c', hex);
      box.append(b);
    }
    const any = el('input', { type: 'color', value: '#ff4f9e', 'aria-label': 'Any other color' });
    any.onchange = () => paint(any.value);
    box.append(el('label', { className: 'any', title: 'Any color' }, any));
    return box;
  },
  seg(c) {
    const box = el('div', { className: 'seg' });
    box.dataset.seg = c.pref;
    for (const [v, name] of Object.entries(c.options)) {
      const b = el('button', { textContent: name, onclick: () => setPref(c.pref, v) });
      b.dataset.v = v;
      box.append(b);
    }
    return box;
  },
  radio() {
    const step = (n, i, l) => el('button', { className: 'tile', 'aria-label': l, onclick: () => car && tune(car.radio < 0 ? 0 : car.radio + n) }, icon(i));
    const name = el('input', { id: 'stationName', className: 'text', maxLength: 20, placeholder: 'Name this station', 'aria-label': 'Name of the station that is on', autocomplete: 'off', enterKeyHint: 'done' });
    name.onkeydown = e => { if (e.key === 'Enter') name.blur(); };
    name.onfocus = () => { name.station = car?.radio; };  // the one meant, even if the radio changes while typing
    name.onchange = async () => {
      const at = name.station ?? car?.radio ?? -1;
      name.station = undefined;
      const ok = at >= 0 && await net.nameStation(at, name.value.replace(/["\\\x00-\x1f\x7f]/g, '').trim());
      toast(ok ? 'Station name saved' : "The name wasn't saved. Turn the radio on and try a shorter name.");
    };
    return el('div', { className: 'radio' }, el('div', { className: 'tuner' }, step(-1, 'left', 'Previous station'),
      el('div', {}, el('b', { id: 'station' })), step(1, 'right', 'Next station')), name, el('div', { id: 'stations' }));
  },
  // Three faces: the PC has it off, a link can be made, or this phone is using it now.
  away() {
    const text = el('p'), input = el('input', { className: 'text', placeholder: 'Public address, like 203.0.113.7', autocapitalize: 'off', autocomplete: 'off', spellcheck: false, 'aria-label': 'Public address of your home', value: prefs.address || '' });
    const make = el('button', { className: 'tile wide' }, el('span', { textContent: 'Make a link' }));
    const open = el('a', { className: 'tile wide', rel: 'noreferrer', hidden: true }, el('span', { textContent: 'Open it away from home' }));
    const box = el('div', { className: 'away' }, text, input, make, open);
    make.onclick = async () => {
      const host = input.value.trim().replace(/^https?:\/\//, '').replace(/[:/].*$/, '');
      if (!/^[a-z0-9](?:[a-z0-9.-]*[a-z0-9])?$/i.test(host)) { toast('Enter the public address of your home first.'); return input.focus(); }
      input.value = host;
      setPref('address', host);
      const secret = await net.link();
      if (!secret) return toast("The PC didn't make a link. Is internet access on there?");
      open.href = `https://${host}:${awayPort}/#link=${secret}`;
      open.hidden = false;
      box.made = true;
      render();
    };
    box.sync = () => {
      const on = !net.away && awayPort > 0;
      if (!on) box.made = false;
      input.hidden = make.hidden = !on;
      if (!input.value && address && document.activeElement !== input) input.value = address;
      open.hidden = !box.made;
      text.textContent = net.away ? 'You are using it now. The connection is encrypted.'
        : !on ? 'Off. To use it outside your home, press I in the Agii’s Browser Menu window on your PC. You also need to forward a port in your router.'
        : box.made ? 'On this phone, turn off Wi-Fi, then tap the button. On a laptop, copy the link and open it when you are away. The link works once, for 10 minutes. Your browser will warn that the certificate is not known: that is expected, because your own PC made it. Then save the page.'
        : 'On. This is your home\'s public address. You can also scan the QR code in the Agii’s Browser Menu window: press P there for a new one.';
    };
    return box;
  },
  // Customizing. The PC lists the parts when this page opens; one part is fitted at a time, as the game needs a moment for each.
  garage() {
    const box = el('div', { className: 'garage' });
    let list = null, group = 'Performance', open = null, find = '', busy = '', failed = '', drawn = '';
    const slot = () => list?.slots.find(s => s.id === open);
    const nice = (p, i) => p[1] || `Option ${i + 1}`;
    const nowName = s => { if (!s.now) return 'Standard'; const i = s.parts.findIndex(p => p[0] === s.now[0]); return i < 0 ? s.now[1] || 'Its own' : label(s, i); };
    // The game gives some parts the same name: number those.
    function label(s, i) {
      const name = nice(s.parts[i], i), same = s.parts.filter((p, k) => k <= i && nice(p, k) === name).length;
      return same > 1 ? `${name} ${same}` : name;
    }
    async function refresh() { const l = await net.garage(); if (l && l.car === car?.id) list = l; return !!l; }
    async function load() {
      const id = car.id;
      busy = 'Reading the parts of your car…';
      await refresh();  // the mod reads them by itself soon after you get in
      busy = '';
      if (car?.id !== id || list) return render();
      busy = 'Reading the parts of your car…'; failed = ''; box.sync();
      const ok = await send('parts', { cmd: 'parts' }, '', 7000) && await refresh();
      busy = '';
      if (car?.id === id && !list) box.paused = link === 'paused', box.car = id, failed = box.paused ? 'Go back to the game for a few seconds. The parts of this car load there by themselves.' : "This car's parts can't be read.";
      render();
    }
    async function fit(msg, text) {
      if (busy) return;
      if (await send('part', msg, text)) await refresh();
      render();
    }
    // Several parts, one after the other. Stops when the car is gone.
    async function many(name, wanted) {
      if (busy) return;
      wanted = wanted.filter(w => w.slot.now?.[0] !== w.part[0]);
      if (!wanted.length) return toast(`${name}: nothing to change on this car.`);
      const id = car.id;
      let done = 0, waits = false;
      for (const [i, w] of wanted.entries()) {
        if (car?.id !== id || (link !== 'ok' && link !== 'paused')) break;
        busy = `${name}: part ${i + 1} of ${wanted.length}`; render();
        const wait = new Promise(r => setTimeout(r, 2500, false));
        const r = await Promise.race([net.send({ cmd: 'part', index: w.part[0], value: 1 }), wait]);
        if (r) done++;
        if (r === 'later') waits = true;
      }
      busy = '';
      if (car?.id === id) await refresh();
      render();
      toast(waits ? LATER : `${name}: ${done} of ${wanted.length} parts are on.`);
    }
    const level = p => +(/(?:stage|level|tier|armor) (\d+)/i.exec(p[1])?.[1] ?? 0);
    // Nitrous needs a button in the game, and weight, drivetrain and pro builds change the whole car.
    const upgrade = () => many('Full upgrade', list.slots.filter(s => s.group === 'Performance' && !['Nitrous / Boost', 'Weight', 'Drivetrain', 'Pro Builds'].includes(s.name) && s.parts.length)
      .map(slot => ({ slot, part: slot.parts.reduce((a, b) => (level(b) >= level(a) ? b : a)) })));
    const random = () => many('Random look', list.slots.filter(s => (['Body', 'Lights'].includes(s.group) || ['Rims', 'Tires', 'Livery / Wrap', 'Livery Layer 2'].includes(s.name)))
      .map(slot => ({ slot, from: slot.parts.filter(p => !/bash bar|bull bar/i.test(p[1])) })).filter(x => x.from.length > 1)
      .map(({ slot, from }) => ({ slot, part: from[Math.floor(Math.random() * from.length)] })));
    const button = (icn, text, onclick, cls = '') => el('button', { className: 'tile ' + cls, onclick }, icn ? icon(icn) : null, el('span', { textContent: text }));

    function overview() {
      const groups = [...new Set(list.slots.map(s => s.group))];
      if (!groups.includes(group)) group = groups[0];
      const chips = el('div', { className: 'chips' }, ...groups.map(g => {
        const b = el('button', { textContent: g, onclick: () => { group = g; box.sync(); } });
        b.classList.toggle('on', g === group); b.setAttribute('aria-pressed', g === group);
        return b;
      }));
      const top = el('div', { className: 'group' }, button('bolt', 'Full upgrade', upgrade), button('show', 'Random look', random), button('flip', 'Back to original', () => fit({ cmd: 'partsStock' }, 'Your car is back to how it was')));
      top.style.setProperty('--cols', 3);
      const rows = list.slots.filter(s => s.group === group).map(s => el('button', { className: 'slot', onclick: () => { open = s.id; find = ''; box.sync(); box.scrollIntoView({ block: 'start' }); } },
        el('span', {}, el('b', { textContent: s.name }), el('small', { textContent: nowName(s) })), el('em', { textContent: s.parts.length })));
      return [top, chips, ...rows];
    }
    function parts(s) {
      const grid = el('div', { className: 'group' }), search = el('input', { className: 'text', type: 'search', placeholder: `Search ${s.parts.length} parts`, 'aria-label': 'Search parts', value: find });
      grid.style.setProperty('--cols', 2);
      const fill = () => {
        const words = find.toLowerCase().split(/\s+/).filter(Boolean);
        const hits = s.parts.map((p, i) => [p, label(s, i)]).filter(([, n]) => words.every(w => n.toLowerCase().includes(w)));
        grid.replaceChildren(...(words.length ? [] : [button('', 'As it was', () => fit({ cmd: 'partStock', index: s.id }))]), ...hits.map(([p, n]) => {
          const on = s.now?.[0] === p[0], b = button('', n, () => on || fit({ cmd: 'part', index: p[0], value: 1 }), on ? 'on' : '');
          b.setAttribute('aria-pressed', on);
          return b;
        }));
        if (!hits.length) grid.replaceChildren(el('p', { textContent: 'No part with that name.' }));
      };
      search.oninput = () => { find = search.value; fill(); };
      fill();
      return [el('div', { className: 'crumb' }, el('button', { className: 'tile', 'aria-label': 'Back to all parts', onclick: () => { open = null; box.sync(); } }, icon('left')),
        el('div', {}, el('b', { textContent: s.name }), el('small', { textContent: nowName(s) }))), s.parts.length > 16 ? search : null, grid].filter(Boolean);
    }
    box.sync = () => {
      if (list && list.car !== car?.id) list = open = null;
      if (failed && (box.car !== car?.id || (box.paused && link === 'ok'))) failed = '';
      if (tab === 'garage' && garageView === 'car' && car && (link === 'ok' || link === 'paused') && !list && !busy && !failed) return load();
      box.classList.toggle('wait', !!busy || pending.has('part'));
      const s = slot(), now = busy || failed || (!list ? 'none' : JSON.stringify([list.stamp, list.car, group, open]));
      if (now === drawn) return;
      drawn = now;
      if (busy) return box.replaceChildren(el('p', { textContent: busy, role: 'status' }));
      if (failed) return box.replaceChildren(el('p', { textContent: failed }), button('flip', 'Try again', () => { failed = ''; box.sync(); }, 'wide'));
      box.replaceChildren(...(!list ? [] : s ? parts(s) : overview()));
      box.classList.toggle('inside', !!s);
    };
    return box;
  },
  garageView() {
    const b = el('div', { className: 'seg' });
    for (const [v, name] of Object.entries({ car: 'This car', mine: 'My cars' })) {
      const t = el('button', { textContent: name, onclick: () => { garageView = v; render(); } });
      t.dataset.view = v;
      b.append(t);
    }
    return b;
  },
  demo() {
    const box = el('div', { className: 'seg two' });
    const all = { sunset: 'City sunset', ocean: 'Beach day', storm: 'Storm', grass: 'Grassrivers', airfield: 'Airport', port: 'Port Gellhorn', harbour: 'Port at night', keys: 'Key Lento', deep: 'Underwater', silentCar: 'Radio off', damage: 'Broken hood', incar: 'In the car', coupe: 'Two doors', sedan: 'Four doors', cabrio: 'Convertible', plane: 'Plane', heli: 'Helicopter', boat: 'Boat', jetski: 'Jet ski', bike: 'Motorbike', bicycle: 'Bicycle', quad: 'Quad', train: 'Train', driving: 'Driving', reversing: 'Reversing', outside: 'Got out', nocar: 'No car', paused: 'Game paused', nogame: 'Game closed', lost: 'Lost Wi-Fi', slow: 'Slow Wi-Fi', silent: 'No answer' };
    for (const [id, name] of Object.entries(all)) {
      const b = el('button', { textContent: name, onclick() { [...box.children].forEach(x => x.classList.toggle('on', x === b)); net.demo(id); } });
      b.dataset.d = id;
      box.append(b);
    }
    box.firstChild.classList.add('on');
    return box;
  },
};

BUILD.mycars = () => window.myCars();
Object.assign(BUILD, window.PLAYER_BUILD);
const LIVE = ['car', 'lights', 'radio'];  // pages that do nothing without a vehicle
const WHEN = [];     // [element, test]: hidden for vehicles that don't have it
const FOUND = [];    // for the search: what, where, element
const SUBS = {};
for (const m of window.MAIN) {
  const n = el('button', { onclick: () => show(m.at ?? window.PAGES.find(p => p.main === m.id).id) }, icon(m.icon), m.label);
  n.dataset.tab = m.id;
  $('#nav').append(n);
}
for (const p of window.PAGES) {
  const page = el('div', { className: 'page' + (LIVE.includes(p.id) ? ' live' : ''), id: 'p-' + p.id, hidden: true });
  for (const g of p.groups) {
    const title = g.title && el('h2', { textContent: g.title });
    if (title) page.append(title);
    const kids = g.items.map(c => {
      const e = BUILD[c.type](c), name = c.label ?? (c.type === 'stars' ? 'Wanted level' : c.type === 'wander' ? 'Drive around by itself' : c.type === 'siren' ? 'Siren' : c.type === 'models' ? 'Spawn a vehicle' : c.type === 'swatches' ? g.title : '');
      if (c.when) WHEN.push([e, c.when]);
      if (name && c.type !== 'demo') FOUND.push({ name: c.key === 'lock' ? 'Lock' : name, note: c.desc ?? '', page: p, group: g, item: c, e });
      for (const n of e.names ?? []) FOUND.push({ ...n, page: p, group: g, item: c, e });
      if (c.type === 'picks' || c.type === 'fxPick') window[c.names].forEach((n, i) => FOUND.push({ name: n, note: g.title ?? '', page: p, group: g, item: c, e: e.children[i] }));
      return e;
    });
    const box = el('div', { className: 'group' + (g.small ? ' small' : '') + (g.big ? ' big' : '') }, ...kids);
    if (g.view) for (const x of [title, box]) if (x) x.dataset.in = g.view, g.view === 'car' && x.classList.add('live');
    if (g.when) for (const x of [title, box]) if (x) WHEN.push([x, g.when]);
    if (g.cols) box.style.setProperty('--cols', g.cols);
    page.append(box);
  }
  $('#panel').append(page);
  const s = SUBS[p.id] = el('button', { textContent: p.label, onclick: () => show(p.id) });
  s.dataset.sub = p.id;
  $('#subs').append(s);
  if (p.when) WHEN.push([s, p.when]);
}
// Pages that need cheats say so, with the switch right there.
$('#panel').append(el('div', { id: 'locked', className: 'page', hidden: true }, icon('lock'), el('h3', { textContent: 'This page needs cheats' }), el('p', { textContent: 'They change your game, so they are off until you want them.' }), BUILD.cheats()));

// ---- Search: every option in the app by name ----
function search(on) {
  $('#side').classList.toggle('searching', on);
  $('#find').hidden = $('#found').hidden = !on;
  $('#panel').hidden = on;
  $('#searchButton').setAttribute('aria-expanded', on);
  $('#searchButton use').setAttribute('href', on ? '#i-x' : '#i-find');
  $('#searchButton').setAttribute('aria-label', on ? 'Close search' : 'Search all options');
  if (!on) return;
  $('#find').value = '';
  found();
  $('#find').focus();
}
function found() {
  const words = $('#find').value.toLowerCase().split(/\s+/).filter(Boolean);
  const hits = !words.length ? [] : FOUND.filter(f => (!f.item.when || f.item.when(car)) && (!f.group.when || f.group.when(car)) && (!f.page.when || f.page.when(car))
    && words.every(w => `${f.name} ${f.note} ${f.group.title ?? ''} ${f.page.label}`.toLowerCase().includes(w))).sort((a, b) => words.some(w => b.name.toLowerCase().includes(w)) - words.some(w => a.name.toLowerCase().includes(w)));
  $('#found').replaceChildren(...hits.slice(0, 30).map(f => el('button', { className: 'slot', onclick() {
    search(false);
    if (f.group.view) garageView = f.group.view;
    show(f.page.id);
    if (f.page.cheat && !cheats) return;
    f.go?.();
    const e = f.go && [...f.e.querySelectorAll('.slot b')].findLast(b => b.textContent === f.name)?.closest('.slot') || f.e;
    e.scrollIntoView({ block: e === f.e && f.e.offsetHeight > 400 ? 'start' : 'center' });
    e.classList.add('here');
    setTimeout(() => e.classList.remove('here'), 1600);
  } }, el('span', {}, el('b', { textContent: f.name }), el('small', { textContent: `${window.MAIN.find(m => m.id === f.page.main).label} > ${f.page.label}` })))),
  ...(hits.length ? [] : [el('p', { className: 'soft', textContent: words.length ? 'Nothing with that name.' : 'Type what you want to do, like "roof", "jump" or "rain".' })]));
}
$('#searchButton').append(icon('find'));
$('#searchButton').onclick = () => search($('#find').hidden);
$('#find').oninput = found;
$('#find').onkeydown = e => { if (e.key === 'Escape') search(false), $('#searchButton').focus(); if (e.key === 'Enter') $('#found button')?.click(); };

const NOTES = { connecting: 'Connecting…', lost: 'Connection lost. Reconnecting…', paused: 'The game is paused. What you press happens when you go back.', nogame: 'Start the game to use Agii’s Browser Menu' };
const LINKS = { connecting: 'Connecting', lost: 'Reconnecting', nogame: 'PC found, game not running', ok: 'Connected', paused: 'Game paused' };

function render() {
  const c = car, root = document.body;
  root.className = [!c && 'off', prefs.glow && 'glow', prefs.big && 'large', 't-' + prefs.theme].filter(Boolean).join(' ');
  $('#link').className = link === 'ok' ? 'ok' : link === 'lost' ? 'bad' : '';
  $('#link span').textContent = LINKS[link];
  $('#note').textContent = NOTES[link] || (!c ? 'Get in a vehicle to start' : c.inside ? '' : 'You got out. You can still control it from here.');
  $('#carName').textContent = c ? c.name : 'No vehicle';
  const back = c?.speed < 0;
  $('#speed').textContent = c ? mph(Math.abs(c.speed)) : '–';
  $('#unit').textContent = back ? `Reverse, ${prefs.unit}` : prefs.unit;
  $('#health').textContent = c ? c.health + '%' : '–';
  $('#health').parentElement.hidden = !prefs.health;
  const flying = c && (c.kind === 'plane' || c.kind === 'heli');
  $('.fuel').hidden = !prefs.fuel || !c || (!flying && !(c.fuel >= 0));
  $('#fuel').textContent = flying ? `${prefs.unit === 'mph' ? Math.round(c.height * 3.281) + ' ft' : c.height + ' m'}` : `${c?.fuel ?? 0}%`;
  $('.fuel span').textContent = flying ? 'Height' : 'Fuel';
  for (const [id, value] of [['#health', c?.health], ['#fuel', flying ? null : c?.fuel]]) {
    const gauge = $(id).parentElement;
    gauge.classList.toggle('meter', value != null);
    gauge.classList.toggle('low', value != null && value <= 20);
    gauge.style.setProperty('--level', Math.max(0, Math.min(100, value ?? 0)) + '%');
  }
  const what = c?.kind ?? 'car';
  for (const [e, test] of WHEN) e.hidden = !test(c);
  $$('.group').forEach(g => {  // no gaps where something is hidden
    g.most ??= +g.style.getPropertyValue('--cols');
    if (g.most > 1) g.style.setProperty('--cols', Math.min(g.most, Math.max(1, [...g.children].filter(x => !x.hidden && !x.classList.contains('full')).length)));
  });
  if (window.PAGES.find(p => p.id === tab).when?.(c) === false) show('car');
  $('#wanted').hidden = !(prefs.wanted && c?.wanted);
  if (c) { $('#wanted').textContent = '★'.repeat(c.wanted); $('#wanted').setAttribute('aria-label', `Wanted level ${c.wanted}`); }

  const cls = ['v-' + what];
  if (flying && c.height > 3) cls.push('s-air');
  if (c) {
    if (c.roof === 'down') cls.push('s-roof');
    if (c.gear && c.gear !== 'down') cls.push('s-gearup');
    if (c.engine) cls.push('s-engine');
    if (c.siren) cls.push('s-siren');
    for (const k of ['twoDoor', 'lights', 'highbeam', 'interior', 'show', 'god', 'invisible', 'anchor']) if (c[k]) cls.push('s-' + k);
    if (back) cls.push('s-back');
    if (c.signal !== 'off') cls.push('s-' + c.signal);
    $('#car').style.setProperty('--paint', c.paint);
    $('#car').style.setProperty('--dirt', c.dirt * 0.5);
  }
  if($('#car').getAttribute('class')!==cls.join(' '))$('#car').setAttribute('class',cls.join(' '));
  const open = i => !!c?.doors[i], missing = i => !!c?.twoDoor && (i === 2 || i === 3);
  $$('.door').forEach(d => d.classList.toggle('open', open(+d.dataset.door)));
  $('.hood').classList.toggle('open', open(4));
  $('.trunk').classList.toggle('open', open(5));
  $$('.win').forEach(w => w.classList.toggle('down', !!c?.windows[+w.dataset.win]));
  $$('[data-hit]').forEach(h => {
    const i = +h.dataset.hit;
    if(i<2)h.setAttribute('height',c?.twoDoor?'136':'78');
    h.style.display = what !== 'car' || missing(i) ? 'none' : '';
    h.classList.toggle('wait', pending.has('door' + i));
    h.classList.toggle('later', later.has('door' + i));
    h.setAttribute('aria-pressed', open(i));
    h.setAttribute('aria-label', `${PARTS[i]}, ${open(i) ? 'open' : 'closed'}`);
  });

  $$('[data-act]').forEach(h => {
    const k = h.dataset.act, has = k === 'roof' ? what === 'car' && !!c?.roof : k === 'gear' ? !!c?.gear : what === 'boat' || what === 'jetski';
    h.style.display = has ? '' : 'none';
    h.classList.toggle('wait', pending.has(k) || c?.[k] === 'moving');
    h.classList.toggle('later', later.has(k));
    h.setAttribute('aria-pressed', isOn(k));
  });
  $$('#siren .seg button').forEach((b, i) => { const on = c?.siren === i; b.classList.toggle('on', on); b.setAttribute('aria-pressed', on); });
  $('#siren').classList.toggle('wait', pending.has('siren'));
  $('#car').setAttribute('aria-label', { car: (c?.twoDoor?'Two-door':'Four-door')+' car. Tap a door, the hood or the trunk.'+(c?.roof?' Tap the roof to open or close it.':''), plane: 'Your plane from above. Tap it to move the wheels.', heli: 'Your helicopter from above.', boat: 'Your boat from above. Tap it for the anchor.' }[what] ?? 'Your vehicle from above');
  $('[data-tab=vehicle] use').setAttribute('href', '#i-' + ({ plane: 'plane', heli: 'heli', boat: 'boat', jetski: 'boat', bike: 'bike', bicycle: 'bike', quad: 'bike' }[what] ?? 'car'));

  $$('[data-key]').forEach(b => {
    const k = b.dataset.key, on = isOn(k);
    b.classList.toggle('on', on);
    b.classList.toggle('wait', pending.has(k));
    b.classList.toggle('later', later.has(k));
    if (SIGNALS.includes(k) || k.startsWith('window') || typeof c?.[k] === 'boolean') b.setAttribute('aria-pressed', on);
    if (k.startsWith('window')) b.querySelector('em').textContent = on ? 'Down' : 'Up';
    if (k === 'roof') b.querySelector('span').textContent = c?.roof === 'moving' ? 'The roof is moving' : on ? 'Close roof' : 'Open roof';
    if (k === 'gear') b.querySelector('span').textContent = c?.gear === 'moving' ? 'The wheels are moving' : on ? 'Wheels up' : 'Wheels down';
    if (k === 'anchor') b.querySelector('span').textContent = on ? 'Raise the anchor' : 'Drop the anchor';
    if (k === 'lock') {
      b.querySelector('span').textContent = on ? 'Locked' : 'Unlocked';
      b.querySelector('use').setAttribute('href', on ? '#i-lock' : '#i-unlock');
    }
  });
  $$('[data-pref]').forEach(b => { b.classList.toggle('on', prefs[b.dataset.pref]); b.setAttribute('aria-pressed', prefs[b.dataset.pref]); });
  $$('[data-seg]').forEach(s => [...s.children].forEach(b => { const on = prefs[s.dataset.seg] === b.dataset.v; b.classList.toggle('on', on); b.setAttribute('aria-pressed', on); }));
  $$('[data-paint]').forEach(b => { const on = c?.[b.dataset.of] === b.dataset.paint; b.classList.toggle('on', on); b.setAttribute('aria-pressed', on); });
  if (c) $$('[data-slider]').forEach(s => s.sync(c[s.dataset.slider]));
  $$('[data-wait]').forEach(b => b.classList.toggle('wait', pending.has(b.dataset.wait)));
  $('.away').sync();
  $$('[data-in]').forEach(x => (x.hidden = x.dataset.in !== garageView));
  $$('[data-view]').forEach(b => { const on = b.dataset.view === garageView; b.classList.toggle('on', on); b.setAttribute('aria-pressed', on); });
  $$('.garage').forEach(g => g.sync());
  $('#closeAll').disabled = !c || ![...c.doors, ...c.windows].some(Boolean);
  $('#openAll').disabled = !c || c.doors.every((d, i) => d || missing(i));

  $$('.cheatSwitch').forEach(b => { b.classList.toggle('on', cheats); b.classList.toggle('wait', pending.has('cheats')); b.setAttribute('aria-pressed', cheats); });
  $('#reset').classList.toggle('wait', pending.has('cheatsReset'));
  place();
  window.playerRender();

  if ($('#stations').names !== stations.join('\n'))
    $('#stations').names = stations.join('\n'), $('#stations').replaceChildren(...stations.map((name, i) => el('button', { className: 'tile', textContent: name, onclick: () => tune(i) })));
  [...$('#stations').children].forEach((b, i) => { b.classList.toggle('on', c?.radio === i); b.setAttribute('aria-pressed', c?.radio === i); });
  $('#station').textContent = c ? stations[c.radio] ?? 'Radio off' : '–';
  const field = $('#stationName'), named = c && stations[c.radio];
  // The game's own stations have names. Only one that a mod added needs this.
  if (/^Station \d+$/.test(named)) field.unnamed = c.radio;
  field.hidden = !named || field.unnamed !== c.radio;
  if (document.activeElement !== field) field.value = !named || /^Station \d+$/.test(named) ? '' : named;
  $('#station').style.opacity = pending.has('radio') ? 0.4 : 1;
  vice.draw();
}

// Which page is seen, and its place in the menu.
function place() {
  const page = window.PAGES.find(p => p.id === tab), shut = !!page.cheat && !cheats;
  $$('.page').forEach(p => (p.hidden = shut ? p.id !== 'locked' : p.id !== 'p-' + tab));
  const heading = window.MAIN.find(m => m.id === page.main).label;
  if ($('#sectionName').textContent !== heading) $('#sectionName').textContent = heading;
  document.body.classList.toggle('roomy', page.main !== 'vehicle' || tab === 'garage' && garageView === 'mine');
  for (const p of window.PAGES) {
    const s = SUBS[p.id], on = p.id === tab;
    if (p.main !== page.main) s.hidden = true; else if (!p.when) s.hidden = false; else s.hidden = !p.when(car);
    s.classList.toggle('on', on);
    on ? s.setAttribute('aria-current', 'page') : s.removeAttribute('aria-current');
  }
  $$('#nav button').forEach(b => {
    const on = b.dataset.tab === page.main;
    b.classList.toggle('on', on);
    on ? b.setAttribute('aria-current', 'true') : b.removeAttribute('aria-current');
  });
}
function show(id) {
  const page = window.PAGES.find(p => p.id === id);
  tab = id;
  window.MAIN.find(m => m.id === page.main).at = id;  // the menu goes back to where you were
  if (!$('#find').hidden) search(false);
  place();
  vice.page();
  $('#panel').scrollTop = 0;
  SUBS[id].scrollIntoView({ inline: 'center', block: 'nearest' });
  if (id === 'spawn') $('#models').draw();
  if (id === 'story' && cheats) $('#story').load();
  window.playerRender();
  $$('.garage').forEach(g => g.sync());
}
$$('[data-act]').forEach(h => {
  const go = () => {
    if (!car) return;
    if (h.dataset.act === 'roof' && !car.roof) return toast("This car's roof doesn't open.");
    if (car[h.dataset.act] !== 'moving') tap(h.dataset.act);
  };
  h.setAttribute('role', 'button');
  h.setAttribute('tabindex', '0');
  h.onclick = go;
  h.onkeydown = e => { if (e.key === 'Enter' || e.key === ' ') { e.preventDefault(); go(); } };
});

$$('[data-hit]').forEach(h => {
  h.setAttribute('role', 'button');
  h.setAttribute('tabindex', '0');
  h.onclick = () => door(+h.dataset.hit);
  h.onkeydown = e => { if (e.key === 'Enter' || e.key === ' ') { e.preventDefault(); door(+h.dataset.hit); } };
});

// The road moves with the car's speed, the other way when it reverses (speed below 0).
let offset=0, previousFrame=0, rollingSpeed=0;
const lanes=$$('.dash'),reducedMotion=matchMedia('(prefers-reduced-motion:reduce)');
function roll(now){
  const elapsed=Math.min(now-previousFrame,50);
  previousFrame=now;
  if(prefs.motion && !reducedMotion.matches && link==='ok' && car?.inside){
    rollingSpeed+=((car.speed||0)-rollingSpeed)*(1-Math.exp(-elapsed/105));
    if(Math.abs(rollingSpeed)>.1){
      offset=(offset-elapsed*rollingSpeed*.006)%1400;
      for(const d of lanes)d.style.strokeDashoffset=offset;
    }
  }else rollingSpeed=0;
  requestAnimationFrame(roll);
}
requestAnimationFrame(roll);

function pairScreen(on, text = '') {
  $('#pair').classList.toggle('done', !on);
  $('#app').inert = on;
  $('#pairHint').textContent = text;
  if (!on) return;
  $('#pin').value = '';
  $('#pin').hidden = $('#pair .primary').hidden = !!net.away;
  if (net.away) $('#pairText').textContent = 'Phones can only be paired at home. Connect to your home Wi-Fi, open Agii’s Browser Menu there, and go to Settings > Away from home.';
}

$('#pair form').onsubmit = async e => {
  e.preventDefault();
  const wrong = await net.pair($('#pin').value);
  if (wrong) { $('#pairHint').textContent = wrong; return $('#pin').select(); }
  pairScreen(false);
  document.activeElement?.blur();
};

const vice = createVice();
show(['dash', 'car', 'lights', 'garage', 'radio'].includes(prefs.home) ? prefs.home : 'car');
render();
net.connect(s => {
  if (s.guest) return window.guestRender(s);
  $('#guest').hidden = true; $('#app').hidden = false;
  if (!s.car && s.link !== 'ok') pending.clear();
  window.FX = s.fx ?? {}; stars = s.stars ?? 0; guestCount = s.guests ?? 0; homePlace = s.home ?? '';
  const now = { people: s.people ?? [], bond: s.bond ?? -1, money: s.money ?? [], guns: s.guns ?? [], story: s.story ?? { state: 0, now: [], done: [], armed: [], save: -1, copies: [] }, lead: s.lead ?? 0 };
  window.LIFE = now;
  ({ car, stations, link, cheats, away: awayPort = 0, address = '', around = [], saved: savedStamp = 0 } = s);
  if (link !== 'paused') later.clear();
  vice.sample(s);
  render();
}, (text, pin) => {
  $('#guest').hidden = true; $('#app').hidden = false;
  car = null; vice.sample({}); pending.clear(); render(); pairScreen(true, text);
  if (pin) { $('#pin').value = pin; $('#pair form').requestSubmit(); }
});
