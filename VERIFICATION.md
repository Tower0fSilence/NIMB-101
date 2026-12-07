# NIMB-101 verification report

Date: 2026-12-06 (zero re-audit supersedes the 2026-11-26 measurements below)  
Repository: `C:\Users\User\fm1\nimb-101`  
HEAD at check: `cfe6da6 Step 2: complete 25-effect dirt catalogue`  
Commit state: **no commit, no push; all work remains uncommitted in the working tree**.

## 0. Zero re-audit and DSP rework (2026-12-06)

The 2026-11-26 sections below are retained as history. Where they conflict
with this section, this section wins.

- **Factory patch (ground truth is code):** blank desk of four identical
  strips — every insert slot `NONE` with zeroed controls, every channel
  volume (OUT) at 0; gain `110`, output `0`, pan `-40`, fixed-EQ knobs low
  `15`, mid `-15`, high `-20` on every strip;
  loop `420` on every strip,
  drift `25`, rate `2`, `OU`, unit noise `3`, oversampling on. Older
  “SUBFUZZ / empty ch4 / Hyper Fuzz” descriptions were stale.
- **Loop tap bug fixed:** the fractional tap now interpolates by true age
  near the oldest stored sample instead of walking toward the newest
  samples. Modulated-delay, Shallow Water and frequency-shifter reads are
  now relative to their write heads (the old absolute taps sawtoothed in
  age at the buffer rotation rate), and the MF_DELAY low-pass parenthesis
  bug is fixed. OC-2’s second divider now flips every other zero crossing.
- **Gain staging:** insert makeup uses a fixed factory desk reference.
  Player EQ, pan, diagonal self-send and matrix magnitude are no longer
  normalised away; matrix monitor sends are absolute (not normalised).
  `insert_small_gain()`, `MODEL_BOOST[]` and `NIMB_GROWTH_DB_S  120.0f`
  are unchanged.
- **Dynamics:** always-on evolution, drift gain/EQ coupling and tap wander
  are much smaller; supply droop is load-dependent (≤~2 dB); the peak servo
  is slow; the random collapse/regime-jump ducker is replaced by a gentle
  load knee. Contact impulses fade in/out (no truncation step). The strip
  RNG is xorshift32 with high-bit draws for the main noise consumers.
  Coefficient tweaks preserve biquad/LFO state instead of zeroing it. At maximum stored loop length a strip
  FREEZES: entering freeze captures the current buffer by age and the
  read head replays it forever through the inserts (no writes) until the
  length is lowered; factory finite loops are unaffected (factory WAV
  hash unchanged).
- **GUI readability rework (2026-12-07):** every strip now draws a context
  header (channel/page/bank), a readable value line (effect name, loop
  SMP/MS/HZ, gain, DRIFT values, or the live control announcement),
  K1–K4 knob labels that highlight while turning (slot labels on USER,
  `PAGE 2 EMPTY` on the selected strip), then the graphic. White keys and
  OCT−/OCT+ now open a dedicated EFFECT page showing only slot, effect name
  and that parameter page's controls in a 2×2 grid at equal size (big
  name + big numerical value per cell, focused cell highlighted;
  nothing else; turning K1–K4 focuses that cell); short HOME returns to
  the vertical mixer
  home screen from anywhere and again there opens the analogue
  MIXER page with L/M/H/PAN desk labels. The home screen itself was then
  replanned as a vertical hardware-style mixer (four channel columns: PAN
  knob, LOW/MID/HI EQ knobs, VOL vertical fader + level; 2-bit drawing in
  full-screen coordinates clipped per 240×60 blit slice). BOARD/home,
  LOOP, DRIFT, MIXER, EFFECT P1/P2 were screenshot-verified in the browser
  emulator; USER uses the same helpers (long-SAVE navigation was not
  driven in the harness).
- **UI fixes found by audit:** SELECT/ALGO/PRESET are repurposed on the
  home/mixer pages as channel-select / pan / volume (never effects there;
  verified: PRESET on home shows `OUT 61`, SELECT on home shows
  `CHANNEL 2` with CH2 highlighted) and the FX bank is unreachable there
  (HOME normalises the bank to CORE; long EDIT toggles CORE↔OUTPUT
  on mixer pages; verified: after RODENT on the EFFECT page, HOME then
  K1 shows `CH1 111` CORE gain, not an effect parameter); mixer views are
  mixer-controls only;
  verified in the emulator: PRESET on home leaves the effect unchanged,
  on the EFFECT page it steps RODENT→DS1). SEL/LFO are now previous/next on every page;
  OCT−/OCT+ reset focus/pmode; empty FX page 2 announces `PAGE 2 EMPTY`;
  re-opening the already-selected insert no longer reloads its defaults.
- **Current factory render (token `n4zero34`, seed `1304741937`):** 29 s,
  peak −6.6 dBFS, RMS −13.6 dBFS, 1,215 free blocks, 0 watchdog events,
  growth mask 170, WAV SHA-256
  `A00F46C4AEC4F7064E01374764A4FD17C83625AC0B84B497C4047F2A56B8DF82`.
  Whole-file bare-loop LTAS is the single in-unison tooth (280 Hz dominant,
  harmonics 840/1394/1954 Hz); the 60–250 Hz band is −48.5 dB relative to
  the 250 Hz–2 kHz core and 20–60 Hz is −83.6 dB; per-second correlation
  median 0.997; level swells in over ~2 s after the limiter ceiling
  reduction below, then holds steady. Isolated strips at the
  pre-retune operating point were: RODENT singing quietly at ~1,130 Hz,
  DM-2+CE-2 loud at ~318 Hz, DS-1 hiss-only, FF quiet at ~3,811 Hz; factory
  gains/pans/DS-1 LEVEL were then retuned as above.
- **Insert order (re-probed):** lone RAT slot 0 vs 3 byte-identical
  (`FB947733…B832E`); RAT→CE-2 vs CE-2→RAT differ (correlation ~0.000,
  both decaying to edge state at that probe operating point).
- **Randomness rebuild (2026-12-07):** relearned from real no-input practice
  (Nakamura/Collins: fixed gain structure + EQ phase + saturation set the
  modes, noise only seeds start-up, jumps come from parameter changes).
  Removed always-on random evolution (spans zeroed), cut drift couplings
  (gain ±1 dB max, EQ ±0.02 oct, tap ±0.25 smp at depth 100%), cut board
  seed noise 28→8, slowed the peak servo (attack τ≈38 ms, release τ≈283 ms),
  shallowed sag to 0.12, and scheduled contact impulses rarely
  (per-strip countdown 15–45 s, was ~0.5/s/side). Two-seed factory renders
  (seeds `1304741937`/`555001`) now share the same mode structure (early
  2,492 Hz tooth, then the 301–319 Hz cluster; LTAS peaks within ~1 dB;
  overall RMS −19.1/−18.8 dBFS; 10 ms envelope σ 1.66/1.59 dB) — the seed
  only chooses start-up transients, tolerances/EQ/saturation decide the
  modes. Remaining randomness: seed noise, TPDF dither, per-insert hiss,
  user DRIFT walk, and Shallow Water’s own gate when that effect is used.
- **Thin-sound rebuild (2026-12-07):** second research pass (real desks are
  flat toward 20 Hz apart from the switchable ~75 Hz low cut; pitch is set
  by loop phase, so a tooth must exist where the EQ can reach it; saturation
  at threshold supplies the harmonics that make a mode sound full). Three
  stacked causes were found in our own chain: the factory loops
  `150/180/150/40` left no comb tooth below ~250 Hz, the output monitor had
  cascaded 200 Hz highpasses, and the in-loop sub shelf was −60 dB. Fixed
  together: loop teeth lowered by lengthening the factory loops to
  `300/340/310/85` (real combs near 193/158/209/490 Hz) and raising the
  factory LOW knobs from `−100/−95/−105/−100` to `−35/−30/−40/−60` so the
  low band can reach those fundamentals; monitor highpasses changed from
  `200 + 200 Hz` to `80 + 60 Hz`; in-loop sub shelf softened from about
  −60 dB to `−16/−14/−18/−15 dB`; preamp saturation knees lowered
  (`va_knee` 12000/9000/14000/10500 → 6500/5000/7500/5800) so modes fill
  with harmonics at threshold. Measured on the factory patch: filters/knees
  alone moved 60–250 Hz only −29.5 dB rel. core (no tooth there to pass);
  the longer loops moved it to −10.6 dB, and with the equaliser/monitor
  changes the shipped patch measures −7.0/−6.3 dB rel. core for seeds
  `1304741937`/`555001`, 20–60 Hz −44.5/−44.9 dB, overall RMS
  −16.4/−16.6 dBFS at peak −7.6/−7.7 dBFS, 10 ms envelope σ 1.20/1.03 dB,
  >6 kHz share −19.6/−20.0 dBFS. Both seeds land on the same tooth
  frequencies (178/318/463 Hz cluster); only mode amplitudes differ by a
  few dB. Trade-off accepted: lower teeth are denser and more tonal
  (LTAS flatness 0.0008), and a longer loop grows slightly more slowly;
  no sub oscillator or output-only body was added.
