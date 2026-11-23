# NIMB-101

A no-input mixing board simulator for the M-VAVE FM-1, built on
[fm1-base](https://github.com/charlesvestal/fm1-base) and felucca-bsp.

Four channels feed a bipolar stereo feedback matrix. Each strip is
mute/inject → input gain → fixed resonant 3-band EQ → four insert slots →
output gain → pan → matrix. There are no synth voices: the board sings from
its own accumulated noise when loop gain passes unity. Keys strike or mute
channels and give direct access to channels, insert slots, bypass and the four
K1–K4 parameter banks; knobs shape everything.

**Status:** the E2 audio core and board UI are implemented and browser-verified.
The 22 dirt models, the self-contained `PHASE` shifter, and the `LP1` / `DLY1`
inserts all self-oscillate with no key press and render distinct spectra with 0
watchdog events. The remaining catalogue groups (wah/EQ, modulation beyond
phase, reverb, pitch, utility) arrive in later slices; the UI only cycles
implemented effects.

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
`ubuntu-24.04`. Nothing in the browser builds needs them. There is no native C
compiler here, so the host-simulator scripts cannot be run locally; use the
offline render page instead. `ble = false` in `app/fm1.toml`.

## Run the emulator

```
C:\Users\User\fm1\nimb-101\build-web.cmd
C:\Users\User\fm1\nimb-101\build-render.cmd
C:\Users\User\fm1\nimb-101\serve.cmd
```

Open <http://localhost:8000/> in Chrome or Edge and press **Switch on**. Tab
moves through the knobs, buttons and keys; arrow keys turn a knob. The emulator
runs the real `app/app.c` / `engine.c` compiled to WebAssembly.

`build-web.cmd` sets `X0X_FONTSET=terminus` and copies fonts plus the generated
screen-reader word list: the local Pillow wheels have no raqm/FriBiDi, and the
page asks for `/fonts/` and `/words/<hash>.json` when only the emu folder is
served.

## Board controls

| Control | Action |
| --- | --- |
| Keys 1–4 | strike / inject channel 1–4 |
| Keys 5–8 | toggle that channel's mute |
| Keys 9–12 | select channel 1–4 directly; long press opens that channel's MATRIX bank |
| Keys 13–16 | select insert slot 1–4 directly; long press opens that slot's FX bank |
| Keys 17–20 | bypass toggle for slot 1–4; double press opens that slot's FX bank |
| Keys 21–24 | K1–K4 bank: CORE, MATRIX, FX, OUTPUT |
| Keys 25–27 | jump to BOARD, LOOP or DRIFT page |
| SELECT knob, SEL button / LFO button | select channel relatively |
| ALGO knob, FX button / ENV button | select effect slot relatively |
| PRESET knob, OCT− / OCT+ | pick effect in that slot |
| EDIT button (short) | true bypass of that one insert |
| EDIT button (hold ~0.6 s) | toggle K1–K4 between CORE and FX banks |
| GLO button | mute the selected channel |
| K1–K4 in CORE bank | input gain, fixed low / mid / high EQ |
| K1–K4 in MATRIX bank | four sends from the selected source channel |
| K1–K4 in FX bank | the selected effect's four parameters |
| K1–K4 in OUTPUT bank | output, pan, selected channel loop length, drift depth |
| PLAY button | LOOP page: K1–K4 set the four channel loop lengths |
| B_SEQ button | DRIFT page: K1 depth, K2 rate, K3 per-unit noise, K4 4× clipper A/B |
| B_ARP button | tap tempo (transient announcement only) |
| B_REC button | HOLD: ignore new key strikes until pressed again |
| HOME button | reset the feedback state |
| SAVE button | write settings to flash |

The HOME strip shows source/state, gain, EQ, FX 1–4 bypass state, output, pan,
meter/growth and the active K1–K4 bank for each strip. Four horizontal strips
of `240×60` pixels are
blitted four times to fill the 240×240 LCD. There is no persistent BPM readout;
`NIMB-101` appears only on the ~1 s boot splash.

Drift defaults to mains `HUM` at 50 Hz (rate index 7 of
`0, 0.1, 0.5, 1, 5, 10, 25, 50, 60`); the DRIFT page also selects `OU`. Loop
lengths range from 16 to 1024 samples (1–64 ms), defaulting to 251 / 277 / 307 /
337 so the four strips have incommensurate combs.

## Effects

The 25 implemented insert types are:

- **Dirt/preamp (22):** `CLEAN`, `TREBLE`, `SCREAM`, `PONY`, `OD250`, `DIST+`,
  `DS1`, `OCD`, `RODENT`, `HM1`, `SWEDE`, `METAL`, `BROWN`, `GOLD`, `VH4`,
  `PUFF`, `OPUFF`, `FF`, `BENDER`, `PERC`, `OCTFUZZ`, `SUBFUZZ`. `HM1` and
  `SWEDE` are distinct heavy-metal voicings; `PUFF` is the transistor Big Muff
  and `OPUFF` the three-stage op-amp version. `PERC` is the asymmetric
  Harmonic Percolator, `OCTFUZZ` the upper-octave Foxx-style fuzz, and `GOLD`
  the two-LM386 power-amp distortion. Ten dirt topologies (clean boost, treble
  boost, soft op-amp clip, hard clip, transistor fuzz, op-amp fuzz, percolator,
  upper-octave fuzz, sub-octave fuzz and power-amp distortion) and per-model
  coupling / clipping coefficients give each model its own settled pitch and
  character.
  `SUBFUZZ` uses a hysteresis zero-crossing divider (÷2) that tracks the loop;
  `OCTFUZZ` uses rectification to fold energy up an octave instead.
- **Modulation (1):** `PHASE`, a six-stage all-pass shifter with its LFO
  entirely inside the insert. Params are `RATE`, `DEPTH`, `RES`, `TONE`; the
  sweep uses fastmath `fm_tanf` / `fm_sin_turns`, with no libm dependency.
- **E1 inserts (2):** `LP1` (one-pole low-pass) and `DLY1` (packed 12-bit
  delay). `DLY1` time maps to 16–1024 samples so the TIME knob moves the comb
  audibly; its memory still packs 12-bit samples first, then sums to mono.

`NIMB_FX_ORDER` is the PRESET-knob family order. Storage IDs are append-only:
the four new dirt models are IDs 22–25, so existing saved patches and the
companion golden file are unchanged.

Each effect has its own bypass, four parameters and private per-channel,
per-slot state. The first-boot patch uses three inserts: `RODENT` on ch1,
`DLY1` on ch2 and `SUBFUZZ` on ch3; ch4 is empty.

Clipping stages can run 4× oversampled with a 9-tap decimator (DRIFT page K4);
this is the user-selectable aliasing rule. The rest of the graph stays at 16 kHz.

## Audio design

- Internal graph: 16 kHz, signed 12-bit Q11 loop state with TPDF dither and
  first-order noise shaping; quantisation happens only at storage boundaries.
  The output is Catmull–Rom resampled to the FM-1's fixed ~44.1 kHz / Q23
  stereo, then reconstruction-filtered and limited outside the loop.
- Every board stage and every active insert adds its own coloured noise. The
  loop only sings when gain passes unity; below that the board is hissy, not a
  silent fixed whistle. There is no waveshaping stabilizer: per-channel peak
  regulation is a gain envelope, so the resonator's angle (pitch) survives.
- The 3-band EQ stays resonant (Q rises with boost). The loop selects the comb
  tooth where gain passes unity, so EQ, a pedal's tone/filter, delay time and
  channel loop length all move the dominant tone. Loop length shifts it
  essentially continuously (about 5.4 Hz per sample around the default 251).
- Delay memory packs 12-bit samples before mono summing to save pool space.
  304 KiB of the 336 KiB `POOL` is reserved for effect memory. Pool block IDs
  are 1-based because effect state uses `0` as its unallocated sentinel.
- `nimb_engine_watchdog()` catches non-finite state and resets the graph.
  `nimb_engine_growth(ch)` reports 0 hiss, 1 edge, 2 singing from the regulated
  loop envelope, so a deep EQ cut or a low pedal `LEVEL` correctly shows hiss.
  All four strips report singing in the default patch.

## Offline render

<http://localhost:8000/render/render.html> compiles `app/engine/engine.c` with
Emscripten and renders blocks straight to a 16-bit stereo WAV at the FM-1's
physical rate (44,117 Hz), bypassing the audio worklet. Set the length, master,
excitation (`none`, `single`, `periodic`), patch, drift/noise/oversampling and
the four loop lengths, then press **Render WAV**. The status line reports
frames, free pool blocks, watchdog events, peak, RMS, per-second growth and the
>6 kHz hiss share. The seed is deterministic, so renders are reproducible.

Measured acceptance renders (excitation `none`, no key press):

- Firmware default, 6 s: 264,702 frames, 1,167 free pool blocks, 0 watchdog
  events, peak −1.8 dBFS, RMS −8.5 dBFS, growth 0.2 dB over the last seconds.
- 25 isolated models, 3 s each: 0 watchdog events and growth mask 2 (singing)
  for every model. The original 21 keep their distinct settled peaks, with
  `HM1` and `SWEDE` still separate. The four added dirt models measure:
  `GOLD` ~0.63 kHz spectral centroid (0.47 kHz dominant), `PERC` ~1.49 kHz,
  `OPUFF` ~1.97 kHz, and `OCTFUZZ` ~2.81 kHz with its rectified upper octave.
  `DLY1` reserves its delay block in the same matrix; every other slot leaves
  1,215 free pool blocks.
- Loop lengths 247–257 samples on an isolated clean strip: peak glides from
  1448.7 to 1411.0 Hz in ~5.4 Hz steps, 0 watchdog.
- `RODENT` DRIVE −60→120: third harmonic rises from about −37 dB to −9 dB
  relative to the fundamental while the pitch glides ~1497→1470 Hz.
  Its LEVEL controls the singing threshold: hiss at −110 and below, singing
  from −100 upward.
- Channel gain ≤40 leaves an isolated empty strip hissy (growth mask 0); gain
  ≥60 makes it sing (mask 2, or 170 for the four-strip default). Drift
  depth/rate, per-unit noise and the clipper A/B all change the sidebands, hiss
  and RMS without a watchdog event.
- `DLY1` TIME −127…127 gives peaks from 974.8 to 7254.1 Hz; FEEDBACK −127…−70
  pins 5999.3 Hz, and MIX shifts the peak 1448.7→1416.4 Hz. All are 0 watchdog,
  1,167 free pool blocks.

`python tools\analyze_wav.py --channel 3 file.wav` reports RMS, peak / centroid
frequency, top partials, band energies and hiss ratio, so WAVs double as
regression fixtures.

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
`python tools\gen_companion_test.py` from the 164-byte NIM2 settings layout;
never edit that golden file by hand. `tools\analyze_wav.py` (pure stdlib)
measures the offline renders.

## Next work

1. Add later effect groups in slices: wah/envelope/EQ, more modulation, delay,
   reverb, pitch/ring and dynamics/utility. Keep `HM1` and `SWEDE` distinct,
   keep Glitch separate, and expose only implemented IDs.
2. Fill in release metadata, wire up GitHub Actions, tag a version and verify
   on real FM-1 hardware.
