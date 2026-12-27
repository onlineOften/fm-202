# FM-202 manual

*A two-channel sequencer and mono synth for the M-VAVE FM-1, by drip-133. For version 0.5.*

<p><img src="docs/img/start.png" width="230" alt="The start screen"> <img src="docs/img/vcf.png" width="230" alt="The filter page"> <img src="docs/img/seq.png" width="230" alt="The step page"></p>

FM-202 turns the FM-1 into a one-voice analog-style synth with a two-channel step sequencer, modelled on the Roland MC-202 of 1983. This manual covers everything it does. If you only read one page, read "Your first five minutes".

**Contents:** [Install](#1-install) · [Your first five minutes](#2-your-first-five-minutes) · [Buttons and knobs](#3-buttons-and-knobs) · [The screen](#4-the-screen) · [Shaping a sound](#5-shaping-a-sound) · [The sequencer](#6-the-sequencer) · [Saving and naming](#7-saving-and-naming) · [Setup](#8-setup-the-glo-pages) · [MIDI and USB](#9-midi-and-usb) · [Problems and fixes](#10-problems-and-fixes) · [Factory sounds](#11-factory-sounds)

## 1. Install

Custom firmware is at your own risk. Your FM-1 should already run M-VAVE's V15 or another custom firmware.

**Before you start:** save the sounds and projects you want to keep, charge the FM-1, connect it straight to the computer with a USB data cable, and close every other music or MIDI program and browser tab.

1. Install **Python 3.12** from [python.org](https://www.python.org/downloads/). Newer versions may lack a part the installer needs.
2. Download `FM-202_install.zip` from the [release folder](release) and unzip it.
3. Open a terminal in the unzipped folder and run these lines one at a time.

On Windows:

```
py -3.12 -m pip install mido python-rtmidi
py -3.12 fm1_install.py --info
py -3.12 fm1_install.py fm-202-0.5.fwsc
```

On a Mac:

```
python3.12 -m pip install mido python-rtmidi
python3.12 fm1_install.py --info
python3.12 fm1_install.py fm-202-0.5.fwsc
```

The `--info` line only reads. Go on when it names your FM-1. The last line asks before it writes. **Do not unplug or switch off until the FM-1 has restarted.**

**Updating:** run only the last line with the new file. Your saved sounds and tapes should stay.

**Going back:** open [thefirmwarehub.com](https://thefirmwarehub.com) in Chrome or Edge and choose "Back to official V15".

## 2. Your first five minutes

1. **Hear it.** Switch on and press **PLAY**. A demo with two parts plays. Press PLAY again to stop.
2. **Move the filter.** Turn the **ALGORITHM** knob while it plays. It is always the filter cutoff, except on the step page.
3. **Change the sound.** Turn the **PRESETS** knob through the 32 factory sounds.
4. **Shape it.** Turn **KNOB 1 to KNOB 4**. They move the four controls on the screen, left to right. Turn **SELECT** for the next section.
5. **Write a bass line.** Press **SEQ**, hold **FX** until the screen says CH1 CLEARED, press **REC**, and play eight keys. Turn off REC, then press **PLAY**. The other channel still plays its demo part: press **ARP** and hold **FX** again to clear that one too.
6. **Keep it.** Press **SAVE**, turn **KNOB 2** to a tape, and press **REC**. *Steps that are not on a tape are lost when you switch off.*

## 3. Buttons and knobs

These work on almost every page.

| Control | What it does |
| --- | --- |
| Keys | Play the current channel. One note at a time, the newest wins. Overlapping notes slide if portamento is up |
| **OCT-** / **OCT+** | Octave down / up, three each way |
| **PLAY** | Start from the top / stop |
| **REC** | Get ready to write or record steps |
| **ARP** | Switch between channel 1 and channel 2 |
| **SEQ** | The steps. Again: back to the sound |
| **GLO** | Setup. Again: its second page |
| **SAVE** | Save and load sounds and tapes, name sounds |
| **HOME** | Back to the sound. Held for 5 seconds: the QR code, which any button closes |
| **SELECT** knob | Next section, or next step |
| **ALGORITHM** knob | Filter cutoff (on the step page: fine step time) |
| **KNOB 1 to 4** | The four controls on the screen |
| **PRESETS** knob | Sounds: F01 to F32 are fixed, U01 to U32 are yours |
| **MASTER** knob | Volume |

Slow turns move a control by one, fast turns run.

## 4. The screen

- **Top line:** the current channel, the battery, and the sound.
- **Middle:** four controls, one for each knob.
- **Section names:** the one you are on is underlined.
- **The green display:** the step that plays, its note, and the tempo. PLAY, CYCLE and REC light when they are on. EXT shows that another device sets the tempo.
- **Blue keys at the bottom:** what some buttons do on this page.

**The battery bar** is green, orange below about a third, and red when nearly empty. A bolt means a computer powers the FM-1. A wall charger cannot be detected, and the bar reads a little high while charging.

## 5. Shaping a sound

The sound runs left to right: the oscillator makes the tone, the mixer sets the blend, the filter darkens it, and the envelope shapes every note. Turn SELECT through the sections, or press the button named here.

### LFO: slow movement (button LFO)

<img src="docs/img/lfo.png" width="230" alt="LFO page">

| Knob | Control | What it does |
| --- | --- | --- |
| 1 | RATE | Speed, 0.1 to 30 times a second |
| 2 | DELAY | The movement waits, then fades in after each new note, up to 1 second |
| 3 | VCO MOD | Vibrato, up to about an octave |
| 4 | RANGE | 16', 8', 4', 2': each step is an octave higher. 8' plays the keys as they are |

### PW: pulse width, tuning, portamento (LFO again)

<img src="docs/img/pw.png" width="230" alt="Pulse width page">

| Knob | Control | What it does |
| --- | --- | --- |
| 1 | WIDTH | How thin the pulse wave gets: 0 is a full square, 127 is thin and nasal. Only heard with PULSE up in the mixer |
| 2 | PW BY | What moves the width: the LFO, your hand (MAN), or the envelope (ENV) |
| 3 | TUNE | Up to about a semitone up or down |
| 4 | PORTA | How long a slide takes, up to 2 seconds |

### MIX: what goes into the filter (button SEL)

<img src="docs/img/mix.png" width="230" alt="Mixer page">

| Knob | Control | What it does |
| --- | --- | --- |
| 1 | PULSE | Level of the pulse wave |
| 2 | SAW | Level of the sawtooth, the brightest |
| 3 | SUB | Level of the sub oscillator, for weight |
| 4 | OCT | The sub: one octave down (-1), two octaves down (-2), or two down as a thinner pulse (-2P) |

All three sound at once. High levels push the filter into a warm distortion. There is no noise source, as on the original.

### VCF: the filter (button FX)

<img src="docs/img/vcf.png" width="230" alt="Filter page">

| Knob | Control | What it does |
| --- | --- | --- |
| 1 | FREQ | Cutoff: low is dark, high is bright. The ALGORITHM knob moves it from any sound page |
| 2 | RES | Resonance. Near the top the filter whistles by itself |
| 3 | ENV | How far each note opens the filter |
| 4 | MOD | How much the LFO moves the filter |

### VCA: key follow, loudness, accent (button EDIT)

<img src="docs/img/vca.png" width="230" alt="VCA page">

| Knob | Control | What it does |
| --- | --- | --- |
| 1 | KYBD | Higher notes open the filter. At 127 a whistling filter plays in tune |
| 2 | VCA | ENV: the envelope shapes the loudness. GATE: full level while the key is down, like an organ |
| 3 | ACCENT | How much louder accented notes are, up to twice |
| 4 | ACC TO | Accents change the loudness only (VCA), or open the filter too (BOTH) |

### ENV: the shape of a note (button ENV)

<img src="docs/img/env.png" width="230" alt="Envelope page">

| Knob | Control | What it does |
| --- | --- | --- |
| 1 | A, attack | Time to reach full level, 2 ms to 1.5 s |
| 2 | D, decay | Time to fall to the sustain level, 2 ms to 5 s |
| 3 | S, sustain | The level while the key stays down |
| 4 | R, release | Time to fade after you let go, 1 ms to 5 s |

**Try it, a classic acid bass:** choose F02 SQUELCH, play low notes, and turn ALGORITHM slowly. Then raise ENV and shorten D.

## 6. The sequencer

Press **SEQ**. Two channels run side by side, and both use the sound on the panel. Each step holds:

- a **pitch**, or a rest
- a **step time**: how long until the next step
- a **gate time**: how long the note sounds within its step
- an **accent** and a **portamento** (slide), each on or off

<img src="docs/img/seq.png" width="230" alt="Step page">

In the picture above the display, each block is a step and its bright part is the gate. Accented steps are orange, and a small blue line means a slide. Below it you see the step you are on, its bar and beat, and how many steps are free. The two channels share 2,600.

Times are counted in ticks:

| Note | Ticks | Note | Ticks |
| --- | --- | --- | --- |
| Whole | 96 | 16th | 6 |
| Half | 48 | 32nd | 3 |
| Quarter | 24 | Quarter triplet | 16 |
| Dotted 8th | 18 | 8th triplet | 8 |
| 8th | 12 | 16th triplet | 4 |

### Editing steps

| Control | What it does |
| --- | --- |
| **SELECT** | Move to a step. The red line past the last step is where new ones go |
| **KNOB 1** | Pitch |
| **KNOB 2** | Step time, through the note values. The gate keeps its share |
| **ALGORITHM** | Step time, one tick at a time |
| **KNOB 3** | Gate time |
| **KNOB 4** | Nothing, accent, slide, or both |
| **ENV** / **LFO** | Accent / slide on or off |
| **SEL** | Insert a step here |
| **FX** | Delete this step. Held for over a second: clear the whole channel |
| **EDIT** | Make this step a rest |

**Slides and ties:** turn the gate up to the full step time. The next note then follows without a new attack. With a slide on that next step, it glides, and PORTA sets how long that takes. The same pitch again makes one long note.

### Three ways to write a line

**Step by step.** With the sequencer stopped, press REC so that it lights, then play keys. Each key writes a step and moves on. EDIT writes a rest. New steps take the step and gate time you set last. They start as quarters: for 16ths, turn KNOB 2 to 6 first.

**Live.** Press REC, then PLAY. You hear one bar of clicks, then play. Press PLAY to finish. The first key you play replaces what was on that channel. The other channel plays along.

**Tapping.** Write only the pitches first, step by step. Then press REC and PLAY, and tap **EDIT** in the rhythm you want. Each tap takes the next pitch, and how long you hold it sets its gate.

### Playing

PLAY always starts from the top. With CYCLE on, each channel loops on its own length, so lines of different lengths drift against each other. For lines that stay together, make them equally long.

## 7. Saving and naming

Press **SAVE**. Playing stops while something is saved.

<p><img src="docs/img/save.png" width="230" alt="Save page"> <img src="docs/img/name2.png" width="230" alt="Naming page"></p>

| To | Do this |
| --- | --- |
| Save the sound | KNOB 1 to a slot (U01 to U32), then **SAVE** |
| Save a tape | KNOB 2 to a tape (1 to 8), then **REC** |
| Load a tape | KNOB 2 to a tape, then **PLAY** |
| Name a sound | KNOB 1 to its slot, then **EDIT** |

Saving replaces what was in the slot or on the tape without asking.

A **tape** holds both channels, the tempo, cycle, transpose and the sound. The tape you used last is loaded when you switch on. The panel and the setup are kept by themselves a few seconds after you stop playing. **Steps are only kept on a tape.**

### Naming a sound

Save the sound first, then name it: saving again brings the playing sound's name along. Press **EDIT** and type on the FM-1's keys, up to 8 characters. The old name is marked, and your first key replaces it.

| Control | What it does |
| --- | --- |
| Keys | A to Z from the left; the last key is a space. They are silent here |
| **SEL** | Capitals, small letters, numbers and signs |
| **SELECT**, **OCT-**, **OCT+** | Move the cursor |
| **KNOB 1** | Change the letter at the cursor |
| **FX** | Delete |
| **SAVE** | Keep the name |
| **HOME** | Leave it as it was |

## 8. Setup: the GLO pages

<p><img src="docs/img/glo1.png" width="230" alt="Setup page 1"> <img src="docs/img/glo2.png" width="230" alt="Setup page 2"></p>

| Page 1 | |
| --- | --- |
| TEMPO | 40 to 300 beats a minute. Or tap **SEL** in time, on either page |
| SYNC | AUTO follows a MIDI clock when one comes in. INT always uses its own tempo |
| CYCLE | ON loops. OFF plays once and stops |
| TRANSP | Moves both channels up or down, up to 12 semitones |

| Page 2 | |
| --- | --- |
| MIDI | OMNI hears every channel, or choose 1 to 16 |
| CH2 TO | INT: channel 2 plays a second voice inside. MIDI: it plays only an external instrument. BOTH: both |
| GRID | Live recording snaps to 16ths, 16th triplets (16T), 32nds, or nothing (FREE) |
| CLICK | The metronome while playing. Recording always clicks |

DSP on page 2 shows how busy the sound engine is.

## 9. MIDI and USB

- **Over USB**, the FM-1 appears as "FM-202 (FM-1)". It sends and receives MIDI, and a computer can record its sound over the same cable.
- **MIDI notes in** play the current channel. Velocity 112 and up is an accent. A program change picks a sound: 0 to 31 are F01 to F32, 32 to 63 are U01 to U32.
- **Channel 1** of the sequencer goes out on your MIDI channel (channel 1 with OMNI). **Channel 2** goes out on the next one, when CH2 TO is MIDI or BOTH.
- **Clock, start and stop** go out when FM-202 runs on its own tempo.

| Controller | Moves | Controller | Moves |
| --- | --- | --- | --- |
| 1 | Vibrato (mod wheel) | 72 | Release |
| 5 | Portamento time | 73 | Attack |
| 7 | Volume | 74 | Cutoff |
| 64 | Sustain pedal | 75 | Decay |
| 70 | Sustain level | 76 | LFO rate |
| 71 | Resonance | 78 / 79 | LFO delay / filter envelope |

Controllers 20 to 43 are all 24 panel controls in the order of chapter 5, from LFO RATE (20) to RELEASE (43).

## 10. Problems and fixes

| Problem | Try this |
| --- | --- |
| It won't start, or an install was cut off | Hold **OCT-** while switching on. The screen says USB RESCUE. Install again, or go back to V15 on [thefirmwarehub.com](https://thefirmwarehub.com). If there is no rescue screen, recovery can need extra hardware |
| The installer doesn't find the FM-1 | Close other MIDI programs and browser tabs, use a data cable, avoid USB hubs, and switch the FM-1 off and on |
| No sound from the keys | Turn up MASTER. On MIX, raise PULSE, SAW or SUB. On VCF, raise FREQ |
| A knob on PW does nothing | WIDTH and PW BY only change the PULSE wave: raise it on MIX |
| PLAY does nothing useful | The channel may be empty, or SYNC is on AUTO while another device sends a clock: set SYNC to INT |
| The steps are gone after switching off | They were not on a tape. Save with SAVE, then REC |
| Channel 2 is silent | CH2 TO is on MIDI. Set it to INT or BOTH |
| Crackling | Look at DSP on GLO page 2. Please report the number if it is above about 70 % |
| A red screen with numbers | Take a photo and open an issue |

## 11. Factory sounds

| | | | |
| --- | --- | --- | --- |
| F01 ROOTS | F09 LEAD | F17 WOBBLE | F25 TOM |
| F02 SQUELCH | F10 SAWLEAD | F18 CHOPPER | F26 ZAP |
| F03 BASEMNT | F11 HOLLOW | F19 SWELL | F27 SIREN |
| F04 RUBBER | F12 REED | F20 DUSK | F28 BRASSY |
| F05 HEAVY | F13 FLUTE | F21 GROWL | F29 CHIME |
| F06 BLIP | F14 TWANG | F22 NASAL | F30 RAW |
| F07 PWM BAS | F15 PLUCK | F23 WHISTLE | F31 NIGHT |
| F08 ACCENTD | F16 MALLET | F24 KICK | F32 INIT |

F01 to F08 are basses, and F32 INIT is a plain starting point for your own sounds.

---

FM-202 is free software under GPL-3.0. Its source and credits are in the repository. Roland and MC-202 are trademarks of Roland Corporation, M-VAVE and FM-1 belong to their owners, and none of them has anything to do with this project.
