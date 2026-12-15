# Bardbarian Web

Bardbarian as a web page: https://culdsteve.github.io/Bardbarian/

The real Bardbarian engine (the seven sagas, song sections, the Arpeggio / Motif / Theme / Groove /
Phrase generators, bass and battle drums, the hybrid orchestral synth with its presets, FX and mixer,
MIDI / MP3 / WAV export) compiled to WebAssembly, in the same page as Arpventcha Web. On top of the
engine the web version adds a counter melody and a Song mode (Intro, Verse, Chorus ... in six battle
forms, with the parts taking turns). It runs entirely in the browser, in a Web Worker; nothing is
uploaded. Ideas you keep are stored on the device (localStorage).

On a phone: open the link, then Share → Add to Home Screen (iPhone) or ⋮ → Install app (Android).

*Share by text message* opens Messages with a link that holds the whole idea (melody, chords, sounds,
settings; the bass, drums and counter melody are made again from it); whoever opens it gets exactly the
same idea. Nothing is uploaded: the idea is inside the link.

Not in the web version: hosting VST3 / AUv3 plugins, use inside a DAW, and live MIDI in / out.

## Build

    source /path/to/emsdk/emsdk_env.sh      # Emscripten 7.0.5
    Web/build.sh                            # fetches JUCE 8.0.4, patches it for WebAssembly, builds Web/site
    python3 -m http.server -d Web/site      # then open http://localhost:8000

- `BardWeb.cpp`: the engine API the page calls (JSON in / out, mirrors the plugin's processor), plus
  the counter melody and Song mode.
- `JuceWasmGlue.cpp`, `patch-juce.sh`, `web-prefix.h`: the bits JUCE 8.0.4 lacks for WebAssembly.
- `www/`: the page (`app.js`), the worker that runs the engine, the offline service worker and icons.

`.github/workflows/web.yml` builds it on every push that touches the engine or `Web/` and publishes
`Web/site` to the `gh-pages` branch, which GitHub Pages serves.
