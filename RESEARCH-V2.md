# Research audit V2 — every system in Aether V5, and where it can improve

*Conducted 13 Dec 2026. Sources: Web/YouTube/Reddit/academic literature (3DGS papers,
UltraFractal/Wikipedia/Toulouse Mandelbrot notes, iq/Jamie Wong raymarching, CatLikeCoding/
Ronja Voronoi, mysimulator domain-warping, Codrops/TouchDesigner feedback-datamosh,
Banger/Circle & Spectra circular-spectrum guides, VJing literature).*

## Action plan (executed in this order)

- **Phase 1 — your explicit asks:** (a) remove BPM measurer + all beat/BPM effects, reactivity
  becomes purely spectral-flux/band driven; (b) new **Spectrum** source mode (circular log
  spectrum + inner waveform ring) selectable like a generator; (c) Mandelbrot edge fix via
  distance-estimator glow + tighter centre drift.
- **Phase 2 — cheap per-system wins** (single-line shader changes): ridged-FBM option in Plasma
  (Polar slider finally does something there), second Voronoi octave, splat core highlight,
  contour slope shading, waves shore decay, tunnel centre fade, 3-tap feedback sampling.
- **Phase 3 — backlog (documented, not now):** gyroid tetrahedral-normal lighting; true
  depth-sorted splat compositing (transmittance) in a 3D particle scene; datamosh velocity
  pass; spectral peak-hold markers; per-band independent React amounts in UI.

## Per-system audit

| System | Current state | Weakness found in research | Improvement (phase) |
|---|---|---|---|
| **Plasma (domain-warp FBM)** | iq double-warp, value-noise FBM | Isotropic blobs; literature: ridged/curl variants break uniformity; extra warp level = big complexity gain | Ridged mix driven by Polar slider (P2) |
| **Tunnel** | 1/r polar rings | Hot centre blows to guard ceiling | Centre fade by radius (P2) |
| **Gyroid** | Volumetric shell accumulation, no normals | Flat shading — no surface depth cue. Standard fix: gradient/tetrahedral normals + diffuse/spec (Jamie Wong, iq) | Backlog P3 (needs field refactor) |
| **Mandala / Kaleido** | Polar fold + ring/petal sin | Fine. Seamless-mirror sources are the standard (Blender kaleidoscope tutorials) | — |
| **Cellular (Voronoi)** | F2−F1 edges, animated points, cell-id colour | Single octave looks flat; literature: layered Worley + fwidth-scaled borders | Second octave edges (P2) |
| **Gaussian Splats** | 2 parallax layers, anisotropic gaussians, additive | Real 3DGS = depth-sorted front-to-back alpha compositing with transmittance `T=∏(1−α)`; additive unsorted → white cores where splats pile | Core highlight now (P2); true sorted compositing in a 3D scene = P3 |
| **Julia→Mandelbrot** | Perturbation zoom (float64 ref orbit) | Edge invisible deep: (1) iteration starvation, (2) no edge cue. Literature: **distance estimator** `dn=|zn|·log|zn|/|dzn/dc|` colours by distance-to-boundary, reveals filaments (UltraFractal, Wikipedia, Univ. Toulouse notes) | DE edge glow via derivative tracking + drift 0.4% (P1) |
| **Interference waves** | 6-source superposition | Infinite field washes edges | Shore decay exp(−r) (P2) |
| **Contour** | Isolines of warped FBM | Flat fill between lines | Slope shading from warp-vector length (P2) |
| **Image/Webcam** | Kaleido warp, Sobel neon, exposure by mean luminance | Good. Research: seamless mirror tiling already standard | — |
| **Feedback trails** | Ping-pong half-float, warp+hue+decay | Single-tap sampling aliases/shimmers; datamosh lit.: multi-tap/velocity sampling smooths | 3-tap feedback sample (P2) |
| **Post FX** | Chroma, glow, grade, grain/scan/vignette, guard | Grain already capped; glow is cheap radial (documented vs UnrealBloom) | — |
| **Audio mapping** | Bands + tone/centroid + hat sequencer + BPM/beat kicks | **BPM prediction is indirect** — user wants *direct spectral* linkage only. VJing lit.: continuous band/flux mapping reads as “the music itself” | Remove BPM + beat systems; flux envelope feeds former beat uniforms (P1) |
| **Spectrum display** | *did not exist as a source* — spectrum only modulated other modes | Circular-spectrum canon (Banger/Spectra/HF): log-frequency ring, mirrored bars, waveform ring inside, peak trails, perceptual weighting, centre breathes with bass | **New Spectrum mode** (P1) |
| **Randomize/Smooth/Locks, guards** | Safe ranges, exposure budget, shader soft-clip | Sound; no change needed | — |
| **Performance modes** | Eco/Balanced/Big/Auto, fps caps, texture cache | Mandelbrot deep zoom is the outlier cost (iterations ∝ depth) — documented, Auto protects | DE glow adds ~30% Mandel cost; note in README |

