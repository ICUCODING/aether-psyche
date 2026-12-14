# Deep research — psychedelic visuals (Reddit · YouTube · Web)

*Research conducted 13 Dec 2026 for Aether V5. Every technique below is implemented in
`Aether-V5-ThreeJS.html` unless marked “reference only”. Sources at the end.*

## 0. TL;DR — the architecture the research converges on

Almost every good psychedelic visualiser, from Winamp MilkDrop (2001) to modern
Three.js/VJ tools, is the same 4-layer machine:

```
1. SOURCE      procedural field (FBM / raymarch / cellular)  OR  image / webcam texture
2. WARP        polar kaleidoscope · tunnel 1/r · domain warp · lens · glitch slices
3. FEEDBACK    previous frame, warped + hue-shifted + decayed, blended back (ping-pong RT)
4. POST        prism (chromatic aberration) · glow · palette/grade · grain/scan/vignette
        ▲
   AUDIO features (FFT bands + beat) modulate layers 2–4 every frame
```

That is exactly MilkDrop’s warp-shader + composite-shader split, exactly the
ping-pong feedback tutorials on the Three.js discourse/Shadertoy ecosystem, and
exactly how the Reddit r/Unity3D MilkDrop clone and the VJ tools below describe
their pipelines. Aether V5 implements it with Three.js
(`WebGLRenderTarget` ping-pong, custom `ShaderMaterial`s) instead of raw WebGL.

## 1. Reference point: LokaVision “Psychic Rendering”

<https://lokavision.com/psychic-rendering> is a paid masterclass (After Effects +
DaVinci Resolve) organised around six pillars. Mapped to real-time shader
equivalents (our implementation in brackets):

| Loka pillar | What it means in footage workflows | Real-time equivalent in V5 |
|---|---|---|
| **Footage** | capture material that survives heavy manipulation | procedural generators — *infinite* synthetic “footage”, plus image/webcam sources |
| **Tracking** | command every pixel, responsive canvas | UV-space maths: nothing is moved, every pixel’s sampling coordinate is computed |
| **Geometry** | hallucinated structure embedded in scenes | kaleidoscope folding, polar wrap, domain-warped FBM, Voronoi, gyroid raymarch |
| **Drift** | bend space like living tissue | liquid morph + turbulence offsets, lens, ripple, swell |
| **Spectral** | brightness/hue/saturation pulsing relationships | cosine palettes, hue cycle, grad-map, audio-driven saturation/react |
| **Temporal** | fracture time, delayed perception | **feedback trails** (the big one), glitch slices, zoom-blur |

Takeaway: the “temporal” pillar is why feedback dominates every serious tool —
it is the only layer with memory, so patterns *evolve* instead of looping.

## 2. Technique taxonomy (what we implemented, and what it costs)

Cost unit: relative fragment cost per pixel at fixed resolution. Latency = added
audio→pixel delay contribution.

