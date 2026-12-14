# Aether V6 — Ultimate Psychedelic Visualiser (Three.js)

Single-file psychedelic visualiser: **11 generators + image/video/webcam media
pipeline, MilkDrop-style feedback trails with datamosh, full colour/screen FX
stack, and per-band audio reactivity from mic / system-tab / file / loopback
cable**, with performance modes from laptop-battery Eco to projector Big.
Built with Three.js on the bones of the original `Aether Visualizer.html`
(V4, raw WebGL). (The Mandelbrot zoom mode was removed in V6 — its slot is
now the Flowfield generator.)

**Press H for a clean view: panel, HUD, hint, toast and error text all
disappear.** Press H again to bring them back.

Folder contents:

| File | What |
|---|---|
| `Aether-V5-ThreeJS.html` | **The program.** Open it / serve it, done. |
| `RESEARCH.md` | Deep research: Reddit/YouTube/Web techniques, LokaVision breakdown, cost/latency tables. |
| `PLUGIN-ABLETON-LIVE-12.md` | Ableton Live 12 plugin routes + build/install guide (read this for the DAW version). |
| `plugin-juce/` | JUCE plugin source (Windows-first: VST3 + Standalone, AAX optional with Avid's SDK — see guide; needs VS2022 + CMake). Ships with an Inno Setup installer (`packaging/AetherPsyche.iss`, component choices ticked at install) and a GitHub Actions Windows build. Every parameter automates/modulates in Live (envelopes, MIDI, built-in LFO modulators), plus in-plugin LFO A/B (tempo-syncable, key-tone sources) and Mod A/B audio routing: main + **sidechain** buses analysed separately with per-channel envelopes, so different tracks/channels drive different parameters. UI: psychedelic shader stage under light rainbow panels with black text; all parameters visible in Visual/Colour/Audio/Modulation categories, each category toggleable on/off. |
| `plugin-maxforlive/` | Max-for-Live ISF shader (`AetherVisualiser.fs`) — usable today in Live Suite via Videosync/PX-Stream-style hosts. |
| `screenshots/` | Headless-Chrome captures of each generator (plasma, tunnel, gyroid, mandala, cellular, image, flowfield, nebula, truchet, video-melt, clean-view) — proof of rendering, not marketing renders. Plainer captures were taken under software rendering, so colours are the shader’s, unretouched. (Mandelbrot captures removed with the mode in V6.) |

## Run it

Three.js loads from the jsDelivr CDN, so the page needs internet on first load
(after that it’s cached). Mic/camera/system-audio need a *secure context*:
`file://` works in Chrome for display, but for mic/camera prefer a local server:

```powershell
cd "Psychedelic Visualiser"
python -m http.server 8000
# then open http://localhost:8000/Aether-V5-ThreeJS.html
```

Offline/air-gapped? Use the original V4 file — it has zero dependencies.

Deep links (handy for streaming/second screen):
`?preset=Gyroid&quality=eco&ui=0&audio=demo`
(presets: Plasma Tunnel Gyroid Mandala Cellular Liquid Kaleido Neon Dream Clean
Trails Vortex Glitch Acid Splat Flow Waves Contour Spectrum Nebula Truchet
ImageKaleido VideoMelt Strobe · quality: auto|eco|balanced|big ·
mode: 0=media 1=plasma 2=tunnel 3=gyroid 4=mandala 5=cellular 6=splats
7=flowfield 8=interference 9=contour 10=spectrum 11=nebula 12=truchet ·
`?img=<url>` / `?vid=<url>` load remote media, CORS permitting)

## Get the plugin (Windows, free)

Grab `AetherPsyche-Setup.exe` from the [latest GitHub release](releases/latest)
(verify with `SHA256SUMS.txt` if you like), run it, tick what you want —
VST3 plugin, Standalone app, shortcuts — then rescan plugins in your DAW
(Live 12: Preferences ▸ Plug-Ins ▸ Rescan). Full build-from-source and
AAX instructions are in [`PLUGIN-ABLETON-LIVE-12.md`](PLUGIN-ABLETON-LIVE-12.md).
The installer is currently unsigned, so Windows SmartScreen will show a
one-time "More info → Run anyway" prompt. Source is GPL-3.0 (see `LICENSE`);
the compiled plugin is freeware (`plugin-juce/LICENSE.txt`).

## Performance modes (the “small / big” ask)

| Mode | Resolution | FPS | Shader cost | Use |
|---|---|---|---|---|
| **Eco / Small** | 50% | 30 | 3-octave FBM, 24-step gyroid | battery, Pi-class/iGPU, picture-in-picture |
| **Balanced** | ≤1.5× DPR | 60 | 4 octaves, 40 steps | normal laptop |
| **Big / Ultra** | ≤2× DPR | 120 cap | 5 octaves, 64 steps | desktop GPU fullscreen/projector |
| **Auto** (default) | adaptive | 60 | adapts | measures fps every second, steps resolution |

Press **F** for true fullscreen at any mode. **H** toggles a clean,
text-free view (panel + HUD + hint + toast all hidden).

## Audio: listen to Ableton *internally*

Any one of these (Audio section of the panel):

1. **Loopback device (recommended, works everywhere):** install VB-CABLE
   (Windows) or BlackHole (macOS). In Ableton, route the track(s)/master send to
   the cable’s *input*; in Aether press **Refresh devices**, pick the cable, press
   **Microphone**. (Yes, the mic button — the cable *is* an input device. Monitoring
   stays in Ableton; Aether only listens.)
2. **System / Tab:** Chrome/Edge only. Share a tab/screen with “Share audio”
   ticked. Windows/ChromeOS can share whole-system audio; macOS = tab audio only;
   Firefox/Safari: unsupported — use route 1.
3. **Audio file:** looping player with monitoring (will play out speakers too).
4. **Demo:** synthetic 120 BPM modulation, zero permissions.

Latency: pick FFT 512 (~11 ms window, loosest bass) for beat-tight feel, 1024 for
balance, 2048 default, 4096 only for pretty bass. Full routing/Ableton detail in
`PLUGIN-ABLETON-LIVE-12.md`.

## Effects cheat-sheet

Generators: Plasma (domain-warped FBM) · Tunnel (1/r polar) · Gyroid (raymarched
lattice) · Mandala (spiral polar) · Cellular (Voronoi) · **Gaussian Splats**
(two parallax layers of anisotropic splats) · **Flowfield** (a tracer rides the
curl field of a noise potential — ink streams downhill) ·
**Interference** (six colliding wave sources) · **Contour**
(topographic isolines) · **Spectrum** (circular log-spectrum bars + waveform
ring — the analyser *is* the picture; Faces folds its symmetry, Tiles its
radius) · **Nebula** (ridged multifractal clouds + twinkling stars) ·
**Truchet** (arc tiles flipping in travelling waves) · Media kaleidoscope
(image / video / webcam through one stack). Load media by URL with
`?img=<url>` / `?vid=<url>` (CORS permitting).
Stacks on everything: kaleidoscope faces, **base zoom / shear / slow drift pan**,
spiral/swirl/bend, tunnel depth, liquid morph, domain warp, ripple, lens, flux
shake/glitch, **flow-field melt** (curl advection — media liquefies),
**feedback trails** (zoom/spin/hue/decay — the MilkDrop warp loop) with
**datamosh block-tears**, hue cycle, palette + gradient map,
prism/chromatic aberration, cheap glow, posterize/invert/solarize, neon Sobel
edges (image/cellular), **post edge-glow on every source**, **directional smear**,
**pixel-sort streaks**, zoom blur, mosaic, scanlines, grain, vignette.
Switching generator/source (or cutting to a new video scene) auto-clears the
feedback buffer so old-source ghosts don't smear across.
Audio is **per-band spectral**, not just volume (32 log bins, 20 Hz–16 kHz, fed
to the shader as a texture), with asymmetric attack/release smoothing, onset
pulses per family (sub / presence / air), **per-band spectral flux**, auto-level
(quiet/loud passages normalised, toggleable), tonal-peak *confidence* gating
hue, spectral-flatness (noisy↔tonal) steering sparkle, and a variance-aware hat
detector: *sub* pulse pumps zoom/glow and sends travelling waves radially,
*low-band flux* kicks zoom/shake, *mid-band flux* kicks spin/spiral/bend
(petals), *high-band flux + air pulses* kick prism/glitch/grain and step the
hat sequencer (chroma→glitch→pulse→grain…). Per-band React sliders
(sub/mid/high) and a flux-sensitivity slider weight each family. Audio
coupling is deliberately **extreme** (nonlinear band expansion, ~3× shader
gains) — React still scales it all, default sits high.
There is deliberately **no BPM/beat detection**: every movement is a direct,
continuous function of the incoming spectrum, so the visuals track the sound
itself sample-by-sample.
Keys: **H** clean view · F fullscreen · R random · **S** smooth drift · N nudge ·
**V** video play/pause · space auto-slideshow · ←/→ next media · 1–9 presets.

## Video pipeline

Videos live in **Media mode (0)** with images/webcam — whichever you loaded
most recently wins the slot. Load by file/folder picker, drag & drop (mixed
image+video drops work), the Video URL box, or `?vid=<url>`. The Video
section has a playlist (click thumbnails, ←/→, crossfade), play/pause (**V**),
frame-step ±, **reverse** (manual scrubbing — browsers won't do negative
rates), rate 0.1–2.5×, scrub bar, **steppy 8 fps frame-hold** mode, freeze,
loop toggle, and **scene-cut detection** that clears trails when the footage
cuts. Pair with **VideoMelt** preset or these Look sliders for the creative
part: *Flow-field melt* (footage streams along a curl field), *Echo ghost*
(temporal double-exposure), *Generator pigment mix* (procedural FBM multiplied
into the footage so it becomes living colour), *Datamosh* (flux-gated block
tears in the trails). Videos aren't persisted (too large); images still are.

**Randomize, three ways:** *Randomize* jumps (R), *Nudge* steps (N), and
**Smooth randomize** (S / button) makes every included parameter wander slowly
on its own sine — the generator/source never changes. Its speed slider
(0.1–4×) is right under the button. **Every Look slider has a ☑:** checked =
included in all three, unchecked = frozen static (persisted; React/Sensitivity/
Speed start frozen, as before — Lock all / Unlock all buttons included).
**Flux shake kill-switch:** untick “Enable flux shake” in the Presets section
and the Shake slider/presets are forced to 0 no matter what.

**No pure-white / pure-black blowouts:** image/webcam sources are
exposure-normalised by their measured mean luminance (bright images pulled
down, dark lifted — patterns survive either way), randomizers clamp to safe
ranges with an exposure budget (feedback+glow+neon+rainbow can’t stack), the
Neon/Dream/Trails/Glitch presets were softened for light images, and the
shaders soft-clip feedback accumulation plus a final tanh-shoulder (asymptote
0.955) / black-lift guard — so even manual extremes roll off gracefully
instead of clipping to 255-black/white. Film grain (“static”) is capped in
the shader and in the safe ranges so it can texture the picture without ever
burying it.

Extras: ⬇ Screenshot (PNG), ● Record (WebM, not in Eco), save your own presets
(name + Save; right-click chip to delete), auto-randomize timer, slideshow with
crossfade for your image library (persisted in IndexedDB).

⚠️ Photosensitivity: keep Glitch/Shake/Beat-pulse modest at fullscreen.

## Not yet / honest limits

- The `.vst3` is **source-ready, not prebuilt** (this machine has no C++ toolchain
  — see the plugin guide’s exact build steps; ~10 min with VS 2022).
- Bloom is a cheap 8-tap glow, not Three’s `UnrealBloomPass` (cost rationale in
  RESEARCH.md §5) — Big mode is where you’d swap it in.
- System-audio capture limits are the browser’s, not ours (matrix in RESEARCH.md §8).
