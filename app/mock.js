// Pretend game. The real connection will offer the same three things: connect, pair and send.
window.CarLinkTransport = (() => {
  const CHEATS = { god: false, autoRepair: false, invisible: false, power: 1, grip: 100, autodrive: false, noPolice: false };
  const CHEAT_ACTIONS = ['boost', 'jump', 'flip', 'stop', 'bring', 'explode', 'clearWanted', 'cheatsReset'];
  const car = { name: 'Pretend car', inside: true, speed: 0, health: 82, dirt: 0, engine: true, lock: false,
    doors: Array(6).fill(false), windows: Array(4).fill(false), signal: 'off', lights: false, highbeam: false, interior: false, show: false,
    radio: 0, radioPower: 2, id: 1, garage: 0, paint: '#ff4f9e', paint2: '#2b2440', limit: 0, kind: 'car', doorCount: 6, roof: '', gear: '', siren: 0, hasSiren: false, anchor: false, fuel: 64, height: 0, wander: 0, autoLock: false, keepEngine: true, autoLights: true, wanted: 3, ...CHEATS };
  const stations = ['AfroBank FM', 'Back Country Radio', 'The Chamber 106.6', 'CircoLoco Records Radio', 'Cocoteo FM', 'Dirty South Classics', 'Emotion 98.3', 'Flash FM', 'Gloriana Blues Radio', 'Honey FM', 'Kaleidoscope FM', 'Leonida Jazz Radio', 'Radio La Ola', 'Radio On-U', 'Stockyard FM', 'Symphony FM', 'The Wipe', 'VCRR', 'Vice City FM', 'V-Rock', 'WKTT', 'Worldwide FM'];
  const garage = [{"id": 321178074, "group": "Performance", "name": "Engine", "now": null, "parts": [[79658254, "Engine Upgrade Stage 3"], [100120447, "Engine Upgrade Stage 4"], [273060892, "Engine Upgrade Stage 2"], [487047212, "Engine Upgrade Stage 1"]]}, {"id": 975516570, "group": "Performance", "name": "Brakes", "now": null, "parts": [[122964459, "Brakes (extra 1)"], [237134004, "Brake Preset 9"], [412150884, "Brakes (extra 2)"]]}, {"id": 1704829083, "group": "Body", "name": "Hood", "now": null, "parts": [[19844510, "Carbon Center Hood"], [32047149, "Ridged Hood"], [65931296, "Vented Hood"], [66805256, "Custom Hood"], [99145735, "Race Hood"], [143794548, "Street Hood"], [157191724, "Performance Hood"], [168594977, "Stripped Hood"]]}, {"id": 3886330357, "group": "Body", "name": "Front Bumper", "now": null, "parts": [[50072155, "Damaged Front Bumper 1"], [85683412, "Damaged Front Bumper 3"], [91420089, "Front Bumper Offr 13"], [172854813, "Front Bumper Derby 1"], [268179917, "Damaged Front Bumper 2"], [387119881, "Front Bumper Offr 5"], [447126792, "Front Bumper Offr 4"], [457792055, "Front Bumper 11"]]}, {"id": 2370370867, "group": "Body", "name": "Rear Bumper", "now": null, "parts": [[17722327, "Damaged Rear Bumper 2"], [18571229, "Damaged Rear Bumper 1"], [74696434, "Damaged Rear Bumper 3"], [129596700, "Stock Rear Bumper"], [287871227, "Rear Bumper Offr 8"], [640596743, "Rear Bumper Offr 9"], [675226970, "Rear Bumper 3"], [987391070, "Rear Bumper Offr 7"]]}, {"id": 2699275135, "group": "Body", "name": "Side Skirts", "now": null, "parts": [[11768975, "Single Curved Winged Skirts"], [14631769, "Square Winged Skirts"], [15825008, "Small Winged Skirts"], [99402972, "Race Skirts"], [121207039, "Small Skirts"], [143943499, "Large Profile Skirts"], [145391025, "Curved Dual Winged Skirts"], [154169531, "Front Winged Skirts"]]}, {"id": 2153615120, "group": "Wraps", "name": "Livery / Wrap", "now": null, "parts": [[15937149, "Livery 213"], [32848258, "Livery 38"], [41446598, "Livery 52"], [50465352, "Factory Paints Livery 7"], [53570318, "Livery 47"], [67072657, "Livery Layer 2 12"], [72120638, "Retro Stripes Gray Blue"], [93505310, "Retro Stripes Brown"]]}, {"id": 1964219606, "group": "Interior", "name": "Window Tint (Front)", "now": null, "parts": [[29137970, "Factory Window Tint 25"], [29327063, "Window Tint 2 5"], [137216312, "Window Tint R Window 2"], [265691491, "Window Tint 1 15"]]}];
  const shelf = { main: [2, 0], cars: [
    { id: 1, kind: 'a', who: 1, when: Date.now() / 1000 | 0, model: 'a1', car: 'Pretend car', name: 'Pretend car', paint: '#ff4f9e', parts: 31, number: 1 },
    { id: 2, kind: 's', who: 1, when: 1798400000, model: 'a2', car: 'Buffalo', name: 'Night Buffalo', paint: '#25cfd6', parts: 44, number: 7 },
    { id: 3, kind: 'i', who: 0, when: 1798300000, model: 'a3', car: 'Dominator', name: "Sam's Dominator", paint: '#ffc93d', parts: 38, number: 0 }] };
  const NORMAL = { pGod: 0, pStand: 0, pJump: 0, pRun: 100, pUnseen: 0, pNeverWanted: 0, pIgnored: 0, pStamina: 0, pAmmo: 0, pRegen: 1, pFreeze: 0, wWeather: 0, wClock: 0, wSpeed: 100, wGravity: 0, wTraffic: 100, wPeople: 100,
    wNoCops: 0, wPanic: 0, wNight: 0, wWaves: 100, fField: 0, fClumsy: 0, fQuake: 0, fShake: 0, fPull: 0, guests: 0, guestsRough: 0, pFly: 0, pWater: 0, pGun: 0, pBelt: 0, pFocus: 0, pKeepStars: 0, wThermal: 0, wWind: 0, wNoTrains: 0, wNoBoats: 0, wStill: 0, wRiot: 0, wMeteors: 0, wTornado: 0, cFuel: 0, cTop: 0, cFly: 0 };
  const KINDS = { coupe:['car','Coquette'], sedan:['car','Sultan'], cabrio: ['car', 'Pretend convertible'], plane: ['plane', 'Pretend plane'], heli: ['heli', 'Pretend helicopter'], boat: ['boat', 'Pretend boat'], jetski: ['jetski', 'Pretend jet ski'], bike: ['bike', 'Pretend motorbike'], bicycle: ['bicycle', 'Pretend bicycle'], quad: ['quad', 'Pretend quad'], train: ['train', 'Pretend train'] };
  const part = (k, to) => { car[k] = 'moving'; setTimeout(() => { car[k] = to; emit(); }, 1500); };
  const fx = { ...NORMAL }, guest = location.hash === '#guest';  // #guest: a friend's screen
  let saved = 1, nextId = 4;
  const life = { people: [[1, 2, 0, 1, 110, 120, 60, 1, 0, 0], [2, 1, 1, 0, 120, 110, 80, 0, 0, 0]], bond: 45, money: [18250, 4000, -1, 0], guns: [0, 2, 9, 14, 40, 63],
    story: { state: 0, now: [], done: [], armed: [], save: -1, copied: false, copies: [] } }, before = {};
  let scene = 'incar', onChange, t = 0, cheats = false;

  let environment={zone:0,hour:18,minute:42,weather:1,wind:13,hp:94};
  const emit = () => onChange(guest ? { guest: true, link: 'ok', open: true, rough: true, driving: false } : {
    environment, fx: { ...fx }, stars: car.wanted, guests: 2, home: '192.168.1.20:8765', away: 8775, address: '203.0.113.7',
    link: scene === 'lost' ? 'lost' : scene === 'nogame' ? 'nogame' : scene === 'paused' ? 'paused' : 'ok', cheats, saved, lead: 1, ...structuredClone(life), around: [1, 7],
    car: ['nocar', 'nogame', 'lost'].includes(scene) ? null : {...structuredClone(car), sample: Math.round(performance.now())}, stations });

  // Returns false when the game refuses, as the real mod must.
  function apply({ cmd, ...a }) {
    if ((cmd in CHEATS || CHEAT_ACTIONS.includes(cmd)) && !cheats) return false;
    if (cmd === 'do') { if (!cheats) return false; if (a.key in fx) fx[a.key] = a.value; else if (a.key === 'aStars') car.wanted = a.value; else if (a.key === 'aWander') car.wander = a.value; else if (a.key === 'aRefuel') car.fuel = 100; return true; }
    if (['stat', 'statBack', 'bond', 'money', 'give', 'mission', 'armClear'].includes(cmd) && !cheats) return false;
    const s = life.story;
    if (cmd === 'stat') { const w = a.index >> 4, p = life.people[w]; before[w] ??= [...p]; p[a.index & 15] = a.value; p[9] = 1; return true; }
    if (cmd === 'statBack') { if (!before[a.index]) return false; life.people[a.index] = before[a.index]; delete before[a.index]; return true; }
    if (cmd === 'bond') { life.bond = a.value; return true; }
    if (cmd === 'money') { if (life.money[a.index] < 0 || life.money[a.index] + a.value < 0) return false; life.money[a.index] += a.value; return true; }
    if (cmd === 'give') { life.guns.push(a.index); return true; }
    if (cmd === 'story') { if (!s.state) Object.assign(s, { state: 1, now: [22, 28], done: [0, 1, 2, 5, 6], save: 0, copies: [[20261228, 214503], [20261227, 90210]] }); return true; }
    if (cmd === 'saveCopy') { s.copied = true; s.copies.unshift([20261229, 101500]); return true; }
    if (cmd === 'saveRestore') { s.save = 2; return true; }
    if (cmd === 'saveCancel') { s.save = 0; return true; }
    if (cmd === 'armClear') { s.armed = []; return true; }
    if (cmd === 'mission') { if (!s.copied) return false; if (a.value === 1) s.armed.push(a.index); else s.now = s.now.filter(i => i !== a.index), a.value || s.done.push(a.index); return true; }
    if (cmd === 'cheats') { cheats = a.on; if (!cheats) Object.assign(car, CHEATS), Object.assign(fx, NORMAL); }
    else if (cmd === 'roof' || cmd === 'gear') { if (!car[cmd]) return false; part(cmd, a.on ? 'down' : 'up'); }
    else if (cmd === 'door') car.doors[a.index] = a.open;
    else if (cmd === 'window') car.windows[a.index] = a.down;
    else if (cmd === 'signal') car.signal = a.mode;
    else if (cmd === 'radio') { car.radioPower=2; if(a.index!==41) car.radio=a.station; }
    else if (cmd === 'paint') car[a.index ? 'paint2' : 'paint'] = a.value;
    else if (cmd === 'parts') { /* always there */ }
    else if (cmd === 'part') { const s = garage.find(x => x.parts.some(p => p[0] === a.index)); s.now = s.parts.find(p => p[0] === a.index); }
    else if (cmd === 'partStock') garage.find(x => x.id === a.index).now = null;
    else if (cmd === 'partsStock') garage.forEach(x => (x.now = null));
    else if (cmd === 'repair') {car.health = 100;car.broken=0;}
    else if (cmd === 'clean') car.dirt = 0;
    else if (cmd === 'boost') car.speed = Math.min(car.speed + 90, 260);
    else if (cmd === 'stop') car.speed = 0;
    else if (cmd === 'explode') { if (car.god) return false; car.health = 0; car.engine = false; }
    else if (cmd === 'clearWanted') car.wanted = 0;
    else if (cmd === 'cheatsReset') Object.assign(car, CHEATS);
    else if (['find', 'jump', 'flip', 'bring', 'take'].includes(cmd)) { /* nothing to show in the pretend state */ }
    else if ('value' in a && cmd in car) car[cmd] = a.value;
    else if ('on' in a && cmd in car) car[cmd] = a.on;
    else return false;
    if (car.god || car.autoRepair) car.health = 100;
    return true;
  }

  setInterval(() => {
    if (!onChange) return;
    const drive = (scene === 'driving' || car.autodrive) && car.engine;
    let target = drive ? 78 + 22 * Math.sin(t += 0.06) + (car.power - 1) * 12 : 0;
    if (scene === 'reversing' && car.engine) target = -14;
    if (car.limit) target = Math.min(target, car.limit);
    const next = Math.abs(target - car.speed) < 0.5 ? target : car.speed + (target - car.speed) * 0.12;
    if (next !== car.speed || next !== 0) { car.speed = next; emit(); }
  }, 100);

  return {
    connect(cb, noKey) { onChange = cb; emit(); if (!guest) noKey('Design preview: any 6 digits work.'); },
    async pair(pin) {
      if (!/^\d{6}$/.test(pin)) return 'Wrong PIN.';
      emit();
      return '';
    },
    async nameStation(i, name) { stations[i] = name || 'Station ' + (i + 1); emit(); return true; },
    unpair() { location.reload(); },
    garage: async () => structuredClone({ car: car.id, stamp: ++car.garage, slots: garage }),
    cars: async () => structuredClone(shelf),
    async car(body) {
      const [, verb, a, b] = /^(\w+) ?(\S*) ?(.*)$/s.exec(body), c = shelf.cars.find(x => x.id === +a), id = nextId;
      if (verb === 'save') shelf.cars.unshift({ ...shelf.cars[0], id: nextId++, kind: 's', name: `${a} ${b}`.trim() || car.name, when: Date.now() / 1000 | 0 });
      else if (verb === 'import') shelf.cars.unshift({ ...shelf.cars.at(-1), id: nextId++, name: 'Imported car' });
      else if (verb === 'main') shelf.main[a - 1] = +b;
      else if (verb === 'rename') c.name = b;
      else if (verb === 'delete') shelf.cars.splice(shelf.cars.indexOf(c), 1);
      else if (verb === 'export') return { status: 200, text: 'CARLINK1 1a2b3c4d a1 16732062 1f2e3d.4c5b6a ' + c.name };
      else if (verb === 'spawn' && !cheats) return { status: 200, text: 'refused' };
      saved++; emit();
      return { status: 200, text: ['save', 'import'].includes(verb) ? String(id) : '' };
    },
    models: async () => [['Buffalo', 'car'], ['Dominator', 'car'], ['Ambulance', 'car'], ['Sentinel', 'car'], ['Airgator', 'boat'], ['Duster', 'plane'], ['Maverick', 'heli'], ['Sanchez', 'bike'], ['Outlaw', 'car']],
    guests: async () => 'a'.repeat(32), prank: async () => 'done',
    link: () => Promise.resolve('0'.repeat(32)),
    // Resolves true when the pretend game confirms, false when it refuses. Never resolves if there is no answer.
    send: msg => new Promise(done => {
      if (scene === 'silent' || scene === 'lost') return;
      if (scene === 'paused') return done('later');
      setTimeout(() => { const ok = apply(msg); emit(); done(ok); }, scene === 'slow' ? 900 : 70);
    }),
    demo(s) {
      const places={harbour:[4,2,2],sunset:[0,18,1],ocean:[1,13,2],grass:[2,9,5],airfield:[3,23,2],port:[4,19,4],keys:[5,16,2],storm:[0,22,8],deep:[1,11,1]};
      if(places[s]){
        const [zone,hour,weather]=places[s];
        environment={...environment,zone,hour,minute:s==='harbour'?16:42,weather,wind:weather===8?45:13,underwater:s==='deep'};
        emit();return;
      }
      if(s==='silentCar'||s==='damage'){car.radioPower=s==='silentCar'?1:2;car.broken=s==='damage'?16:0;emit();return;}
      if (s === 'outside' && car.inside) {
        if (car.autoLock) car.lock = true;
        if (!car.keepEngine) car.engine = false;
        if (car.autoLights) Object.assign(car, { lights: false, highbeam: false, signal: 'off' });
      }
      if (s in KINDS || s === 'incar') {
        [car.kind, car.name] = KINDS[s] ?? ['car', 'Pretend car'];
        const flies = s === 'plane' || s === 'heli';
        Object.assign(car, { roof: s === 'cabrio' ? 'up' : '', gear: s === 'plane' ? 'down' : '', height: flies ? 240 : 0, anchor: false, hasSiren: s === 'incar', doors: Array(6).fill(false), doorCount: { sedan:6, coupe:4, plane: 2, heli: 4, cabrio: 4 }[s] ?? (s === 'incar' ? 6 : 0), twoDoor: s === 'cabrio'||s==='coupe' });
        s = 'incar';
      }
      scene = s; car.inside = s !== 'outside';
      if (s === 'driving' || s === 'reversing') Object.assign(car, { engine: true });
      emit();
    },
  };
})();
