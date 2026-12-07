# NIMB-101 eight-parameter frozen catalogue

Status: **implemented in NIM4**. This supersedes the rejected 32-parameter
proposal. The catalogue is append-only over IDs `0..109`: 110 ID slots,
102 selectable entries (101 real effects plus `NONE`) and eight retired IDs
(11, 13, 14, 17, 18, 20, 86, 97). There are 110 `FX_INFO` entries and exactly 102
numbered rows below. Every insert stores exactly `NIMB_FX_PARAMS = 8` signed
control bytes; only controls printed on the pinned hardware are real. Unused
positions are `NO-OP`, are not read by the DSP and are skipped by the UI.
`NONE` is `NO-OP` × 8. IDs `0..98` are unchanged; IDs `99..109` are
append-only. The NIM4
settings object is 228 bytes with 16 slots × 8 parameters; four full USER preset
snapshots are held in a separate OBJ_USER store object, not inside settings or
the companion file.

## Rules

- IDs `0..25` keep their names, DSP, defaults and calibrated `MODEL_BOOST[]`
  values. IDs `26..109` are the frozen new slots. Eight IDs (11, 13, 14, 17,
  18, 20, 86, 97) are deleted effects: reserved numeric gaps, never reused.
  Stored patches migrate by number: 11 → all-max `HM1`, 18 → `BLUEBOX`,
  86 → `NS2RED`, 97 → `TSPRSHORT`, the rest → empty slot.
- A true hardware `MODE`/`TYPE`/rotary selector becomes its own slot. A function,
  range, waveform or two-state switch stays a stored control (`TRAILS`, `SQ/SI`,
  `HI/LO`, `PAN/TREM`, `VIBE`, `FILTER MATRIX`, `HP/LP`, `TONE SW`, `OCTIVE`,
  PH-2 `MODE I/II`, CE-1 `CHORUS/VIBRATO`). Reissue-only controls such as the
  Mu-Tron III `LEVEL` are rejected.
- At most seven real controls are stored; the remaining positions are `NO-OP`.
  Each row below shows all eight stored positions: `P1–P4` and `P5–P8`.
- K1–K4 show four controls on FX page 1; OCT− / OCT+ select FX page 2. The UI
  skips `NO-OP`s, so a cursor always lands on a real control. An empty FX page 2
  reports `PAGE 2 EMPTY`.
- New effects have `MODEL_BOOST = 0.0f` and are not drive stages. The growth
  constant and `insert_small_gain()` numbers are unchanged. `2×` applies only
  inside the existing dirt clippers at 88.2 kHz with a 44.1 kHz decimator; all
  new DSP stays at 44.1 kHz.
- Reverb and modulation line memory is a shared 4,096-byte Q15 bank per insert,
  allocated with `nimb_pool_alloc(NIMB_MOD_BYTES, &blk)` from the same 304 KiB
  pool as `DLY1`. Exhaustion hard-wires the insert; it never introduces a new
  clipper.
- Evidence tiers are exact analogue hardware → named digital hardware →
  plugin-only cross-check. Generic names are rejected. No component-for-component
  analogue/digital emulation is claimed: appended effects are virtual-analogue
  interpretations with exact panel controls and the cited evidence.

## Stored controls and defaults

Values are signed 8-bit panel positions (−127..127). A dash means no real
controls (`NONE`) or no stored default. Switch positions are stored as signed
bytes; a two-state switch occupies one position, not two IDs. Each row has
eight columns; the eight stored positions are shown explicitly across `P1–P4`
and `P5–P8`.

