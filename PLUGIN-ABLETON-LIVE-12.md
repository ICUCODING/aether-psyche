# Aether Psyche as an Ableton Live 12 plugin — research & build guide

**Deliverable status:** three working routes, in order of “in Live right now” →
“real plugin binary” → “full-featured visuals”:

| Route | What you get in Live 12 | Build needed | Feedback trails? | Fullscreen/projector out? |
|---|---|---|---|---|
| **A. Max-for-Live ISF** (`plugin-maxforlive/`) | Device on a track, Syphon/Spout out | None (Live Suite / Std+M4L) | No (stateless ISF) | Via host window/Spout |
| **B. JUCE VST3/AU** (`plugin-juce/`) | Real `.vst3` editor plugin, automatable params, **audio bit-identical pass-through** | VS 2022/Xcode + CMake, ~10 min | No (single-pass editor shader) | Editor window only¹ |
| **C. HTML app + loopback** (`Aether-V5-ThreeJS.html`) | Full V5 visuals driven by Live’s audio | None (VB-CABLE/BlackHole) | **Yes** | **Yes — F key** |

¹ Live has no standard “video track” plugin API for VST3s: visual VSTs (e.g.
Imaginando VS) are editor windows. Route B matches that industry shape; Route C
is how you get true fullscreen output.

> **Honest status on the binary:** Route B is delivered as complete, build-ready
> source. A prebuilt `.vst3` was *not* produced in this environment because it
> has no C++ toolchain (checked: no `cl`/`cmake`/`git` on PATH, no Visual Studio
> install). Steps below are the standard JUCE 8 flow; nothing exotic.

---

## Route B — JUCE VST3/AU/Standalone (the real plugin)

### What’s in `plugin-juce/`

- `CMakeLists.txt` — fetches JUCE 8.0.12, builds **VST3 + AU + Standalone** from one codebase.
- `Source/PluginProcessor.*` — *listens only*: **two analysed buses** — main input
  and an optional **sidechain input** (second input bus, stereo) — each mono-mixed
  → rolling 2048-sample Hann window → `juce::dsp::FFT` every ≥512 samples →
  peak-normalised **bass/mid/high + sub pulse + per-band spectral flux**
  (asymmetric attack/release smoothing; no beat/BPM inference, matching the HTML
  app), plus **per-channel envelope followers** for Main L/R and Sidechain L/R.
  All features are lock-free atomics (double-buffered spectrum for the main bus).
  Host transport (PPQ/bpm/playing) is sampled on the audio thread and cached for
  tempo-synced LFOs. **The audio buffer is never written** — the sound through
  Live is unchanged, which is exactly right for a visualiser effect.
- `Source/PluginEditor.*` + `PsycheShader.h` — OpenGL fullscreen-triangle editor
  (continuous repaint, retina-aware viewport), 6 generators (Plasma/Tunnel/
  Mandala/Cellular/Flowfield/Truchet) and the full Look parameter set
  (faces/rot/spin/spiral/swirl/bend/tiles/polar/zoom/shear/drift/tunnel/breathe/
  morph/ripple/warp/lens/shake/glitch/flow, hue/sat/contrast/glow/neon/posterize/
  invert/solarize/mosaic/scan/grain/vignette, speed/react/sens + per-band React);
  drag on the visuals to hue-shift, **double-click the visuals for a clean view
  (all text/controls hidden)**. (Video textures are an HTML-route feature — JUCE
  editors have no lightweight movie-texture path; use Route C or the ISF
  `inputImage` input for footage-driven visuals.)
  **Every parameter is an `AudioProcessorValueTreeState` parameter with a control
  in the editor's scrollable panel** — so they all **automate in Live (envelope
  lanes), MIDI-learn, take Live 12 modulators (LFO/Random/Shaped/Velocity/
  Expression Control), store in presets/sets, and survive save/reload**. The
  editor feeds the shader *effective* values = automated base + modulation, and
  Speed is integrated (not multiplied) so automating it doesn't jump the picture.