## Phase 1 design specifics

**Remove BPM/beat:** delete `#bpm` readout, the `Bpm` tracker (autocorrelation estimator,
predictor, flux buffer), beat-kick system and `uBpmPulse`. The binary beat detector is
replaced by a **continuous spectral-flux envelope** (positive bin increases, smoothed) that
feeds the same uniforms (`uBeat`→`uFlux`, `uBeatKick`→`uFluxKick`) — reactivity stays extreme
but is *directly* the spectrum changing, with no tempo inference. Hat sequencer stays: it is
high-band flux, i.e. spectral.

**Spectrum source (mode 10):** circular log-frequency bars (folded by Faces for symmetry),
bar length ∝ bin magnitude with perceptual emphasis, inner oscilloscope ring from a new
128-sample waveform texture, polar grid + bass-breathing centre glow, tonal hue from the
existing dominant-mid tracker. Selectable in the Generator dropdown like any source;
defaults to Plasma-style params so kaleido/tunnel/feedback sliders still bend it.

**Mandelbrot edge:** track `G = dD/d(dc)` alongside the perturbation delta
(`G ← (2Z_ref + 2D)·G + 1`), compute Milnor distance estimate at escape, add
`exp(−dist/(3·px))` edge glow; centre drift reduced 1.5%→0.4% of view width so the dive
stays glued to the bisected boundary point.

---

## V6 addendum (supersedes the Mandelbrot items above)

- **Mandelbrot removed entirely** (shader branch, CPU reference orbit, preset,
  mode option, screenshots). Mode slot 7 is now **Flowfield**. Old
  `?mode=7` deep links (and any saved custom preset carrying `mode:7`) now
  land on Flowfield; the built-in `Mandel` preset name no longer exists.
- **Video pipeline:** Media mode accepts video playlists (files/folder/URL/
  drag-drop/`?vid=`) with transport (play/pause, frame-step, reverse-by-
  scrubbing, rate, scrub, 8 fps frame-hold), scene-cut feedback clearing, and
  creative couplings — flow-melt advection of the sampling UV, echo ghost,
  generator pigment-mix, datamosh block tears in the feedback sampler.
- **New generators:** Flowfield (curl tracer), Nebula (ridged multifractal +
  stars), Truchet (flipping arc tiles). **New params:** Zoom, Shear, Drift,
  Flow, Mosh, Ghost, GenMix, Strobo, post-neon, smear, pixel-sort streaks.
- **Musical response:** per-band React weights, per-band spectral flux,
  sub/presence/air onset pulses, asymmetric smoothing, auto-level gain,
  confidence-gated tonal hue, spectral flatness/crest, variance-aware hat
  threshold. Still deliberately no BPM/beat inference.
- **H = clean view:** all overlay text (panel, HUD, hint, toast, error box)
  hidden via `body.chrome-off`, not just the panel sliding away.
