# NIMB-101 effect-evidence register

Date: 2026-11-26  
Gate: every implemented and planned effect must map to a named hardware
counterpart with real control names, a documented topology and a documented
sound profile. Evidence is tiered, in order: exact analogue hardware → named
digital hardware → plugin-only cross-check. Generic names are rejected. Named
digital hardware is accepted only where no exact analogue unit supplies the
panel; plugins never create hardware authenticity. If no tier can supply the
control set and sound profile, the effect is removed from the reachable
catalogue. Unused slots are shown explicitly as `NO-OP`.

## Method

1. Pin the exact hardware revision before judging a name. A family name such as
   “Tone Bender”, “brown”, “spring reverb” or “Big Muff” is not enough.
2. Use manufacturer manuals/pages for panel labels and controls where possible;
   use circuit analyses for topology, corner frequencies and sound.
3. Count and document every user-facing control, including knobs, mode/tone
   switches, footswitch functions, expression/treadle inputs and jacks that
   change operation. A footswitch is not a tone knob, but it is still a real
   control.
4. Do not invent a control. In the current NIM4 build, unused display slots are
   `NO-OP`; real hardware functions not yet mapped are recorded here rather
   than relabelled as something else.
5. Where sources disagree, state the disagreement and the chosen revision.
   Direct PDF fetches were blocked by the fetch transport in this environment;
   PDF manuals were corroborated through manufacturer HTML pages, HTML manual
   mirrors and indexed manual text. This is a documentation caveat, not a
   missing-effect verdict.
6. Apply the evidence tier explicitly. An effect whose defining operation is
   digital memory or pitch shifting (for example reverse reverb, reverse delay,
   16-bit digital delay or shimmer reverb) is not rejected merely for lacking
   an analogue circuit; it must instead name a specific digital hardware unit
   and expose only that unit's actual controls.
7. Plugin emulations are checked last. They can confirm control semantics and
   suggest DSP refinements, but they never create hardware authenticity by
   themselves; a generic plugin algorithm with no named unit is rejected.
8. Internal numeric precision is not a player control. The 16-bit Q15 loop and
   delay storage in NIMB-101 is an implementation choice, not a `16-BIT` effect
   knob, and must not be advertised as a digital-delay feature.

The DSP is still a deliberately simplified real-time model: it reproduces the
documented control set, coupling corners, clipping class and tonal centre of
each unit. It does not claim component-for-component emulation of analogue or
digital hardware. Appended effects are virtual-analogue interpretations pinned
to exact panel controls and the evidence below, not component-level clones.

## Implemented, selectable catalogue

`NIMB_FX_ORDER` contains 102 selectable entries — 101 real effects plus `NONE` —
over append-only IDs `0..109`: `NONE`, nineteen of the original twenty named effects and 82
pinned hardware modes. `FX_INFO` has 110 slots (IDs 0..109) with eight deleted
IDs as empty gaps; the 102-entry order contains every selectable entry. The complete NIM4 evidence
rows are listed under “NIM4 pinned hardware evidence (IDs 26..108)”.

