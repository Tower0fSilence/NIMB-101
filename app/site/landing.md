# NIMB-101

NIMB-101 is a no-input mixing board for the M-VAVE FM-1: four channels, a
bipolar feedback matrix and a chain of effects in every loop. There are no
oscillators — the board sings from its own feedback noise, played by gain,
resonant EQ and routing. Keys strike a channel or mute it.

This is version {{VERSION}}. You install it at your own risk, and the installer
can put M-VAVE's own firmware back.

- [Try it in the browser](emu/). Play the board right here, with sound. It runs
  the same code as the firmware, so you don't need an FM-1.
- [Download {{PKG}}](firmware/{{PKG}}) to use the command-line installer: `python3 tools/fm1_install.py {{PKG}}`.
- The [Manual](manual/) explains the screen, controls and saving.

The source is under MPL-2.0. It's built on fm1-base and felucca-bsp, which come
from Felucca by Leo Kuroshita, Hügelton Instruments.

M-VAVE and FM-1 are trademarks of their owners. NIMB-101 is not affiliated with M-VAVE.