| ID | Slot | P1–P4 | P5–P8 | Real | Defaults | Evidence pin | Notes |
| ---: | --- | --- | --- | ---: | --- | --- | --- |
| 0 | `NONE` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 0 | — | Control contract | `NO-OP` × 8 |
| 1 | `CLEAN` | `GAIN`, `NO-OP`, `NO-OP`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 1 | 48 | MXR M133 Micro Amp, single op-amp | Single op-amp M133; no TONE/BODY |
| 2 | `TREBLE` | `BOOST SET`, `NO-OP`, `NO-OP`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 1 | 40 | Dallas Rangemaster | — |
| 3 | `SCREAM` | `OVERDRIVE`, `TONE`, `LEVEL`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 3 | 72, 0, 40 | Ibanez TS808 | TS808 coupling corners unchanged |
| 4 | `PONY` | `GAIN`, `TREBLE`, `OUTPUT`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 3 | 60, 0, 0 | Klon Centaur | — |
| 5 | `RODENT` | `DISTORTION`, `FILTER`, `VOLUME`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 3 | 80, 10, 40 | Pro Co RAT2 | Pinned to RAT2, not a generic RAT |
| 6 | `DS1` | `DIST`, `TONE`, `LEVEL`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 3 | 70, 0, 80 | Boss DS-1 | — |
| 7 | `DIST+` | `OUTPUT`, `DISTORTION`, `NO-OP`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 2 | -10, 76 | MXR M104 Distortion+ | — |
| 8 | `OD250` | `GAIN`, `LEVEL`, `NO-OP`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 2 | 68, -6 | DOD 250 | — |
| 9 | `OCD` | `DRIVE`, `TONE`, `VOLUME`, `HP/LP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 4 | 70, 6, -6, 0 | Fulltone OCD V2 | No MODE split |
| 10 | `HM1` | `DIST`, `COLOR MIX H`, `LEVEL`, `COLOR MIX L` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 4 | 80, 10, 40, 30 | Boss HM-2W Standard | HM-2W Standard; stored ID 11 (deleted preset) migrates here all-max |
| 12 | `METAL` | `DIST`, `LEVEL`, `HIGH`, `MIDDLE` | `BASS`, `MID FREQ`, `NO-OP`, `NO-OP` | 6 | 82, 40, 0, 0, 0, 20 | Boss MT-2 | Full six-knob panel; EQ bands ±15 dB, mid sweep 200 Hz–5 kHz (manual) |
| 15 | `PUFF` | `SUSTAIN`, `TONE`, `VOLUME`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 3 | 76, 0, -8 | EHX Triangle/V1 Big Muff | Triangle/V1 Big Muff; no split |
| 16 | `FF` | `FUZZ`, `VOLUME`, `NO-OP`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 2 | 70, -10 | Arbiter germanium Fuzz Face | — |
| 19 | `PHASE` | `SPEED`, `NO-OP`, `NO-OP`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 1 | 20 | MXR Phase 90 | — |
| 21 | `DLY1` | `REPEAT RATE`, `INTENSITY`, `ECHO VOLUME`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 3 | 40, 90, 96 | Boss DM-2 BBD | — |
| 22 | `PERC` | `HARMONICS`, `BALANCE`, `NO-OP`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 2 | 74, -8 | Interfax HP-1 | — |
| 23 | `OPUFF` | `SUSTAIN`, `TONE`, `VOLUME`, `TONE SW` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 4 | 74, 0, -8, 1 | EHX current V5-style Op-Amp Muff | Current V5-style Op-Amp Muff; no split |
| 24 | `OCTFUZZ` | `VOLUME`, `SUSTAIN`, `MELLOW-BRITE`, `OCTIVE` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 4 | -8, 72, 0, 1 | fOXX Tone Machine | Panel spelling OCTIVE retained |
| 25 | `GOLD` | `VOLUME`, `NO-OP`, `NO-OP`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 1 | -8 | EarthQuaker Acapulco Gold | — |
| 26 | `RV6HALL` | `TIME`, `TONE`, `E.LEVEL`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 3 | 0, 0, 0 | Boss RV-6 | — |
| 27 | `RV6PLATE` | `TIME`, `TONE`, `E.LEVEL`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 3 | 0, 0, 0 | Boss RV-6 | — |
| 28 | `RV6ROOM` | `TIME`, `TONE`, `E.LEVEL`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 3 | 0, 0, 0 | Boss RV-6 | — |
| 29 | `RV6SPRING` | `TIME`, `TONE`, `E.LEVEL`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 3 | 0, 0, 0 | Boss RV-6 | — |
| 30 | `RV6MOD` | `TIME`, `TONE`, `E.LEVEL`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 3 | 0, 0, 0 | Boss RV-6 | — |
| 31 | `RV6DELAY` | `TIME`, `TONE`, `E.LEVEL`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 3 | 0, 0, 0 | Boss RV-6 | — |
| 32 | `RV6SHIMMER` | `TIME`, `TONE`, `E.LEVEL`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 3 | 0, 0, 0 | Boss RV-6 | — |
| 33 | `RV6DYN` | `TIME`, `TONE`, `E.LEVEL`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 3 | 0, 0, 0 | Boss RV-6 | — |
| 34 | `HOF2ROOM` | `DECAY`, `TONE`, `LEVEL`, `PRE-DELAY` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 4 | 0, 0, 0, 0 | TC Hall of Fame 2 | — |
| 35 | `HOF2HALL` | `DECAY`, `TONE`, `LEVEL`, `PRE-DELAY` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 4 | 0, 0, 0, 0 | TC Hall of Fame 2 | — |
| 36 | `HOF2SPRING` | `DECAY`, `TONE`, `LEVEL`, `PRE-DELAY` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 4 | 0, 0, 0, 0 | TC Hall of Fame 2 | — |
| 37 | `HOF2PLATE` | `DECAY`, `TONE`, `LEVEL`, `PRE-DELAY` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 4 | 0, 0, 0, 0 | TC Hall of Fame 2 | — |
| 38 | `HOF2CHURCH` | `DECAY`, `TONE`, `LEVEL`, `PRE-DELAY` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 4 | 0, 0, 0, 0 | TC Hall of Fame 2 | — |
| 39 | `HOF2MOD` | `DECAY`, `TONE`, `LEVEL`, `PRE-DELAY` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 4 | 0, 0, 0, 0 | TC Hall of Fame 2 | — |
| 40 | `HOF2LOFI` | `DECAY`, `TONE`, `LEVEL`, `PRE-DELAY` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 4 | 0, 0, 0, 0 | TC Hall of Fame 2 | — |
| 41 | `CTXROOM` | `BLEND`, `DELAY`, `DECAY`, `DAMPING` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 4 | 0, -64, 64, 0 | Red Panda Context V1 | Context V1 panel; no V2 PRE/MOD/HI/LO |
| 42 | `CTXHALL` | `BLEND`, `DELAY`, `DECAY`, `DAMPING` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 4 | 0, -64, 64, 0 | Red Panda Context V1 | Context V1 panel; no V2 PRE/MOD/HI/LO |
| 43 | `CTXCATH` | `BLEND`, `DELAY`, `DECAY`, `DAMPING` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 4 | 0, -64, 64, 0 | Red Panda Context V1 | Context V1 panel; no V2 PRE/MOD/HI/LO |
| 44 | `CTXGATED` | `BLEND`, `DELAY`, `DECAY`, `DAMPING` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 4 | 0, -64, 64, 0 | Red Panda Context V1 | Context V1 panel; no V2 PRE/MOD/HI/LO |
| 45 | `CTXPLATE` | `BLEND`, `DELAY`, `DECAY`, `DAMPING` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 4 | 0, -64, 64, 0 | Red Panda Context V1 | Context V1 panel; no V2 PRE/MOD/HI/LO |
| 46 | `CTXDELAY` | `BLEND`, `DELAY`, `DECAY`, `DAMPING` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 4 | 0, -64, 64, 0 | Red Panda Context V1 | Context V1 panel; no V2 PRE/MOD/HI/LO |
| 47 | `VZ63SPRING` | `MIX`, `DECAY`, `TIME`, `TONE` | `TRAILS`, `NO-OP`, `NO-OP`, `NO-OP` | 5 | 0, 0, 0, 0, 0 | Line 6 Verbzilla | TRAILS is a physical OFF/ON switch, not a mode ID |
| 48 | `VZSPRING` | `MIX`, `DECAY`, `TIME`, `TONE` | `TRAILS`, `NO-OP`, `NO-OP`, `NO-OP` | 5 | 0, 0, 0, 0, 0 | Line 6 Verbzilla | TRAILS is a physical OFF/ON switch, not a mode ID |
| 49 | `VZPLATE` | `MIX`, `DECAY`, `TIME`, `TONE` | `TRAILS`, `NO-OP`, `NO-OP`, `NO-OP` | 5 | 0, 0, 0, 0, 0 | Line 6 Verbzilla | TRAILS is a physical OFF/ON switch, not a mode ID |
| 50 | `VZROOM` | `MIX`, `DECAY`, `TIME`, `TONE` | `TRAILS`, `NO-OP`, `NO-OP`, `NO-OP` | 5 | 0, 0, 0, 0, 0 | Line 6 Verbzilla | TRAILS is a physical OFF/ON switch, not a mode ID |
| 51 | `VZCHAMBER` | `MIX`, `DECAY`, `TIME`, `TONE` | `TRAILS`, `NO-OP`, `NO-OP`, `NO-OP` | 5 | 0, 0, 0, 0, 0 | Line 6 Verbzilla | TRAILS is a physical OFF/ON switch, not a mode ID |
| 52 | `VZHALL` | `MIX`, `DECAY`, `TIME`, `TONE` | `TRAILS`, `NO-OP`, `NO-OP`, `NO-OP` | 5 | 0, 0, 0, 0, 0 | Line 6 Verbzilla | TRAILS is a physical OFF/ON switch, not a mode ID |
| 53 | `VZDUCKING` | `MIX`, `DECAY`, `TIME`, `TONE` | `TRAILS`, `NO-OP`, `NO-OP`, `NO-OP` | 5 | 0, 0, 0, 0, 0 | Line 6 Verbzilla | TRAILS is a physical OFF/ON switch, not a mode ID |
| 54 | `VZOCTO` | `MIX`, `DECAY`, `TIME`, `TONE` | `TRAILS`, `NO-OP`, `NO-OP`, `NO-OP` | 5 | 0, 0, 0, 0, 0 | Line 6 Verbzilla | TRAILS is a physical OFF/ON switch, not a mode ID |
| 55 | `VZCAVE` | `MIX`, `DECAY`, `TIME`, `TONE` | `TRAILS`, `NO-OP`, `NO-OP`, `NO-OP` | 5 | 0, 0, 0, 0, 0 | Line 6 Verbzilla | TRAILS is a physical OFF/ON switch, not a mode ID |
| 56 | `VZTILE` | `MIX`, `DECAY`, `TIME`, `TONE` | `TRAILS`, `NO-OP`, `NO-OP`, `NO-OP` | 5 | 0, 0, 0, 0, 0 | Line 6 Verbzilla | TRAILS is a physical OFF/ON switch, not a mode ID |
| 57 | `VZECHO` | `MIX`, `DECAY`, `TIME`, `TONE` | `TRAILS`, `NO-OP`, `NO-OP`, `NO-OP` | 5 | 0, 0, 0, 0, 0 | Line 6 Verbzilla | TRAILS is a physical OFF/ON switch, not a mode ID |
| 58 | `PH3_4` | `RATE`, `DEPTH`, `RES`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 3 | 0, 0, 0 | Boss PH-3 | — |
| 59 | `PH3_8` | `RATE`, `DEPTH`, `RES`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 3 | 0, 0, 0 | Boss PH-3 | — |
| 60 | `PH3_10` | `RATE`, `DEPTH`, `RES`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 3 | 0, 0, 0 | Boss PH-3 | — |
| 61 | `PH3_12` | `RATE`, `DEPTH`, `RES`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 3 | 0, 0, 0 | Boss PH-3 | — |
| 62 | `PH3_FALL` | `RATE`, `DEPTH`, `RES`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 3 | 0, 0, 0 | Boss PH-3 | — |
| 63 | `PH3_RISE` | `RATE`, `DEPTH`, `RES`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 3 | 0, 0, 0 | Boss PH-3 | — |
| 64 | `PH3_STEP` | `RATE`, `DEPTH`, `RES`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 3 | 0, 0, 0 | Boss PH-3 | — |
| 65 | `BF3_STD` | `RATE`, `DEPTH`, `RES`, `MANUAL` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 4 | 0, 0, 0, 0 | Boss BF-3 (digital CODEC/MN101C) | MOMENTARY is footswitch behaviour on Standard tone, not an ID |
| 66 | `BF3_ULTRA` | `RATE`, `DEPTH`, `RES`, `MANUAL` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 4 | 0, 0, 0, 0 | Boss BF-3 (digital CODEC/MN101C) | MOMENTARY is footswitch behaviour on Standard tone, not an ID |
| 67 | `BF3_GATEPAN` | `RATE`, `DEPTH`, `RES`, `MANUAL` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 4 | 0, 0, 0, 0 | Boss BF-3 (digital CODEC/MN101C) | MOMENTARY is footswitch behaviour on Standard tone, not an ID |
| 68 | `L6_BARBER` | `SPEED`, `FDBK`, `UP/DWN/ST`, `MIX` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 4 | 0, 0, 0, 0 | Line 6 M13 v2.0 Rev B | — |
| 69 | `L6_PATTREM` | `SPEED`, `PATTERN STEP 1`, `PATTERN STEP 2`, `PATTERN STEP 3` | `PATTERN STEP 4`, `NO-OP`, `NO-OP`, `NO-OP` | 5 | 0, 0, 0, 0, 0 | Line 6 M13 v2.0 Rev B | Pattern Tremolo: PATTERN STEP 1..4, not a generic pattern phaser |
| 70 | `L6_TRICHR` | `SPEED`, `DEPTH 1`, `DEPTH 2`, `DEPTH 3` | `MIX`, `NO-OP`, `NO-OP`, `NO-OP` | 5 | 0, 0, 0, 0, 0 | Line 6 M13 v2.0 Rev B | — |
| 71 | `L6_RING` | `SPEED`, `DEPTH`, `SHAPE`, `AM/FM SELECT` | `MIX`, `NO-OP`, `NO-OP`, `NO-OP` | 5 | 0, 0, 0, 0, 0 | Line 6 M13 v2.0 Rev B | — |
| 72 | `L6_FREQSH` | `FREQ`, `UP/DWN/ST`, `MIX`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 3 | 0, 0, 0 | Line 6 M13 v2.0 Rev B | — |
| 73 | `L6_ROTDUM` | `SPEED`, `DEPTH`, `TONE`, `DRIVE` | `MIX`, `NO-OP`, `NO-OP`, `NO-OP` | 5 | 0, 0, 0, 0, 0 | Line 6 M13 v2.0 Rev B | — |
| 74 | `L6_ROTHRN` | `SPEED`, `DEPTH`, `HORN DEPTH`, `DRIVE` | `MIX`, `NO-OP`, `NO-OP`, `NO-OP` | 5 | 0, 0, 0, 0, 0 | Line 6 M13 v2.0 Rev B | — |
| 75 | `L6_DIM` | `SWITCH 1`, `SWITCH 2`, `SWITCH 3`, `SWITCH 4` | `MIX`, `NO-OP`, `NO-OP`, `NO-OP` | 5 | 0, 0, 0, 0, 0 | Line 6 M13 v2.0 Rev B | — |
| 76 | `RM102` | `FREQUENCY`, `RATE`, `LFO AMOUNT`, `MIX` | `DRIVE`, `SQUARE-SINE`, `LO-HI`, `NO-OP` | 7 | 0, 0, -127, 0, 0, 0, 0 | Moog MF-102 | LO 0.6–80 Hz / HI 30 Hz–4 kHz |
| 77 | `RMRR` | `VOLUME`, `MIX`, `LPF`, `FREQ` | `SQ/SI`, `HI/LO`, `NO-OP`, `NO-OP` | 6 | 0, 0, 0, 0, 0, 0 | Fairfield Randy's Revenge | LO 0.5–45 Hz / HI 18 Hz–2.4 kHz |
| 78 | `CS3` | `LEVEL`, `TONE`, `ATTACK`, `SUSTAIN` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 4 | 0, 0, 0, 0 | Named analogue/digital unit (see register) | — |
| 79 | `GCB95` | `SWEEP`, `NO-OP`, `NO-OP`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 1 | 0 | Named analogue/digital unit (see register) | — |
| 80 | `CE2` | `RATE`, `DEPTH`, `NO-OP`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 2 | 0, 0 | Named analogue/digital unit (see register) | — |
| 81 | `DEM` | `COLOR`, `RANGE`, `RATE`, `FILTER MATRIX` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 4 | 0, 0, 0, 0 | Named analogue/digital unit (see register) | — |
| 82 | `UV1` | `Speed`, `Volume`, `Intensity`, `Chorus/Vibrato` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 4 | 0, 0, 0, 0 | Named analogue/digital unit (see register) | — |
| 83 | `JHW3` | `SPEED`, `LEVEL`, `DEPTH`, `VIBE` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 4 | 0, 0, 0, 0 | Named analogue/digital unit (see register) | — |
| 84 | `OC2` | `DIRECT LEVEL`, `OCT 1`, `OCT 2`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 3 | 0, 0, 0 | Named analogue/digital unit (see register) | — |
| 85 | `NS2RED` | `THRESHOLD`, `DECAY`, `NO-OP`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 2 | 0, 0 | Named analogue/digital unit (see register) | — |
| 87 | `FENDER63` | `DWELL`, `MIXER`, `TONE`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 3 | 0, 0, 0 | Named analogue/digital unit (see register) | Fender '63 Reverb / 6G15; display FENDER63 |
| 88 | `CE5` | `E.LEVEL`, `RATE`, `DEPTH`, `HIGH FILTER` | `LOW FILTER`, `NO-OP`, `NO-OP`, `NO-OP` | 5 | 0, 0, 0, 0, 0 | Named analogue/digital unit (see register) | — |
| 89 | `PH45` | `SPEED`, `NO-OP`, `NO-OP`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 1 | 0 | Named analogue/digital unit (see register) | — |
| 90 | `PH100` | `SPEED`, `INTENSITY`, `NO-OP`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 2 | 0, 0 | Named analogue/digital unit (see register) | — |
| 91 | `PN2` | `DEPTH`, `RATE`, `PAN/TREM`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 3 | 0, 0, 0 | Named analogue/digital unit (see register) | — |
| 92 | `TR2` | `RATE`, `DEPTH`, `WAVE`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 3 | 0, 0, 0 | Named analogue/digital unit (see register) | — |
| 93 | `VB2STD` | `RATE`, `DEPTH`, `RISE TIME`, `MODE` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 4 | 0, 0, 0, 0 | Named analogue/digital unit (see register) | — |
| 94 | `VB2CUS` | `RATE`, `DEPTH`, `RISE TIME`, `MODE` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 4 | 0, 0, 0, 0 | Named analogue/digital unit (see register) | — |
| 95 | `TSPRSHORT` | `MIX`, `LEVEL`, `DWELL`, `TONE` | `TREM DEPTH`, `TREM RATE`, `TREM TYPE`, `NO-OP` | 7 | 0, 0, 0, 0, -127, 0, 0 | Named analogue/digital unit (see register) | SHORT/LONG/TANK creates slots, not a stored parameter |
| 96 | `TSPRLONG` | `MIX`, `LEVEL`, `DWELL`, `TONE` | `TREM DEPTH`, `TREM RATE`, `TREM TYPE`, `NO-OP` | 7 | 0, 0, 0, 0, -127, 0, 0 | Named analogue/digital unit (see register) | SHORT/LONG/TANK creates slots, not a stored parameter |
| 98 | `DD8GLT` | `TIME`, `FEEDBACK`, `E.LEVEL`, `CARRYOVER` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 4 | 0, 0, 0, 0 | Boss DD-8 GLT mode | MODE fixed to GLT; CARRYOVER is the panel switch |
| 99 | `SL2SLICER` | `TYPE`, `VARIATION`, `ATTACK`, `DUTY` | `BALANCE`, `TEMPO`, `NO-OP`, `NO-OP` | 6 | 0, 0, 0, 0, 64, 90 | Boss SL-2 SLICER (named digital) | TEMPO 40–300 BPM (default 90 ≈ 262 BPM); SL-2 is the named digital slicer |
| 100 | `SG1SLOWGEAR` | `Sens`, `Attack`, `NO-OP`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 2 | 64, 0 | Boss SG-1 Slow Gear | No TEMPO; exact panel labels Sens / Attack |
| 101 | `SWATER` | `RATE`, `DAMP`, `DEPTH`, `LPG` | `MIX`, `VOLUME`, `NO-OP`, `NO-OP` | 6 | 32, 40, 64, 0, 64, 80 | Fairfield Shallow Water | K-field/BBD-style modulator, not a tape echo; no jumpers/trims stored |
| 102 | `MUTRON3` | `MODE`, `PEAK`, `GAIN`, `RANGE` | `DRIVE`, `NO-OP`, `NO-OP`, `NO-OP` | 5 | 0, 0, 48, 0, 0 | Original Mu-Tron III | No reissue LEVEL; MODE LP/BP/HP, RANGE LO/HI, DRIVE UP/DN |
| 103 | `AW2` | `RATE`, `DEPTH`, `MANUAL`, `SENS` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 4 | 32, 48, 0, 48 | Boss AW-2 | Exact AW-2 panel labels |
| 104 | `SMALLSTONE` | `RATE`, `COLOR`, `NO-OP`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 2 | 32, 40 | EHX Small Stone reissue | Small Stone reissue RATE / COLOR |
| 105 | `PH2` | `RATE`, `DEPTH`, `RESONANCE`, `MODE` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 4 | 32, 64, 32, 0 | Boss PH-2 | MODE I/II is one stored two-state switch |
| 106 | `CE1` | `INPUT SENSITIVITY`, `LEVEL CONTROL`, `CHORUS INTENSITY`, `VIBRATO DEPTH` | `VIBRATO RATE`, `CHORUS/VIBRATO`, `NO-OP`, `NO-OP` | 6 | 0, 0, 64, 0, 48, 0 | Boss CE-1 Chorus Ensemble | One two-state CHORUS/VIBRATO switch; reject DIRECT LEVEL/EFFECT LEVEL |
| 107 | `DD5REV` | `E.LEVEL`, `F.BACK`, `D.TIME`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 3 | 64, 56, 48 | Boss DD-5 Mode 6 REVERSE (named digital) | MODE fixed to 6; TEMPO jack is only Modes 8–11, so no BPM is stored; bounded two-block window |
| 108 | `RV7REV` | `LEVEL`, `LIVELINESS`, `DECAY`, `TAILS` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 4 | 72, 48, 64, 0 | DigiTech HardWire RV-7 TYPE=REVERSE (named digital) | TYPE fixed to REVERSE; TAILS is the internal two-state switch; no Lexicon DSP claim |
| 109 | `BLUEBOX` | `BLEND`, `VOLUME`, `NO-OP`, `NO-OP` | `NO-OP`, `NO-OP`, `NO-OP`, `NO-OP` | 2 | -64, 0 | MXR M103 Blue Box | Octave-down fuzz: triggered ÷4 square sub (two cascaded flip-flop stages, stock M103 tap) blended with the fuzz core; two-knob panel only, fuzz drive fixed by the circuit; hardware blend direction (clockwise = more fuzz), sqrt taper, shipped at BLEND −64 (even mix, cleanest measured ÷4 locks) |

## Family summary

- **26–33:** Boss RV-6 HALL, PLATE, ROOM, SPRING, MODULATE, +DELAY, SHIMMER,
  DYNAMIC. Stored `TIME`, `TONE`, `E.LEVEL`; MODE is the slot.
- **34–40:** TC Hall of Fame 2 ROOM, HALL, SPRING, PLATE, CHURCH, MOD, LO-FI.
  Stored `DECAY`, `TONE`, `LEVEL`, `PRE-DELAY`.
- **41–46:** Red Panda Context V1 ROOM, HALL, CATHEDRAL, GATED, PLATE, DELAY.
  Stored `BLEND`, `DELAY`, `DECAY`, `DAMPING`; V2's PRE/MOD/HI/LO are not mixed
  into this pin.
- **47–57:** Line 6 Verbzilla '63 SPRING, SPRING, PLATE, ROOM, CHAMBER, HALL,
  DUCKING, OCTO, CAVE, TILE, ECHO. Stored `MIX`, `DECAY`, `TIME`, `TONE`,
  `TRAILS`; TRAILS is the physical OFF/ON switch, not a mode ID.
- **58–64:** Boss PH-3 4/8/10/12-stage, FALL, RISE, STEP. Stored `RATE`,
  `DEPTH`, `RES`.
- **65–67:** Boss BF-3 STANDARD, ULTRA, GATE/PAN (digital CODEC/MN101C).
  Stored `RATE`, `DEPTH`, `RES`, `MANUAL`; MOMENTARY is footswitch behaviour
  that uses the Standard tone, not a mode ID.
- **68–75:** Line 6 M13 v2.0 unified Rev B names: BARBER POLE, PATTERN PHASER,
  TRI-CHORUS, RING MOD, FREQ SHIFTER, ROTARY DRUM, ROTARY HORN, DIMENSION.
  ID 69 is Pattern Tremolo (`L6_PATTREM`) with `SPEED` and `PATTERN STEP 1..4`.
- **76–77:** Moog MF-102 LO 0.6–80 Hz / HI 30 Hz–4 kHz and Fairfield Randy's
  Revenge LO 0.5–45 Hz / HI 18 Hz–2.4 kHz. Waveform/range switches stay stored;
  these are the only ring-modulation inserts, and there is no 4+4 split.
- **78–97:** CS-3, GCB-95, CE-2, Electric Mistress, Uni-Vibe, JHW3, OC-2, NS-2
  REDUCTION/MUTE, Fender '63 Reverb / 6G15 (`FENDER63`, ID 87), CE-5, Phase 45,
  Phase 100, PN-2, TR-2, VB-2W Standard/Custom, and the three True Spring tank
  slots. `SHORT/LONG/TANK` is never a stored parameter; it creates three slots.
  True Spring defaults are `MIX 0`, `LEVEL 0`, `DWELL 0`, `TONE 0`,
  `TREM DEPTH −127`, `TREM RATE 0`, `TREM TYPE 0`.
- **98:** Boss DD-8 GLT mode. `MODE` is fixed to GLT; stored controls are
  `TIME` (panel 10–400 ms, clamped to 12,800 Q15 samples / 290 ms at 44.1 kHz),
  `FEEDBACK` (GLT depth), `E.LEVEL` and `CARRYOVER`. The momentary footswitch
  performance function is not a
  stored parameter.
- **99–108:** Evidence-gated append-only entries. `SL2SLICER` stores `TYPE`,
  `VARIATION`, `ATTACK`, `DUTY`, `BALANCE` and no TEMPO (Boss SL-2 is the named
  digital substitute; no shutter hardware with this panel was found).
  `SG1SLOWGEAR` stores `Sens`, `Attack` and no TEMPO. `SWATER` stores `RATE`,
  `DAMP`, `DEPTH`, `LPG`, `MIX`, `VOLUME` as a K-field/BBD tape-flavour
  modulator, not a tape echo, with no jumpers/trims stored. `MUTRON3` stores
  `MODE` LP/BP/HP, `PEAK`, `GAIN`, `RANGE` LO/HI and `DRIVE` UP/DN, with no
  reissue LEVEL. `AW2` stores `RATE`, `DEPTH`, `MANUAL`, `SENS`; `SMALLSTONE`
  stores `RATE`, `COLOR`; `PH2` stores `RATE`, `DEPTH`, `RESONANCE`, `MODE` I/II.
  `CE1` stores `INPUT SENSITIVITY`, `LEVEL CONTROL`, `CHORUS INTENSITY`,
  `VIBRATO DEPTH`, `VIBRATO RATE` and one two-state `CHORUS/VIBRATO` switch —
  not separate IDs. `DIRECT LEVEL` / `EFFECT LEVEL` are wrong labels and are
  rejected. `DD5REV` stores DD-5 Mode 6 `E.LEVEL`, `F.BACK`, `D.TIME` with
  `MODE` fixed and no TEMPO/BPM; `RV7REV` stores RV-7 `LEVEL`, `LIVELINESS`,
  `DECAY` and the internal two-state `TAILS` switch with `TYPE=REVERSE`. Both
  use bounded reverse windows and make no bit-identical hardware claim.
  Every unused position in these rows is `NO-OP`.

## Evidence corrections

- `NONE` is `NO-OP` × 8; the UI skips every position.
- `CLEAN` is the single-op-amp MXR M133 Micro Amp, not a generic boost.
- `RODENT` pins Pro Co RAT2, not a generic RAT. `HM1` pins Boss HM-2W Standard;
  `BLUEBOX` (ID 109) is the catalogue's measured ÷2 octave-down fuzz; the
  FZ-2 FUZZ II voice that once held ID 18 measured as a hard clipper with
  no division and was deleted in its favour (stored ID 18 migrates there).
- `PUFF` pins the Triangle/V1 Big Muff and `OPUFF` the current V5-style Op-Amp
  Muff; neither has a further split. `OCD` has no split.
- Context IDs 41..46 pin V1 `BLEND`, `DELAY`, `DECAY`, `DAMPING`. Verbzilla
  `TRAILS` is a physical OFF/ON switch, not a mode ID.
- BF-3 is digital (CODEC/MN101C); `MOMENTARY` is footswitch behaviour using the
  Standard tone, not a mode ID. Line 6 M13 uses the unified Rev B names; ID 69
  is Pattern Tremolo with `PATTERN STEP 1..4`.
- MF-102 range is LO 0.6–80 Hz / HI 30 Hz–4 kHz; Randy's Revenge is LO 0.5–45 Hz
  / HI 18 Hz–2.4 kHz. Ring modulation inserts are only `RM102` and `RMRR`.
- ID 87 is Fender '63 Reverb / 6G15 (`FENDER63`), not a generic spring tank.
- No shutter hardware with the requested panel was found; Boss SL-2 / SL-2
  SLICER is accepted under the named-digital tier with the exact stored panel
  controls above. Appended effects are virtual-analogue interpretations, not
  component-level clones.

## Contradictions resolved

- Line 6 Rev B's 22-model table is authoritative for M13 v2.0; Rev A's 16 models
  are legacy. Internal model selectors are controls, not slots. The unified
  Rev B name for ID 69 is Pattern Tremolo with `PATTERN STEP 1..4`.
- MXR Phase 45 evidence uses the official `CSP105.pdf`/`M290.pdf`: one `SPEED`,
  two stages, mellower than Phase 90. Phase 95 is skipped.
- MF-102 official ranges are LO 0.6–80 Hz / HI 30 Hz–4 kHz; Randy's Revenge is
  LO 0.5–45 Hz / HI 18 Hz–2.4 kHz. These supersede the quick-guide numbers.
- EHX Cathedral has no `CATHEDRAL` mode; the pinned cathedral slot is
  `CTXCATH` (Red Panda Context). `HOF2CHURCH`, `VZCAVE` and `RV6HALL` are their
  own named hardware slots.
- Plugin-only suggestions (gain-dependent PONY, time-dependent DLY1 cutoff,
  METAL pre-clip EQ, PERC diode stage, extra phaser/fuzz expert bands) remain
  cross-check notes, not hardware truth.
- The glitch slot is the named BOSS DD-8 `GLT` mode, not a generic stutter:
  `MODE` is fixed, `FEEDBACK` is GLT depth, and the momentary footswitch action
  is a performance function rather than a stored parameter.
- The appended CE-1 keeps the single `CHORUS/VIBRATO` switch; `DIRECT LEVEL` and
  `EFFECT LEVEL` belong to no pinned CE-1 panel and are rejected.
