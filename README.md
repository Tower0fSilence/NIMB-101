# NIMB-101

Pocket-sized no-input mixing board. No instruments. 101 stompbox-inspired effects. Endless feedback. Thousands of sonic combinations. Built for harsh noise and drone.

**Beta:** NIMB-101 is beta firmware. Expect rough edges and changes between builds, and back up your settings before experimenting. Installed and tested on real FM-1 hardware — everything working as expected so far; bug reports welcome.

A no-input mixing board simulator for the M-VAVE FM-1, built on
[fm1-base](https://github.com/charlesvestal/fm1-base) and felucca-bsp.

**Install:** [Install](https://Tower0fSilence.github.io/NIMB-101/install/) ·
[Backup & restore](https://Tower0fSilence.github.io/NIMB-101/backup/) ·
[Cheat sheet](https://Tower0fSilence.github.io/NIMB-101/cheat/) ·
[Browser emulator](https://Tower0fSilence.github.io/NIMB-101/emu/) ·
[Manual](https://Tower0fSilence.github.io/NIMB-101/manual/)

Each of the four strips feeds only its own stereo feedback loop:
mute → input gain → fixed resonant 3-band EQ → four insert slots →
output gain → pan → private loop. In short: **4 channels, each with 4 effect
slots (16 inserts total), plus a bipolar 4×4 monitor matrix** that routes every
finished strip to the left/right mix. The bipolar 4×4 matrix is a post-loop monitor
router: it chooses each finished strip's contribution to the left and right mix,
not another strip's input. There are no synth voices: the board sings from its
own accumulated noise when loop gain passes unity. The mixer is deliberately
virtual analogue with four identical strips — one common set of component
tolerances, internal loop clock, BBD bandwidth, noise seed and send trims —
so identical settings behave identically on every channel and the bare
strips sing in unison. Stored panel values are unchanged.
White keys select the 16 inserts, black keys open the dedicated CORE and
OUTPUT pages, and the FX button opens the effect catalogue; knobs shape
everything.

**Status:** the 32 kHz strip / 44.1 kHz main-out Q15 audio core and board UI are implemented and
browser-verified. The final NIM4 catalogue has 102 selectable entries - 101 real
effects plus `NONE` - 110 ID slots from append-only IDs `0..109`: 19 of the original 20 named
effects and 82 evidence-backed appended modes. `FX_INFO` has 110 entries and the
mapping register has 102 numbered rows. `NIMB_FX_PARAMS = 8` is a hard cap; each
insert stores eight signed control bytes, uses at most seven real printed
controls and marks unused positions `NO-OP`. The NIM4 settings object is 228
bytes with magic `0x4E494D34` and 16 slots × 8 parameters; four full USER preset
snapshots live in a separate `OBJ_USER` store object, not inside settings or the
companion file. The newest appended IDs 99..108 are SL-2 SLICER, SG-1 Slow Gear,
Shallow Water, original Mu-Tron III, AW-2, Small Stone reissue, PH-2, CE-1,
DD-5 Mode 6 REVERSE and RV-7 TYPE=REVERSE. Unsupported `SWEDE`, `BROWN`, `VH4`,
`BENDER`, `LP1`, `NS2MUTE` and `TSPRTANK` IDs stay reserved for patch
compatibility but are no longer selectable. The full source register is
[app/docs/EFFECT_REFERENCES.md](app/docs/EFFECT_REFERENCES.md). The factory patch
(blank desk: empty slots, OUT volumes 0) reports growth mask 170 — all four
bare strips singing; the
current 29 s render uses post-loop transformer
saturation, load-dependent supply droop and a gentle overload knee, rare
contact defects, 80 Hz + 60 Hz rumble highpasses, a 2.4 kHz presence peak,
a 12 kHz console bandwidth and no output-only noise source. Board, insert and
Q15 noise all enter a strip before its effects and are coloured by those effects
on later loop passes; the monitor only sums and filters. The reworked core
reads each loop at a true fractional age and reads modulated delays relative
to their write heads, so stored loop lengths and chorus/vibrato delays mean
what they say. The same effects in a different slot order do change the
sound; moving one lone effect between empty slots does not. Nine
isolated high-pass / low-output dirt models still decay to hiss at the factory isolated
test point and need more input gain or a different comb to sustain. The separate
instruction-set `fm1-emu` page and its
web test suite were also checked (78 pass, 0 fail), with no source-level
incompatibility found; booting NIMB there needs an installable `.fwsc`, which is
not available locally or published. Final measured evidence is in
[VERIFICATION.md](VERIFICATION.md); hardware CPU peak and glitch-free FM-1 audio
are still the pre-commit gate.

## Visual system

The device screen, the browser emulator and the offline renderer use one fixed
palette derived from the attached music-project logo: `#0C0914` ground,
`#141024` wells, `#312359` rules, `#7B7495` labels, `#ADCBD3` values and
`#D678D8` selection. It is local to NIMB-101: the FM-1 `THEME` cannot recolour
the instrument. The home screen is a vertical four-channel mixer drawn like
hardware (2-bit style): one column per channel with PAN and LOW/MID/HIGH EQ
knobs, a VOL vertical fader and a level bar; the header shows the current
K1–K4 bank meanings or the latest control announcement. White keys open the
separate EFFECT page showing only slot, effect name and its controls. The
full state also remains in the screen reader.
Short `HOME` returns to that vertical mixer home screen from anywhere;
pressing it again there opens the detailed MIXER page: a single full-screen
page for the selected channel with the same big-value grid style as the
EFFECT page, showing all mixer parameters at once (LOW/MID/HIGH/VOL +
GAIN/PAN/LOOP/MUTE in two rows; K1–K4 edit the bright row, long `EDIT`
swaps the active row). On both
mixer pages SELECT changes channel, ALGO is pan and PRESET is input gain. The
selected channel is outlined in magenta on the home screen.

![BOARD](app/docs/img/screen-ready.png) ![FX controls](app/docs/img/screen-params.png) ![Mixer](app/docs/img/screen-mixer.png)

The emulator gets this styling through `app/web/emu/index.html`, an app-owned
override of the platform page. The render page keeps the same variables and
cache token `n4zero30`; earlier `n4zero3`–`n4zero29`, `n4clear9`, `n4defeq1`,
`n4clear1`–`n4clear8`,
`n4char16`, `n4full7` and `n4vis`/`n4iso` renders are historical evidence only. The render
page defaults now match the shipped first-boot patch, so its "Firmware default"
measurement is not a separate EQ/loop override.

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
| Node.js | 26.13.1 | system (for the external `fm1-emu` web tests) |

Rust/cargo is not installed, so the external emulator's two WASM-dependent JIT
tests were skipped while its other 78 web tests passed.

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
| White keys 1–16 | select one of the 16 inserts; short press opens the EFFECT page for it, long press (~0.6 s) toggles bypass |
| Black keys 1–4 | select channel 1–4 (CORE bank); jump back to BOARD bank |
| Black keys 5–8 | low, mid, high, out (CORE / K1–K4); jump back to BOARD bank |
| Black keys 9–11 | input gain, pan, selected channel loop length (OUTPUT / K1–K3); jump back to BOARD bank |
| SELECT knob | cycle inside the current effect type (one step per detent); on home/mixer pages: select channel |
| SEL / LFO buttons | previous / next channel on every page, including FX and MIXER |
| ALGO knob | select effect slot relatively; on home/mixer pages: selected channel pan |
| ENV button (short) | randomize the visible page |
| ENV button (hold ~0.6 s) | select the previous effect slot |
| OCT− / OCT+ | FX pages 1 / 2, not effects |
| PRESET knob | flat walk through `NIMB_FX_ORDER`; on home/mixer pages: selected channel input gain |
| FX button | open the effect catalogue; press again (or short EDIT) to assign to the first empty slot |
| EDIT button (short) | true bypass of that one insert; on USER, load the selected snapshot |
| EDIT button (hold ~0.6 s) | toggle CORE/FX bank on BOARD; on USER, load the selected snapshot |
| GLO button | mute the selected channel |
| K1–K4 in CORE bank | input gain, fixed low / mid / high EQ |
| K1–K4 in MATRIX bank | four sends from the selected source channel |
| K1–K4 on the EFFECT page | four real controls from page 1 or 2 (NO-OPs skipped); empty page 2 shows `PAGE 2 EMPTY` |
| K1–K4 in OUTPUT bank | output, pan, selected channel loop length; K4 is unused (drift stays on DRIFT) |
| PLAY button | LOOP page: K1–K4 set the four channel loop lengths |
| B_SEQ button | DRIFT page: K1 depth, K2 rate, K3 per-unit noise, K4 2× clipper A/B |
| B_ARP button | tap tempo (transient announcement only) |
| B_REC button | panic mute: short press mutes every channel and the main out, long press unmutes everything |
| HOME button (short) | return to the home mixer; again on home: detailed MIXER page |
| HOME button (long) | reset all settings to defaults |
| SAVE button (short) | commit the current channel into settings |
| SAVE button (long) | commit all settings and open USER |

White keys are channel-major, matching the four screen strips:

```text
        FX1  FX2  FX3  FX4
CH1     W1   W2   W3   W4
CH2     W5   W6   W7   W8
CH3     W9  W10  W11  W12
CH4    W13  W14  W15  W16
```

Opening a new insert or changing the effect returns to FX page 1 and loads
`nimb_fx_defaults()`. Family browsing is provisional: the SELECT knob cycles
inside DRIVE, REVERB, DELAY, PHASER, MOD, RING, UTILITY or SLICE, while PRESET
stays flat through `NIMB_FX_ORDER`. Knob acceleration is ±1 for the first turn
or after 120 ms or more, ±2 under 120 ms and ±4 under 60 ms; two-state toggles
(`MOMENTARY`, `SQ/SI`, `HI/LO`, `PAN/TREM`, `VIBE`, `FILTER MATRIX`, `HP/LP`,
`TONE SW`, `OCTIVE`, etc.) change once per press regardless of acceleration.
A short ENV randomizes the visible page (FX chooses a real type plus its
active-page controls), keeps bypass flags, returns FX to page 1 and never writes
flash; long ENV keeps the old slot-step action. `OBJ_USER` holds four full NIM4
snapshots as a separate store object.

The HOME strip shows source/state, gain, EQ, FX 1–4 bypass state, output, pan,
meter/growth and the active K1–K4 bank for each strip. The MIXER page is a
virtual-analogue view of the same graph — sends, gain, EQ, output, pan, loop and
drift — not a digital console emulation. Four horizontal strips of `240×60`
pixels are blitted four times to fill the 240×240 LCD. There is no persistent
BPM readout; `NIMB-101` appears only on the ~1 s boot splash.

Drift defaults to the 0.5 Hz `OU` stochastic walk (rate index 2 of
`0, 0.1, 0.5, 1, 5, 10, 25, 50, 60`); the DRIFT page also selects mains `HUM`.
Loop lengths range from 32 to 3072 samples (0.7–69.6 ms), defaulting to the
stored value 420 samples on every strip. The common fixed clock factor turns
that into a 319-sample line and a comb near 138 Hz: shorter loops left the
lowest tooth at ~250 Hz, then ~160 Hz, and in both cases the sound stayed
thin no matter the EQ. All four strips are identical circuits with identical
factory panels, so at identical settings they sing the same tooth in unison.
NIM2/NIM3 (164-byte) patches migrate to NIM4
(228-byte) on
load; NIM2 loop lengths are doubled.

## Effects

There are 102 selectable insert types: 101 real effects plus `NONE`, with 110
`FX_INFO` entries and 102 numbered rows in the mapping register. Every control
name and order is tied to a named hardware mode in
[app/docs/EFFECT_REFERENCES.md](app/docs/EFFECT_REFERENCES.md); absent controls
are shown as `NO-OP`. Each effect stores eight signed control bytes but exposes
only its real printed controls: at most seven are used. K1–K4 show four at a
time on FX page 1 or 2.

- **Dirt/preamp (18):** `CLEAN`, `TREBLE`, `SCREAM`, `PONY`, `OD250`, `DIST+`,
  `DS1`, `OCD`, `RODENT`, `HM1`, `METAL`, `GOLD`, `PUFF`, `OPUFF`, `FF`, `PERC`,
  `OCTFUZZ` and `SUBFUZZ`. Their IDs and calibrated model trims are unchanged.
  `CLEAN` is the single-op-amp MXR M133 Micro Amp, `RODENT` pins the Pro Co RAT2,
  `HM1` pins Boss HM-2W Standard, `PUFF` pins the Triangle/V1 Big Muff and
  `OPUFF` the current V5-style Op-Amp Muff. `HM1` is the only reachable home of
  the former all-controls-max `SWEDE` preset; `OCD` has no split.
- **Reverb (36):** eight Boss RV-6 modes, seven TC Hall of Fame 2 modes, six Red
  Panda Context V1 modes (`BLEND`, `DELAY`, `DECAY`, `DAMPING`), eleven Line 6
  Verbzilla modes, Fender '63 Reverb / 6G15 (`FENDER63`, ID 87), the two
  spring-tank slots `TSPRSHORT`/`TSPRLONG` and DigiTech RV-7 `TYPE=REVERSE`
  (`RV7REV`, ID 108). `MODE/TYPE` is always consumed by the slot; Verbzilla
  `TRAILS` is a physical OFF/ON switch stored as one control, not a mode ID.
- **Phaser (11):** `PHASE` (MXR Phase 90), seven Boss PH-3 `STAGE` modes, MXR
  `PH45`, MXR `PH100` and appended `PH2` (Boss PH-2 `RATE`, `DEPTH`,
  `RESONANCE`, `MODE` I/II). The two- and four-stage MXR circuits have only
  `SPEED`; PH-3 `INTENSITY` stays stored on the Phase 100 and `STAGE` is the
  append-only split.
- **Flanger and modulation:** three Boss BF-3 `MODE` slots (digital CODEC/MN101C;
  `MOMENTARY` is footswitch behaviour on the Standard tone, not a mode ID),
  eight Line 6 M13 v2.0 unified Rev B models (`Barber Pole`, Pattern Tremolo
  with `PATTERN STEP 1..4`, `Tri-Chorus`, `Ring Mod`, `Freq Shifter`, `Rotary
  Drum`, `Rotary Horn`, `Dimension`), plus the named analogue chorus/vibrato/wah/
  tremolo/octave models and appended `SWATER`, `AW2`, `SMALLSTONE` and `CE1`.
- **Ring modulation (2):** `RM102` (Moog MF-102, LO 0.6–80 Hz / HI 30 Hz–4 kHz)
  and `RMRR` (Randy's Revenge, LO 0.5–45 Hz / HI 18 Hz–2.4 kHz). `SQUARE-SINE`,
  `LO-HI`, `SQ/SI` and `HI/LO` are stored function or range switches, not extra
  slots; these are the only ring-modulation inserts.
- **Dynamics, utility and slice:** `CS3`, `NS2RED`, `OC2`, appended
  `SG1SLOWGEAR` and `SL2SLICER`. `NS-2` `REDUCTION`/`MUTE` is a real mode split,
  but the `NS2MUTE` slot is retired and old patches migrate to `NS2RED`;
  `PN-2` `PAN/TREM` is a function switch.
- **Time (3):** `DLY1`, the Boss DM-2: `REPEAT RATE`, `INTENSITY` and
  `ECHO VOLUME`; 20–300 ms BBD-style dark echo, 9,600 Q15 samples per insert.
  `DD8GLT`, the Boss DD-8 GLT mode: `TIME`, `FEEDBACK`, `E.LEVEL` and `CARRYOVER`;
  10–400 ms panel range, clamped to 12,800 Q15 samples / 290 ms at 44.1 kHz so
  sixteen inserts fit the pool. `DD5REV`,
  Boss DD-5 Mode 6 `REVERSE`: `E.LEVEL`, `F.BACK`, `D.TIME`; a bounded two-block
  reverse window, not 2 s per insert or bit-identical DSP.
- **Appended IDs 99..108:** `SL2SLICER` (`TYPE`, `VARIATION`, `ATTACK`, `DUTY`,
  `BALANCE`; no TEMPO), `SG1SLOWGEAR` (`Sens`, `Attack`; no TEMPO), `SWATER`
  (`RATE`, `DAMP`, `DEPTH`, `LPG`, `MIX`, `VOLUME`; a K-field/BBD tape-flavour
  modulator, not a tape echo, no jumpers/trims), `MUTRON3` (`MODE` LP/BP/HP,
  `PEAK`, `GAIN`, `RANGE` LO/HI, `DRIVE` UP/DN; no reissue LEVEL), `AW2`
  (`RATE`, `DEPTH`, `MANUAL`, `SENS`), `SMALLSTONE` (`RATE`, `COLOR`), `PH2`
  (`RATE`, `DEPTH`, `RESONANCE`, `MODE` I/II), `CE1` (`INPUT SENSITIVITY`,
  `LEVEL CONTROL`, `CHORUS INTENSITY`, `VIBRATO DEPTH`, `VIBRATO RATE`,
  `CHORUS/VIBRATO` — one two-state switch, not separate IDs; `DIRECT LEVEL` and
  `EFFECT LEVEL` are rejected), `DD5REV` (DD-5 Mode 6, no TEMPO/BPM) and
  `RV7REV` (RV-7 `TYPE=REVERSE`, internal `TAILS` switch). No shutter hardware
  with the requested panel was found; Boss SL-2 SLICER is the accepted
  named-digital substitute.
- **Empty (1):** `NONE`, with eight explicit `NO-OP`s.

`NIMB_FX_ORDER` is the flat PRESET-knob order with 102 active entries; the
SELECT-knob type browser groups effects by player-facing type — DRIVE (6),
DISTORTION (6), FUZZ (6), REVERB (36), DELAY (3), TIME MOD (33), PITCH MOD
(1), FREQ MOD (4), DYNAMICS (3), FILTER (3), plus `NONE` — and the EFFECT
and MIXER headers show the selected slot's type, with `BYP` when bypassed
(home screen: one slot square per slot, bright = active, crimson = bypassed;
the whole EFFECT page turns crimson while the selected slot is bypassed).
Bypass is true bypass: with every insert bypassed the bare desk loop still
sings (measured identical to removing all inserts), so `GLO` mute, OUT or
GAIN are the ways to silence a strip.
Storage IDs remain append-only across `0..108`: IDs `0..98` are
unchanged and 99..108 are appended. `SWEDE` (11), `BROWN` (13), `VH4` (14),
`BENDER` (17), `LP1` (20), `NS2MUTE` (86) and `TSPRTANK` (97) are reserved and
not selectable. Old `SWEDE` patches migrate to an all-controls-max `HM1`,
`NS2MUTE` to `NS2RED` and `TSPRTANK` to `TSPRSHORT`; the remaining retired IDs
become `NONE`.

Evidence tiers are exact analogue hardware → named digital hardware →
plugin-only cross-check; generic names are rejected. No component-for-component
analogue/digital emulation is claimed: appended effects are virtual-analogue
interpretations with exact panel controls and the cited evidence.

Each effect has its own bypass, eight stored controls and private per-channel,
per-slot state. The four channel strips are identical circuits with identical
factory panels. The first-boot patch is a blank desk: every slot `NONE`,
every channel volume (OUT) at 0, every gain `0`, pan `0`, EQ
`0/0/0` and loop `420`, so raising the gain brings the bare loops up in unison until inserts
are patched in. New effects do not change
`MODEL_BOOST[]`, the growth constant, `insert_small_gain()` numbers, or the
existing nine decaying dirt models. Reverb and modulation effects borrow a
shared 4,096-byte Q15 line bank from the reserved effect pool. DD-8 GLT uses its
own 25,600-byte Q15 line, which is 12,800 samples / 400 ms at 32 kHz; the
panel's 400 ms maximum fits the pool at the strip rate. If the pool is
exhausted, the insert hard-wires instead of clipping.

Clipping stages can run 2× oversampled with a 9-tap 64→32 kHz decimator
(DRIFT page K4); this is the user-selectable aliasing rule. The strips run
at 32 kHz and the finished monitor bus is interpolated to the 44.1 kHz main out.

## Audio design

- Internal graph: strips at 32 kHz, signed 16-bit Q15 loop state with TPDF
  dither and first-order noise shaping; quantisation happens only at storage
  boundaries. Strip ticks are linearly interpolated to the 44.1 kHz main out
  in the render loop, then a gentle two-stage 16.5 kHz output pair plus four
  flat stages tames the top before Q23 scaling.
- Isolation: each strip reads only its own loop and its diagonal self send.
  The 4×4 matrix is read after the loop regulator and routes finished strips to
  the stereo monitor bus; it never cross-feeds another strip's input. That was
  the cause of the old "looping" sound: a shared return bus plus 4×4 feedback
  coupled all four strips into one oscillator.
- Every board stage and every active insert adds its own coloured noise. The
  loop only sings when gain passes unity; below that the board is hissy, not a
  silent fixed whistle. There is no waveshaping stabilizer inside a loop:
  per-channel peak regulation is a gain envelope, so the resonator's angle
  (pitch) survives.
- The finished monitor sum, not any loop, goes through a gentle asymmetric
  ADAA-style transformer with a fixed bias and one-state magnetic memory. Each
  strip has load-dependent supply droop (at most about 2 dB, following its own
  peak) and a gentle overload knee; there is no random collapse or imposed
  register jump. Rare one-sided contact impulses model wiper crackle as
  events, not a continuous hiss bed. All of that state is post-loop or private
  to one strip; no cross-strip feedback was added.
- The 3-band EQ is hardware-fixed on every channel (shelf/peak/shelf,
  gain-only knobs, F and Q never move), centred on the loop's energy: LOW
  shelving at 200 Hz, MID peaking at 800 Hz with Q = 0.9, HIGH shelving at
  6.5 kHz, each ±15 dB pre-insert plus a half-throw post-insert trim so the
  mixer EQ shapes the final spectrum even through saturating inserts (the
  textbook Mackie 80 Hz / 2.5 kHz / 12 kHz points measured near-inaudible
  on this loop at full swing). The fixed tilt (identical on every strip)
  keeps the default patch tonal without normalising the player's EQ/pan/
  matrix gains away: the insert makeup uses a fixed factory reference, so
  desk controls move the real loop gain. Loop length shifts a comb tooth
  roughly 40 Hz per millisecond at 44.1 kHz; the first-boot stored loop is
  420 samples on every strip, with the LOW shelf boosted (+15) under the
  138 Hz fundamental. The fixed sub shelf and low-mid body peak run on
  both sides of every strip.
- Loop and delay memory store plain 16-bit samples before mono summing.
  304 KiB of the 336 KiB `POOL` is reserved for effect memory; a single `DLY1`
  costs 4 KiB instead of the old 12 KiB. Pool block IDs are 1-based because
  effect state uses `0` as its unallocated sentinel.
- `nimb_engine_watchdog()` catches non-finite state and resets the graph.
  `nimb_engine_growth(ch)` reports 0 hiss, 1 edge, 2 singing from the regulated
  loop envelope, so a deep EQ cut or a low pedal `LEVEL` correctly shows hiss.
  The final default (blank-desk) patch reports growth mask 170; its long
  29 s render swells in over ~2 s then holds steady (+6.0 dB first-to-last
  window, all of it the start-up swell) and produces
  no watchdog event.

## Offline render

<http://localhost:8000/render/render.html> compiles `app/engine/engine.c` with
Emscripten and renders blocks straight to a 16-bit stereo WAV at the engine's
44,100 Hz rate, bypassing the audio worklet. Set the length, master,
excitation (`none`, `single`, `periodic`), patch, drift/noise/oversampling and
the four loop lengths, then press **Render WAV**. The status line reports
frames, free pool blocks, watchdog events, peak, RMS, per-second growth and the
>6 kHz hiss share. The seed is deterministic, so renders are reproducible.

Measured acceptance renders (excitation `none`, no key press):

- Firmware default at cache token `n4zero30` (`2×` on, excitation `none`, master
  4096, seed `1304741937`, render page defaults equal to the shipped loops
  `420/420/420/420`, drift depth `25`, rate `2`, `OU` and unit noise `3`;
  every insert slot empty and every OUT volume at 0, all four strips
  identical):
  29 s / 1,278,900 frames, peak −6.6 dBFS, RMS −13.6 dBFS, 1,215 free pool
  blocks, 0 watchdog events, growth mask 170 and status growth +6.0 dB
  (the ~2 s start-up swell; steady −13.4 dBFS thereafter). The
  WAV SHA-256 is
  `A00F46C4AEC4F7064E01374764A4FD17C83625AC0B84B497C4047F2A56B8DF82`.
- Whole-file Welch LTAS (8,192-point Hann, channels' power summed) for that
  bare-desk render is the single in-unison tooth: 280 Hz dominant with its
  harmonic series (840 Hz at −12.6 dB rel. peak, 1394 Hz at −20.5 dB).
  Relative to the 250 Hz–2 kHz core band: 20–60 Hz −83.6 dB, 60–250 Hz
  −48.5 dB, 2–6 kHz −30.5 dB, 6–8 kHz −63.8 dB and 8–16 kHz −72.2 dB; LTAS
  spectral flatness (20 Hz–16 kHz) is below 0.0001. Per-second L/R
  correlation has median 0.997 (identical strips in unison). The 10 ms
  envelope after the first second has standard deviation 0.84 dB (the
  start-up swell), and a second seed (`555001`, RMS −13.6 dBFS, same tooth)
  lands on the same frequencies — modes are set by the common
  circuit/EQ/saturation, not by the seed. (Factory LOW knobs were retuned
  to `15` when the EQ centres moved onto the loop energy;
  at the old 80 Hz shelf a full LOW swing moved the body band by only
  0.4 dB.) The body came from lengthening
  the factory loops so a tooth exists where the LOW shelf transition can
  reach it, lowering the monitor highpasses to 80 + 60 Hz, softening the
  in-loop sub shelf, lowering the preamp knees so saturation fills the
  modes, and running the fixed tilt's sub shelf and low-mid body peak on
  both sides of every strip (they were previously split one per side by a
  stage/side indexing bug); no sub oscillator or output-only body was
  added. The channel EQ is the fixed hardware layout centred on the loop
  energy (200 Hz shelf / 800 Hz peaking Q = 0.9 / 6.5 kHz shelf, gain-only
  knobs on every channel, plus the half-throw post-insert trim) with factory
  knobs retuned for it. This is spectral
  behaviour only; no component-for-component emulation is claimed.
- Full-catalogue runtime sweep (every selectable entry alone on strip 1,
  catalogue defaults, one velocity-127 injection, 8,192 frames): all 102
  finite, 0 watchdog events, minimum 1,115 free pool blocks, and every
  entry in the singing growth state at that operating point. This sweep
  caught and fixed a real bug: the dirt tone stage defaulted to a
  near-DC low-pass coefficient instead of pass-through, which had muted
  CLEAN, TREBLE, SCREAM, PONY, DIST+, OD250, OCD, HM1, METAL, SUBFUZZ
  and OPUFF (tone-switch on) at short time scales. They now measure
  −15.4 to −31.3 dB RMS in the same probe.
- Insert-order probe on the reworked engine, strip 1 audible and the other
  three muted, 6 s each: the same lone RAT in slot 0 and slot 3 produced
  byte-identical WAVs (SHA-256 `FB947733…B832E`, correlation `1.000`).
  RAT → CE-2 and CE-2 → RAT produced different files (correlation about
  `0.000`; both probes decayed to the edge state by 6 s at that operating
  point, unlike the lone RAT). Ordering matters when more than one effect is
  active, while an empty slot is a true no-op.
- A deliberately identical channel patch (all four DM-2 at `40/90/96`, loop
  `397`, loop mix `80/0/0/0/90/70/80`, EQ flat, no excitation) previously locked
  at 100% with correlation +0.996. With the shipped isolation it measures
  correlation +0.717, 0% lock, 11.50 independent peaks/window and entropy 0.452
  at default drift; with drift, noise and oversampling all off it measures
  +0.718, 0% lock, 15.39 independent peaks/window and entropy 0.484. Both
  rendered 0 watchdog events. With the same seed, muting channels 2–4 leaves
  channel 1's loop/debug vector bit-identical (maximum difference `0` over
  160000 ticks); only the shared monitor mix changes.
- Final 102-type structural sweep: 102 active types × 16 bounded parameter
  variants = **1632** configurations, 0 watchdog events, all debug values
  finite, minimum 1115 free pool blocks after apply, maximum growth mask 170.
  Every stored `NO-OP` position is skipped by the UI and parameter-count API;
  unused slots are never exposed as controls.
- Earlier 94-model isolated sweep, 1 s each with a single velocity-100 strike:
  all finite, 0 watchdog events, 1,215 free pool blocks (1,140 for `DLY1`,
  1,115 for `DD8GLT`). At that
  isolated test point 9 models reach mask 2, 2 reach mask 1 and 10 reach mask 0.
  The nine decaying dirt models are `TREBLE`, `SCREAM`, `PONY`, `OD250`,
  `DIST+`, `OCD`, `HM1`, `METAL` and `SUBFUZZ`; `CLEAN` also decays but is a clean
  boost, not a dirt model. Prominent isolated spectral peaks among sustaining
  models include `RODENT` ~1147 Hz, `OPUFF` ~442 Hz, `FF` ~2289 Hz and `GOLD`/
  `PUFF` ~183 Hz.
- Loop length changes remain continuous: at 44.1 kHz one sample moves the comb
  by roughly `44100 / loop²` Hz; near the default 150-sample loop that is about
  2 Hz per sample.
- `RODENT` DRIVE −60→120: third harmonic rises from about −37 dB to −9 dB
  relative to the fundamental while the pitch glides ~1497→1470 Hz.
  Its LEVEL controls the singing threshold: hiss at −110 and below, singing
  from −100 upward.
- Channel gain ≤40 leaves an isolated empty strip hissy (growth mask 0); gain
  ≥60 makes it sing (mask 2; the four-strip default reports 170). Drift
  depth/rate, per-unit noise and the clipper A/B all change the sidebands, hiss
  and RMS without a watchdog event.
- `DLY1` exposes the DM-2's `REPEAT RATE`, `INTENSITY` and `ECHO VOLUME`; the
  fourth slot is an explicit `NO-OP`. All three controls are DSP-audible, one
  insert uses 75 pool blocks, all 16 inserts fit with 15 blocks free, and no
  watchdog event was observed in the structural or render sweeps.

`python tools\analyze_wav.py --channel 3 file.wav` reports RMS, peak / centroid
frequency, top partials, band energies and hiss ratio, so WAVs double as
regression fixtures.

## App settings (`app\fm1.toml`)

```toml
name = "nimb-101"
id_prefix = "FM-1_103"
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
`python tools\gen_companion_test.py` from the 228-byte NIM4 settings layout;
never edit that golden file by hand. `tools\analyze_wav.py` (pure stdlib)
measures the offline renders.

## Next work

1. Hardware CPU/audio gates remain unverified: measure real FM-1 CPU peak
   (<~70%) and glitch-free audio, including `2×`; do not commit or publish until
   those gates pass. No installable `.fwsc` exists and `fm1-emu` cannot boot a
   real release build; the browser status line is host time, not FM-1 CPU.
2. Keep the final-scope structural, render, browser and verifier checks green
   after any further source change; the recorded hashes and counts are for this
   working tree, not a release build.
3. Fill in release metadata, wire up GitHub Actions, tag a version and repeat
   the boot, screen, key/button, save, audio, performance and both flash-chip
   tests on real hardware.
4. Keep `SWEDE` and the other retired IDs reserved; keep Glitch separate.
