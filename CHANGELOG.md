# Changelog

All notable changes to Aether Psychedelic Visualiser are documented here.
Versioning is semantic; the plugin (CMake) and installer versions always match.

## [6.1.0] — Windows plugin release

The Ableton Live 12 plugin (JUCE, `plugin-juce/`) becomes a distributable
Windows release: VST3 + Standalone via a component-choice Inno Setup
installer, AAX optional with Avid's SDK.

### JUCE plugin
- **Every parameter automatable** in Live (58 APVTS parameters): envelope
  lanes, MIDI mapping, and Live 12 modulators (LFO/Random/Shaped/Velocity)
  can target all of them; Speed is integrated so automating it doesn't jump.
- **Audio routing:** main + sidechain input buses analysed separately
  (bands, sub pulse, per-band flux) plus per-channel L/R envelope followers;
  Mod A/B slots route any of 24 audio features to any of 41 destinations.
- **Internal LFO A/B:** 5 waveforms, free-running Hz or tempo-synced
  1/1–1/32 from the host transport.
- **Key tracking:** Main/Sidechain Tone (dominant pitch, confidence-smoothed)
  as modulation sources — e.g. Tone → Hue follows the music's pitch.
- **Categories:** Visual / Colour / Audio / Modulation groups, each with an
  automatable on/off switch (off = identity values + dimmed controls).
- **UI:** light pastel-rainbow panels with black text over the psychedelic
  stage; all parameters visible in a scrollable panel; double-click for the
  clean (text-free) view.
- Shader gains the full Look set (rot/spin/tiles/polar/lens/shake/glitch/
  breathe/morph/ripple + sat/contrast/posterize/invert/solarize/mosaic/scan/
  grain/vignette/neon) across 6 generators (Plasma, Tunnel, Mandala,
  Cellular, Flowfield, Truchet).
- Known limits: unsigned installer (SmartScreen prompt on first run);
  AAX requires the Avid SDK locally and PACE signing for other machines;
  no video textures in the JUCE editor (use the HTML app for footage).

## [6.0.0] — HTML visualiser (Three.js, `Aether-V5-ThreeJS.html`)

- Mandelbrot removed; Flowfield, Nebula, Truchet generators added.
- Video pipeline in Media mode: playlists, transport (play/pause, frame-step,
  reverse, rate, scrub, 8 fps steppy), scene-cut trail clearing, flow-melt,
  echo ghost, generator pigment mix, datamosh.
- Per-band musical response: sub/presence/air onset pulses, per-band spectral
  flux, auto-level, confidence-gated tonality, spectral flatness, ± per-band
  React weights. Still no BPM/beat inference.
- H = clean view (all overlay text hidden).
- 14 new parameters (zoom, shear, drift, flow, mosh, ghost, genMix, strobo,
  postNeon, smear, sortAmt, …) and presets Flow/Nebula/Truchet/VideoMelt/Strobe.

## [5.x] — earlier

See `RESEARCH.md` / `RESEARCH-V2.md` for the V5 architecture, research audit,
and the removed Mandelbrot/BPM history.
