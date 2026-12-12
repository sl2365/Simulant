# Simulant — Development roadmap

## Goal and scope

A single comprehensive tape, vinyl and VHS simulator, capable of subtle authentic media coloration through extreme degradation and creative playback manipulation. Use the shared Dead Channel Audio interface, with contextual module panels and a straightforward basic workflow. Advanced physical modelling remains accessible without cluttering the normal interface. Reference functionality is a design target, not a claim of identical proprietary DSP.

## Current status

- [x] Project direction and initial architecture approved.
- [x] Stage 1 identity-only source candidate prepared.
- [x] Foundation and artwork/theme through v0.1.3 accepted by the user.
- [x] Stage 2 module-framework source candidate prepared.
- [x] Stage 2 Windows build and module selection/power framework accepted by the user.
- [x] Stage 3 TapeStopper integration and GUI refinement accepted by the user through v0.3.11.
- [x] Stage 4 initial Tape engine and controls implemented at source level.
- [x] Stage 5 initial VINYL engine and controls implemented at source level.
- [x] Stage 6 initial VHS engine and controls implemented at source level.
- [x] Stage 7 initial MOTION, WEAR and NOISE engines and controls implemented at source level.
- [x] Stage 8 initial DIGITAL, TONE and DYNAMICS engines and controls implemented at source level.
- [x] Stage 9 initial Creative Transport engine and controls implemented at source level.
- [x] Stage 10 SPACE and ECHO foundations and separate PLAYBACK/TAPESTOP selectors implemented at source level.
- [x] Stage 11 serial routing implemented at source level.
- [x] Stage 12 foundation hardening implemented at source level.
- [ ] Complete Windows/PHI regression and listening acceptance of all thirteen engines.
- [x] Advanced TAPE machine/media, magnetic/head and control audibility passes.
- [x] Advanced VINYL record/cartridge profiles implemented at source level.
- [x] Advanced VINYL groove and surface refinement and locked groove implemented at source level.
- [x] Stronger VINYL retrace and contextual live header display beside the logo.
- [x] Advanced VHS format/deck profiles and expanded recording/playback artefacts implemented at source level.
- [x] Advanced VHS refinement, MOTION and WEAR passes implemented; user accepted MOTION and WEAR.
- [x] Advanced NOISE profiles and electronic interference implemented at source level.
- [x] Advanced DIGITAL converter profiles and companding implemented at source level.
- [x] Advanced TONE response profiles and spectral tilt implemented at source level.
- [x] Advanced DYNAMICS compressor profiles and adaptive release implemented at source level.
- [x] Advanced SPACE implemented at source level.
- [x] Advanced ECHO accepted by the user in v0.25.1.
- [x] Advanced PLAYBACK timing and independent Stretch pitch implemented at source level.
- [x] Contextual displays for all thirteen audio effects.
- [ ] Remaining integration/refinement.

Source: Template v0.1.7 Reset Popup Consistency, supplied by the user. The separate supplied TapeStopper.rar is the authoritative source for the transport integration; no changes to either archive.

## Identity

Simulant v1.30.18; Dead Channel Audio; manufacturer sl23; VST3 code sim1; bundle com.sl23.simulant; Windows x64 VST3; JUCE 9.0.4; `_Projects/Simulant`; `- Build.bat`; `Simulant_Data`; `.simulantpreset`; `.simulantseq`; state schema 29.

## Reference coverage targets

| Reference | Planned coverage |
|---|---|
| AIR Flavor Pro | Tonal profiles, pitch instability, saturation, dropouts, bitcrushing, noise and rumble |
| AIR Half Speed | Rhythmic half-speed playback |
| Fly Tape II | Speed, reverse, brake, mute, stutter and warble |
| Lo-Fi Flux Machine | Organic pitch and stereo fluctuations, saturation and tone |
| RC-20 Retro Color | Noise, wobble, distortion, digital degradation, space, magnetic wear and flux; feedback echo |
| Satin | Tape hysteresis, bias, speed, head gap, azimuth, crosstalk, EQ, noise reduction, multi-head echo and through-zero flanging |
| Super VHS | Static, tape warmth, sample-rate reduction, dark chorus, drift and grainy reverb |
| Tape Fiasco | Granular time stretching, speed, scratching, slicing, freeze and buffer manipulation |
| ToneBoosters ReelBus | Hysteresis, wear, drive EQ, asperity noise, echo, flanging and oversampling |
| Needlepoint | Procedural rotational vinyl defects, variable RPM, skipping, looping, pressing distortion and sampler compression |
| TapeStopper | Original source-based DSP and full functional behaviour |

