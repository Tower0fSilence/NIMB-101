# NIMB-101

A no-input mixing board simulator for the M-VAVE FM-1, built on
[fm1-base](https://github.com/charlesvestal/fm1-base) and felucca-bsp.

Four channels, a bipolar feedback matrix, and a chain of effects in every loop.
There are no oscillators: the board self-oscillates from its own noise floor,
and gain, resonant EQ and routing decide what it sings. Keys are strike / mute
only — transient perturbations, not the sound source.

**Status:** E2 core verified. The feedback engine self-oscillates with no key
press, the resonant EQ moves the pitch, and all eighteen dirt models plus the
E1 `LP1` / `DLY1` inserts render distinct spectra in the offline WAV page with
0 watchdog events. The board UI and emulator build and run in the browser; the
rest of the catalogue arrives in later E2 slices.

## Layout

```
C:\Users\User\fm1\
  emsdk\                  Emscripten 6.0.10 (pinned, native Windows)
  fm1-base\               platform + simulator, cloned --recursive (felucca-bsp in bsp\)
  fm1-reader\             screen-reader voice for the emulator page
  dl\wasm-binaries.zip    cached Emscripten archive (694 MB)
  nimb-101\               this repository
    app\                  firmware app
      engine\             the feedback core (compiled with -O2 via fm1.toml)
      render\             the offline render wrapper around the same engine.c
      tests\              host-simulator scripts
      web\render\         the offline render page
    build-web.cmd         rebuild the browser emulator
    build-render.cmd      rebuild the offline WAV page
    serve.cmd             serve both on http://localhost:8000/
    tools\                companion golden-test generator, WAV analyser
```

## Installed toolchain (all native Windows 11 Pro, no WSL / Ubuntu)

| Tool | Version | Location |
| --- | --- | --- |
| Python | 3.12.10 | `%LOCALAPPDATA%\Programs\Python\Python312` |
| Pillow | 11.3.0 | same Python |
| Git | 2.50.0 | system |
| Emscripten | 6.0.10-git | `C:\Users\User\fm1\emsdk` |
| fm1-base | 2bb8e74 | `C:\Users\User\fm1\fm1-base` |
| felucca-bsp | 2bd9dbe | `...\fm1-base\bsp` |
| fm1-reader | 4858f29 | `C:\Users\User\fm1\fm1-reader` |

The JieLi toolchain and AC79 SDK are deliberately **not** installed locally:
they are Linux-only, and firmware releases are built by GitHub Actions on
`ubuntu-24.04` with `tools/setup_toolchain.sh`. Nothing in the browser build
needs them. There is no native C compiler either, so the host simulator scripts
are written but cannot be run here; use the offline render page instead.

## Run the emulator

```
C:\Users\User\fm1\nimb-101\build-web.cmd
C:\Users\User\fm1\nimb-101\build-render.cmd
C:\Users\User\fm1\nimb-101\serve.cmd
```

Open <http://localhost:8000/> in Chrome or Edge and press **Switch on**.
Tab moves through the knobs, buttons and keys; arrow keys turn a knob.

`build-web.cmd` sets `X0X_FONTSET=terminus`, copies the platform fonts and the
generated screen-reader word list next to the page. All three are needed in
this environment:

- The Windows Pillow wheels here have `HAVE_RAQM = False`, so the default
  `barlow` font set fails in `gen_font.py` (it needs FriBiDi for tabular
  figures). The `terminus` set uses BDF pixel fonts and needs no shaping.
- The emulator page asks for `../fonts/fonts.css` and `/words/<hash>.json`;
  copying them into `app\build\emu` makes both resolve when only that folder is
  served.

The emulator's audio is the real `app_render()` from a WebAssembly build of
`app/app.c`, so what you hear is the same graph the firmware will run.

## Board controls (E2)

| Control | Action |
| --- | --- |
| Keys 1–4 | strike / inject channel 1–4 |
| Keys 5–8 | toggle that channel's mute |
| SELECT knob, SEL button / LFO button | select channel |
| ALGO knob, FX button / ENV button | select effect slot 1–4 |
| PRESET knob, OCT− / OCT+ | pick effect in that slot |
| EDIT button (short) | true bypass of that one insert |
| EDIT button (hold ~0.6 s) | open the effect's four parameters on K1–K4 |
| GLO button | mute the selected channel |
| K1–K4 knobs | input gain, fixed low / mid / high EQ |
| K1–K4 in parameter mode | the selected effect's four parameters |
| HOME button | reset the feedback state |
| ARP button | tap tempo |
| REC button | HOLD: ignore new key strikes until pressed again |
| SAVE button | write settings to flash |

Per strip: mute/inject → input gain → fixed 3-band EQ → FX 1–4 → output gain →
pan → stereo 4×4 feedback matrix. The EQ is before the inserts. Each effect has
its own bypass flag and parameters; state is private per channel and slot.

The dirt group is `CLEAN`, `TREBLE`, `SCREAMER`, `KLON`, `RODENT`, `DS1`,
`DIST+`, `OD250`, `OCD`, `HM1`, `CHAINSAW`, `METAL`, `BROWN`, `VH4`, `MUFF`,
`FACE`, `BENDER`, `SUBFUZZ`, followed by `LP1` and `DLY1`. Five shared
topologies cover the eighteen models: clean/treble, soft clip, hard clip,
multi-stage fuzz and the sub-octave fuzz. There is no oversampling, so
high-gain models alias at the 16 kHz internal rate by design.

The tempo and HOLD state are live controls only: tap tempo stays in the saved
settings, but neither is shown on the normal screen. `NIMB-101` appears only on
the power-on splash.

## Offline render

<http://localhost:8000/render/render.html> compiles `app/engine/engine.c` with
Emscripten and renders blocks straight to a 16-bit stereo WAV at the FM-1's
physical rate (44,117 Hz), bypassing the audio worklet. Set the length, master,
excitation (`none`, `single`, `periodic`) and patch, then press **Render WAV**.
The status line reports frames, free pool blocks, watchdog events, peak, RMS,
per-second growth and the >6 kHz hiss share. The noise seed is deterministic,
so renders are reproducible.

Measured acceptance renders (excitation `none`, no key press):

- Firmware default, 10 s: 441,170 frames, 1,168 free pool blocks, 0 watchdog
  events, peak −0.5 dBFS, RMS −5.8 dBFS. A sustained 1,276 Hz tone with
  incommensurate partials at 1,077 / 1,476 Hz (beating), hiss ratio −17.3 dB.
- No inserts, 5 s: 1,216 free blocks, 0 watchdog events, peak −2.7 dBFS,
  RMS −8.9 dBFS: a clean 894 Hz tone, hiss ratio −63 dB. Cutting the mid EQ to
  −40 drops the loop below unity gain and the board falls silent (RMS −67
  dBFS); boosting it moves the tone to 1,309 Hz. The EQ is a pitch control.
- All 18 dirt models render 3 s each with 0 watchdog events and distinct
  spectra; every RODENT parameter measurably moves level, centroid or hiss.

`python tools\analyze_wav.py file.wav` reports RMS, peak / centroid frequency,
top partials and band energies, so the WAVs double as regression fixtures as
the catalogue grows.

## Engine notes

- Internal graph: 16 kHz, signed 12-bit Q11 loop state with TPDF dither and
  half-error noise shaping; quantisation happens only at storage boundaries.
  Delay memory packs 12-bit samples first, then sums to mono, to maximise what
  fits. The four loop delays are 251 / 277 / 307 / 337 samples.
- A permanent per-channel coloured-noise seed keeps the loops excited, so the
  board sings with no key press. Keys inject short damped bursts that perturb
  the running tone. The seed is fixed (`0x4E494D31`) for reproducible renders.
- The fixed 3-band EQ is resonant: each band's Q rises with boost, and the
  loop only sings where its gain passes unity, so the EQ is the main pitch
  control. A 600 Hz two-pole bandwidth filter inside the loop (at 16 kHz)
  stops dirt harmonics locking the board onto an ultrasonic whistle.
- Output: Catmull–Rom resample to the FM-1's fixed ~44.1 kHz / Q23 stereo,
  followed by a reconstruction filter and limiter. The device format cannot be
  changed; 16 kHz / 12-bit exist only inside the loop.
- 304 KiB of the 344 KiB `POOL` is reserved for effect memory; the rest is
  headroom. The 240×48 canvas costs 23 KiB of `.bss`, not pool. `draw()` reuses
  that strip for five bands at y = 0/48/96/144/192, so the whole 240×240 LCD is
  readable with large fonts without taking delay memory away from the effects.
- Dirt models run in the same 16 kHz, 12-bit loop. Five topologies and a
  per-model coefficient table keep eighteen named pedals small: one-pole
  pre-emphasis and tone filters, a hard/soft clipper, a two-stage fuzz, and a
  hysteresis ÷2 divider for `SUBFUZZ`. No oversampling is used.
- `nimb_engine_watchdog()` catches non-finite state and resets the graph.

## App settings (`app\fm1.toml`)

```toml
name = "nimb-101"
id_prefix = "FM-1_101"
usb_manufacturer = "NIMB"
usb_product = "NIMB-101 FM-1"
o2 = ["engine/*.c"]
ble = false
companion = true
```

`repo`, `install` and `screenshot` are still template placeholders. A release
build needs them filled in; emulator builds only warn.

## Tests

`app\tests\basic.txt` and `screens.txt` are host-simulator scripts for when a
native toolchain is available. `companion.txt` is generated by
`python tools\gen_companion_test.py` from the compiled settings layout (148
bytes, bpm 100), so its golden SysEx frames stay exact as the struct evolves.
`tools\analyze_wav.py` (pure stdlib) measures the offline renders: RMS, peak /
centroid frequency, top partials, band energies and hiss ratio.

## Next work

1. **E2 — the rest of the catalogue.** Add the remaining groups in slices:
   wah/envelope/EQ, modulation, delay, reverb, pitch/ring, dynamics/utility.
   The UI only cycles implemented effects, so each slice grows the list without
   exposing dead IDs. Shutter and Glitch stay separate; Glitch is its own
   effect. Tap tempo only where it helps — not reverbs. Keep spring as one
   reverb choice among several.
2. **E3 — UI.** BOARD (4 strips), MATRIX (4×4), CHAIN (4 slots), FX EDIT, PATCH.
3. Only then: fill in the release metadata, wire up GitHub Actions, tag a
   version and flash a real FM-1.
