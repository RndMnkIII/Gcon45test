# GCON45 TEST 1.2

**English** | [Español](README.es.md)

PlayStation disc to diagnose the Namco G-Con45 light gun (GunCon NPC-103) on a
real console, FPGA core or emulator. Bare-metal, no SDK.

- Interface in English (default) and Spanish.
- Raw data, aim, shot and calibration screens.
- Target shooting game: 30 levels, moving targets, things you must not shoot,
  pause, top 10 table and saved games on a Memory Card.
- Sound effects, synthesized at build time (no third-party samples).

## In action

Analogue Pocket with Analogizer, Sony Trinitron CRT and G-Con45 (NPC-103), in
PAL 256. These photos show version 1.0, whose interface was Spanish only.

AIM screen (PUNTERIA), with the gun trail:

![AIM screen on a CRT showing the gun trail](media/1796331807012.jpg)

DATA screen (DATOS), with the gun identified (ID 5A63):

![DATA screen on a CRT with the G-Con45 identified](media/1796331806978.jpg)

## Screenshots

Version 1.2 in Mednafen (NTSC 240): DATA, AIM, SHOOT, CALIBRATION, GAME and
OPTIONS.

![The six screens of GCON45 TEST 1.2](media/screens_en.png)

The game: menu, level intro, level 28, pause, entering initials and top 10.

![The game in GCON45 TEST 1.2](media/game_en.png)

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
| A (left)          | Next screen (on release). In a game: pause     |
| B (right)         | Screen action (see below)                      |
| Hold A, press B   | Switch PAL (320x256) / NTSC (320x240)          |
| Trigger           | Shoot, with sound (and white flash if needed)  |

An ordinary pad is optional (either port): L1/R1 previous/next screen, X screen
action, SELECT PAL/NTSC, TRIANGLE reset counters. In the game, START pauses, the
D-pad moves a cursor over the options or letters and X selects.

While a game is in progress the screen and the video mode cannot be changed.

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
| GAME        | Target shooting game                            | Reload             |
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

## The game

Calibrate the gun first, then go to GAME. Everything is done with the gun: shoot
the menu options.

- 30 levels. Each one asks for a number of hits within a time limit.
- 3 lives. Running out of time costs one and the level starts again. An extra
  life after levels 10 and 20 (5 at most).
- 6 rounds per magazine. To reload, shoot off the screen (that shot is not
  counted) or press B.
- **A** pauses. From the pause menu you can resume, save and exit, or exit.
  The game also pauses if the gun is disconnected.

### Difficulty

| Levels | New movement       | Levels | New movement       |
|--------|--------------------|--------|--------------------|
| 1-3    | Still targets      | 16-18  | Circles            |
| 4-6    | Sliding            | 19-21  | Figure eight       |
| 7-9    | Ping-pong          | 22-24  | Teleport           |
| 10-12  | Zigzag             | 25-27  | Spirals            |
| 13-15  | Waves              | 28-30  | Everything at once |

Targets also get smaller and faster. There are 2 at once from level 3, 3 from
level 10 and 4 from level 20. From level 10 they disappear after a while.

**Do not shoot** the smiling faces (from level 5, -500) or the bombs (from level
11, -1000). Up to three of them at once.

### Score

Penalties and bonuses are multiplied by the level multiplier: x1 on levels 1-6,
then one more every 6 levels, up to x5.

| Event                          | Points              |
|--------------------------------|---------------------|
| Center / middle / outer ring   | 500 / 300 / 200     |
| 5 / 10 hits in a row           | hit x1.5 / x2       |
| Second left when clearing      | 100                 |
| Level with no misses           | 2000                |
| Face / bomb                    | -500 / -1000        |

The score never goes below 0 and stops at 999990.

### Top 10

If the final score gets into the table, shoot up to three initials and then OK
(A or B deletes). The table starts like this:

    RND 100000   MNK 90000   III 80000   POC 70000   KET 60000
    ANA  50000   LOG 40000   IZE 30000   R..  20000   PSX 10000

## Memory Card

The game saves the top 10 table and one game in progress.

- It needs **one free block** on a formatted card. The program never formats a
  card and only writes its own block and that block's directory entry.
- Saving is manual: menu, pause menu (SAVE AND EXIT), between levels or from the
  table. Loading happens on its own the first time you enter GAME, or from the
  menu.
- A saved game resumes at the **start of the level**, with the score and lives
  you had then. A game that has ended cannot be continued once you save again.
- Slot 1 is tried first, then slot 2. The message shows which one was used.
- The block is called `BASLUS-99945GCON45` (title GCON45 TEST). That product
  code is made up.
- PlayStation core on Analogue Pocket: according to its README, the virtual
  card of slot 1 is kept on the SD card, under `Saves/playstation/`, and is
  written a few seconds after the game saves. Quit from the Pocket menu.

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
  covered the whole screen). The cause has not been identified. The game keeps
  its targets and buttons above line 203 in NTSC (224 in PAL).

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

**Version 1.2**: tested only in Mednafen 1.29 (PSX module, gun emulated with the
mouse), loading the program from a minimal custom boot ROM instead of Sony's
BIOS. Checked: levels 1-6 played in a row, test builds starting at levels 28 and
30, penalties, game over and finishing the game, initials entry, pause and pad
controls, NTSC and PAL, English and Spanish. Memory Card (emulated): save, load
after a restart, a card with other games (their data stayed byte-identical),
full card, unformatted card and no card. The paths of the 30 levels were also
checked on the PC: nothing leaves the play area. **Not played through all 30
levels in one go, and not yet tested on real hardware or on an FPGA core,
including the Memory Card.**

**Version 1.0**: also tried on a PlayStation core on Analogue Pocket with
Analogizer, with a real G-Con45 on a CRT in PAL 256: the gun responds and gives
valid readings.

**Unconfirmed**: real console, and booting from CD with a Sony BIOS.

Protocol: https://psx-spx.consoledev.net/controllersandmemorycards/
