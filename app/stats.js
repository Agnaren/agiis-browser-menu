// The Stats, Weapons and Story pages. Everything here stays in the player's save, so the way back is always beside it.
window.LIFE = { people: [], bond: -1, money: [], guns: [], story: {}, lead: 0 };
(() => {
  const NAMES = ['Jason', 'Lucia'];
  const STAT = { strength: 0, cardio: 1, focus: 2, weight: 3, health: 4, stamina: 5, muscle: 6, crime: 7, lost: 8, changed: 9 };
  const LEVELS = ['1', '2', '3', '4'];
  const dollars = v => (v < 0 ? 'None yet' : '$' + v.toLocaleString('en-US'));
  const ready = () => link === 'ok' || (toast(link === 'paused' ? 'Go back to the game first.' : 'Start the game first.'), false);
  const go = (key, msg, done, wait = 6500) => ready() && send(key, msg, done, wait);
  const button = (icn, text, onclick, cls = '') => el('button', { className: 'tile wide ' + cls, onclick }, icn && icon(icn), el('span', { textContent: text }));
  // A button that wants a second tap.
  function sure(icn, text, run, again = 'Tap again to do it') {
    const b = button(icn, text, () => twice(b, { confirm: true, label: text }, run, again));
    return b;
  }

  window.PLAYER_BUILD.stats = () => {
    let who = -1;
    const at = () => (who < 0 ? Math.max(0, window.LIFE.lead - 1) : who);
    const now = k => window.LIFE.people[at()]?.[STAT[k]] ?? -1;
    const set = (k, v, done) => go(`stat${at()}${k}`, { cmd: 'stat', index: at() * 16 + STAT[k], value: v }, done);
    const syncs = [];
    const people = el('div', { className: 'seg' }, ...NAMES.map((n, i) => el('button', { textContent: n, onclick() { who = i; box.sync(); } })));
    const note = el('p', { className: 'soft' });
    function pick(k, label, names) {
      const row = el('div', { className: 'seg' }, ...names.map((n, i) => el('button', { textContent: n, onclick: () => set(k, i, `${NAMES[at()]}: ${label.toLowerCase()} is set`) })));
      const b = el('div', { className: STAT[k]<3?'labeled levelRow':'labeled' }, el('b', { textContent: label }), row);
      syncs.push(() => {
        const v = now(k);
        b.classList.toggle('wait', pending.has(`stat${at()}${k}`));
        [...row.children].forEach((x, i) => { x.classList.toggle('on', i === v); x.setAttribute('aria-pressed', i === v); x.disabled = v < 0 || link!=='ok' || applying || (STAT[k]>2 && now('weight')<0); if (names === STRENGTH) x.hidden = i === 4 && at() === 0; });
      });
      return b;
    }
    function range(label, min, max, step, value, change, text = v => v) {
      const input = el('input', { type: 'range', min, max, step, 'aria-label': label }), out = el('output');
      const b = el('div', { className: 'slider' }, el('b', { textContent: label }), out, input);
      const paint = () => { out.textContent = value() < 0 ? 'Not known' : text(+input.value); input.style.setProperty('--at', (input.value - min) / (max - min) * 100 + '%'); };
      input.oninput = () => { b.held = true; paint(); };
      input.onchange = async () => { await change(+input.value); b.held = false; paint(); };
      syncs.push(() => { if (!b.held) input.value = Math.max(min, value()); input.disabled = value() < 0 || (label!=='Relationship' && (applying || link!=='ok')); paint(); });
      return b;
    }
    const STRENGTH = [...LEVELS, 'Special'];
    const lost = el('button', { className: 'switch', onclick: () => set('lost', now('lost') === 1 ? 0 : 1) }, el('span', {}, el('b', { textContent: 'Irredeemable' }), el('small', { textContent: 'Shown instead of the criminal profile' })), el('i'));
    syncs.push(() => { const on = now('lost') === 1; lost.classList.toggle('on', on); lost.setAttribute('aria-pressed', on); lost.disabled = now('lost') < 0 || now('weight')<0; });
    const skills = ['strength','cardio','focus'];
    let applying=false;
    async function applyRanks(ranks,label){
      if(applying||skills.some(k=>now(k)<0))return;
      const w=at();
      applying=true;box.sync();
      try{
        for(let i=0;i<skills.length;i++){
          if(at()!==w || await set(skills[i],ranks[i])!==true)return;
        }
        toast(NAMES[w]+' · '+label+' confirmed');
      }finally{applying=false;box.sync();}
    }
    const profiles=el('div',{className:'trainingProfiles'});
    for(const [name,ranks] of [['Starter',[0,0,0]],['Sprinter',[1,3,2]],['Fighter',[3,2,3]]]){
      const select=button(null,name,()=>applyRanks(ranks,name));
      select.append(el('small',{textContent:ranks.map(v=>v+1).join(' · ')}));
      select.title='Strength · Cardio · Focus';
      profiles.append(select);
      syncs.push(()=>{select.disabled=applying||link!=='ok'||skills.some(k=>now(k)<0);select.setAttribute('aria-pressed',skills.every((k,i)=>now(k)===ranks[i]));});
    }
    const top=button('up','All training to level 4',()=>applyRanks([3,3,3],'Training level 4'));
    const back = sure('flip', 'Restore previous stats', () => go('statBack', { cmd: 'statBack', index: at() }, `${NAMES[at()]} is as before`));
    syncs.push(() => {
      top.disabled = applying || link!=='ok' || skills.some(k=>now(k)<0);
      back.disabled = applying || link!=='ok' || now('changed') !== 1;
      for(const b of people.children)b.disabled=applying;
    });

    const purse = el('div', { className: 'purse' }), amount = el('input', { className: 'text', inputMode: 'numeric', value: '10000', 'aria-label': 'Amount in dollars', maxLength: 10 });
    const pay = (index, sign, done) => {
      const v = Number(amount.value.replace(/[$,. ]/g, ''));
      if (!Number.isInteger(v) || v < 1 || v > 1e7) return toast('Type an amount from 1 to 10,000,000.');
      go('money', { cmd: 'money', index, value: v * sign }, done);
    };
    const pays = [button('plus', 'Add to wallet', () => pay(0, 1, 'Money added')), button('x', 'Take from wallet', () => pay(0, -1, 'Money taken')), button('plus', "Add to Jason's stash", () => pay(1, 1, 'Money added')), button('plus', 'Add to bank', () => pay(2, 1, 'Money added'))];
    syncs.push(() => {
      const m = window.LIFE.money, text = ['Wallet', 'Stash', 'Bank', 'Family savings'].map((n, i) => [n, dollars(m[i] ?? -1)]);
      if (purse.drawn !== String(text)) purse.drawn = String(text), purse.replaceChildren(...text.map(([n, v]) => el('div', {}, el('small', { textContent: n }), el('b', { textContent: v }))));
      pays.forEach((b, i) => (b.disabled = (m[[0, 0, 1, 2][i]] ?? -1) < 0));
    });
    const two = (...kids) => { const g = el('div', { className: 'group' }, ...kids); g.style.setProperty('--cols', 2); return g; };

    const box = el('div', { className: 'stack', id: 'stats' }, people, note,
      el('h2', { textContent: 'Training' }), pick('strength', 'Strength', STRENGTH), pick('cardio', 'Cardio', LEVELS), pick('focus', 'Focus', LEVELS), el('h2',{textContent:'Training presets'}),profiles,top,back,
      el('h2', { textContent: 'Body' }), pick('weight', 'Weight', ['Light', 'Medium', 'Heavy', 'Heaviest']),
      range('Muscles', 0, 100, 5, () => now('muscle'), v => set('muscle', v)), range('Max health', 50, 1000, 10, () => now('health'), v => set('health', v)), range('Max stamina', 50, 1000, 10, () => now('stamina'), v => set('stamina', v)),
      el('h2', { textContent: 'Criminal profile' }), pick('crime', 'Known as', ['Professional', 'Hardened', 'Violent', 'Psycho']), lost,
      el('h2', { textContent: 'Jason and Lucia together' }), range('Relationship', 0, 100, 5, () => window.LIFE.bond, v => go('bond', { cmd: 'bond', value: v }, 'Relationship set'), v => v + ' of 100'),
      el('h2', { textContent: 'Money' }), purse, amount, two(...pays));
    box.sync = () => {
      [...people.children].forEach((b, i) => { b.classList.toggle('on', i === at()); b.setAttribute('aria-pressed', i === at()); });
      note.textContent = link!=='ok'?'Return to story mode to edit training.':
        skills.every(k=>now(k)<0)?'No verified training data yet. Retrying automatically. Press L in ViceLink for details.':
        now('weight')<0?'Live stats · Weight and profile need the full story record.':'Training synced. Changes can be saved with your game.';
      box.classList.toggle('partial',now('weight')<0);
      syncs.forEach(f => f());
    };
    return box;
  };

  window.PLAYER_BUILD.guns = () => {
    const chips = el('div', { className: 'chips' }), list = el('div', { className: 'stack' }), note = el('p', { className: 'soft' });
    let at = 0, drawn = '';
    const EDITION = window.GUN_GROUPS.length;
    const names = [...window.GUN_GROUPS, 'Special edition'];
    chips.append(...names.map((n, i) => el('button', { textContent: n, onclick() { at = i; box.sync(); } })));
    const box = el('div', { className: 'stack', id: 'guns' }, chips, note, list);
    box.sync = () => {
      const mine = new Set(window.LIFE.guns), sign = [at, ...mine, '|', ...[...pending.keys()].filter(k => k.startsWith('gun'))].join();
      [...chips.children].forEach((b, i) => { b.classList.toggle('on', i === at); b.setAttribute('aria-pressed', i === at); });
      if (sign === drawn) return;
      drawn = sign;
      note.textContent = at === EDITION ? 'The one weapon we know of that comes with a special edition. No separate DLC weapons were found in this version of the game.'
        : at === 15 ? "Versions made for missions and other people. Some may look or work differently." : `You have ${mine.size} of ${window.GUN_LIST.length} weapons.`;
      list.replaceChildren(...window.GUN_LIST.flatMap((g, i) => (at === EDITION ? !g[4] : g[1] !== at) ? [] : [el('button', { className: 'slot' + (pending.has('gun' + i) ? ' wait' : ''), onclick: () => go('gun' + i, { cmd: 'give', index: i }, `You got it: ${g[0]}`, 9500) },
        el('span', {}, el('b', { textContent: g[0] }), el('small', { className: 'full', textContent: g[3] || g[2] })), el('em', { textContent: mine.has(i) ? 'Yours' : 'Get' }))]));
    };
    box.names = window.GUN_LIST.map((g, i) => ({ name: g[0], note: 'weapon ' + g[2], go() { at = g[1]; box.sync(); } }));
    return box;
  };

  // Missions with the same name get a number.
  const seen = {}, count = {};
  for (const [n] of window.MISSIONS) if (n) count[n] = (count[n] ?? 0) + 1;
  const TITLES = window.MISSIONS.map(([n]) => n && (count[n] > 1 ? `${n}, part ${(seen[n] = (seen[n] ?? 0) + 1)}` : n));

  window.PLAYER_BUILD.story = () => {
    const box = el('div', { className: 'stack', id: 'story' });
    let chapter = 0, open = -1, drawn = '';
    const st = () => window.LIFE.story;
    const mission = (index, value, done) => go('mission', { cmd: 'mission', index, value }, done, 8000);
    const when = ([d, t]) => { const x = String(d), y = String(t).padStart(6, '0'); return new Date(+x.slice(0, 4), x.slice(4, 6) - 1, +x.slice(6), +y.slice(0, 2), +y.slice(2, 4)).toLocaleString([], { dateStyle: 'medium', timeStyle: 'short' }); };
    function row(i, where) {
      const s = st(), isNow = s.now.includes(i), isDone = s.done.includes(i), armed = s.armed.includes(i), id = where + i, self = window.MISSIONS[i][2];
      const b = el('button', { className: 'slot', 'aria-expanded': open === id, onclick() { open = open === id ? -1 : id; box.sync(); } },
        el('span', {}, el('b', { textContent: TITLES[i] }), el('small', { textContent: `Chapter ${window.MISSIONS[i][1]}${self ? ', starts by itself' : ''}` })), el('em', { textContent: isNow ? 'On offer' : armed ? 'Will be skipped' : isDone ? 'Done' : 'Later' }));
      if (open !== id) return [b];
      if (!s.copied) return [b, el('p', { className: 'soft', textContent: 'Make a save copy at the top of this page first. Then you can skip it or jump to it.' })];
      if (s.state !== 1) return [b, el('p', { className: 'soft', textContent: 'Finish what you are doing in the game first.' })];
      const acts = [];
      if (isNow) acts.push(sure('jump', 'Skip this mission', () => mission(i, 0, `${TITLES[i]} is skipped`)));
      else if (self && !isDone && !armed) acts.push(button('clock', 'Skip it when it comes', () => mission(i, 1, 'It will be skipped when it comes')));
      acts.push(sure('pin', 'Jump the story here', () => mission(i, 2, 'The story is moving. This can take a while.'), 'Lose cash and progress?'));
      return [b, ...acts, el('p', { className: 'soft', textContent: 'A jump moves your whole story to this mission. Your cash goes to $0 and some of your older progress is lost. Only the save copy brings it back.' })];
    }
    const chips = () => el('div', { className: 'chips' }, ...[1, 2, 3, 4, 5].map(n => { const b = el('button', { textContent: 'Chapter ' + n, className: chapter === n ? 'on' : '', onclick() { chapter = chapter === n ? 0 : n; open = -1; box.sync(); } }); b.setAttribute('aria-pressed', chapter === n); return b; }));
    box.load = () => link === 'ok' && send('story', { cmd: 'story' }, '', 6500);
    box.sync = () => {
      const s = st(), waits = [...pending.keys()].filter(k => ['story', 'mission', 'save', 'back'].includes(k));
      const sign = JSON.stringify([s, waits, chapter, open]);
      if (sign === drawn || box.querySelector('.armed')) return;  // a button that waits for its second tap stays
      drawn = sign;
      const busy = waits.length > 0, scroll = $('#panel').scrollTop, kids = [];
      const say = text => el('p', { className: 'soft', textContent: text });
      kids.push(el('h2', { textContent: 'First, a save copy' }), say(s.copied ? 'You have a copy from this session, so missions are open. Make a new one whenever you have saved again.' : 'Save your game, then make a copy. Skipping missions stays locked until you have one.'),
        button('shield', waits.includes('save') ? 'Copying…' : s.copied ? 'Make a new save copy' : 'Make a save copy', () => go('save', { cmd: 'saveCopy' }, 'Your save is copied', 18000), s.copied ? '' : 'on'));
      kids.push(el('h2', { textContent: 'On offer now' }));
      if (!s.state) kids.push(say(busy ? 'Reading your story…' : 'Not read yet.'));
      else if (s.state === 4) kids.push(say("This version of the game isn't known, so the story can't be changed."));
      else {
        const offers = s.now.filter(i => TITLES[i]);
        if (s.state === 2) kids.push(say('You are on a mission, or the story is on hold. Nothing can be changed until that is over.'));
        if (s.state === 3) kids.push(say('The story is moving. Wait until it is done.'));
        kids.push(...offers.flatMap(i => row(i, 'now')));
        if (!offers.length) kids.push(say('No mission with a known name right now.'));
      }
      kids.push(button('flip', busy && waits.includes('story') ? 'Reading…' : 'Read my story again', () => go('story', { cmd: 'story' }, 'Up to date')));
      if (s.state && s.state !== 4) {
        if (s.armed.length) kids.push(button('x', `Stop skipping later (${s.armed.length})`, () => go('mission', { cmd: 'armClear' }, 'Nothing will be skipped')));
        kids.push(el('h2', { textContent: 'All missions' }), chips());
        if (chapter) kids.push(...window.MISSIONS.flatMap((m, i) => (m[0] && m[1] === chapter ? row(i, 'all') : [])));
      }
      kids.push(el('h2', { textContent: 'Go back to a save copy' }));
      if (s.save === 2 || s.save === 4) kids.push(say('A copy is put back when you start the game next time. Close the game to let it happen.'), button('x', "Don't put it back", () => go('back', { cmd: 'saveCancel' }, 'Your saves stay as they are', 18000)));
      else if (s.save === 3) kids.push(say('Restart the game once more to finish putting the copy back.'));
      else if (s.save === -1) kids.push(say(s.state ? "The save folder isn't known, so there are no copies." : 'Not read yet.'));
      else kids.push(...(s.copies.length ? s.copies.map(c => sure('clock', when(c), () => go('back', { cmd: 'saveRestore', index: c[0], value: c[1] }, 'Restart the game to go back to it', 18000), 'Go back to this one?')) : [say('No copies yet.')]));
      box.replaceChildren(...kids);
      box.classList.toggle('busy', busy);
      if (!box.closest('.page').hidden) $('#panel').scrollTop = scroll;
    };
    box.names = TITLES.map((n, i) => n && { name: n, note: 'mission story', go() { chapter = window.MISSIONS[i][1]; open = 'all' + i; box.sync(); } }).filter(Boolean);
    return box;
  };

  const pages = window.PLAYER_PAGES;
  pages.splice(1, 0, { id: 'stats', main: 'player', label: 'Stats', cheat: true, groups: [{ items: [{ type: 'stats', label: 'Stats: strength, health, relationship, money' }] }] });
  const guns = pages.find(p => p.id === 'weapons').groups, all = guns.findIndex(g => g.title === 'Get weapons');
  guns[all].title = 'Get a whole group';
  guns.splice(all + 1, 0, { title: 'Get one weapon', items: [{ type: 'guns', label: 'All weapons' }] });
  pages.splice(pages.findIndex(p => p.id === 'spawn') + 1, 0, { id: 'story', main: 'world', label: 'Story', cheat: true, groups: [{ items: [{ type: 'story', label: 'Story: skip missions, save copies' }] }] });
})();
