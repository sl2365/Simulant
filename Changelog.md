## v1.37.1 — Template integration build fix (2027-01-01)

- Restore the Simulant-specific TapeStop SYNC hit-test class alongside the unchanged Template compact radio implementation.
- Port the missing Template fixed-width parameter caption declaration and drawing branch for envelope follower headers.
- Preserve all existing DSP, presets, automation and layouts.

## v1.37.0 — Template v0.1.91 sequencer and envelope consistency (2027-01-01)

- Adopt the Template's centre detents and continuous knob travel; remove endpoint snapping, improve LED glow clearance and use the new circular range link.
- Add the shared envelope follower, internal/external detector, graph and 16 targets, with mutually exclusive target ownership across all modulation sources.
- Separate Direction Mode from Direction; add Env Played, Env Step, Played and Step, retaining Normal as default and migrating legacy Played data.
- Add draggable animated main and module power targets, retaining Freeze and mirrored switch/radio behaviour across all polarities. Invert only the sequencer interpretation of Bypass.
- Make zero sequencer attack/release edges hard and extend Gate attack/release to true zero, while retaining effect-specific engine processing.
- Extend compatible preset defaults and preserve existing effect parameter/target IDs, routing, TapeStop controls, artwork and README screenshot references.

## v1.36.8 — TapeStop envelope point readouts (2026-12-30)

- Show the bottom-centre SPEED, FILTER and VOLUME value only when hovering or dragging a plotted point, with STOP/START identification. Highlight the hovered point and keep the existing BEND feedback when scrolling. Empty graph space no longer displays interpolated values.
- Preserve envelope editing, axis labels, DSP, parameters and preset compatibility.

## v1.36.7 — TapeStop Filter and Volume envelope improvements (2026-12-30)

- Show and edit the non-destructively SHAPE- and amount-scaled FILTER and VOLUME curves, retaining stored points and all existing gestures. Zero amount displays a neutral flat line and preserves stored vertical coordinates during dragging.
- Add percentage, nominal filter cutoff and gain/dB graph labels and hover/drag readouts. Preserve independent envelope enables and existing 5 ms smoothing.
- Add 6/12/24 dB-per-octave filter SLOPE radio options to TapeStop settings, with smoothed transitions, preset/host recall, automation and MIDI Learn. Default 6 retains the original filter response and missing fields in older presets use INIT.
- Retain all existing host parameter and sequencer target IDs, routing, and the three README screenshot references.

## v1.36.6 — Routing connector alignment and tooltips (2026-12-29)

- Move the Serial MAIN return to the right of FX3. Centre the Parallel return rails in the 14 px gaps, using equal 7 px clearance beyond OUT 3.
- Match the Parallel MAIN MIX and INPUT widths and centre lines. Use SERIAL and PARALLEL as the contextual help titles without repeated mode names or the Simulant prefix.
- Preserve all controls, hover previews, DSP, routing and stored parameters.

## v1.36.5 — Routing diagram alignment and Sidechain order (2026-12-29)

- Shift both routing diagrams 12 px left, retaining the Sidechain positions. Align the Parallel INPUT box and connector with FX2, and separate the MAIN return rail to the right of OUT 3.
- Place OFF first in every Sidechain radio group; alphabetise the remaining choices without changing any persisted IDs. No DSP or audio routing changes.

## v1.36.4 — Routing signal-flow diagrams (2026-12-29)

- Add compact labelled serial/parallel signal-flow examples beside the routing radios with amber effect blocks, blue output blocks and grey input/main and connecting lines. Match the illustrated reference colours, with semantic custom-theme overrides.
- Hover either radio to preview its diagram without changing routing, then restore the actual selected mode on exit. Retain the selected diagram when clicked.
- Move the Sidechain controls right to accommodate the diagram without changing the panel size. Preserve full DSP, bus and parameter behaviour.

## v1.36.3 — Routing drag insertion and radio selectors (2026-12-29)

- Replace EARLIER/LATER with drag-to-insert ordering, using the suite's threshold, floating effect preview and a vertical insertion line between slots. Shift intervening effects while retaining their order, and cancel invalid drops.
- Move RESET ORDER into the 14th grid slot; make MAIN half width and position the compact SERIAL/PARALLEL radio selectors beneath it.
- Preserve audio routing, per-effect sidechain settings, output identities, preset state and the existing click-safe serial order transition. Document cumulative serial taps and independent parallel branches.

## v1.36.2 — Routing panel styling (2026-12-29)

- Match the compact sequencer knob dimensions, transparent value boxes, short value formatting and theme colours. Retain full continuous parameter precision and standard knob reset/Shift gestures.
- Stack SERIAL, PARALLEL and MAIN vertically at the lower left, with compact TapeStop-style alphabetical Sidechain radio options beside them. Preserve the actual choice IDs, including effect-specific Detector, Play, Freeze and Retrigger options.
- Replace the misleading persistent sidechain input status with contextual help distinguishing the selected mode from host input availability. No DSP, bus or preset format changes.

## v1.36.1 — Windows routing build fix (2026-12-29)

- Fix MSVC C2589 errors in the sidechain buffer copy and detector peak calculation by using JUCE minimum/maximum helpers. Protect the routing and sidechain headers against Windows min/max macros. No DSP or routing behaviour changes.

## v1.36.0 — Multi-output and sidechain routing (2026-12-29)

- Add serial and gain-normalised parallel processing, retaining the existing reorderable serial chain and click-safe mode transition.
- Add a shared optional external sidechain input and thirteen optional named stereo effect tap outputs.
- Add per-effect Off, Duck and Gate sidechain modes with independent threshold, amount, attack and release; Dynamics external detector, TapeStop Play/Freeze and Playback Retrigger.
- Add MAIN output control and reorganise ROUTING without increasing the plugin dimensions. Preserve serial, main on and sidechain off as defaults.

## v1.35.18 — TapeStopper timing readout colours (2026-12-29)

- Match STOP and START timing labels and values below the slider bar to their theme-coloured red and green markers. Keep the separator neutral and the whole line centred. No timing, parameter or DSP changes.

## v1.35.17 — TapeStopper timing and sync divisions (2026-12-29)

- Swap ENV and CHAR, align SEQ/ENV and CHAR/PRFM row edges with START/STOP. Replace SLICE S/LED with the standard compact circular M/T-style S button.
- Map free timing bar travel logarithmically across 8–0.050 seconds; keep the original stored-value-to-seconds mapping and blue travel marker.
- Add 1/32T, 1/64T, 1/128 and dotted 1/1D–1/128D durations to SLICE; add dotted 1/1D–1/64D to synced STOP/START timing. Append stable stored choice indices and sort GUI travel by duration; SLICE MIDI and sequencing follow the same ordered duration range. Preserve existing defaults, history capacity and parameter/target IDs. Normalised host automation and existing Slice modulation patterns may need adjustment.

## v1.35.16 — Grouped TapeStopper controls (2026-12-29)

- Replace CH1/CH2 with CHAR (DRIVE, WOW, FLUTTER, FLUX) and ENV (SHAPE, SPD AMT, FLTR AMT, VOL AMT); show all envelope amounts independently of graph tab. PRFM now groups POS, MUTE AT, BLEND and SLICE, retaining Lock and Freeze.
- Move the alphabetical MODE radio controls to settings alongside the existing buttons. Keep the four-column grid, panel dimensions, 4 px selector spacing, graph, timing strip and independent Play sequencer. Preserve editor-page recall, existing parameter bindings, target IDs, DSP and state schema.

## v1.35.15 — Manual position travel display (2026-12-29)

- Rename manual SPEED to POS (POSITION in hover help), retaining the existing parameter ID, range, modulation target index and controls. The SPEED envelope is unchanged.
- Display the smoothed manual envelope travel in the timing bar and header, with POS status. Manual travel takes display priority while non-neutral; automatic travel becomes visible again at neutral. PLAY and POS remain independent; no DSP or preset-state changes.

## v1.35.14 — Envelope wheel curvature and direction labels (2026-12-29)

- Replace Shift-drag segment curvature with mouse-wheel adjustment across SPEED, FILTER and VOLUME. Select the hovered curve/point, with Shift-scroll targeting START and STOP preferred on ties. Hold a zero detent through a continuous scroll gesture; pause or reverse to leave neutral. Retain Shift-double-click bend reset and knob-style point resets.
- Stack L: STOP and R: START at the top right of every envelope. Document SLICE operation across modes. No DSP, parameter or preset changes.

## v1.35.13 — Envelope point reset gestures (2026-12-29)

- Middle-click a visible SPEED, FILTER or VOLUME envelope point to restore its INIT coordinates; double-click with its direction's mouse button to recall its saved preset coordinates, using the same saved snapshot and INIT fallback as knobs. Shift-middle-click selects START where handles overlap.
- Preserve existing SHAPE, amount, segment curvature, direct transformed-coordinate editing and point add/remove gestures. Move the incoming bend reset to Shift-double-click. No DSP, schema or other layout changes.

## v1.35.12 — Direct shaped-envelope editing and smoother scratching (2026-12-29)

- Show only the transformed STOP and START curve/handle sets. Directly edit, add, remove and bend points at the visible positions; inverse-map SHAPE and SPD AMT to the original stored curve, retaining non-destructive control changes. At zero SPD AMT, horizontal edits remain available; vertical edits preserve stored values.
- Restore 5 ms playback-rate smoothing. Smooth the stationary-head gain separately and let timed endpoints settle through the smoother rather than abruptly forcing a new rate. Preserve signed playback, existing rhythmic modes, latency, parameter IDs and filter/volume processing.

## v1.35.11 — TapeStopper signed-speed scratch envelopes (2026-12-29)

- Rename the PITCH graph to SPEED and its contextual knob to SPD AMT, while retaining parameter IDs, ranges, target positions and saved points. Label the complete signed speed scale, and preview Amount/Shape without modifying editable points.
- Accept reverse and above-unity speeds in Loop and Modern, including bidirectional slice wrapping in Loop and recorded-history re-anchoring when necessary for Modern acceleration. Retain Classic's causal history limit and existing re-entry.
- Keep rhythmic playback across unity crossings, shorten speed-only smoothing to 0.75 ms, suppress stationary-head DC, and report achieved speed for the dominant reader in the red trace during timed and manual sweeps. No added fixed latency; filter and volume envelope calculations remain unchanged.

## v1.35.10 — TapeStopper tooltip cleanup (2026-12-29)

- Remove redundant names from CH1/CH2, performance rotaries, headings, mode options and buttons; retain the uppercase help title and useful description. Clarify the existing pitch-envelope speed limits in the README. No DSP, state or layout changes.

## v1.35.9 — TapeStopper four-way page selectors (2026-12-29)

- Replace the CHAR bank toggle and PERFORM toggle with four direct, mutually exclusive view selectors: SEQ, CH1, CH2 and PRFM. All remain available in every view. Keep 4 px gaps, the independent SEQ enable LED, and existing host page-state compatibility. No DSP or sound-state changes.

## v1.35.8 — TapeStopper button spacing (2026-12-29)

- Standardise horizontal and vertical gaps between START, STOP, SEQ, CHAR, PERFORM, Lock and Freeze to 4 px. Maintain aligned row edges, Lock/Freeze heights, inset drag marker and round M/T controls. No DSP or preset changes.

## v1.35.7 — Visible sequencer switch thresholds (2026-12-29)

- Evaluate the shaped sequence magnitude against the discrete switch/radio boundaries before applying individual target Depth. Two-state targets follow the visible ±50% crossing at target Depth of 50% or above; lower target Depth retains the saved state. Multi-option targets blend toward the selected legal option. Continuous modulation is unchanged.
- Reset individual Depth to 100% for newly assigned targets; moves preserve existing Depth/Phase/enabled state. No schema or catalogue changes.
- Render both 14×14 M/T controls as circular standard buttons (no LED glow), retaining placement and click behaviour.

## v1.35.6 — Mirrored switch sequencing and compact TapeStopper layout (2026-12-29)

