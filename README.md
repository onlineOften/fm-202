# FM-202

**A two-channel sequencer and mono synth for the M-VAVE FM-1, modelled on the Roland MC-202 of 1983. By [drip-133](https://li.sten.to/drip-133).**

![The start screen, the filter page and the step page](docs/img/hero.png)

- **One fat voice:** saw, pulse and sub at once, into a 24 dB/octave filter that whistles by itself
- **Two channels, 2,600 steps:** each step has its own length, gate, accent and slide. Write them, play them live, or tap the rhythm
- **A panel you can read:** faders and knobs on the screen, one for each knob under your hand
- **32 factory sounds and 32 of your own**, which you can name on the keyboard, and 8 tapes for songs
- **MIDI and sound over one USB cable**, with clock in and out

## Get it

**[Download FM-202_install.zip](release/FM-202_install.zip)** (version 0.5), then follow [Install](MANUAL.md#1-install) in the manual. You need Python 3.12 and a USB data cable.

**The manual:** [read it here](MANUAL.md) or [as a PDF](docs/FM-202_manual.pdf).

> **Custom firmware is at your own risk.** This is an early version. It has run on one FM-1 so far. Most of the testing happens in a simulator. If something goes wrong, see [Problems and fixes](MANUAL.md#10-problems-and-fixes).

## How it compares with the original

| | MC-202 | FM-202 |
| --- | --- | --- |
| Oscillator | One, saw + pulse + sub | The same |
| Sub | -1 octave square, -2 octave square, -2 octave pulse | The same |
| Filter | 24 dB low-pass, 10 Hz to 20 kHz, to self-oscillation | The same |
| Envelope | A 2 ms to 1.5 s, D 2 ms to 5 s, S, R 1 ms to 5 s | The same |
| LFO | 0.1 to 30 Hz, delay up to 1 s | The same, a triangle |
| Portamento | 0 to 2 s | The same |
| Sequencer | 2 channels, about 2,600 steps, 24 ticks a quarter | 2 channels, 2,600 steps, 24 ticks a quarter |
| Channel 2 | CV/gate for a second synth | A second voice inside, USB MIDI, or both |
| Storage | Tape | 8 tapes and 32 sounds inside |
| Sync | DIN and tape sync | MIDI clock |
| Keyboard | 32 keys | The FM-1's 27, with octave buttons |

It follows published specifications and was not measured against a real unit, so expect the character, not an exact clone. Left out: CV/gate inputs, tape sync, and continuing from the middle of a song.

## Build it yourself

You need Linux x86-64 (or macOS or Windows with Docker or WSL), Python 3, JieLi's compiler and JieLi's SDK:

```sh
pip3 install Pillow numpy
tools/get_toolchain.sh
git clone --depth 1 --branch AC79NN_SDK_V1.2.1_2023-12-13 https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK.git ~/fw-AC79_AIoT_SDK
./build.sh                    # makes build/fm-202.fwsc
tests/run_tests.sh
```

GitHub can build it too: each push runs [the build workflow](.github/workflows/release.yml), and the file is under **Actions > the run > Artifacts**.

| Where | What |
| --- | --- |
| `firmware/src/fm202.c` | The app: buttons, knobs, storage, MIDI |
| `firmware/src/tl_voice.h` | The sound engine |
| `firmware/src/tl_seq.h` | The sequencer |
| `firmware/src/tl_screen.h` | The screen |
| `tests/run_host.sh` | Runs the firmware on a computer: sound as WAV, screens as PNG |
| `docs/API.md`, `docs/RULES.md` | How the platform works, and the chip's rules |

What changed in each version is in the [changelog](CHANGELOG.md).

## Licence and credits

FM-202 is free software under the [GNU GPL, version 3](LICENSE). If you share a firmware built from it, share its source too.

It is built on [Dinghy](https://github.com/zvenson/dinghy) 0.6.1 by zvenson, on the platform of [Felucca](https://github.com/hugelton/Felucca) by Leo Kuroshita (Hügelton Instruments), as [SLOOP](https://github.com/isod89/sloop-fm1) by isod89 carries it. The full list is in [LICENSING.md](LICENSING.md).

Roland and MC-202 are trademarks of Roland Corporation. M-VAVE and FM-1 belong to their owners. None of them made or endorses this project.