## Planned modules

| Module | Scope |
|---|---|
| TAPE | Magnetic saturation/hysteresis, tape formulations, IPS, bias, head bump/gap, azimuth, crosstalk, recording/playback EQ and noise reduction |
| VINYL | RPM, stylus/groove/pressing distortion, warping, rotational dust/scratches, rumble and skipping |
| VHS | Linear/Hi-Fi characteristics, tracking/head-switching artifacts, bandwidth and stereo instability |
| MOTION | Wow, flutter, drift, flux, chorus and stereo variation |
| WEAR | Dropouts, oxide loss, transient damage and frequency-dependent ageing |
| NOISE | Hiss, hum, static, crackle, interference and signal-following noise |
| DIGITAL | Bit-depth/sample-rate reduction, quantisation, aliasing, sampler colour and corruption |
| TONE | EQ, cuts, recording/playback curves, speaker, radio, cassette and telephone profiles |
| DYNAMICS | Tape and sampler compression, limiting, transient softening and pumping |
| SPACE | Vintage, spring and grainy digital reverb, resonators and stereo width |
| ECHO | Multi-head tape echo, degraded feedback and flanging |
| PLAYBACK | Variable and half/quarter speed, reverse, scratch, stretch, freeze, stutter and loop |
| TAPESTOP | Original TapeStopper engine and independent 64-step Play sequencer |
| ROUTING | Signal-chain configuration (reserved until Stage 11; no power LED) |

The current selector panel has two columns of seven positions, thirteen independent amber power LEDs and one visible contextual panel alongside MIX/OUT. All audio modules default off. Power is saved and host-automatable; selection persists in the live plugin instance. ROUTING has no audio power; it edits the serial order of the thirteen engines independently of their display order.

## Two independent sequencers

Keep the shared bottom-panel 32-step/16-target modulation sequencer and its existing gate functions. Retain TapeStopper's separate 64-step Play gate sequencer within the contextual Transport panel. Both should run together with independent timing, enable, patterns and state. Do not reduce either to accommodate the other. Eligible Transport controls should be available as modulation targets and MIDI Learn targets. Check ordering, sync, retriggers, parameter modulation and host transport behaviour in the actual plugin.

TapeStopper integration acceptance checklist: independent UP/DOWN transitions; Momentary/Toggle; retrigger; free and tempo-synced time; six five-point curves; 11-point pitch envelope; transition trace; filter and volume; Mute At and Full Speed Mute; Drive, Wow, Flutter and Flux; local wet/dry; 64-step Play sequencer. Verify exact source behaviour and parameter definitions before porting. Replace standalone browser/zoom/settings with shared Simulant systems, while preserving effect state. Its existing 30-second per-channel buffer must be reviewed for memory, realtime safety and latency.

## Staged implementation

| Stage | Deliverable | Acceptance gate |
|---|---|---|
| 01 | Identity-only foundation | Windows build, unique identity, portable data, shared features and normal host exit |
| 02 | Module framework | Independent power, contextual panel, transparent disabled path, remove irrelevant placeholder DSP and parameters |
| 03 | TapeStopper | Original DSP/controls, curves/envelope, independent 64-step sequencer; compare to standalone in host |
| 04 | Tape | Magnetic modelling and advanced machine characteristics; neutral/bypass, stability, listening and CPU |
| 05 | Vinyl | Rotationally coherent surface defects and stylus/groove behaviour |
| 06 | VHS | Distinct linear and Hi-Fi videotape characteristics |
| 07 | Motion, Wear, Noise | Shared engines with independent controls and deterministic tests where appropriate |
| 08 | Digital, Tone, Dynamics | Degradation, tone shaping and compression |
| 09 | Creative Transport | Half/quarter speed, reverse, scratch, granular stretch, freeze, stutter and looping |
| 10 | Space and Echo | Vintage ambience, multi-head echo and flanging |
| 11 | Advanced integration | Routing, macros, modulation, automation and presets |
| 12 | Final refinement | Layout, quality, CPU, full regression, documentation and release preparation |