- Mirror all six radio selector groups, both synced timing switches and Freeze across Bipolar and Unipolar −/+. At full target depth, ±50% or more activates a switch; radio choices span the full range regardless of stored position. Intermediate depth blends from saved setting; disable/unassign or depth zero restores it. Rotary modulation is unchanged.
- Replace both M/T indicators with compact standard 14×14 buttons. Freeze is 42×26, aligned with Lock; marker and M/T are stacked left of the unchanged snowflake.
- Reduce the right-hand timing/graph/tab width by 7 px and move Reset/Setup left by 7 px; match the left margin and preserve vertical geometry.
- Retain all target IDs, preset schema 34, graph functionality and manual M/T gestures.

## v1.35.5 — TapeStopper slice and Freeze sequencing (2026-12-29)

- Extend tempo-synchronised Slice with 2, 4 and 8 BAR; retain all original indices and free-time range. Preallocate histories to support the full 8-bar range at 20 BPM, retaining the original Classic lag limit.
- Add Slice Division, Slice Time and Freeze as sequencer targets 229–231, with bank-coloured drag headings, display-only ANIMATE and host/preset schema 34 (reads 29–33).
- Align SEQ, CHAR 1/2 and PERFORM on one row. Widen Freeze to house the :: marker and the same circular M/T selector as PLAY, independently of the snowflake trigger.
- Retain existing envelope graph, curve behaviour and M/T mouse gestures.

## v1.35.4 — TapeStopper mode order and build warning (2026-12-28)

- Restore MODE radio selectors to alphabetical order: Classic, Loop, Modern. Preserve the existing saved mode IDs.
- Remove the JUCE Label member-shadowing C4458 build warning in the heading-width calculation.

## v1.35.3 — TapeStopper performance bank (2026-12-28)

- Move PERFORM to the four CHAR control slots: MODE, SPEED, SHAPE and SLICE with the S LED alongside. Retain the complete editable envelope graph and timing strip.
- Put the 26×26 Lock and Freeze buttons and M/T LED directly below SEQ. Hide CHAR and contextual amount controls while PERFORM is active; restore the selected CHAR bank on closing it.
- Match the main effect heading renderer: centre each knob caption independently of its drag marker, with sufficient space for the full marker.
- Preserve all DSP, parameters, preset schema, automation, MIDI Learn and host-state recall.

## v1.35.2 — TapeStopper shape and interface refinements (2026-12-28)

- Make Toggle Hold respond immediately on mouse-down, retaining Momentary operation and the existing Freeze appearance.
- Apply theme-coloured standard button styling to the SPEED lock, reduce performance rotary diameters to match CHAR controls, and arrange modes Classic / Modern / Loop without changing saved enum values.
- Add display-only sequencer animation to all TapeStopper target rotaries, including SPEED.
- Add bipolar SHAPE with a centre detent and non-destructive time-curve bending for existing manual and timed envelopes. Keep the original trajectory at 0%, fixed endpoints and durations, and all user-edited points. Support MIDI Learn, automation, resets and sequencer target 228.
- Preserve all prior target indices and load schemas 29–32 with neutral defaults for new controls. Save schema 33.

## v1.35.1 — TapeStopper performance refinements (2026-12-28)

- Reuse Afterglow's 26 px Freeze snowflake and M/T LED for LOOP Hold; preserve latching behaviour for v1.35.0 presets. Use the shared MIX lock icon with its own surround for SPEED.
- Retain the timing strip and existing setup access in PERFORM. Use the shared STOP/START pitch, filter and volume curves for manual SPEED, including their enable and amount controls.
- Replace SLICE dropdown and FREE button with a contextual rotary and S LED; add freely adjustable milliseconds alongside the existing synced divisions. Allow captured slices to resize while playing.
- Unlocking SPEED returns it to 100%; persist effect selection, CHAR bank and TapeStopper page in host project state only.
- Preserve existing targets and parameter IDs, add Hold mode and free slice time, save schema 32 and accept schemas 29–31.

## v1.35.0 — TapeStopper performance modes (2026-12-28)

- Add PERFORM page with manual SPEED, spring return and LOCK, retaining the existing PLAY controls and envelopes.
- Add CLASSIC, LOOP and MODERN modes; tempo-grid retriggering, selectable slice lengths, free-running captured loops and unity-speed HOLD.
- Apply rhythmic modes to manual speed and existing timed pitch transitions. Preserve original Classic processing at neutral manual speed, existing filter/volume/character controls and independent Play sequencer.
- Add host automation and MIDI Learn for the new controls, and append manual speed as sequencer target 227. Save schema 31 while accepting schemas 29 and 30.
- Preallocate loop history and use short transitions without added fixed latency. Standalone renderer tests cover capture, speed, retriggering, release and stress cases; Windows JUCE build and DAW audition remain to be verified.

## v1.34.2 — Global complete theme recall (2026-12-16)

- Make the full active theme global across Simulant instances. Persist all component colours, THEME position, Hide Bar and the associated named file together in a separate active-theme snapshot, restoring it in preference to the explicit default.
- Synchronise open editors from the shared theme and reload changed snapshots from other host processes. Debounce automatic active-theme writes and flush on editor closure; explicit named/default theme writes remain separate.
- Remove the v1.34.1 instance-specific Hide Bar state, ignore legacy host metadata and default missing fields when loading older themes so unrelated themes and DAW projects cannot mix visual settings.
- Preserve the existing interface, DSP, sequencers, Gate, MIDI mappings, project zoom and schema 30 effect state.

## v1.34.1 — Hide Bar host-session recall (2026-12-16)

- Persist Hide Bar in the per-instance host state alongside zoom and MIDI mappings while retaining existing theme XML saving and loading.
- Restore a valid session flag ahead of the default theme, preserve current visibility in older sessions without it, keep effect presets independent, and refresh the open editor immediately on its timer.
- Notify the host of user changes to the flag, including theme loads and Reset all. No changes to the sequencer, Gate, effect DSP, parameters, layout or preset schema.

## v1.34.0 — Template v0.1.80 Sequencer, Gate and Theme (2026-12-16)

- Adopt the shared three-bank sequencer, exact panel geometry, independent bank colours and power, per-target Depth/Phase, assignment ownership and Move/Keep, Sine initial waveform selection, and shared dropdown style.
- Port the independent SEQ 1-clocked Gate, sample-by-sample two-stage attack/release and route envelopes, GT ATT/GT REL controls, coherent playhead snapshot, disabled styling and Gate-only operation.
- Maintain instance-local MIDI Learn with added bank and target controls. Preserve the 212 existing target choices and append 14 destinations; schema 30 accepts the verified schema 29 catalogue, fills missing fields from the complete factory snapshot, and retains original preset files.
- Automatically create a missing Default/INIT preset from the factory snapshot; leave any existing INIT intact.
- Prefer background.png with legacy JPG fallback; use the exact Template full-range artwork/gradient fade and outline-free bar, with Hide Bar. Save the THEME position and Hide Bar in theme XML and defaults. Preserve product grey gradients and custom component mapping.
- Retain Simulant's effect engines, TapeStopper Play sequencer, identity and separate resource files. Update the user's revised README in place. Shared math/ownership comparisons were checked separately; Windows JUCE build, actual GUI comparison and DAW audio checks remain outstanding.

## v1.33.0 — Shared sequencer, precision and MIDI state (2026-12-12)

- Port Template v0.1.57 positive/negative non-destructive DEPTH and OFFSET, small centre-origin bipolar knobs, aligned headings and 0% neutral readouts.
- Add step wheel and Shift precision editing, live step value help, standard arrow cursor and consistent visible movement in all polarities; apply native Shift rotary precision to main, browser, sequencer and TAPESTOP knobs and target-depth controls.
- Add note-triggered ONCE direction with range-limited modulation and gate; sort directions alphabetically using stable item IDs. Retain existing raw direction choice indices; normalised choice mapping changes with the added option.
- Match Template header and browser layout, bipolar MIX readouts, 46 px SEQ button and independent 8 px green LED sharing the expanded ON parameter; HOST SYNC is orange. Match shared header rotary and bypass LED sizing/hit test.
- Store MIDI Learn only in individual DAW instance state. Remove global file access, preserve absolute nudge baselines, lock-free audio capture, preset independence and separate duplicate LED outlines; use Template cursor hit testing and mode exit.
- Use CMake 4.5.1 in the shared _Tools folder. Keep effect engines, transport DSP, product palette, plugin identity and resource files unchanged. ONCE retains the Template block-rate modulation architecture. Windows build, host behaviour and visual verification remain unverified.

## v1.32.0 — Shared theme, zoom and sequencer UI consistency (2026-12-08)

- Port the exact Template v0.1.41 Theme Editor: XML-only theme files, sorted recursive Load menu, associated-file Save confirmation, scaled floating window and editable native hex RGB preview with clipboard paste.
- Match the Template zoom popup font, native sizing, header, spacing, logo anchor and exact-match tick, including the current GUI zoom in the header. Resolve MIDI Map glyph colours through the same active/inactive icon path as Preset Browser.
- Reduce HOST SYNC, ANIMATE and BIPOLAR/UNIPOLAR LEDs to 8 px with corresponding hit testing; retain the 10 px ON LED. Use the Template four headerless amber Gate Mode radio rows, retaining the existing parameter, automation, MIDI mapping, disabled alpha and DSP routing.
- Preserve Simulant factory palette, separate TAPESTOP controls, processor, both sequencers, all audio DSP, preset and host schemas, and absolute CC nudge logic. Resources excluded. Windows build and host visual testing remain unverified.

## v1.31.1 — Theme Editor readability and swatch alignment (2026-12-03)

- Copy the exact shared Theme Editor from Template v0.1.34, including bold 12.5 px component names and RGB captions, 26 px list rows, vertically centred swatches and a one-pixel optical lift of the list captions. Use the standard JUCE popup menu font within the Theme Editor only.
- Preserve native colour selector controls, all 40 Simulant palette roles, factory colours, theme files, persistence, main GUI, parameters, MIDI Learn and DSP. Windows compilation and host visual verification remain outstanding.

## v1.31.0 — Shared component Theme Editor and HSL MIDI Learn exclusion (2026-12-02)

- Ported the Template v0.1.32 floating Theme Editor, gear, palette persistence, shared drawing and file-dialog lifecycle.
- Adapted factory grey gradients, component inks and custom transport/graph rendering for Simulant. Header displays fit the revised preset/gear placement.
- Removed HUE/SAT/LUM MIDI Learn registration and reject old colour CC mappings; retain host parameters, reset and colour lock.
- Audio processing and absolute STEPS/GATE MIDI nudging unchanged.

## v1.30.18 — Absolute MIDI sequencer nudging (2026-12-01)

- Replace relative STEPS/GATE MIDI decoding with exact signed absolute CC position differences: one unit per cell, with circular 32-cell rotation and accurate net movement through rapid CC bursts.
- Learning establishes the baseline without rotation; restored assignments use the first received position, including when several values arrive before the first timer update. Remove relative tick accumulation and sensitivity scaling. Existing assignment IDs and settings format remain unchanged.
- Preserve mouse arrows, ordinary MIDI Learn, preset menus, DSP, layout and sequencer playback. Windows build and hardware testing pending.

## v1.30.17 — Relative MIDI nudge sensitivity and preset menu (2026-12-01)

- Match the shared Template STEPS/GATE MIDI nudge behaviour: ignore acceleration magnitude, use two net encoder messages per cell, and retain signed partial movement across updates. Reset partial movement when learning, reassigning or clearing a mapping.
- Preset-list context menu: Copy, Paste, separator, Delete. Retain the existing Paste availability, Delete confirmation and Recycle Bin behaviour; folder menus are unchanged.
- Keep independent assignments, 32-cell circular rotation, mouse nudge arrows, absolute MIDI controls, preset handling, DSP and playback unchanged. Windows build, host menu appearance and hardware sensitivity remain unverified.

## v1.30.16 — Preset list deletion (2026-12-01)

- Add Delete preset... to the preset list right-click menu, including Favourites. Match the shared Template overwrite warning styling with a Delete/Cancel dialog and Escape cancellation. Move only the confirmed preset to the system Recycle Bin or Trash; report failure without clearing state.
- Remove the deleted favourite/copied-file reference and clear the loaded preset's file association when applicable. Retain current parameter values, saved reset baseline, selected folder/Favourites view and all unrelated browser actions.
- No DSP, sequencer, MIDI Learn or layout changes. Windows compilation, PHI dialogue and actual Recycle Bin behaviour remain unverified.

