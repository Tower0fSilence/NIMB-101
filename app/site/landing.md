# NIMB-101

NIMB-101 is a no-input mixing board for the M-VAVE FM-1: four channels, a
bipolar stereo feedback matrix, a resonant 3-band EQ and four effect inserts in
every loop. There are no oscillators — the board sings from its own accumulated
noise when loop gain passes unity. Keys strike or mute channels and give direct
access to channels, insert slots, bypass and parameter banks; gain, EQ, routing,
loop length and pedal controls shape the sound.

The board includes 22 dirt/preamp models — overdrives, distortions, preamps,
fuzzes, an upper-octave fuzz and a power-amp distortion — a self-contained
six-stage `PHASE` shifter, and the `LP1` / `DLY1` E1 inserts. Each insert has its
own bypass, four parameters and private state. The LOOP page tunes the four
feedback lengths; the DRIFT page controls hum, per-unit hiss and 4× oversampled
clippers.

This is version {{VERSION}}. You install it at your own risk, and the installer
can put M-VAVE's own firmware back.

- [Try it in the browser](emu/). Play the board right here, with sound. It runs
  the same code as the firmware, so you don't need an FM-1.
- [Download {{PKG}}](firmware/{{PKG}}) to use the command-line installer: `python3 tools/fm1_install.py {{PKG}}`.
- The [Manual](manual/) explains the screen, controls, effects and saving.

The source is under MPL-2.0. It's built on fm1-base and felucca-bsp, which come
from Felucca by Leo Kuroshita, Hügelton Instruments.

M-VAVE and FM-1 are trademarks of their owners. NIMB-101 is not affiliated with M-VAVE.
