// Bardbarian Web: the page. The engine (WebAssembly, in worker.js) generates, renders and exports;
// this file draws the piano roll, plays the rendered audio and keeps ideas in localStorage.
'use strict';
const $ = (id) => document.getElementById(id);
const worker = new Worker('worker.js');
let nextId = 1, pending = 0;
const waiting = new Map();
worker.onmessage = (e) => {
  const w = waiting.get(e.data.id);
  waiting.delete(e.data.id);
  if (--pending === 0) setBusy(false);
  if (!w) return;
  if (e.data.error) w.reject(new Error(e.data.error)); else w.resolve(e.data);
};
function call(fn, ...args) {
  return new Promise((resolve, reject) => {
    const id = nextId++;
    waiting.set(id, { resolve, reject });
    if (pending++ === 0) setBusy(true);
    worker.postMessage({ id, fn, args });
  });
}
let busyTimer = null;
function setBusy(on) {
  clearTimeout(busyTimer);
  if (on) busyTimer = setTimeout(() => document.body.classList.add('busy'), 250);
  else document.body.classList.remove('busy');
}
function status(text, ms) {
  $('status').textContent = text || '';
  if (ms) setTimeout(() => { if ($('status').textContent === text) $('status').textContent = ''; }, ms);
}

let L = null;      // lists from the engine
let C = null;      // the current clip (JSON from the engine)

// ------------------------------------------------------------------ controls
function fill(sel, items, value) {
  sel.innerHTML = '';
  items.forEach((t, i) => sel.add(new Option(t, i)));
  if (value !== undefined) sel.value = value;
}
function fillPresets(sel, withSame) {
  sel.innerHTML = '';
  if (withSame) sel.add(new Option('Same as melody', 'Same as melody'));
  const groups = {};
  for (const [name, cat] of L.presets) {
    if (!groups[cat]) { groups[cat] = document.createElement('optgroup'); groups[cat].label = cat; sel.appendChild(groups[cat]); }
    groups[cat].appendChild(new Option(name, name));
  }
}
const lengths = [1, 2, 3, 4, 6, 8, 12, 16];

function show(clip) {
  C = clip;
  $('nameBtn').textContent = C.name;
  const sig = L.sigs[C.sig];
  const modeName = L.modes[C.mode];
  const styleName = L.styles[C.mode][C.style] || '';
  $('info').textContent = `${L.keys[C.key]} ${L.scales[C.scale]} · ${Math.round(C.bpm)} bpm · ${sig} · ${modeName}: ${styleName}`
    + (C.form ? ` · ${C.form}` : '');
  $('saga').value = C.saga;
  $('sagaDesc').textContent = C.sagaDescription || '';
  $('mode').value = C.mode;
  fill($('style'), L.styles[C.mode], C.style);
  $('styleLabel').firstChild.textContent = (C.mode === 2 || C.mode === 5) ? 'Mood' : 'Style';
  $('desc').textContent = C.description || '';
  $('section').value = C.section;
  $('sectionLabel').style.display = C.mode === 5 ? 'none' : '';
  $('lengthLabel').style.display = C.mode === 5 ? 'none' : '';
  $('length').value = lengths.includes(C.lengthBars) ? C.lengthBars : 4;
  $('density').value = Math.round(C.density * 100);
  $('range').value = Math.round(C.range * 100);
  $('rest').value = Math.round(C.rest * 100);
  $('key').value = C.key;
  $('scale').value = C.scale;
  $('bpm').value = Math.round(C.bpm);
  $('sig').value = C.sig;
  $('prog').value = C.progression;
  $('preset').value = C.preset;
  $('bassPreset').value = C.bassPreset;
  $('counterPreset').value = C.counterPreset;
  for (const [id, on] of [['melodyBtn', C.melodyOn], ['bassBtn', C.bassOn], ['counterBtn', C.counterOn], ['drumsBtn', C.drumsOn], ['loopBtn', C.loop], ['fxBtn', C.fxOn]])
    $(id).classList.toggle('on', !!on);
  $('lgBass').style.display = C.bass.length ? '' : 'none';
  $('lgCounter').style.display = C.counter.length ? '' : 'none';
  $('lgDrums').style.display = C.drums.length ? '' : 'none';
  $('undoBtn').disabled = !C.canUndo;
  $('redoBtn').disabled = !C.canRedo;
  draw();
  saveSoon();
  if (playing) restartPlayback();
}

async function act(fn, ...args) {
  try { show((await call(fn, ...args)).result); }
  catch (err) { status('Something went wrong: ' + err.message, 5000); }
}