## Advanced design backlog

AGE, CONDITION, FLUX, GENERATION (repeated recording), MEDIA DESIGNER (underlying machine/media parameters), MAGNITUDE (global intensity), MODULE ORDER, FOLLOW (audio-responsive degradation), QUALITY (oversampling/interpolation) and AUTO GAIN. Exact controls, ranges and presentation remain to be designed; avoid premature implementation.

## Engineering and validation

Follow AGENTS.md. Keep the original template unchanged; preserve the shared header, MIX/OUT, modulation sequencer, reset gestures, tooltip ownership and popup behaviour. Maintain MIDI Learn and host automation. No compatibility baggage for unreleased states. Keep Resources local. Preallocate buffers, avoid realtime allocation/locks/I/O, let inactive engines sleep, and consider latency compensation, dry/wet alignment and safe routing transitions. Use sample-rate and edge-case tests plus in-host listening, UI/automation, CPU and shutdown tests. Build each stage separately, and only mark a candidate verified after the corresponding tests.

Stage 01 static verification: identity substitutions and reverse comparisons, build source references, preserved parameter/DSP code, source ZIP integrity and Resources exclusion. The user accepted the v0.1.3 artwork/theme foundation. Stage 2 removes the placeholder DSP and Dist sequencer target, retaining the remaining target functions and 32-step/16-slot structure. State schema 2 intentionally rejects obsolete foundation presets and host states. The existing accent, theme, artwork mapping and shared GUI are retained. Stage 2 Windows compilation and host testing remain pending. Next: original TapeStopper integration, including its independent 64-step Play sequencer.


Stage 02: user confirmed v0.2.1 module framework working; selectors/LEDs visually combined. Stage 03 candidate: TapeStopper DSP and UI integrated as TRANSPORT with original speed bar and envelope draw code retained, 64-step Play sequencer independent, and eight continuous modulation destinations. Separate contextual character, setup and Play pages are provisional. The original audio algorithm is retained with parent APVTS, host playhead, preallocated wet scratch and module routing adaptations. Transport IDs are prefixed; 145 new parameters (including two display options), host/preset schema 3. Standalone C++17 engine harness using a lightweight JUCE API substitute passed default audio, DOWN/UP, 64-step wrap, idle reset and drive modulation at 44.1/48/96/192 kHz. This is not an actual JUCE or VST3 build; Windows build, actual host audio comparison, layout, automation, CPU and shutdown remain unverified. Next after Stage 03 approval: Tape simulation.

Stage 03 refinement v0.3.3: inclusive START/END and independent OFFSET for the 64-step Play loop; independent UP/DOWN retrigger and enable controls; reset icon, relocated CHARACTER and hidden settings cog on secondary pages. State schema 4; full Windows build and in-host validation pending.

Stage 03 refinement v0.3.4: reorganised Transport buttons and full-size Play timing/range dials; inline settings beneath Play, complete envelope point reset, compact logo zoom. DSP and schema 4 retained. Windows/DAW verification pending.

Stage 03 refinement v0.3.5: active glows for Play sequencer, settings and graph enable LEDs; compact settings LEDs; experimental amber M/T control inside Play. Character layout retained pending review. DSP and schema 4 retained. Windows/DAW verification pending.

Stage 03 refinement v0.3.7: centre Play SYNC, remove obsolete hidden controls, and prevent stale manual Play gates from resuming after sequencer ownership. Schema 4 retained. Windows/PHI testing pending.

Stage 04 v0.4.0: initial TAPE engine with three original magnetic profiles, four speeds, coercive memory, bias, drive, head response, azimuth, cross-channel leakage, pre/post EQ, complementary dynamic treble emphasis and local gain/blend. Fourteen full-size controls with MIDI Learn and appended modulation targets; schema 5. Tape follows Transport. No tape processing when disabled after the 20 ms fade; coefficients cached and storage fixed-size. Standalone engine tests passed at 44.1/48/96/192 kHz; Windows JUCE build, sound quality, GUI, host modulation/automation, CPU and shutdown remain unverified. No calibrated tape-machine or licensed noise-reduction emulation; advanced modelling/oversampling remains open. Next after approval: VINYL.

