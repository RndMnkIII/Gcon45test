# GCON45 TEST 1.1

**English** | [Español](README.es.md)

PlayStation disc to diagnose the Namco G-Con45 light gun (GunCon NPC-103) on a
real console, FPGA core or emulator. Bare-metal, no SDK.

- Interface in English (default) and Spanish.
- Raw data, aim, shot and calibration screens.
- Target shooting mini-game.
- Sound effects, synthesized at build time (no third-party samples).

## In action

Analogue Pocket with Analogizer, Sony Trinitron CRT and G-Con45 (NPC-103), in
PAL 256. These photos show version 1.0, whose interface was Spanish only.

AIM screen (PUNTERIA), with the gun trail:

![AIM screen on a CRT showing the gun trail](media/1796331807012.jpg)

DATA screen (DATOS), with the gun identified (ID 5A63):

![DATA screen on a CRT with the G-Con45 identified](media/1796331806978.jpg)

## Screenshots

Version 1.1 in Mednafen (NTSC 240): DATA, AIM, SHOOT, CALIBRATION, GAME and
OPTIONS.

![The six screens of GCON45 TEST 1.1](media/screens_en.png)

## Videos
[https://youtube.com/shorts/QxbJsosdZYU?feature=share](https://youtube.com/shorts/QxbJsosdZYU?feature=share)

## Contents

    build/gcon45test.bin + .cue   disc image (MODE2/2352)
    build/GCONTEST.EXE            the same program as a standalone PS-EXE
    src/                          source code
    tools/mkcd.py                 BIN/CUE generator
    tools/mksfx.py                sound synthesizer and SPU-ADPCM encoder
    build.py                      build script

## Requirements for the gun to read

- A CRT display.
- The gun needs video sync on its RCA connector (composite video, or the csync
  you feed it), taken from the same signal that is being displayed.
- Enough brightness in the area you aim at.

## Controls (gun only)

| Button            | Function                                       |
|-------------------|------------------------------------------------|
| A (left)          | Next screen (acts on release)                  |
| B (right)         | Screen action (see below)                      |
| Hold A, press B   | Switch PAL (320x256) / NTSC (320x240)          |
| Trigger           | Shoot, with sound (and white flash if needed)  |

An ordinary pad is optional (either port): L1/R1 previous/next screen, X screen
action, SELECT PAL/NTSC, TRIANGLE reset counters.

## Language

The program starts in English. To switch to Spanish, press A until the OPTIONS
screen and press B. Press B again to go back. The choice is kept in RAM only.

## Screens

| Screen      | What it does                                    | B button           |
|-------------|-------------------------------------------------|--------------------|
| DATA        | Raw information about the gun and the bus       | Change background  |
| AIM         | Live crosshair and trail over a reference frame | Change background  |
| SHOOT       | Five targets on black, hits and error           | Clear marks        |
| CALIBRATION | Two-point calibration                           | Restore defaults   |
| GAME        | Target shooting mini-game                       | Reload             |
| OPTIONS     | Language, video mode, sound status              | Switch language    |

- **DATA**: ID of each port, raw reply bytes, number of /ACK pulses and their
  maximum latency, buttons, raw X/Y, status, spread of the last 64 readings and
  error counters. The backgrounds are there to test the brightness threshold.
- **AIM**: the trigger clears the trail.
- **SHOOT**: `LIGHT AT FRAME +n` is the number of frames from the trigger pull
  to the first reading with light. `SHOTS` and `MISSES` count only the shots
  fired on this screen.
- **CALIBRATION**: shoot two opposite corners, then check at the center. Values
  are kept in RAM only, separately for PAL and NTSC.
- **OPTIONS**: the trigger plays the shot sound, to test audio.

## Mini-game

Calibrate the gun first, then go to GAME and shoot to start.

- 20 targets, 6 rounds per magazine.
- To reload, shoot off the screen (that shot is not counted) or press B.
- With an empty magazine the trigger clicks instead of shooting.
- Points per hit: 100 center, 60 middle ring, 30 outer ring, plus a speed bonus
  of up to 50.
- Targets stay for 2.5 s at first and 1.2 s at the end. They move from target 9
  and move faster from target 15.
- The best score is kept until the console is switched off or reset.
- The game needs the gun: a pad cannot shoot.

## Reading the results

| Reading                      | Meaning                                              |
|------------------------------|------------------------------------------------------|
| ID 5A63                      | The gun answers on the bus                           |
| X=0001 Y=000A (NO LIGHT)     | No beam seen: aiming off screen, dark area, no sync  |
| X=0001 Y=0005                | Unexpected light during VSYNC (lamp, sunlight)       |
| NO LIGHT YET: CHECK VIDEO/CSYNC | DATA screen: no valid reading yet, background lit    |
| LIGHT AT FRAME +2            | Normal when aiming at black                          |
| LIGHT AT FRAME +1            | It already saw light before the flash                |
| LIGHT AT FRAME +3 or more    | There is frame delay somewhere in the video chain    |
| BUS ERR going up             | Communication with the gun is being lost             |

## Known issues

- In NTSC mode, on one setup, the gun cursor did not go below line 212 (PAL
  covered the whole screen). The cause has not been identified. The mini-game
  keeps its targets away from the bottom of the screen.

## Boot and license

The image does NOT include Sony's license data (the system area is empty).

- Japanese BIOSes and some European ones refuse to boot it.
- Mednafen does not recognize it as a PSX disc: use `-force_module psx`.
- If needed, the system area can be copied from a dump of your own (same region
  as the console):

      python build.py --license-from my_game.bin

## Building

Requires Python 3 and a GCC for little-endian MIPS (`mipsel-none-elf-gcc` or
`mipsel-linux-gnu-gcc`).

    python build.py [--prefix mipsel-none-elf-]

## Test status

**Version 1.1**: tested only in Mednafen 1.29 (PSX module, gun emulated with the
mouse), loading the program from a minimal custom boot ROM instead of Sony's
BIOS. All screens in both languages, full games in NTSC and PAL, and sound
checked on the emulator's audio recording. **Not yet tested on real hardware or
on an FPGA core.**

**Version 1.0**: also tried on a PlayStation core on Analogue Pocket with
Analogizer, with a real G-Con45 on a CRT in PAL 256: the gun responds and gives
valid readings.

**Unconfirmed**: real console, and booting from CD with a Sony BIOS.

Protocol: https://psx-spx.consoledev.net/controllersandmemorycards/