function knobs() {
  act('setKnobs', $('density').value / 100, $('range').value / 100, $('rest').value / 100, +$('length').value);
}
function context() {
  act('setContext', +$('key').value, +$('scale').value, +$('bpm').value || C.bpm, +$('sig').value, $('prog').value);
}
function sound() {
  act('setSound', $('preset').value, $('bassPreset').value, $('counterPreset').value,
      $('fxBtn').classList.contains('on'), $('loopBtn').classList.contains('on'));
}

function wire() {
  $('diceBtn').onclick = () => act('dice');
  $('newBtn').onclick = () => act('generateNew', true);
  $('varBtn').onclick = () => act('variation');
  $('undoBtn').onclick = () => act('undo');
  $('redoBtn').onclick = () => act('redo');
  $('saga').onchange = () => act('setSaga', +$('saga').value);
  $('mode').onchange = () => act('setMode', +$('mode').value);
  $('style').onchange = () => act('setStyle', +$('style').value);
  $('section').onchange = () => act('setSection', +$('section').value);
  for (const id of ['density', 'range', 'rest', 'length']) $(id).onchange = knobs;
  for (const id of ['key', 'scale', 'bpm', 'sig', 'prog']) $(id).onchange = context;
  for (const id of ['preset', 'bassPreset', 'counterPreset']) $(id).onchange = sound;
  $('melodyBtn').onclick = () => act('setMelody', !C.melodyOn);
  $('bassBtn').onclick = () => act('setParts', !C.bassOn, C.counterOn, C.drumsOn);
  $('counterBtn').onclick = () => act('setParts', C.bassOn, !C.counterOn, C.drumsOn);
  $('drumsBtn').onclick = () => act('setParts', C.bassOn, C.counterOn, !C.drumsOn);
  $('loopBtn').onclick = () => { $('loopBtn').classList.toggle('on'); sound(); };
  $('fxBtn').onclick = () => { $('fxBtn').classList.toggle('on'); sound(); };
  document.querySelectorAll('[data-t]').forEach(b => b.onclick = () => act('transform', b.dataset.t));
  document.querySelectorAll('[data-x]').forEach(b => b.onclick = () => exportFile(b.dataset.x, b.textContent.replace('⬇', '').trim()));
  $('nameBtn').onclick = () => {
    const n = prompt('Name this idea (empty = a new fantasy name)', C.name);
    if (n !== null) act('rename', n);
  };
  $('playBtn').onclick = togglePlay;
  $('keepBtn').onclick = keepIdea;
  $('shareBtn').onclick = shareIdea;
  window.addEventListener('resize', draw);
}