| # | Technique | Core maths | Cost | Notes |
|---|---|---|---|---|
| 1 | **Domain-warped FBM plasma** | `f(p+warp·fbm(p+warp·fbm(p)))`, iq-style | ★★★ (octaves) | The workhorse. Value-noise FBM, octave count is a quality uniform (Eco 3 / Balanced 4 / Big 5). |
| 2 | **Kaleidoscope fold** | polar `(r,a)`, `a=mirror(mod(a,2π/N))`, rotate, back to Cartesian | ★ | Arbitrary faces 1–32. Same maths as Three’s `KaleidoShader` addon. |
| 3 | **Tunnel / polar infinity** | `depth = k/r + time`, rings `sin(depth·f)` | ★★ | One division makes the centre read as infinitely far. |
| 4 | **Spiral / mandala** | angle += twist·r + swirl/(r+ε) + bend·sin(r) | ★ | Same polar frame as #2/#3 — one transform feeds all generators. |
| 5 | **Gyroid raymarch** | march `sin·cos+sin·cos+sin·cos = 0` field, accumulate thin shell | ★★★★ (steps) | Unbounded field (no `mod()` repeat → no seams). Steps uniform: Eco 24 / Big 64. The one genuinely expensive mode — hence quality-gated. |
| 6 | **Voronoi cellular** | F2−F1 edges glow, cell-id hash → palette | ★★★ | `edge` term is the neon wall; nuclei brighten with `uNeon`. |
| 7 | **Feedback trails** | `prev = warp(prev)·decay·hueShift; out = mix(new, new+prev, amt)` | ★★ (extra pass) | MilkDrop warp shader. Two half-float render targets ping-pong. Zoom/spin per frame compounds into tunnels/smears/melting. Decay < 1 is mandatory or the frame bleaches white (all sources agree). |
| 8 | **Cosine palettes** | `a + b·cos(2π(c·t+d))` (iq) | ★ | 5 palettes shipped. Cheap and reliably beautiful — better than random RGB cycling. |
| 9 | **Prism / chromatic aberration** | sample R/G/B at radially offset UVs | ★ | Audio highs push it; beat kicks it. |
| 10 | **Glow (cheap bloom)** | 8-tap radial blur, thresholded add | ★★ | Deliberate substitute for `UnrealBloomPass` (see §5). |
| 11 | **Neon edges (image mode)** | 4-tap Sobel on luminance | ★★ (image only) | From V4; only meaningful on textured sources. |
| 12 | **Grade stack** | hue-rotate (Rodrigues), sat/contrast, posterize, invert, solarize, grad-map | ★ | All in the post pass so feedback stores un-graded colour (V4’s design, kept). |
| 13 | **Screen FX** | zoom-blur (5 radial taps), mosaic quantise, scanlines, grain, vignette | ★–★★ | Grain scales with highs ≈ analogue energy feel. |
| 14 | **Glitch slices** | hash(row,time) steps shift UV.x, gated harder by beat | ★ | Beat-gated so it “hits” instead of buzzing constantly. |
| 15 | **Lens / breathe / ripple / shake** | radial scale, sin pumps, beat shake | ★ | Bass drives breathe; beat drives shake+pulse. |

Reference-only techniques (researched, not shipped — cost/latency or scope):
true `UnrealBloomPass` (Big-mode alternative, §5), datamoshing/pixel-sorting
(Needs frame-history analysis; feedback+glitch covers the look at 1% of the
complexity), 30k-agent particle/CUDA sims (r/vjing — a different tool class),
reaction–diffusion (multi-pass, slow to converge, great demos, poor live fit).

## 3. Reddit findings

- **r/threejs — “Create Audio Reactive Shaders w/ Three.js”**: consensus pattern =
  `AnalyserNode` → uniforms → `ShaderMaterial`. Validates the Three.js route over
  hand-rolled WebGL for maintainability. (Our V4 was raw WebGL; V5 keeps V4’s
  *ideas* inside Three materials.)
- **r/creativecoding — audio-reactive raymarching (TouchDesigner)**: iterative
  gyroid with phase-incremented smooth-union + kaleidoscope rect layers displaced
  by noise. Directly informed the Gyroid mode (volumetric accumulation, not hard SDF).
- **r/Unity3D — MilkDrop-inspired shader**: *one* shader, many parameter sets +
  `CustomRenderTexture` feedback (warp UV, colour-rotate, decay), parameters
  driven by bass/treble/beat from `OnAudioFilterRead`/mic. This is the cleanest
  statement of the architecture in §0 — V5’s feedback pass is this, verbatim in spirit.
- **r/vjing — 30k-agent CUDA particle tool**: proof that the frontier is
  simulation+feedback loops, but at 150 UPS on CUDA it is not “lightweight” by
  our brief. We took the lesson (audio features colour *agents/fields*, not just
  scale) at shader cost instead.
- **r/creativecoding — “trippy music visualizer for internet radio” (mindmelt.party)**
  and **r/generative landscape-from-spectrum**: spectrum→geometry mapping works
  best when a *few* features (bass/mid/high/beat) drive *many* parameters with
  different gains — which is how V5’s audio matrix works.
- **r/vjing generative-video thread**: commercial tools (Magic, Lumen, Synesthesia,
  Bazik) all expose the same primitives — feedback, kaleidoscope, audio-reactive
  amounts — confirming our slider taxonomy matches what performers expect.

## 4. YouTube findings