## v1.30.15 — Preset overwrite confirmation (2026-12-01)

- Require an Overwrite or Cancel warning before SAVE or SAVE AS replaces an existing preset, checking the final destination after applying its extension. New files save without confirmation. Cancelling leaves the file and saved preset state unchanged.
- Use the existing alert styling, asynchronous editor-safe callback and explicit dialog cleanup during editor teardown. No DSP, parameter, layout or MIDI Learn changes. Windows build and host dialog testing pending.

## v1.30.14 - PLAYBACK row panels and SPACE colours (2026-12-01)

- PLAYBACK: split the seven main columns into separate upper and lower panels, preserving all control positions, 6 px gaps and the full-height BLEND/GAIN and MIX/OUT panels.
- SPACE: DECAY uses the orange (#FFAD42) readout accent; EARLY uses bright lilac (#B89AF5) for its rotary, legend and reflection trace. Preserve PRE, TAIL and SPRING colours.
- Adopt the 1.x version prefix and increment from v0.30.13 to v1.30.14. Historical entries are unchanged.
- GUI-only changes; Windows compilation and PHI visual checks pending.

## v0.30.13 — NOISE, SPACE and PLAYBACK layout (2026-12-01)

- NOISE: requested control order and full-height 1 / 4 / 2-column panels.
- SPACE: requested order and 5 / 1 / 1-column panels; PRE grey, EARLY orange, SPRING red matching the header.
- PLAYBACK: align SYNC horizontally with the FADE rotary while retaining its vertical position; LENGTH and synced length orange, SPEED green, FADE red. Both timing modes display LENGTH, with original parameter IDs and tooltips retained.
- Shared LED-label hitboxes now show the hand cursor, including sequencer controls and effect SYNC buttons. Preserve standard value sizing and all other geometry.
- GUI-only changes. Windows build and host visuals remain unverified.

## v0.30.12 - LED hit areas, value fonts and MOTION layout (2026-12-01)

- Limit unboxed LED-and-text hit areas to the painted LED/text span, including effect radio options and the changing sequencer Gate Mode caption.
- Restore ECHO SYNC beneath TIME/DIVISION and match both timing rotaries to the orange readout.
- Explicitly use the standard 15 px value font for full-size dials and TAPESTOP Play sequencer dials, independent of colour changes; preserve compact CHAR1/2 values. Correct the pitch amount heading to PTCH AMT with the standard marker gap.
- Rearrange MOTION into the requested control order and grouped panels: columns 1-2, then five single-column panels. Preserve the uniform grid.
- GUI changes only; Windows compilation and PHI visual checks pending.

## v0.30.11 — Digital, Dynamics and Echo polish (2026-12-01)

- DIGITAL: RATE and HOLD now use the same green rotary accent as the waveform display, and ERROR uses the red error accent.
- DYNAMICS: CEILING now uses the red limiter accent, CEILING and ADAPT are swapped, and the page is split into top-row and bottom-row panels.
- ECHO: FEEDBACK heading shortened to FDBK while keeping the existing tooltip; FDBK now uses the red display accent; TIME remains orange; HEAD 1 is now teal to avoid clashing with TIME; HEADS option numbers follow the display colours; the top display now shows the full "1000 ms" text; the HEADS radio heading now renders as ":: HEADS"; and the page uses the requested grouped layout.
- TAPESTOP: the contextual pitch amount header now uses PTCHAMT so the heading reads with a standard gap after ::.

## v0.30.10 — VHS accents and WEAR/DIGITAL grouped panels (2026-12-01)

- Match the VHS DROPOUT rotary arc and indicator to the measured dropout trace (#D95757); give the three VHS radio headings one measured font-space between the drag marker and caption.
- Divide WEAR columns 1–6 into separate upper and lower panels; keep column 7 full-height. Preserve all WEAR control positions.
- Group DIGITAL columns 1–3 and 4–7; reorder the lower row to HOLD, BIAS, ERROR, GLITCH, DRIVE, TONE, SPREAD. Match the HOLD rotary arc and indicator to the green reference reconstruction trace (#55C96B).
- Preserve the uniform grid, header assignment colours, parameter definitions, DSP and all unrelated controls. Windows compilation and PHI visual checks pending.

## v0.30.9 — TAPE and VHS grouped panels (2026-12-01)

- Reorder TAPE into three full-height panels spanning columns 1–2, 3–4 and 5–7.
- Reorder VHS into a full-height panel spanning columns 1–3 and two separate 82 px-high row panels spanning columns 4–7, with a 6 px vertical gap. Preserve MODE, SPEED and FIELD radio controls.
- Shorten the visible VHS BANDWIDTH heading to BAND, retaining the full help name and original parameter metadata. Remove the now unnecessary special-width label and paint override.
- Preserve the approved nine-column grid, master and local gain positions, all other layouts and DSP. Windows compilation and PHI visual checks pending.

## v0.30.8 — Uniform grid including master MIX/OUT (2026-11-30)

- Include MIX/OUT in the full-width nine-column grid. All regular single-column panels share width 694/9 − 6 px; all grouped panels use the same column formula and exact 6 px gaps. Preserve the existing overall control area and selector pane.
- Move the master knobs and MIX lock 3 px left; preserve their original y positions, sizes and styling. The master has the same position on every page. TAPESTOP and ROUTING retain their existing bespoke control positions, with only the right edge of the surround adjusted to the master gap.
- GUI geometry and documentation only; Windows compilation and PHI visual checks pending.

## v0.30.7 — Full-width regular effect grid (2026-11-30)

- Fill the original 616 px effect area without the additional selector-side gutter. Distribute eight regular columns evenly at a 77.75 px pitch; all regular groups use width 77.75 × N − 6 px and all painted gaps are exactly 6 px.
- Keep the original 66 px MIX/OUT surround and both master controls and lock at their exact Template coordinates. Preserve TAPESTOP and ROUTING geometry, selector buttons, fonts and knob sizes.
- Independently round component positions to the nearest pixel, including radio groups and the contextual PLAYBACK/ECHO controls. Preserve the wider VHS BANDWIDTH heading.
- GUI geometry and documentation only; Windows compilation and PHI visual checks pending.

## v0.30.6 — Restore immutable Template master geometry (2026-11-30)

- Restore the exact original Template MIX/OUT surround, label, knob and MIX lock coordinates on every page.
- Anchor the regular effect grid to the original 66 px single-column width, with 72 px column pitch, 87 px row pitch and 6 px gaps. Use width 72 × N − 6 px for every N-column group.
- Preserve the selector pane and TAPESTOP/ROUTING geometry; leave the spare 46 px as additional gutter beside the selector. Allow the normal 70 px labels their 2 px overhang without clipping the parent component.
- GUI geometry and documentation only; Windows compilation and PHI visual checks pending.

## v0.30.5 — Consistent effect panel grid (2026-11-30)

- Use a shared 77 px horizontal pitch, 87 px row pitch and 6 px panel gaps on all twelve regular effect pages. Every N-column panel has width 77 × N − 6 px. TONE and VINYL retain their requested groupings and control order.
- Align local BLEND/GAIN, master MIX/OUT, radio groups, sync and action controls to the same grid. Preserve knob dimensions, fonts, header displays and special TAPESTOP/ROUTING layouts. The master retains its original position on these two pages.
- GUI geometry only; no parameter, DSP, schema or MIDI changes. Full Windows build and PHI visual checks pending.

## v0.30.4 — VINYL RPM and relative MIDI nudge (2026-11-30)

- Move the full VINYL RPM radio group to bottom-row column one and align the panel boundary to the inter-column gap. Preserve all knob positions and radio styling.
- Add independent relative MIDI Learn actions for the shared 32-step STEPS and GATE arrow pairs. Use 1/127 (two's-complement) encoder messages; accumulate all ticks between message-thread updates and wrap the pattern circularly. Learning does not rotate the pattern.
- Reuse the same processor-side rotation for mouse and MIDI actions, including editor-closed operation. Existing absolute mappings, parameter IDs, preset schema, DSP and TAPESTOP sequencer are unchanged.
- Restore CRLF in the Windows build script. Full Windows build and hardware MIDI tests pending.

## v0.30.3 — Vinyl grouped layout (2026-11-30)

- Reordered the VINYL controls to: Record, Cart, Stylus, Groove, Warp, Wear, Dust on the top row, and RPM, Width, Scratch, Crackle, Rumble, Skip, Drive on the bottom row.
- Split the VINYL control area into two grouped panels, with columns 1-2 in the first panel and columns 3-7 in the second panel.
- Preserved the standard seven-column grid, 75 px column spacing, 87 px row spacing, and 6 px inter-panel gap.

## v0.30.2 — TONE layout and grouped panels (2026-11-30)

- Arrange TONE as PROFILE / B FREQ / M FREQ / M WIDTH / T FREQ / LO CUT / DRIVE above TILT / BASS / MID / PRESENCE / TREBLE / HI CUT / WIDTH.
- Split its main panel into four groups (1 | 2-5 | 6 | 7) using the existing six-pixel panel gaps, without changing the 75 px column pitch, 87 px row pitch, knob size or fonts. Keep BLEND/GAIN and master MIX/OUT unchanged.
- GUI-only; preserve DSP, parameter IDs, sequencer assignments and preset schema. Windows build and PHI visual checks pending.

## v0.30.1 — PLAYBACK grid alignment (2026-11-30)

- Align all PLAYBACK rotaries to the common seven-column, 75 px pitch and 87 px row spacing. Keep LENGTH/DIVISION in the same cell, with SYNC centred vertically in the adjacent cell. DIRECTION spans the final two top-row cells, and CAPTURE/RETRIG are centred in the final bottom-row cell.
- GUI geometry only; preserve all rotary sizes and fonts, parameter wiring, local BLEND/GAIN, DSP and schema. Action buttons fit a standard knob column. Windows build and PHI visual checks pending.

## v0.30.0 — Advanced PLAYBACK performance and granular controls (2026-11-30)

- Added CAPTURE and RETRIG momentary actions for Freeze, Stutter and Loop; CAPTURE records a new window from the trigger, RETRIG restarts the retained capture. Five-millisecond output transition on manual actions.
- Added independent QUANTISE (Off, 1/16, 1/8, 1/4, 1/2, 1/1); sample-offset scheduling on the host beat grid while playing, immediate fallback if transport information is unavailable or stopped.
- Added Forward/Reverse/Ping-Pong DIRECTION radio group for Stutter/Loop, SCATTER and stereo SPREAD for granular modes. Neutral defaults preserve previous processing. Ping-Pong round trip is two fragment lengths.
- Preserved original left-hand three-over-four rotary order, grouped new controls on the right, retained SYNC alignment and local BLEND/GAIN. Mode-inapplicable controls dim; actions are disabled outside held modes or when PLAYBACK is off.
- New saved controls host-automatable, MIDI-learnable and sequencer targets 209–212; prior 208 targets unchanged. Momentary actions are GUI-only. Development schema 29. No new audio buffers, no audio-thread allocations added.
- Standalone strict C++17/ASan/UBSan: 4,789,242 exact baseline stereo pairs, 240 grid timing cases, 64 applicable control-impact checks, 1,024 stress blocks; 16 traversal/retrigger checks and manual recapture tests at 44.1, 48, 96 and 192 kHz. Windows build, PHI interaction/listening, actual CPU and host scheduling remain unverified.

## v0.29.10 — PLAYBACK layout (2026-11-30)

- Arrange PLAYBACK as three full-size knobs above four: MODE / GRAIN / LENGTH or DIVISION with SYNC, then POSITION / SPEED / PITCH / FADE. Preserve the independent BLEND/GAIN panel, existing SYNC alignment, contextual visibility, parameter wiring and audio processing.
- GUI-only change; no schema or DSP changes. Windows build and host visual checks pending.

## v0.29.9 — Windows build fix (2026-11-30)

- Prevent the Windows max macro from expanding the TAPE signal-difference measurement call in PluginProcessor.cpp. No processing or GUI changes.

## v0.29.8 — Local blend/gain panels and live media displays (2026-11-30)

- Separate local BLEND/GAIN from main parameters in twelve effects; retain full-size knobs, seven-column grids, unchanged master MIX/OUT, TAPESTOP and ROUTING panels. Rename local OUTPUT to GAIN without changing parameter IDs or processing.
- Centre PLAYBACK SYNC vertically against the rotary drawing region; place it to the right of LENGTH/DIVISION.
- Replace TAPE/VHS/WEAR/NOISE parameter bars with measured three-second module input/output and change/dropout/noise histories. No extra audio processing, no realtime allocation or locking; only the selected visible effect collects history.
- Schema unchanged. Windows compilation and host visual/listening tests pending.

## v0.29.7 — TAPESTOP character banks (2026-11-30)

- Replace the separate CHARACTER page with a CHAR 1 / CHAR 2 toggle in the same button position. Compact slots show DRIVE / MUTE AT / BLEND or WOW / FLUTTER / FLUX; the selected envelope amount stays in the rightmost slot. Keep graph and timing controls visible in both banks. Retain bank selection when returning from SETUP or SEQ.
- Draw the existing red tape-speed trace only on the PITCH envelope; retain its visibility setting, colour, scale and topmost drawing order.
- No DSP, parameters, automation, target assignments, schema or shared interface changes. Resources excluded. Windows build and PHI verification pending.

## v0.29.6 — Theme target depth colour and README standard (2026-11-30)

- Retain the existing silver theme-bar/target-depth accent implementation unchanged.
- Require and include all four badges, both numbered screenshot links and the exact Artvera credit. Organise README usage, build and testing instructions without removing product documentation.
- No DSP, preset schema or parameter changes. Resources excluded. Windows compilation and host verification pending.

## v0.29.5 — Sequencer target heading colours (2026-11-30)

- Match assigned `::` parameter headings to the actual HUE/SAT/LUM step-display colour, including TAPESTOP custom headings and radio groups.
- Restore normal grey TAPESTOP amount headings when unassigned; retain envelope-coloured rotary indicators.
- Refresh assignment colours using the actual target choice values, including hidden contextual controls. Disabled but still assigned slots retain their assignment colour; existing control dimming is unchanged.
- No DSP, parameter, schema, or geometry changes.

## v0.29.4 — TAPESTOP quick controls (2026-11-30)

- Added PITCH AMT (0–100%, default 100%), scaling signed speed about normal playback speed; target 208 appended and schema 28.
- Moved the contextual envelope amount and DRIVE, FLUX, WOW to a compact row beneath PLAY; the amount knob and heading match the selected envelope LED. CHARACTER retains FLUTTER, MUTE AT and BLEND, with the same quick controls available. No duplicated parameters or controls.
- Existing envelope colours, other engines and both sequencers unchanged. Windows build, PHI visuals, listening and automation remain unverified.

## v0.29.3 — TAPESTOP travel colours (2026-11-30)

- Restore the original direction-dependent horizontal TRAVEL fill: red for STOP, green for START, neutral grey when idle. Keep the vertical position marker and its legend blue (#73B8D1).
- No DSP, parameter or other GUI changes.

## v0.29.2 — TAPESTOP trace and defaults (2026-11-30)

- Draw the red actual-speed trace above both curves and handles in all three envelope views; retain the trace visibility setting and pitch scale.
- Match the header TRAVEL marker, bar and legend to the timing bar blue (#73B8D1); STOP/START direction text remains red/green.
- Use the lit LED colours for the three envelope tab labels, regardless of enable state.
- Set MUTE AT factory default to 100% and activate all nine internal points on both curves of every envelope by default. Preserve the linear default shapes, existing saved settings, and editing gestures.
- No audio algorithm, parameter ID, sequencer or state schema changes.

## v0.29.1 — TAPESTOP cursor and trace; VHS heading (2026-11-30)

- Restrict the TAPESTOP envelope crosshair to the graph; use the normal pointer over the PITCH, FILTER and VOLUME buttons.
- Restore the original red playback-speed trace (#FF3D3D, 72% alpha, 1.6 px). Preserve the three envelope colours and STOP/START direction colours.
- Restore the standard 10.5 px bold BANDWIDTH knob heading; widen only its label to fit the left-hand :: marker without changing knob positions or other labels.
- No DSP, parameter, preset schema or sequencer changes.

## v0.29.0 — TAPESTOP envelope redesign (2026-11-30)

- Replaced the separate global pitch Envelope and fixed-grid five-point curves with six independently editable curves across three enabled PITCH, FILTER and VOLUME tabs. Existing envelope colours retained. Five default internal points, up to nine per curve; X/Y movement, add/remove and per-segment bend.
- PITCH supports signed read-head speed -100% to +200%, including reverse and stationary playback, bounded to valid recorded history. Filter and volume remain independent; existing MUTE AT, character and local blend retained. Trace shows actual speed. The fixed endpoints and original transition timings remain.
- STOP red and START green direction controls, icons, timing markers and header; sequencer START renamed BEGIN. Internal direction and sequencer IDs retained.
- Fit VHS BANDWIDTH heading with its drag marker. No other engine changes. Existing 207 shared modulation targets and both sequencers unchanged; development schema 27 rejects obsolete development states.

## v0.28.0 — All effect headers and PLAYBACK divisions (2026-11-30)

- Removed unused ECHO total and PLAYBACK grain local variables causing C4189.
- Standardised plot-based header legend width and equal divider clearances; increased readout heading size and contrast. Preserved VINYL disc.
- Added 1/32 and 1/16T PLAYBACK divisions, sorted shortest to longest; default remains 1/4. Existing 50–4000 ms limits remain. Development schema 26; parameter and target IDs unchanged.
- Added contextual TAPE, VHS, MOTION, WEAR, NOISE, DIGITAL, TONE and TAPESTOP displays. Settings diagrams/linear wet response, not fabricated live waveform measurements; TAPESTOP uses existing actual transition and gate telemetry. Repaint only selected visible header. No changes to other audio engines.

## v0.27.1 — ECHO/PLAYBACK display build fix (2026-11-30)

- Fix missing processor getCurrentBpm accessor. Publish existing audio-callback tempo via a lock-free atomic float; initial value 120 BPM, last queried tempo retained when not queried. No additional host tempo queries and no DSP changes.
- Repaint ECHO and PLAYBACK header schematics using the existing visible-editor 30 FPS timer. These are parameter-derived diagrams, not measured playhead or captured audio displays.
- Restore Windows CRLF in the build script. Preset schema and sequencer targets unchanged.

## v0.27.0 — Echo and Playback contextual header displays (2026-11-30)

- Moved the PLAYBACK SYNC LED/label to the right of the LENGTH/DIVISION control, aligned to the knob centre for a less cramped layout.
- Added a contextual ECHO header display showing up to three playback heads, feedback path, smear trail, instability indication, and TIME/DIV readout.
- Added a contextual PLAYBACK header display showing the source timeline, active capture/playback zone, head position, seam crossfade guides, current mode, and current free/synced duration.
- Preserved the earlier VINYL, DYNAMICS and SPACE header displays and all audio processing unchanged.

## v0.26.1 — ECHO timing and PLAYBACK contextual controls (2026-11-30)

- ECHO: exact two-row order with HEADS at bottom-left. Added independent green SYNC LED below TIME/DIVISION, nine note lengths, host BPM fallback and preallocated 4.03-second delay history per channel. Free timing and original ECHO DSP retained. Targets 206–207 appended, schema 25.
- PLAYBACK: replace FREE/SYNC radio group with green SYNC LED and co-located LENGTH/DIVISION dials. Dim mode-inapplicable controls; saved values remain independently editable. No PLAYBACK DSP change. SYNC can be assigned in the shared target list; MIDI Learn remains available.

- Standalone C++17 and ASan/UBSan: 2,850,750 sample-exact free ECHO stereo comparisons, 52 synced onset/tempo-change tests at 44.1/48/96/192 kHz, and mode applicability/fallback checks passed. After changing BPM the existing floating-point smoothing settles within 0.16 ms of the nominal delay in the tested cases. All 205 prior target IDs remain intact; all 207 IDs are unique and the ECHO/PLAYBACK mappings compile. Actual Windows VST3 compilation, PHI visuals, listening, automation and CPU usage remain unverified.

## v0.26.0 — Advanced PLAYBACK (2026-11-30)

- Added TIMING (FREE/SYNC using the approved Dusk radio style), DIVISION (nine note lengths) and independent Stretch PITCH (±12 semitones). FREE preserves the original rolling playback algorithms; synced capture uses host BPM independently of the modulation sequencer, with 120 BPM fallback and a 50–4000 ms bounded window. Sync is duration matching, not beat-grid capture quantisation.
- Synced Loop uses pre-roll overlap to retain the capture-length repeat period rather than shorten it by the crossfade. Held audio may need recapturing after changing tempo or capture length. Preallocated history increases from five to nine seconds per channel; FREE keeps its original logical five-second history. No realtime allocations.
- Centred eleven-control layout, preserving the approved radio renderer, left-hand drag marker, host automation, MIDI Learn and modulation targets. Appended target IDs 203–205; state schema 24. No changes to other audio modules or either sequencer's behaviour.
- Standalone strict C++17 and ASan/UBSan passed: 3,600,000 exact original stereo sample pairs across nine FREE modes, four pitch-impact cases, sixteen synced-loop period tests, 1,024 automation stress blocks, dry blend and mono at 44.1/48/96/192 kHz. Compiled target-map checks preserve all 202 previous assignments. Windows VST3 build and host validation pending.

## v0.25.1 — ECHO integration build correction (2026-11-30)

- Corrected ECHO target mapping: PROFILE and SMEAR occupy 201/202; previous 200 assignments retained. Added named profile formatting and parsing.
- Reserved a separate grid cell for HEADS. Corrected SPACE legend width, graph bounds and refresh; response uses profile size/decay/diffusion/spring/grain settings. No audio engine changes or schema increment from v0.25.0.

## v0.25.0 — Space display and advanced Echo (2026-11-30)

- Added a live SPACE header display in the top header area, showing PRE, EARLY, TAIL and SPRING contributions with a DECAY readout.
- Used a clearer red SPRING trace and matched the left and right separator spacing around the central graph.
- Expanded ECHO with six profiles (Neutral, Tape, Studio, BBD, Oil Can, Digital) and a new SMEAR control, while preserving the previous sound when PROFILE is Neutral and SMEAR is zero.
- Reworked the ECHO panel layout to fit the expanded sixteen-control set while retaining the Dusk-style HEADS radio selector.

## v0.24.0 — Advanced SPACE and DYNAMICS separator alignment (2026-11-30)

- Added six creative SPACE profiles (Neutral, Room, Hall, Plate, Spring, Digital), independent EARLY stereo reflection taps and a sixteen-knob layout. Neutral with EARLY at zero preserves the original DSP. PRE precedes both early and late reflections; extra delay history is preallocated, and reads are skipped at zero EARLY.
- Appended modulation targets 199/200, with all existing 198 target assignments unchanged; updated unreleased state schema to 22. PROFILE is a stepped knob, consistent with Simulant's choice-count rule.
- Moved the left DYNAMICS separator two design pixels left for equal five-pixel inner clearances. No change to header size, waveform size or DSP.
- Standalone C++17 checks at 44.1/48/96/192 kHz: 320,000 exact original stereo sample pairs, 64 control comparisons, 60 level-matched profile comparisons, 384 extreme combinations, 2,048 automation stress blocks, PRE/early onset, mono, silence and dry blend. Reduced ASan/UBSan suite passed (96 extreme combinations, 256 stress blocks and all control/profile/neutral checks). Target mapping, source comparison and archive integrity verified. Windows build, PHI visuals/listening, measured CPU and shutdown remain unverified.

## v0.23.4 — Dynamics display legend separator and ceiling line (2026-11-30)

- Changed the DYNAMICS header CEIL guide from a dotted lilac line to a clearer solid red line.
- Updated the CEIL legend colour to match the red guide line.
- Added a left-hand vertical separator between the legend column and the waveform display, matching the existing right-hand separator beside the GR readout.
- Preserved the vertical legend layout, waveform height, DSP, and all unrelated GUI changes.

## v0.23.3 -- DYNAMICS display legend layout (2026-11-30)

- Stack IN, OUT, GR and CEIL vertically on the left; expand the waveform plot from 29 to 37 design pixels in height, preserving the existing 314 x 43 border and right-hand GR readout.
- Geometry and source-diff checks passed. Windows build and PHI visual verification pending. No DSP, history, parameter or selector changes.

## v0.23.2 -- DYNAMICS display build fix (2026-11-30)

- Explicitly capture the waveform radius in the amplitude lambda, correcting MSVC C3493 and its associated cascading errors in PluginEditor.cpp. No change to display geometry, DSP, parameters or selector spacing.
- Isolated C++17 lambda compile and numerical checks passed; Windows VST3 rebuild remains unverified.

## v0.23.1 — DYNAMICS history display and selector spacing (2026-11-30)

- Add contextual three-second input/output peak-envelope history, combined compressor and sample-peak limiter reduction trace/readout and current internal ceiling reference. Collect only when requested by the visible DYNAMICS editor and enabled; fixed-size lock-free tagged history, no audio-thread allocation. Displayed output is local to the module; ceiling precedes trim and blend. No change to audio arithmetic or preset schema.
- Increase the vertical gap between module selectors from 3 to 4 design pixels and move the right column, including LEDs, 5 pixels right; retain button sizes, left column and surrounding panel.
- Strict standalone C++17 regression at 44.1/48/96/192 kHz: 160,000 exact sample-pair comparisons against v0.23.0 with observation on/off, mono/stereo and changing controls. History timing, values, wraparound, disable/reopen and concurrent-reader checks passed; ASan/UBSan passed. Windows build, PHI visuals, actual CPU and shutdown unverified.

## v0.23.0 — Advanced DYNAMICS (2026-11-30)

- Add six compressor response profiles (Neutral, VCA, Optical, FET, Vari-Mu, Tape), varying effective timing, ratio, knee, detector balance and threshold. Creative response approximations, not measured hardware or circuit models. Profile coefficients calculated on control changes and smoothed.
- Add ADAPT (0–100%) for program-dependent release based on sustained gain reduction, up to four times slower recovery relative to the effective release coefficient. Neutral with zero ADAPT preserves original compression exactly. No allocations or new buffers; retain inactive-engine fade/sleep.
- Arrange sixteen full-size controls with BLEND last; append sequencer targets 197/198, retain the previous 196 IDs, development schema 21. Other DSP, shared GUI and Template unchanged.
- Standalone strict C++17 tests at 44.1/48/96/192 kHz: 160,000 exact original stereo sample pairs including non-default and mono settings, 64 individual control comparisons, 60 level-matched profile comparisons, 1,536 extreme combinations, 2,048 automation stress blocks, dry blend, silence and adaptive recovery. Full ASan/UBSan passed. Extracted target-table compile, uniqueness, old-ID comparison and DYNAMICS mapping passed. Positive OUTPUT can exceed the pre-output sample-peak ceiling, as before. Windows VST3 compilation, PHI listening/GUI/automation, CPU and shutdown remain unverified.

## v0.22.0 — Advanced TONE (2026-11-30)

- Add six independent response profiles (Neutral, Speaker, Radio, Cassette, Telephone, Horn) with cascaded high/low-pass filters, broad midrange emphasis and modest gain compensation. Add bipolar TILT (−12 to +12 dB) around 1 kHz, applied after the profile. Creative responses, not measured hardware models. Neutral and zero TILT preserve the original EQ arithmetic exactly at settled settings. Profile coefficients cached on selection changes, smoothly interpolated; inactive profile and tilt paths do not filter audio. No new audio-thread allocation.
- Arrange sixteen full-size knobs, retain vertically paired EQ frequency/gain controls. Append modulation targets 195/196, retain preceding 194 IDs; development schema 20, no migration. Other DSP and shared GUI unchanged.
- Standalone C++17 tests at 44.1/48/96/192 kHz: 160,000 exact original stereo sample comparisons (including non-default settings and mono), 64 control-impact comparisons, 60 level-matched profile comparisons, 1,536 finite extreme combinations, 2,048 automation stress blocks, mono, dry blend, silence and tilt direction. Full ASan/UBSan and extracted target-table mapping passed. Stacked extreme EQ boosts can exceed unity; adjust OUTPUT. Windows VST3 build, PHI listening/GUI, automation, CPU and shutdown unverified.

## v0.21.0 — Advanced DIGITAL (2026-11-29)

- Add six creative converter profiles (Neutral, Sampler, Arcade, Voice, Converter and Codec) with different effective clocks, aliasing, sample reconstruction and bandwidth; Voice and Codec also use companding. These are not measured hardware or actual compression codecs.
- Add COMPAND, a matched rational compressor/expander surrounding the quantiser; redistributes resolution toward quiet samples while creating coarser high-level steps. Dither, bias and errors occur in the encoded domain. No additional audio-thread allocations or logarithmic operations. Profile coefficients and companding amount smooth using existing control smoothing.
- Neutral with COMPAND zero retains original digital arithmetic; independently fade/sleep the DIGITAL engine as before. Arrange sixteen full-size knobs, append sequencer targets 193/194 and retain all 192 previous IDs. Development schema 19; no migration. Other DSP and GUI unchanged.
- Standalone strict C++17 checks at 44.1/48/96/192 kHz: 160,000 exact factory stereo sample pairs plus 48,000 exact non-default Neutral pairs, 64 control impacts, 60 level-matched profile pairs, 3,072 extreme combinations, 2,048 random automation blocks, dry blend, mono and zero-input factory silence. Full ASan/UBSan passed, as did compilation of the extracted target table and all module parameter mappings. Windows JUCE/VST3 build, PHI listening, GUI, CPU and shutdown unverified.

## v0.20.0 — Advanced NOISE (2026-11-29)

- Add six independent noise-source profiles (Neutral, Tape, Vinyl, CRT, Radio and Machine) that modify hiss spectrum, effective noise bandwidth, component strengths and electronic interference carrier pitch. Profiles do not enable noise components or change the visible control positions.
- Add INTERF, a separate electronic carrier with mains-related amplitude modulation, slow frequency variation and a second harmonic. Retain exact Neutral factory output and smooth profile coefficients; no new audio-thread allocations. The interference oscillator runs only when its amount is nonzero (including the smoothing tail).
- Arrange sixteen full-size NOISE knobs; append sequencer targets 191/192, preserving all 190 previous assignments. Development preset/state schema 18. Keep inactive-engine sleep/fade and all unrelated modules, radio styling and gradients unchanged.
- Standalone C++17 tests at 44.1/48/96/192 kHz: 160,000 exact factory stereo sample pairs, 64 individual control-impact comparisons, 60 level-matched profile comparisons with default hiss only, 768 extreme combinations, 2,048 automation stress blocks, mono, dry blend and zero-noise silence. Reduced ASan/UBSan regression and extracted target-table compilation/mapping checks passed. Creative approximations, not measured equipment models. Windows VST3 build, PHI listening/GUI/automation, CPU and shutdown remain unverified.

## v0.19.0 — Advanced WEAR (2026-11-29)

- Add six physical damage profiles (Neutral, Oxide, Creased, Splice, Aged and Worn), varying effective dropout timing, depth, recovery, tonal loss and damage response independently of the visible control positions.
- Add CLUSTER for up to four consecutive dropout events separated by short gaps; strengthen the upper ranges of DAMAGE, SCRAPE and FLAKE. Retain exact neutral factory output and bounded event timing.
- Arrange sixteen full-size WEAR knobs; append sequencer targets 189/190, retain existing 188 target IDs, bump development state schema to 17. Keep the existing inactive-engine sleep/fade and preallocated processing.
- Scope the two-or-three-option radio rule explicitly to Simulant. Template and other modules unchanged.
- Standalone C++17 tests at 44.1/48/96/192 kHz: 160,000 exact factory stereo sample pairs, 64 control-impact comparisons, 60 profile comparisons, 512 extreme cases, 2,048 stress blocks, mono, dry blend and factory silence. Reduced ASan/UBSan run and extracted target-table compilation passed. Windows/PHI compilation, visuals, listening, automation, CPU and shutdown remain unverified.

## v0.18.8 — RPM and HEADS radio selectors (2026-11-29)

- Replace only the VINYL RPM and ECHO HEADS knobs with the approved Dusk radio groups in their existing grid cells. Preserve original choice values, parameter IDs, MIDI Learn, host automation, sequencer assignment and animation.
- Document the two-or-three-option rule for future effect parameters; four or more options use a stepped knob or dropdown. Preserve existing VHS layout, DSP, gradients and all other controls.
- Static source and archive checks; Windows compilation and PHI verification pending.

## v0.18.7 — VHS heading centring (2026-11-29)

- Centre MODE and FIELD captions above the visible radio option groups using measured text widths; retain SPEED's existing alignment.
- Move each left-hand :: marker together with its caption. Preserve radio styling, row geometry, gradient, all parameter wiring and DSP.
- Source comparison and archive checks; Windows compilation and PHI visual verification pending.

## v0.18.6 — Exact Dusk radio styling (2026-11-29)

- Use the actual Dusk v1.29.1 compactFilterRadio drawing operations and typography: 10.5 px bold headings, 9 px bold option labels, 10 px ring, 18 px rows at 20 px pitch. Preserve left-aligned headings and equal first-row positions.
- Keep sequencer drag markers to the left of parameter captions. Preserve existing parameter bindings, DSP and theme gradient.
- Source comparison and archive checks; Windows compilation and PHI visual verification pending.

## v0.18.5 — Radio typography and heading alignment (2026-11-29)

- Reduce shared radio heading and option text from 10.5 to 9 px, retaining the same bold grey font, ring/dot dimensions, amber and row pitch. Left-align group headings with the indicator ring.
- Darken the continuous silver-grey panel gradient endpoints from #DADCDB/#7A7C7B to #595B5A/#323433 for legible information-strip tooltips. Retain the silver accent, independent panel clipping, artwork and theme behaviour.
- Preserve the existing VHS radio row alignment and sequencer drag markers.
- No DSP or parameter changes. Static source/geometry and archive checks; Windows build and PHI visual verification pending.

## v0.18.4 - VHS radio row alignment (2026-11-28)

- Align MODE, SPEED and FIELD options to the same top row and 17 px row pitch, leaving the third row empty in the two-option groups. Preserve radio styling, parameter wiring and DSP.

## v0.18.3 — Ring-and-dot radios and continuous theme gradient (2026-11-28)

- Replace solid VHS option LEDs with a shared Dusk-reference ring-and-dot renderer, amber #FFAD42 and bold grey option text. Replace the blue THEME accent with a silver-grey gradient (#DADCDB to #7A7C7B) over the full expanded panel height; use #AAACAB for the accent bar and theme-linked indicators. Preserve separate panel clipping, artwork alignment and all DSP, parameter IDs and sequencers.
- Static source comparison and geometry checks; Windows compilation and PHI visual verification pending. Exact Dusk source unavailable; reconstructed from supplied reference.

## v0.18.2 — Compact radio style and shared panel gradient mapping (2026-11-28)

- Updated the VHS MODE, SPEED and FIELD option groups to use a more compact amber LED radio style, matching the desired reference appearance more closely.
- Added shared compact-radio rendering support for short mutually exclusive option lists without affecting other toggle-button styles.
- Adjusted the main panel artwork mapping so the upper surround continues naturally into the lower panel instead of restarting the same gradient.
- Preserved all VHS DSP, profile refinements, VINYL header work, MOTION, and every other module.

## v0.18.1 — VHS radio controls and profile audibility (2026-11-28)

- Replace VHS MODE, SPEED and FIELD rotaries with three mutually exclusive amber radio LED groups at the left of the top row. Retain original parameter IDs, MIDI Learn group targets, draggable headings, sequencer animation and host/preset values. Retain thirteen full-size rotary controls in the same two-row grid.
- Strengthen independent FORMAT and DECK character through wider bandwidth, bass loss, saturation, stereo separation, broad midrange contour and compression differences. No added noise at zero HISS/TRACKING. Preserve VHS/Home factory-default processing; smooth changes and bound combined saturation/contour/compression. Original creative audio-domain approximations, not measured hardware emulations.
- Strict C++17 standalone tests at 44.1/48/96/192 kHz: 64 control-impact comparisons, 64 profile comparisons, 960 extreme combinations, 2,048 automation blocks, 80,000 exact default stereo sample pairs; 128/128 level-matched profile comparisons improved versus v0.18.0 in both MODE settings (smallest relative RMS difference 0.00919 to 0.06285 on the test signal). Reduced ASan/UBSan regression passed (256 automation blocks). Parameter schema 16, all target IDs and MOTION unchanged. Windows build, PHI controls, listening and actual CPU/shutdown remain unverified. Resources excluded.

## v0.18.0 — Advanced MOTION profiles and scrape flutter (2026-11-28)

- Add six mechanical motion profiles: Neutral, Reel, Cassette, Turntable, VHS and Worn. Profiles independently shape wow, flutter, random drift/flux and periodic harmonic content without changing the user controls.
- Add SCR FLUT for fast contact-related pitch modulation (24–50 Hz by profile); extend the upper ranges of WOW, FLUTTER, DRIFT and FLUX progressively while preserving modest Neutral settings. Smooth profile transitions, preallocate a 110 ms history, and retain the existing sleep/fade behaviour.
- Sixteen full-size knobs, with related depth/rate controls vertically aligned. Append modulation targets 187/188; existing 186 IDs and both sequencers retained. Development state schema 16. No other DSP or shared GUI changes.
- Standalone strict C++17 regression at 44.1/48/96/192 kHz: 64 control-impact comparisons, 60 pairwise profile comparisons, 768 extreme-setting combinations, 2,048 automation blocks, 160,000 exact factory-default stereo sample pairs, dry/zero-depth/silence and mono tests passed. Reduced ASan/UBSan (256 automation blocks) and extracted target-table checks passed. Windows build, PHI listening, GUI, CPU and shutdown remain unverified. Resources excluded.

## v0.17.0 — Advanced VHS format and deck profiles (2026-11-28)

- Add FORMAT (VHS, S-VHS, VHS-C, Video8, Hi8) and DECK (Home, Studio, Portable, Worn) with independent audio-domain bandwidth, bass loss, saturation, mechanical susceptibility, noise and stereo separation characteristics. Retain MODE, SPEED and FIELD as independent choices; not calibrated hardware emulations.
- Extend upper ranges of DRIVE, COMP, bandwidth loss, head switching, jitter, hiss and dropouts; smooth profile changes and retain preallocated history. Default VHS/Home sound matches the previous engine in 80,000 tested stereo sample pairs.
- Sixteen full-size knobs; append modulation targets 185 and 186, preserving existing 184 target IDs and both sequencers. Schema 15 replaces older unreleased states. No other DSP or GUI changes, including VINYL contextual display.
- Standalone C++17 strict-warning checks: 64 control-impact comparisons, 64 pairwise profile comparisons, 960 extreme combinations, 2,048 automation blocks, exact dry/silence at 44.1/48/96/192 kHz; reduced ASan/UBSan (256 automation blocks, all profile/extreme comparisons) and extracted target-table compilation passed. Windows build, PHI listening, GUI, CPU and shutdown remain unverified. Resources excluded.

## v0.16.4 - Vinyl dust accent (2026-11-28)

- Use the existing HOST SYNC LED green (#55C96B) for the VINYL DUST knob ring/indicator and disc dust marks. No DSP or other GUI changes.

## v0.16.3 - Vinyl colour build fix (2026-11-28)

- Replace three invalid constexpr juce::Colour declarations with ordinary const values, resolving MSVC C2131. All accent values and drawing behaviour are unchanged. Restore Windows CRLF batch line endings.
- Static source and archive checks passed; Windows compilation and PHI verification pending. Resources excluded.

## v0.16.2 — Vinyl header colour relationships (2026-11-28)

- Changed the VINYL header so SKIP-related status text, retrace bar and retrace disc arc use a lilac accent, while the playback position lines continue to follow the current Simulant theme accent.
- Changed the rotating scratch marker to match the SCRATCH knob accent and changed the dust markers to a dedicated DUST accent.
- Assigned matching knob ring/indicator colours to the VINYL DUST, SCRATCH and SKIP controls so the header display and the related controls read as one linked visual system.
- Preserved all VINYL DSP, retrace behaviour, modulation targets and all unrelated modules.

## v0.16.1 - Stronger vinyl retrace and live header (2026-11-28)

- SKIP now replays a sustained section of the preceding revolution, with 10 ms seam fades and full replacement within the window from 25% upward. The 100% locked groove is unchanged.
- Add a read-only contextual VINYL display in the existing header gap beside the logo (314 x 43 design pixels), driven by a packed atomic audio-thread snapshot. Show groove position, retrace window, replay amount, buffering and lock status, and dust/scratch markers during unlocked playback. Leave other modules and TapeStopper graphics unchanged.
- Standalone strict C++17 regression: 96 retrace/display checks, 64 control comparisons, 144 profile comparisons, 504 extremes, 2048 automation blocks, 12 dust timing checks, 24 lock/release checks, 24 RPM change checks, 80000 exact default sample pairs, at 44.1/48/96/192 kHz. Sanitizer run timed out; Windows compilation and PHI visual/listening/CPU/shutdown testing pending. No parameter/schema changes. Resources excluded.

## v0.16.0 — Advanced Vinyl: surface wear and locked grooves (2026-11-28)

- SKIP 0–99% progressively extends the crossfaded previous-revolution retrace; 100% displays Lock and freezes a one-revolution segment in the existing preallocated ring once sufficient history exists. 10 ms loop seam overlap, 20 ms engage/release fades, RPM-scaled playback and warp. Lower to 99% or less to release; reset invalidates captured audio. No audio-thread buffer copies or allocations. Captured audio is not saved, and the existing finite host tail report is unchanged.
- Add angular dust contact tails, a textured scratch scrape, denser bounded stochastic crackle and signal-dependent worn-groove mistracking. Keep surface controls independent and the factory-default sound unchanged. Preserve the sixteen-dial layout, parameter IDs/ranges, 184 targets and state schema 14; no changes to other engines, routing, sequencers or shared GUI.
- Standalone C++17 regression passed 64 control comparisons, 144 profile comparisons, 504 extreme cases, 2,048 automation blocks, 12 dust timing checks, 24 mono/stereo locked/release/reset/dry checks and 24 RPM-change continuity checks at 44.1/48/96/192 kHz. 80,000 default stereo sample pairs matched v0.15.0 exactly. Reduced general and full dedicated lock ASan/UBSan passed. Windows build, PHI operation, listening and measured CPU remain unverified. Resources excluded.

## v0.15.0 — Advanced Vinyl: record and cartridge profiles (2026-11-28)

- Seven independently selectable record classes and six cartridge/stylus profiles; RPM stays manual. Profiles alter bandwidth, bass roll-off, groove saturation, tracing susceptibility, surface response, warp, stereo bass fold and leakage. Strengthen upper-range DRIVE, STYLUS, GROOVE and WEAR and extend warp depth. Surface artefacts remain independently controlled. Existing SKIP is a short retrace, not a locked groove.
- Sixteen full-size dials in two rows of eight; RECORD and CART are saved, automatable, MIDI-learnable and modulation targets 183–184. Existing 182 target IDs are unchanged. Schema 14 replaces the unreleased schema 13. No other engines, shared interface, routing or sequencer behaviour changed.
- Strict standalone C++17 tests: 64 control comparisons, 144 pairwise profile comparisons, 504 extreme record/cartridge/speed combinations (256 samples each), 2,048 randomized automation blocks, 12 angular dust onset checks, mono, silence and exact dry sample at 44.1/48/96/192 kHz. Reduced ASan/UBSan passed at 44.1/192 kHz. No measured hardware emulation, oversampling or host listening verification; Windows build, PHI GUI/automation, actual CPU and shutdown remain unverified. Resources excluded.

## v0.14.4 — Sequencer colour lock fine positioning (2026-11-28)

- Move the HSL padlock exactly 2 px right to x=885, retaining y=11 and 14 x 14 px dimensions. No other GUI or DSP changes. Windows/PHI visual verification pending.

## v0.14.3 — Sequencer colour lock position (2026-11-28)

- Move the HSL padlock 8 px left (x=883, y=11, 14 x 14 px), inside the sequencer panel, and trim the invisible LUM heading help area so it cannot intercept the lock. Preserve the drawn label, knobs, lock rendering and behaviour, DSP and state schema. Static geometry and archive comparisons passed; exact Dusk reference unavailable and Windows/PHI visuals and click testing pending.

## v0.14.2 — Shared interface features and shutdown hardening (2026-11-28)

- Processor-owned instance zoom, explicit global default menu item, compact 75 px minimum width. Separate HSL default and colour lock; DAW state retains actual colour and lock. Add processor-side waveform/user MIDI actions, dynamic file list, retained selections and existing MIDI overlay. Decode editor-owned software-backed artwork; dismiss popups and release choosers/images explicitly. No DSP or parameter schema changes. Standalone shared CC-index and colour-lock transition tests and static archive/source comparisons passed. Windows build, host MIDI/state and PHI process termination require verification.

## v0.14.1 — Tape control audibility (2026-11-28)

- Expand the outer response of HYST and BIAS with bounded, progressively stronger magnetic memory, coercivity, knee, asymmetry and recording treble changes. Increase upper-range GAP loss; avoid further narrowing already severely bandwidth-limited tape. Add a smooth finite-track azimuth treble-loss approximation in mono and stereo, retaining the original signed stereo delay. CAL is unchanged except for its interaction with the revised magnetic model. No parameter ranges, defaults, GUI layout, sequencer IDs or schema changes.
- Standalone strict C++17 checks: factory-default sample-exact comparison to v0.14.0, positive/negative endpoint response, gain-matched HYST residual, exact dry blend, biased silence and 2,048 randomized automation blocks across 44.1/48/96/192 kHz. Reduced ASan/UBSan run with 256 randomized blocks passed. At 48 kHz, default Studio/Studio/Auto with 6 dB DRIVE and a 0.22 peak sine: maximum HYST changes 220 Hz RMS by -7.19 dB relative to default, positive BIAS changes 6 kHz RMS by -9.72 dB, GAP by -17.00 dB and AZIMUTH by -9.57 dB. These are selected numerical responses, not a perceptual or host-level validation. Windows build, PHI audio and CPU remain unverified. Resources excluded.

## v0.14.0 — Advanced Tape: magnetic and head refinement (2026-11-28)

- Automatically use 2× oversampling around the magnetic nonlinear stage at host rates up to 96 kHz; run natively at higher rates. Original 63-tap minimum-phase polyphase FIR, fixed storage, no allocations or fixed host latency compensation. Frequency-dependent wet phase shift remains; oversampling reduces but does not eliminate aliasing.
- Model two coercive grain populations; under/over-bias changes coercive width, knee, offset and record treble. Replace broad head bump with a bounded topology-preserving resonator whose centre follows tape speed and Q follows machine; use two-pole gap-loss approximation. These remain original audio-domain models, not calibrated hardware or ultrasonic bias simulation.
- Same sixteen controls, 182 target IDs, schema 13, routing, GUI and both sequencers. All other DSP unchanged. Existing module sleep and exact dry blend preserved.
- Standalone strict C++17 regression passed 64 control comparisons, 336 distinct profile/speed comparisons, 36 exact Auto/manual matches, 2,016 extreme combinations, 4,096 automation blocks, mono/dry blend/biased silence/deterministic reset at 44.1/48/96/192 kHz. Reduced ASan/UBSan passed 32 control comparisons, 168 profile pairs, 18 Auto matches, 1,008 extreme combinations and 256 automation blocks at 44.1/192 kHz. A 0.227-times-host-rate sine with 24 dB DRIVE, Custom/Studio, zero HYST/GAP/BUMP, showed ~58.6 dB less folded third-harmonic spur relative to the fundamental versus the same DSP with oversampling disabled at 44.1/48/96 kHz. Native equality at 192 kHz. Linear resampler DC unity and five frequency checks within 0.2 dB up to 0.45 times host rate. This is a targeted numerical result, not proof of universal alias reduction or listening quality. Windows VST3 build, PHI listening and CPU remain unverified. Resources excluded.

## v0.13.0 — Advanced Tape: machine and media profiles (2026-11-28)

- Separate nine original machine profiles from seven independently selectable magnetic formulations, including cassette Types I–IV. Auto speed follows machine nominal speed; seven manual choices cover 0.47–30 ips. Machine profiles directly alter head bandwidth, bass rolloff, head bump, recording emphasis, leakage and sensitivity; media changes magnetic sensitivity, coercivity, remanence, knee shape and treble retention. Custom is a low-colour starting profile, Tape Loop is a tonal profile (looping remains in PLAYBACK).
- Add ±6 dB CAL reference level and revised nominal-reference magnetic gain compensation; not automatic loudness matching. Smooth coefficients on model/parameter changes, no audio-thread allocations or fixed lookahead. Preserve local blend endpoints and module sleep. No oversampling yet.
- Two rows of eight full-size knobs, existing reset, automation and MIDI Learn workflow. Append machine and calibration targets 181–182 without renumbering original 180 targets; state schema 13 intentionally rejects earlier development presets. All other DSP, routing and dropdown logic unchanged.
- Strict standalone C++17 tests passed 64 control-impact and 336 distinct profile/speed comparisons, 36 exact Auto/manual matches, 2,016 machine/formula/speed extreme combinations and 4,096 automation stress blocks at 44.1/48/96/192 kHz. Dry blend, mono, fresh biased silence and deterministic reset passed. Reduced ASan/UBSan passed at 44.1/192 kHz. Source mapping and geometry checks passed; Windows JUCE/VST3 build, PHI UI/automation, actual listening and CPU remain unverified. Resources excluded.

## v0.12.0 — Foundation refinement (2026-11-28)

- Snapshot the shared sequencer's enabled target assignments and depths once per audio block, with first enabled duplicate assignment taking precedence as before. Use constant-time target lookup instead of repeated slot scans; clear removed target animations and clear the display on host bypass or release. Keep 32 steps, 16 slots, all 180 target IDs and the modulation arithmetic unchanged.
- Sanitize host input before history or DSP and bound module outputs to the existing final safety range of ±64 (approximately +36 dBFS). Reject NaN and infinity. Use exact dry/wet endpoints in module fades, routing transitions, global MIX and internal power bypass; this avoids cancellation error at fully dry or fully wet endpoints. This safety bound is not a musical limiter. Preserve existing internal-bypass history processing and TapeStopper idle recording.
- Validate the packed routing-order decimal string strictly; missing, malformed or invalid permutations restore the factory order. No new parameters, no schema bump (12), no layout change, no algorithm changes, no changes to the standard dropdown handler or TapeStopper.
- Strict standalone C++17 regression: 10,000 assignment snapshots / 1.8 million lookup comparisons, 10,000 routing round trips, malformed-input checks, 100,000 blend tests and 536,230 randomized serial-chain samples with twelve standalone engines, mono/stereo and 44.1/48/96/192 kHz. Reduced ASan/UBSan run passed 1,000 snapshots/round trips, 100,000 blend tests and 69,064 chain samples. The harness does not instantiate the JUCE processor, editor or TapeStopper; Windows build, host-state XML, real CPU performance, audible quality, GUI, bypass and shutdown remain to be tested in PHI.
- Update the foundation roadmap and in-host regression checklist. Resources excluded.

## v0.11.0 — Serial routing (2026-11-28)

- Implement ROUTING with thirteen numbered effect slots, EARLIER/LATER and RESET ORDER. Dim inactive effects without removing them from the chain. All thirteen effects, including TAPESTOP and PLAYBACK, can be moved. Preserve the factory order, module selector layout, dropdown scrolling, all existing DSP and both sequencers.
- Publish a validated complete permutation in a lock-free 64-bit atomic. Process preallocated scratch chunks in the selected order; preserve TapeStopper block offsets and its idle input history at the chosen position. Fade the wet chain towards gated input for 20 ms, switch order at zero wet gain, and fade back for 20 ms. Keep existing histories and tails. Global mix, output, bypass and gate positions unchanged. Serial routing only; no new automation or modulation parameters, no duplicated engines or extra fixed latency.
- Save routing order in presets and host state (schema 12). Invalid order falls back to the factory order. Reset affects order only. Notify the host of non-parameter state changes.
- Strict standalone C++17 tests passed 169 moves, 10,000 shuffled permutations, 8,266,328 transition samples, and eight sample-exact factory-order traversal comparisons and eight order-dependent comparisons using the twelve standalone DSP engines at 44.1/48/96/192 kHz in mono/stereo. TapeStopper and the actual JUCE processor/editor and serialization were not exercised by this harness. Windows build, PHI routing, gate/transport timing, preset restore, audio switching, CPU and shutdown remain unverified. Resources excluded.

## v0.10.2 — Standard dropdown wheel stepping (2026-11-28)

- Replace the separate WAVEFORM and USER wheel implementation and the default DIRECTION ComboBox with the existing shared SteppedComboBox. Preserve its 100 ms same-direction repeat guard and immediate direction reversal; correct stepping from an unselected placeholder. Keep the actual action selection and restore USER by filename without invoking its callback. Use an explicit ComboBox pointer array.
- Update AGENTS.md to standardize dropdown scrolling and require musically usable extreme effect settings. No DSP, parameter, or resource changes. Actual Windows/PHI mouse-wheel testing is pending.

## v0.10.1 — Waveform wheel navigation and expanded Space/Echo (2026-11-28)

- Use one adjacent-item wheel implementation for WAVEFORM and USER. Retain the last choice after clearing the action selection, allow the same item to be applied again, and preserve USER navigation by filename when refreshing the file list. No change to waveform generation or sequence format.
- Strengthen SPACE: 70% default local blend, 1.6x wet output scaling, two input diffusion stages per channel, independent resonant spring-like path, 15–300% size, 0.1–24 s decay, stronger damping, up to 12 ms modulation and more progressive sample-rate/quantisation degradation. Extend filter and modulation-rate ranges.
- Strengthen ECHO: 70% default local blend, less attenuation of multi-head sums, feedback knob 0–100% mapped to 0–0.97, stronger record saturation, up to 24 ms wow and 5 ms flutter (limited for short delays), more pronounced AGE and filtering on the first and later repeats. Extend filter ranges.
- Raise the conservative host-tail report to 270 s; offline renders may be longer. Keep IDs, targets, schema, routing, global MIX and every other DSP engine unchanged. Changed ranges affect normalized automation mapping.
- Strict C++17 tests: 112 endpoint control comparisons, 1,024 randomized extreme-setting blocks, mono/dry-blend/reset checks at 44.1/48/96/192 kHz. Reduced ASan/UBSan run: 56 comparisons and 128 stress blocks at 44.1/192 kHz passed; full sanitizer run timed out. Windows build, PHI wheel routing, listening and CPU remain unverified.

## v0.10.0 — Space, Echo and independent Playback (2026-11-28)

- Expand selector panel to fourteen positions (two columns, seven rows, 19 px buttons; unchanged font and width). Separate PLAYBACK from TAPESTOP and give it independent power using the existing creative parameter ID. Add ROUTING selector without power or active controls. Preserve TapeStopper controls, DSP and both sequencers.
- Add SPACE modulated feedback-delay-network ambience, spring-like all-pass dispersion and grain coloration; ECHO one to three heads, time/spacing, feedback, saturation, modulation, filtering, stereo cross-feedback. Fourteen full-size knobs each, 28 modulation targets appended (153–180), schema 11. Fixed processing order ends with Space then Echo. All earlier algorithms unchanged. Preallocated buffers, constant-time reset, fade and sleep. Report conservative maximum 90-second host tail; offline rendering may include that tail.
- Strict C++17 standalone tests: 112 control-impact comparisons, 2,048 stress blocks and mono, dry-blend, reset and impulse-tail checks at 44.1/48/96/192 kHz. Reduced ASan/UBSan run passed (256 blocks plus control checks). Windows JUCE/VST3, PHI listening/visuals, automation, CPU and shutdown unverified.

## v0.9.0 — Creative Transport foundation and Tone layout (2026-11-27)

- Arrange TONE exactly as requested: B FREQ, M FREQ, M WIDTH, T FREQ, LO CUT, HI CUT, DRIVE / BASS, MID, PRESENCE, TREBLE, WIDTH, OUTPUT, BLEND. DSP, parameter IDs and target ordering unchanged.
- Add CREATIVE below CHARACTER in TRANSPORT, independent amber power LED and eight full-size controls. Nine buffered playback modes: Variable, Half, Quarter, Reverse, Scratch, Stretch, Freeze, Stutter and Loop. Creative follows TapeStopper and precedes Tape. Retain original TapeStopper processing, graph and both sequencers.
- Eight modulation targets (145–152) and nine saved automatable parameters including Creative power; schema 10. Preallocate five seconds per channel in prepare, crossfade module power and sleep when off. No additional audio-thread allocation. Causal granular approximation with dry priming; held audio is not serialized. Host-synchronised slicing and improved stretching deferred.
- Strict standalone C++17 build, 36 mode/dry comparisons, 32 control-impact comparisons, 1,024 stress blocks and held-capture, mono and silence tests passed at 44.1/48/96/192 kHz; same test harness ASan/UBSan passed. Windows JUCE build, PHI layout, audio quality, automation, CPU and shutdown unverified.

## v0.8.0 — Digital, Tone and Dynamics foundations (2026-11-27)

- Add three independent engines with fourteen full-size controls each: DIGITAL sample/bit reduction, dither, jitter, filtering, reconstruction, quantiser bias, bit errors and sample repeats; TONE frequency cuts, bass/mid/treble bands, presence, saturation and width; DYNAMICS soft-knee compression, peak/RMS detector, sidechain filter, stereo link, punch, warmth, makeup and sample-peak ceiling. Each has local OUTPUT/BLEND.
- Append 42 automatable, MIDI Learn and modulation targets (103–144), schema 9. Process Digital, Tone and Dynamics after Noise, with independent power fades and sleep. No audio-thread allocations added; earlier engine headers and Transport unchanged. Both sequencers retained.
- Strict C++17 standalone compilation and 168 control comparisons, 6,144 extreme/random automation blocks, dry and mono checks passed at 44.1/48/96/192 kHz. Short ASan/UBSan run passed 768 stress blocks and all control comparisons. Windows JUCE compilation, in-host sound, GUI, automation, CPU and shutdown remain unverified.
- Inspected inherited 75% zoom limits: derived from current design dimensions in Template v0.1.7 and Simulant v0.1.0 onwards. No obsolete fixed minimum height found; zoom code unchanged. Actual PHI zoom testing remains required.

## v0.7.0 — Motion, Wear and Noise foundations (2026-11-27)

- Implement three independent engines, each with fourteen full-size knobs. MOTION: cyclic and random moving-head delays, stereo phase variation and chorus. WEAR: stochastic dropouts, coating/age-related bandwidth loss, transient damage and defects. NOISE: hiss, hum, buzz, static, crackle, rumble, tone, input following and stereo noise width.
- Add 42 saved, automatable, MIDI Learn and sequencer parameters (targets 61–102); schema 8 replaces obsolete development states. Preserve the 32-step/16-target modulation sequencer and the 64-step Transport sequencer. Process Motion, Wear and Noise after VHS, with local output/blend, individual fades and inactive-engine sleep. Motion delay memory allocated in prepare; no audio-thread allocations added. Existing engine headers and Transport sources unchanged.
- Standalone C++17 strict-warning tests passed 168 control comparisons and 6,144 stress blocks across four sample rates, plus mono, dry blend and nonfinite controls. Shortened ASan/UBSan stress run passed 768 blocks; full sanitizer run timed out. Windows JUCE build, listening, visual/automation tests, CPU and host shutdown unverified.

## v0.6.0 — Initial VHS engine (2026-11-27)

- Implement VHS with fourteen full-size controls: MODE, SPEED, DRIVE, BANDWIDTH, TRACKING, SWITCH, JITTER, HISS, DROPOUT, COMP, FIELD, WIDTH, OUTPUT and BLEND.
- Add original Linear/Hi-Fi profiles, SP/LP/EP character, 50/59.94 Hz field timing, periodic head-switching and tracking effects, variable short playback delay, filtered hiss and stochastic dropouts. Independent local blend and module fade; preallocated delay history, no realtime allocations and sleeps when disabled after fade.
- Append fourteen host-automatable, MIDI Learn and modulation targets (47–60); retain both sequencers and previous target IDs. Schema 7 replaces earlier unreleased states. VHS follows Vinyl on the wet path. Existing Tape, Vinyl and Transport DSP unchanged.
- Standalone C++17 strict-warning and sanitizer checks passed: 56 control differences, 2,048 stress blocks, eight field-rate timing tests, dry blend, silence, mono, history reset and nonfinite control handling. Windows build, DAW sound/GUI, automation, CPU and shutdown not verified. Detailed deck calibration, RF/AFM modelling and oversampling remain expansion work.

## v0.5.0 — Initial Vinyl engine (2026-11-27)

- Add VINYL with fourteen full-size knobs: RPM, DRIVE, STYLUS, GROOVE, WARP, DUST, SCRATCH, CRACKLE, RUMBLE, WEAR, SKIP, WIDTH, OUTPUT and BLEND.
- Three rotational speeds; angle-locked dust/scratches, independent crackle, turntable rumble, groove/stylus coloration, cyclic warp and a short previous-revolution retrace. Independent wet blend and module fade; preallocated audio history and no processing when disabled after fade.
- Append fourteen automation/MIDI Learn/modulation destinations, maintaining existing target IDs and the 32-step/16-slot and 64-step sequencers. Schema 6 replaces obsolete development states. Vinyl follows Tape on the wet path; existing Tape and Transport DSP unchanged.
- Standalone C++17 and sanitizer tests passed, including control impact, rotation periods, dry blend, silence, mono and extreme automation. Windows compilation, GUI, listening, automation, measured CPU and host shutdown remain unverified. Advanced record models, locked grooves and oversampling remain planned.

## v0.4.0 — Initial Tape engine (2026-11-27)

- Implement TAPE with 14 full-size controls, three magnetic profiles and four nominal recording speeds, nonlinear saturation, bias and coercive magnetic memory, head bump/gap response, stereo head misalignment and crosstalk, recording/playback shelves, dynamic treble emphasis/de-emphasis, local output and blend.
- Append 14 shared modulation targets and host parameters, preserving all existing target IDs and 32-step/16-slot configuration. Schema 5 replaces the previous unreleased schema.
- Add MIDI Learn, reset gestures, tooltip ownership and unit-aware readouts via the existing dial system. Tape follows Transport on the wet path and sleeps after the module-power fade. Keep all Transport source, artwork handling and both sequencer editors unchanged.
- Initial standalone DSP tests only; Windows VST3 compilation, in-host audio quality/automation, CPU and shutdown pending. Oversampling and further machine calibration remain planned.

## v0.3.11 - Play sequencer grid boundary (2026-11-27)

- Move the actual Play sequencer component boundary down to the grid, leaving its heading and blank strip non-interactive. Use a normal cursor by default and a hand only on step cells. Preserve the original step positions, colours and drag behaviour.

## v0.3.10 — Play sequencer hit area (2026-11-27)

- Restrict mouse interaction and the pointing-hand cursor to the visible Play sequencer step cells. Empty space, the heading and gaps between cells no longer intercept clicks. Step geometry, painting gestures and DSP remain unchanged.

## v0.3.9 — Play sequencer step styling (2026-11-27)

- Restyled the 64-step Play sequencer cells so the OFF state matches the standard button-off look with a dark fill and grey border.
- Restyled the ON state to match the standard highlighted button look, but with a blue accent border and a darker blue fill instead of the usual yellow accent.
- Preserved the brighter four-step grouping, active-step highlight, range dimming, sequencing behaviour and all Transport DSP.

# Changelog

## v0.3.8 — Immediate directional triggering (2026-11-27)

- Trigger UP and DOWN from mouse-down rather than mouse-up, using the existing directional retrigger callbacks. Power LEDs, MIDI Learn, parameter definitions and DSP remain unchanged.

## v0.3.7 — Transport gate handoff and SYNC alignment (2026-11-27)

- Remove unused freeClock local and obsolete off-screen Play sequencer controls. Retain MIDI Learn on the relocated SYNC control.
- Centre the visible green SYNC LED and label as a group beneath RATE.
- Prevent stale manual Play latches from reactivating when the running Play sequencer relinquishes control. Fresh manual presses and parameter release/re-engage remain supported; no parameter writes from the audio callback. Restore handoff policy on preset and host-state load; omit suppressed latches from saved copies of state.
- Allow the turnaround cell to be repainted on drag reversal (the previous duplicate-cell guard blocked this).
- No parameter schema changes or changes to tape character, transition curves or shared modulation sequencing.

## v0.3.6 — Transport sequencer controls and cursor polish (2026-11-27)

- Changed the PLAY mode LED so Momentary shows an unlit "M" and Toggle shows a lit amber "T".
- Moved Play sequencer RESET beneath the SEQ button and added a top-panel green SYNC LED/label combo beneath the RATE control.
- Set the UP and DOWN power LEDs to use a pointing-hand cursor, kept the main Play button on a normal arrow cursor, and kept the PLAY mode LED on a pointing-hand cursor.
- Increased the visual contrast of each four-step group in the 64-step Play sequencer.
- Fixed Play sequencer reverse-drag editing so the turnaround step is also repainted when direction reverses, preventing the last step from being left behind.
- Hid the old lower-panel sequencer SYNC and RESET hit areas and kept the bottom panel focused on the 64-step grid.


## v0.3.5 — Transport LED refinements (2026-11-27)

- Add active glows to the SEQ, settings and four graph enable LEDs; match settings LED size to SYNC.
- Replace PLAY mode text button with an independent amber M/T LED in the upper-left corner of Play, preserving its parameter and MIDI Learn.
- Retain Character layout, module selector widths, DSP and parameter schema.

## v0.3.4 — Transport layout and compact zoom (2026-11-27)

- Move SEQ below UP, PLAY mode below SEQ and CHARACTER below DOWN.
- Move RATE, START, END and OFFSET into full-size upper-right rotary controls; retain independent sync/free rate values, automation, MIDI Learn, reset gestures and the lower Play grid with SYNC and RESET.
- Restore all envelope time and pitch points to factory defaults on graph reset; keep curve reset behaviour unchanged.
- Show three settings beneath Play without hiding graph controls; hide settings when switching to SEQ or CHARACTER.
- Tighten logo hit area to visible artwork and use a compact 104 px minimum-width zoom menu with 12 px font and 19 px rows at 100%.
- No DSP or parameter schema changes.

## v0.3.3 — Play loop range and directional retriggers (2026-11-27)

- Replace LEN with inclusive START and END (1–64); retain OFFSET as phase rotation (0–63) inside the selected range. Dim steps outside the range and use standard gold active SYNC styling.
- Replace the separate RETRIG with independent automatable UP and DOWN retrigger actions, retaining separate embedded enable LEDs and original transition processing.
- Replace graph reset text button with a clockwise reset-arrow icon to the left of the cog, move CHARACTER into the former reset-button slot, and hide the cog on SEQ and CHARACTER.
- Increment development state schema to 4 because Transport parameters changed. Preserve the shared modulation sequencer, graph rendering and character processing.

## v0.3.2 — Transport controls and Play sequencer editing (2026-11-27)

- Remove the C4458 warning by renaming the local heading font variable.
- Move MUTE AT to the Character page using the same full-size knob, heading, percentage value and reset behaviour as its other controls; BLEND remains last.
- Reduce the SYNC LED and add the shared green active glow, retain its position, centre DOWN/UP values, and align the speed bar, graph and graph selector widths. Use the standard grey border/grid in every graph view and match curve LED diameters to the SEQ LED.
- Move SEQ beneath DOWN with the same dimensions. Replace SETUP with a compact settings cog aligned at the right of the speed label row; retain access between the Character knob rows.
- Provide per-control Play sequencer help in the shared information strip. Reverse the drag direction within a row to alternate painting and erasing; fill crossed steps on fast drags and reset the direction reference when switching rows.
- No changes to audio processing, parameters, artwork or shared modulation sequencer.

## v0.3.1 — Transport presentation (2026-11-27)

- Preserve the selected module in the live processor across editor recreation.
- Align Character knob geometry, headings and value fields to MIX/OUT; retain label drag targets.
- Use green LED labels for Setup and SYNC, remove the light speed backing, use shared label colour, and move SYNC under the speed bar.
- Embed the independent Play sequencer LED inside SEQ; restyle the four graph selector buttons with embedded LEDs and original text/LED colours.
- Include the previously supplied full-speed mute parameter identifier compilation fix. No DSP or parameter schema changes.

## v0.3.0 — TapeStopper integration (2026-11-27)

- Port the original TapeStopper playback DSP, timing bar, envelope editor and 64-step Play sequencer into TRANSPORT. Preserve original speed-bar and envelope graphics, with uniform scaling to fit the existing panel.
- Add provisional Character, Setup and Play Seq contextual views, using shared rotary styling and dark controls. Preserve original trigger modes, retrigger, curves, envelope, trace, mute and local blend.
- Integrate the original 145 transport parameters (including two display controls) into shared state with unique IDs; add eight rotary modulation targets and MIDI Learn for ordinary controls. Retain the existing 32-step/16-target modulation sequencer.
- Preallocate scratch and original tape/character buffers; route the input/effect/output gate before/after processing appropriately, retain global MIX and local blend, and fade module power. Inactive Transport records history only. State schema 3 rejects obsolete unreleased states; no standalone preset import.
- Standalone engine harness with a lightweight JUCE API substitute passed at 44.1, 48, 96 and 192 kHz. Windows JUCE build, host audio, UI, CPU and shutdown unverified.

## v0.2.1 — Module button and LED layout (2026-11-27)

- Reduced the module power LED size and moved each LED inside its matching module selector button, aligned to the left in the Transform-style combined layout.
- Narrowed the left module-selector panel and widened the contextual right-hand control panel to reclaim space for future controls.
- Added a left text inset for module selector buttons so captions remain visually centred within the reduced-width combined button layout.
- Module power states, automation, MIDI Learn behaviour, DSP path, THEME artwork behaviour and sequencer functionality remain unchanged.

## v0.2.0 — Module framework (2026-11-27)

- Add twelve contextual module selectors and independent amber power LEDs, with saved/automatable power parameters and MIDI Learn. All default off.
- Remove all placeholder distortion processing, filter reservations and the obsolete Dist modulation target. Retain the shared 32-step/16-slot sequencer and gate, MIX/OUT, presets, zoom, MIDI Learn, artwork and theme.
- Keep a transparent wet path until engines are integrated. Randomise currently adjusts output trim only.
- Advance preset/host-state schema to 2, with no migration of unreleased foundation states. Sequence file format unchanged.
- Source-level checks only; Windows JUCE build, host testing and GUI validation pending. Next stage: TapeStopper.

## v0.1.3 — Symmetric THEME colour bar fade (2026-11-27)

- Fade the main colour bar linearly from transparent at 0% to opaque at 50%, then back to transparent at 100%. Panel background blending, DSP and sequencer behaviour unchanged.
- Update AGENTS.md and README.md to reflect the revised shared artwork rule.

## v0.1.2 — THEME colour bar opacity (2026-11-27)

- Fade the main colour bar linearly from transparent at 0% THEME to opaque at 50%, then hold full opacity through 100%. Background blending, DSP and sequencer behaviour unchanged.
- Clarify the shared artwork rule in AGENTS.md. Source-level validation passed; Windows build and host visuals remain unverified.

## v0.1.1 — artwork foundation (2026-11-27)

- Embed placeholder `logo.png` and optional `background.jpg`; retain the logo zoom menu and safe fallback.
- Use the bipolar THEME control with 50% charcoal default and independent clipping of a shared background across both surrounds.
- Document initial placeholder provisioning and protect artwork in all subsequent updates. DSP and sequencer controls unchanged. Windows build and host visual verification pending.

## v0.1.0 — Foundation (2026-11-27)

- Forked Template v0.1.7 with independent Simulant identity, `sim1` VST3 code, `com.sl23.simulant` bundle ID and schema 1.
- Renamed internal classes, namespace, source filenames, preset and sequence XML tags, extensions and drag prefix.
- Preserved inherited DSP, parameter layout, sequencer, MIDI Learn, GUI geometry and interactions.
- Added project roadmap and build/validation documentation. No media or TapeStopper DSP added yet.
- Source package excludes Resources. Windows compilation, host behaviour, sound, CPU and shutdown remain unverified.