// ------------------------------------------------------------------ piano roll
const colours = { melody: '#ff8a3d', bass: '#d9b25f', counter: '#e8e2d0', drums: '#c43c2c', grid: '#4a2f26', text: '#b49a86', head: '#ffd24a' };
function draw() {
  if (!C) return;
  const wrap = $('rollWrap'), cv = $('roll');
  const dpr = window.devicePixelRatio || 1;
  const h = wrap.clientHeight, beats = Math.max(1, C.lengthBeats);
  const ppb = Math.max(wrap.clientWidth / beats, 22);
  const w = Math.max(wrap.clientWidth, Math.ceil(beats * ppb));
  if (cv.width !== Math.round(w * dpr) || cv.height !== Math.round(h * dpr)) {
    cv.width = Math.round(w * dpr); cv.height = Math.round(h * dpr);
    cv.style.width = w + 'px'; cv.style.height = h + 'px';
  }
  const g = cv.getContext('2d');
  g.setTransform(dpr, 0, 0, dpr, 0, 0);
  g.clearRect(0, 0, w, h);
  const top = 22;
  const all = [...C.notes, ...C.bass, ...C.counter];
  let lo = 127, hi = 0;
  for (const n of all) { lo = Math.min(lo, n[0]); hi = Math.max(hi, n[0]); }
  if (lo > hi) { lo = 48; hi = 72; }
  lo -= 2; hi += 2;
  const lane = C.drums.length ? 16 : 0;       // battle drums: a lane of hits along the bottom
  const rowH = (h - top - 4 - lane) / (hi - lo + 1);
  // black-key rows
  g.fillStyle = 'rgba(0,0,0,0.16)';
  for (let p = lo; p <= hi; ++p)
    if ([1, 3, 6, 8, 10].includes(p % 12)) g.fillRect(0, top + (hi - p) * rowH, w, rowH);
  // bars, beats and chords
  const bpb = C.beatsPerBar, bars = Math.ceil(beats / bpb - 1e-6);
  g.font = '12px -apple-system, sans-serif';
  g.textBaseline = 'middle';
  for (let b = 0; b <= beats; ++b) {
    g.fillStyle = 'rgba(74,47,38,0.5)';
    g.fillRect(b * ppb, top, 1, h - top);
  }
  for (let bar = 0; bar <= bars; ++bar) {
    const x = bar * bpb * ppb;
    g.fillStyle = colours.grid;
    g.fillRect(x, 0, 1.5, h);
    if (bar < bars) {
      g.fillStyle = colours.text;
      g.fillText(C.chords[bar] || '', x + 5, top / 2);
    }
  }
  const drawNotes = (notes, colour, dim = 1) => {
    g.fillStyle = colour;
    for (const [p, s, len, v] of notes) {
      g.globalAlpha = (0.45 + 0.55 * Math.min(1, v)) * dim;
      const x = s * ppb, y = top + (hi - p) * rowH;
      g.beginPath();
      g.roundRect ? g.roundRect(x + 0.5, y + 0.5, Math.max(3, len * ppb - 1), Math.max(2, rowH - 1), 2)
                  : g.rect(x + 0.5, y + 0.5, Math.max(3, len * ppb - 1), Math.max(2, rowH - 1));
      g.fill();
    }
    g.globalAlpha = 1;
  };
  drawNotes(C.bass, colours.bass);
  drawNotes(C.counter, colours.counter);
  drawNotes(C.notes, colours.melody, C.melodyOn === false ? 0.25 : 1);
  if (lane) {
    g.fillStyle = colours.drums;
    for (const [p, s, len, v] of C.drums) {
      const hh = 4 + 10 * Math.min(1, v);
      g.globalAlpha = 0.5 + 0.5 * Math.min(1, v);
      g.fillRect(s * ppb, h - 2 - hh, 3, hh);
    }
    g.globalAlpha = 1;
  }
  // playhead
  if (playing && plan && t0 !== null) {
    const beat = clipPosition() / plan.clipSeconds * C.lengthBeats;
    const x = beat * ppb;
    g.fillStyle = colours.head;
    g.fillRect(x - 1, 0, 2, h);
    if (w > wrap.clientWidth && (x < wrap.scrollLeft || x > wrap.scrollLeft + wrap.clientWidth - 30))
      wrap.scrollLeft = Math.max(0, x - 30);
  }
}

