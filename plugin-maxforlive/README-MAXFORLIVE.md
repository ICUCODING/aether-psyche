# Aether for Ableton Live 12 via Max for Live (ISF route)

The fastest way to run Aether inside Live today — no compiling. Requires
**Live 12 Suite**, or **Live 12 Standard + Max for Live** (bundled Max 9).

## Option A — ISF host device (5 minutes, recommended)

The file `AetherVisualiser.fs` is an Interactive Shader Format shader with the
same generators as the HTML/JUCE versions (Plasma / Tunnel / Mandala / Cellular /
Flowfield / Truchet, kaleidoscope faces, domain warp, spiral, base zoom, shear,
flow-melt) plus an optional `audioFFT` input and an optional host
video/image input (`vidMix` blends the host's `inputImage` — feed it a camera
or clip via your ISF host and it gets flow-melted + pigment-multiplied into
the picture; black/no-op when the host provides none).

1. Install an ISF host for Live, e.g. **PX-Stream** (free, Live 12.2-tested in
   its README; Windows also needs its VIDDLL/ISF Max packages) or a **Videosync**
   plugin device.
2. Add the host’s device to an **audio track** in Live (PX-Stream: *PX Shader*).
3. Point its shader picker at `AetherVisualiser.fs` (copy it next to the host’s
   shaders folder if it only scans its own).
4. Route audio to that track (the track’s input = your instrument/audio track via
   *Audio From*, or put the device on the master track’s device chain… PX-Stream
   devices sit on tracks and take the track signal; for master-wide visuals use
   its routing docs). Enable **monitor In** so it hears signal while playing.
5. Turn **Audio Reactivity** up; automate `faces/warp/tunnel` from Live
   automation lanes — they appear as normal device parameters.

Output: PX-Stream/Videosync can stream the render out via **Syphon (mac) /
Spout (Windows)** to Resolume, TouchDesigner, OBS, or a second window/fullscreen.

## Option B — your own minimal Max for Live device

If you’d rather own the `.amxd`:

1. In Live: *Create a Max Audio Effect* (Max for Live ▸ Max Audio Effect) on a track.
2. Open it in the Max editor. Keep `plugin~ → plugout~` for clean audio pass-through.
3. Tap the audio with `jit.catch~ 2` → `fft~` (analysis only; never in the audio path).
4. Build the render: `jit.world @rendercontext` (or `jit.pwindow` for a quick
   preview) ← `jit.gl.shader AetherVisualiser.fs`-style shader on a `jit.gl.plane`,
   quad driven by `jit.gl.render`.
5. Drive it from the FFT: `fft~` magnitudes → `jit.matrix`/`jit.gl.shader`
   uniforms (bass/mid/high scalars) → the shader’s `audioReact` path.
6. Presentation mode: one `live.numbox` per INPUT in the `.fs` header
   (set Range + Initial in the Inspector), prefixed by `prepend <name>` into the
   shader/ISF abstraction. **Freeze** the device before sharing (Catalogue ▸
   Freeze) so paths resolve on other machines.

Cycling ’74’s “Creating Videosync Plug-ins in Max for Live” tutorial walks
exactly this live.numbox-per-parameter pattern.

## Honest limitations

- **No feedback trails in ISF form.** ISF has no standard persistent-buffer
  input, so this port is stateless (the HTML/JUCE Big versions keep the trails).
  Some hosts/patches fake it with a second pass — possible future work.
- Jitter rendering is OpenGL (deprecated on macOS, runs via Metal translation);
  fine at 1080p, watch GPU on integrated graphics, prefer Eco-sized windows.
- The optional `audioFFT` ISF input: hosts that don’t connect it deliver black,
  so `bass/mid/high = 0` and the visuals still animate from `TIME` + your
  automation. PX-Stream injects FFT as matrix inputs (`fftImage/fttuImage` in
  its docs) rather than ISF `audioFFT` — with PX-Stream, drive `audioReact`
  bands by patching its FFT devices to the shader host’s audio inputs per its
  manual, or simply automate parameters.

## Which route should you actually use?

| Goal | Route |
|---|---|
| Visuals *inside* Live, zero build | **This ISF file + PX-Stream/Videosync** |
| A real `.vst3/.component` that any DAW loads | `../plugin-juce/` (compile once — see main guide) |
| Full feedback trails + recording + projector | `../Aether-V5-ThreeJS.html` + loopback cable (main guide, Route C) |