### Automating & modulating every parameter (Live 12)

Three layers, stackable:

1. **Live's own automation & modulators (recommended for synced work).** Put the
   plugin on a track, open the device, and every knob appears in the Device
   Chooser parameter list: draw envelope lanes for any parameter, MIDI-map it,
   or click the modulator area (the ⊕ on a parameter) and assign Live's **LFO
   modulator** (tempo-synced by definition), Random, Shaped, Velocity or
   Expression Control. This is the cleanest way to LFO any parameter to the
   song tempo — no plugin-side code needed.
2. **Internal LFO A/B (in the plugin).** `LFO A/B →` (destination parameter),
   waveform (Sine/Triangle/Square/Saw/Smooth random), sync (Free Hz-rate, or
   1/1…1/32 tempo-synced from Live's transport), rate/depth. Depth ±2 swings
   the destination across ±its full range around the automated base value.
3. **Internal audio modulation Mod A/B.** `Mod A/B from` picks a live audio
   feature (Main/SC Bass·Mid·High·Sub·Flux…, per-channel envelopes, L−R
   differences — 22 sources), `Mod A/B →` picks the destination parameter,
   amount ±2 maps (feature−0.5) across the destination's range. Classic uses:
   kick track (sidechain) → Zoom/Glow swells; vocal track → Hue wander;
   stereo hats on SC‑L → Glitch, sub on SC‑R → Shake.

### Routing different audio channels to different parameters

- **Sidechain (second track → parameters):** put Aether on the track you want
  to *watch/hear pass through*, then enable the device's **Sidechain** input in
  Live and route the second track (e.g. your kick bus) into it. `Sidechain
  drive` blends the sidechain's band/flux features into the core shader
  uniforms, and Mod slots can use SC Bass/Mid/High/Sub/Flux or SC L/R envelopes
  independently — so the kick can pump Zoom while the snare track (routed… see
  below) ticks Glitch.
- **Stereo split (no extra track):** pan sources hard L/R in the main input and
  use `Main L env` / `Main R env` / `Main L-R diff` as Mod sources — left
  channel drives one parameter, right channel another.
- **Two sidechain-flavoured sources at once:** only one sidechain bus exists,
  but its L and R channels are separate Mod sources (SC L env, SC R env), and
  SC‑L−R difference is a source too — so a stereo sidechain feed can drive two
  parameters independently (route kick hard-left, hats hard-right into the
  sidechain source track's pan).
- **Standalone** target: same editor as a desktop app opening an audio *input*
  device (mic or your loopback cable) — i.e. Route C without a browser.
- **UI (V6.1):** the psychedelic shader is the full-bleed stage; controls sit
  on light pastel-rainbow gradient panels with black text (readable over any
  frame). All parameters are always visible in a scrollable panel grouped
  under four category headers — **Visual / Colour / Audio / Modulation** —
  each with its own on/off toggle (an automatable parameter: off = the group
  is pinned to identity values and its controls dim). Speed is always on.
  Modulation destinations cover every editor-side parameter (incl. Speed,
  React family, flux sensitivity, sidechain drive, hueSpeed, scan/invert/
  solarize), and Mod sources gained **Tone (key)** trackers for both buses
  (dominant pitch → e.g. Hue), on top of the tempo-synced LFO divisions.

### Build — Windows (primary)

1. Install **Visual Studio 2022** with the “Desktop development with C++”
   workload, **CMake** (comes with VS, or standalone), and **Git for Windows**.
2. In this folder:

   ```powershell
   cd plugin-juce
   cmake -B build -DCMAKE_BUILD_TYPE=Release
   cmake --build build --config Release --target AetherPsyche_VST3 AetherPsyche_Standalone
   ```

   First configure downloads JUCE 8.0.12 (one-off, needs internet).
3. `COPY_PLUGIN_AFTER_BUILD TRUE` copies the `.vst3` to the system VST3 folder
   (`C:\Program Files\Common Files\VST3\Aether Psychedelic Visualiser.vst3`).
   To copy elsewhere instead, edit `VST3_COPY_DIR` in `juce_add_plugin` (CMakeLists).
4. **Ableton Live 12:** Preferences ▸ Plug-Ins ▸ rescan (or restart Live). Find
   “Aether Psychedelic Visualiser” under Plug-Ins ▸ VST3 ▸ Aether. Drop it on an
   **audio track** (it’s an effect; audio passes through unchanged). Arm the
   track’s monitor if you want to hear it while inspecting. Click the plugin
   title bar to open the editor; drag the editor’s corner to resize.
5. Automate: click any slider, hit the automation-mode/clip-envelope button in
   Live, draw lanes for Faces/Warp/Tunnel/Spiral/Reactivity. Map a MIDI knob:
   right-click the Live parameter ▸ “MIDI Map Mode” (or the mapping browser).

### One-click installer (Windows, freeware)

`plugin-juce/packaging/AetherPsyche.iss` (Inno Setup 6) builds `AetherPsyche-Setup.exe`
with a **component-choice page**: the user ticks exactly what to install —
VST3 plugin, Standalone app, optional AAX (offered only if an `.aaxplugin`
was built), desktop shortcut. After building the formats:

```powershell
cd plugin-juce
cmake -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
& "C:\Program Files (x86)\Inno Setup 6\ISCC.exe" "/DBuildDir=$PWD\build" packaging\AetherPsyche.iss
# → packaging\Output\AetherPsyche-Setup.exe
```

Or push this folder to GitHub: `.github/workflows/build-windows.yml` builds
VST3+Standalone and the installer on every push (download from the run's
artifacts). The installer is currently **unsigned** — Windows SmartScreen
will warn on first run ("More info → Run anyway"); code-signing (Azure
Trusted Signing is the cheap cloud option) removes that. No serial/activation:
it's freeware (`plugin-juce/LICENSE.txt`).

### AAX (Pro Tools) — optional, SDK-gated

JUCE builds AAX only with Avid's AAX SDK, which is a manual download from
the Avid developer portal (free after registration):

1. Extract the SDK somewhere stable, e.g. `C:\SDKs\AAX_SDK`.
2. Reconfigure with `-DAETHER_ENABLE_AAX=ON` and either set the
   `AAX_SDK_PATH` environment variable or pass `-DAETHER_AAX_SDK_PATH=C:\SDKs\AAX_SDK`.
   CMake calls `juce_set_aax_sdk_path(...)` and adds the AAX format only if
   the `juce_aax_sdk` target materialises; otherwise it warns and builds
   VST3-only (the installer likewise just omits the AAX component).
3. Build normally — the `.aaxplugin` lands in
   `build\AetherPsyche_artefacts\Release\AAX\`, and the Inno installer will
   offer it (installs to `C:\Program Files\Common Files\Avid\Audio\Plug-Ins`).
4. **Distribution caveat:** AAX plugins must be **PACE-signed** to load on
   other people's Pro Tools systems (Avid PACE enrollment). An unsigned
   home-built AAX works on your own machine only — this is Avid's rule, not
   a code issue. VST3 remains the zero-friction route for everyone else.

### Build — macOS

1. Install **Xcode** (command-line tools: `xcode-select --install`), CMake, Git.
2. Same two CMake commands; target `AetherPsyche_AU` for Audio Unit
   (Live loads VST3 fine too — VST3 lands in `~/Library/Audio/Plug-Ins/VST3/`).
3. Gatekeeper: unsigned local builds may need `sudo xattr -dr com.apple.quarantine <path>`
   on first load, or proper Developer ID signing + notarisation to distribute.
   Validate AUs with `auval -v aufx Aeth Psy5` if Live doesn’t list it.
4. Apple-Silicon + Intel: build a universal binary by setting
   `-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"` at configure time.

### Route B troubleshooting (from Live 12 + JUCE field reports)

- **Editor freezes Live on a second monitor / mouse dead in editor:**
  known Live-12-on-Windows OpenGL-editor problems with mismatched-DPI displays
  and the “auto-scale plugin windows” preference. Fixes: open the editor on the
  **main** display, match scaling % across monitors, or toggle
  Preferences ▸ Look/Feel ▸ “Auto-Scale Plug-In Windows” off (then reopen the
  plugin). Live 12.2+ also has a global GPU-renderer preference — try the other
  setting if the GL view is black.
- **Plugin not listed:** confirm the `.vst3` is a *folder/bundle* in a scanned
  VST3 path (Preferences ▸ Plug-Ins shows active paths), rescan, and check the
  `.vst3` bundle isn’t nested inside another folder.
- **Visuals frozen but audio fine:** the processor only analyses when audio
  *flows* — check track monitoring/input and that the block rate reaches the
  plugin (bypassed/frozen tracks analyse silence by design).
- **“Editor wants keyboard focus” off by design** (`EDITOR_WANTS_KEYBOARD_FOCUS FALSE`)
  so spacebar still starts/stops Live transport while the editor is open.

### Licensing note

JUCE is dual-licensed (GPLv3 / commercial). Personal/internal use of this
source is fine under GPLv3 terms for the JUCE parts; selling the plugin would
need a JUCE commercial licence. VST3 is Steinberg’s royalty-free spec; AAX/Pro
Tools is a separate paid SDK — not included.

---

## Route A — Max for Live ISF (no build, in Live today)

See `plugin-maxforlive/README-MAXFORLIVE.md`. Short version: Live 12 Suite
(or Standard + Max for Live) → install PX-Stream or a Videosync device →
load `AetherVisualiser.fs` → audio track in → automate/gloat. You get Spout/
Syphon output to a projector-ready window. Stateless (no trails) but zero
toolchain and the parameters appear as normal Live device knobs.

## Route C — HTML standalone + loopback (full trails, fullscreen)

1. Windows: install **VB-CABLE**; macOS: **BlackHole** (2ch). 
2. Ableton: on the track(s) you want to visualise, set **Audio To ▸ VB-CABLE
   Input** (or add a send: Cue/Send → cable with monitor on). Keep your normal
   master output *also* audible — cable is a parallel send, or set the track’s
   monitor so you still hear via your interface while the cable “records” the tap.
3. Aether V5: serve it locally (`python -m http.server 8000` from the folder),
   **Refresh devices**, choose `VB-CABLE Output`/`BlackHole`, press
   **Microphone**. FFT 512–1024 keeps beat latency tight.
4. **F** for fullscreen on the projector/second screen. Record sets with ●.

macOS caveat: Safari/Firefox system-audio capture is effectively unavailable,
and Chrome system capture is Windows/ChromeOS — the cable route is the
platform-proof one, hence it’s the recommendation above.

---

## DNA shared by all routes (so they feel like one instrument)

Same parameter names everywhere (Faces · Domain warp · Tunnel · Spiral · Hue
cycle · Glow · Audio reactivity · Speed · Generator), same band maths
(20–250 Hz / 250 Hz–2 kHz / 2–12 kHz, per-band spectral flux + sub pulse —
no beat/BPM inference on any route). The JUCE route additionally exposes
**every** parameter (plus Mod A/B audio-routing slots and tempo-syncable
internal LFO A/B) as automatable APVTS parameters, and listens on **both**
the main bus and an optional sidechain bus with per-channel envelopes, so
different tracks/channels can drive different parameters. Same safety rules:
audio is *never* processed by the visual routes, parameters are bounded so
randomisation can’t strand you, and Eco settings exist for every heavy mode.
