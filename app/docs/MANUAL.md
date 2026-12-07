# NIMB-101

NIMB-101 is a no-input mixing board for the M-VAVE FM-1. There is no synth
voice: each of the four channels feeds only its own feedback loop, each channel
has a hardware-style fixed 3-band EQ (200 Hz shelf, 800 Hz peaking, 6.5 kHz
shelf; see below), a fixed console tilt, output filtering and four
effect inserts, and the sound is whatever the loops do with their own accumulated
noise. The strips run at 32 kHz and the main out at 44.1 kHz, covering 20 Hz–16 kHz; the aim is a tonal, low-mid-centred
core with organic dynamics, sparse one-sided contact events and a little air,
not a bright mid-range whistle or a flat digital envelope. The 4×4
matrix is a post-loop
monitor router: its bars choose how the finished strips contribute to the stereo
mix, not how one strip feeds another. The 16 white keys select insert positions,
the 11 black keys open the mixer pages, and the FX button opens the effect
catalogue; there is no note keyboard.

The mixer is deliberately virtual analogue, with four identical strips: every
strip runs the same circuit tolerances, the same internal loop clock, the
same send trims and the same noise-seed sequence, so identical panel
settings behave identically on every channel and the bare strips sing in
unison on one pitch. Louder strips droop their own supply a
little and ease through a gentle load knee; there is no random collapse or
imposed register jump. Finished strips then pass through a gentle asymmetric
post-loop transformer, and each strip has rare one-sided contact impulses.
These are runtime circuit differences; stored values are unchanged. Sends,
gain, EQ, output, pan, loop length and drift are all modelled in the same
virtual-analogue graph; this is not a digital console emulation. Desk gain,
EQ, pan and matrix changes move the real loop gain (only the insert makeup is
factory-referenced). The first boot is a blank desk of four identical
strips — every insert slot empty (`NONE`), every channel volume (OUT) at 0
(unity), and every panel control the same on all four strips (gain `0`,
pan `0`, EQ low/mid/high `0`/`0`/`0`, loop `420` samples), so raising
the gain brings the four bare loops up in unison until you patch inserts in or
deliberately unbalance the panel. The stored loop becomes a real 232-sample
line at the 32 kHz strip rate after the common clock factor, a comb near 138 Hz before pedal phase
shift. Like a real small desk, the three
bands sit at fixed points with gain-only knobs (±15 dB) — LOW shelf 200 Hz,
MID peaking 800 Hz (Q = 0.9), HIGH shelf 6.5 kHz — centred on where this
loop's energy lives (the textbook Mackie 80 Hz / 2.5 kHz / 12 kHz points
measured near-inaudible here: full LOW swing moved the body band by 0.4 dB).
The same EQ also runs at half throw after the inserts, so the mixer EQ
audibly shapes the finished spectrum even through saturating pedals. A tooth
must exist below 250 Hz for any EQ to give the sound body.

The name appears only on the ~1 s power-on splash. There is no permanent BPM
readout; tapping still sets the internal tempo.

## Visual language

The panel uses a fixed NIMB palette taken from the project logo, independent of
the FM-1's global `THEME`: plum `#0C0914`, well `#141024`, rule `#312359`,
lilac label `#7B7495`, icy value `#ADCBD3` and magenta selection `#D678D8`.
Each 240×60 strip is labelled top-to-bottom: a context header (channel, page
and bank), one value line in a readable size, K1–K4 knob labels that
highlight while a knob turns, then the fader/block graphic. Control
announcements replace the value line briefly. The full state, including every
number hidden from the LCD, stays in the screen reader. The
browser emulator and offline render page use the same colours. Nothing recolours
the instrument when the host theme changes.

![The BOARD page: one large value per strip and a simple insert graphic](img/screen-ready.png "NIMB-101 at rest")

---

## The screen

