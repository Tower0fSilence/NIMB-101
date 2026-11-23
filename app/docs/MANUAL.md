# NIMB-101

NIMB-101 is a no-input mixing board for the M-VAVE FM-1. There is no synth
voice: four channels feed a stereo feedback matrix, each channel has a fixed
resonant 3-band EQ and four effect inserts, and the sound is whatever the loops
do with their own accumulated noise. Keys only strike or mute a channel;
everything else is knob-driven.

The name appears only on the ~1 s power-on splash. There is no permanent BPM
readout; tapping still sets the internal tempo.

![The NIMB-101 board: four strips, a feedback matrix and the selected effect slot](img/screen-ready.png "NIMB-101 at rest")

---

## The screen

The 240×240 display is four horizontal 240×60 strips, one per channel. A
single 240×60 canvas is drawn four times, so each strip has the same layout:

- **Header:** channel number, dominant matrix source, `LIVE` / `MUTE`, a
  transient action message, and the active K1–K4 bank on the BOARD page
  (`CORE`, `MATRIX`, `FX` or `OUTPUT`) or the page name on LOOP / DRIFT.
- **Numbers:** input gain, low / mid / high EQ, output, pan. All are live: the
  CORE bank edits gain/EQ and the OUTPUT bank edits output/pan, loop length and
  drift depth.
- **Bars:** input gain and a three-bar EQ display.
- **FX 1–4:** the model abbreviation in each slot. A frame marks bypass, a
  filled frame marks an active insert, and the selected slot is bright.
- **Footer:** `HISS`, `EDGE` or `SING` from the regulated loop envelope, the
  selected effect with `BYP` when bypassed, and the current meaning of K1–K4.

On the LOOP page (`PLAY`), each strip shows its loop length in samples and ms,
its comb spacing in Hz, and a fader. On the DRIFT page (`B_SEQ`), rows are K1
depth, K2 rate, K3 per-unit noise and K4 the 4× clipper switch. The selected
strip has a bright border on every page.

![The parameter page: the four knobs of the selected effect](img/screen-params.png "NIMB-101 in parameter mode")

## Controls

| Control | What it does |
| --- | --- |
| Keys 1–4 | strike / inject channel 1–4 |
| Keys 5–8 | toggle mute of channel 1–4 |
| Keys 9–12 | select channel 1–4; long press opens that channel's MATRIX bank |
| Keys 13–16 | select insert slot 1–4; long press opens that slot's FX bank |
| Keys 17–20 | bypass toggle for slot 1–4; double press opens that slot's FX bank |
| Keys 21–24 | K1–K4 bank: CORE, MATRIX, FX, OUTPUT |
| Keys 25–27 | jump to BOARD, LOOP or DRIFT page |
| SELECT knob, SEL / LFO | select channel relatively |
| ALGO knob, FX / ENV | select effect slot relatively |
| PRESET knob, OCT− / OCT+ | choose the effect in that slot |
| EDIT button (short) | true bypass of only that insert |
| EDIT button (hold ~0.6 s) | toggle K1–K4 between CORE and FX banks |
| GLO button | mute the selected channel |
| K1–K4 in CORE bank | input gain, low, mid, high |
| K1–K4 in MATRIX bank | four sends from the selected source channel |
| K1–K4 in FX bank | the selected effect's four parameters |
| K1–K4 in OUTPUT bank | output, pan, selected channel loop length, drift depth |
| PLAY button | LOOP page: K1–K4 set the four channel loop lengths |
| B_SEQ button | DRIFT page: K1 depth, K2 rate, K3 per-unit noise, K4 4× clipper A/B |
| B_ARP button | tap tempo (transient announcement only) |
| B_REC button | HOLD: ignore new key strikes until pressed again |
| HOME button | reset all feedback state |
| SAVE button | write settings to flash |

The signal path of each strip is mute/inject → input gain → fixed resonant
3-band EQ → FX 1–4 → output gain → pan → 4×4 feedback matrix. The EQ is always
before the inserts, so the pedals react to the resonator's selected partial.

## Playing a no-input board

The board sings by itself. Every board stage and every active insert adds its
own coloured noise; a strip starts to howl only when its total loop gain passes
unity. Pressing a key does not play a note — it injects a short burst that
perturbs a running tone or kicks a stalled loop back into life.

Long, changing sounds come from turning gain, EQ, routing, loop length and
pedal controls while the loop is running. The resonant EQ is the main pitch
control: boosting a band raises its Q and moves the loop to that partial;
cutting it can drop the strip below unity and leave only hiss. Delay time and
channel loop length glide the tone continuously. A pedal's `LEVEL` is a real
loop-gain control, so it can move a strip across the singing threshold and
change the harmonic mix at the same time.

Loop lengths run from 16 to 1024 samples (1–64 ms) and default to
251 / 277 / 307 / 337 samples so the four combs are incommensurate. Drift
defaults to 50 Hz mains `HUM`; the rate list is
`0, 0.1, 0.5, 1, 5, 10, 25, 50, 60` Hz, with `OU` available as an alternative
noise process.