- **Domain-warping tutorials** (SuboptimalEng “Noise Functions: FBM, Domain
  Warping”; Lake Heckaman “Domain Warping in TouchDesigner”; “TouchDesigner Micro
  Project #1 — fractal domain warping”, all GLSL): the canonical recipe is
  `q=fbm(p); r=fbm(p+4q+…); f=fbm(p+4r)` with colour from `|q|,|r|,f` — iq’s
  “Warper” shader. V5’s Plasma mode is this, with kaleidoscope pre-folding.
- **NestDrop tutorial (MilkDrop presets from OpenGL shaders)**: confirms the
  warp/comp two-shader discipline and that presets are “same shader, different
  numbers” — hence V5 presets are pure parameter sets (+mode/palette).
- **VS (Imaginando) Ableton tutorials**: the commercial proof that DAW-hosted
  visual plugins exist as *editor-window* VSTs with per-track audio/MIDI routing —
  i.e. the JUCE route in `PLUGIN-ABLETON-LIVE-12.md` is the industry shape.
- **“How to Install VST Plugins in Ableton Live 12”** genre: VST3 folder +
  Preferences ▸ Plug-Ins rescan — covered in the plugin guide’s checklist.

## 5. Web / docs findings that changed design decisions

- **MilkDrop preset-authoring guide (Geisswerks) & MilkDrop.org**: warp shader
  effects “get baked in and persist”; composite is display-only. → V5 pass 1
  (source+feedback into RT) / pass 2 (grade to screen) mirrors this exactly.
  Edge-detect “skin dots” and blur-difference glow also originate here.
- **BLOKS “How Shader Feedback Effects Work”** & **ionloft feedback-trails
  write-up**: decay must be <1; half-float targets fade smoothly where 8-bit
  sticks one step above black; zoom+rotate the *previous* sample (not the new
  frame) for compounding trails. → V5 uses `HalfFloatType` RTs, decay slider
  0.80–0.995, per-frame fbZoom/fbSpin/fbHue.
- **Three.js manual — “Three.js and Shadertoy”**: Shadertoy’s `iTime/iResolution`
  are conventions to map onto uniforms, not a framework. → V5 uniforms follow
  that mapping (`uTime/uRes/...`).
- **Three.js post-processing performance guidance**: cost = pixels × passes;
  halving pixel ratio quarters the pixels; bloom is a mip-chain that must run at
  reduced resolution and only in “High” modes. → V5 ships a cheap 8-tap glow in
  Balanced/Eco and documents `UnrealBloomPass` as the Big-mode upgrade path
  rather than paying its 5-mip cost always-on. (Mode table in README.)
- **MDN `AnalyserNode`**: window = fftSize samples; bigger FFT = finer bass,
  worse time resolution. At 48 kHz: 512≈11 ms, 1024≈21 ms, 2048≈43 ms, 4096≈85 ms.
  → FFT selector with those numbers printed in the UI; default 2048, smoothing
  lowered to 0.62 for latency (V4 used 0.8).
- **`getDisplayMedia` platform matrix** (RTMA/Media現行 analysis): tab audio =
  Chrome/Edge all desktop; whole-system audio = Windows/ChromeOS only; macOS =
  tab only; Firefox/Safari ≈ none. → V5 therefore also offers *device* selection
  (pick a VB-CABLE/BlackHole loopback as the “microphone”) — the only internal-
  audio route that works everywhere, and the one the Ableton guide recommends.
- **PX-Stream (Max for Live, 2025)**: Live 12.2 Suite / Standard+M4L, ISF shader
  devices, Syphon/Spout out, “mostly OpenGL on GPU, shouldn’t affect Ableton’s
  CPU audio” — the template for the delivered ISF + M4L route.
- **JUCE forum (Live 12.x, Windows)**: OpenGL-editor VST3s can freeze/crash on
  secondary monitors with mismatched DPI scaling, and mouse input can break with
  “auto-scale plugin windows” on some builds; workaround = same-DPI displays or
  disable auto-scale / drag editor to main display; Live 12.2’s GPU-renderer
  preference is another variable. → all in the plugin guide’s troubleshooting.

## 6. Feedback (temporal) effects — the heart of it

Why feedback beats everything else, per BLOKS/MilkDrop/ionloft/vjing sources:
the buffer is *state*. Warping the sample coordinate of the previous frame
(zoom slightly in, rotate slightly, shift hue a touch, multiply by 0.96) and
adding the new frame means:

- motion smears directionally (zoom → tunnel breathing; spin → spiral galaxy);
- edges melt (domain-warp offsets compound frame-over-frame);
- audio can steer the *memory* (bass lengthens trails, beat kicks zoom) —
  V5 does exactly this via `uBass/uBeat` terms in the feedback transform.

Failure modes (all seen in sources, all guarded): bleaching (decay ≥1 or amount
too high → clamp + decay slider), banding (8-bit RTs → half-float), feedback
divergence in recursive warp maths (keep warps bounded).

## 7. Performance engineering (the “lightweight” requirement)

Budget ≈ **drawing-buffer pixels × passes (2) × per-pixel cost (octaves/steps)**.

| Mode | Scale | FPS cap | FBM octaves | Gyroid steps | Glow taps | Target |
|---|---|---|---|---|---|---|
| Eco/Small | 0.5× | 30 | 3 | 24 | 8 (cheap) | battery, second screen, old iGPU |
| Balanced | ≤1.5× DPR | 60 | 4 | 40 | 8 | default laptop |
| Big/Ultra | ≤2× DPR | 120 | 5 | 64 | 8→bloom-ready | desktop GPU, fullscreen/projector |
| Auto | adaptive 0.45–1.5× | 60 | adapts | adapts | 8 | set-and-forget (V4’s 1s-step logic, kept) |

Plus: frame-cap accumulator (no busy re-renders), pause-cost zero when tab
hidden (`visibilitychange` resets the clock), texture cache capped at 6 GPU
textures with LRU eviction, demo texture only until user media arrives.

## 8. Audio-reactivity design (latency budget)

End-to-end latency ≈ device/OS buffer + FFT window + analyser smoothing +
frame interval. Choices: `latencyHint:"interactive"`, echo-cancellation/NS/AGC
**off** (they fight music), smoothing 0.62, band smoothing in JS (fast attack,
~exp release), beat = adaptive bass threshold + 220 ms refractory (V4 method).
Sensitivity slider multiplies bands *before* smoothing so quiet sources still hit.

Routing (all implemented): microphone · enumerated input device (loopback cable)
· system/tab via `getDisplayMedia` · audio file (monitored) · demo modulator
(synthetic 120 BPM — lets it dance with zero permissions, and is how the
screenshots in testing were driven).

## 9. V4 → V5: what was kept, what changed

Kept: single-file ethos, image library + IndexedDB persistence, slideshow,
presets incl. right-click delete + `localStorage` customs, Randomize/Nudge,
keys (H/F/R/N/1–9/arrows/space), adaptive resolution, mic/system/file audio,
beat detector, demo texture, `prefers-reduced-motion` respect.

Changed (per brief): Three.js + ping-pong half-float RTs (was raw WebGL1/2
dual-FBO); **six generators that need no media at all** (was image-only);
webcam source; loopback-device picker + FFT-latency selector; quality modes
Eco/Balanced/Big/Auto (was silent auto-scale); screenshot + WebM record;
deep-link params (`?preset=&mode=&quality=&ui=0&audio=demo`); solarize;
audio-reactivity matrix documented in-shader instead of ad-hoc terms.

## Sources

- LokaVision — Psychic Rendering <https://lokavision.com/psychic-rendering>
- MilkDrop preset authoring <https://www.geisswerks.com/milkdrop/milkdrop_preset_authoring.html> · <https://milkdrop.org/resources/preset-authoring>
- BLOKS — How Shader Feedback Effects Work <https://bloks.net/tutorials/how-shader-feedback-effects-work/>
- ionloft — Feedback trails <https://ionloft.com/design-principles-illustrated/effects/feedback-trails/>
- Three.js manual — Three.js and Shadertoy <https://threejs.org/manual/pages/shadertoy.html> · KaleidoShader docs <https://threejs.org/docs/pages/module-KaleidoShader.html>
- Three.js post-processing cost guides <https://threejsresources.com/guides/post-processing>
- Reddit: r/threejs audio-reactive shaders; r/creativecoding raymarching + mindmelt; r/Unity3D MilkDrop clone; r/vjing agent sim + generative video
- YouTube: SuboptimalEng (FBM/domain warping), Lake Heckaman (Domain Warping in TouchDesigner), NestDrop MilkDrop tutorial, Imaginando VS × Ableton Live
- MDN AnalyserNode <https://developer.mozilla.org/en-US/docs/Web/API/AnalyserNode>
- getDisplayMedia platform matrix <https://www.real-time-media-architecture.com/media-handling-codecs-bandwidth-estimation/screen-sharing-content-hints/capturing-system-audio-with-getdisplaymedia>
- PX-Stream (Max for Live) <https://github.com/darosh/px-stream> · Videosync M4L tutorial (Cycling ’74)
- JUCE forum: Live 12 OpenGL editor / DPI reports <https://forum.juce.com> (search “Ableton Live 12 OpenGL secondary display”)