// ------------------------------------------------------------------ playback
// The engine renders the clip in segments of whole bars; each is scheduled at its time, its reverb tail
// overlapping the next one. Looping simply schedules the segments again, so a long song starts at once.
let actx = null, out = null, level = null, playing = false;
let plan = null, segBufs = [], t0 = null, version = 0, timer = null;
let live = [];                 // [{ src, key }] scheduled sources
let done = new Set();          // keys "iteration:segment" already scheduled
// Auto-level: half of the way to -1 dB peak from a typical pad (-13 dB), so each sound keeps some of its own
// level (a distant trumpet stays distant). Same rule as levelGain in BardWeb.cpp.
function levelGain(peak) {
  if (!(peak > 0)) return 1;
  const peakDb = 20 * Math.log10(peak);
  const outDb = Math.min(-1, -1 + 0.5 * (peakDb + 13));
  return Math.min(12, Math.max(0.25, Math.pow(10, (outDb - peakDb) / 20)));
}
function setupAudio() {
  actx = new (window.AudioContext || window.webkitAudioContext)();
  level = actx.createGain();
  out = actx.createDynamicsCompressor();      // a safety limiter after the level
  out.threshold.value = -3; out.knee.value = 0; out.ratio.value = 20; out.attack.value = 0.002; out.release.value = 0.15;
  level.connect(out); out.connect(actx.destination);
}
function clipPosition() {
  if (t0 === null || !plan) return 0;
  const p = actx.currentTime - t0;
  return ((p % plan.clipSeconds) + plan.clipSeconds) % plan.clipSeconds;
}
function stopSources() {
  for (const l of live) { l.src.onended = null; try { l.src.stop(); } catch (e) {} }
  live = []; done = new Set();
}
async function prepare(fromPosition) {
  const v = ++version;
  stopSources();
  t0 = null; segBufs = [];
  plan = (await call('prepareSegments')).result;
  if (v !== version) return;
  const n = plan.segments.length;
  const pos = fromPosition % plan.clipSeconds;
  let first = plan.segments.findIndex(([a, b]) => pos >= a && pos < b);
  if (first < 0) first = 0;
  for (let k = 0; k < n; ++k) {
    const i = (first + k) % n;
    const r = await call('renderSegment', i);
    if (v !== version) return;
    let buf = null;
    if (r.result.frames > 0) {
      buf = actx.createBuffer(2, r.result.frames, r.result.sampleRate);
      buf.copyToChannel(r.left, 0);
      buf.copyToChannel(r.right, 1);
      if (k === 0) {        // the level for this clip: its first segment to about -1 dB
        let peak = 0;
        for (const ch of [r.left, r.right]) for (let j = 0; j < ch.length; ++j) peak = Math.max(peak, Math.abs(ch[j]));
        level.gain.value = levelGain(peak);
      }
    }
    segBufs[i] = buf || 'empty';
    if (k === 0) { t0 = actx.currentTime + 0.05 - pos; status(''); }
    schedule();
  }
}
function schedule() {
  if (!playing || t0 === null || !plan) return;
  const now = actx.currentTime, horizon = now + 1.2, len = plan.clipSeconds;
  const loop = !!C.loop;
  const nNow = Math.max(0, Math.floor((now - t0) / len));
  if (done.size > 200) done = new Set([...done].filter(k => +k.split(':')[0] >= nNow - 1));
  if (!loop && now > t0 + len + plan.tail) { stopPlayback(); return; }
  for (let n = nNow; n <= nNow + 1; ++n) {
    if (!loop && n > 0) break;
    plan.segments.forEach(([a], i) => {
      const buf = segBufs[i], key = n + ':' + i;
      if (!buf || buf === 'empty' || done.has(key)) return;
      const at = t0 + n * len + a;
      if (at > horizon || at + buf.duration <= now) return;
      done.add(key);
      const src = actx.createBufferSource();
      src.buffer = buf;
      src.connect(level);
      const entry = { src };
      src.onended = () => { live = live.filter(l => l !== entry); };
      if (at >= now) src.start(at); else src.start(now, now - at);
      live.push(entry);
    });
  }
}
async function startPlayback() {
  playing = true;
  $('playBtn').classList.add('on');
  $('playBtn').textContent = '■ Stop';
  status('Rendering…');
  clearInterval(timer);
  timer = setInterval(schedule, 100);
  requestAnimationFrame(tick);
  await prepare(0);
}
function restartPlayback() {
  prepare(clipPosition());
}
function stopPlayback() {
  playing = false;
  ++version;
  clearInterval(timer);
  stopSources();
  t0 = null;
  $('playBtn').classList.remove('on');
  $('playBtn').textContent = '▶ Play';
  if ($('status').textContent === 'Rendering…') status('');
  draw();
}
function togglePlay() {
  if (!actx) setupAudio();
  if (actx.state === 'suspended') actx.resume();
  if (playing) stopPlayback(); else startPlayback();
}
function tick() {
  if (!playing) return;
  draw();
  requestAnimationFrame(tick);
}

// ------------------------------------------------------------------ export, keep, restore
const mimeOf = (name) => name.endsWith('.mp3') ? 'audio/mpeg' : name.endsWith('.wav') ? 'audio/wav'
                       : name.endsWith('.zip') ? 'application/zip' : 'audio/midi';
async function exportFile(kind, label) {
  status(`Making ${label}…`);
  try {
    const r = (await call('exportFiles', kind)).result;
    const blob = new Blob([r.bytes], { type: mimeOf(r.name) });
    const a = document.createElement('a');
    a.href = URL.createObjectURL(blob);
    a.download = r.name;
    document.body.appendChild(a);
    a.click();
    a.remove();
    setTimeout(() => URL.revokeObjectURL(a.href), 60000);
    status(`Saved ${r.name}`, 6000);
  } catch (err) {
    status('Export failed: ' + err.message, 6000);
  }
}

let saveTimer = null;
function saveSoon() {
  clearTimeout(saveTimer);
  saveTimer = setTimeout(async () => {
    try { localStorage.setItem('bard.state', (await call('saveState')).result); } catch (e) {}
  }, 800);
}
function keptList() {
  try { return JSON.parse(localStorage.getItem('bard.kept') || '[]'); } catch (e) { return []; }
}
function showKept() {
  const box = $('kept');
  box.innerHTML = '';
  for (const [i, k] of keptList().entries()) {
    const row = document.createElement('div');
    const load = document.createElement('button');
    load.textContent = '♪ ' + k.name;
    load.onclick = () => act('loadState', k.xml);
    const del = document.createElement('button');
    del.textContent = '✕';
    del.onclick = () => {
      if (!confirm(`Forget "${k.name}"?`)) return;
      const list = keptList(); list.splice(i, 1);
      localStorage.setItem('bard.kept', JSON.stringify(list));
      showKept();
    };
    row.append(load, del);
    box.appendChild(row);
  }
}
async function keepIdea() {
  const xml = (await call('saveState')).result;
  const list = keptList();
  list.unshift({ name: C.name, xml, t: Date.now() });
  try { localStorage.setItem('bard.kept', JSON.stringify(list.slice(0, 200))); status(`Kept "${C.name}"`, 3000); }
  catch (e) { status('This device has no room left to keep ideas', 5000); }
  showKept();
}