The 240×240 home screen is a vertical four-channel mixer, drawn like hardware:
one column per channel with a PAN knob, LOW/MID/HIGH EQ knobs, a VOL vertical
fader and a level bar (2-bit style: one ink colour, block knobs with pointer
notches). The selected channel column is outlined in magenta; a small dot
marks unsaved edits. The second header line shows the current K1–K4 bank
meanings, or the live control announcement while a knob turns. White keys
(and OCT−/OCT+) open the separate EFFECT page: one full-screen effect view
and nothing else — channel/slot, effect name, then that parameter page's
controls in a 2×2 grid at equal size (big name + big value per cell with
(values are numerical only, no bars); turning K1–K4 focuses and edits that
cell); an empty
parameter page 2 reads `PAGE 2 EMPTY`. The EFFECT and MIXER headers show the
selected slot's effect type (DRIVE, DISTORTION, FUZZ, REVERB, DELAY,
TIME MOD, PITCH MOD, FREQ MOD, DYNAMICS or FILTER) and add `BYP` when that
slot is bypassed — the whole EFFECT page turns crimson (screen wash, effect
name and cells) while its slot is bypassed, so it cannot be missed; the home
screen shows one small square per slot per
channel (bright = active, crimson = bypassed), and strip pages mark bypassed
slots `S1B`–`S4B`. The screen reader names the page,
bank, value and the `PAGE 2 EMPTY` condition.

The LOOP page (`PLAY`) turns the four strips
into large loop-time readouts with broad faders. At maximum loop length a
strip FREEZES: entry captures the current loop buffer by age and it replays
forever through the inserts (infinite drone) until the length is lowered. The DRIFT page (`B_SEQ`)
shows one large value and fader per row: K1 depth, K2 rate, K3 per-unit
noise and K4 the 2× clipper switch. Short `HOME` returns to the vertical
mixer home screen from anywhere; pressing `HOME` again there opens the
detailed MIXER page: one full-screen page for the selected channel,
structured like the EFFECT page, showing ALL mixer parameters at once in a
2-row × 4-column grid of equal cells (big names and big numerical values):
top row LOW/MID/HIGH/VOL, bottom row GAIN/PAN/LOOP/MUTE. K1–K4 edit the
bright (active) row; long `EDIT` swaps which row they edit, the other row
stays visible dimmed; long `HOME` still resets.

![The FX page: one large parameter value per quadrant](img/screen-params.png "NIMB-101 in parameter mode")

![Short HOME: a simple four-channel analogue mixer graphic](img/screen-mixer.png "NIMB-101 mixer graphic")

## Controls