## Effects

There are 25 implemented insert types. Each has its own bypass, four parameters
and private per-channel, per-slot state, so the same model can run four times
with different settings.

- **Dirt / preamp (22):** `CLEAN`, `TREBLE`, `SCREAM`, `PONY`, `OD250`, `DIST+`,
  `DS1`, `OCD`, `RODENT`, `HM1`, `SWEDE`, `METAL`, `BROWN`, `GOLD`, `VH4`,
  `PUFF`, `OPUFF`, `FF`, `BENDER`, `PERC`, `OCTFUZZ`, `SUBFUZZ`. They use ten
  topologies (clean boost, treble boost, soft op-amp clip, hard clip, transistor
  fuzz, op-amp fuzz, percolator, upper-octave fuzz, sub-octave fuzz and
  power-amp distortion) with per-model coupling, clipping and tone coefficients.
  `HM1` and
  `SWEDE` are deliberately different heavy-metal voicings. `PUFF` is the
  transistor Big Muff and `OPUFF` the three-stage op-amp version. `PERC` uses
  asymmetric two-transistor clipping, `OCTFUZZ` folds energy up an octave by
  rectification, and `GOLD` stacks two LM386-style power-amp stages with no
  clipping diodes. `SUBFUZZ` uses a hysteresis zero-crossing divider (÷2) that
  tracks the loop. The PRESET knob follows `NIMB_FX_ORDER`; storage IDs are
  append-only, so saved patches keep their effect identity.
- **Modulation (1):** `PHASE`, a six-stage all-pass shifter whose LFO lives
  entirely inside the insert. Parameters are `RATE`, `DEPTH`, `RES` and `TONE`;
  the sweep uses fastmath `fm_tanf` / `fm_sin_turns` and needs no libm.
- **E1 inserts (2):** `LP1` (one-pole low-pass) and `DLY1` (packed 12-bit
  delay). `DLY1` TIME spans 16–1024 samples; its memory packs 12-bit samples
  before summing to mono.

The four newest dirt pedals use `FUZZ` / `TONE` / `LEVEL` / `PERC` on `PERC`,
`SUSTAIN` / `TONE` / `LEVEL` / `CONTOUR` on `OPUFF`, `FUZZ` / `TONE` / `LEVEL` /
`OCT` on `OCTFUZZ`, and `DRIVE` / `TONE` / `LEVEL` / `SAG` on `GOLD`. Long-press
EDIT and turn K1–K4 to reach them; a short EDIT press bypasses the insert.

The first-boot patch uses three inserts: `RODENT` on channel 1, `DLY1` on
channel 2 and `SUBFUZZ` on channel 3; channel 4 is empty.

Clipping stages can run 4× oversampled with a 9-tap decimator (DRIFT page K4).
That switch is the only place oversampling is used; the rest of the graph stays
at 16 kHz.

## Audio and settings

The internal graph runs at 16 kHz with signed 12-bit Q11 loop state, TPDF
dither and first-order noise shaping at storage boundaries. The FM-1 outputs a
fixed ~44.1 kHz / 24-bit stereo signal, so the engine resamples only at the very
end and applies the master limiter outside the loop. Per-channel stabilization
is a gain envelope rather than waveshaping, which preserves the angle — and
therefore the pitch — of the resonator. Bluetooth is disabled in this build.

Settings (matrix, gains, EQ, effect choices and parameters, tempo, drift and
loop lengths) live in the FM-1's flash. Press **SAVE** to write them. A small
dot on the strip headers marks unsaved changes. A computer can also read and
write the `settings` file over USB using the companion services; the golden
file in `app/tests/companion.txt` is generated by
`python tools\gen_companion_test.py` and must never be edited by hand.

The built-in screen reader announces actions and can read the whole screen. The
browser emulator under `web/` uses the same reader and the same `app.c` /
`engine.c` as the firmware. An offline render page under `web/render/` compiles
the same engine to WebAssembly and writes a deterministic WAV; its status line
reports frames, free pool blocks, watchdog events, peak, RMS, growth and hiss
share.

## Troubleshooting

- **No sound:** the default patch should already be singing from the noise
  floor. If it is silent, a channel may be muted (keys 5–8), or gain / EQ may
  have pulled the loop below unity — raise input gain or the mid band. A key
  strike can also restart a stalled loop.
- **Hiss instead of a tone:** the footer says `HISS` and the loop is subcritical.
  Raise input gain, boost an EQ band, raise a pedal's `LEVEL`, or check that the
  insert is not bypassed (short EDIT).
- **Loud or unstable:** lower input gain, or reduce a matrix bar. `EDGE` means
  the loop is near the threshold. The watchdog resets the graph if a sample
  goes bad; the offline render status reports its event count.
- **Pitch will not move:** use the resonant EQ bands, a tone / filter control,
  `DLY1` TIME, or the LOOP page. Plain channel gain mostly changes level and
  harmonic content once the loop is singing.