// ------------------------------------------------------------------ share
// The whole idea (notes, chords, sounds, settings) travels in the link: #s= holds the saved state,
// deflated and base64url-encoded (#x= when the browser cannot compress). Nothing is uploaded anywhere.
const b64url = (bytes) => {
  let bin = '';
  for (let i = 0; i < bytes.length; i += 0x8000) bin += String.fromCharCode.apply(null, bytes.subarray(i, i + 0x8000));
  return btoa(bin).replace(/\+/g, '-').replace(/\//g, '_').replace(/=+$/, '');
};
const unb64url = (text) => {
  const bin = atob(text.replace(/-/g, '+').replace(/_/g, '/'));
  const out = new Uint8Array(bin.length);
  for (let i = 0; i < bin.length; ++i) out[i] = bin.charCodeAt(i);
  return out;
};
async function pipe(bytes, stream) {
  return new Uint8Array(await new Response(new Blob([bytes]).stream().pipeThrough(stream)).arrayBuffer());
}
async function shareLink() {
  const xml = new TextEncoder().encode((await call('saveState')).result);
  const base = location.origin + location.pathname;
  if (window.CompressionStream) {
    try { return base + '#s=' + b64url(await pipe(xml, new CompressionStream('deflate-raw'))); } catch (e) {}
  }
  return base + '#x=' + b64url(xml);
}
async function sharedState() {
  const m = /^#([sx])=(.+)$/.exec(location.hash);
  if (!m) return null;
  const bytes = unb64url(m[2]);
  return new TextDecoder().decode(m[1] === 's' ? await pipe(bytes, new DecompressionStream('deflate-raw')) : bytes);
}
async function shareIdea() {
  try {
    const url = await shareLink();
    const text = `🎵 Listen to "${C.name}", an idea I made in Bardbarian (${$('info').textContent}): `;
    const phone = /iPhone|iPad|iPod|Android/i.test(navigator.userAgent) || (navigator.platform === 'MacIntel' && navigator.maxTouchPoints > 1);
    if (phone) {
      // Opens Messages with the text and link filled in: pick who to send it to.
      location.href = 'sms:?&body=' + encodeURIComponent(text + url);
    } else if (navigator.share) {
      await navigator.share({ title: C.name, text, url });
    } else {
      await navigator.clipboard.writeText(text + url);
      status('Link copied: paste it into a message', 5000);
    }
  } catch (err) {
    if (err && err.name !== 'AbortError') status('Could not share: ' + err.message, 5000);
  }
}

// ------------------------------------------------------------------ start
(async () => {
  try {
    L = (await call('lists')).result;
    fill($('saga'), L.sagas);
    fill($('mode'), L.modes);
    fill($('section'), L.sections);
    $('length').innerHTML = '';
    for (const b of lengths) $('length').add(new Option(b + (b === 1 ? ' bar' : ' bars'), b));
    fill($('key'), L.keys);
    fill($('scale'), L.scales);
    fill($('sig'), L.sigs);
    for (const p of L.progressions) $('progList').appendChild(new Option(p));
    fillPresets($('preset'), false);
    fillPresets($('bassPreset'), true);
    fillPresets($('counterPreset'), false);
    let clip = (await call('init', 44100, Math.floor(Math.random() * 2147483647))).result;
    const saved = localStorage.getItem('bard.state');
    if (saved) { try { clip = (await call('loadState', saved)).result; } catch (e) {} }
    let shared = null;
    try { shared = await sharedState(); } catch (e) { status('That shared link is damaged', 6000); }
    if (shared) {
      try {
        clip = (await call('loadState', shared)).result;
        status(`Opened "${clip.name}", shared with you`, 6000);
      } catch (e) {}
      history.replaceState(null, '', location.pathname);   // the idea is now this page's own
    }
    wire();
    document.querySelectorAll('button:disabled').forEach(b => b.disabled = false);
    show(clip);
    showKept();
  } catch (err) {
    $('info').textContent = 'The engine did not start: ' + err.message;
  }
})();

if ('serviceWorker' in navigator && location.protocol === 'https:')
  navigator.serviceWorker.register('sw.js').catch(() => {});