Stage 05 v0.5.0: VINYL with fourteen full-size controls; three rotational speeds, stylus/groove coloration, pressing drive, cyclic warp, deterministic angular dust/scratch, stochastic crackle, rumble, wear, short previous-revolution repeat, width, gain and blend. Vinyl follows Tape; preallocated history, no allocation on audio thread, sleeps after module fade. Append modulation targets 33–46; schema 6. Standalone C++17 tests at 44.1/48/96/192 kHz: 56 control-impact cases, 2,048 extreme/automation blocks, exact dry/silence, mono, twelve dust-period checks and history reset; ASan/UBSan passed. Actual Windows build, in-host listening, GUI, automation, CPU and shutdown remain unverified. Locked grooves, more record/stylus types and calibrated modelling are planned expansion features. Next stage: VHS.

Stage 06 v0.6.0: VHS with fourteen full-size controls; original linear and Hi-Fi audio profiles, SP/LP/EP, bandwidth, saturation, tracking instability, field-rate head switching, jitter, hiss, dropouts, compression, width, output and blend. VHS follows Vinyl; preallocated short delay, independent fade and sleep when off. Append targets 47–60, schema 7. Standalone C++17 tests at 44.1/48/96/192 kHz: 56 control-impact cases (FIELD with SWITCH active), 2,048 stress/automation blocks, eight field timing tests, dry/silence, mono, reset and nonfinite control sanitisation; ASan/UBSan passed. Windows JUCE build, actual sound, GUI, automation, CPU and shutdown remain unverified. Not a measured deck or full RF/AFM encoding system. Next: MOTION, WEAR and NOISE.

Stage 07 v0.7.0: MOTION, WEAR and NOISE foundation engines with 42 full-size controls, appended targets 61–102, state schema 8. Fixed order after VHS: Motion, Wear, Noise. Independent module fade and sleep; original existing engine headers and Transport files unchanged. Standalone strict C++17 tests: 168 control comparisons, 6,144 stress blocks, mono, dry blend and nonfinite controls at 44.1/48/96/192 kHz. Reduced ASan/UBSan run passed 768 stress blocks; full sanitizer run timed out. Actual Windows build, in-host sound, automation, GUI, CPU and shutdown unverified. Next: DIGITAL, TONE and DYNAMICS.

Stage 08 v0.8.0: DIGITAL, TONE and DYNAMICS foundations; 42 controls, targets 103–144, schema 9. Fixed processing order after Noise: Digital, Tone, Dynamics. Advanced models and oversampling deferred. Next: creative Transport expansion.

Stage 09 v0.9.0: Creative Transport with an independently enabled CREATIVE page in TRANSPORT, eight full-size knobs, nine buffered playback modes, targets 145–152, schema 10. Creative follows TapeStopper before Tape; original TapeStopper DSP and both sequencers retained. TONE layout reordered exactly as requested (display only). Standalone strict C++17 tests at 44.1/48/96/192 kHz passed 36 mode/dry comparisons, 32 control-impact comparisons, 1,024 stress blocks, held-capture, mono and silence; full same harness ASan/UBSan passed. Variable delay, history priming, and non-persistent held audio are inherent; host-synced slicing and advanced stretching remain expansion work. Windows JUCE build, in-host sound/GUI/automation, CPU and shutdown remain unverified. Next: SPACE and ECHO.

Stage 10 v0.10.0: split PLAYBACK and TAPESTOP, preserve original processing order, add thirteen independent effect power states and a ROUTING placeholder without power. SPACE and ECHO add 28 full-size controls and targets 153–180, schema 11. Original playback arithmetic and TapeStopper DSP unchanged. Space uses a modulated four-line feedback network; Echo uses up to three heads, saturated/degraded longest-head feedback and stereo cross-feedback. Fixed order after Dynamics: Space then Echo. Both use preallocated delay memory, constant-time reset, power fades and sleep. A conservative 90-second host tail report is provided; may extend render duration. Standalone strict C++17 tests passed all 112 control comparisons, 2048 stress blocks, mono, dry blend, tail and reset checks at 44.1/48/96/192 kHz. Reduced ASan/UBSan run passed 256 blocks and all control comparisons. Windows compilation, actual GUI, listening, host automation, CPU and shutdown remain unverified. Next: routing and advanced integration, followed by deeper engine expansion.

