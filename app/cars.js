// Garage > My cars: Jason's and Lucia's main cars, every car the player got into, saved looks, and imported ones.
window.myCars = () => {
  const TABS = { jason: 'Jason', lucia: 'Lucia', all: 'All cars', saved: 'Saved', imported: 'Imported car settings' };
  const box = el('div', { className: 'garage cars' });
  let lib = null, at = 'jason', open = null, share = null, busy = '', drawn = '', stamp = -1, loading = false;
  const button = (icn, text, onclick, cls = '') => el('button', { className: 'tile ' + cls, onclick }, icn ? icon(icn) : null, el('span', { textContent: text }));
  const redraw = () => { drawn = ''; box.sync(); };
  const lead = () => (at === 'jason' ? 1 : at === 'lucia' ? 2 : 0);
  const whose = n => (n === 1 ? "Jason's" : n === 2 ? "Lucia's" : '');
  const here = c => !!c.number && around.includes(c.number);
  const mine = c => !!c.number && car?.id === c.number;

  async function load() {
    if (loading) return;
    loading = true;
    const want = savedStamp, l = await net.cars();
    loading = false;
    if (l) lib = l, stamp = want;
    if (open && !lib?.cars.some(c => c.id === open)) open = share = null;
    redraw();
  }
  // Runs one command, says how it went, and shows the new list.
  async function act(body, done, wait = '') {
    if (busy) return null;
    busy = wait || 'One moment…';
    redraw();
    const r = await net.car(body);
    busy = '';
    if (r.status === 202) toast(LATER);
    else if (r.status === 409 && !r.text) toast(link === 'paused' ? 'Go back to the game first.' : 'The last one is still going on. Try again in a moment.');
    else if (r.status !== 200) toast(r.text || "The game didn't answer. Try again.");
    else if (r.text === 'refused') toast("The game didn't allow that right now.");
    else if (done) toast(done);
    await load();
    return r.status === 200 && r.text !== 'refused' ? r.text || 'ok' : null;
  }
  const outside = () => (!cheats ? toast('Turn on cheats in Settings first.') : car?.inside ? toast('Get out of your car first.') : true);
  async function control(c) {
    if (mine(c)) return true;
    if (car?.inside) return toast('Get out of your car first.');
    return send('take', { cmd: 'take', index: c.number }, `You control ${c.name} now`);
  }
  async function bring(c) {
    if (outside() !== true) return;
    if (here(c)) { if (await control(c)) send('bring', { cmd: 'bring' }, `${c.name} is here`); }
    else act('spawn ' + c.id, `${c.name} is here`, 'Getting your car ready…');
  }
  async function find(c) { if (await control(c)) send('find', { cmd: 'find' }, 'It is flashing its lights'); }

  // A button that wants a second tap.
  function sure(icn, text, again, run) {
    let armed;
    const b = button(icn, text, () => {
      if (armed) { clearTimeout(armed); return run(); }
      b.lastChild.textContent = again;
      b.classList.add('armed');
      armed = setTimeout(() => { armed = null; b.lastChild.textContent = text; b.classList.remove('armed'); }, 3500);
    });
    return b;
  }
  function when(t) {
    const d = new Date(t * 1000), today = new Date().toDateString() === d.toDateString();
    return today ? 'today ' + d.toLocaleTimeString([], { hour: '2-digit', minute: '2-digit' }) : d.toLocaleDateString([], { day: 'numeric', month: 'short' });
  }
  const about = c => [c.name === c.car ? '' : c.car, `${c.parts} parts`, when(c.when)].filter(Boolean).join(' · ');
  function row(c) {
    const dot = el('i', { className: 'dot' });
    if (c.paint) dot.style.background = c.paint;
    return el('button', { className: 'slot', onclick: () => { open = c.id; share = null; redraw(); } }, dot,
      el('span', {}, el('b', { textContent: c.name }), el('small', { textContent: about(c) })),
      mine(c) || here(c) ? el('em', { textContent: mine(c) ? 'Yours now' : 'Nearby' }) : lib.main.includes(c.id) ? el('em', { textContent: 'Main' }) : null);
  }
  const grid = (cols, ...kids) => { const g = el('div', { className: 'group' }, ...kids); g.style.setProperty('--cols', cols); return g; };

  function actions(c) {
    const main = [1, 2].map(n => {
      const is = lib.main[n - 1] === c.id;
      return button('star', is ? `${whose(n)} main car` : `Make ${whose(n)} main`, () => act(`main ${n} ${is ? 0 : c.id}`, is ? 'Not the main car any more' : `This is ${whose(n)} main car now`), is ? 'on' : '');
    });
    const other = car && car.name !== c.car;
    return [
      grid(2, button('pin', here(c) ? 'Bring it here' : 'Call this car', () => bring(c)),
        here(c) && !mine(c) ? button('car', 'Control it', () => control(c)) : button('find', 'Find it', () => (here(c) ? find(c) : toast("This car isn't in the world now. Call it first.")))),
      car ? grid(2, button('wrench', 'Put this look on my car', () => act('look ' + c.id, other ? 'The parts that fit are on' : 'Your car has this look now', 'Putting the parts on…')),
        other ? null : button('flip', 'Save my car over this', () => act('update ' + c.id, 'Saved'))) : null,
      other ? el('p', { textContent: `This look is for a ${c.car}. On your ${car.name}, only the parts that fit go on.` }) : null,
      grid(2, ...main),
      grid(2, button('open', 'Share', async () => { const r = await net.car('export ' + c.id); if (r.status === 200) share = r.text, redraw(); else toast("That didn't work. Try again."); }),
        sure('close', 'Delete', 'Tap again to delete', () => { open = null; act('delete ' + c.id, 'Deleted'); })),
    ].filter(Boolean);
  }
  function shared(c) {
    const code = el('textarea', { className: 'text code', readOnly: true, value: share, rows: 5, 'aria-label': 'Code of this car', onfocus: e => e.target.select() });
    const copy = async () => {
      try { await navigator.clipboard.writeText(share); }
      catch { code.focus(); code.select(); if (!document.execCommand('copy')) return toast('Select the code and copy it.'); }  // no clipboard without https
      toast('Copied. Send it to a friend.');
    };
    const file = () => {
      const a = el('a', { href: URL.createObjectURL(new Blob([share], { type: 'text/plain' })), download: (c.name.replace(/[^\p{L}\p{N} _-]/gu, '').trim() || 'car') + '.carlink.txt' });
      document.body.append(a); a.click(); a.remove();
      setTimeout(() => URL.revokeObjectURL(a.href), 10000);
    };
    return [el('p', { textContent: 'Your friend opens Garage > My cars > Imported car settings and pastes this code, or chooses the file.' }), code, grid(2, button('', 'Copy the code', copy), button('', 'Save as a file', file))];
  }
  function detail(c) {
    const name = el('input', { className: 'text', maxLength: 40, value: c.name, 'aria-label': 'Name of this car', autocomplete: 'off', enterKeyHint: 'done' });
    name.onkeydown = e => { if (e.key === 'Enter') name.blur(); };
    name.onchange = () => { const n = clean(name.value); n ? act(`rename ${c.id} ${n}`, 'Name saved') : (name.value = c.name); };
    return [el('div', { className: 'crumb' }, el('button', { className: 'tile', 'aria-label': 'Back', onclick: () => { share ? (share = null) : (open = null); redraw(); } }, icon('left')),
      el('div', {}, el('b', { textContent: share ? 'Share ' + c.name : c.name }), el('small', { textContent: about(c) }))), ...(share ? shared(c) : [name, ...actions(c)])];
  }
  const clean = s => s.replace(/["\\\x00-\x1f\x7f]/g, '').trim();
  function saver(text) {
    const name = el('input', { className: 'text', maxLength: 40, placeholder: car ? `Name, like ${car.name} night` : 'Get in a car to save it', disabled: !car, 'aria-label': 'Name for the saved car', autocomplete: 'off' });
    return [name, button('open', text, () => (car ? act('save ' + clean(name.value), 'Saved') : toast('Get in a car first.')), 'wide')];
  }
  function importer() {
    const code = el('textarea', { className: 'text code', rows: 3, placeholder: 'Paste a car code here', 'aria-label': 'Car code', spellcheck: false });
    const file = el('input', { type: 'file', accept: '.txt,text/plain', hidden: true });
    const add = async text => { if (!text.trim()) return toast('Paste a code or choose a file first.'); const id = await act('import ' + text.trim(), 'Imported'); if (id) open = +id, redraw(); };
    file.onchange = async () => { const f = file.files[0]; if (!f) return; f.size > 4000 ? toast("That file isn't a car from Agii’s Browser Menu.") : add(await f.text()); };
    return [code, file, grid(2, button('', 'Import the code', () => add(code.value)), button('', 'Choose a file', () => file.click()))];
  }

  function list() {
    const chips = el('div', { className: 'chips' }, ...Object.entries(TABS).map(([id, name]) => {
      const b = el('button', { textContent: name, onclick: () => { at = id; open = null; redraw(); } });
      b.classList.toggle('on', id === at); b.setAttribute('aria-pressed', id === at);
      return b;
    }));
    const who = lead(), rows = f => lib.cars.filter(f).map(row), none = text => el('p', { textContent: text }), or = (l, text) => (l.length ? l : [none(text)]);
    if (who) {
      const c = lib.cars.find(x => x.id === lib.main[who - 1]);
      const recent = rows(x => x.who === who && x.id !== c?.id);
      const set = () => car && act('save ' + car.name, '').then(id => id && act(`main ${who} ${id}`, `This is ${whose(who)} main car now`));
      return [chips, ...(c ? [el('h2', { textContent: `${whose(who)} main car` }), row(c), ...actions(c).slice(0, 1)]
        : [none(`${whose(who)} main car isn't chosen yet. Get in the car and press the button, or open a car below.`), car ? button('star', `Make my ${car.name} ${whose(who)} main car`, set, 'wide') : null]),
        el('h2', { textContent: `Cars ${TABS[at]} drove` }), ...or(recent, `Cars you get into as ${TABS[at]} show up here.`)].filter(Boolean);
    }
    if (at === 'saved') return [chips, ...saver('Save the car I have now'), ...or(rows(x => x.kind === 's'), 'Nothing saved yet.')];
    if (at === 'imported') return [chips, ...importer(), ...or(rows(x => x.kind === 'i'), 'Cars from friends show up here.')];
    return [chips, ...or(rows(() => true), 'Every car you get into is saved here by itself.')];
  }

  box.sync = () => {
    if (tab !== 'garage' || garageView !== 'mine') return;
    if (stamp !== savedStamp && !busy) load();
    const now = JSON.stringify([busy, at, open, share, stamp, car?.id, car?.name, car?.inside, around, cheats, link]);
    if (now === drawn || (drawn && box.contains(document.activeElement) && document.activeElement.matches('input,textarea') && !busy)) return;  // don't take the keyboard away
    drawn = now;
    if (busy) return box.replaceChildren(el('p', { textContent: busy, role: 'status' }));
    if (!lib) return box.replaceChildren(el('p', { textContent: 'Reading your cars…' }));
    const c = open && lib.cars.find(x => x.id === open);
    const scroll = box.querySelector('.chips')?.scrollLeft ?? 0;
    box.replaceChildren(...(c ? detail(c) : list()));
    const chips = box.querySelector('.chips');
    if (chips) chips.scrollLeft = scroll;
  };
  return box;
};
