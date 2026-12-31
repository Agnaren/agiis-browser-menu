// The connection to CarLink.exe. mock.js offers the same functions for the design preview.
window.CarLinkTransport = (() => {
  // Same numbers as shared/protocol.h
  const OPS = { door: 1, window: 2, lock: 3, engine: 4, lights: 5, highbeam: 6, interior: 7, show: 8, autoLock: 9, keepEngine: 10, autoLights: 11, cheats: 12,
    signal: 13, radio: 14, paint: 15, limit: 16, repair: 17, clean: 18, find: 19, god: 20, autoRepair: 21, invisible: 22, noPolice: 23, autodrive: 24, power: 25,
    grip: 26, boost: 27, jump: 28, flip: 29, stop: 30, bring: 31, explode: 32, clearWanted: 33, cheatsReset: 34, parts: 35, part: 36, partStock: 37, partsStock: 38, take: 41, roof: 43, gear: 44, anchor: 45, siren: 46,
    stat: 47, statBack: 48, bond: 49, money: 50, give: 51, story: 52, mission: 53, armClear: 54, saveCopy: 55, saveRestore: 56, saveCancel: 57 };
  const SIGNALS = ['off', 'left', 'right', 'hazard'];
  const away = location.protocol === 'https:';
  const store = { get: () => { try { return localStorage.getItem('carlink-key'); } catch { return null; } },
    set: k => { try { k ? localStorage.setItem('carlink-key', k) : localStorage.removeItem('carlink-key'); } catch { /* private mode: pair again next time */ } } };
  let key = store.get(), onChange = () => {}, onUnpaired = () => {}, last = { car: null, stations: [], cheats: false, away: 0, address: '' }, wake = () => {};

  const setKey = k => { key = k; store.set(k); wake(); };
  const post = (path, body = '', wait = 6000) => fetch(path, { method: 'POST', body, headers: key ? { Authorization: 'Bearer ' + key } : {}, signal: AbortSignal.timeout(wait) });
  const lost = () => onChange({ ...last, link: 'lost', car: null });
  let guestCode = /^#guest=([0-9a-f]{32})$/.exec(location.hash)?.[1];
  // A friend's link: tried when this device has no key of its own, or an old one.
  async function join() {
    const code = guestCode;
    guestCode = null;
    try { const r = await post('/api/guest', code), text = await r.text(); r.ok ? setKey(text) : unpaired(text); }
    catch { unpaired('No connection. Open the link again.'); }
  }
  function unpaired(text) { setKey(null); onUnpaired(text); }

  // Reads one stream of states until it ends. The PC sends something every two seconds.
  async function listen() {
    const stop = new AbortController();
    let timer;
    const alive = () => { clearTimeout(timer); timer = setTimeout(() => stop.abort(), 6000); };
    try {
      alive();
      const used = key;
      const r = await fetch('/api/state', { headers: { Authorization: 'Bearer ' + used }, signal: stop.signal });
      if (r.status === 401) { if (used === key) guestCode ? await join() : unpaired(last.guest ? 'This friend link has ended. Ask for a new one.' : 'This phone is not paired any more.'); return; }
      if (!r.ok) return;
      const reader = r.body.getReader(), text = new TextDecoder();
      for (let rest = ''; ;) {
        const { done, value } = await reader.read();
        if (done) return;
        alive();
        const lines = (rest + text.decode(value, { stream: true })).split('\n');
        rest = lines.pop();
        const line = lines.filter(Boolean).pop();  // only the newest matters
        if (line) onChange(last = JSON.parse(line));
      }
    } finally { clearTimeout(timer); stop.abort(); }
  }

  async function run() {
    const pin = /^#pin=(\d{6})$/.exec(location.hash);  // the QR code in the Agii’s Browser Menu window
    const ticket = /^#link=([0-9a-f]{32})$/.exec(location.hash);
    if (location.hash) history.replaceState(null, '', location.pathname);
    if (guestCode && !key) await join();
    else if (ticket && away) {
      try {
        const r = await post('/api/ticket', ticket[1]);
        if (r.ok) setKey(await r.text()); else if (!key) onUnpaired(await r.text());
      } catch { onUnpaired('No connection. Open the link again.'); }
    } else if (!key) onUnpaired('', pin?.[1]);
    for (;;) {
      if (!key) await new Promise(r => (wake = r));
      try { await listen(); } catch { /* no network, or it stopped: try again */ }
      if (key) { lost(); await new Promise(r => setTimeout(r, 1000)); }
    }
  }

  return {
    away,
    connect(cb, noKey) { onChange = cb; onUnpaired = noKey; run(); },
    paired: () => !!key,
    // Resolves '' when paired, else with what went wrong.
    async pair(pin) {
      try {
        const r = await post('/api/pair', pin), text = await r.text();
        if (r.ok) setKey(text);
        return r.ok ? '' : text;
      } catch { return "Your PC didn't answer. Is Agii’s Browser Menu open there?"; }
    },
    async unpair() { try { await post('/api/unpair'); } catch { /* the PC is off: this phone still forgets its key */ } unpaired(''); },
    async nameStation(i, name) { try { return (await post('/api/station', `${i} ${name}`)).ok; } catch { return false; } },
    // The parts of the car, or null when the PC has none yet.
    async garage() { try { const r = await fetch('/api/garage', { headers: { Authorization: 'Bearer ' + key }, signal: AbortSignal.timeout(8000) }); return r.ok ? await r.json() : null; } catch { return null; } },
    // The saved cars, or null. car() runs one command on them: see bridge/src/cars.h.
    async cars() { try { const r = await fetch('/api/cars', { headers: { Authorization: 'Bearer ' + key }, signal: AbortSignal.timeout(8000) }); return r.ok ? await r.json() : null; } catch { return null; } },
    async car(body) { try { const r = await post('/api/cars', body, 16000); return { status: r.status, text: await r.text() }; } catch { return { status: 0, text: '' }; } },
    // Every car the game has, by name.
    async models() { try { const r = await fetch('/api/models', { headers: { Authorization: 'Bearer ' + key }, signal: AbortSignal.timeout(8000) }); return r.ok ? await r.json() : null; } catch { return null; } },
    // 'new' gives the code for a friend link, 'remove' ends them all. null when it failed.
    async guests(what) { try { const r = await post('/api/guests', what); return r.ok ? await r.text() : null; } catch { return null; } },
    async prank(key, value) {
      try {
        const r = await post('/api/do', `${key} ${value}`, 10000);
        return r.status === 429 ? 'slow' : r.status === 403 ? 'closed' : r.ok ? await r.text() : 'refused';
      } catch { return 'refused'; }
    },
    // The secret for the internet address, or null.
    async link() { try { const r = await post('/api/link'); return r.ok ? await r.text() : null; } catch { return null; } },
    // Resolves true when the game did it, false when it refused, 'later' when the game is paused. Never resolves if there is no answer.
    async send({ cmd, index = 0, ...a }) {
      const value = cmd === 'signal' ? SIGNALS.indexOf(a.mode) : cmd === 'paint' ? parseInt(a.value.slice(1), 16)
        : Number(a.on ?? a.open ?? a.down ?? a.value ?? a.station ?? 0);
      try {
        const r = cmd === 'do' ? await post('/api/do', `${a.key} ${a.value}`, 10000) : await post('/api/command', `${OPS[cmd]} ${index} ${value}`, OPS[cmd] >= OPS.saveCopy ? 20000 : OPS[cmd] >= OPS.give ? 10000 : 6000);
        if (r.status === 202) return 'later';
        if (r.ok) return await r.text() === 'done';
        if (r.status === 400 || r.status === 409) return false;
      } catch { /* same as no answer */ }
      return new Promise(() => {});
    },
  };
})();