Stage 10 refinement v0.10.1: strengthen Space and Echo across their existing controls, retain the 14-knob layout, fix shared WAVEFORM and USER wheel navigation in Simulant and Template. Expanded ranges and 70% local blend defaults; 270 s conservative tail report. No routing changes. Next: Stage 11 after listening validation.

Stage 10 refinement v0.10.2: unify closed dropdown scrolling using the shared SteppedComboBox; all extreme effects must remain musically useful. SPACE and ECHO DSP unchanged pending listening validation.


Stage 11 v0.11.0: editable serial order of all thirteen audio modules, numbered ROUTING slots, EARLIER/LATER and reset; lock-free complete order, preallocated block-major processing and 20 ms down/up transition at the wet-chain input. Factory order and existing DSP retained. Preset/host state schema 12; no new modulation targets. Standalone permutation, transition and twelve-engine traversal comparisons passed at four sample rates. TapeStopper integration, actual JUCE build, UI, state persistence, timing, listening, CPU and shutdown remain unverified. Parallel/feedback routing and global macros remain unimplemented; consider separately in advanced expansion after foundation validation. Next: Stage 12 foundation refinement and in-host regression, then deeper engine expansion.

Stage 12 v0.12.0: foundation hardening at source level. Snapshot modulation targets per block; preserve modulation arithmetic, clean stale animation on assignment removal and host bypass; exact dry/wet endpoints; sanitize invalid samples before they reach recording histories and at module boundaries; validate routing-state decimal encoding. Schema 12, all thirteen effects, 180 targets, both sequencers and shared GUI retained. Standalone regression and reduced ASan/UBSan passed; Windows/PHI regression and listening, CPU and shutdown acceptance remain open. This completes the planned initial source foundation, not release validation. Next expansion: TAPE machine/media modelling (separate machine characteristics from tape formulation, speeds, head response and calibration; design musically usable ranges before implementing). Vinyl, VHS and the other engines follow in staged expansion.


Advanced TAPE pass 1 (v0.13.0): nine independent machine profiles, seven formulations, Auto plus seven manual speeds, nominal reference calibration, expanded head/electronic response and magnetic knee shape. Sixteen full-size dials in two rows, two appended targets (181/182), schema 13. Original 180 target IDs and all other effects retained. Standalone DSP, mapping and geometry checks pass; Windows/PHI and listening remain open. Further TAPE work: oversampling, more detailed head and EQ models, custom media designer and physical calibration.

Advanced TAPE pass 2 (v0.14.0): automatic 2× causal minimum-phase polyphase FIR oversampling around magnetic processing at host rates up to 96 kHz, dual-population coercive memory, under/over-bias approximation, speed-dependent resonant head bump and two-stage gap loss. Same sixteen controls, 182 targets and schema 13; no GUI or other DSP changes. Standalone control, stability, resampling and alias-spur checks pass. Windows/PHI, listening and actual CPU remain unverified. Further work: custom media designer and detailed calibration; next expansion can move to VINYL.

Advanced TAPE pass 3 (v0.14.1): strengthen HYST, BIAS, GAP and AZIMUTH in response to host listening feedback; approximate finite-track azimuth treble loss on mono and stereo while retaining signed stereo skew. Preserve factory sound, controls, CAL and other engines. Standalone response and stability checks pass; PHI listening and Windows build pending.

Shared interface pass v0.14.2: zoom, colour lock, MIDI waveform/user actions and artwork shutdown hardening. Advanced VINYL remains next.

Advanced VINYL pass 1 (v0.15.0): seven record and six cartridge profiles, independent RPM, stronger nonlinear tracing and tonal degradation, stereo bass fold and leakage. Sixteen dials, appended targets 183/184, schema 14. Standalone DSP and static mapping checks pass; Windows/PHI verification remains open. Next: advanced groove and surface damage, including creative locked grooves.