| UI | Exact hardware counterpart | Real controls exposed | Topology / sound profile | Verdict | Evidence |
| --- | --- | --- | --- | --- | --- |
| `NONE` | No effect | `NO-OP` × 8 | Straight wire; each slot is truly bypassed | Keep | Control contract only |
| `CLEAN` | MXR M133 Micro Amp, single op-amp circuit | `GAIN`; other seven `NO-OP` | Single op-amp analogue clean boost, unity to about +26 dB, full range; raises level/headroom rather than adding a voicing | Keep; pin is the single-op-amp M133, no TONE/BODY and no generic "boost" | [MXR manual](https://www.jimdunlop.com/content/manuals/M133.pdf), [MXR product](https://www.jimdunlop.com/mxr-micro-amp/) |
| `TREBLE` (spoken `RANGEMASTER`) | Original Dallas Rangemaster treble booster | `BOOST SET`; other three `NO-OP` | One PNP germanium common-emitter stage; 5 nF input cap with ~10–12 kΩ input gives ~2.6 kHz high-pass; about 38 dB gain; asymmetric soft clipping; fat, glossy, harmonic-rich treble lift | Keep; no GAIN/TONE/LEVEL triad | [Vintage Guitar history](https://www.vintageguitar.com/20424/the-dallas-rangemaster/), [ElectroSmash analysis](https://electrosmash.mas-effects.com/dallas-rangemaster.html), [Tonebox circuit summary](https://www.tonebox.com/circuits/rangemaster) |
| `SCREAM` | Ibanez TS808 (reissue-era control layout) | `OVERDRIVE`, `TONE`, `LEVEL`; fourth `NO-OP` | Op-amp overdrive with clipping diodes in feedback; ~720 Hz drive-branch high-pass and active ~3.2 kHz tone shelf; compressed, mid-forward tube-amp front-end | Keep; no BITE | [Ibanez TS808](https://www.ibanez.com/usa/products/detail/ts808_99.html), [Geofex TS analysis](http://www.geofex.com/article_folders/tstech/tsxtech.htm), [ElectroSmash TS808](https://www.electrosmash.com/tube-screamer-analysis) |
| `PONY` | Original Klon Centaur | `GAIN`, `TREBLE`, `OUTPUT`; fourth `NO-OP` | Input buffer, ~18 V charge pump, germanium-diode clipping, fixed clean feed-forward path and active ~408 Hz treble shelf; smooth but not literally transparent | Keep; no BITE | [ElectroSmash Klon](https://electrosmash.mas-effects.com/klon-centaur-analysis.html), [Klon history](https://en.wikipedia.org/wiki/Klon_Centaur), [General Guitar Gadgets project](https://generalguitargadgets.com/effects-projects/distortion/kc) |
| `OD250` | Original/plain DOD Overdrive Preamp 250 | `GAIN`, `LEVEL`; other two `NO-OP` | Single op-amp gain stage with diode clipping; no tone control; raw, bright, high-gain overdrive | Keep; no GRIT and no mode toggle | [DOD 250](https://digitech.com/dp/overdrive-preamp-250/), [DOD 250-X](https://digitech.com/dp/overdrive-preamp-250-x), [250 50th manual mirror](https://manuals.plus/dod/250-overdrivepreamp-manual) |
| `DIST+` | MXR M104 Distortion+ | `OUTPUT`, `DISTORTION`; other two `NO-OP` | One op-amp gain stage, germanium clipping diodes, up to roughly 45 dB gain; mild/fuzzy/compressed 1970s hard clipping | Keep; panel order corrected from DIST/OUTPUT to OUTPUT/DISTORTION; no TONE/GRIT | [M104 manual](https://www.jimdunlop.com/content/manuals/M104.pdf), [ElectroSmash M104](https://electrosmash.mas-effects.com/mxr-distortion-plus-analysis.html), [Premier Guitar history](https://www.premierguitar.com/pro-advice/the-good-stuff/celebrating-a-nasty-little-dirt-box) |
| `DS1` | Boss DS-1 (non-Waza) | `DIST`, `TONE`, `LEVEL`; fourth `NO-OP` | Buffer → transistor boost → diode-clipped op-amp stage → Big Muff-style passive tone stack; hard-edged bright rock distortion with ~500 Hz scoop | Keep; no GRIT and no S/C mode | [Boss DS-1](https://www.boss.info/global/products/ds-1), [DS-1 manual mirror](https://www.strumentimusicali.net/manuali/BOSS_DS1_ENG.pdf), [ElectroSmash DS-1](https://electrosmash.mas-effects.com/boss-ds1-analysis.html) |
| `OCD` | Fulltone OCD V2 | `DRIVE`, `TONE`, `VOLUME`, `HP/LP` | Two gain stages, MOSFET/diode clipping, passive treble-bleed tone; HP is tighter/mid-forward, LP more open/transparent | Keep; real HP/LP toggle retained; no split into separate IDs | [OCD V2 manual mirror](https://www.zikinf.com/manuels/fulltone-ocd-manuel-utilisateur-de-la-ocd-v2-en-64441.pdf), [Fulltone OCD V2](https://www.fulltoneusa.com/products/ocd-v2), [circuit analysis](https://www.analogisnotdead.com/article34/circuit-analysis-fulltone-s-ocd) |
| `RODENT` | Pro Co RAT2 | `DISTORTION`, `FILTER`, `VOLUME`; fourth `NO-OP` | Variable-gain op-amp stage → silicon-diode hard clipping → post-clip low-pass “Filter”; buzzy aggressive fuzz-distortion | Keep; pinned to RAT2, not a generic RAT; FILTER is not called TONE | [RAT2 sheet](https://c3.zzounds.com/media/RAT2_Sheet-ce9684eff457b7bf6520f17e649c740b.pdf), [RAT manual](http://pdf.textfiles.com/manuals/STARINMANUALS/ProCo/RAT.pdf), [ElectroSmash RAT](https://www.electrosmash.com/proco-rat) |
| `HM1` | Boss HM-2W Standard | `DIST`, `COLOR MIX H`, `LEVEL`, `COLOR MIX L` | Multi-stage high-gain clipping with extreme low/high boost and scooped mids; the “chainsaw” death-metal sound | Keep; pinned to HM-2W Standard. Stored ID 11 was an all-controls-max HM1 preset, deleted; those patches migrate here all-max | [Boss HM-2W](https://www.boss.info/us/products/hm-2w/), [original HM-2 manual](http://cdn.roland.com/assets/media/pdf/HM-2_OM.pdf), [Catalinbread HM-2 note](https://catalinbread.com/blogs/catalinbread-cabinet/boss-hm-2) |
| `METAL` | Boss MT-2 Metal Zone (non-Waza) | `DIST`, `LEVEL`, `HIGH`, `MIDDLE`, `BASS`, `MID FREQ` | Pre/post three-band EQ with sweepable mid; every band ±15 dB, mid sweep 200 Hz–5 kHz (owner's manual); tight scooped very-high-gain metal distortion | Keep with the full six-knob panel (corrected 2026-12-08: HIGH/BASS were previously fixed, and not at centre); no invented TONE knob | [Boss MT-2](https://www.boss.info/us/products/mt-2/), [MT-2 manual mirror](https://media.sweetwater.com/store/media/mt-2_om.pdf), [ElectricDruid analysis](https://electricdruid.net/boss-mt-2-metal-zone-pedal-analysis) |
| `GOLD` | EarthQuaker Acapulco Gold | `VOLUME`; other three `NO-OP` | Two cascaded LM386 power-amp ICs; cramped power-amp distortion, loud and dynamic, controlled mostly by guitar volume | Keep; no DRIVE/TONE/SAG knob | [EarthQuaker Acapulco Gold](https://earthquakerdevices.com/acapulco-gold), [circuit notes](https://t-tone-works.hatenablog.com/entry/2020/12/27/155427) |
| `PUFF` | Electro-Harmonix Triangle/V1 transistor Big Muff Pi | `SUSTAIN`, `TONE`, `VOLUME`; fourth `NO-OP` | Four transistor gain stages, two diode-clipped, passive high/low tone blend, output recovery; creamy long sustain and mid scoop | Keep; pinned to Triangle/V1, no BIAS knob and no further Muff splits | [EHX Big Muff Pi](https://www.ehx.com/products/big-muff-pi/), [triangle Big Muff manual](https://www.ehx.com/wp-content/uploads/2021/01/triangle-big-muff-pi-manual.pdf), [ElectroSmash Big Muff](https://electrosmash.mas-effects.com/big-muff-pi-analysis) |
| `OPUFF` | Electro-Harmonix current V5-style Op-Amp Big Muff Pi | `SUSTAIN`, `TONE`, `VOLUME`, `TONE SW` | Three op-amp gain stages, huge grungy wall-of-sound fuzz; TONE SW removes the tone circuit | Keep; pinned to the current V5-style op-amp Muff, official label SUSTAIN (not FUZZ); no splits | [EHX Op Amp Big Muff](https://www.ehx.com/products/op-amp-big-muff-pi), [op-amp manual](https://www.ehx.com/wp-content/uploads/2021/01/op-amp-big-muff-pi-manual.pdf), [EHX version notes](https://www.ehx.com/topic/big-muff-versions-and-tone-differences) |
| `FF` | Original Arbiter germanium Fuzz Face | `FUZZ`, `VOLUME`; other two `NO-OP` | Two-transistor germanium feedback pair; fat, warm, highly guitar-volume-interactive fuzz | Keep; no TONE/BIAS knob on the original | [Geofex Fuzz Face](http://www.geofex.com/article_folders/fuzzface/fftech.htm), [General Guitar Gadgets](https://generalguitargadgets.com/effects-projects/fuzz-tones/fuzz-faces), [ElectroSmash germanium fuzz](https://electrosmash.mas-effects.com/germanium-fuzz.html) |
| `PERC` | Interfax HP-1 Harmonic Percolator | `HARMONICS`, `BALANCE`; other two `NO-OP` | Complementary germanium/silicon transistor pair with clipping diodes; even-order emphasis, shimmer to extreme fuzz | Keep; no TONE/PERC knob | [Amplified Parts guide](https://amplifiedparts.com/pedal-guides/build-project-harmonic-percolator-stock-version), [Aion FX Particle](https://aionfx.com/project/particle-vintage-fuzz), [theremaniacs build](http://www.theremaniacs.com/percolator.html) |
| `OCTFUZZ` | Original fOXX Tone Machine | `VOLUME`, `SUSTAIN`, `MELLOW-BRITE`, `OCTIVE` | Four silicon transistors with phase splitter and rectifier/diode octave generator; thick gnarly fuzz with strong octave-up mode | Keep; original panel spelling `OCTIVE` retained; not a sub-octave divider | [GuitarPlayer history](https://www.guitarplayer.com/gear/the-foxx-tone-machine-was-the-fuzz-of-choice-for-peter-frampton-billy-gibbons-and-adrian-belew), [General Guitar Gadgets project](https://generalguitargadgets.com/effects-projects/octave/foxx-tone-machine), [Aion FX Vulcan docs](https://aionfx.com/app/files/docs/vulcan_documentation.pdf) |
| `PHASE` | MXR M101 Phase 90 | `SPEED`; other three `NO-OP` | Four-stage JFET/op-amp all-pass sweep with internal lamp/LFO; warm lush swoosh | Keep; DEPTH/RES/TONE were invented and removed | [M101 manual](https://www.jimdunlop.com/content/manuals/M101.pdf), [MXR Phase 90](https://www.jimdunlop.com/mxr-phase-90), [ElectroSmash Phase 90](https://www.electrosmash.com/mxr-phase90) |
| `DLY1` | Boss DM-2 analogue BBD delay | `REPEAT RATE`, `INTENSITY`, `ECHO VOLUME`; fourth `NO-OP` | MN3005/MN3101 or later MN3205/MN3102 BBD with NE570 compander; about 20–300 ms warm dark echoes; INTENSITY can self-oscillate | Keep; re-specified from digital TIME/FB/MIX to DM-2 controls | [DM-2 manual](http://cdn.roland.com/assets/media/pdf/DM-2_OM.pdf), [DM-2 specifications](https://support.roland.com/hc/en-us/articles/201932419-DM-2-Specifications), [Hobby-hour DM-2](https://www.hobby-hour.com/electronics/s/dm2-delay.php), [DM-2W](https://www.boss.info/global/products/dm-2w) |
| `DD5REV` | Boss DD-5 Mode 6 `REVERSE`, named digital hardware | `E.LEVEL`, `F.BACK`, `D.TIME`; other five `NO-OP` | 32 kHz, 16-bit A/D and D/A digital memory; input blocks replay backwards with regeneration. Bright, reversed echo swells, not a BBD echo | Keep; `MODE` is fixed to Mode 6, `TEMPO` is unused because only Modes 8–11 use the jack, and no BPM value is stored. The panel's dry signal remains; NIMB uses a bounded two-block window, not the DD-5's 2 s memory and not bit-identical DSP | [DD-5 owner manual](https://static.roland.com/assets/media/pdf/DD-5_OM.pdf), [DD-5 service notes text](https://archive.org/download/boss_DD-5_SERVICE_NOTES/DD-5_SERVICE_NOTES_djvu.txt), [Boss DD-5](https://www.boss.info/global/products/dd-5/) |
| `RV7REV` | DigiTech HardWire RV-7 with `TYPE=REVERSE`, named digital hardware | `LEVEL`, `LIVELINESS`, `DECAY`, `TAILS`; other four `NO-OP` | One of seven Lexicon reverbs; the reverse type quietly crescendos to full volume before dying away. `LIVELINESS` is damping, `DECAY` is tail length, `TAILS` is the internal switch | Keep; `TYPE` is fixed to `REVERSE`, `TAILS` is a stored two-state switch, no bit-identical Lexicon algorithm is claimed, and the reverb uses the shared 4,096-byte Q15 line bank | [RV-7 owner manual](http://www.digitechjapan.jp/hardwirepedals/cmsdocuments/RV-7%20Stereo%20Reverb%20Manual.pdf), [DigiTech HardWire RV-7](https://digitech.com/dp/hardwire-rv-7/) |
| `BLUEBOX` | MXR M103 Blue Box (1979; Dunlop reissue is the same circuit with a dual op-amp and added protection/treble-cap parts) | `BLEND`, `VOLUME`; other six `NO-OP` | Op-amp fuzz (IC1a gain + IC1b Schmitt square, the 1× fuzz tap) plus a CD4013 dual flip-flop divider: the stock output taps the second stage, a square wave **two octaves below** the input (÷4), envelope-gated by Q2/Q3, blended with the 1× fuzz on a 50k log pot (clockwise = more fuzz). Famously glitchy on chords; mono lines track cleanly | Keep; this is the catalogue's true octave-down fuzz (it replaced the retired SUBFUZZ/FZ-2, a hard clipper with no divider). Two-knob panel only — fuzz drive fixed by the circuit; Schmitt-triggered ÷4 with envelope following and the reissue's output treble cap, no bit-identical claim. Software emulations checked: Fractal/Helix user presets rebuild it from pitch blocks (no dedicated factory model found); MXR's own Poly Blue Octave (M306) is a modern successor with a Blue-Box-inspired fuzz, not an M103 version | [MXR M103 Blue Box](https://www.jimdunlop.com/m103-blue-box/), [M103 manual](https://www.jimdunlop.com/content/manuals/M103.pdf), [Tonepad Caja Azul schematic](http://www.tonepad.com/getFile.asp?id=73) |

## Reverse-effects research gate (closed 2026-11-26)

The two reverse slots were researched before any catalogue or DSP edit was made.
Both are tier-2 named digital hardware; no exact analogue unit supplies their
control sets, and the plugin tier was used only as a cross-check.

- **Boss DD-5 Mode 6 `REVERSE` → `DD5REV` (ID 107).** The owner's manual names
  Mode 6 `REVERSE` and prints `E.LEVEL`, `F.BACK` and `D.TIME`. The `TEMPO` jack
  applies only to Modes 8–11, so the insert neither stores BPM nor invents a
  synced reverse clock. Service notes document 16-bit linear conversion and
  32 kHz operation; these are properties of the named hardware, not a claim that
  NIMB's Q15 storage is 16-bit or bit-identical. The manual describes a dry path
  in stock reverse mode, which the insert keeps. Memory is deliberately bounded
  because 2 s per voice would be 128,000 B and sixteen such inserts cannot fit
  the 304 KiB pool.
- **DigiTech HardWire RV-7 `TYPE=REVERSE` → `RV7REV` (ID 108).** The owner's
  manual says `TYPE` chooses seven Lexicon reverb types including `REVERSE`, and
  describes the reverse type as quietly crescendoing to full volume. The real
  printed controls are `LEVEL`, `LIVELINESS` and `DECAY`; the internal `TAILS`
  switch is a two-state stored control, not another type ID. The implementation
  is a bounded two-block reverse-build envelope feeding the existing reverb-tail network,
  not a claim of Lexicon convolution or bit-identical DSP.

Both effects are reachable from PRESET, appear in `FX_INFO` at their append-only
IDs, and use only their printed panel names. `NS2MUTE` (86) and `TSPRTANK` (97)
were retired from the 102-entry order to keep the total at 101 real effects plus
`NONE`; their IDs remain reserved and old patches migrate to `NS2RED` and
`TSPRSHORT`.

## Deleted storage IDs (reserved gaps)

These effects were deleted (2026-12-08): no enum entry, no FX_INFO row, no
DSP. Their numbers stay reserved gaps in the append-only ID space so saved
patches never shift, and are never reused. On load, stored ID 11 migrates
to the all-controls-max `HM1`, 86 to `NS2RED`, 97 to `TSPRSHORT`, 18 to
`BLUEBOX`; the other deleted IDs become `NONE`.

| ID | Why removed | Evidence / conclusion |
| --- | --- | --- |
| `SWEDE` | Not a separate analogue circuit; only an all-controls-max HM1 preset | Same Boss HM-2W Standard circuit and control set as `HM1`; no distinct hardware counterpart. Retired ID stays reserved; old patches migrate to all-controls-max `HM1` only. |
| `BROWN` | Tone/model label, not a named analogue pedal | “Brown” is a modeller/amp tone name (e.g. Brit Brown/FAS Brown) with no fixed hardware panel. [Fractal model list](https://wiki.fractalaudio.com/wiki/index.php?title=Amplifier_models_list) |
| `VH4` | Exact amplifier, but scope is insert effects, not a full amp | Diezel VH4 has `GAIN`, `VOLUME`, `TREBLE`, `MIDDLE`, `BASS` per channel, `BRIGHT` on CH1/CH2, master `VOLUME`/`PRESENCE`/`DEEP`/`PARALLEL LOOP MIX`, channel buttons, loop inserts and MIDI. [Diezel VH4](https://www.diezelamplification.com/vh4), [VH4 manual](https://www.diezelamplification.com/manuals/en/VH4&VH4S_Manual_05062024.pdf) |
| `BENDER` | Family name; pin a revision before implementing | MkII has `ATTACK`/`LEVEL`; common germanium MkIII has `FUZZ`/`TONE`/`VOLUME`; early silicon MkIII variants differ. No single exact unit is named by the bare ID. [Tone Bender MkIII](https://fuzzboxes.org/tonebendermkiii), [MKIII documentation](https://aionfx.com/app/files/docs/phobos_legacy_documentation.pdf) |
| `LP1` | Exact unit, but redundant with `CLEAN` | EHX LPB-1 has `BOOST CONTROL`, footswitch and I/O jacks; original 1968 unit had `Boost Level` plus an Off/Boost slider. [LPB-1 manual](https://www.ehx.com/wp-content/uploads/2021/07/lpb-1-manual.pdf), [LPB-1 product](https://www.ehx.com/products/lpb-1) |
| `NS2MUTE` | `MUTE` is a real NS-2 mode, but this duplicate slot is not needed beside `NS2RED` | Same Boss NS-2 hardware and `THRESHOLD`/`DECAY` panel; old patches migrate to the reachable `NS2RED` reduction mode so their gate controls survive. [NS-2 manual](https://static.roland.com/assets/media/pdf/NS-2_e01_W.pdf) |
| `TSPRTANK` | `TANK` is a position of the True Spring tank switch, not a third circuit | Same Source Audio True Spring hardware and seven-control panel as `TSPRSHORT`/`TSPRLONG`; old patches migrate to `TSPRSHORT`. [True Spring manual](https://s3.us-west-2.amazonaws.com/assets.ernieball.com/sa/files/manuals/sa247-true-spring-manual.pdf) |
| `SUBFUZZ` (ID 18) | Named for a sub-octave it never generated | Boss FZ-2 FUZZ II measured in the loop at ×1–×4 stacking: teeth 277/401/277/395 Hz, ~0% energy below 80 Hz — a hard-clipping fuzz with no divider stage. Superseded by `BLUEBOX` (ID 109), the measured ÷2 divider; stored ID 18 migrates there. [FZ-2 manual](https://cdn.roland.com/assets/media/pdf/FZ-2_OM.pdf) |

## Planned / future candidates

These were researched for the gate even though they are not in the reachable
catalogue. The earlier four-control panel rule is **void**: knob count is no
longer a rejection reason. Verdicts now distinguish an exact named unit from a
name with no exact hardware counterpart, and all real controls are recorded so
a future mapping can expose them. They are rejected or conditional, not
silently carried as names.

| Candidate | Exact hardware controls | Topology / sound | Verdict | Evidence |
| --- | --- | --- | --- | --- |
| Dunlop Cry Baby GCB-95 | Treadle/rocker driving a 100 kΩ Hot Potz sweep pot; toe-click on/off; `Instrument`/`Amplifier` jacks; no panel knobs | Analogue LC resonant band-pass wah; vocal/aggressive upper-mid sweep | Exact unit exists. Implementable only with a sweep/expression control; no longer rejected for knob count. Bypass descriptions conflict (true vs hardwired vs buffered). | [GCB95 manual](https://www.jimdunlop.com/content/manuals/GCB95.pdf), [Dunlop Cry Baby](https://www.jimdunlop.com/cry-baby-standard-wah/), [ElectroSmash GCB-95](https://electrosmash.mas-effects.com/crybaby-gcb-95.html) |
| Boss CE-2 Chorus | `RATE`, `DEPTH`, `Normal/Effect` switch, indicator LED, `Input`/`Output`/`AC Adaptor` jacks; internal trims are not user controls | Analogue BBD chorus with triangle LFO; warm subtle mono chorus | Exact unit exists. Implementable as a named CE-2 chorus with LFO and BBD; CE-2W `Standard/CE-1` mode is a different unit. | [CE-2 specifications](https://support.roland.com/hc/en-us/articles/201927549-CE-2-Technical-Specifications), [CE-2 manual](http://cdn.roland.com/assets/media/pdf/CE-2_OM.pdf), [ElectroSmash CE-2](https://electrosmash.mas-effects.com/boss-ce-2-analysis.html) |
| Deluxe Electric Mistress | `COLOR`, `RANGE`, `RATE`, `FILTER MATRIX` switch, footswitch, LED, `INPUT`/`FLANGED OUT`/`DRY OUT`/power | Analogue BBD flanger with resonant sweep; Filter Matrix freezes the comb; lush whoosh/chime | Exact unit exists. Implementable as a named flanger with freeze switch; no control-count veto. Manual typo says RATE controls the low limit where RANGE is meant. | [EHX Deluxe Electric Mistress](https://www.ehx.com/products/deluxe-electric-mistress/), [manual](https://www.ehx.com/wp-content/uploads/2021/01/deluxe-electric-mistress-manual.pdf), [DAFx BBD flanger paper](https://dafx.de/paper-archive/2016/dafxpapers/14-DAFx-16_paper_59-PN.pdf) |
| Uni-Vibe | Original UV-1: `Speed`, `Volume`, `Intensity`, `Effect/Bypass`, `Chorus/Vibrato`, foot-pedal jack; modern M68/JHW3: `SPEED`, `LEVEL`, `DEPTH`, `VIBE` | Lamp/LDR four-stage phase network; chorus mixes dry, vibrato is phased-only; Leslie/underwater pulse, not BBD chorus | Exact units exist. Pin the revision: original UV-1 and modern M68/JHW3 have different labels and switch sets. Implementable; no control-count veto. | [UV-1 manual](https://cf3.zzounds.com/media/uv1_manual-1e59463d9ce0e042c0b013519ce5cb1e.pdf), [MXR M68 manual](https://www.jimdunlop.com/content/manuals/M68.pdf), [Dunlop JHW3 manual](https://www.jimdunlop.com/content/manuals/JHW3.pdf), [DAFx Uni-Vibe paper](https://ccrma.stanford.edu/~champ/files/DAFx2019_paper_31.pdf) |
| Boss OC-2 Octave | `DIRECT LEVEL`, `OCT 1`, `OCT 2`, `NORMAL/EFFECT` selector, `CHECK` indicator, `INPUT`/`OUTPUT`/`AC Adaptor` jacks | Analogue monophonic tracking and frequency division; one/two octaves down | Exact unit exists. Implementable with octave generators and selector; no control-count veto. | [Boss OC-2](https://www.boss.info/global/products/oc-2), [OC-2 manual](http://thermionic-studios.com/wiki/images/1/10/Boss_OC-2_OwnersManual.pdf), [OC-2 analysis](https://docs.architolk.nl/subwave/oc-2) |
| Boss CS-3 Compressor | `LEVEL`, `TONE`, `ATTACK`, `SUSTAIN`, pedal switch, `CHECK`, I/O jacks | Analogue VCA compressor/sustainer with post-compression tone | Exact unit exists; strongest future candidate. All four real knobs are already documented. | [Boss CS-3](https://www.boss.info/global/products/cs-3), [CS-3 specifications](https://www.boss.info/global/products/cs-3/specifications), [CS-3 manual](https://static.roland.com/assets/media/pdf/CS-3_eng03_W.pdf) |
| Boss NS-2 Noise Suppressor | `THRESHOLD`, `DECAY`, `MODE` (`REDUCTION`/`MUTE`), pedal switch, `CHECK/MUTE` and `REDUCTION` LEDs, `INPUT`/`OUTPUT`/`SEND`/`RETURN`/`DC IN`/`9V DC OUT` | Analogue VCA gate/expander with external effects loop | Exact unit exists. Implementable as a gate with mode and send/return routing; no control-count veto. | [Boss NS-2](https://www.boss.info/global/products/ns-2), [NS-2 manual](https://static.roland.com/assets/media/pdf/NS-2_e01_W.pdf) |
| EHX LPB-1 | `BOOST CONTROL`, footswitch, `INPUT`/`AMP` jacks and LED; original had `Boost Level` plus Off/Boost slider | One-transistor full-range linear boost | Exact unit exists; redundant with `CLEAN`. Not rejected for having one control. | [LPB-1 manual](https://www.ehx.com/wp-content/uploads/2021/07/lpb-1-manual.pdf), [circuit analysis](https://tampco.fr/en/module/ets_blog/blog?id_post=21&url_alias=circuit-analysis-electro-harmonix-lpb1) |
| Spring reverb | Fender 6G15: `DWELL`, `MIXER`, `TONE`, power, pilot light, footswitch jack, tank I/O; Source Audio True Spring: `MIX`, `LEVEL`, `DWELL`, `TONE`, `SHORT`/`LONG`/`TANK` switch, `CONTROL INPUT`, hidden tremolo via held button | Electromechanical spring tank; splashy/drippy, sometimes overdriven; True Spring is digital modelling | No canonical generic effect, but exact named units exist. Implement only a pinned 6G15 or True Spring; generic name remains rejected. | [Fender ’63 Reverb manual](https://www.fmicassets.com/Damroot/Original/10001/OM_leg_gtramp_63_Fender_Reverb.pdf), [Fender service manual](https://el34world.com/charts/Schematics/files/Fender/Fender_63_reverb_manual.pdf), [Source Audio True Spring manual](https://s3.us-west-2.amazonaws.com/assets.ernieball.com/sa/files/manuals/sa247-true-spring-manual.pdf) |

### Inherently digital effects checked but not added

These names were checked in the requested order: exact analogue circuit first,
then named digital hardware, then plugin emulations. None has a truthful
analogue implementation. A named digital unit does not make a generic effect
authentic; it must supply the control set, operation and memory requirement.

| Candidate | Named hardware / controls | Documented operation | Verdict | Evidence |
| --- | --- | --- | --- | --- |
| Reverse reverb | DigiTech HardWire RV-7: `LEVEL`, `LIVELINESS`, `DECAY`, `TYPE` with `REVERSE` among seven Lexicon types, footswitch, internal Tails switch and stereo I/O; TC HOF2: `DECAY`, `TONE`, `LEVEL`, type selector, `PRE-DELAY` switch and MASH; Source Audio Collider: six knobs plus engine selector/app | Reversed/swelling reverb tail from sampled, convolution or grain processing. No exact analogue circuit was found. | Reject only as a **generic** name. Closed for NIMB-101 by the named RV-7 `REVERSE` slot `RV7REV`, with a bounded two-block reverse-build window feeding reverb tails; no bit-identical Lexicon claim. No control-count veto. The old register wording `TONE`/`MIX` for RV-7 was wrong; official labels are `LIVELINESS` and `TYPE`. | [RV-7 manual](http://www.digitechjapan.jp/hardwirepedals/cmsdocuments/RV-7%20Stereo%20Reverb%20Manual.pdf), [HOF2 product](https://www.tcelectronic.com/en/products/0709-AFS), [HOF2 manual](https://cdn-media.empowertribe.com/b19fd7e4e74e4e829dad9b0d93686943/hall-of-fame-2-reverb-manual-rev-4.pdf), [Collider](https://sourceaudio.net/products/collider), [Collider delay/reverb notes](https://sourceaudio.net/pages/collider_delay_reverb) |
| Reverse delay | Boss DD-5 Mode 6 `REVERSE` with `E.LEVEL`, `F.BACK`, `D.TIME`, `MODE`, `TEMPO` jack and stereo outputs; Boss DD-7: mode selector plus `TIME`, `FEEDBACK`, `E. LEVEL`, tap/remote; DigiTech XDD: `LEVEL`, `REPEATS`, `TIME`, `MODE` with reverse position; Collider/H949/H9/TimeLine expose reverse through modes/presets/app | Input is chopped into blocks and replayed backwards from digital memory; some units blend reversed taps into a reverb tail. | Reject only as a **generic** name. Closed for NIMB-101 by the named DD-5 Mode 6 slot `DD5REV`, using a bounded two-block reverse window rather than 2 s per insert; no bit-identical DD-5 claim. No control-count veto; DM-2 Q15 BBD storage cannot represent it unchanged. | [DD-5 manual](https://static.roland.com/assets/media/pdf/DD-5_OM.pdf), [DD-7](https://www.boss.info/us/products/dd-7/), [DD-7 manual](https://static.roland.com/assets/media/pdf/DD-7_e01_W.pdf), [XDD manual](https://digitech.com/wp-content/uploads/2025/07/Digitech_XDD_UsersGuide.pdf), [Eventide H949](https://www.eventideaudio.com/plug-ins/h949-harmonizer/), [Strymon TimeLine](https://www.strymon.net/products/timeline/) |
| `16-BIT DIGITAL DELAY` | Boss DD-5: `E.LEVEL`, `F.BACK`, `D.TIME`, `MODE` (11 modes: four `DELAY` ranges, `HOLD`, `REVERSE`, `E/D`, four `TEMPO` modes), pedal, `CHECK`, `INPUT`, `OUTPUT`, `PANNING OUT`, `TEMPO` jack. Roland SDE-3000: `TIME UP/DOWN`, `TIME ×2`, rear `×1`/`×1.5`, `FEEDBACK`, `MOD RATE`/`DEPTH`, `FILTER`, `OUT`, input/delay output levels, `DELAY PHASE`, `FEEDBACK PHASE`, preset keys/BANK A/B, CV/foot/hold connections | DD-5: 16-bit linear A/D (64× oversampling, AF method), 16-bit linear D/A, 32 kHz; clean bright echoes with hold/reverse/tempo/stereo pan. SDE-3000: companding PCM equivalent to 16 bit, ~100 dB dynamic range, up to 4.5 s, warm modulated rack echo. | Reject only as a **generic** name. Pin DD-5 or SDE-3000 and implement its documented mode/control set; “16-bit” is proven for converters/companding, not as proof of internal processing or of our Q15 storage. No control-count veto. The old `×1 ×2 ×4` SDE-3000 claim is unsupported: original is `×1`/`×1.5` plus `TIME ×2`; the EVH reissue differs. | [DD-5 owner manual](https://static.roland.com/assets/media/pdf/DD-5_OM.pdf), [DD-5 manual text](https://archive.org/download/manuallib-id-2724040/2724040_djvu.txt), [DD-5 service notes text](https://archive.org/download/boss_DD-5_SERVICE_NOTES/DD-5_SERVICE_NOTES_djvu.txt), [Boss DD-5](https://www.boss.info/global/products/dd-5/), [SDE-3000 manual mirror](https://cdn.roland.com/assets/media/pdf/SDE-3000_OM.pdf), [SDE-3000 service notes](http://www.synfo.nl/servicemanuals/Roland/ROLAND_SDE-1000_SDE-3000_SERVICE_NOTES.pdf), [Roland history](https://www.boss.info/us/promos/sde-3000_pedals?lang=en-US) |
| Shimmer reverb | Boss RV-6: `MODE`, `TIME`, `TONE`, `E.LEVEL`, footswitch, `EXP` jack and eight modes including `SHIMMER`; TC HOF2: `DECAY`, `TONE`, `LEVEL`, type selector, `PRE-DELAY` switch and MASH; Source Audio Collider: six knobs plus engine selector/app; Eventide H9: one knob/buttons/app; Strymon BigSky: seven knobs plus `TYPE`/`VALUE` | Reverb feedback is pitch-shifted upward, producing glassy ascending overtones. HOF2 documents octave-up feedback; H9 documents reverb plus two pitch shifters, pre-pitch delay and band decays; BigSky documents two tunable pitch-shifted voices and three regeneration modes. | Reject only as a **generic** name. RV-6 has a named `SHIMMER` mode and documents its sound but not its pitch-shift topology; HOF2/H9/BigSky supply topology with more controls. Implementable as an explicitly pinned named mode with new reverb + pitch-feedback DSP, not as a generic insert. Boss DD-500 `SHIMMER` is shimmer-delay, not shimmer-reverb. | [RV-6 specifications](https://www.boss.info/global/products/rv-6/specifications), [RV-6 manual](https://static.roland.com/assets/media/pdf/RV-6_eng01_W.pdf), [HOF2 product](https://www.tcelectronic.com/en/products/0709-AFS), [HOF2 manual](https://cdn-media.empowertribe.com/b19fd7e4e74e4e829dad9b0d93686943/hall-of-fame-2-reverb-manual-rev-4.pdf), [Collider](https://sourceaudio.net/products/collider), [Eventide H9](https://www.eventideaudio.com/pedals/h9/), [Strymon BigSky](https://www.strymon.net/product/bigsky/), [Valhalla Shimmer notes](https://valhalladsp.com/shimmer/ValhallaShimmerNotes.pdf) |

Other named digital delays were checked and rejected for 16-bit authenticity
so the DD-5 is not mistakenly generalised: Boss DD-3/DD-3T service notes specify “analog
logarithmic compression and 12 bit quantizing system”, DigiTech XDD has four
controls but no manufacturer 16-bit or sampling specification, and DOD
DFX91/DFX94 manuals specify 12-bit digital resolution. None can support a
16-bit claim. Sources: [DD-3(T) service notes](https://archive.org/download/boss_DD-3T_SERVICE_NOTES_3rd/DD-3T_SERVICE_NOTES_3rd_djvu.txt),
[DigiTech XDD manual](https://digitech.com/wp-content/uploads/2025/07/Digitech_XDD_UsersGuide.pdf) and
[DOD DFX9/91/94 manual](https://digitech.com/wp-content/uploads/2025/07/DOD-DFX9-DFX91-DFX94.pdf).

### Full-control implementation limits

The four-control veto is removed, but the full documented control sets show why
the generic names remain rejected. Illustrative buffer figures below are Q15 at
44.1 kHz; shipped inserts are bounded to fit the 304 KiB pool:

- Boss DD-7 `REVERSE` has `MODE`, `D.TIME`, `F.BACK`, `E.LEVEL`, tap/hold,
  expression and routing state; 3.2 s needs 282,240 B and Long routing 6.4 s
  needs 564,480 B per voice. The 40 s HOLD function is not implied by a delay
  insert. [DD-7 manual](https://static.roland.com/assets/media/pdf/DD-7_e01_W.pdf)
- Collider reverse/shimmer needs 16–20 persistent values and 229,320 B per 2.6 s
  voice; H949 reverse needs 11–12 controls and 35,280 B for 400 ms; H9 reverse
  needs about 14 controls and 264,600 B per 3 s delay; TimeLine reverse needs
  about 12 controls; Ventris reverse needs 12–14 controls with 24-bit hardware,
  so FM-1 cannot claim bit-identical behaviour.
  [Collider manual](https://media.rockboard.de/Artikell_PDF/Manual_PDF/Source%20Audio/EN/SR_SA_263_OS_CO_Manual_EN.pdf),
  [H949 guide](https://downloads.eventide.com/audio/manuals/plug-ins/H949+Harmonizer+User+Guide.pdf),
  [H9 algorithm guide](https://cdn.eventideaudio.com/manuals/h9/1.0.0/en/content/algorithms/delay.html),
  [TimeLine manual](https://www.strymon.net/manuals/TimeLine_UserManual_RevH.pdf),
  [Ventris manual](https://s3.us-west-2.amazonaws.com/assets.ernieball.com/sa/files/manuals/sa262-ventris-user-manual-2.pdf)
- Eventide Space `Reverse Reverb` has about 15 algorithm/app controls and needs
  reverse-build plus forward reverb and feedback; RV-7 `REVERSE` has 6–8 core
  controls. HardWire RV-7's official labels are `LEVEL`, `LIVELINESS`, `DECAY`
  and `TYPE`, not `TONE`/`MIX`.
  [Space](https://www.eventideaudio.com/pedals/space/),
  [H9-family reverb guide](https://cdn.eventideaudio.com/manuals/h9/1.0.0/en/content/algorithms/reverb.html),
  [RV-7 manual](http://www.digitechjapan.jp/hardwirepedals/cmsdocuments/RV-7%20Stereo%20Reverb%20Manual.pdf)
- DD-5 needs 128,000 B for 2 s per mono path and 8 controls; sixteen such
  inserts would need 2.048 MB. SDE-3000 needs 288,000 B for 4.5 s and about 14
  controls. The current 304 KiB pool cannot host long reverse or digital-delay
  buffers in all 16 slots.
- Boss DD-500 is explicitly 96 kHz/32-bit in its manual and has 30+ persistent
  values, so it cannot support a `16-BIT` name. Its `SHIMMER` is shimmer-delay.
  XDD has eight possible reverse/loop seconds (512,000 B) but no manufacturer
  bit-depth specification. DFX91/94 are explicitly 12-bit.
  [DD-500 manual](https://static.roland.com/assets/media/pdf/DD-500_e01_W.pdf),
  [XDD manual](https://digitech.com/wp-content/uploads/2025/07/Digitech_XDD_UsersGuide.pdf),
  [DOD manual](https://digitech.com/wp-content/uploads/2025/07/DOD-DFX9-DFX91-DFX94.pdf)
- Shimmer needs reverb plus band-limited octave pitch feedback. HOF2 supplies 8–12
  values, RV-6 6, Collider 16–20, H9/Space 14–16 and BigSky 14. Boss RV-6
  documents the sound but not the internal pitch topology; HOF2/H9/BigSky supply
  the working principle. [HOF2 manual](https://cdn-media.empowertribe.com/b19fd7e4e74e4e829dad9b0d93686943/hall-of-fame-2-reverb-manual-rev-4.pdf),
  [RV-6 manual](https://static.roland.com/assets/media/pdf/RV-6_eng01_W.pdf),
  [BigSky manual](https://www.strymon.net/manuals/BigSky_UserManual_RevD.pdf)

A truthful expanded build therefore needs at least 32 stored parameters per
insert plus per-effect metadata, new reverse/pitch/reverb DSP and realistic
instance limits. `EXPANDED_PARAMETER_MAPPING.md` records the proposed scrollable
list and exact control indices; no firmware change was made.

## Plugin cross-check (last tier, learning only)

Plugins were checked after analogue and named digital hardware. They confirm
control semantics and suggest DSP ideas, but they never make a generic name
authentic. No plugin-only control was added unless the pinned hardware also
has it and the control can be mapped to a real hardware function.

| Plugin / source | Manufacturer description | Cross-check result | Not adopted |
| --- | --- | --- | --- |
| NI Guitar Rig `Skreamer Deluxe` / `Skreamer` | Mid-frequency boost; Classic/LED/EQ modes; `Overdrive`, `Tone`, `Level`; expert `Bass`/`Bright` | Supports the TS808 mid-forward voicing and the three real knob meanings. The claimed `720/723 Hz` “typo” is false: Geofex documents both coupling poles. | `LED`, `EQ`, extra Bass/Bright and any `BITE` control are plugin/modification features, not TS808 panel controls. |
| NI Guitar Rig `Chainsaw` | 1980s British-stack distortion associated with Swedish death metal; commonly dimed; `Distortion`, `Low`, `High`, `Volume`, with low/high peak filters up to 20 dB | Supports the HM-2W extreme scooped chainsaw profile and why a separate “Swede” effect is redundant. | No separate Swede insert; no plugin-only fixed filter values beyond the pinned HM-2W control set. |
| NI Guitar Rig `Mezone` | Metal distortion with `Distortion`, `Bass`, `Mid`, `Mid Freq`, `Treble`, `Volume` and expert pre-distortion bass/mid/treble controls | Supports the MT-2 sweepable-mid, tight scooped high-gain profile. | Plugin `Pre Bass`, `Pre Mid Q`, `Pre Mid Freq` and `Pre Treble` lack hardware-specific numeric evidence and CPU room; not added to `METAL`. |
| NI Guitar Rig `Big Fuzz` / `Seattle Fuzz` | Big Fuzz: 1970s grunge with `Sustain`, `Tone`, `Volume`; Seattle Fuzz: `Harmonics`, `Diodes`, `Volume` plus an added diode stage | Confirms the grungy op-amp Muff family and harmonically rich percolator/fuzz family descriptions. | Expert Bass/Treble and the selectable extra diode stage are not on the pinned transistor Muff, percolator or Fuzz Face panels. |
| NI Guitar Rig `Stoned Phaser` | 1970s swirl; `Rate`, `Sync`, `Color`; expert `Notches`, `Min`, `Max`, `Mix` and feedback strength modes | Confirms an internal LFO/all-pass sweep with adjustable feedback character. | No `DEPTH`, `RES`, `TONE`, tempo sync or external LFO voice; `PHASE` keeps only MXR M101 `SPEED`. |
| NI Guitar Rig `Replika GR` | Styles include `Analogue` (bucket brigade), `Vintage Digital`, `Tape` and `Diffusion`; `Time`, `Feedback`, style/mode selectors | Confirms that analogue BBD and vintage digital delay are distinct sound families; supports keeping `DLY1` as DM-2 BBD only. | No generic `16-BIT` style, stereo modes, ducking or diffusion algorithm was copied into the current insert. |
| Nembrini Klon and the CCRMA Klon model paper | Transparent-overdrive clean blend and gain staging | Supports a fixed clean feed-forward path for `PONY`; does not override the original Klon control names. | A gain-dependent blend was not adopted: no hardware-specific numeric evidence and CPU budget is reserved for the FM-1 gate. |
| ValhallaDelay, Valhalla Shimmer, Eventide H949 | Reverse/digital delay and pitch-shifted reverb algorithms; H949 is real hardware with de-glitched pitch shifting and reverse | Confirms reverse delay/reverb and shimmer require sampled buffers and pitch-shift feedback, not analogue circuits. | Plugins are not hardware proof and did not create new inserts; H949/H9 topology remains conditional only with new DSP. |
| Line 6 Helix model list and weaker Arturia/MusicTech/IK/Positive Grid/Neural DSP material | Broad model-family naming and descriptive tone notes | Used only to cross-check that names and broad tone descriptions are not contradictory. | No control name, numeric corner or DSP topology was taken from these lower-tier sources ahead of pinned hardware/manufacturer evidence. |

### Source-code study (technique only, licence-aware)

Selected plugin sources were read after the catalogue was frozen to learn
real-time techniques, not to copy code or invent hardware controls. The
implementations below were written independently for the 44.1 kHz / Q15 engine.
MIT material informed the ideas; GPL material was used only as evidence, and no
GPL code or literal structure entered the MPL-2.0 engine.

| Source | Licence | Technique learned | NIMB-101 implementation |
| --- | --- | --- | --- |
| Clouds `clouds/dsp/fx/diffuser.h`, `Diffuser::Process` | MIT | Cascaded allpass stages decorrelate a signal without changing its magnitude. | Two per-strip unity-gain allpasses on each private loop tap, with independent coefficients and state; there is no shared bus return. Not the Clouds code or coefficients. |
| Lilliput `firmware/src/mixer.c`, `FX_DIFFUSE`, `FX_SAG`, `FX_AUTOLVL` | GPL | A mixer can add phase diffusion, supply droop and level regulation as implicit circuit behaviour rather than player controls. | Evidence only. NIMB uses fixed strip tolerances, an attenuation-only droop follower and a peak-hold envelope regulator written from scratch. |
| Felucca `eng_noise.c` | MIT | Bounded independent random innovations give each channel its own slow motion without a shared seed. | Per-strip xorshift innovations feed the existing bounded OU/HUM drift; the randomizer seed stays in RAM and is never stored. |
| Airwindows `PowerSag2.cpp` | MIT | A moving-average supply model can make gain sag slowly and independently. | Load-dependent droop written from scratch: each strip's own peak pulls its rail down by at most ~2 dB with slow recovery; no Airwindows filter or coefficient was copied. |
| Warps `warps/dsp/limiter.h` | MIT | A ceiling can protect a feedback loop while preserving the resonator angle that carries pitch. | The peak-hold regulator uses instant attenuation and gentle release, not waveshaping; the loop's angle survives while its radius is pulled back. |

Wide always-on clock-wander and per-sample tap-jitter experiments were measured
and rejected: they stabilised low modes and increased pitch lock to `100%`.
`NIMB_WOW_MAX` is back to `24.0f`. The shipped design isolates each strip: it
reads only its own loop and diagonal self send, while the 4×4 matrix routes the
finished outputs to a monitor bus. Fixed, runtime-only per-strip loop-clock
tolerances `{ 0.76, 0.82, 0.68, 1.06 }`, a per-strip BBD clock bandwidth
tolerance, allpass phase diffusion, bounded gain/EQ/tap evolution and
attenuation-only supply droop keep identical panel settings from locking.
Stored panel values, loop-time semantics and the absence of persistent BPM are
unchanged. Insert slots are a serial chain: a lone effect moved among empty slots
is byte-identical, but two or more effects in a different order change the sound
because each unit colours the next unit's input and hiss.

### No-input practice and defect techniques

A second evidence pass looked for no-input-specific technique references rather
than treating every experimental-music name as proof. These sources informed the
sound pass; none contributed code, panel names or a component-level clone claim.

| Source | What it supports | NIMB-101 use |
| --- | --- | --- |
| [Mudd, CHI 2023](https://3dvar.com/Mudd2023Playing.pdf) | No-input performers treat contact, casing and mixer defects as playable events. | Rare one-sided contact impulses, coloured by the strip's own EQ and inserts, never a continuous noise bed. |
| [fXfD, JIM 2015](https://jim.afim-asso.org/jim2015/actes/JIM15_Thibault_D.pdf) | Unsanitised digital Larsen topologies; too much inter-stage limiting makes feedback "aseptic". | The ADAA transformer is on the post-loop monitor sum; modelled insert clippers remain inside each private strip, and the overload knee is slow, shallow and private to one strip. |
| [Collins, Feedback Construction Kit](https://www.nicolascollins.com/texts/FeedbackConstructionKitReadMe.pdf) | Threshold collapse and recovery as feedback behaviour. | A gentle private load knee instead of an imposed collapse: overload eases gain down by at most ~2.5 dB and recovers slowly. |
| [Vicanek ADAA](https://www.vicanek.de/articles/AADistortion.pdf), [DAFx-23 distortion](https://www.dafx.de/paper-archive/2023/DAFx23_paper_62.pdf) | Antiderivative waveshaping and stateful asymmetry/hysteresis reduce alias folding and static transfer. | Post-loop ADAA-style transformer with fixed bias and one-state memory; no extra monitor-stage clipper is inserted inside a loop. |
| [DAFx-18 tape delay](https://www.dafx.de/paper-archive/2018/papers/DAFx2018_paper_9.pdf), [Raffel BBD](https://colinraffel.com/talks/dafx2010practical.pdf) | Tape/BBD character comes from clock and bandwidth imperfection, not an arbitrary wide wobble. | Fixed per-strip loop-clock tolerance and DM-2 BBD bandwidth tolerance; wide wow, source-clock wow and per-sample loop jitter were rejected. |
| [Dither survey](https://www.convexoptimization.com/TOOLS/dither.pdf) | TPDF belongs at the quantiser; coloured noise is a separate audible layer. | TPDF at Q15 storage with mild shaping; strip/insert hiss is injected before the effects and coloured by them on later loop passes, with no output-only noise layer. |
| [IMD/compression study](https://nimbusvault.net/publications/koala/inmusic/papers/im13bk-020.pdf) | Nonlinearity is level dependent; fixed compression changes the harmonic mix. | Level-dependent strip saturation plus the slow peak servo; no imposed gain/EQ regime jump. |

## Resolved contradictions

| Topic | Conflict | Decision in this build |
| --- | --- | --- |
| TS808 gain | Official product prose says about +30 dB; circuit analyses calculate about 41 dB at a given pot setting | Control names/topology are decisive; exact gain is unit/setting dependent. Keep TS808 control set and fixed coupling corners. |
| MXR Dist+ output/era | Some eras use different output pots and diode arrangements | Pin to M104 Distortion+ with germanium clipping; expose the manual’s `OUTPUT`, `DISTORTION` order. |
| DOD 250 toggle | Plain 250 has two knobs; 250-X/50th adds SILICON/ASYM/LIFT | Pin to original/plain 250: `GAIN`, `LEVEL`, no mode toggle. |
| OCD HP voicing | Manual says slight 1–2 kHz rise; other analyses describe bass/presence changes | Pin to OCD V2 manual wording; HP/LP is a voicing toggle, not a separate EQ knob. |
| MT-2 EQ | Secondary sources call the band controls BASS/TREBLE/PRESENCE | Use official `HIGH`, `MIDDLE`, `LOW`, `MID FREQ`; expose four and hold HIGH/LOW centred. |
| Op-amp Muff sustain label | Some manual-derived text says FUZZ; current EHX product page says SUSTAIN | Use official EHX `SUSTAIN`. |
| fOXX label | Panel says `OCTIVE`; brochures say `OCTAVE`; tone is called MELLOW-BRITE/TONE | Use original panel `OCTIVE` and `MELLOW-BRITE`. |
| DM-2 BBD parts | Early MN3005/MN3101, later MN3205/MN3102 | Control set and 20–300 ms range are stable across revisions; model the shared BBD behaviour, not a specific chip part number. |
| Rangemaster label | Vintage Guitar says `BOOST SET`; ElectroSmash/Tonebox describe a volume pot | Use `BOOST SET` as the explicit historical panel/function label; both sources agree it is one control. |
| `TREBLE` screen word | The effect panel name `TREBLE` is also the exact `TREBLE` knob on the Klon Centaur | Keep the visual effect name `TREBLE`, but speak it as `RANGEMASTER` so the effect and the Klon control never share one screen-reader phrase. |
| Spring reverb | Many different control sets; no canonical generic panel | Reject the generic family; require a named hardware unit before implementation. |
| Plugin `SCREAM` low-pass value | A plugin-derived note called the TS808 `720/723 Hz` poles a typo and suggested one value | Rejected. Geofex documents both poles; the DSP keeps `720 Hz` and `723 Hz`. |
| Op-amp Muff TONE SW | Some plugin/schematic descriptions add a mid scoop when the switch is on | Use EHX’s official statement that the TONE SW **removes** the TONE circuit. `OPUFF` now bypasses the tone network for `ON` and was reverified. |
| OCD clipping branch | General overdrive descriptions can leave the MOSFET/diode branch unreachable | Pin to OCD V2’s two-stage MOSFET/diode path. `OCD` now uses `TOPO_HARD` so the documented branch is reachable. |
| Boss DD-500 `SHIMMER` | Plugin/preset lists call it shimmer, which can be mistaken for shimmer-reverb | It is shimmer-delay. Do not relabel it as shimmer-reverb or use it as reverb evidence. |
| Reverse effects (superseded) | Reverse reverb/delay names look like conventional delay/reverb families | This earlier rejection used the now-void four-control rule. It is superseded by the following row: reject generic names only, not named digital modes. |
| `16-BIT DIGITAL DELAY` | Internal Q15 audio storage could be confused with a user-facing 16-bit delay effect | Boss DD-5 has 16-bit linear converters at 32 kHz and 11 modes; SDE-3000 is the rack companding 16-bit-equivalent reference. Reject only as a generic name; implement an explicitly pinned named model, with the expanded parameter mapping. |
| DD-5 fourth control | Manual spec list says `MODE Switch`; service parts list says `MODE` is a `Round Knob` | Physical rotary form is not decisive; `MODE` is an 11-mode range/algorithm selector. It is recorded as a real control, not used to license a generic `16-BIT` effect. |
| DD-3 / XDD / DFX 16-bit claims | Digital delays are often described as 16-bit in secondary material | Manufacturer service notes/manuals say DD-3(T) and DFX91/94 are 12-bit, and XDD has no published 16-bit spec; none is used as 16-bit evidence. |
| DD-500 precision | Multi-mode digital delays are sometimes grouped with 16-bit units | DD-500's manual specifies 96 kHz/32-bit processing, so it is explicitly disqualified as 16-bit evidence; its `SHIMMER` is shimmer-delay. |
| SDE-3000 range multipliers | Earlier register text said `×1 ×2 ×4` | Original manual specifies `×1`/`×1.5` plus `TIME ×2` up to 4.5 s; the EVH reissue has a different `[TIME ×2]` scheme. Original pin is used. |
| Reverse effects | Reverse reverb/delay names look like conventional delay/reverb families | Named digital modes exist (RV-7 `REVERSE`, DD-5/DD-7/XDD reverse), but no exact analogue circuit. Reject generic names; pinned named modes require new DSP, not a control-count veto. |
| RV-7 control labels | Earlier register text said `TONE`/`MIX` | Official HardWire RV-7 labels are `LEVEL`, `LIVELINESS`, `DECAY`, `TYPE`; `TYPE` selects the reverb algorithm including `REVERSE`. |
| Shimmer reverb | RV-6 has a four-knob `SHIMMER` mode, while HOF2/H9/BigSky document topology with more controls | Named modes exist; the generic name is rejected. RV-6 supplies the sound description, HOF2/H9/BigSky supply pitch-feedback topology; implementation needs new reverb + pitch-feedback DSP. |

## Result

No reachable effect now advertises a control that its pinned hardware does not
have. Invented names removed from the reachable catalogue include `BITE`,
`GRIT`, `BODY`, `CONTOUR`, `SAG`, `DEPTH`, `RES`, `TONE` on units without a tone
pot, `OCT`/`SUB` on units without those generators, and the `SWEDE`, `BROWN`,
`VH4`, `BENDER` and `LP1` model names. Reverse reverb/reverse delay, generic
16-bit digital delay and shimmer reverb were researched through named digital
hardware and plugins but are not current inserts: they need memory, mode or
pitch-shift DSP beyond the currently implemented insert model, not merely more
knobs. Boss DD-5 is recorded as the best named four-main-control 16-bit-converter
match, and SDE-3000 as the rack 16-bit-equivalent reference, but neither licenses
a generic `16-BIT` insert; DD-500 is explicitly 32-bit and cannot license it
either. The earlier 32-parameter study was rejected; the implemented catalogue
has 102 selectable entries (101 effects plus `NONE`), 107 `FX_INFO` entries and
at most eight signed control positions per insert in
`EXPANDED_PARAMETER_MAPPING.md`. Plugin evidence was used to learn and
cross-check, never as authenticity proof. Appended effects are virtual-analogue
interpretations, not component-level clones.


## NIM4 implementation rule

The frozen catalogue stores at most eight controls per insert (`NIMB_FX_PARAMS
= 8`); `NONE` is `NO-OP` × 8. Only controls printed on the pinned hardware are
stored; unused positions are `NO-OP` and are skipped by the UI. True hardware
mode selectors and rotary selectors are separate append-only slots;
function/range/waveform switches remain stored controls, including the single
two-state CE-1 CHORUS/VIBRATO switch. IDs 0..98 are unchanged and 99..108 are
append-only; seven retired IDs (11, 13, 14, 17, 20, 86, 97) stay reserved. Every new effect has
`MODEL_BOOST = 0.0f` and `nimb_fx_is_drive() == 0`; the existing
`MODEL_BOOST[]`, `NIMB_GROWTH_DB_S_S / NIMB_GROWTH_DB_S 120.0f` and
`insert_small_gain()` numeric values were not changed. Plugin-only controls are
cross-checks, not hardware truth. The final ≤8 mapping is in
[EXPANDED_PARAMETER_MAPPING.md](EXPANDED_PARAMETER_MAPPING.md).

## NIM4 pinned hardware evidence (IDs 26..108)

Every appended slot is pinned to one named hardware mode or voice. Control
names come from the manufacturer's panel/manual; sound descriptions and working
principles come from the cited hardware evidence. Plugins were used only as a
cross-check and never to invent a control. Evidence tiers are exact analogue
hardware → named digital hardware → plugin-only cross-check; generic names are
rejected. These are virtual-analogue interpretations with exact panel controls,
not component-level clones.

| Slots | Named hardware and real controls | Sound profile / working principle | Evidence |
| --- | --- | --- | --- |
| 26–33 RV-6 | Boss RV-6 `MODE`, `TIME`, `TONE`, `E.LEVEL`; eight modes HALL, PLATE, ROOM, SPRING, MODULATE, +DELAY, SHIMMER, DYNAMIC | Digital reverberation with selectable early/tail algorithms; SHIMMER adds a bright raised tail, +DELAY adds a pre-echo, DYNAMIC ducks with input level. MODE is the slot; three knobs are stored. | [RV-6 specifications](https://www.boss.info/global/products/rv-6/specifications), [RV-6 manual](https://static.roland.com/assets/media/pdf/RV-6_eng01_W.pdf) |
| 34–40 HOF2 | TC Electronic Hall of Fame 2 `DECAY`, `TONE`, `LEVEL`, type selector, `PRE-DELAY` switch; ROOM, HALL, SPRING, PLATE, CHURCH, MOD, LO-FI | Digital reverb with selectable algorithms; CHURCH has a long dense tail, SPRING is drippy, LO-FI deliberately rolls off bandwidth. Type is the slot; PRE-DELAY stays a stored switch. | [HOF2 product](https://www.tcelectronic.com/en/products/0709-AFS), [HOF2 manual](https://cdn-media.empowertribe.com/b19fd7e4e74e4e829dad9b0d93686943/hall-of-fame-2-reverb-manual-rev-4.pdf) |
| 41–46 Context V1 | Red Panda Context V1 `BLEND`, `DELAY`, `DECAY`, `DAMPING`, type selector; ROOM, HALL, CATHEDRAL, GATED, PLATE, DELAY | Digital reverb with six named V1 algorithms; CATHEDRAL is the long tail, GATED cuts the tail with input level, DELAY adds distinct echoes. Type is the slot; V2's PRE/MOD/HI/LO controls are not mixed into this pin. | [Context instructions](https://www.redpandalab.com/content/context_instructions.pdf) |
| 47–57 Verbzilla | Line 6 Verbzilla `MIX`, `DECAY`, `TIME`, `TONE`, `TRAILS`; '63 SPRING, SPRING, PLATE, ROOM, CHAMBER, HALL, DUCKING, OCTO, CAVE, TILE, ECHO | Eleven named digital reverb models; OCTO and CAVE are long dense tails, TILE is a short bright room, DUCKING ducks under the dry signal. TRAILS is the physical OFF/ON switch, not a mode ID; it remains one stored two-state control. | [Verbzilla product](https://line6.com/verbzilla), [POD/Verbzilla manual archive](https://line6.com/support/manuals/) |
| 58–64 PH-3 | Boss PH-3 `RATE`, `DEPTH`, `RES`, `STAGE`; 4, 8, 10, 12 stage, FALL, RISE, STEP | Four-to-twelve-stage all-pass phaser with an internal LFO; FALL/RISE are unidirectional sweeps and STEP is a discrete scan. STAGE is the slot; DEPTH and RES are printed controls. | [PH-3 manual](https://images.equipboard.com/uploads/item/manual/867/boss-ph-3-phase-shifter-manual.pdf) |
| 65–67 BF-3 | Boss BF-3 digital flanger with CODEC/MN101C memory: `RATE`, `DEPTH`, `RES`, `MANUAL`, `MODE`; STANDARD, ULTRA, GATE/PAN | Digital (CODEC/MN101C) flanger; ULTRA deepens the sweep and GATE/PAN adds a gated/panning tail. `MODE` is the three-slot selector; `MOMENTARY` is footswitch behaviour using the Standard tone, not a mode ID. | [BF-3 manual](https://static.roland.com/assets/media/pdf/BF-3_eng01_W.pdf) |
| 68–75 M13 v2.0 | Line 6 unified M5/M9/M13 `FX Parameters Rev B` names: Barber Pole, Pattern Phaser, Tri-Chorus, Ring Mod, Freq Shifter, Rotary Drum, Rotary Horn, Dimension, each with its printed SPEED/DEPTH/MIX-family controls | Digital modulation models with internal LFOs; internal `Chorus/Vibrato`, `Up/Dwn/St` and `AM/FM SELECT` selectors are stored controls, not slots. Rev B supersedes Rev A's legacy 16-model list. ID 69 is Pattern Tremolo (`L6_PATTREM`) with `SPEED` and `PATTERN STEP 1..4`, not a generic pattern phaser. | [M5/M9/M13 FX Parameters Rev B](https://line6.com/data/6/0a060b316ac34f0593fabe278/application/pdf/M13/M9/M5%20FX%20Parameters%20-%20English%20(%20Rev%20B%20).pdf) |
| 76–77 Ring | Moog MF-102 `FREQUENCY`, `RATE`, `LFO AMOUNT`, `MIX`, `DRIVE`, `SQUARE-SINE`, `LO-HI`; Fairfield Randy's Revenge `VOLUME`, `MIX`, `LPF`, `FREQ`, `SQ/SI`, `HI/LO` | Analogue ring modulation: a carrier multiplies the input, producing sum/difference sidebands with no dry pitch. These are the only ring-modulation inserts; L6 Ring Mod is a named digital M13 model. Ranges are MF-102 LO 0.6–80 Hz / HI 30 Hz–4 kHz and Randy's Revenge LO 0.5–45 Hz / HI 18 Hz–2.4 kHz; waveform/range switches are stored controls. | [MF-102 manual](https://www.fullcompass.com/common/files/86272-MF102SManual.pdf), [Randy's Revenge](https://fairfieldcircuitry.com/products/randys-revenge) |
| 78–97 Named analogue / digital | Boss CS-3, GCB-95, CE-2, CE-5, Electric Mistress, Uni-Vibe UV-1, JHW3, OC-2, NS-2 REDUCTION/MUTE, Fender '63 Reverb / 6G15 (display `FENDER63`, ID 87), MXR Phase 45, Phase 100, PN-2, TR-2, VB-2W Standard/Custom, Source Audio True Spring short/long/tank | One printed control set per pinned unit: compressor VCA, inductor wah, BBD chorus/flanger, lamp/LDR phase shifter, octave divider, VCA gate, valve spring tank, JFET all-pass and vibrato. NS-2 REDUCTION/MUTE and VB-2W Standard/Custom are true mode splits; PN-2 PAN/TREM and other function switches stay stored. | See the per-unit rows above and in the main table; [CSP105.pdf](https://www.jimdunlop.com/content/manuals/CSP105.pdf), [M290.pdf](https://www.jimdunlop.com/content/manuals/M290.pdf), [M107.pdf](https://www.jimdunlop.com/content/manuals/M107.pdf), [M68.pdf](https://www.jimdunlop.com/content/manuals/M68.pdf), [True Spring manual](https://s3.us-west-2.amazonaws.com/assets.ernieball.com/sa/files/manuals/sa247-true-spring-manual.pdf) |
| 98 DD8GLT | Boss DD-8 GLT mode: `TIME`, `FEEDBACK` (GLT depth), `E.LEVEL`, `CARRYOVER`; GLT delay time 10–400 ms | Named digital delay/glitch mode producing machine-gun-like gated bursts while the footswitch is held. `MODE` is fixed to GLT; the momentary footswitch performance function is not a stored parameter; `CARRYOVER` is retained as the panel switch. | [DD-8 Reference Manual](https://static.roland.com/assets/media/pdf/DD-8_Reference_eng01_W.pdf), [DD-8 product](https://www.boss.info/global/products/dd-8/) |
| 99 SL2SLICER | Boss SL-2 / SL-2 SLICER (named digital substitute; no shutter hardware with this panel was found): `TYPE`, `VARIATION`, `ATTACK`, `DUTY`, `BALANCE` | Digital gated slicer: TYPE and VARIATION select the pattern, ATTACK and DUTY shape the gate, BALANCE is the dry/wet mix. No TEMPO control was found or stored. | [Boss SL-2](https://www.boss.info/global/products/sl-2/) |
| 100 SG1SLOWGEAR | Boss SG-1 Slow Gear: `Sens`, `Attack` | Envelope-controlled volume swell; the two printed controls are stored exactly as labelled. No TEMPO control was found or stored. | [Boss SG-1](https://www.boss.info/global/products/sg-1/) |
| 101 SWATER | Fairfield Circuitry Shallow Water: `RATE`, `DAMP`, `DEPTH`, `LPG`, `MIX`, `VOLUME` | K-field/BBD-style tape-flavour modulator, not a tape echo. No jumper or trim settings are stored. | [Shallow Water](https://fairfieldcircuitry.com/products/shallow-water) |
| 102 MUTRON3 | Original Musitronics Mu-Tron III: `MODE` (LP/BP/HP), `PEAK`, `GAIN`, `RANGE` (LO/HI), `DRIVE` (UP/DN) | Analogue envelope-controlled filter with LP/BP/HP mode switch and LO/HI range switch; the reissue's `LEVEL` is not on this panel and is rejected. | Original Mu-Tron III panel/manual; no reissue LEVEL |
| 103 AW2 | Boss AW-2 Auto Wah: `RATE`, `DEPTH`, `MANUAL`, `SENS` | Envelope/fixed-rate auto wah; all four printed controls are stored. | [Boss AW-2](https://www.boss.info/global/products/aw-2/) |
| 104 SMALLSTONE | Electro-Harmonix Small Stone reissue: `RATE`, `COLOR` | Two-control analogue phase shifter; COLOR is the resonance/tone control on this revision. | [Small Stone](https://www.ehx.com/products/small-stone/) |
| 105 PH2 | Boss PH-2 Super Phaser: `RATE`, `DEPTH`, `RESONANCE`, `MODE` (I/II) | Two-mode analogue phaser; MODE I/II is one stored two-state switch, not two IDs. | [Boss PH-2](https://www.boss.info/global/products/ph-2/) |
| 106 CE1 | Boss CE-1 Chorus Ensemble: `INPUT SENSITIVITY`, `LEVEL CONTROL`, `CHORUS INTENSITY`, `VIBRATO DEPTH`, `VIBRATO RATE`, `CHORUS/VIBRATO` | BBD chorus/vibrato with one stored two-state CHORUS/VIBRATO switch, not separate IDs. `DIRECT LEVEL` / `EFFECT LEVEL` are wrong labels and are rejected. | [Boss CE-1](https://www.boss.info/global/products/ce-1/) |

Contradictions resolved for these families: Line 6 Rev B is authoritative for
M13 v2.0 and supplies the unified names; ID 69 is Pattern Tremolo with
`PATTERN STEP 1..4`. MXR Phase 45 has one `SPEED` control and two stages
(`CSP105.pdf`, `M290.pdf`); EHX Cathedral has no `CATHEDRAL` mode, so the
cathedral slot is Red Panda Context; `HOF2CHURCH`, `VZCAVE` and `RV6HALL` are
their own named slots. Context IDs 41..46 pin V1 (`BLEND`, `DELAY`, `DECAY`,
`DAMPING`), not V2's PRE/MOD/HI/LO. Verbzilla `TRAILS` is a physical OFF/ON
switch, not a mode ID. Boss BF-3 uses a digital CODEC/MN101C; `MOMENTARY` is
footswitch behaviour using the Standard tone, not a mode ID. MF-102 ranges are
LO 0.6–80 Hz / HI 30 Hz–4 kHz and Randy's Revenge LO 0.5–45 Hz / HI 18 Hz–2.4
kHz. ID 87 is the Fender '63 Reverb / 6G15 (display `FENDER63`), not a generic
spring tank. Ring modulation is only MF-102 (`RM102`) and Randy's Revenge
(`RMRR`); the L6 Ring Mod is a digital model. True Spring's `SHORT/LONG/TANK`
switch creates three slots and is never a stored parameter. The DD-8 `GLT` mode
is a named digital glitch/delay mode, not a generic “stutter” effect: `MODE` is
fixed, `FEEDBACK` is depth in GLT, and the momentary footswitch action is a
performance control rather than a stored tone control. No shutter hardware with
the requested panel was found, so Boss SL-2 / SL-2 SLICER is accepted under tier
two as the named digital substitute with `TYPE`, `VARIATION`, `ATTACK`, `DUTY`,
`BALANCE` and no TEMPO. All ten appended entries (IDs 99..108) are
virtual-analogue interpretations with exact panel controls, not component-level
clones.