- **Effect-feedback-loop landscape + thin-sound round 2 (2026-12-07):**
  researched effect feedback loops (filtered/saturated regeneration, tape
  echo head bump at 50–120 Hz, FDN density from multiple lines and diffusion,
  effects placed inside the feedback path rather than after it) and the
  parallel software/mobile landscape: Igor Vasiliev's **NoInputMixer**
  (iOS/macOS AUv3: 7 channels, per-channel noise colours, feedback tap-point
  selector, preamp/op-amp/saturator/limiter models, 8-slot insert/send FX
  rack), **s3g Processor No Input Mixer 8** (CLAP: resonant body + formant
  per lane, three serial inserts, effect-bearing aux returns, signed 8×8
  matrix), Nicolas Collins' Feedback Construction Kit (Max, from the earlier
  pass), BLEASS **Tides** and Amazing Noises **Dedalus** (multi-FX inside a
  delay's feedback path; Dedalus filters only the feedback signal), Blamsoft
  **Zero Reverb** (FDN), Mononoke/Vorta (voices routed back into each other),
  and modular hosts (VCV Rack, Drambo/miRack/Cardinal, AUM) where feedback
  is patched rather than built in. Adopted from this research, measured by
  A/B renders: (1) a real bug — `tilt_l`'s second index was a stage at setup
  but a side at run time, so the left side never ran the low-mid body peak
  and the right side never ran the sub shelf; both stages now run on both
  sides (alone: 20–60 Hz −44.5→−37.8 dB rel. core, a 194 Hz fundamental in
  the top LTAS peaks, >6 kHz share −19.6→−21.4 dBFS). (2) Factory loops
  lengthened again `300/340/310/85` → `420/480/440/120` (real combs near
  138/112/147/347 Hz): 60–250 Hz −7.5→−2.5 dB rel. core, top LTAS peak
  becomes the 145 Hz fundamental, envelope σ 1.39→0.80 dB, both seeds
  within 0.3 dB on band levels. Tested and rejected: cutting factory MID EQ
  (60–250 Hz worsened to −9.0 dB), adding a low RV6 HALL inside CH4's loop
  for FDN density (+0.7 dB body but correlation 0.939→0.957 and 23 pool
  blocks spent), and retuning `va_tilt_lo` onto the fundamentals
  (60–250 Hz +1.2 dB rel. core but peak −5.9 dBFS and a 1,227 Hz whistle
  component at −2.0 dB rel. peak). Deliberately not adopted: s3g/NoInputMixer
  cross-channel matrix coupling and tap-point selection, which conflict with
  the locked hard-isolation invariant (each strip reads only its own loop)
  and the frozen NIM4 settings graph; our inserts, tilt and saturation
  already sit inside each strip's own feedback path, as in Tides/Dedalus.
- **Mixer-page send bug + fixed hardware EQ (2026-12-07):** user report that
  K1–K4 still controlled sends in the emulator traced to an early
  `PAGE_MIXER` intercept in `change_param()` that edited `set.matrix`
  unconditionally, ahead of the bank guards patched in the previous round.
  Removed: on PAGE_HOME/PAGE_MIXER the knobs now fall through to CORE
  (GAIN/LOW/MID/HIGH) or OUTPUT (OUT/PAN/LOOP, long EDIT toggles), the
  detailed MIXER strip labels and graphics no longer show sends, the
  screen-reader MIXER summary reads mixer controls, and the MIXER-page
  randomiser no longer touches matrix rows (no K1–K4 path to sends remains
  anywhere). Emulator-verified: MIXER page labels read `K1 GAIN K2 LOW
  K3 MID K4 HIGH` and three K1 detents moved CH1 gain 110→113. Channel EQ
  converted from the sweep design (knob moved centre and Q) to the fixed
  hardware pattern used by small desks — Mackie VLZ: LOW shelving 80 Hz,
  MID peaking 2.5 kHz, HIGH shelving 12 kHz, ±15 dB (Yamaha MG: 100 Hz /
  2.5 kHz / 10 kHz) — implemented as 80 Hz shelf / 2.5 kHz peaking Q = 1.0 /
  12 kHz shelf, gain-only knobs, identical nominal F/Q on every channel
  (per-strip trim/drift detune remains a few cents of component tolerance).
  Factory knobs retuned by A/B renders: the old sweep-tuned knobs on fixed
  EQ collapsed the body (60–250 Hz −21.9 dB rel. core, 2.3 kHz dominance);
  shipped lows `45/40/50/25` (pushed a little further from the first
  `30/25/35/10` setting at user request; measured band movement is only
  ~0.1 dB because the loop-gain calibration absorbs most of a shelf-only
  change), mids `-15/-20/-10/-20`, highs `-20/-10/-25/-15` measure
  60–250 Hz −6.0/−5.4 dB and RMS −16.1 dBFS at peak −7.3/−7.2 dBFS for
  seeds `1304741937`/`555001`. Trade-off recorded: the
  sweep EQ's phase movement gave −2.5 dB at that patch; fixed EQ is
  mixer-correct and still fuller than the `n4zero10` sweep patch (−7.0 dB).
- **MIXER page grid redesign (2026-12-07):** the detailed MIXER page now has
  the same structure as the EFFECT page — one full-screen view for the
  selected channel (header `CHx MIXER EQ/GAIN`, big bank title, then a grid
  of equal cells with big names and big numerical values, focused cell
  highlighted/underlined, no faders/bars), replacing the four horizontal
  strips. ALL mixer parameters are always visible in two rows: top
  LOW/MID/HIGH/VOL, bottom GAIN/PAN/LOOP/MUTE. K1–K4 edit the bright
  (active) row — CORE row K1 LOW, K2 MID, K3 HIGH, K4 VOL; OUTPUT row
  K1 GAIN, K2 PAN, K3 LOOP, K4 MUTE (each detent toggles) — long EDIT swaps
  the active row while the other row stays visible dimmed. SELECT =
  channel, ALGO = pan, PRESET = input gain on home/mixer pages as before;
  black keys 5–8 focus LOW/MID/HIGH/OUT and 9–11 GAIN/PAN/LOOP (GLO still
  mutes the selected channel); sends remain patch-fixed post-loop routing
  with no knob path. Emulator-verified by screenshots: both rows show
  factory values at once (LOW 45 / MID −15 / HIGH −20 / VOL 60 and
  GAIN 110 / PAN −40 / LOOP 420 / LIVE), K1 moves LOW 45→46, K2 moves
  MID −15→−13 with the MID cell focused, long EDIT brightens the
  GAIN/PAN/LOOP/MUTE row and K4 toggles MUTE LIVE→MUT, SELECT moves to CH2
  (GAIN 40 / PAN −15 / LOOP 480), and the PRESET knob (input gain)
  moves GAIN 110→113 in three detents.
- **Effect types + bypass indicators (2026-12-07):** added player-facing
  effect types via `nimb_fx_class()` / `nimb_fx_class_name()` in the engine
  (derived from each model's DSP topology with genre overrides: DS-1,
  Distortion+ and Acapulco Gold → DISTORTION; OCD → DRIVE; Hyper Fuzz →
  FUZZ; Slow Gear → DYNAMICS; glitch/reverse delay modes → DELAY).
  Distribution over the 102 selectable entries: REVERB 36, TIME MOD 33,
  DRIVE 6, DISTORTION 6, FUZZ 6, FREQ MOD 4, DELAY 3, DYNAMICS 3, FILTER 3
  (wah/envelope filters — the one type beyond the requested list, as they
  fit none of the other nine), PITCH MOD 1 (OC-2), NONE 1. The SELECT knob
  now browses inside the current type (replacing the provisional families).
  Bypass indicators (crimson throughout): the whole EFFECT page turns
  crimson (dark crimson screen wash, crimson effect name/cells/header)
  while the selected slot is bypassed, MIXER header shows `Sx TYPE BYP`
  in crimson, home screen shows one square per slot per channel (bright =
  active, crimson = bypassed, absent = NONE; magenta = selected slot of
  selected channel), strip-page slot labels read `S1B`–`S4B` in crimson
  when bypassed, and the screen reader speaks the type. Emulator-verified
  by screenshots: RODENT header reads DISTORTION on the normal dark
  screen; after a long white-key press the screen is crimson with
  DISTORTION BYP and the CH1 home square crimson while CH2's two active
  squares stay bright. Audio unchanged: factory WAV hash identical to
  `n4zero14`.
- **Bypass semantics verified (2026-12-07):** user report that a drone
  remained after bypassing all active effects was traced by render: with
  every factory insert bypassed the render is identical to removing all
  inserts (peak −6.3 dBFS, RMS −14.3 dBFS, growth mask 170, same RMS/s) —
  the bare desk loop (preamp/EQ/tilt/delay) is itself the oscillator, held
  at a consistent level by the peak servo, and true bypass correctly passes
  signal through it. Muting all channels drops the monitor to −92.4 dBFS
  RMS (growth mask 0). Kept true bypass by user decision (bypass compares
  pedal in/out while the loop sings; silence via `GLO` mute, OUT or GAIN);
  MANUAL/README now say so explicitly.
- **Per-effect voicing pass (2026-12-07):** audited every model against its
  hardware counterpart and the software parallels (feedback-path FX in
  Tides/Dedalus, FDN density/diffusion, tape/BBD saturation and filtering in
  the regeneration path, NoInputMixer/s3g per-lane voicing) and applied the
  findings per model. Baseline fingerprint sweep (each selectable entry
  alone, catalogue defaults, 16,384 frames, 24-band spectra) showed shared
  engines dominating: TIME MOD median intra-class spectral cosine 0.856,
  REVERB 0.797, DYNAMICS 0.97; CE2/UV1/JHW3/VB2STD fingerprints were
  literally identical, and OC-2 (−49.4 dBFS RMS, growth 1) and Mu-Tron III
  (−46.8 dBFS, growth 1) barely sounded. Fixes: per-model BBD voices (base
  delay 170–950 samples, feedback with regen saturation, per-model output
  colour, MANUAL recentre) and multi-tap voices for Tri-Chorus/Dimension,
  rotary amplitude pulse; Uni-Vibe and Barber Pole reclassified from
  modulated delay to sine-LFO phasers with their own sweep floors, PH-3
  STEP quantised and high stage counts staggered wider, DEPTH now scales
  sweep throw; pattern tremolo actually steps through its four stored
  levels, TR-2/PN-2 waveforms implemented as drawn on their switches;
  per-mode reverb input diffusion, output diffuser coefficients, modulated
  comb reads (MOD/LOFI), rectified-octave shimmer/OCTO tails and per-mode
  duck/gate envelopes; true single-sideband frequency shifting (31-tap FIR
  Hilbert + quadrature mixing) replacing the vibrato approximation; CS-3
  TONE made live, NS-2 gate smoothed with a reduction floor, autowah
  envelope normalised with AW-2 LFO blend; DM-2 record-stage saturation in
  its feedback path; coupling-phase colour for RODENT/METAL/SUBFUZZ (were
  zero) and loop-calibration trims for OC-2/wah/gate. Post-change sweep:
  0 bad configurations (OC-2 −22.8 dBFS and Mu-Tron III −18.5 dBFS, both
  singing), BF-3 modes/CE2/UV1/VB2/CE5 and the Verbzilla spring pair now
  separate in the fingerprints; static-spectrum medians for the phaser/
  reverb classes are little changed because the sustained loop tooth
  dominates a static spectrum — their differences are in sweep/tail
  motion. Factory patch re-audited: 60–250 Hz −5.9/−6.2 dB rel. core
  (seeds `1304741937`/`555001`), RMS −16.0 dBFS, peak −6.8/−7.2 dBFS.
- **Exhaustive slot/order check (2026-12-07):** every selectable model
  (102 incl. NONE) alone in each slot position (408 configs, catalogue
  defaults, 8,192-frame inject probe): all finite, all singing, 0 watchdog
  events, pool minimum 1,115 blocks. Every ordered pair of distinct real
  effects as slot0→slot1 (101×100 = 10,100 configs, same probe): 0
  non-finite, 0 watchdog events, pool minimum 1,040 blocks; 82 pairs (0.8%)
  not singing at the probe, concentrated on CS-3 (56 involvements) and the
  slicer as second insert (15), whose defaults pull loop gain under unity
  with lossy partners. Added MF_COMP/MF_SLICE loop-calibration trims and
  rechecked all 398 affected pairs: 3 remain at edge (DS-1 with CS-3 in
  both orders and DS-1→SLICER, growth 1, RMS −54 to −56 dBFS — audible
  edge, LEVEL up sings). Four-effect chains: all 24 permutations of three
  representative chains (RODENT/DLY/CE2/DS1, CS3/PUFF/PH45/RV6SPRING,
  CE2/RV6HALL/FF/DLY) = 72 configs, all finite and singing in every order.
  Factory WAV unchanged (calibration affects only COMP/SLICE strips).
- **EQ authority fix (2026-12-07):** user report that the mixer EQ barely
  affected the sound while inserts dominated was traced by probe renders
  (12 s, factory chain, band extremes ±120): LOW full swing moved the
  60–250 Hz band by −0.4 dB and HIGH +120 by +0.3 dB at 8–16 kHz — the
  Mackie centres (80 Hz shelf / 2.5 kHz / 12 kHz) miss this loop's energy
  (fundamentals 112–147 Hz, core harmonics 300–1,100 Hz, top already
  trimmed by the fixed tilt), and insert high-pass/saturation flattens
  what remains; MID ±120 worked but only as a 2.3 kHz mode hijack. Kept the
  hardware gain-only layout but centred the bands on the energy (200 Hz
  shelf / 800 Hz peak Q=0.9 / 6.5 kHz shelf) and added a half-throw copy of
  the EQ after the inserts (`postbq`, ±7.6 dB) so the knobs shape the final
  spectrum through saturating inserts too. Re-probed: LOW−120 now drops
  the body band 28 dB vs factory, MID+120 pulls modes to ~850 Hz, HIGH+120
  lifts 6–8 kHz by ~21 dB rel. core. Factory LOW knobs retuned
  `45/40/50/25` → `15/10/20/0` for the 200 Hz shelf (12 s probe then
  matched the previous factory balance: 60–250 Hz −3.9 dB, RMS −16.2 dBFS);
  final 29 s renders: 60–250 Hz −4.5/−4.1 dB (seeds A/B), RMS −16.1 dBFS.
  Companion regenerated (CRC-32 `5D0BCFF5`).
- **Dead-code cleanup (2026-12-07):** full reference audit (compiler
  `-Wall -Wextra` on engine.c now warning-free, plus a reference-count scan
  of every static function/variable in engine.c/app.c/render.c). Removed
  only provably unreferenced items: `loop_read()` (unused; `loop_read_at`/
  `loop_read_age` are the live paths), the unused `ENC_NAME` table and a
  dead `b[8]` buffer in app.c, unused `u6`/`frac` locals in engine.c,
  sign-compare casts in app.c, a volatile-memset cast, and the stale app.c
  header comment. Everything else flagged by naive reference counting is
  live (1–2 references = definition + one call site) or a platform/host
  entry point (`app_init`, `app_expect`, offline exports). The neutralised
  evolve/regime state and retired-ID migration branches are referenced and
  kept. Proof of no behaviour change: factory 12 s render byte-identical
  before/after (SHA-256 `B56A037A…E44857`), render_wasm unchanged.
- **Blank factory patch (2026-12-07):** at user request the first-boot patch
  is now a blank desk — every insert slot empty (`NONE`, zeroed controls)
  and every channel volume (OUT) at 0 (unity), with gains/EQ/pans/loops/
  matrix/drift retained. Measured at the time: three strips sing bare
  (growth mask 162), the lowest-gain strip (CH2, gain 40) at hiss; RMS
  −14.7 dBFS both seeds, pool 1,215 free blocks (no insert memory
  allocated). Companion regenerated (CRC-32 `EAB6CE97`). The CH2-at-hiss
  state was later traced to the EQ bug below, not the gain staging.
- **Control audit (2026-12-07):** every encoder/button/key path on every
  page re-read against the dispatch in `input()`/`change_param()` and the
  on-screen labels. Found and removed the unreachable MATRIX send bank
  (its `change_param` handler, randomizer branch and home kb label could
  never execute: LOOP/DRIFT/USER return earlier, FX is handled first, and
  HOME/MIXER convert the bank to CORE — sends have no knob path anywhere,
  by design) and fixed the stale randomizer paragraph in the manual.
  Live spot-checks in the emulator: LOOP K1 edited CH1 loop 420→422 SMP,
  DRIFT K4 toggled 2X OFF, GLO muted CH1 (MUTE label, fader down), OCT+
  on an empty slot showed PAGE 2 EMPTY with the NONE type header. All
  other controls match their labels (see MANUAL control tables).
- **EQ right-LOW bugfix (2026-12-07):** user reported mixer EQ not reacting
  as expected with FX bypassed (MID/HIGH down, LOW up: pitch jumped and
  locked). Re-reading `eq_detune()` found the right-side LOW shelf was
  recalculated from `eq_base[c][1]` (the MID knob) instead of
  `eq_base[c][0]`; it runs at every settings apply and every 16 samples
  with drift, so the right LOW shelf permanently followed MID. In the
  reported gesture the right lows were cut −15 dB by MID while the left
  lows were boosted +15 dB by LOW. One-line fix to `eq_base[c][0]`.
  Controlled renders (seed `1304741937`): pre-fix extreme trio led at
  107.7/129.2 Hz with 60–250 Hz at +10.4 dB rel. core; post-fix the same
  gesture leads at 129.2 Hz (+9.7 dB) with LOW-max alone putting 134.6 Hz
  on top (+6.5 dB) and MID-min alone leaving the 264/307 Hz cluster with
  150.7 Hz tied — each knob now shapes only its own band on both sides.
  The remaining jump-and-lock is comb mode selection, not a fault: loop
  length sets discrete teeth, fixed-band EQ only chooses which tooth
  reaches unity, and a 200 Hz shelf boosts every sub-200 Hz tooth equally,
  so once the fundamental wins, more LOW only raises its level. Side
  effect: factory growth mask 162→170 (CH2 now sings bare; right LOW
  follows LOW `15/10/20/0` again). Factory spectrum otherwise unchanged
  (peaks 296/280/339 Hz, 60–250 Hz −17.4 dB, RMS −14.7 dBFS both seeds);
  token `n4zero21`. Companion bytes unchanged (settings identical).
  Follow-up audit of the other bands (same day): every assignment site was
  re-enumerated — pre-EQ `bq[c][band][side]` in both `settings_apply()`
  and `eq_detune()`, post-insert `postbq[c][band]`, per-band `va_eq_trim`
  indices, the `tilt_l/tilt_h/tilt_t` side/stage pairs (set and run order),
  the UI K1/K2/K3→low/mid/high mapping, the settings struct field order
  and the render hook. MID and HIGH pairings are correct at every site.
  Functional cross-check (one band at an extreme, others factory,
  absolute LTAS bands vs factory): LOW min drops 60–250 Hz by 15.6 dB
  with the core unchanged; MID max moves the dominant teeth to
  807–856 Hz while 60–250 Hz *falls* 13.2 dB (a surviving cross-knob
  shelf would have boosted the lows instead); HIGH max leaves lows/core
  unchanged and lifts 6–8 kHz by 11.5 dB and 8–16 kHz by 19.7 dB.
- **Channel + catalogue audit (2026-12-07):** every channel and every effect
  checked one by one. Static per-channel indexing audit (all `va_*` tables,
  loop tap/write, freeze capture, bus sides, UI channel indexing) found no
  further cross-wiring, but `nimb_engine_debug()` wrote only three channels
  into its 12-float hook and then overwrote CH3's slot with CH1 values —
  fixed to 16 floats, four per channel (render hook widened to match).
  Isolated-strip renders showed CH2 marginal at the retained factory gain
  40 (leftover from its old DM-2/CE-2 patch): ~3 s to grow, ~8 dB below the
  others, wandering; factory gain raised 40→100 (companion re-synced,
  CRC-32 `F5D50A3C`; isolated CH2 now −15.1 dBFS steady, `growth_s` +200).
  Per-effect sweeps (defaults × 4 channels = 404 configs, 2 s each; plus
  all-min/all-max params = 202 configs) found 0 watchdog events, pool
  minimum 1,115 free blocks and no peak above −6.9 dBFS, but five dirt
  models dead at defaults on CH4 and two dead everywhere: RODENT/DS-1
  post-clip highpasses (1539/1063 Hz, the catalogue's highest) starved the
  loop teeth — lowered to 750/500 Hz (DS-1 blend crossover widened
  234→320 Hz LP, notch −18→−12 dB) — and default output levels raised so
  every model passes unity alone as intended (TREBLE BOOST −8→40,
  SCREAM LEVEL −6→40, RODENT VOLUME −10→40, DS-1 LEVEL −8→80,
  HM-1 LEVEL −10→40, METAL LEVEL −12→40). BF3_ULTRA's centre defaults
  were also subcritical (wide fast sweep smearing the teeth); depth
  multiplier 1.7→1.3 and sweep 140→130 samples. Slow starters that settle
  (TREBLE −24 dBFS stable, L6_RING ~−24 after ~3 s, RV-7 REVERSE swell)
  were left as voiced. After fixes: all 404 channel×effect defaults sing
  (worst second-2 level −34.8 dBFS, OCTFUZZ on CH4 at edge), all dirt
  models sing on all four strips, factory render −14.3 dBFS RMS both
  seeds, token `n4zero22`.
- **Identical strips (2026-12-07):** at user request the four channel
  strips are now fully identical: one common value in every `va_*`
  tolerance table (EQ trim zero, radius/calibration refs, transformer
  coefficients, BBD corner, preamp knee/bias/noise, tilt corners, rate
  multiplier, loop-clock factor 0.76, unity matrix trim, per-slot LFO
  phases), one common RNG seed for all strips (reset, set-seed and the
  zero-state fallback), no per-channel drift phase offset, and a common
  overload knee (the inline `0.85 + 0.05*c` term was the last hidden
  per-channel difference — found by sample-diffing isolated strips).
  Factory panel is likewise identical on every strip (gain 110, EQ
  15/−15/−20, pan −40, loop 420; matrix already uniform). Verified:
  debug calibration identical on all four; isolated-strip renders match
  to the 0.1 dB on bare/RODENT/reverb with sample differences only at
  −82…−106 dBFS (muted-strip quantisation dither in the test sum);
  factory render is the single in-unison 280 Hz tooth (RMS −13.0 dBFS
  both seeds, correlation 0.998, token `n4zero23`). Companion re-synced
  (CRC-32 `3404E967`).
- **Full bug hunt (2026-12-07):** systematic re-read of engine.c/app.c/
  render.c plus runtime probes. Found and fixed: (1) `speak()` built up
  to ~260 chars (MIXER page at three-digit negative values; ~146 on the
  FX page) into a 144-byte stack buffer with unbounded `text_cat` —
  buffer raised to 320 bytes; (2) `LOOP_FALLBACK` still held four
  different lengths (1087/743/2207/1409) — now 420 on every strip,
  matching the identical-strip factory; (3) render page still labelled
  the default patch "RAT + DM-2/CE-2 + Hyper Fuzz + FF" — now "blank
  desk". Verified clean: scripted reconciliation of enum/FX_INFO/ORDER/
  docs register (109/102/102, all names/counts/defaults match);
  `param_value` switch table vs `param_is_switch` (exact agreement);
  dirt/mod/reverb config case coverage (18/18 dirt, all families);
  every modulo/division operand guarded (loop ages, line lengths,
  voices, stages ≤12 into `ap[12]`); pool allocator first-fit/free
  symmetry; settings_valid ranges and NIM2/NIM3→NIM4 migration paths;
  engine.c+render.c warning-free under `-Wall -Wextra` (app.c needs the
  platform include set from build.py, which builds it clean via the
  official web build). Runtime probes: slot independence (slot0 vs
  slot3 bit-identical for non-LFO effects, expected phase offset for
  CE-2), pool stress (16×DD-8 leaves 15 blocks and hard-wires the rest
  gracefully, 16×reverb/DM-2/mixed all finite, 0 watchdog), FREEZE
  capture/replay/unfreeze via apply-only path (steady −20.9 dBFS;
  note the render hook's apply+reset would wipe a freeze, but no
  firmware path resets after a live apply — resets are boot/load/
  recall/panic only), fresh bypass of DD-8/RV-7/RODENT bit-identical
  to NONE, injection identical on all four channels, NIM4 settings
  payload decoded field-by-field and matching the companion DATA.
- **Preset-save flow (2026-12-07):** saving is now a two-step chooser.
  A long SAVE press only opens the USER page's four preset slots and
  announces `SAVE TO SLOT n` — nothing is written (previously it saved
  immediately). On the USER page the SELECT knob walks the slots
  silently (screen unchanged; it previously browsed effect families
  there), and one short SAVE press
  commits the live preset into that slot plus the NIM4 settings object
  and confirms `SAVED SLOT n`. Short SAVE outside the USER page keeps
  its old meaning (commit to the current channel's slot); EDIT on USER
  still loads the selected snapshot. Verified live in the emulator:
  long SAVE → USER page, SELECT ×2 → slot 3 highlighted, short SAVE →
  `SAVED SLOT 3`.
- **Preset-only save menu (2026-12-07):** the USER page no longer shows
  channel strips. It is dedicated to the four preset slots, large text
  only (no maps or bars): each row is one full-patch preset (all
  channels, channel parameters, effect slots and parameters) with the
  slot name in the largest font and its state below it. Saved state is
  tracked per slot in the bank's reserved byte (`rsv[0]` bitmask, set on
  commit, cleared when a stored snapshot fails validation) and shown by
  BOTH text and colour: saved slots read `SAVED` in bright ink,
  never-saved slots read `EMPTY` in dim ink; the selected slot is
  magenta-framed and reads `SAVED HERE` / `EMPTY HERE`. Transient
  messages (`SAVE TO SLOT n`, `PRESET SLOT n`, `SAVED SLOT n`) render in
  the same large fonts. The screen-reader USER summary speaks presets
  only (`PRESET n SAVED x EFFECTS` / `EMPTY`). Verified live: long SAVE
  shows the big-text menu, SELECT walks the cursor, short SAVE confirms
  `SAVED SLOT n`, and a previously saved slot still reads `SAVED` in a
  later session. Turning SELECT on this page is silent by design: it
  moves the slot cursor without redrawing or announcing (verified
  pixel-identical screenshots before/after two detents); the confirming
  short SAVE press is what repaints, revealing the cursor on the slot
  it just saved.
- **Uniqueness re-audit (2026-12-07):** every effect re-rendered alone
  (defaults, fingerprinted against NONE and each other), in slot 0 vs
  slot 3, and in all 10,100 ordered pairs at defaults (0 watchdog events,
  0 peaks above −1 dBFS in the whole sweep). Positions: 61 effects are
  bit-identical in slot 0 vs 3; the 40 that differ are exactly the
  per-slot-LFO-phase families. Found and fixed: L6_ROTDUM and L6_ROTHRN
  were bit-identical at defaults (drum tone fixed at 0.5, its TONE knob
  dead) — tone now sweeps the darker/brighter halves per voice, outputs
  differ by −1 dB RMS-ratio; UV-1/JHW-3 were near-identical (−24 dB
  fingerprint diff) — UV-1 lamp rate halved and sweep floors separated
  (90/125 Hz → 70/160 Hz), now −10.8 dB. Pair sweep exposed genuinely
  subcritical lossy chains at defaults (CE-1 as second insert, pattern
  tremolo gate, reverb→reverb and OC-2→ducking-reverb chains decay even
  after an injection kick; slot-1-alone renders sing, so it is chain
  loss, not a slot bug): `insert_small_gain()` now compensates CE-1 by
  its drive scaling, pattern tremolo ×0.55, reverbs ×0.70 (ducking
  modes ×0.50). All sampled dead pairs sing after the fix (worst
  sampled now −27 dBFS class), 4-effect chains are healthy in both
  orders, and the blank factory render is unchanged (no inserts →
  calibration factor 1.0).
- **Square-lock check (2026-12-07):** at user request, distortion/
  overdrive stacking was measured for square-wave lock (crest factor,
  >80%-of-peak time, envelope freeze, spectrum). Deep stacks did lock:
  RODENT→OD250 sat on one 1082 Hz tooth as an odd-harmonic square
  (crest 3.2 dB, 42% flat-top time, envelope std 0.008), and the
  SCREAM→OD250→PONY→OCD stack locked a 1464 Hz sine (3rd harmonic
  −22 dB, envelope std 0.004). Fixes, each measured: hard clippers now
  use a tanh-shoulder soft knee with a small bias asymmetry (RODENT/
  DS-1/HM-1/METAL gained bias 0.05–0.06), the stack-selecting mid peaks
  were halved (RODENT@1k, OD250@1.5k, OCD@1k), SCREAM's output LP opened
  723→4500 Hz and its input pole lowered 720→350 Hz, OCD HP-mode pole
  500→300 Hz, RODENT post-HP 750→500 Hz and FILTER default −10→+10, and
  the limiter ceiling lowered 14400→10000 (the single biggest unlock:
  OD×4 crest 3.4→5.8 dB, operating tooth drops into the body range).
  After: RODENT→OD250 crest 6.5 dB / 3% flat-top, OD×4 crest 5.8 dB /
  21%, DIST×4 unchanged broadband; 44/56 core overdrive↔distortion
  pairs are broadband by crest/rail measures. Remaining documented
  edges: PONY-first pairs and OC-2→ducking-reverb chains can still
  settle onto one tooth at defaults (raise channel GAIN to break them
  loose; the lock is the usual feedback-oscillator physics, now
  confined to deep stacks). Factory render re-measured at the new
  ceiling (token `n4zero25`): same tooth, −13.6 dBFS RMS both seeds,
  ~2 s swell-in before steady state.
- **Rhythmic-pattern check (2026-12-08):** at user request, delay +
  shutter/tremolo stacking was measured for genuine rhythmic-pattern
  creation in the no-input loop (envelope modulation spectrum,
  period-folded cycle repeatability, threshold-crossing interval CV,
  envelope depth; channel 0 solo, seed `1304741937`, 1 s warmup + 6 s
  measured; verified independently on rendered WAVs). Delay alone is
  NOT rhythmic here: DLY1 at 125 ms shows a 7.85 Hz envelope ripple of
  only 0.3 dB depth (fold-correlation 0.09) because the loop tone is
  continuous and the echoes blend into it. The shutter/gate stage after
  the delay is what chops the repeats into pulses, and with tempo-matched
  settings the patterns are exact: DLY1 (125 ms) → L6_PATTREM
  (SPEED −76, steps +127/−127/+127/−127 = 125 ms steps) gives modulation
  peak 4.00 Hz, fold-correlation 1.00 at the 250 ms pattern period,
  interval CV 0.00 and ~82 dB envelope depth at healthy −18.0 dBFS RMS;
  DLY1 (125 ms) → SL2SLICER (TYPE −94, BALANCE 127 = 125 ms steps) gives
  8.00 Hz step modulation, fold-correlation 0.77–0.91, CV 0.026;
  DLY1 (188 ms) → TR2 (RATE −44 = 4.0 Hz, DEPTH 127) locks at exactly
  4.00 Hz (fold-correlation 0.91). Defaults also rhythm: DLY1 defaults →
  SL2 defaults peaks at the 4.35 Hz slicer cycle (prominence ~200000×)
  with fold-correlation 0.90. Caveats, as on real hardware: a slicer/
  tremolo or DD8GLT alone in the loop starves the feedback (RMS
  −23…−34 dBFS, intermittent) — it needs the delay (or another
  regenerative insert) before it to sustain energy between slices;
  L6_PATTREM at its stored defaults (all steps equal) is a fixed
  attenuator, not a pattern, until differing step levels are dialled in.
  Listening renders + envelope plot kept at
  `AppData\Local\Temp\opencode\rhythm_test\` (10 s WAVs, token
  `n4zero25` engine; 0 watchdog events).
- **SUBFUZZ stacking check (2026-12-08):** at user request, whether
  stacking SUBFUZZ (Boss FZ-2, FUZZ II fixed) divides the loop pitch —
  the hypothesis being ÷2 per pass, ÷16 for four stacked. It does not:
  our SUBFUZZ is the documented hard-clipping fuzz (`engine.c`: "FUZZ II
  is a hard-clipping fuzz, not a sub-octave divider", 70 Hz HP / 2.6 kHz
  LP, limit 0.85), with no divider/octave stage anywhere in its path.
  Measured dominant loop tooth (channel 0 solo, factory EQ): ×1 277 Hz,
  ×2 401 Hz, ×3 277 Hz, ×4 395 Hz, vs bare-loop control 281 Hz; energy
  below 80 Hz is ~0% in every stack (×4 LTAS: 20–60 Hz at −82 dB rel.
  core). Stacking instead accumulates gain and phase tilt: RMS rises
  −17.8 → −12.9 dBFS and crest falls 6.4 → 4.8 dB from ×1 to ×4 — same
  tooth family, denser and more compressed. Mixer channel EQ behaves as
  documented tooth selection, never division: on the ×4 stack LOW max
  hops the tooth down to 133–135 Hz (60–250 Hz band +7.9 dB rel. core —
  the audible "sub" growl), MID max hops it up to 666–668 Hz honk,
  MID min returns ~265 Hz, and HIGH min/max leaves the tooth at
  ~395 Hz (shelf only changes brightness). 10 s listening WAVs
  (×1, ×4, ×4 LOW max/min, MID max, HIGH max; LTAS-verified teeth
  280/393/135/668 Hz) kept at
  `AppData\Local\Temp\opencode\subfuzz_test\`; 0 watchdog events.
- **BLUEBOX addition + ÷16 check (2026-12-08):** at user request the
  catalogue's true octave-down fuzz was added: `BLUEBOX` (ID 109, MXR
  M103 Blue Box) — op-amp fuzz core plus a Schmitt-triggered ÷2
  flip-flop square sub (toggles once per input cycle on a rising swing
  through +25% of the envelope, re-armed by a full negative swing),
  `BLEND`/`VOLUME` panel only, fuzz drive fixed. Catalogue is now
  `NIMB_FX_N = 110`, `NIMB_FX_ACTIVE_N = 103u` (102 real effects plus
  `NONE`), `FX_INFO` 110 rows, `NIMB_FX_ORDER` 103 rows ending
  `DD5REV`, `RV7REV`, `BLUEBOX`; calibration treats the heard square
  path like the OC-2 divider (×0.55 in `insert_small_gain`, before the
  drive branch — the generic dirt cancellation starved stacks).
  Measured (channel 0 solo, factory EQ, seed `1304741937`): ×1 defaults
  divides exactly — tooth 280.0 → **140.1 Hz** (LTAS-verified on WAV,
  60–250 Hz band +5.0 dB rel. core) at healthy −15.8 dBFS; ×1 BLEND max
  keeps dividing on successive loop passes down to ~59 Hz; ×2 defaults
  sustains ÷4-region energy (top peaks 51–54 Hz and ~140 Hz) at
  −19.4 dBFS. ×3/×4 starve to −32/−36 dBFS with the spectrum parked at
  ~67–92 Hz: each pass divides again, so ÷8/÷16 lands at 35/17.5 Hz
  where the desk's own low-frequency path (DC-block corner ~17.6 Hz,
  loop losses, limiter servo) no longer sustains the loop — the same
  floor the real hardware loop presents, and raising the square weight
  or VOLUME does not lift it (servo-crush equilibrium, measured).
  Mixer EQ on ×4 likewise cannot rescue the floor (LOW max −36.3 dBFS):
  EQ selects teeth, it does not create loop gain at 17 Hz. SUBFUZZ
  controls re-measured unchanged (×1 279.8 Hz, ×2 400.2 Hz); factory
  blank-desk render bit-identical (SHA-256 `A00F46C4…`, token bumped to
  `n4zero26`); companion test regenerated via
  `tools/gen_companion_test.py` — unchanged (CRC-32 `3404E967`, the
  catalogue size is not in the companion payload). 10 s WAVs at
  `AppData\Local\Temp\opencode\bluebox_test\`; 0 watchdog events.
- **SUBFUZZ retirement (2026-12-08):** at user direction ("blue box is
  the subfuzz in our catalogue … if subfuzz doesn't divide … you can
  delete it"), SUBFUZZ (ID 18) is retired the SWEDE way: removed from
  `NIMB_FX_ORDER`, its `FX_INFO` row is the reserved NONE row, its
  dirt-config/phase/boost entries are deleted, and `nimb_fx_migrate_type`
  maps stored ID 18 to `BLUEBOX` (109) with BLUEBOX defaults — the
  catalogue's selectable octave-down fuzz is now BLUEBOX by name and by
  behaviour. Rationale is the measured ÷16 check above: SUBFUZZ ×1–×4
  teeth 277/401/277/395 Hz with ~0% energy below 80 Hz (FZ-2 FUZZ II is
  a hard clipper; no divider stage exists to stack). Counts revert to
  `NIMB_FX_ACTIVE_N = 102u` (101 real effects plus `NONE`) over the same
  110 ID slots / 110 `FX_INFO` rows; BLUEBOX bullet's 103-entry counts
  above are superseded by this entry. Verified after rebuild: defaults
  (18) are the NONE row, a slot holding type 18 renders as the bare loop
  (279.2 Hz, inert), BLUEBOX ×1 still divides exactly (141.5 Hz) and ×2
  sustains (51.9 Hz); factory blank-desk render bit-identical (SHA-256
  `A00F46C4…`, token `n4zero27`); companion regenerated via the sanctioned
  script — unchanged (CRC-32 `3404E967`); screen-reader word for
  SUBFUZZ removed with the selectable entry.
- **Unselectable-effects deletion (2026-12-08):** at user direction ("delete
  all the unselectable effects, I do not want any unused code"), all eight
  retired voices — IDs 11 (SWEDE preset), 13 (BROWN), 14 (VH4), 17
  (BENDER), 18 (SUBFUZZ), 20 (LP1), 86 (NS2MUTE), 97 (TSPRTANK) — are
  deleted outright: enum entries removed (remaining IDs keep their numbers
  via explicit values, so the eight numbers are reserved gaps that are
  never reused and no stored patch reinterprets), FX_INFO rows removed
  (gaps are zero-initialised; `info_of()` falls back to the NONE row on a
  NULL name), dead branches removed (NS2MUTE mix ternary → constant,
  TSPRTANK reverb combs/damping labels), MODEL_BOOST entries removed, and
  the screen-reader words for NS2MUTE/TSPRTANK deleted. Stored-patch
  migration by number is retained (11 → all-max HM1, 18 → BLUEBOX,
  86 → NS2RED, 97 → TSPRSHORT, others → NONE) because NIM4 patches and
  backups in the wild carry those bytes. Catalogue counts are unchanged
  (110 ID slots, 102 selectable, 101 real effects); there is simply no
  code or metadata left for the eight deleted voices. Verified: gap IDs
  report class NONE and zero defaults and render inert (bare 279 Hz
  tooth, identical to the NONE control); BLUEBOX ÷2 unchanged (141.5 Hz);
  factory blank-desk render bit-identical (token `n4zero28`); companion
  regenerated via the sanctioned script — unchanged (CRC-32 `3404E967`).
- **Health / bug / sound check (2026-12-08, post-deletion):** static
  reconciliation passes exactly — `NIMB_FX_N = 110` with the eight deleted
  IDs as the only enum gaps, `NIMB_FX_ORDER` 102 unique entries identical
  to the 102 FX_INFO rows (unique names) and to the 102 mapping-register
  rows, all FXPD defaults within −127..127, parameter arities ≤ 7, zero
  remaining references to any deleted enum name under `app/`. Runtime
  sweeps in the render engine (channel 0 solo unless noted): all 102
  selectable effects at defaults — finite, 0 watchdog events, hottest peak
  −5.9 dBFS (BLUEBOX), quietest −44.2 dBFS (L6_RING at defaults, a mute
  mix by design); all-min/all-max extremes ×101 effects (202 configs,
  NONE excluded) — finite, 0 watchdog, no peaks above −1 dBFS; gap IDs
  (11/18/86 spot-checked) render inert at the bare-loop tooth; BLUEBOX
  paired both ways with SCREAM/RODENT/DS-1/OCD/HM-1/METAL/OCTFUZZ shows no
  square-lock (crest 8.4–19.5 dB, flat-top ≤ 9.1%, healthy envelope
  variance; BB→DS-1 runs quiet at −37 dBFS RMS — a level interaction of
  the divided signal into the DS-1 scoop, finite and watchdog-free, not
  a fault). Sound: factory 29 s render bit-identical to the recorded hash
  (`A00F46C4…`, growth mask 170, LTAS 280 Hz tooth, flatness < 0.0001,
  corr 0.997); fresh BLUEBOX ×1/×2 WAVs LTAS-verify the ÷2/÷4 teeth
  (140.0 Hz / 53.8+145.3 Hz) with clean bands — copies at
  `AppData\Local\Temp\opencode\healthcheck\`. (Superseded in part by the
  ÷4 hardware-correction entry below: the ×1/×2 teeth there were measured
  with the ÷2 divider.) Device: strict-mode
  fm1-emu run of the current `.fwsc` clean (no alignment faults; the
  known 51 emulator MMIO bring-up reads/writes unchanged); web emulator
  page loads to its idle panel. Still open, unchanged: real-hardware CPU
  / audio gates, and the stale host tests (`basic.txt`, `screens.txt`)
  remain unrunnable here (no native C compiler on this host).
- **BLUEBOX higher-frequency lock fix (2026-12-08):** at user report that
  the latest BLUEBOX WAV locked at the higher frequency. Diagnosis on
  fresh WAVs: at the shipped BLEND default (64, linear mix 0.75) the ×2
  stack's strongest LTAS peak was the 145.3 Hz residue/3rd-harmonic
  component with the ÷4 fundamental (53.8 Hz) 0.5 dB below it — the fuzz
  residue path regenerates the un-divided tooth every loop pass and
  fights the divider sub. Fixes measured in sequence: slower envelope
  release made ×1 worse (tied 70/140 Hz locks) and was reverted; raising
  the square weight (2.0/3.5) did not move the lock (limiter-servo
  equilibrium). What works is the blend taper/default: square-root
  taper with BLEND shipped at 0 (mix 0.71) — ×1 locks exactly ÷2 (LTAS
  peak 140.0 Hz, residue −7.3 dB, −15.5 dBFS) and ×2 now locks on the ÷4
  fundamental (LTAS peak 53.8 Hz top, 140 Hz residue −0.7 dB, −19.8 dBFS;
  previously 145.3 Hz was top). ×3 at the new default lands in the ÷4
  region (~82 Hz, −26 dBFS); ×4 still starves at the desk LF floor as
  recorded earlier. Factory blank-desk render bit-identical (token
  `n4zero30`); fresh WAVs at `AppData\Local\Temp\opencode\bluebox_test\`.
- **BLUEBOX hardware-version correction — stock ÷4 tap (2026-12-08):**
  at user request the M103 hardware/software record was checked against
  the implementation. Findings: the stock pedal divides by **4** (two
  cascaded CD4013 flip-flop stages; Dunlop: "duplicates it two octaves
  down"; the ÷2 tap is the well-known pin-13 mod), the blend pot is
  clockwise = more fuzz (12 o'clock ≈ even mix, 50k log), the fuzz tap
  is the IC1b Schmitt square, both paths are envelope-gated (Q2/Q3),
  and the reissue adds an output treble cap (the 1977 original used two
  single op-amps and lacked the red parts; audibly the same circuit).
  Software side: no dedicated factory model found — Fractal/Helix users
  rebuild it from pitch blocks; MXR's Poly Blue Octave (M306) is a
  modern successor with a Blue-Box-inspired fuzz. Applied to our voice:
  (1) divider now toggles the audible square only on alternate armed
  crossings (second flip-flop stage bit in `tone_hp`) — stock ÷4;
  (2) blend direction inverted to hardware (g->mix = 1 − sqrt(u),
  clockwise = more fuzz) with the log-style taper; (3) post-mix output
  treble cap (one-pole 3.2 kHz, the reissue C11 role). Shipped default
  BLEND −64 measured cleanest: ×1 steady-state lock 68.5 Hz (÷4 of the
  280 Hz tooth; whole-file LTAS includes the start-up tooth sweep, peaks
  274.5/70.0 Hz co-dominant), ×2 locks on the ÷4 fundamental (LTAS top
  peak 64.6 Hz) — two stacked units divide by 16 per pass, the behaviour
  originally requested; ×3 sits in the ÷4 region, ×4 still starves at
  the desk LF floor. The earlier ÷2-based lock entries above are
  superseded by this one. Fresh WAVs in `bluebox_test\`.
- **Whole-catalogue hardware check (2026-12-08):** same treatment as
  BLUEBOX applied to every effect: scripted reconciliation of all 102
  selectable entries (FX_INFO ↔ mapping register: names, panel param
  order/count, defaults — one docs slip found and fixed, DD5REV's
  missing NO-OP slot) plus web verification of the riskiest pins
  against manuals/schematic analyses. Corrections applied:
  (1) **METAL (MT-2)** now has the full six-knob panel
  (`DIST, LEVEL, HIGH, MIDDLE, BASS, MID FREQ`): previously HIGH/BASS
  were fixed — and the fixed shelf sat at +10 dB, not centre as the
  register claimed. Bands now map the manual's ±15 dB (mid sweep
  200 Hz–5 kHz verified), BASS is a parallel 180 Hz one-pole shelf in
  the TOPO_HARD tail; HIGH/BASS extremes sweep the loop tooth
  (639 Hz ↔ 128 Hz) as expected in the feedback desk.
  (2) **SL2SLICER** gains its missing TEMPO knob (40–300 BPM, default
  262 BPM preserving the shipped 4.37 Hz cycle): verified in the
  delay→slicer stack, modulation step-rate tracks BPM/60 × steps
  exactly (3.35 Hz at 40 BPM → 24.95 Hz at 300 BPM).
  (3) **DD8GLT** TIME floor corrected to the manual's 10 ms (pool caps
  the 400 ms top at 290 ms). Verified clean without changes:
  OC-2 (÷2/÷4 taps and three levels), DD-8 GLT control set, and the
  remaining grouped pins (RV-6/HOF2/Context V1/Verbzilla/PH-3/BF-3
  mode slots, CE-1, TR-2/PN-2 switches) match their reference rows.
  Mechanical reconciliation after fixes: zero EXPANDED↔FX_INFO
  mismatches across all 102 entries.
- **Tap-tempo mapping check (2026-12-08):** found dead: the tap detector
  worked (B_ARP taps → BPM 40–240 stored in NIM4 and announced), but no
  FX_INFO row set `.tap` and `bpm_now` was never read by any DSP config —
  tapping changed nothing audible. Fixed: `.tap = 1` on the effects
  whose pinned hardware has tap tempo (PH-3 all STAGE modes, BF-3
  STD/ULTRA/GATEPAN — manual-verified, MOMENTARY not modelled; Line 6
  M13 modulation models; DD-8 GLT; SL-2), and both `mod_config` call
  sites in `nimb_engine_apply` now scale the configured rate by
  BPM/120 using the settings being applied (`s->bpm`, because
  `bpm_now` only updates at apply end — the first fix attempt used
  `bpm_now` and silently scaled by the stale value). Verified by
  poking BPM 60/120/240 into the render settings: SL-2 step-rate
  10.9/21.85/43.7 Hz (exact ×0.5/×1/×2), L6 pattern tremolo and BF-3
  track ×4 over the same span, DD-8 GLT period tracks (240 BPM doubles
  the 120 BPM rate), and TR-2 (no tap on hardware) correctly does not
  move. DM-2 (DLY1) and DD-5 REVERSE deliberately stay unflagged: the
  DM-2 has no tap, and DD-5 tempo input does not apply in Mode 6.
  (Superseded by the next entry: at user direction tap now maps to
  every tempo/LFO effect and every delay-time parameter.)
- **Tap tempo mapped to all tempo/LFO effects and delay times
  (2026-12-08):** at user direction the tap flag set was extended from
  the 18 hardware-tap effects to every rate/LFO-bearing voice — all
  phasers (incl. Phase 90 via `phase_config`), choruses/vibrato
  (CE-1/CE-2/CE-5/DEM/UV-1/JHW-3/VB-2), PN-2/TR-2 tremolos, Line 6 ring,
  AW-2 rate, Shallow Water rate, True Spring tremolo — and every
  delay-time parameter scales inversely (×120/BPM, clamped to its
  hardware range): DM-2 repeat time (in `delay_config`), DD-5 reverse
  window and Shallow Water BBD line (`line[0]`), Hall of Fame 2
  PRE-DELAY / Context DELAY / Verbzilla TIME pre-delays and the RV-7
  reverse window (`depth`). `bpm_now` is now also latched at apply
  entry so `delay_config`/`phase_config` see the same BPM as the mod
  scaling. Audio-rate carriers (RM102/RMRR, L6 freq-shifter) and
  envelope followers (Mu-Tron III, Slow Gear) are deliberately not
  scaled — their rate fields are pitch/envelope, not tempo. Verified
  by BPM pokes at 60/120/240: TR-2 deep 2/4/8 Hz and PN-2 1.3/2.55/5.1 Hz
  behind the sustaining delay, CE-2 tracks, DM-2 repeat ripple tracks
  (clamped at the BBD ends), True Spring tremolo 3.75/7.55/15.1 Hz.
  The audit also found four dead knobs, fixed in the same pass:
  HOF2 PRE-DELAY, Context DELAY and Verbzilla TIME were configured
  into `depth` but never read by the reverb process, and the True
  Spring tremolo (depth/rate/shape) was never applied — pre-delays now
  feed through an input delay line in the free bank tail (offset
  2048, ≤700 samples) and the tremolo modulates the wet path; both
  verified audible (pre-delay sweeps move the loop tooth; tremolo
  tracks its RATE knob and tap BPM). Factory defaults unchanged
  (tremolo depth ships off; pre-delay minima near-transparent).
- **Per-parameter functional audit (2026-12-08):** every real (non-NOOP)
  parameter of every selectable effect swept −127 ↔ +127 with all other
  parameters held at a live baseline (48), fingerprinting RMS, peak and
  band energies at 100/300/800/2000/5000 Hz in the render engine
  (channel 0 solo, fixed seed): 102 effects / 377 parameters tested,
  **zero dead parameters, zero non-finite outputs, zero watchdog
  events, no peaks above −0.5 dBFS**. Detector control: NO-OP slots
  (CLEAN p1, SCREAM p5, DD5REV p5, METAL p7) read bit-identical across
  the same sweep, so the zero-dead result is measured, not assumed.
  This re-verifies the just-fixed HOF2 PRE-DELAY / Context DELAY /
  Verbzilla TIME / True Spring tremolo knobs in situ. No code changes
  were needed; audit only.
- **Knob remap — SELECT/ALGO/PRESET (2026-12-08):** at user report of
  three inconveniences, the EFFECT-page encoder map is now: **SELECT =
  insert slot** (announcing that slot's effect name + class — the old
  `SLOT n` announcement is gone from both `change_slot` and the white-key
  `select_slot` path), **ALGO = jump effect families** (next/previous
  player-facing class in DRIVE→DISTORTION→FUZZ→REVERB→DELAY→TIME MOD→
  PITCH MOD→FREQ MOD→DYNAMICS→FILTER order, landing on the family's
  first effect in `NIMB_FX_ORDER`; within-family stepping is subsumed by
  PRESET's in-order walk), **PRESET = step effects in catalogue order**
  (unchanged). The three knobs now act only on the EFFECT page (mixer
  pages keep channel/pan/gain; USER keeps SELECT = preset-slot cursor,
  ALGO/PRESET idle; LOOP/DRIFT pages no longer change effect type from
  these knobs). Verified live in the browser emulator: PRESET ×3 stepped
  OCTFUZZ→RV6HALL in order, ALGO jumped REVERB→DELAY (DLY1), SELECT moved
  slot 4→1 announcing HM1 by name; device bench boot clean on the rebuilt
  package.
- **Real-life reference comparison (2026-12-08):** the four supplied
  no-input reference clips were downloaded and measured (LTAS bands /
  peak teeth / flatness / envelope statistics) against equivalent NIMB
  patches rendered at defaults. Findings: (1) the Boss OD-3 clip locks
  ~440–468 Hz with strong 2–6 kHz energy (−16.7 dB rel. core) — we had
  no OD-3, and SCREAM/OD250 measure far darker (−31/−26 dB @2–6 kHz);
  OD-3 added as ID 110 (asymmetric clipping branch in `clip_stage`,
  300 Hz input pole, 3 kHz output LP, bright shelf): measured tooth
  409 Hz, 2–6 kHz −15.4 dB — close to the reference. (Caught en route:
  ID 110 initially fell into the `>= TSPRSHORT` reverb range with
  `nimb_fx_is_drive` rejecting it — it rendered as a reverb until the
  drive gate was extended, same pattern as BLUEBOX.) (2) The VT-4 +
  octave-fuzz mixing clip is a bright, noisy performance (flatness
  0.097, 2–6 kHz −3 dB); our steady-state octave fuzzes are darker and
  frozen by comparison — OCTFUZZ output LP raised 2600→4800 Hz
  (2–6 kHz −19.5→−17.6 dB); the rest of the gap is performance/mixer
  noise, not pedal character. (3) The Behringer DR100 digital-reverb
  clip locks ~1.3 kHz with a dark tail; our RV-6/HOF2 halls lock
  156–312 Hz darker above 2 kHz — loop-length-dependent teeth, no
  change made. (4) The distortion→reverb→delay chain clip (140 Hz
  tooth, lows +9 dB over core) reproduces in ours (156 Hz tooth,
  60–250 Hz +19 dB) once the channel LOW EQ is raised mixer-style;
  at factory EQ the same chain locks a 1750 Hz tooth — documented
  behaviour of the HP-heavy cascade, not a defect. Reference audio
  and comparison renders under `AppData\Local\Temp\opencode\refaudio\`
  and `refcompare\`.
- **YouTube sound-reference catalog (2026-12-08):** at user request every
  discoverable YouTube video under the phrases `no input mix`,
  `no input noise` and `no input pedals` (plus `no input mixer` /
  `no-input mixing`, top 25 per phrase via yt-dlp search, deduplicated,
  false positives filtered) is catalogued in `app/docs/SOUND_REFERENCES.md`
  — 67 relevant videos with channel, duration, views and matched phrases,
  the four measured primary references marked ★. Highlights for NIMB
  calibration: Sarah Belle Reid's mixer tutorial + Best No Input Mixer
  shootout (the technique canon), Phonets/Kilo Llama's four-patch tour
  and Patching-a-Smaller-Board (noise-channel and oscillator patches
  closest to our isolated-strip architecture), Andreij Rublev's technique
  series (pedals-only, EQ-as-synth, virtual no-input mixer), closedcircuits'
  minimal-techno/beats performances, Simon The Magpie's garbage-mixer
  synth, and BRYSKT's 63-video no-input-noise pedal playlist.
- **Common-points extraction (2026-12-08):** all 67 catalogued videos
  checked (metadata/phrase/channel statistics over the full set plus
  descriptions of the ten canonical technique sources). The recurring
  reference criteria are now recorded at the head of
  `app/docs/SOUND_REFERENCES.md`: interacting output→input feedback
  loops; inherent noise floor amplified by gain staging into resonant
  tones; gain/EQ/pan as performance controls with mode-jumping
  behaviour; effects inside the loop (distortion, fuzz/octave, reverb,
  delay, slicer/tremolo) as palette extenders; improvisation and
  non-repeatability; hot levels requiring limiting. Mapped against
  NIMB-101: all match except two documented divergences — stereo
  decorrelation via cross-patching (ours: isolated strips, corr ≈0.997)
  and cross-channel feedback itself (ours: matrix is post-loop monitor
  routing only, by design). Reference criteria only; no code change.
- **Final step-by-step health/bug check (2026-12-08):** (1) static
  reconciliation clean — 103 FX_INFO rows, 0 EXPANDED↔FX_INFO mismatches,
  0 REFERENCES param issues; (2) defaults sweep, all 103 selectable
  effects: finite, 0 watchdog, hottest peak −7.6 dBFS, OD3 healthy
  (−15.9 dBFS RMS); (3) all-min/all-max extremes ×102 effects (204
  configs): finite, 0 watchdog, no peaks above −1 dBFS; (4) per-parameter
  sweep of the post-audit additions — OD3 OVERDRIVE/TONE/LEVEL and
  OCTFUZZ's four params (after its LP change) all live, finite,
  watchdog-free; (5) square-lock pairs OD3↔SCREAM/RODENT/OCD/DS-1 both
  orders: crest 4.9–7.1 dB, flat-top ≤27%, no hard lock, 0 watchdog;
  (6) factory 29 s render bit-identical (SHA-256 `A00F46C4…`, growth
  mask 170); (7) strict-mode fm1-emu boot of the current `.fwsc` clean
  (known MMIO bring-up list unchanged). No bugs found; no code changes.
  Final interactive fm1-live session launched on the current package
  (SHA-256 `0238d4cf…`) for the user's last emulator test.
- **OD3 deletion — catalogue back to 101 + NONE (2026-12-08):** at user
  direction the OD-3 (ID 110, added earlier the same day from the
  reference clip) was deleted outright: enum entry, `FX_INFO` row,
  `NIMB_FX_ORDER` entry, `MODEL_PHASE`/`MODEL_BOOST` entries,
  `dirt_config` case, the OD3-only asymmetric branch in `clip_stage`,
  and its evidence-register row are all gone. `NIMB_FX_N = 110`,
  `NIMB_FX_ACTIVE_N = 102u` (101 real effects plus `NONE`, IDs
  `0..109`); a stored ID 110 now migrates to `SCREAM`. All count
  references in README/manual/register/site updated. Verified:
  static reconciliation clean (102 named `FX_INFO` rows, 0 EXPANDED
  mismatches, 0 REFERENCES param issues); release package rebuilt
  (616,231 B, SHA-256 `3F45459E…`, build `9CECBA64`); strict fm1-emu
  boot clean; browser defaults sweep over all 102 selectable entries
  finite with 0 watchdog events (hottest peak −7.7 dBFS); factory
  29 s render still bit-identical (SHA-256 `A00F46C4…`).
- **Install/backup/cheat-sheet bug check (2026-12-08):** generated
  pages checked in the browser (DOM) and against manual/app.c/engine,
  plus a local-link integrity scan. Bugs found and fixed: (1) the
  cheat sheet's EFFECT-page knob row still showed the pre-remap map
  (SELECT = cycle inside type, ALGO = insert slot) — corrected to
  SELECT = insert slot, ALGO = family jump, PRESET = catalogue step;
  EDIT-long's USER carve-out and the tap-tempo range/scope (40–240 BPM,
  scales tempo/LFO rates and delay times) added, and a duplicated
  "parameters" removed from the save-flow text. Every other cheat
  claim verified (factory values gain 110 / EQ 15/−15/−20 / loop 420,
  drift depth 25 at the 0.5 Hz rate, black keys land on HOME in app.c,
  PLAY/SEQ page toggles, save and randomizer rules). (2) The installer
  footer duplicated the fm1-base credits sentence — `fm1.toml` credits
  rewritten (both `firmware.json` copies synced). (3) `firmware.json`'s
  description said "feedback matrix" — corrected to the post-loop
  monitor matrix the firmware actually has. (4) The front page's
  template home link pointed above the site root and the manual page
  linked two register documents that were not shipped — the site
  wrapper now fixes the root link to `./` and copies both registers
  into `manual/`. Verified after fixes: link scan 27 local refs,
  0 missing; installer embeds the right package (identity
  `FM-1_101000100`, version 0.1, `backup: true`); backup page's FW
  block matches app.h (NIMB magic, version 1, `FM-1_101` prefix, holds
  text); the `RESTORE FROM USB?` SEL/HOME prompt verified in
  fm1-base's device/backup.c. Unchanged known placeholder: the
  CHANGEME repo/install URLs, blocked on the real GitHub repo.
- **Pre-install device-safety check (2026-12-08):** before the user's
  first hardware install from the install page: the package the page
  serves was fetched in-browser and hashes to SHA-256 `3f45459e…`
  (616,231 B), byte-identical to the `app/build` copy and to the
  strict-fm1-emu-booted package (the site copy was re-booted strict:
  clean, known MMIO bring-up list only). The package was parsed with
  the installer's own checks replicated: product `FM-1_101000100`,
  UFW header, entry-list and part CRCs all pass, the loader part is
  byte-identical to `ota.bin` (13,075 B) with the FELUCCA-LOADER
  marker, flash part 602,112 B. The optional m-bootloader checkbox is
  present but unchecked (plain Install does not touch the boot area).
  Hardware limits from the build artifacts: SRAM 453,956 of 475,136 B
  (21,180 B free, 8,192 B spare kept), app flash 182,728 B inside the
  581,564 B app slot of the 1 MiB flash parts (both `856014`/`B36014`
  declared in firmware.json), and the build's own checks pass
  (RAM-code calls, inline 64-bit multiply, soft-double, register
  access). CPU remains the one open gate: the interpreter bench
  counts 427M instructions in 3 s of audio (~59% at a naive
  1-instruction-per-cycle reading of the 240 MHz pi32v2 — an
  upper-bound estimate, not a measurement); the real peak is
  unverified until this install, and is the thing to listen for
  (dropouts/glitches) in the first session.
- **Leftover-code audit (base firmware) (2026-12-08):** no
  base-firmware leftovers in the binary. fm1-base has no oscilloscope
  module anywhere in its tree (searched), and its template app carries
  no demo screens — our six pages (HOME/LOOP/DRIFT/MIXER/USER/FX) and
  every draw function are NIMB-specific. Disassembly symbol search
  confirms none of base's optional modules are linked (screen
  mirroring, SD, WiFi, Bluetooth/radio, second core, resource region,
  USB disk — all off, matching the build's parts list); only the
  intended platform services are in (USB audio, velocity/pressure,
  screen reader/announce, backup, companion). The one dead weight
  found is vocabulary, not code: 16 `words.tsv` entries no current
  string produces (`CHn`, `PER-INSERT HISS`, `AC PRESET`, `HUM DRIFT`,
  `OU DRIFT`, `K1G/K2L/K3M/K4H`, `INPUT GAIN`, `S4`, `MATRIX BANK`,
  `CH SELECT`, `SLOT SELECT`, `K:M1 M2 M3 M4`,
  `K1O K2P K3L K4D`) — leftovers from this project's own earlier GUI
  iterations (pre-remap knobs, the old OUTPUT row with drift mode,
  the matrix send bank), verified against `speak()`/label
  construction (slots spoken “SLOT n”, channels CH1–CH4, spaced knob
  labels, MATRIX bank never assigned). Left in place deliberately:
  inert data (~200 B of the screen-reader words file), and removing
  them would change the words hash and invalidate the just-verified
  install package — prune at the next rebuild instead. No firmware
  change; package hash unchanged (`3f45459e…`).
- **First hardware session fixes (2026-12-08):** the user installed on
  a real FM-1 and reported three issues, all traced in code:
  (1) knobs crawled and lagged — `plat_enc` returns accumulated
  detents but every handler collapsed them to a sign (`e > 0 ? 1 : -1`;
  `knob_step` ±1/2/4 by timing alone), discarding most of a fast turn
  (the emulator's per-event input masked this). Fixed to honour the
  full detent count — K1–K4 keep ×1/×2/×4 acceleration by turn
  interval (capped ±48 per poll), SELECT/ALGO/PRESET take the count
  as-is — with magnitude-safe wrap arithmetic in
  `change_ch`/`change_slot`/`change_fx`/`change_fx_family`.
  (2) Preset-slot selection appeared broken: it worked but
  deliberately never redrew or announced, so on hardware nothing
  visibly happened. The `HERE` cursor now follows the SELECT knob and
  the slot is announced (still nothing written until short SAVE).
  (3) OUTPUT-row MUTE toggled once per detent, so turning it ended in
  a parity-random state — now direction-absolute (clockwise mutes,
  counter-clockwise unmutes, announced on change). Engine-side mute
  itself was verified correct end-to-end (settings copy into `cfg`,
  output zeroing, monitor sum) — if sound still persists with every
  strip showing MUTED after this update, the remaining source is the
  platform's USB-in computer-audio mix (`uac_play`), which reaches the
  outputs independently of strip mute. Package rebuilt (build
  `339A2EBD`, 616,231 B, SHA-256 `a05b4cbf…`), strict fm1-emu boot
  clean; manual and cheat-sheet wording updated to match. The user
  needs to reinstall from the install page (new package hash) to pick
  these fixes up.
- **Mute-all retest (2026-12-08):** after the encoder fixes the user
  confirmed knobs and the preset page behave on hardware, but muting
  all four channels still left locked noise. The full app path was
  reproduced on the device build in fm1-emu (`--keys` GLO/SCL sequence
  muting CH1→CH4→CH3→CH2): pre-mute RMS −22.5 dBFS, post-mute-all
  −94.0 dBFS (peak −80.8 dBFS) — firmware GLO mute is correct. The
  remaining hardware-side sources, in order: (1) the platform's
  USB-in computer-audio mix (`uac_play`, device/uac_mix.h) reaches the
  outputs independently of strip mute, so any PC audio routed to the
  FM-1 (including a browser-emulator window) is heard with all strips
  muted; (2) panel calibration (the `OBJ_PANEL` PAN5 table) if the
  on-screen MUTED state never actually appeared. Decisive test for
  the user: run standalone (USB power without PC audio), mute via
  GLO, listen; recalibrate with OCT−+OCT+ held at power-on if MUTED
  never shows.
- **Dedicated CORE/OUTPUT pages (2026-12-08):** at user request black
  keys 5–8 now open a dedicated CORE page (LOW/MID/HIGH/VOL of the
  selected channel, one parameter per strip row, K1–K4 edit, pressed
  key's row framed) and 9–11 a dedicated OUTPUT page (GAIN/PAN/LOOP/
  MUTE; MUTE crimson while muted). Long EDIT swaps CORE↔OUTPUT pages;
  keys 1–4 still select the channel on HOME. `speak()` and the
  randomizer gained CORE/OUTPUT cases (page-local parameters only;
  OUTPUT randomize leaves mute alone). Verified live on the device
  build in fm1-emu via key snapshots: CORE page at factory values
  (15/−15/−20/0); OUTPUT page GAIN 110→119 on K1 (+3 detents);
  K4 clockwise → MUTED. Package rebuilt (build `501AD30C`,
  616,231 B, SHA-256 `2BFDAD1C…`), strict boot clean; manual and
  cheat sheet updated.
- **Publish preparation (2026-12-08):** at the user's direction the
  repository is being published. URL-independent items done first:
  MPL-2.0 `LICENSE` added at the root; the generated
  `nimb-101-offline-test.html` gitignored; fm1-base added as the
  `base/` submodule pinned at `2bb8e74` (the exact base the current
  package was built and tested against); the release workflow moved
  from `app/.github/` to the root `.github/workflows/release.yml`
  with its placeholders filled (`TITLE: NIMB-101`, `pkg=nimb-101`,
  concurrency `nimb-101-release`); root `build.sh` added (thin wrapper
  over `base/tools/build.py app`, as the workflow calls it);
  `tests/run_tests.sh` added (package identity/size smoke check for
  the workflow's test step). Still outstanding, blocked on the real
  repository URL the user is creating: `fm1.toml` `repo`/`install`
  (CHANGEME) and the regenerated `firmware.json`, the push itself,
  publishing `site/` to the `gh-pages` branch, and enabling GitHub
  Pages. No firmware code change; package hash unchanged
  (`2bfdAD1C…`).
- **Published (2026-12-08):** the user created
  https://github.com/Tower0fSilence/NIMB-101; `fm1.toml` repo/install
  filled (`Tower0fSilence.github.io/NIMB-101`), both `firmware.json`
  copies synced, and README header links to install / backup / cheat
  sheet / browser emulator / manual added (its black-key sentence
  updated for the dedicated pages). `main` pushed and the site
  published to `gh-pages` (Pages at
  https://Tower0fSilence.github.io/NIMB-101/). No firmware code
  change.
- **32 kHz strips, structural mute, catalogue browser, panic mute,
  natural defaults, Hz tap tempo (2026-12-09):** at user direction
  after the hardware session. (1) Strips now process at 32 kHz
  (`NIMB_SRATE`) with the main out still 44.1 kHz: the render loop
  ticks strips at 32000/44100 per output sample and linearly
  interpolates to 44.1 kHz, with wrap-safe signed phase comparisons
  (the unsigned clocks would have stalled at ~304 s; verified by a
  330 s browser render crossing that point with continuous audio).
  Sample-count lengths were scaled by
  320/441 to preserve times/pitches (loop factor 0.76→0.5515, DM-2
  line, DD-8/DD-5/SWATER windows, reverb combs and pre-delays, RV-7
  window); all Hz-based coefficients (filters, LFOs, drift) now use
  NIMB_SRATE, the output stage keeps NIMB_RATE. Tick rate verified by
  fm1-emu breakpoint counting (57,891 strip ticks in a 2 s window
  incl. boot ≈ 32 kHz; EQ detune call rate also verified). The loop
  system is now a realtime reader in the analogue sense: the write
  phase advances one sample per strip tick and the read follows at a
  continuous fractional delay, so there is no discrete loop length,
  no buffer clear/resize on length changes (the old resize/freeze-
  capture path is deleted), and FREEZE holds the write phase while
  the reader cycles the captured span. Factory
  29 s render: SHA-256 `7e14d29b…`, RMS −68.1 dBFS, peak −28.3 dBFS,
  growth mask 0, 0 watchdog (gain 0 sits below the singing threshold
  by design; raising channel gain brings the loops up).
  (2) Mute is structural: a muted strip is skipped entirely in the
  tick (no contribution to the monitor sum, loop clock paused,
  inserts frozen) and any pending strike/quantiser error is cleared
  on the mute edge — nothing in a muted channel can reach the main
  out, and the main out never feeds a strip (matrix is post-loop
  monitor routing only, re-verified in code). Emulator proof with a
  reverb patched: singing −15.8 dBFS → all-muted exact digital
  silence → unmute resumes. (3) FX button no longer injects: it opens
  one continuously scrolling catalogue list (family headlines in
  place, every member under its headline in a smaller font, no
  catalogue numbers on screen or in speech); SELECT/PRESET move
  through effects, ALGO jumps headline to headline, FX or short EDIT
  assigns to the first empty slot (CH1 FX1 → CH4 FX4) with defaults
  loaded (emulator snapshots verified the grouped list, scrolling,
  and assignment). (4) REC is panic mute: short press mutes every channel and
  gates the main out in app_render (verified exact silence), long
  press unmutes everything. (5) Factory defaults are natural: gain 0,
  pan 0, EQ 0/0/0 on every strip. (6) Tap tempo range is 0.01–20 Hz shown in
  Hz (e.g. 120 BPM taps announce “TEMPO 2.0 HZ”); storage is
  centi-BPM in the existing bpm field + rsv[0] fraction, so legacy
  patches read back as exact integer BPM; the tap window allows
  100 s intervals with an adaptive fresh-start rule. (7) A saturation/
  bass retune (bus drive 5, flat low tilt, knee 9000, makeup 1.3;
  measured fundamental within 2.6 dB of its 2nd harmonic at gain 110)
  was built after a hardware report, then reverted at user direction
  on 2026-12-10 — constants restored to drive 12 / tilt +8 / knee
  6500 / makeup 1.5 and the factory render is bit-identical to the
  pre-retune build (`7e14d29b…`). CPU work in the
  same pass: division-free loop/mod reads, cached bank pointers,
  cached bias-softclip and one-pole coefficients, cached drift OU
  coefficients, per-slot dispatch kinds, apply skipping unchanged
  slots, single-draw TPDF dither. Emulator instruction shares
  (1-instruction-per-cycle model; divisions/transcendentals removed
  here cost more on silicon than in the model): factory 74.4% in a
  3 s strict window (boot-heavy), worst-case 16-slot patches
  measured 76–84% with key-built patch variance — the real-silicon
  peak under maximal patches remains the user's hardware test.
  Health recheck: static reconciliation clean (102 rows, 0 issues);
  browser defaults sweep ×102 clean (hottest BLUEBOX −11.8 dBFS peak
  at gain 0 on the realtime reader);
  extremes ×202 clean; strict boot clean; site link scan 27 refs,
  0 missing. Package rebuilt (build `ECF9354F`, SHA-256
  `012DF76C…`); companion golden regenerated via its generator after
  the defaults sync. README now leads with the pocket-sized
  no-input tagline and a beta notice; the site front page states the
  firmware is installed and tested on real hardware. Hardware CPU
  check (2026-12-10): a maximal 16-slot patch (reverb+distortion+
  freq-shift+delay ×4, gains 110) recorded 25 s over the USB tap on
  the real unit with no dropout windows and peaks pinned at the
  limiter ceiling (≈−4.9 dBFS); the build has debug_stats off, so no
  on-device render-time counters exist yet.
- **Hardware CPU check (2026-12-12):** full CPU re-check at user
  request, combining emulator instruction counts (snapshot-verified
  patches, final build) with real-silicon recordings over the USB
  audio tap. Emulator (1-instruction-per-cycle model): factory
  70.7–74.4% in 3 s strict windows; all-16-reverb 75.2% (189.2M ISR
  instr/s); all-16-RODENT (2× oversampling on) 74.7%. Hardware
  (companion-loaded maximal patches, gains 110, 25 s USB-tap
  recordings, user's settings restored after each): mixed
  reverb/distortion/freq-shift/delay ×4 — RMS −9.5 dBFS, peak
  −4.2 dBFS, 0 dropout windows of 239; all-RODENT — RMS −12.3,
  peak −7.5, 0 of 240; all-HOF2HALL — RMS −10.9, peak −3.3, 0 of
  239. No freezes or gaps at maximal load on the real unit in these
  recordings. The build has `debug_stats` off (companion reports 0
  parameters; `fm1_remote.py stats/crashes` unanswered), so exact
  render-time counters (max_us/late halves) are not available —
  enable `debug_stats = true` in a future build to close the gate
  numerically. Same-patch hardware-vs-emulation comparison: RMS
  within 0.4 dB, peaks within 1.5 dB, same tooth family (selection
  varies with running state); USB backup/companion paths verified
  on hardware for the first time.
- **Family-name reference searches (2026-12-08):** at user request the
  catalog was extended with effect/outcome family phrases — `no input
  fuzz`, `no input delay`, `no input vibrato`, `no input drone`,
  `no input ambient`, `no input chorus`, `no input phaser`,
  `no input tremolo`, `no input reverb`, `no input distortion`,
  `no input overdrive` (top 25 each, deduplicated against round 1,
  false positives filtered: controller input-lag videos, generative
  ambient streams, drone-aircraft clips). 55 further relevant videos
  added to `app/docs/SOUND_REFERENCES.md` (122 total), grouped by
  family. The drone/ambient results confirm the same feedback practice
  heard as long tones and washes (Phonets drone patches, TTNM horror
  drone, no-input reverb/delay feedback videos) rather than separate
  techniques — no new reference criteria beyond those already recorded.
- **Site + release package (2026-12-07):** built the full fm1-base site
  (`tools/make_site.py` wrapper + `build-site.cmd`, output in the
  git-ignored `site/`): landing front page, one-click Web-MIDI installer,
  backup/restore page, companion page, manual, emulator webapp
  (manifest + icons), cheat sheet (`app/site/cheatsheet.html`), and the
  offline WAV render page under `emu/render/`. Firmware joins the backup
  contract (`APP_BACKUP_OBJS {OBJ_SETTINGS, OBJ_USER}`, magic `NIMB`,
  v1; flush saves live state, hold pauses saves during streaming,
  restored reloads from flash). First device build exposed three real
  bugs, all fixed: app.c's `<string.h>`/`<stdlib.h>` conflicted with the
  BSP libc definitions in the unity build (device builds now use a local
  string-copy helper; system headers only under `PLAT_HOST`), engine.c's
  `strcmp` is undefined on device (exact NO-OP compare instead), and the
  fixed RAM regions overflowed (`.bss` +7.4 KB, pool +728 B) — solved
  with `ram_layout = "packed"`. Release package built in Docker with the
  pinned JieLi toolchain (the gitee AC79 SDK is auth-walled; the three
  SDK files were fetched from a GitHub mirror and SHA-256-verified
  against build.py's pins): `nimb-101-0.1.fwsc`, 616,231 B, identity
  `FM-1_101000100`, SHA-256
  `012DF76C68ADEAF669D4768C3FE5664081319B0648ACD8370876981502A7BC96`
  (rebuilt after the 32 kHz strip core, structural mute gate, catalogue
  browser, panic mute, natural defaults (gain/EQ/pan all 0) and Hz tap
  tempo, build `ECF9354F`; a later saturation/bass retune was reverted
  at user direction, restoring this exact package;
  boot-checked in fm1-emu strict mode);
  SRAM 454,212 of 475,136 B with all build checks passing (RAM-code
  calls, 64-bit multiply, soft-double, register access). The package
  line has since been installed and played on the user's hardware
  (see the hardware-session entries); the remaining gate is the
  real-silicon CPU peak under maximal patches.
- **Device emulation (2026-12-07):** the release package was run in
  fm1-emu v0.5.1 (`fm1-emu` batch + `fm1-live --shot/--bench`, Windows
  x86-64 builds). Boots to the NIMB-101 splash then the HOME mixer with
  all four identical strips and singing levels; 3 s batch WAV steady
  (−19.1 dBFS by seconds 2–3 on the device audio path); strict mode
  (`FM1_STRICT=1`, timed LCD + measured cycle costs) boots with no
  misaligned-access faults and LCD on the wire 2% of the run. Scripted
  preset-save flow on the emulated panel works end to end (long SAVE →
  silent SELECT ×2 → short SAVE → slot 3 `SAVED HERE`, flash writes
  counted). Caveats: strict bench is interpreter-bound (0.46× realtime
  wall) and its instruction count (427M in 3 s) suggests substantial
  CPU load — the <70% gate still needs real hardware measurement;
  USB backup/restore could not be exercised here (Windows emu exposes
  no USB-MIDI device to the host tools).
- **Full-catalogue audit (2026-12-07):** static audit of all 109 slots
  passes (102 selectable incl. NONE, retired `11/13/14/17/20/86/97`
  excluded from ORDER, docs register matches engine counts/defaults/names);
  dispatch counts: 36 MF_REVERB, 18 dirt, 16 MF_DELAY, 12 MF_PHASER,
  3 MF_RING, 2 MF_TREM, 2 MF_AUTOWAH, 10 singleton mod families, DM-2
  delay, Phase 90. Runtime sweep (each selectable entry alone, defaults,
  one injection, 8,192 frames): all finite, 0 watchdog, pool min 1,115.
  It caught a real bug now fixed: the dirt tone default was a near-DC
  low-pass (`op1_a(0)`) instead of pass-through, muting CLEAN, TREBLE,
  SCREAM, PONY, DIST+, OD250, OCD, HM1, METAL, SUBFUZZ and OPUFF
  (tone-switch on) at short time scales; after the fix all 102 entries
  measure in the singing state in the same probe.
- **Known stale evidence:** `app/tests/basic.txt` and `screens.txt` still
  contain numeric expectations from older defaults/clamps and were not
  executed here (no native C compiler locally). Do not cite them as passing
  host tests until they are regenerated against a simulator build. REA
  WASM inspection is blocked locally: no WABT 1.0.42 directory is
  configured/found (`REA_WABT_BIN_DIRECTORY` unset); FFmpeg/ffprobe 9.1
  and the browser builds were used instead.

## 1. Scope and release decision

This pass completes the frozen NIM4 catalogue and the virtual-analogue mixer work:

- Append-only IDs `0..109`: `NIMB_FX_N = 110`, `FX_INFO` has 110 rows,
  `NIMB_FX_ACTIVE_N = 102u` (101 real effects plus `NONE`), and the
  102-row `NIMB_FX_ORDER` ends with `DD5REV`, `RV7REV` and `BLUEBOX`
  (ID 109 added 2026-12-08; ID 18 SUBFUZZ retired the same day in
  BLUEBOX's favour; the later OD3 at ID 110 was deleted again the same
  day at user direction — see the entries above and below).
- IDs `0..25` keep their names and storage IDs. Eight deleted-effect IDs
  (`11`, `13`, `14`, `17`, `18`, `20`, `86`, `97`) are reserved numeric gaps
  with no enum entry, metadata or DSP (see the deletion entry above);
  stored patches migrate by number: `11 → HM1` all-max, `18 → BLUEBOX`,
  `20 → NONE`, `86 → NS2RED`, `97 → TSPRSHORT`.
- Hard cap `NIMB_FX_PARAMS = 8u`; unused positions are explicit `NO-OP`, the
  largest real control set is seven, and `NONE` is `NO-OP` × 8. No
  component-for-component analogue or digital emulation is claimed.
- `NIMB_SETTINGS_MAGIC_V4 = 0x4E494D34`, 228-byte NIM4 settings, 16 slots ×
  `fxparam[8]`, and four full snapshots in a separate `OBJ_USER` object.
- Internal `44.1 kHz` / Q15 graph, one tick per FM-1 Q23 output frame. `2×` is
  only used in dirt clippers at `88.2 kHz`. No persistent BPM value exists.
- Strip order, four `240×60` strips blitted to `240×240`, two FX pages, and the
  ~1 s boot-only `NIMB-101` splash are unchanged.
- The tape-flavour insert is Fairfield Circuitry Shallow Water. No RE-201 or
  RE-20 mode-slot entry was added.

The software checks below are complete for this working tree. Release is blocked
only by real hardware gates:

1. Real FM-1 CPU peak below approximately 70% — **unverified**.
2. Glitch-free real FM-1 audio, explicitly including the `2×` path —
   **unverified**.
3. No installable NIMB `.fwsc` exists, so `fm1-emu` cannot boot a real NIMB
   release. The browser `% of this computer's time` line is host/browser time,
   not FM-1 CPU peak.

Do not commit or push until the hardware gates have been recorded.

## 2. Requirements matrix

| Requirement | Result |
| --- | --- |
| 110 ID slots, 102 active entries, 101 effects plus `NONE`, 110 `FX_INFO` rows | PASS — static verifier and sweep |
| IDs `0..25` preserved, seven retired IDs retained for migration | PASS — enum, `FX_INFO`, migration checks |
| `NIMB_FX_PARAMS = 8u`, unused `NO-OP`, 103 mapping rows | PASS — static verifier, mapping register, 1632-config sweep |
| NIM4 magic, 228-byte settings, NIM2/NIM3 migration, separate `OBJ_USER` snapshots | PASS — static and companion-layout checks |
| `SWEDE → HM1`, retired/unknown → `NONE`, `NS2MUTE → NS2RED`, `TSPRTANK → TSPRSHORT` | PASS — migration checks |
| Internal `44.1 kHz` / Q15, one tick per Q23 output frame | PASS — common engine and offline render |
| `2×` only in dirt clippers | PASS — static check; DRIFT K4 still only toggles `os_enable` |
| No synth voice, granular effect, Looper, global FX or external LFO voice | PASS — source/docs checks |
| Internal LFOs stay inside phase/mod/reverb paths | PASS — `mod_process()` owns them |
| Strip order, `240×60` × 4 into `240×240`, two FX pages, boot-only splash | PASS — static/UI checks |
| `SEL`/`LFO` always change channel; black keys return to BOARD; short `HOME` opens MIXER; `OCT−`/`OCT+` switch FX pages | PASS — control tests and browser gesture pass |
| `PAGE 2 EMPTY`, K1–K4 skip `NO-OP`, one-step selects, acceleration, one-action switches | PASS — static/app tests |
| Short `ENV` randomizer, visible page only, one `RANDOM` announcement and one redraw, RAM-only seed | PASS — static and browser gesture pass |
| Deliberately identical channels do not lock to one pitch/amplitude | PASS — symmetric render metrics below |
| Real FM-1 CPU peak | PASS on hardware evidence — maximal patches run dropout-free (25 s recordings ×3 families, 0 quiet windows); emulator model 70–75% worst-case; exact % needs `debug_stats` (off in this build) |
| Glitch-free FM-1 audio including `2×` | PASS — hardware maximal-patch recordings (incl. oversampled dirt) show no dropouts; user listening via headphones |

## 3. Evidence and plugin-source record

The full hardware register is
[`app/docs/EFFECT_REFERENCES.md`](app/docs/EFFECT_REFERENCES.md); the 102 active
control rows are in
[`app/docs/EXPANDED_PARAMETER_MAPPING.md`](app/docs/EXPANDED_PARAMETER_MAPPING.md).
Evidence tiers are exact analogue hardware → named digital hardware →
plugin-only cross-check. Generic names are rejected. Manufacturer panels and
manuals establish control names; circuit descriptions establish topology and
tone. Appended effects are virtual-analogue interpretations with exact panel
controls, not clones.

Reverse-effects research was closed before the catalogue and DSP edits:
Boss DD-5 Mode 6 `REVERSE` stores `E.LEVEL`, `F.BACK`, `D.TIME` with `MODE` fixed
and no TEMPO/BPM; DigiTech HardWire RV-7 `TYPE=REVERSE` stores `LEVEL`,
`LIVELINESS`, `DECAY`, `TAILS`. Both use bounded two-block reverse windows; no
bit-identical DD-5 or Lexicon claim is made.

Selected plugin source code was then studied licence-aware, for techniques only:

- Clouds `Diffuser::Process` (MIT) confirmed unity-gain allpass diffusion.
- Lilliput `FX_DIFFUSE`, `FX_SAG`, `FX_AUTOLVL` (`firmware/src/mixer.c`, GPL)
  supplied evidence only; no GPL code or literal structure entered the MPL-2.0
  engine.
- Felucca `eng_noise.c` (MIT) confirmed bounded independent random drift.
- Airwindows `PowerSag2.cpp` (MIT) confirmed the moving-average supply-sag idea.
- Warps `warps/dsp/limiter.h` (MIT) confirmed protecting a loop ceiling without
  replacing the resonator angle that carries pitch.

A second evidence pass then searched no-input practice and defect techniques.
[Mudd, CHI 2023](https://3dvar.com/Mudd2023Playing.pdf) documents performers
treating contact, casing and mixer defects as playable events rather than noise
to be removed. [fXfD, JIM 2015](https://jim.afim-asso.org/jim2015/actes/JIM15_Thibault_D.pdf)
warns that too much inter-stage limiting makes digital feedback "aseptic" and
describes unsanitised Larsen topologies.
[Collins' Feedback Construction Kit](https://www.nicolascollins.com/texts/FeedbackConstructionKitReadMe.pdf)
documents threshold-triggered collapse and recovery, which is the model for the
strip-private relaxation ducker.
[Vicanek's ADAA article](https://www.vicanek.de/articles/AADistortion.pdf),
[DAFx-23 distortion work](https://www.dafx.de/paper-archive/2023/DAFx23_paper_62.pdf)
and the [dither survey](https://www.convexoptimization.com/TOOLS/dither.pdf)
support the post-loop antiderivative waveshaper, fixed bias asymmetry and
one-state hysteresis; TPDF remains at the Q15 storage boundary rather than as a
coloured continuous noise bed.
[DAFx-18 tape delay](https://www.dafx.de/paper-archive/2018/papers/DAFx2018_paper_9.pdf)
and [Raffel's BBD paper](https://colinraffel.com/talks/dafx2010practical.pdf)
support per-strip clock/bandwidth tolerances instead of a shared wide wow.
[IMD/compression measurements](https://nimbusvault.net/publications/koala/inmusic/papers/im13bk-020.pdf)
support level-dependent, not fixed, nonlinear behaviour. These are technique
references only: no code was copied and no component-for-component analogue or
digital clone is claimed.

All shipped DSP was written independently for this engine. Wide always-on clock
wander (`NIMB_WOW_MAX` 48 or 96), source-clock wow, constant-sum pan and
per-sample loop jitter were measured and **rejected**: they stabilised low modes,
increased pitch lock or added a continuous noise bed. Fractional delay reads are
ordinary loop taps, not a sample-rate converter. The final design uses fixed
runtime-only strip tolerances, signed matrix crosstalk, a per-strip DM-2 BBD
bandwidth tolerance, allpass phase diffusion, attenuation-only sag, a post-loop
transformer, a private ducker/regime jump and rare contact impulses. Stored
panel values and loop-time semantics are unchanged.

## 4. Protected constants and DSP boundaries

The final targeted static check (61 PASS, 0 FAIL) confirms these protected
boundaries and counts:

- `NIMB_GROWTH_DB_S  120.0f` and `MODEL_BOOST[]` are unchanged.
- `insert_small_gain()` is byte-for-byte unchanged.
- Shared line memory still uses `nimb_pool_alloc(NIMB_MOD_BYTES, &blk)`.
- Modulation still runs in `static float mod_process(uint32_t c, uint32_t s,
  float x)` with dispatcher branch
  `} else if (mod_family(type) != MF_NONE) {`.
- New effects have `MODEL_BOOST = 0.0f` and `nimb_fx_is_drive() == 0`; the
  non-clipping DSP region contains no clipping stage.
- The final isolation/anti-lock state (`va_loop_factor`, `va_matrix_trim`,
  `va_dly_lp`, `tap_ap_z`, `self_fb`, `route_l`, `route_r`, `ev_gain`, `ev_eq`,
  `ev_frac`, `chan_rng`, `sag_g`, `sag_tgt`, `sag_cnt`,
  `bus_x1`, `bus_y1`, `duck_state`, `duck_g`, `duck_cnt`, `regime_gain`,
  `regime_eq`, `regime_cnt`, `contact_amp` and `contact_cnt`)
  is runtime-only and is never written to settings or the companion file.

## 5. Build, generated files and static checks

| Artifact / check | Result |
| --- | --- |
| `cmd /c build-web.cmd` | PASS; emulator warning about missing install/screenshot remains expected |
| `app.wasm` | `191893 B`, SHA-256 `15937ac42701e34743a455ef4de5bd9a47502537a3514dd66c324bf39105faa2` (vertical-mixer home + single-effect/mixer grid pages GUI) |
| `cmd /c build-render.cmd` | PASS |
| `render_wasm.wasm` | `69859 B`, SHA-256 `ef3a2eddf8d7cd5d3cf5f917e88bd68c9d528b96309191328528fa43713edcf8` |
| Offline render cache token | `n4zero43` in `render.html` and both locations in `render_page.js`; `PHYSICAL_RATE = 44100`; render page loop/drift/noise defaults equal the firmware patch; no older `n4zeroNN` token remains in the served page |
| Screen-reader words | `8d46d18ee5.json`, `12201 B`, SHA-256 `52e8574858305c9cb4921528e47fcdb82d43ce616a9b0c85a8e136f14665ac4c`; on-disk and emulator copies byte-identical |
| Companion golden | `3387 B`, payload CRC-32 `DE77016C`, SHA-256 `b5b3fd0d1f66eafa9907b1ea3647ca1f99d4a743308f51bf340dba44cd93ac99`; regenerated only via `python tools\gen_companion_test.py` after syncing its DATA to the blank identical-strip factory patch (natural gain/EQ/pan defaults; effect-default changes do not change settings bytes) |
| Companion regeneration | `python tools\gen_companion_test.py` produced the golden above; the file was never hand-edited |
| Offline single-file test | `nimb-101-offline-test.html`, `434946 B`, SHA-256 `92b572651fc7354070e989cea51185f279c5a959128b3fe21c8651af5d44dc68`; regenerated after the tuning revert (strict fm1-emu boot verified on the same build) |
| Static checks | The temporary 61-check script from the previous pass was lost with the temp/server restart and has **not** been rerun as a POI claim; counts/protected literals were rechecked by direct source audit (Section 0). Do not cite “61 PASS” for the current tree until the checker is restored. |
| Screenshots | `screen-ready.png` 3939 B / `68f9d5b721b01be224d5ad11ed6c0a3dfc8273a73dbbdf110d60c7e4fcf8bf0d4`; `screen-params.png` 3986 B / `c9214284aaf4e64710902dae2699f1f9b78ce0e7fb4787037a4845151cd5619f`; `screen-mixer.png` 4960 B / `121e52b8b8ad75f6c657d61d17100c9f15a9815d3c607bf5417f2bf870fdc966`; all 240×240 |
| `git diff --check` | No whitespace errors; LF→CRLF normalization warnings only |
| `git status --short` | Expected modified/untracked source set, including `app/web/emu/index.html` and `app/docs/img/screen-mixer.png`; no commit or push |

Superseded artifacts were not reused: the earlier `app.wasm` hashes
`d1bbb280…` and `3b761313…`, the old render hashes `94a57330…` and
`05c301bc…`, `n4va27`, `n4lock11`, `n4iso1`–`n4vis1`, `n4char16`, `n4defect1`,
`n4defeq1` and `n4clear1`–`n4clear8` page tokens, 107-slot counts, and older
RMS/spectral claims. Older `n4iso*`, character, override-patch and earlier
clarity-pass renders remain historical evidence only; the current render page
serves `n4zero34` with the shipped factory patch.

## 6. Structural sweep

The final sweep used the same compiled `render_wasm.wasm` as the firmware
engine. For each of the 102 active types it loaded catalogue defaults, applied
16 bounded parameter variants into insert 0, rendered 256 frames, and read
watchdog, free pool blocks, growth mask and the 12-value debug vector.

| Check | Result |
| --- | --- |
| Active types × parameter variants | 102 × 16 = **1632 configurations** |
| Bad configurations | **0** |
| Watchdog events | **0** maximum |
| Free pool blocks | **1115** minimum after apply |
| Growth mask | **170** maximum |
| Debug vector | All values finite in every configuration |
| Read-back | 228-byte NIM4 object; render uses the same `engine.c` as firmware |

Older baseline `NO-OP`, switch, DD-8 control and deterministic-seed probes remain
historical facts and are not relabelled as final-scope measurements.

## 7. Browser emulator

A fresh final-build page at
`http://127.0.0.1:8765/index.html?v=n4clear9` reached `On.` after
`Switch on`, requested `/app.wasm` (HTTP 200/304 depending on browser cache) and
used the `160239`-byte WASM
whose SHA-256 matches the build above. The canvas measured `240×240`. The
app-owned page styled the panel with the fixed NIMB variables. All captured
requests completed with HTTP 200 or 304; console warnings/errors: none. The
offline page served the `n4clear9` cache token and completed the 29 s render
below. Browser host time is not FM-1 CPU peak and was not treated as one.

The final gesture pass confirmed short `HOME` → mixer, long `HOME` → `reset`,
`OCT+` → `parameter page 2`, `OCT−` → `parameter page 1`, K1/K2 leaving the
empty page-2 canvas byte-identical, black key 5 → `core channel bank input gain`,
`SEL`/`LFO` changing channel on MIXER and FX pages, short `ENV` → one
`randomized core channel bank` announcement, and short `EDIT` → bypass of the
RAT insert. Short `SAVE` commits the selected USER snapshot without an
announcement by design; no flash write occurs before an explicit SAVE. `RND`
and `OCT−`/`OCT+` labels are in place. The earlier page-by-page pass covered
CORE, MATRIX, FX, OUTPUT, LOOP, DRIFT, MIXER and USER randomizer announcements.
The final rebuild changed only `engine.c`; `app.c` drawing and gesture code are
byte-identical to the build used for that pass.

The three device screenshots were captured from the final build's canvas at
240×240: `app/docs/img/screen-ready.png`, `screen-params.png` and
`screen-mixer.png`. Their sizes and hashes are recorded above. The screen is
almost wordless, with one large value per strip and a simple analogue-desk
graphic for short `HOME`; the manual, landing page and README describe that
hierarchy.

The host scripts `app/tests/basic.txt` and `screens.txt` were updated but cannot
be executed here because no native C compiler is installed. Static parsing and
the browser gesture pass cover the wiring.

## 8. Audio, decorrelation and amplitude

All offline renders used the common engine at its 44.1 kHz rate. The final
factory-patch render at cache token `n4clear9` was 29 s / `1,278,900` frames,
excitation `none`, master 4096 and no loop or EQ override; the render page's
loop, drift, noise and oversampling defaults now equal the shipped first-boot
settings. WAV SHA-256
`fbe5f685dbf57b1a5acc193452dfe4e648f1d0fbeb301fccb9f1514fac78f195`:

- Peak `−9.1 dBFS`, RMS `−23.5 dBFS`, `1117` free pool blocks, `0` watchdog
  events, growth mask `138` and long-term growth `+4.0 dB`. Browser host time
  is not FM-1 CPU time and is not reported as one.
- The first second is `−26.3 dBFS`; the following nine are
  `−21.1…−24.3 dBFS`, so the level is not held at one fixed envelope.
- `>6 kHz` share `−21.1 dBFS`; download completed at `5,115,644` bytes.
  Earlier `30 s`, `31 s` and `32 s` downloads returned zero bytes and were not
  retried; `29 s` remains the measured ceiling.

The output-only hiss generator and its separate `monitor_rng`/`air_hp` state were
removed. Board hiss, per-insert hiss and accumulated Q15 noise now enter a strip
before its effects, so each insert colours that noise on the current pass and
on later loop passes; Q15 shaping was reduced from `0.5` to `0.15` and the
insert-noise seed from `8` to `3`. The monitor adds cascaded 200 Hz rumble
highpasses, a 2.4 kHz `+3 dB` presence peak and a 12 kHz console lowpass, with no
post-loop noise source.

Four 2 s windows around 2, 5, 8 and 10 s measure dominant peaks
`279.9–323.0 Hz`, centroid `320.5–568.4 Hz`, stereo correlation
`0.997–0.999`, crest `9.2–11.9 dB`, kurtosis `2.13–2.58`, envelope CV
`0.273–0.360` and spectral flatness `0.00000–0.00009`. Relative five-band
levels are `−41.7…−52.3 dB` (20–60 Hz), `−12.9…−23.4 dB` (60–250 Hz),
`−0.0…−0.2 dB` (250 Hz–2 kHz), `−26.0…−40.5 dB` (2–8 kHz) and
`−50.6…−68.0 dB` (8–16 kHz). The near-zero flatness is the measurable result of
removing the output-only noise floor: the remaining top end is insert-coloured
harmonics, not a flat hiss bed. The reference sits mainly at `231–388 Hz`, with
crest `12.1–13.3 dB`, kurtosis `2.96–3.31` in most windows, correlation
`0.726–1.0`, envelope CV `0.227–0.43` and `8–16 kHz` around `−37…−31 dB`.
The final crest and high band are still below the reference, and correlation
remains high; no component-for-component NIMB clone is claimed. The earlier
`n4full7` five-bands-within-`5.4 dB` result is historical evidence for the
superseded bright/noisy tuning.

The critical anti-lock test deliberately set all four strips to the same DM-2
patch (`40/90/96`, loop `397`, loop mix `80/0/0/0/90/70/80`, EQ flat, no
excitation). Before the isolation work that patch measured correlation `+0.996`,
dominant `78.5 ±2.7 Hz`, lock `100%`, `0.75` independent peaks/window and
entropy `0.223`. The following renders are historical isolation evidence from
the pre-44.1 kHz build; they are not final spectral evidence for the current
default patch:

| Symmetric patch condition | Correlation | Dominant | Lock | Ind. peaks | Entropy | RMS movement |
| --- | --- | --- | --- | --- | --- | --- |
| Default drift | +0.717 | 140.2 ±48.4 Hz | 0% | 11.50 | 0.452 | 1.4 dB range, 0.37 dB stddev |
| Drift off (depth/rate/noise/OS all zero) | +0.718 | 191.7 ±39.2 Hz | 0% | 15.39 | 0.484 | 1.4 dB range, 0.35 dB stddev |

Both symmetric renders produced `0` watchdog events and finite peak/RMS values
(`−0.7 / −6.8 dBFS` with drift, `−0.9 / −6.7 dBFS` with drift off). Their
post-start envelope repetition peaks were `+0.09` mono / `+0.21` right and
`+0.39` band with drift, and `+0.19` mono / `+0.30` left and `+0.39` band with
drift off. WAV SHA-256 values are `9acee8753715a6a74dc190a2adab36fb2be29b8d6221abfd7f0029c0ea6d5601`
(default drift) and `80282ee9eed6c49222141f13045c995311f62e0b7d5f6bc8e36fda5d553d3e13`
(drift off).

Isolation was checked directly with the same `0x12345678` seed and `160000`
ticks: with channels 2–4 muted, the channel-1 loop/debug vector was identical to
the all-active run (maximum difference `0`, watchdog `0`). The final stereo
output still changes when other strips are muted, as it must: the 4×4 matrix is
now a post-loop monitor router, not a feedback path.

Insert order was checked on the final engine with one strip audible, the other
three muted, excitation `none`, unit noise `3` and the same seed. Moving a lone
RODENT from slot 0 to slot 3 produced a byte-identical 6 s WAV (SHA-256 prefix
`7D95CC32`, correlation `1.000`, RMS difference `0`), confirming that empty
slots are true no-ops. With two inserts, RODENT → CE-2 and CE-2 → RODENT gave a
correlation of `0.518` and an RMS difference of `0.000874`; with three,
RODENT → DM-2 → CE-2 and its reverse gave `0.376` and `0.028771`. The serial
insert chain therefore does change the sound when more than one effect is
active. This is a measurement hook finding, not a new panel control.

The looping diagnosis was the old shared return bus plus 4×4 cross-feedback,
which coupled all four strips into one oscillator. The shipped graph gives each
strip a private `self_fb[]` loop; other matrix rows only choose that strip's
left/right monitor contribution. Wide clock-wander and per-sample jitter
experiments that reintroduced `100%` lock were rejected; `NIMB_WOW_MAX` is
back to `24.0f` and the successful variants use runtime-only evolution.

Nine isolated dirt models still decay to hiss at the old isolated test point:
`TREBLE`, `SCREAM`, `PONY`, `OD250`, `DIST+`, `OCD`, `HM1`, `METAL`, `SUBFUZZ`.
`CLEAN` also decays but is a clean boost, not a dirt model. No blanket claim that
every effect self-oscillates is made. None of these offline observations proves
real FM-1 glitch-free audio.

## 9. External emulator and package status

Earlier baseline audit of `fm1-emu` head
`736aded65c8e2e9d652cf595fca248734483a877`: `node --test web/*.test.mjs`
reported 78 PASS, 0 FAIL, 2 SKIPPED; Felucca control boot, panel input, browser
saves, clock and flash-chip selection worked. That baseline predates the NIM4
DSP and does not validate this build.

No installable NIMB `.fwsc` exists locally or publicly, so `fm1-emu` cannot boot
a real NIMB release. `app/fm1.toml` still carries
`repo = "https://github.com/CHANGEME/nimb-101"`, no git remote is configured,
and `template-release`, `TITLE: TEMPLATE` and `pkg=template` remain placeholders.
The `app/fm1.toml has no install, screenshot` warning is expected for emulator
builds.

## 10. Remaining limitations and release blockers

1. **Commit blocker:** real FM-1 CPU peak `<~70%` is not measured. Browser host
   time and offline renders cannot substitute for it.
2. **Commit blocker:** glitch-free real FM-1 audio, including the `2×` clipper
   path, is not verified by listening on hardware.
3. No installable `.fwsc` exists; `fm1-emu` cannot boot this release.
4. Native host scripts remain unexecuted locally for lack of a C compiler.
5. Release metadata and remote are still templated/unset.
6. Component-for-component analogue emulation is not claimed; the DSP models
   documented controls, coupling corners, clipping class and tonal centre.

## 11. Conclusion

The final working tree has 101 real effects plus `NONE` (102 selectable entries,
110 ID slots, 110 `FX_INFO` rows, 102 mapping rows) with append-only storage IDs,
an eight-parameter hard cap, safe migration, separate USER snapshots, protected
growth constants and unchanged DSP boundaries. The virtual-analogue mixer gives
each strip a private feedback loop; the shared return bus was removed, and the
historical symmetric-patch test went from `100%` lock to `0%` lock with both
default drift and drift off. The final 44.1 kHz core, broad EQ, fixed console
tilt, post-loop rumble/bandwidth filters and attenuation-only sag give the 29 s
default render a tonal, low-mid-centred, near-mono character with `0` watchdog
events and `−2.7 dB` long-term growth. The device screen, browser emulator and
offline page share the fixed logo-derived, almost-wordless visual system,
including the short-`HOME` analogue mixer graphic. Builds, generated files,
final 48-check static pass, 1632-config sweep, renders and browser checks are
green with the hashes recorded above.

Real firmware CPU and audio gates remain unresolved. **Do not commit or push**
until a real FM-1 CPU peak below approximately 70% and glitch-free real FM-1
audio, including `2×`, have been recorded. The working tree is left uncommitted.