Advanced VINYL pass 2 (v0.16.0): longer variable retrace, endpoint Lock captures and repeats one revolution in the existing frozen ring with a 10 ms seam overlap and 20 ms engage/release fades, RPM-scaled playback and warp. Added dust tails, scratch scrape, denser bounded crackle and signal-dependent wear. Same sixteen controls, 184 targets and schema 14. Standalone C++17 full regression and 24 mono/stereo locked/release/reset/dry checks, 24 RPM-change continuity checks and 80,000 exact default sample-pair comparisons pass; reduced general and full dedicated lock ASan/UBSan pass. Host compilation, listening, automation, CPU and shutdown unverified; captured audio is transient and existing host tail report remains finite. Next: VHS.

Advanced VHS pass 1 (v0.17.0): five format profiles (VHS, S-VHS, VHS-C, Video8, Hi8), four independent deck profiles (Home, Studio, Portable, Worn), stronger upper-range saturation, compression, bandwidth loss, switching, timing instability, hiss and dropout. Sixteen dials, targets 185/186 appended, schema 15. Original audio-domain approximations; arbitrary format/mode/speed combinations are creative rather than hardware-accurate. Standalone regression: 64 control-impact and 64 pairwise profile comparisons, 960 extreme combinations, 2,048 automation blocks, exact dry/silence and 80,000 exact default stereo sample pairs at 44.1/48/96/192 kHz. Reduced ASan/UBSan and target table compilation passed. Windows/PHI, listening, CPU and shutdown pending.

Advanced MOTION pass 1 (v0.18.0): six mechanical profiles, fast scrape flutter, progressive upper depth ranges, sixteen dials, appended targets 187/188, schema 16. Standalone DSP, default equivalence, target mappings and reduced sanitizer checks passed. Windows/PHI listening, GUI and CPU pending. Next: advanced WEAR.

Advanced VHS refinement (v0.18.7): MODE, SPEED and FIELD amber radio groups; enhanced FORMAT/DECK tone and dynamics at ordinary settings. Schema 16 and all modulation IDs retained. Next: advanced WEAR after VHS listening verification.

GUI refinement (v0.18.8): VINYL RPM and ECHO HEADS use three-option amber radio groups, with original parameters and sequencer targets retained. No DSP changes; Windows/PHI verification pending.

Advanced WEAR pass 1 (v0.19.0): six selectable damage profiles, grouped recurring dropout events, progressive transient damage and scrape/flake strength. Sixteen full-size controls, targets 189/190 appended, schema 17. Standalone control, profile, exact-default, extreme, automation and reduced sanitizer checks passed at four sample rates; target table compiled and mapping checked. Profiles are creative approximations, not measured physical media models. Windows/PHI and listening pending. Next: advanced NOISE.

Advanced NOISE pass 1 (v0.20.0): six selectable source profiles and independent modulated electronic interference, sixteen knobs, targets 191/192 appended, schema 18. Standalone exact-default, control-impact, level-matched profile, extreme, automation and reduced sanitizer checks passed at four sample rates; extracted target table compiled and all engine mappings checked. Windows/PHI and listening pending. Next: advanced DIGITAL.

Advanced DIGITAL pass 1 (v0.21.0): six converter profiles, matched rational companding, sixteen knobs, targets 193/194 appended, schema 19. Standalone exact-default and non-default neutral comparisons, level-matched profile and control-impact tests, extreme and automation tests, full ASan/UBSan and extracted target-table mapping checks passed at four sample rates. Windows/PHI and listening pending. Next: advanced TONE.

Advanced TONE pass 1 (v0.22.0): six creative response profiles and bipolar spectral tilt, sixteen knobs, targets 195/196 appended, schema 20. Standalone exact neutral/default and non-default comparisons, control-impact, level-matched profiles, extreme and automation tests, full ASan/UBSan and target mapping passed at four sample rates. Windows/PHI and listening pending. Next: advanced DYNAMICS.

Advanced DYNAMICS pass 1 (v0.23.0): six creative compressor response profiles, independent ADAPT for program-dependent release, sixteen knobs, appended targets 197/198, schema 21. Standalone exact original, all-control, level-matched profile, adaptive recovery, extreme, automation and ASan/UBSan tests passed at four rates. Extracted target-table comparison passed. Windows/PHI, listening and CPU pending. Next: advanced SPACE.

