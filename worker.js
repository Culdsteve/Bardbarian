// Runs the Bardbarian engine (WebAssembly) off the page's main thread.
importScripts('bardbarian.js');
let engine = null;
const ready = BardbarianEngine().then(m => { engine = m; });

onmessage = async (e) => {
  const { id, fn, args } = e.data;
  try {
    await ready;
    if (fn === 'renderSegment') {
      const info = JSON.parse(engine.renderSegment(...args));
      const data = engine.audioData();
      const n = info.frames, left = new Float32Array(n), right = new Float32Array(n);
      for (let i = 0; i < n; ++i) { left[i] = data[i * 2]; right[i] = data[i * 2 + 1]; }
      postMessage({ id, result: info, left, right }, [left.buffer, right.buffer]);
    } else if (fn === 'exportFiles') {
      const r = JSON.parse(engine.exportFiles(...args));
      if (!r.file) throw new Error('Export failed');
      const bytes = engine.FS.readFile(r.file);
      postMessage({ id, result: { name: r.file.split('/').pop(), bytes } }, [bytes.buffer]);
    } else if (fn === 'saveState') {
      postMessage({ id, result: engine.saveState() });
    } else {
      postMessage({ id, result: JSON.parse(engine[fn](...args)) });
    }
  } catch (err) {
    postMessage({ id, error: String(err && err.message || err) });
  }
};
