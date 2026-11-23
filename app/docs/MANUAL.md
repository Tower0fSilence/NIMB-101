# NIMB-101

NIMB-101 is a no-input mixing board for the M-VAVE FM-1. There is no synth
voice: four channels feed a stereo feedback matrix, each channel has a fixed
EQ and a chain of four effects, and the sound is what happens in the loops.
Keys strike a channel or mute it. Everything is driven by knobs and buttons.

This is an early build. The feedback core is in place, and the effect slots
offer the new dirt group plus the two E1 insert types: `CLEAN`, `TREBLE`,
`SCREAMER`, `KLON`, `RODENT`, `DS1`, `DIST+`, `OD250`, `OCD`, `HM1`,
`CHAINSAW`, `METAL`, `BROWN`, `VH4`, `MUFF`, `FACE`, `BENDER`, `SUBFUZZ`,
`LP1` (one-pole low-pass) and `DLY1` (a packed 12-bit delay). The rest of the
catalogue arrives in later E2 slices.

![The NIMB-101 board: four strips, a feedback matrix and the selected effect slot](img/screen-ready.png "NIMB-101 at rest")

---

## The screen

The screen fills all 240×240 pixels, in five bands. The header shows the last
action in large letters (`INJECT CH2`, `BYPASS DLY1`, or `BOARD` when idle) and,
below the rule, its detail or the free delay-memory count; a small marker
appears while settings are unsaved. `NIMB-101` itself is shown only on the
power-on splash. The next two bands hold one pair of channel strips each:
channel number, input gain, four effect slots (filled slots amber, bypassed or
empty ones dim) and the low/mid/high EQ. The selected strip has a bright border.
Below them the 4×4 matrix shows every routing as a bar. The bottom band names
the selected slot's effect in large letters, says whether it is on or bypassed,
and lists channel, slot, gain, output and pan. In parameter mode it shows the
effect's four knobs and their values instead.

![The parameter page: the four knobs of the selected effect](img/screen-params.png "NIMB-101 in parameter mode")

## Controls

| Control | What it does |
| --- | --- |
| Keys 1–4 | strike channel 1–4 with a short burst of noise |
| Keys 5–8 | toggle mute of channel 1–4 |
| SELECT knob, SEL / LFO | select channel |
| ALGO knob, FX / ENV | select effect slot 1–4 |
| PRESET knob, OCT− / OCT+ | choose the effect in that slot |
| EDIT button (short) | true bypass of only that insert |
| EDIT button (hold ~0.6 s) | open the effect's four parameters on K1–K4 |
| GLO button | mute the selected channel |
| K1–K4 knobs | input gain, low, mid, high (the EQ is before the inserts) |
| K1–K4 in parameter mode | the selected effect's four parameters |
| HOME button | reset all feedback state |
| ARP button | tap tempo |
| REC button | HOLD: ignore new key strikes until pressed again |
| SAVE button | write settings to flash |

The board sings by itself: a permanent low-level noise floor feeds the loops,
and wherever the loop gain passes unity the board self-oscillates. Pressing a
key does not play a note — it injects a short burst of energy that perturbs the
running tone. Long, changing sounds come from turning gain, EQ and routing
while the loop is running. The resonant EQ is the main pitch control: boosting
a band raises its Q and moves the tone, cutting it can drop the loop below
unity and silence the board.

## Effects

Each effect has its own bypass and four parameters, and every channel keeps its
own copy of the state, so the same model can run four times with different
settings. The dirt models share five topologies: a clean/treble boost, a
soft-clipping op-amp stage, a hard-clipping stage, a multi-stage fuzz, and the
sub-octave fuzz. The sub-octave fuzz uses a hysteresis zero-crossing divider
(÷2) mixed into a fuzz stage, so it tracks the loop rather than an input note.

The models are named for their character rather than their trademarks:
`KLON`, `RODENT`, `SCREAMER`, `CHAINSAW` and so on. `HM1` and `CHAINSAW`
are two different heavy-metal voicings. The engine runs at 16 kHz without
oversampling, so high-gain models fold harmonics; that aliasing is part of the
instrument.

## Saving

Settings (matrix, gains, EQ, effect choices and parameters, tempo) live in the
FM-1's flash. Press **SAVE** to write them. A computer can also read and write
the `settings` file over USB using the companion services.

## Audio and screen reader

The internal graph runs at 16 kHz with 12-bit quantised loop state; the FM-1
outputs fixed ~44.1 kHz / 24-bit stereo, so the engine resamples at the very
end. Bluetooth is disabled in this build.

The screen reader announces the board when it asks what is on screen, and
speaks each action as it happens. The emulator page under `web/` has the same
reader as the firmware.

## Troubleshooting

- **No sound:** at the default settings the board should already be singing
  from its noise floor. If it is silent, a channel may be muted (keys 5–8), or
  gain / EQ may have pulled the loop below unity — raise the input gain or the
  mid band. A key strike can also kick a stalled loop back into life.
- **Everything is quiet:** check the channel's gain (K1) and whether its
  effect slot is bypassed (EDIT).
- **Loud or unstable:** lower the channel's output or input gain, or reduce a
  matrix bar. The engine's watchdog resets the graph if a sample goes bad.