DYNAMICS display pass (v0.23.1): contextual three-second input/output peak envelopes, compressor/limiter gain reduction and internal ceiling reference. Left module selector vertical gaps increased to 4 px and right column moved 5 px. No new parameters or schema change. Next: advanced SPACE.

DYNAMICS display layout refinement (v0.23.4): vertical legend and taller plot within the unchanged header bounds. Next: advanced SPACE.

Advanced SPACE pass (v0.24.0): six creative profiles, EARLY reflections, sixteen knobs, targets 199/200, schema 22. DYNAMICS graph separators balanced. Next: advanced ECHO after host validation.

Advanced ECHO v0.25.0 / build correction v0.25.1: PROFILE and SMEAR appended as targets 201/202; schema 23. SPACE header is a parameter-responsive approximation, not a measured impulse response. Host validation pending.

Advanced PLAYBACK v0.26.0: FREE/SYNC amber radio selection, nine synced capture divisions, independent Stretch pitch, and tempo-matched Loop seam crossfade. Targets 203–205 appended, schema 24. FREE history remains five seconds; physical history preallocated at nine seconds per channel for synced capture. Duration bounded to 50–4000 ms, not beat-grid quantisation. Standalone C++17 and ASan/UBSan: 3,600,000 exact stereo sample pairs against v0.25.1 across all nine FREE modes; four pitch-impact comparisons, sixteen synced-loop period tests, 1,024 automation stress blocks, dry blend and mono checks at 44.1/48/96/192 kHz. All 202 old sequencer mappings retained; eleven PLAYBACK mappings compiled and verified. Windows JUCE/VST3, PHI visuals/listening/automation, CPU and shutdown unverified. Next: contextual PLAYBACK display, then integration/refinement.

ECHO/PLAYBACK refinement v0.26.1: revised ECHO order, independent green SYNC LED and contextual TIME/DIVISION; PLAYBACK uses one visible LENGTH/DIVISION rotary with green SYNC LED and dimmed mode-inapplicable controls. Targets 206/207 appended, schema 25. Strict C++17, ASan/UBSan, exact free-ECHO comparisons, tempo onset/changes, target mapping and ZIP checks passed. Windows/PHI validation remains pending. Next: contextual PLAYBACK display.

ECHO/PLAYBACK contextual headers v0.27.0, build correction v0.27.1: parameter-driven schematics (not measured waveform or actual playhead telemetry). Added lock-free last-sampled tempo accessor and selected-header timer repaint. Windows/PHI verification pending.


TAPESTOP redesign v0.29.0: three independently enabled, six direction curves with movable points, add/remove and per-segment bend; signed pitch speed bounded by valid recorded history. Original curve colours retained, STOP red / START green, sequencer BEGIN. VHS BANDWIDTH marker fit. Current development schema 27; both sequencers and shared target list unchanged. In-host build, listening, GUI and CPU validation pending.

Local BLEND/GAIN panels and live TAPE/VHS/WEAR/NOISE measurements v0.29.8; schema 28 and all 208 target IDs preserved. Host verification pending.

Advanced PLAYBACK v0.30.0: manual CAPTURE/RETRIG, independent host-grid QUANTISE, three-direction held playback, granular SCATTER/SPREAD. Four persistent controls appended as targets 209–212; schema 29. Original neutral processing verified at 44.1–192 kHz. Windows build and in-host validation pending.

PLAYBACK v0.30.1: GUI-only alignment to the common seven-column grid, with SYNC beside LENGTH/DIVISION, DIRECTION spanning the final two top-row cells, and CAPTURE/RETRIG in the final bottom-row cell. No DSP or schema changes. Windows build and host visual checks pending.

TONE v0.30.3: GUI-only seven-column layout with Profile/Tilt, four EQ columns, Lo/Hi Cut and Drive/Width grouped into four panels with six-pixel gaps. Existing grid and local BLEND/GAIN unchanged. Windows build and host visual checks pending.

Regular effect grid v1.30.14: nine evenly spaced columns including master MIX/OUT, fill x=220 to x=908 at pitch 694/9 px, with group width N × pitch − 6 px and 6 px gaps. Master knob bodies x=842; original y coordinates and sizes preserved. TAPESTOP and ROUTING retain bespoke control positions, with their surrounds ending 6 px before the shared master. Windows visual verification pending.