| Control | What it does |
| --- | --- |
| White keys 1–16 | select one insert; short press opens the EFFECT page for it, long press (~0.6 s) toggles bypass |
| Black keys 1–4 | select channel 1–4 on the HOME page (CORE bank) |
| Black keys 5–8 | open the dedicated CORE page (LOW / MID / HIGH / VOL), landing on LOW / MID / HIGH / OUT |
| Black keys 9–11 | open the dedicated OUTPUT page (GAIN / PAN / LOOP / MUTE), landing on input gain / pan / loop length |
| SELECT knob | on EFFECT page: change insert slot (announces the slot's effect name); on home/mixer pages: select channel; on the USER page: choose the preset slot to save to |
| SEL button | previous channel on every page, including FX and MIXER |
| LFO button | next channel on every page, including FX and MIXER |
| ALGO knob | on EFFECT page: jump to the next/previous effect family; on home/mixer pages: selected channel pan |
| ENV button (short) | randomize the visible page and announce `RANDOM` |
| ENV button (hold ~0.6 s) | select the previous insert slot (the old ENV action) |
| PRESET knob | flat walk through `NIMB_FX_ORDER` (all 102 entries); on home/mixer pages: selected channel input gain |
| OCT− / OCT+ | FX pages 1 / 2, not effects |
| FX button | open the effect catalogue (family headline); press again (or short EDIT) to assign the shown effect to the first empty slot, CH1 FX1 first |
| EDIT button (short) | true bypass of only that insert; on USER, load the selected user snapshot |
| EDIT button (hold ~0.6 s) | on home/mixer pages: toggle CORE (LOW/MID/HIGH/VOL) ↔ OUTPUT (GAIN/PAN/LOOP/MUTE); elsewhere toggle CORE/FX; on USER, load the selected snapshot |
| GLO button | mute the selected channel |
| K1–K4 in CORE bank | low, mid, high, channel volume |
| K1–K4 in MATRIX bank | unreachable: mixer pages are mixer-controls only (the matrix stays fixed post-loop monitor routing from the patch) |
| K1–K4 in FX bank | four real controls on the current FX page; `NO-OP`s are skipped |
| K1–K4 in OUTPUT bank | input gain, pan, selected channel loop length, mute |
| PLAY button | LOOP page: K1–K4 set the four channel loop lengths |
| B_SEQ button | DRIFT page: K1 depth, K2 rate, K3 per-unit noise, K4 2× clipper A/B |
| B_ARP button | tap tempo: sets tempo 0.01–20 Hz (announced in Hz); every tempo/LFO effect scales its rate by BPM/120, and delay-time parameters (DM-2 repeat time, DD-5 reverse window, reverb pre-delays, RV-7 window, Shallow Water line) scale inversely by 120/BPM |
| B_REC button | panic mute: short press mutes every channel and the main out, long press (~0.6 s) unmutes everything |
| HOME button (short) | return to the home mixer; again on home: detailed MIXER page |
| HOME button (long) | reset all settings to defaults |
| SAVE button (short) | commit the current channel's full NIM4 snapshot into its USER slot (on the USER page: into the selected preset slot, see below) |
| SAVE button (long) | open the USER page's four preset slots — nothing is written yet; turn SELECT to choose a slot, then one short SAVE writes the preset there |

White keys are channel-major, matching the four screen strips. A short press
always returns K1–K4 to that insert's parameters, even after a black key has
switched the bank. There is no black key for `OUTPUT` K4: it is unused, and
drift stays on the DRIFT page. Opening a new insert or changing the effect
returns to FX page 1 and loads `nimb_fx_defaults()` for that type.

```text
        FX1  FX2  FX3  FX4
CH1     W1   W2   W3   W4
CH2     W5   W6   W7   W8
CH3     W9  W10  W11  W12
CH4    W13  W14  W15  W16
```

The signal path of each strip is mute/inject → input gain → fixed resonant
3-band EQ → FX 1–4 → output gain → pan → its own stereo loop. The 4×4 matrix is
read after the loop regulator and routes those finished outputs to the stereo
monitor bus; its diagonal bar also sets that strip's private feedback floor.
The EQ is always before the inserts, so the pedals react to the resonator's
selected partial.

### Navigation and turning

The SEL button is previous channel and the LFO button is next channel on FX and
MIXER pages; on all other pages those buttons still change channel. SEL/LFO
always change channel — they no longer turn FX pages. On the EFFECT page
the SELECT knob changes insert slot, ALGO jumps families and the PRESET
knob stays flat. OCT− / OCT+ switch FX pages 1 and 2.
K1–K4 on an empty FX page 2 do nothing; the device shows an empty graphic and
the reader says `PAGE 2 EMPTY`. They always skip `NO-OP` positions so a cursor
lands on a real control. Black keys 1–4 return to the HOME page (CORE bank); 5–8 open the dedicated
CORE page and 9–11 the dedicated OUTPUT page (long EDIT swaps between those
two pages). A short white-key press reopens the EFFECT page. On USER, EDIT
loads the selected snapshot; a long EDIT true-bypasses the selected insert
elsewhere.

Effect browsing: the ALGO knob jumps between effect families (DRIVE,
DISTORTION, FUZZ, REVERB, DELAY, TIME MOD, PITCH MOD, FREQ MOD, DYNAMICS,
FILTER — wah/envelope filters form FILTER, as they fit none of the other
types), landing on the family's first effect; the PRESET knob steps
through `NIMB_FX_ORDER` in catalogue order; the SELECT knob changes the
insert slot and announces that slot's effect by name. The flat order is
the authoritative one; the families are a browsing convenience, not new
IDs.

Value edits honour every detent the encoder reports (detents accumulated
between polls apply in full, never collapsed to a sign). K1–K4 additionally
accelerate: the first turn, or a turn after 120 ms or more, is ×1 per detent;
under 120 ms ×2; under 60 ms ×4. Two-state controls change once per action
regardless of acceleration (OUTPUT-row MUTE is by direction: clockwise
mutes, counter-clockwise unmutes), including
`MOMENTARY`, `SQ/SI`, `HI/LO`, `PAN/TREM`, `VIBE`, `FILTER MATRIX`, `HP/LP`,
`TONE SW`, `OCTIVE`, PH-2 `MODE I/II` and CE-1 `CHORUS/VIBRATO`.

A short ENV press is the randomizer. It changes only the page that is on screen:
CORE gain/EQ (HOME CORE bank, or LOW/MID/HIGH/VOL on the CORE page), FX type plus the real controls on the active FX page, OUTPUT
gain/pan/loop (HOME/MIXER OUTPUT bank, or GAIN/PAN/LOOP on the OUTPUT page), all four loop faders, the DRIFT rows, all four channels'
mixer controls on MIXER, or the whole live patch on USER (the only page where
matrix sends are randomised). FX randomization picks one
of the 102 active effects (never `NONE`), loads `nimb_fx_defaults()`, randomizes
only real controls, skips `NO-OP`, returns to FX page 1 and leaves bypass flags
alone. An empty FX page 2 still picks a real type, skips its four `NO-OP`
positions and returns to page 1. MIXER/USER changes keep at least one strip
unmuted, at least one un-bypassed real insert per channel and every matrix row
with a deliberate send. The seed lives only in RAM, is mixed with the clock and
current selection on each press, and nothing is written to flash until an
explicit SAVE. Long ENV still steps the insert slot.

## Playing a no-input board

The board sings by itself. Every board stage and every active insert adds its
own coloured noise; a strip starts to howl only when its total loop gain passes
unity. Pressing a key does not play a note — it injects a short burst that
perturbs a running tone or kicks a stalled loop back into life. Rare one-sided
contact impulses act like a scraped jack or a tapped casing: short events that
the strip's own EQ and inserts colour. They are not a continuous noise bed and
never enter another strip. If a strip runs hot, its own slow peak servo and
gentle load knee ease the gain down a little and let it recover: there is no
collapse, jump or refractory state. Bypassing an insert does not silence its
strip: bypass is true bypass (the signal passes through, like a pedal), and
the desk loop itself — preamp, EQ, tilt and the loop delay — is an oscillator
that keeps singing with every insert bypassed or removed, held at a
consistent level by the servo. That bare-loop drone is the instrument at its
simplest, and it is louder without pedals than with them, not quieter. To
actually silence a strip, mute it (`GLO`), or turn its OUT (VOL) or input
GAIN down below the singing threshold; use bypass to hear the strip with and
without that pedal while the loop keeps running.

Long, changing sounds come from turning gain, EQ, routing, loop length and
pedal controls while the loop is running. The fixed EQ knobs change the loop
gain in their band: boosting LOW lifts the fundamentals, cutting a band can
drop the strip below unity and leave only hiss, and favoured partials near a
band edge well up as the level rises. Delay time and
channel loop length glide the tone continuously. A pedal's `LEVEL` is a real
loop-gain control, so it can move a strip across the singing threshold and
change the harmonic mix at the same time.

Loop lengths run from 32 to 3072 samples (0.7–69.6 ms) and default to the
stored value 420 on every strip. Internally every strip applies the same
fixed runtime clock factor of 0.76, so equal stored loop values sing at the
same pitch on every strip; no tolerance, tempo or BPM is stored. The
first-boot loop becomes a 319-sample line with a comb near 138 Hz. Shorter stored values
raise the tooth (150 samples is already a ~390 Hz comb before EQ phase), so
lengthening a loop is the surest way to add low body. The diagonal matrix send
closes each strip's own loop; the other bars are monitor destinations and cannot
restart or retune a neighbouring strip.
NIM2/NIM3 patches (164 bytes) migrate to NIM4 (228 bytes) on load; NIM2
loop lengths are doubled. Drift defaults to the 0.5 Hz `OU` stochastic walk; the
rate list is `0, 0.1, 0.5, 1, 5, 10, 25, 50, 60` Hz, with mains `HUM` available
as an alternative noise process.

## Effects

There are 102 selectable insert types: 101 real effects plus `NONE`, with 110 ID slots
and 110 entries in `FX_INFO` over append-only IDs `0..109`. IDs
`0..98` are unchanged and IDs `99..109` are appended. Eight IDs (11, 13, 14,
17, 18, 20, 86, 97) are deleted effects: their numbers are reserved gaps that
are never reused or selectable, so stored patches keep their meaning. On
load, stored ID 11 (an old all-max HM1 preset) becomes all-max `HM1`, 86
becomes `NS2RED`, 97 becomes `TSPRSHORT`, 18 (the FZ-2 fuzz that measured as
a hard clipper with no pitch division) becomes the true octave-down fuzz
`BLUEBOX`, and the rest become empty slots. Each insert stores eight signed control bytes
(`NIMB_FX_PARAMS = 8`) but shows only the controls printed on its pinned
hardware; the rest read `NO-OP` and do not touch the audio. `NONE` is `NO-OP` × 8.
K1–K4 show four controls at a time on FX page 1 or 2. Models that share a
DSP family are still voiced separately, as the hardware is: each modulated
delay has its own base delay, feedback saturation and output colour
(flangers short and resonant, CE-series chorus longer and darker, the
Dimension/Tri-Chorus multi-tap, Uni-Vibe and Barber Pole as lamp phasers,
pattern tremolo stepping through its four stored levels); each reverb mode
has its own input diffusion, output diffuser and tail motion (springs
splash at the input, plates/caves diffuse long, MOD/LOFI tails move,
shimmer adds a rectified octave); the frequency shifter is a true
single-sideband shift, not a vibrato; and the dirt models carry their own
coupling-phase colour and clipping networks. Select a type with the SELECT
knob to browse models of the same kind.

The original catalogue is the calibrated dirt/preamp models, reverb, phaser,
flanger/modulation, ring, dynamics/utility and time inserts. The appended
evidence-gated entries are:

- **99 `SL2SLICER`** — Boss SL-2 SLICER: `TYPE`, `VARIATION`, `ATTACK`, `DUTY`,
  `BALANCE`, `TEMPO` (40–300 BPM). No shutter hardware with this panel was
  found, so the named digital SL-2 is the accepted substitute.
- **100 `SG1SLOWGEAR`** — Boss SG-1 Slow Gear: `Sens`, `Attack`; no TEMPO.
- **101 `SWATER`** — Fairfield Shallow Water: `RATE`, `DAMP`, `DEPTH`, `LPG`,
  `MIX`, `VOLUME`; a K-field/BBD-style tape-flavour modulator, not a tape echo,
  with no jumpers or trims stored.
- **102 `MUTRON3`** — original Mu-Tron III: `MODE` LP/BP/HP, `PEAK`, `GAIN`,
  `RANGE` LO/HI, `DRIVE` UP/DN; no reissue `LEVEL`.
- **103 `AW2`** — Boss AW-2: `RATE`, `DEPTH`, `MANUAL`, `SENS`.
- **104 `SMALLSTONE`** — EHX Small Stone reissue: `RATE`, `COLOR`.
- **105 `PH2`** — Boss PH-2: `RATE`, `DEPTH`, `RESONANCE`, `MODE` I/II (one
  stored two-state switch).
- **106 `CE1`** — Boss CE-1 Chorus Ensemble: `INPUT SENSITIVITY`, `LEVEL
  CONTROL`, `CHORUS INTENSITY`, `VIBRATO DEPTH`, `VIBRATO RATE`,
  `CHORUS/VIBRATO` (one stored two-state switch, not separate IDs).
  `DIRECT LEVEL` / `EFFECT LEVEL` are wrong labels and are rejected.
- **107 `DD5REV`** — Boss DD-5 Mode 6 `REVERSE`: `E.LEVEL`, `F.BACK`, `D.TIME`.
  The mode is fixed and the `TEMPO` jack is unused outside Modes 8–11, so no BPM
  is stored. A bounded two-block reverse window models the swelled backwards echo
  without claiming the DD-5's 2 s memory or bit-identical DSP.
- **108 `RV7REV`** — DigiTech HardWire RV-7 `TYPE=REVERSE`: `LEVEL`,
  `LIVELINESS`, `DECAY`, `TAILS`. `TYPE` is fixed, `TAILS` is the internal
  two-state switch, and the reverse-build envelope feeds the reverb tail; no
  Lexicon convolution or bit-identical claim is made.
- **109 `BLUEBOX`** — MXR M103 Blue Box: `BLEND`, `VOLUME`. The octave-down
  fuzz: a triggered flip-flop divider (two cascaded stages, the stock
  M103 tap) makes a square sub two octaves below
  the fuzz core, and `BLEND` mixes it in. Stacked units divide by 4 per
  pass in open loop (two units = ÷16); inside the feedback loop the
  cascade runs into the desk's low-frequency floor after roughly two
  divisions (see VERIFICATION.md), as on the real hardware path.
Evidence tiers are exact analogue hardware → named digital hardware →
plugin-only cross-check; generic names are rejected. `CLEAN` is the single-op-amp
MXR M133 Micro Amp, `RODENT` pins the Pro Co RAT2, `HM1` pins Boss HM-2W Standard,
`PUFF` pins the Triangle/V1 Big Muff and `OPUFF` the current V5-style Op-Amp
Muff. Context IDs 41..46 pin V1 `BLEND`, `DELAY`, `DECAY`, `DAMPING`; Verbzilla
`TRAILS` is a physical OFF/ON switch; BF-3 is a digital CODEC/MN101C flanger
whose `MOMENTARY` is footswitch behaviour on the Standard tone; Line 6 M13 uses
unified Rev B names and ID 69 is Pattern Tremolo with `PATTERN STEP 1..4`.
MF-102 is LO 0.6–80 Hz / HI 30 Hz–4 kHz, Randy's Revenge LO 0.5–45 Hz /
HI 18 Hz–2.4 kHz, and ID 87 is Fender '63 Reverb / 6G15. Ring modulation is only
`RM102` and `RMRR`, and `OCD` has no split. No component-for-component
analogue/digital emulation is claimed: appended effects are virtual-analogue
interpretations with exact panel controls and the cited evidence.

Control names, sound profiles, evidence and contradictions are documented in
[EFFECT_REFERENCES.md](EFFECT_REFERENCES.md). The complete eight-slot plan,
102 numbered rows and the page mapping are in
[EXPANDED_PARAMETER_MAPPING.md](EXPANDED_PARAMETER_MAPPING.md).

Clipping stages can run 2× oversampled with a 9-tap 88.2→44.1 kHz decimator
(DRIFT page K4). That switch is the only place oversampling is used; the rest of
the graph stays at 44.1 kHz.

## Audio and settings

The internal graph runs at 44.1 kHz with signed 16-bit Q15 loop state, TPDF
dither and mild first-order noise shaping at storage boundaries. One engine tick
makes one 24-bit (Q23) stereo output frame. Board hiss, per-insert hiss and
accumulated Q15 noise are injected before the effects, so each active insert
colours that noise on the current pass and on later loop passes; there is no
output-only noise generator. The finished monitor sum goes through a gentle
asymmetric ADAA-style transformer with a fixed bias and one-state magnetic
memory, then each side gets a 16.5 kHz anti-alias pair, an 80 Hz rumble
highpass and a 60 Hz highpass, a 2.4 kHz presence peak and a 12 kHz console
lowpass. The monitor chain is flat toward the bottom of the audible range apart
from sub-bass taming, as on a real desk, and it is after the loops, so it cannot
choose which comb tooth sings; the modelled dirt clippers inside an insert are
the loop's saturation sources, and the strip preamp's own gentle saturation
fills each mode with harmonics at the singing threshold.
There is no separate 32→44.1 kHz resampler. The fixed hardware EQ (80 Hz
shelf, 2.5 kHz peaking at Q = 1, 12 kHz shelf; gain-only knobs, the same
frequencies on every channel) shapes each strip, and the fixed per-channel
low/high console tilt (the sub shelf
and the low-mid body peak run on both sides of every strip) keeps the default
patch balanced, and load-dependent supply droop supplies slow
dynamics that follow each strip's own level. Per-channel stabilization is a
slow gain servo rather than waveshaping, which preserves the angle — and
therefore the pitch — of the resonator while the strip saturation sets the
limit cycle. A gentle load knee eases overload without cross-feeding other
strips; rare scheduled contact impulses (one per strip every ~15–45 s) add
short one-sided crackle. There is no random gain/EQ/clock evolution: the
modes are set by the fixed common circuit tolerances, EQ phase and
saturation, noise only seeds start-up, and the DRIFT page is the only user-controlled slow
walk. There is no persistent BPM readout.
Bluetooth is disabled in this build.

Settings (matrix, gains, EQ, effect choices and parameters, drift and loop
lengths) live in the FM-1's flash in the 228-byte NIM4 settings object with
magic `0x4E494D34` and 16 slots × 8 parameters. A small dot on the strip headers
marks unsaved changes. Saving a preset is a three-step, no-surprise flow:
long-press SAVE opens the USER page showing the four preset slots (nothing
is written), turn the SELECT knob to choose the slot (the `HERE` cursor
follows the knob), then one short SAVE
press writes the live settings into that slot (and saves the live NIM4
settings object too). A short SAVE anywhere else commits the current
channel's snapshot straight to its USER slot, as before. The USER page is a
dedicated preset menu — four preset slots, no channel strips: each slot
holds a complete patch (all channels, channel parameters, effect slots and
parameters). The page is large text only: each slot's name and state —
`SAVED` in bright ink (the selected slot adds `HERE`) versus `EMPTY` in
dim ink for a never-saved slot. `OBJ_USER` is a **separate store object** holding four full
NIM4 snapshot presets; it is not inside settings or the companion
file. On USER, EDIT loads the selected snapshot; elsewhere, short EDIT toggles
true bypass of the selected insert. A computer can also read and write the
`settings` file over USB using the companion services; the golden file in
`app/tests/companion.txt` is generated by `python tools\gen_companion_test.py`
and must never be edited by hand.

The built-in screen reader announces actions and can read the whole screen. The
browser emulator under `web/` uses the same reader and the same `app.c` /
`engine.c` as the firmware. An offline render page under `web/render/` compiles
the same engine to WebAssembly and writes a deterministic WAV; its status line
reports frames, free pool blocks, watchdog events, peak, RMS, growth and hiss
share.

## Troubleshooting

- **No sound:** the default patch develops singing strips from the noise floor
  (the final factory render ends with all four loop envelopes in the singing
  state). If a strip is silent, it may be muted (`GLO`), or gain / EQ may have
  pulled the loop below unity — raise input gain or the mid band. `FX` can also
  restart a stalled loop.
- **Hiss instead of a tone:** the footer says `HISS` and the loop is subcritical.
  Raise input gain, boost an EQ band, raise a pedal's `LEVEL`, or check that the
  insert is not bypassed (long-press its white key or short EDIT).
- **Loud or unstable:** lower input gain, or reduce a matrix bar. `EDGE` means
  the loop is near the threshold. The watchdog resets the graph if a sample
  goes bad; the offline render status reports its event count.
- **Pitch will not move:** use the resonant EQ bands, a tone / filter control,
  `DLY1` `REPEAT RATE`, or the LOOP page. Plain channel gain mostly changes level
  and harmonic content once the loop is singing.
