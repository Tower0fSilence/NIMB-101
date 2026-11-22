# NIMB-101

NIMB-101 is a no-input mixing board for the M-VAVE FM-1. There is no synth
voice: four channels feed a stereo feedback matrix, each channel has a fixed
EQ and a chain of four effects, and the sound is what happens in the loops.
Keys strike a channel or mute it. Everything is driven by knobs and buttons.

This is an early build. E1 has the feedback core; the effect slots currently
offer `NONE`, `LP1` (one-pole low-pass) and `DLY1` (a packed 12-bit delay).
The full 68-effect catalogue comes in E2.

![The NIMB-101 board: four strips, a feedback matrix and the selected effect slot](img/screen-ready.png "NIMB-101 at rest")

---

## The screen

The screen fills all 240×240 pixels, in five bands. The header shows the name,
the tempo and, briefly, the last action (or the free delay-memory count when
idle); a small marker appears while settings are unsaved. The next two bands
hold one pair of channel strips each: channel number, input gain, four effect
slots (filled slots amber, bypassed or empty ones dim) and the low/mid/high EQ.
The selected strip has a bright border. Below them the 4×4 matrix shows every
routing as a bar. The bottom band names the selected slot's effect in large
letters, says whether it is on or bypassed, and lists channel, slot, gain,
output and pan.

## Controls

| Control | What it does |
| --- | --- |
| Keys 1–4 | strike channel 1–4 with a short burst of noise |
| Keys 5–8 | toggle mute of channel 1–4 |
| SELECT knob, SEL / LFO | select channel |
| ALGO knob, FX / ENV | select effect slot 1–4 |
| PRESET knob, OCT− / OCT+ | choose the effect in that slot |
| EDIT button | true bypass of only that insert |
| GLO button | mute the selected channel |
| K1–K4 knobs | input gain, low, mid, high (the EQ is before the inserts) |
| HOME button | reset all feedback state |
| REC button | tap tempo |
| SAVE button | write settings to flash |

Pressing a key does not play a note. It injects energy into a loop, which the
effects and the matrix then shape. Long, changing sounds come from turning
gain, EQ and routing while the loop is running.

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

- **No sound:** press one of keys 1–4 to strike a channel. A muted channel
  stays silent; keys 5–8 toggle mute.
- **Everything is quiet:** check the channel's gain (K1) and whether its
  effect slot is bypassed (EDIT).
- **Loud or unstable:** lower the channel's output or input gain, or reduce a
  matrix bar. The engine's watchdog resets the graph if a sample goes bad.
