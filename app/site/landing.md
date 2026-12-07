# NIMB-101

NIMB-101 is a no-input mixing board for the M-VAVE FM-1. There are no oscillators
and no synth voices: four identical channel strips each feed their own feedback
loop through four effect inserts (101 effects per slot at 44.1 kHz), and the desk
sings from its own accumulated noise when a loop passes unity. You play it by
gain, EQ, routing, loop length and effect choice. Bypassed effects glow crimson.

![NIMB-101 home mixer: four strips with EQ, volume and level](img/screen.png "The NIMB-101 home mixer")

This is version {{VERSION}} — **beta firmware**: expect rough edges and changes between builds, and back up your settings before experimenting. You install it at your own risk.

**Hardware tested:** installed on a real FM-1 and tested by the author — everything working as expected so far, until the next version.

- [Try it in the browser](emu/). The same firmware code runs right here, with
  sound — no FM-1 needed. (`render/` has the offline WAV renderer.)
- [Install](install/) it from Chrome or Edge, with the FM-1 connected by USB.
- [Back up](backup/) your settings object and four user presets over USB, and
  restore them later.
- [Companion](companion/) reads and writes the saved settings file (228-byte
  NIM4 object) in the browser.
- The [Manual](manual/) explains the screen, the controls and saving in full,
  and the [Cheat sheet](cheat/) is the one-page version for the music desk.

NIMB-101 first boots as a blank desk: every insert slot empty, every volume at
unity, all controls natural — raise the gain and the bare loops drone in unison until you
patch effects in.

M-VAVE and FM-1 are trademarks of their owners. NIMB-101 is not affiliated with
M-VAVE.
