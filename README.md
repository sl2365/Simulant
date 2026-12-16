# Simulant

<div align="center">

[![Release](https://img.shields.io/github/v/release/sl2365/Simulant?style=for-the-badge-square&logo=github&logoColor=white&color=orange)](https://github.com/sl2365/Simulant/releases/latest/download/Simulant.rar)
[![Release Date](https://img.shields.io/github/release-date/sl2365/Simulant?style=for-the-badge-square&logo=github&logoColor=white&color=yellow)](https://github.com/sl2365/Simulant/releases)
[![Latest Asset Downloads](https://img.shields.io/github/downloads/sl2365/Simulant/latest/Simulant.rar?style=for-the-badge-square&logo=github&logoColor=white&label=downloads-latest&displayAssetName=false&color=blue)](https://github.com/sl2365/Simulant/releases/latest)
[![Total Downloads](https://img.shields.io/github/downloads/sl2365/Simulant/total?style=for-the-badge-square&logo=github&logoColor=white&label=downloads-total&color=blue)](https://github.com/sl2365/Simulant/releases)

</div>

![Simulant](Resources/Simulant1.jpg)

![Simulant](Resources/Simulant2.jpg)

# Introduction

**Simulant** is a Windows x64 VST3 analogue-media simulation and creative playback effect by Dead Channel Audio. It combines thirteen independently switchable audio effects, including tape, vinyl, VHS, media degradation and TapeStopper, with flexible serial routing and a 32-step modulation sequencer.

Credits: Many thanks to Artvera for the logo and background graphics.

## Requirements

- Windows x64
- A 64-bit VST3 host
- A writable VST3 folder for portable data, if supported

## Usage

### Quick navigation

| Getting started | Effect reference | Operation and settings |
|---|---|---|
| [Installation](#installation) | [Tape](#tape--magnetic-recording-and-playback) | [Routing](#routing) |
| [Quick start](#quick-start) | [Vinyl](#vinyl--record-playback) | [Sequencer and Gate](#sequencer-and-gate) |
| [Effect overview](#effect-overview) | [VHS](#vhs--videotape-playback) | [MIDI Learn](#midi-learn) |
| [Signal flow](#signal-flow) | [Motion, Wear and Noise](#motion-wear-and-noise) | [Interface](#interface) |
| [Build](#build) | [Digital, Tone and Dynamics](#digital-tone-and-dynamics) | [Portable data](#portable-data) |
| [Testing](#testing) | [Playback](#playback--creative-playback), [TapeStopper](#tapestop--tapestopper) | [Contextual header displays](#contextual-header-displays) |
| | [Space and Echo](#space-and-echo) | |

### Installation

1. Download `Simulant.rar` using the Release badge above.
2. Extract `Simulant.vst3` into a VST3 folder scanned by your host.
3. Rescan plugins if required and load Simulant as an audio effect.
4. Keep `Simulant_Data` beside the installed plugin when moving or backing it up.

### Quick start

1. Load Simulant. All thirteen audio modules are initially off.
2. Select a module and enable its amber LED. Selecting its panel alone does not enable processing.
3. Set global MIX to 100% and disable other modules to audition the selected effect. Adjust its local BLEND and GAIN where available.
4. Choose a profile or mode and adjust the controls. Hover over a control or heading for its description.
5. Enable additional modules and use ROUTING to arrange their processing order.
6. Open SEQ and drag eligible parameter headings to target slots for rhythmic modulation. TAPESTOP also has its own independent 64-step Play sequencer.
7. Adjust global MIX and OUT, then save a preset.


### Effect overview

| Module | Purpose |
|---|---|
| TAPESTOP | Independent stop/start pitch, filter and volume envelopes; 64-step Play sequencer |
| PLAYBACK | Variable speed, reverse, scratch, stretch, freeze, stutter and looping |
| TAPE | Nine machine profiles and seven magnetic formulations |
| VINYL | Record and cartridge coloration, rotational artefacts and locked grooves |
| VHS | Five videotape formats, four deck profiles and Linear/Hi-Fi audio |
| MOTION | Wow, flutter, drift, flux and chorus |
| WEAR | Dropouts, oxide loss, ageing and physical damage |
| NOISE | Electrical, surface and mechanical noise |
| DIGITAL | Quantisation, sampling degradation and creative digital errors |
| TONE | EQ, bandwidth shaping, speaker coloration and stereo width |
| DYNAMICS | Compression, transient shaping and sample-peak ceiling |
| SPACE | Modulated reverberation, spring-like colour and grain degradation |
| ECHO | Multi-head tape-style delay, six creative profiles and SMEAR |
| ROUTING | Reorder the thirteen serial effects; not an audio effect itself |

### Signal flow

The following diagram shows the factory module order. ROUTING can rearrange the entire effect chain; the shared gate and master controls retain their positions.

```mermaid
flowchart TD
    A[Audio input] --> B[TAPESTOP] --> C[PLAYBACK] --> D[TAPE] --> E[VINYL] --> F[VHS]
    F --> G[MOTION] --> H[WEAR] --> I[NOISE] --> J[DIGITAL] --> K[TONE] --> L[DYNAMICS]
    L --> M[SPACE] --> N[ECHO] --> O[Master MIX / OUT] --> P[Audio output]
    A -. Dry path .-> O
```

The diagram omits the selectable gate positions for clarity. Disabled modules remain in the chain order; TAPESTOP continues recording its local input history while disabled.

### Interface

- **Logo:** click the visible logo artwork to open the Template-sized GUI Zoom menu, headed by the current percentage, and choose a zoom from 75% to 300%, in 25% increments. The window can also be resized using its corner. The current zoom is saved in the DAW instance, not an effect preset. Choose Set as Default to set the zoom for new instances.
- **Modules:** choose TAPE, VINYL, VHS, MOTION, WEAR, NOISE, DIGITAL, TONE, DYNAMICS, SPACE, ECHO, PLAYBACK, TAPESTOP or ROUTING to display its contextual panel. The separate amber LED switches that module on or off without changing the selected panel. The selected module is retained when the host recreates this live plugin instance’s editor. All thirteen effect power states default to off, are saved in presets and support host automation and MIDI Learn. TAPESTOP contains TapeStopper and PLAYBACK contains creative buffered playback, TAPE contains the magnetic tape engine, VINYL contains the record simulation engine, VHS contains the videotape engine, and MOTION, WEAR and NOISE provide shared mechanical and noise effects; DIGITAL, TONE and DYNAMICS provide degradation, EQ and compression; SPACE and ECHO provide ambience and tape-style delay. ROUTING has no power LED; it edits the serial signal chain.
- **MIX / OUT:** blend the dry and processed signals (-100% dry, 0% balanced, 100% wet) and adjust output level. The Mix Lock preserves the Mix setting when loading presets.
- **THEME:** 0% artwork, 50% centre gradient, 100% right gradient. Both surrounds use the same continuous gradient and remain independently clipped. The colour bar fades in/out with THEME; its colour and the target depth dials use the selected right gradient top.
- **Theme Editor (gear):** the Template floating 590 × 420 editor with live component swatches, colour picker, Copy/Paste, individual/all resets, Set as Default, Load, Save, Save As and overwrite confirmation. Component names and RGB captions use bold 12.5 px text, with 26 px swatch rows and centred swatches. The palette uses the same 40 role keys as Template, with Simulant factory accents. Defaults use `Settings/Theme.xml`; shared `.xml` files are listed recursively under `Themes`, with folders as submenus (user-data fallback if portable Settings is unwritable). Load selects a listed theme; Save confirms and writes the associated file, or opens Save As when no file is associated. Save As chooses a new destination and confirms replacement if it exists. Rename any existing Simulant `.theme` files to `.xml` to list them; the XML contents and role keys are unchanged. The floating editor scales with GUI zoom. Click the original hex preview to type or paste six RGB hex digits, optionally prefixed with #. Valid colours apply immediately. Palette edits survive closing the GUI, but are independent of DAW state, sound presets and HUE/SAT/LUM. HSL retains automation and reset/lock behaviour but is not MIDI-learnable.
- **Power:** enable or bypass processing.
- **Parameter resets:** middle-click an applicable knob or slider to restore its factory Init value; left-double-click restores the current saved preset value (Init if unavailable). This includes sequencer target depths and colour knobs. THEME is a GUI-only control and both gestures restore its 50% default.
- **Preset browser:** browse folders, favourites, save, copy/paste, and step through presets. SAVE and SAVE AS ask for confirmation before replacing an existing preset. Choose Overwrite to replace it or Cancel (Escape) to leave it unchanged. New preset files save without confirmation. Right-click a preset in the list (including Favourites) and choose Delete to move it to the Recycle Bin after confirmation. Cancel or Escape leaves the preset unchanged. Deleting the loaded preset keeps the current sound but clears its file association.
- **Randomise:** currently randomises a safe non-positive output trim without changing module power, the sequencer or MIX.
- **SEQ:** show or hide the sequencer without changing its zoom or settings.

With default settings the mono/stereo audio path is transparent for normal finite audio signals. MIX/OUT and the existing sequencer gate remain operational. TAPESTOP must be enabled to process TapeStopper, TAPE must be enabled to process magnetic tape, VINYL must be enabled to process record playback, VHS must be enabled to process videotape audio; MOTION, WEAR, NOISE, DIGITAL, TONE and DYNAMICS, SPACE, ECHO and PLAYBACK must be enabled independently to process their effects.

### Tape — magnetic recording and playback

Select TAPE and switch on its amber LED. Set the global MIX to 100% to audition the tape engine directly; the local BLEND provides independent dry/wet mixing. All sixteen controls use the shared knob gestures, host automation, MIDI Learn and modulation-sequencer label dragging.

| Control | Function |
|---|---|
| MACHINE | Studio, Vintage, Mastering, Consumer, Cassette, 4-Track, Microcassette, Tape Loop or Custom. Changes the underlying head/electronic response, native speed, bandwidth, bass rolloff, stereo leakage and recording emphasis independently of FORMULA. |
| FORMULA | Vintage, Studio, High Out, Ferric (Type I), Chrome (Type II), FeCr (Type III), Metal (Type IV). Changes magnetic sensitivity, coercivity, memory, saturation knee and treble response. |
| SPEED | Auto follows the selected machine's nominal speed. Manual choices: 0.47, 0.94, 1.875, 3.75, 7.5, 15 or 30 ips. Alters head response, not playback pitch or duration. |
| CAL | ±6 dB recording reference calibration; adjusts the nominal input level around -12 dBFS, with reference matching at the magnetic stage. |
| DRIVE | 0–24 dB of recording gain into the magnetic model. Compensation approximately matches the nominal reference sample before head and EQ coloration; not automatic loudness matching. |
| BIAS | Under/over-bias changes the saturation knee, asymmetry, coercivity and record treble response; outer settings progressively exaggerate the effect. |
| HYST | Amount of rate-independent magnetic memory across two coercive grain populations, with stronger creative response above 25%. |
| REC EQ | High-frequency shelving before recording, ±12 dB. |
| BUMP | Additional low-frequency head resonance above the machine's inherent bump; centre follows speed and resonance width follows the machine. |
| GAP | Additional two-stage high-frequency gap loss above the machine's inherent bandwidth limit, with progressively stronger loss above 25%. |
| AZIMUTH | Signed head misalignment in microseconds (us); progressively attenuates treble on mono and stereo tracks and delays one stereo channel. |
| X-TALK | Additional cross-channel leakage above the machine's inherent leakage. X-TALK does not affect mono input. |
| PLAY EQ | High-frequency shelving after playback, ±12 dB. |
| NR | Level-dependent treble pre-emphasis and complementary de-emphasis, inspired by noise-reduction companding. |
| GAIN | Local wet output trim, ±18 dB. |
| BLEND | Local tape mix; 0% is dry, 100% is processed. |

Machine and formulation are independent; selecting one does not change the other controls. For typical starting combinations use Studio/Studio/Auto, Mastering/High Out/Auto, Cassette/Ferric/Auto, Cassette/Metal/Auto, or Microcassette/Ferric/Auto. Custom is a wide-band, low-colour starting profile for manual tuning, not yet a full machine designer. Tape Loop is a coloration profile; actual looping is in PLAYBACK. Separate MOTION, WEAR, NOISE and ECHO modules provide their respective artefacts.

These are original class-level head, electronics and magnetic-response approximations, not measurements of named decks or calibrated Dolby/dbx codecs. The local mix and 20 ms power fade preserve the dry path; tape sleeps after its fade. Use ROUTING to change the module's position. Automatic 2× minimum-phase FIR oversampling surrounds the magnetic nonlinear stage at host rates up to 96 kHz; at higher rates it runs natively. The head and EQ filters remain at host rate. The causal oversampling filters introduce frequency-dependent phase shift, not a fixed compensated delay; intermediate BLEND settings may colour the sound through phase interaction. Compare at matched listening level; the nominal reference compensation is not a loudness normalizer, and high-drive settings can still alias. A full custom media designer and further quality options remain future work.

### Vinyl — record playback

Select VINYL and enable its amber LED. For independent auditioning, disable all other modules and set global MIX to 100%. VINYL has sixteen full-size knobs; use the usual reset gestures, MIDI Learn, automation and modulation-sequencer label dragging.

| Control | Function |
|---|---|
| RECORD | LP, 7-inch, 12-inch, Shellac, Picture, Flexi or Dubplate profile. |
| CART | Conical, Elliptical, Line Contact, Microline, Ceramic or DJ profile. |
| RPM | Select 33⅓, 45 or 78 rpm using amber radio LEDs; sets rotational timing and tracking response independently of RECORD. |
| DRIVE | Pressing and groove saturation. |
| STYLUS | Tracking coloration and treble loss. |
| GROOVE | Inner-groove high-frequency tracing distortion. |
| WARP | Periodic speed variation from record deformation. |
| DUST | Repeating small impulses at fixed record angles, with increasing contact roughness. |
| SCRATCH | Repeating larger surface scratch at a fixed angle, with a longer textured scrape at high settings. |
| CRACKLE | Independent stochastic fine surface impulses; greater density at higher settings. |
| RUMBLE | Low-frequency motor/turntable vibration. |
| WEAR | Worn-groove treble loss and signal-dependent transient mistracking. |
| SKIP | 0–99%: progressively longer previous-revolution replay, reaching full replacement within the retrace window at 25%. 100% (Lock): continuously repeat one captured revolution. |
| WIDTH | Stereo width, 0–200%; mono input remains mono. |
| GAIN | Local processed output level. |
| BLEND | Local dry/wet balance. |

With VINYL selected, the header beside the logo shows a live record position, the planned retrace window, active replay percentage, buffer/lock status and enabled dust/scratch markers. The display follows actual engine state and is read-only. Other audio modules have their own contextual header displays. Allow one revolution of input before testing retrace.

The seven record and six cartridge profiles change bandwidth, groove headroom, tracing response, surface susceptibility and stereo leakage directly. These are original class-level approximations rather than measured pressings or cartridges. Surface noise remains independently adjustable; selecting Shellac alone does not inject dust or crackle. Dust and scratches follow the virtual rotation rather than independent random timers. The engine maintains a preallocated history of up to 1.85 seconds per channel, and stops processing when disabled after its module fade. Re-enabling resets record phase and invalidates old audio history. SKIP at 100% displays Lock and captures one revolution once enough history has accumulated (plus a 10 ms seam overlap). The loop continues without incoming audio until SKIP is lowered, the module resets, or the instance stops processing. Lower SKIP to 99% or less to release it with a short fade. RPM changes alter locked-loop playback rate and pitch; WARP also affects loop timing. The stored parameter is the Lock setting, not the captured audio, which is transient. The host still receives the existing finite maximum tail report, so an offline render may truncate an indefinitely repeating groove. Nonlinear processing currently runs at the host sample rate without oversampling. Compare at matched loudness.

### VHS — videotape playback

Select VHS and enable its amber LED. For independent auditioning, disable all other modules and set global MIX to 100%. Use the same knob reset gestures, MIDI Learn, host automation and modulation-sequencer label dragging as in TAPE and VINYL. MODE, SPEED and FIELD use mutually exclusive amber radio LEDs; click an option to select it. Their headings remain draggable sequencer targets, and their LED groups support MIDI Learn and sequencer animation.

| Control | Function |
|---|---|
| FORMAT | VHS, S-VHS, VHS-C, Video8 or Hi8 character; changes bandwidth, bass loss, broad midrange contour, saturation, compression, mechanical susceptibility, noise and stereo separation. |
| DECK | Home, Studio, Portable or Worn playback character, independent of FORMAT. |
| MODE | Linear or Hi-Fi audio character; changes bandwidth, saturation, compression and stereo separation. |
| SPEED | SP, LP or EP recording speed; changes bandwidth and instability susceptibility, not pitch or duration. |
| DRIVE | Recording/playback saturation. |
| BAND | Amount of available playback high-frequency bandwidth. Lower values darken the recording. |
| TRACKING | Field-synchronous level instability and tracking noise. |
| SWITCH | Head-switching buzz and discontinuities, stronger in Hi-Fi mode. |
| JITTER | Variable short playback delay and stereo time-base instability. |
| HISS | Filtered background noise. |
| DROPOUT | Intermittent signal loss and recovery. |
| COMP | Level-dependent compression. |
| FIELD | 50 Hz or 59.94 Hz field timing; affects tracking, switching and jitter when those controls are active. |
| WIDTH | Stereo separation, 0–200%; 0% is mono at full local blend. |
| GAIN | Local processed output trim, ±18 dB. |
| BLEND | Local dry/wet balance. |

FORMAT and DECK have independent, more pronounced tonal and electronic signatures at ordinary settings; they do not require raised noise or damage controls. VHS/Home retains the original neutral profile. The format and deck profiles are original audio-domain approximations, not measured hardware or AFM carrier encoder/decoder models. All combinations are allowed for creative use; some do not represent real recording configurations (for example, Video8 with linear VHS audio). Format and deck do not automatically change MODE or SPEED. The SP/LP/EP settings are nominal character profiles, not video-format-specific tape speed conversions. The 50/59.94 Hz field clock drives repeated disturbances. JITTER uses a causal, modulated short delay without fixed lookahead. The module preallocates its delay history, resets its state on fresh enable and sleeps after the 20 ms module fade. Higher DRIVE, COMP, BAND reduction, SWITCH, JITTER, HISS and DROPOUT settings extend the creative range. More detailed RF mistracking, oversampling and noise-reduction circuits remain expansion possibilities. Compare at matched loudness.

### MOTION, WEAR and NOISE

MOTION, WEAR and NOISE each use sixteen knobs and support automation, MIDI Learn, reset gestures and modulation target dragging. Switch on their independent LEDs; set global MIX to 100% and disable other modules to audition one engine in isolation. Each has local GAIN and BLEND controls. All three sleep after their module-power fade when disabled.

**MOTION:** PROFILE selects Neutral, Reel, Cassette, Turntable, VHS or Worn mechanical motion characteristics without moving other knobs. SCR FLUT adds fast contact-related pitch vibration (not noise). WOW/W RATE and FLUTTER/F RATE set the depth and frequency of cyclic timing variation. DRIFT/D RATE and FLUX/X RATE control slower and faster random motion. STEREO increases channel differences, SHAPE morphs the periodic waveform from sine to triangle, and CHORUS/C RATE mix a second moving head with adjustable rate. Motion uses causal, interpolated delays; the delay is part of the effect, not fixed host latency. Set all four motion depths, SCR FLUT and CHORUS to zero for no timing effect.

**WEAR:** PROFILE selects Neutral, Oxide, Creased, Splice, Aged or Worn damage characteristics without moving the other controls. CLUSTER introduces groups of up to four recurring dropouts with brief gaps; at zero, events remain independent. RATE, DEPTH, LENGTH and RECOVER control randomly occurring dropouts. OXIDE introduces irregular high-frequency loss; AGE reduces bandwidth. DAMAGE distorts transients, SENS adjusts its sensitivity, SCRAPE adds signal-dependent rough noise, FLAKE adds intermittent impulses, SPREAD varies dropout/oxide correlation between channels, and TONE filters the scrape and flake noise. RATE is the underlying event rate, not a tempo clock; profile and clustering can change the effective event density.

**NOISE:** PROFILE selects Neutral, Tape, Vinyl, CRT, Radio or Machine noise character without moving other controls. It changes the effective noise bandwidth, hiss spectrum and relative component response. INTERF adds a pulsing electronic carrier with a profile-dependent pitch. HISS, HUM, BUZZ, STATIC, CRACKLE and RUMBLE add independent noise components; FREQ adjusts the mains fundamental (40–70 Hz), TONE filters the generated noise, FOLLOW changes noise from constant to input-envelope dependent, and ATTACK/RELEASE set the follower time constants. WIDTH changes the noise stereo image only. With FOLLOW at zero, enabled noise can continue on silence. Set all noise amounts to zero for no added noise. Controls such as FREQ and follower timing require their related effects to be active to hear a change.

The factory signal order begins TAPESTOP → PLAYBACK → TAPE → VINYL → VHS → MOTION → WEAR → NOISE. Use ROUTING to change this order. The shared gate and global MIX/OUT remain in their existing positions.

### DIGITAL, TONE and DYNAMICS

Enable each module independently. DIGITAL, TONE and DYNAMICS use sixteen full-size knobs. Each provides local GAIN and BLEND, shared automation, MIDI Learn and sequencer label dragging.

#### DIGITAL

| Control | Function |
|---|---|
| PROFILE | Choose Neutral, Sampler, Arcade, Voice, Converter or Codec. Profiles scale the effective sampling clock, aliasing, reconstruction hold and bandwidth; Voice and Codec include companding. |
| BITS | Set the quantiser resolution. |
| RATE | Set the nominal sample-and-hold sampling frequency. |
| COMPAND | Redistribute quantisation steps toward quiet signals using a matched compressor and expander around the quantiser. Try 3–8 BITS to hear the difference clearly. |
| DITHER | Add triangular dither before quantisation. |
| JITTER | Randomise the sampling intervals. |
| ALIAS | Blend anti-alias filtering toward unfiltered sampling. |
| HOLD | Blend interpolated reconstruction toward hard sample-and-hold. |
| DRIVE | Apply soft input saturation before sampling. |
| BIAS | Shift the quantiser thresholds asymmetrically. |
| ERROR | Introduce occasional bit flips in the quantised samples. |
| GLITCH | Introduce intermittent repeated held samples. |
| TONE | Low-pass filter the reconstructed signal. |
| SPREAD | Decouple stereo sampling clocks. |
| GAIN | Trim the locally processed signal. |
| BLEND | Mix the local dry and processed signal. |

#### TONE

The TONE controls are arranged in four visual groups: PROFILE/TILT, four EQ columns, LO CUT/HI CUT, and DRIVE/WIDTH. All groups retain the common seven-column knob grid; BLEND/GAIN remains in its own panel.

PROFILE adds a separate frequency response after the existing EQ and speaker drive. Neutral leaves the original response unchanged. Speaker gives a rounded speaker-like response, Radio emphasises midrange, Cassette gives mild bandwidth loss and low-mid colour, Telephone strongly restricts bandwidth, and Horn emphasises upper mids with reduced bass. TILT changes the overall spectral balance around 1 kHz independently of the chosen profile. Negative values darken and positive values brighten; zero is neutral.

| Control | Function |
|---|---|
| PROFILE | Select Neutral, Speaker, Radio, Cassette, Telephone or Horn. |
| TILT | Adjust broad spectral tilt from −12 to +12 dB, with opposite half-gain changes at low and high frequencies. |
| LOW CUT | Set the high-pass cutoff frequency. |
| HIGH CUT | Set the low-pass cutoff frequency. |
| B FREQ | Set the bass shelf transition frequency. |
| BASS | Boost or cut low frequencies. |
| M FREQ | Set the centre of the midrange band. |
| MID | Boost or cut the midrange band. |
| M WIDTH | Set the midrange bandwidth in octaves. |
| T FREQ | Set the treble shelf transition frequency. |
| TREBLE | Boost or cut high frequencies. |
| PRESENCE | Boost or cut the upper-mid presence band. |
| DRIVE | Apply soft speaker-style saturation. |
| WIDTH | Adjust the stereo side level. |
| GAIN | Trim the locally processed signal. |
| BLEND | Mix the local dry and processed signal. |

#### DYNAMICS

| Control | Function |
|---|---|
| PROFILE | Choose Neutral, VCA, Optical, FET, Vari-Mu or Tape compressor response. |
| THRESH | Set the compression threshold. |
| RATIO | Set the compression ratio. |
| KNEE | Set the soft-knee width. |
| ATTACK | Set the compressor attack time. |
| RELEASE | Set the compressor release time. |
| ADAPT | Extend recovery after sustained gain reduction while retaining faster recovery from short peaks. |
| DETECT | Blend peak detection toward RMS-like detection. |
| SC FREQ | Set the detector high-pass cutoff. |
| LINK | Blend independent detection toward linked stereo compression. |
| PUNCH | Enhance or soften attack transients. |
| WARM | Add soft tape-style saturation after compression. |
| CEILING | Limit instantaneous wet signal peaks to this ceiling. |
| MAKEUP | Restore gain after compression before limiting. |
| GAIN | Trim the locally processed signal after limiting. |
| BLEND | Mix the local dry and processed signal. |

DIGITAL uses causal sampling and interpolation, not a fixed-latency resampler; clock rates are capped at the host sample rate. TONE uses compact first-order frequency bands, not a calibrated parametric EQ. DYNAMICS uses a soft-knee compressor, transient shaping and a sample-peak ceiling (not a true-peak or lookahead limiter). Some controls require related effects to be audible; stereo controls require stereo input. The DIGITAL profiles are creative converter approximations, not measured hardware or actual compressed audio codecs. Neutral with COMPAND at zero retains the original digital processing. TONE profiles are creative cascaded filter responses, not measured speaker impulse responses or standardised recording EQ curves. Neutral with TILT at zero retains the original EQ processing. Multiple EQ boosts can exceed unity; use GAIN to compensate. DYNAMICS profiles vary effective attack, release, ratio, knee, detector balance and threshold; these are creative response approximations rather than circuit models. Neutral with ADAPT at zero retains the original compression. Increase ADAPT for more sustained recovery and lower values for faster recovery. CEILING acts before GAIN, so positive output gain can exceed the selected ceiling.

When DYNAMICS is selected and enabled, the header shows three seconds of scrolling peak envelopes: grey is the module input, green is its output (including local BLEND and GAIN), amber is the maximum combined compressor/sample-peak limiter reduction per time slice, and red is the current internal ceiling. The legend is arranged vertically to the left of the full-height waveform. The numeric GR value reports the latest slice. The ceiling is before output trim and blend, not a limit on the displayed output. Waveform amplitudes use a compressed visual scale with +6 dBFS at the boundary; the GR trace spans 0–24 dB. The display stops collecting when hidden or internally bypassed.

### Playback — creative playback

PLAYBACK uses the common seven-column effect grid. The top row contains MODE, GRAIN, LENGTH, SYNC, QUANTISE and the DIRECTION group (spanning the final two cells). The bottom row contains POSITION, SPEED, PITCH, FADE, SCATTER, SPREAD and stacked CAPTURE/RETRIG buttons. Local BLEND and GAIN remain in their separate panel.

Select PLAYBACK and enable its independent amber LED. TAPESTOP does not need to be enabled; leave it off when auditioning PLAYBACK alone. The existing Play, UP/DOWN, Character and 64-step Play sequencer remain in TAPESTOP; PLAYBACK defaults off. The two engines run in series when both are active. Switching pages does not switch the effect off.

| Control | Function |
|---|---|
| MODE | Variable, Half, Quarter, Reverse, Scratch, Stretch, Freeze, Stutter or Loop. |
| SPEED | Signed playback ratio for Variable, Scratch and Stretch (-200% to +200%). Half, Quarter and Reverse use fixed ratios. |
| PITCH | Stretch-only pitch transposition, independently of SPEED, from −12 to +12 semitones. |
| SYNC | Green LED: off uses LENGTH in milliseconds; on uses the saved DIVISION setting (host tempo). The two saved settings share one visible knob labelled LENGTH. |
| LENGTH | Free captured window duration, or history range for Scratch/Stretch, 50–2000 ms. |
| DIVISION | Synced capture duration: eleven note divisions from 1/32 through 1/1 (including triplet and dotted choices). |
| POSITION | Position within recent history for Scratch/Stretch or a captured window for Freeze/Stutter/Loop. |
| GRAIN | Grain length, 10–250 ms; also sets the repeated fragment length for Stutter and the grain size for Freeze. |
| FADE | Grain overlap shape and loop seam crossfade duration. |
| QUANTISE | Off, 1/16, 1/8, 1/4, 1/2 or 1/1; schedules manual actions to the next host beat-grid boundary. Independent of SYNC. |
| DIRECTION | Forward, Reverse or Ping-Pong for Stutter and Loop. Ping-Pong reverses at both ends; a full round trip takes two fragment lengths. |
| SCATTER | Random grain source-position variation, 0–100%, bounded by available history. |
| SPREAD | Stereo grain read-position separation, 0–100%; bounded to a quarter grain length or 20 ms per channel. |
| CAPTURE | Record fresh audio starting at the trigger point. Input passes while the new window fills; the old capture is replaced. |
| RETRIG | Restart an already captured fragment/window without recording new audio. No action until a capture exists. |
| GAIN | Local output gain. |
| BLEND | Local dry/wet balance. |

Variable, Half, Quarter and Reverse use overlapping rolling grains. Scratch scrubs recent audio using POSITION and SPEED. Stretch advances the grain source at SPEED while reading the grains at the independent PITCH ratio. This is a causal rolling-buffer effect, not offline time stretching or a sample-accurate tempo slicer. Freeze uses overlapping grains from a captured window, Stutter repeats a short fragment, and Loop repeats the full selected window. The held modes initially capture after enough input history is available; use CAPTURE to record a fresh window, or RETRIG to restart the current capture. On initial enable the dry signal passes while the required history fills. Actual buffering time depends on LENGTH, POSITION and GRAIN. The engine preallocates nine seconds of history per channel (the rolling FREE history remains five seconds); variable delay is part of the sound, not compensated fixed plugin latency. SYNC uses the host tempo even if the shared sequencer is off, with a 120 BPM fallback if unavailable. PLAYBACK offers eleven note divisions, from 1/32 and 1/16T through 1/1. The synced window is bounded to 50–4000 ms. In Loop, a pre-roll seam crossfade preserves the selected repeat period once sufficient history has been captured. Stutter and Freeze still use GRAIN for the shorter repeated fragment. Changing tempo or capture length after capture may require recapturing to obtain a longer window. SYNC matches duration to tempo, not the phase of the host beat grid. QUANTISE independently schedules manual CAPTURE and RETRIG on the next selected beat-grid boundary when valid playing host PPQ and tempo are available; with Off, stopped transport or missing timing information, actions run immediately. Manual capture and retrigger use a short 5 ms output transition. Multiple queued clicks of the same action coalesce; if both actions are pending, capture takes priority. Quantised actions follow the host beat grid at audio-block processing resolution, with an in-block sample offset. Captured audio is not saved in presets and playback requires the host to continue calling the audio processor. All fifteen saved parameters support host automation, MIDI Learn and shared modulation-sequencer assignment; rotary reset gestures and the power LED retain their existing behaviour. Inactive controls are dimmed but remain editable for preparing another mode. SPEED is active in Variable, Scratch and Stretch; PITCH only in Stretch; LENGTH/DIVISION, SYNC and POSITION in Scratch, Stretch, Freeze, Stutter and Loop; GRAIN in every mode except Loop. QUANTISE applies to Freeze/Stutter/Loop, DIRECTION to Stutter/Loop, and SCATTER/SPREAD to granular modes (Variable through Freeze). SPREAD requires stereo. SYNC and the four new settings can be selected in the sequencer target list. CAPTURE/RETRIG are momentary editor actions, not stored or automatable parameters. Automatic initial capture is unchanged.

### Tapestop — TapeStopper

Enable TAPESTOP and set global MIX to 100% when auditioning the local effect. Local BLEND remains independent. STOP is red; START is green. Left-drag the timing bar for STOP and right-drag for START. The green SYNC LED selects note divisions when on or seconds when off. The embedded direction LEDs independently enable transitions; clicking a direction retriggers it, and disabling its LED skips that transition.

The three envelope tabs are PITCH (cyan/blue), FILTER (orange/brown) and VOLUME (purple). Each has an independent enable LED and two curves. Square handles represent STOP (left mouse button); round handles represent START (right mouse button). Both use the same travel axis: STOP runs left to right, START right to left. The endpoints are fixed at normal playback and stopped playback. Each direction has nine internal points by default; points can still be removed and restored.

- Drag a point in either axis with its direction's mouse button.
- Double-click empty graph space with the appropriate button to add a point (up to nine). Alt-click a point to remove it. Double-click an existing point to reset its incoming segment bend.
- Shift-drag a segment vertically with the appropriate direction button to adjust its curvature. The reset icon restores both curves in the selected tab.
- PITCH ranges from +200% at the top through 100% and 0% to -100% at the bottom. Negative values reverse recorded audio; zero holds the read head. Acceleration above 100% is possible only while enough lag behind the live write head exists. Reverse is limited by valid recorded history; the oldest boundary follows the rolling buffer. The red trace shows actual bounded read-head speed on the PITCH envelope only, when trace visibility is enabled. It is not a filter or volume trace. The separate global Envelope has been removed.
- FILTER and VOLUME use the full graph from no attenuation at the top to maximum attenuation at the bottom. Their contextual amount controls beneath PLAY scale their effects. They work independently of PITCH. MUTE AT (default 100%) mutes according to transition travel. Lower it to mute earlier in the transition. FULL SPEED MUTE is intended for send use.
- The four compact controls beneath PLAY default to DRIVE, MUTE AT, BLEND and the contextual PITCH AMT / FLTR AMT / VOL AMT on the right. The CHAR 1 / CHAR 2 toggle switches the first three slots between DRIVE / MUTE AT / BLEND and WOW / FLUTTER / FLUX without hiding the graph, changing any parameter values or moving the amount knob. Amount rotary colours match the envelope LEDs; headings use the standard grey or assigned sequencer colour. PITCH AMT defaults to 100%; 0% uses normal playback speed, 50% halves deviations from normal speed, and 100% applies the full signed-speed curve. Independent FLUX can still vary playback speed. Both banks remain active in the DSP regardless of visibility. The bank choice is editor-only and defaults to CHAR 1 on editor creation. The quick controls are hidden and the bank toggle dimmed while SETUP or SEQ occupies that space; the selected bank is retained on returning. The settings cog retains FULL SPEED MUTE, NORMAL/REVERSED and trace visibility.
- The independent 64-step Play sequencer retains RATE, BEGIN, END, OFFSET, SYNC, RESET and its enable LED. BEGIN and END set the inclusive step range. OFFSET rotates phase. Drag steps to paint them; reverse direction in the same row without releasing the mouse to switch between painting and erasing. The sequencer runs while the host transport is running; the shared modulation sequencer is independent. When the Play sequencer relinquishes control, an old manual latch does not resume automatically.

Assigned `::` parameter headings across the interface use the current sequencer HUE/SAT/LUM colour. Unassigned headings are grey. TAPESTOP amount knobs retain their own envelope-coloured rotary indicators.

The 30-second tape history and 30-ms character buffer are preallocated. The off module still records its input history. No extra fixed latency is introduced. Envelope parameters are saved with the current preset/host state, and the original eight TAPESTOP modulation targets remain unchanged, with PITCH AMT appended as target 208. Earlier development states are not migrated.

### SPACE and ECHO

Enable either module independently. Local BLEND defaults to 70% for both; global MIX remains independent. Set global MIX to 100% to audition the full module blend. Both provide full-size controls, local output and wet/dry blend, MIDI Learn, host automation, shared modulation targets and standard reset gestures. Both sleep after the module power fade; re-enabling starts a fresh tail. All delay memory is allocated during preparation. Hosts receive a conservative 270-second maximum tail report, which may extend offline rendering in hosts that honor it even when both modules are off.

#### SPACE

SPACE shows a calculated acoustic response in the header, not a measured impulse response. SPRING uses a red indicator.

| Control | Function |
|---|---|
| PROFILE | Select Neutral, Room, Hall, Plate, Spring or Digital reflection and decay character. |
| EARLY | Blend short stereo reflections following PRE with the reverberant tail. |
| PRE | Delay the reverb onset. |
| SIZE | Scale the virtual reflection paths. |
| DECAY | Set the approximate reverberation decay time. |
| DIFFUSE | Mix feedback between reflection paths for a denser tail. |
| DAMP | Absorb high frequencies within the feedback network. |
| LO CUT | Remove low frequencies from the wet input. |
| HI CUT | Limit the wet output bandwidth. |
| MOD | Modulate reflection timing to soften static resonances. |
| M RATE | Set reflection modulation frequency. |
| SPRING | Blend a dispersive all-pass network for spring-like coloration. |
| GRAIN | Add coarse sample-and-hold and quantisation to the wet tail. |
| WIDTH | Adjust reverberation stereo separation. |
| GAIN | Trim the locally processed signal. |
| BLEND | Mix the dry signal and reverberation. |

A four-line modulated feedback delay network with two input diffusion stages per channel, stronger wet output and independent resonant spring-like coloration. Profiles vary effective path size, decay, diffusion, damping, spring/grain character and stereo width; they are creative approximations, not measured impulse responses. Neutral with EARLY at zero retains the original processing. EARLY adds a short three-tap reflection set per channel, with a bounded blend into the existing tail. SIZE spans 15–300%, DECAY spans 0.1–24 seconds, and M RATE spans 0.1–12 Hz. MOD ranges from gentle motion to deep pitch sweeps (up to 12 ms, limited by reflection delay). GRAIN progressively reduces the wet sample rate and quantisation resolution (approximately 450 Hz and 1/8 amplitude increments at maximum). SPRING is not a physical spring model. DECAY is approximate and affected by other settings.

#### ECHO

| Control | Function |
|---|---|
| TIME / DIVISION | Set the longest playback head delay in milliseconds or musical note lengths. Green SYNC LED selects the timing mode. |
| PROFILE | Select the regeneration character. |
| SMEAR | Soften the wet repeats. |
| HEADS | Choose one, two or three playback heads using amber radio LEDs. |
| SPACING | Set the spacing of additional playback heads. |
| FEEDBACK | Return the longest playback head to the recording path. |
| DRIVE | Saturate the recording and feedback path. |
| WOW | Add slow delay-time instability. |
| FLUTTER | Add rapid delay-time instability. |
| AGE | Increase feedback high-frequency loss and nonlinear wear. |
| LO CUT | Remove low frequencies from repeated audio. |
| HI CUT | Limit the bandwidth of playback heads. |
| CROSS | Cross the stereo feedback paths for alternating repeats. |
| WIDTH | Adjust echo stereo separation. |
| GAIN | Trim the locally processed signal. |
| BLEND | Mix the input and echo signal. |

TIME is free-running 1–1000 ms with SYNC off. SYNC on selects nine musical note lengths, with a 1–4000 ms limit and 120 BPM fallback if host tempo is unavailable. Both settings are saved independently. HEADS selects one to three taps, with SPACING affecting the additional heads. Feedback returns from the longest head, with 100% on the knob corresponding to a bounded 0.97 maximum feedback gain. DRIVE increases recording gain into saturation; WOW and FLUTTER extend to 24 ms and 5 ms respectively, scaled down for short delays. AGE and both cuts also colour the first repeat. Short times and modulation give comb/flange-like effects; through-zero flanging is outside this implementation.

### ROUTING

Factory order: TAPESTOP → PLAYBACK → TAPE → VINYL → VHS → MOTION → WEAR → NOISE → DIGITAL → TONE → DYNAMICS → SPACE → ECHO.

Select a numbered effect in ROUTING, then use EARLIER or LATER to move it one position towards the input or output. Read the chain left to right across the top row, then left to right across the bottom row. Dimmed effects are off but remain in the order. Use the independent amber module LEDs to turn effects on or off. RESET ORDER restores the factory order without changing any effect settings. Order is saved in plugin presets and host state; it is not an automatable parameter or modulation target. The two sequencers, global MIX/OUT and the Input/Effect/Output gate positions are unchanged.

Routing changes fade towards the gated input over approximately 20 ms, apply the new order, then fade back over approximately 20 ms. Existing engine histories and tails are retained, so stored audio may briefly reflect the previous order. Disabled TapeStopper still records its local input history as before. The chain is serial only; parallel processing and feedback routing are not implemented. No extra fixed latency is introduced.

### Sequencer and Gate

The complete sequencer supports:

- 32 steps and 16 drag-and-drop target slots, with individual enable and depth.
- Host Sync or MIDI triggering; alphabetically listed Bounce, Loop, Once, Played, Random and Reverse directions. Once plays the selected range on MIDI note-on and then stops modulation and releases the gate.
- Unipolar +, Bipolar and Unipolar - movement; Start/End, linked range, Attack, Release, Depth and Offset.
- Generated waveforms, saved user sequences, colour adjustments and animated controls. Scroll WAVEFORM or USER to step through adjacent shapes or saved sequences. All dropdowns use the shared stepped wheel handler. The current choice remains selected; choose another item before reapplying the previous choice.
- Off, Short, Long and Rest gate states, independent gate lengths, nudging and randomisation.
- Gate routing: choose Input, Effect, Output or Off directly using the four amber radio options (no header). HOST SYNC (orange), ANIMATE and BIPOLAR/UNIPOLAR use 8 px LEDs, while ON remains green and 10 px. The 46 px SEQ button contains a separate 8 px green LED sharing the ON parameter; click the text to expand/collapse, or the LED to enable/disable.

Scroll over a step to move its visible bar up or down in every polarity mode. Hover or adjust a step to see its number and value alongside the normal help. Hold Shift before dragging or scrolling a rotary, step or target depth for one-fifth movement; choices remain discrete. DEPTH and OFFSET are small bipolar knobs with 0% at centre. Negative DEPTH contracts towards neutral; positive DEPTH expands each step towards full magnitude, without rewriting the pattern. Returning DEPTH to 0% restores the original shape (with OFFSET at 0%).

Drag an eligible parameter label to a target slot to assign it. User sequences use the `.simulantseq` extension; presets use `.simulantpreset`. Preset and host-state schema 29 replaces the earlier unreleased schemas; old development presets/states are rejected rather than migrated. Standalone sequence files store steps and gate settings, not target IDs, and retain their format.

### Portable data

The running plugin creates its data directory beside its VST3 file or bundle. The name is derived from the compiled product name: `Simulant_Data`. Settings, Presets, Sequences and Themes are separate subfolders.

```text
Simulant_Data/
├── Settings/
│   ├── Theme.xml
│   ├── ZoomDefault.txt
│   └── SequencerColour.xml
├── Presets/
│   └── *.simulantpreset
├── Sequences/
│   └── *.simulantseq
└── Themes/
    └── *.xml
```

MIDI mappings are stored in individual DAW instances, not in this folder. The build does not create the data directory or install the plugin. Back up the data folder with the plugin.

### MIDI Learn

MIDI Learn and existing assignments remain available when the plug-in’s own Power switch is off, as long as the host delivers MIDI CC messages. Native host bypass is separate; CCs are also captured in the bypass callback when the host invokes it. A host that suspends processing or stops forwarding MIDI while bypassed cannot be controlled by the plug-in.

Click the MIDI socket beside Random, left-click an outlined parameter, then move a hardware MIDI CC control. The CC badge appears at the bottom centre of its outline. Right-click an outlined parameter to clear its assignment. Click the MIDI icon again to leave Learn mode. Mappings remain active with the editor closed and are stored only in each plugin instance’s DAW project state, not in effect presets or global settings. New instances and earlier states without a map start unassigned; old global MidiLearn.ini mappings are not imported. The header SEQ and expanded ON LEDs share one mapping with separate outlines. The cursor is a hand only inside supported target outlines. The host must deliver MIDI CC messages to the plug-in.


For the shared 32-step sequencer, enable SEQ and MIDI Learn, then click the outlined STEPS arrow pair or GATE arrow pair and move a hardware control transmitting absolute MIDI CC values (0–127). Each pair has its own CC assignment. Every increase of one CC unit rotates right by one cell; every decrease of one rotates left by one cell. Larger changes rotate by the exact signed difference, wrapping across all 32 cells, even when intermediate messages arrive between updates. STEPS rotates values only; GATE rotates gate states only. Learning establishes the starting position without rotating the pattern; restored mappings use the first received value as their starting position. Mappings work with the editor closed while the host forwards MIDI. Right-click either outlined pair to clear it. Other MIDI controls remain unchanged. Relative encoder modes are not supported for these nudges; configure the controller or host to send absolute CC values.

### Shared interface controls

- GUI Zoom: choose a percentage or resize the window. Only **Set as Default** changes the global `Settings/ZoomDefault.txt` preference. Host state restores each instance’s zoom independently of effect presets.
- Sequencer colour lock: the padlock beside LUM saves and locks the current HSL as the default in `Settings/SequencerColour.xml`. Yellow overrides preset colours, grey allows them. Changing HSL away from the default unlocks; returning to it relocks. A manually unlocked matching colour stays unlocked until it is changed. DAW state saves the actual colour and lock state.
- MIDI Learn: WAVEFORM and USER can be assigned just like other dropdowns. CC values select items across the available list; USER uses the current file list and safely ignores an empty list. Sequence actions run on the message thread even with the editor closed.

### Contextual header displays

All thirteen audio modules have a read-only header. TAPE, VHS, WEAR and NOISE show three seconds of measured module input/output peaks plus a third trace: TAPE shows peak absolute input/output difference (including gain, blend, timing and tone changes; not a distortion-only measurement); VHS and WEAR show the actual internal dropout-depth component before local blend; NOISE shows the generated noise contribution after gain, blend and module fade. The latest detail peak is displayed in dBFS or percent. Capture is limited to the visible active module; displays clear on bypass, module changes and host inactivity. MOTION shows nominal wow/flutter shape and drift/flux depth; DIGITAL shows an illustrative reference sine and quantised sampling/hold settings, not input audio. TONE shows the calculated linear wet EQ response (excluding saturation, output, stereo width and blend). TAPESTOP shows actual transition travel and sequencer gate state. ECHO, SPACE and PLAYBACK show parameter-derived schematics, not measured impulse responses or captured waveforms. VINYL and DYNAMICS use existing DSP telemetry. ROUTING remains a non-audio ordering panel.

The TARGETS depth dials use the product theme-bar accent independently of the sequencer HUE/SAT/LUM controls.

## Build

The released VST3 does not require compilation. The following instructions are for building from source.

Place the project at `_Projects\Simulant` beside `_Projects\_Tools`. Keep `Resources\logo.png` (280 × 43 recommended) and `Resources\background.jpg` (910 × 470 recommended) in the project folder. The background is optional; missing or invalid artwork falls back to charcoal at the artwork end of THEME. Rebuild after replacing either artwork file. Future source updates exclude Resources.

Save your PHI session before building. Double-click `- Build.bat`; it forcibly closes any running `PolyHostInterface.exe` instance before building, so unsaved host changes may be lost. Close other VST3 hosts normally if they are using Simulant. The script expects:

- CMake at `_Projects\_Tools\cmake\_4.5.1\bin\cmake.exe`
- JUCE 9.0.4 at `_Projects\_Tools\JUCE\_9.0.4`
- Visual Studio Community 2026 x64

The portable binary is written to `dist\Simulant.vst3`. If the build fails, send `Results.log`.

## Testing

- Build and check that the host identifies the plugin as Simulant, separately from the other suite plugins.
- Load the default patch: with all modules off, OUT at 0 dB and the sequencer/gate inactive, the mono/stereo signal should pass unchanged. Test Power and MIX/OUT.
- Select all fourteen module panels, switch several independent LEDs on/off, and verify the states survive preset save/load and host automation. Check identical functional help over each selector and its LED. TAPE, VINYL, VHS, MOTION, WEAR, NOISE, DIGITAL, TONE, DYNAMICS, SPACE, ECHO, PLAYBACK and TAPESTOP implement audio processing; ROUTING edits the signal chain.
- With global MIX at 100%, test TAPESTOP STOP/START, retriggers, signed pitch speed, independent filter/volume, point addition/removal/curvature, local blend, character controls, Mute At, Full Speed Mute, host sync and 64-step Play pattern. Verify the nine Transport modulation targets, MIDI Learn, preset roundtrip and normal shutdown.
- With TAPESTOP off and global MIX at 100%, enable TAPE, listen to each control and each FORMULA/SPEED setting; check 0% local BLEND, bypass, mono/stereo behaviour, gain, MIDI Learn, preset reload, modulation and CPU with TAPE on/off.
- With TAPESTOP/TAPE off and global MIX at 100%, enable VINYL. Test each knob, RPM-linked dust/scratch periods, local blend at 0%, SKIP after at least one revolution (including Lock, RPM changes, silence and release), mono/stereo, MIDI Learn, automation, preset reload, sequencer assignment and bypass CPU. Verify PHI closes normally.
- With other modules off and global MIX at 100%, enable VHS. Compare all FORMAT and DECK profiles, Linear/Hi-Fi and SP/LP/EP, listen to all controls, set SWITCH above zero to compare FIELD rates, test local BLEND at 0%, stereo/mono, automation, modulation, MIDI Learn, preset reload, CPU and shutdown.
- Verify the portable `Simulant_Data` directory, preset (`.simulantpreset`) and user sequence (`.simulantseq`) save/load, parameter resets, zoom and popup behaviour.
- Test the 32-step sequencer, its 16 target slots, gate, host automation and MIDI Learn, including editor-closed and bypass operation where the host forwards MIDI.
- In PHI and SAVIHost where available, open/close/reopen the editor, test multiple instances, and close the host normally. Confirm the process exits and the VST3 binary is unlocked.

- Test MOTION rate/depth pairs and chorus, WEAR dropout rate/depth/length/recovery and damage, NOISE on silence and with FOLLOW enabled; verify each local blend at zero, mono/stereo, automation, MIDI Learn, modulation and normal host shutdown.

- Test PLAYBACK with TAPESTOP off and global MIX at 100%; audition every mode after history fills, compare local BLEND at 0%, test capture/re-enable, stereo/mono, automation, MIDI Learn and modulation. Verify the original TapeStopper still works with PLAYBACK off.
- Test DIGITAL bit depth/clock rate, dither, jitter and corruption; TONE profile selection, tilt, cutoff and gain/frequency pairs; DYNAMICS profile, threshold/ratio/knee/timing, adaptive release and detector/link. Verify local dry blend, stereo/mono, MIDI Learn, modulation and automation. Check 75% zoom with the shared sequencer open and closed and after editor recreation.

- Test SPACE and ECHO individually with global MIX at 100%; verify wet tails, local dry blend, multi-head spacing, stereo cross-feedback, short-delay modulation, reset after bypass, automation, MIDI Learn and normal host shutdown. Check PLAYBACK operates with TAPESTOP off and confirm all fourteen selectors at 75% and 100% zoom.

- In ROUTING, reorder ECHO before/after a strongly driven TAPE or DIGITAL module at global MIX 100%; listen for the order-dependent sound and check for switching clicks. Move TAPESTOP and PLAYBACK, test mono and stereo, and save/reload a non-default order in both a preset and a host project. Verify RESET ORDER changes no effect settings and that disabled effects and both gate sequencers behave normally.

- Foundation regression: enable several modules and assign up to 16 sequencer targets; compare sound and animated knob values while reassigning or disabling targets and toggling the sequencer. Test both host bypass and internal Power, including dry signal with loud effects and OUT at 0 dB; host bypass should retain normal host pass-through, internal Power preserves processing history. Reload a current-format preset with a non-default routing order. Compare CPU with all modules disabled, one enabled and several enabled, with the sequencer off/on; repeat at different host buffer sizes. These are host checks, not a claim of verified measured CPU savings.


- Assign a parameter to TARGETS and verify its depth dial matches the silver theme colour bar; HUE/SAT/LUM affects the sequencer grid and assigned headings independently.

See [Changelog.md](Changelog.md) for development history and [ROADMAP.md](ROADMAP.md) for planned development and verification status.
