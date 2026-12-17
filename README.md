# Gamepad Tester for Wii U

English · [Français](README.fr.md)

![Gamepad Tester for Wii U launch screen](assets/tv.png)

Find out whether a controller really works: a stuck button, a drifting stick, a silent speaker, a Wii Remote that keeps disconnecting. Gamepad Tester for Wii U reads every controller connected to your console and shows the result on the TV and the GamePad. Wii Remotes and Nunchuks appear in 3D, seen from where you sit, and follow your hands.

It runs natively on Wii U under Aroma, without vWii, and leaves console settings and controller calibration untouched.

**[Download the latest version](../../releases/latest)**

## Screenshots

![Live view of a Wii Remote and Nunchuk in 3D](docs/screenshots/live-wii-remote.png)

| | |
| --- | --- |
| ![Live view of the GamePad](docs/screenshots/live-gamepad.png)<br>**Live view.** The diagram follows the controller you press. | ![Test menu](docs/screenshots/tests.png)<br>**Tests.** One menu for each controller. |
| ![Wii Remote tilted to the left](docs/screenshots/tilt.png)<br>**3D tilt.** The model moves with the Wii Remote and Nunchuk. | ![Infrared pointer test with four targets](docs/screenshots/pointer.png)<br>**IR pointer.** Aim at four targets. |
| ![Button test completed on a Pro Controller](docs/screenshots/buttons.png)<br>**Buttons.** Gold outlines mark the buttons already tested. | ![Range and rest measurements for two sticks](docs/screenshots/sticks.png)<br>**Sticks.** Range, rest position and drift. |

These images come from the app's own drawing code, run on a computer with simulated controllers. The console uses its own font, so the text looks slightly different.

## Install

You need a Wii U running [Aroma](https://aroma.foryour.cafe/).

1. Download `gamepad-tester.wuhb` and copy it to `sd:/wiiu/apps/gamepad-tester/` on the SD card. Create the folder if needed.
2. Put the card back in the console and open **Gamepad Tester for Wii U** from the Wii U Menu.
3. Press a button on a paired controller.

Press **HOME** to close the app.

## Supported controllers

| Controller | What you can test |
| --- | --- |
| Wii U GamePad | Buttons, sticks, touch screen, LCD, motion, rumble |
| Wii U Pro Controller | Buttons, sticks, rumble |
| Wii Remote, with or without MotionPlus | Buttons, 3D tilt, IR pointer, gyroscope, rumble, speaker, connection |
| Nunchuk | Buttons, stick, 3D tilt |
| Classic Controller and Classic Controller Pro | Buttons, sticks |
| GameCube controller, through the official Wii U USB adapter | Buttons, sticks, triggers, rumble |

The GamePad and four wireless controllers are read together. The GameCube adapter needs both USB plugs for rumble, and the WaveBird has none. Guitars, keyboards and the HOME, TV, POWER and SYNC buttons are not tested.

## Find your way around

- **Live view** opens first. In **Auto** mode it follows the last controller you pressed. Tap a controller's tab to stay on it, and tap **Auto** to follow button presses again. Tapping a Wii Remote opens its tests.
- **All tests** opens the test menu. Without the touch screen, hold **+ and −** for one second, or **START** on a GameCube controller.
- Choose a test with the D-pad and **A**, or tap it. **B** goes back to the previous screen. In the button test **B** is being tested, so tap **Back** or hold **+ and −** again.
- **Motion**, in Live view, goes straight to the 3D view. **B** brings you back to Live view.
- **Colour** switches the drawings between black and white: **1** on a Wii Remote, **X** on other controllers. The choice is saved on the SD card.

A check mark in the menu shows a completed test. Marks are cleared when the controller disconnects or changes accessory, and when you press HOME.

## The tests

| Test | What to do |
| --- | --- |
| Buttons | Press and release each button. A gold outline marks the ones already pressed and released. |
| Sticks | Turn each stick all the way around. Then choose **Measure at rest** and let go: the app measures for three seconds and shows how far the stick rests from the centre. |
| Touch screen (GamePad) | Slide your finger over all 144 cells, edges included. Hold still for two seconds to see the result. |
| LCD (GamePad) | Look for bad pixels on each solid colour. Tap for the next one, hold to leave. |
| Motion (GamePad) | Move the GamePad and watch the model follow. Press **A** to centre it again. |
| 3D tilt | Point the Wii Remote at the TV, hold still for half a second, then tilt it left, right, up and down. |
| IR pointer | Aim at each of the four targets for 0.3 seconds. The sensor bar must be on. |
| Gyroscope | Hold the Wii Remote still while MotionPlus starts, then turn it. Press **A** while pointing at the TV to centre the view again. |
| Connection | Find out when a Wii Remote drops out. See below. |
| Rumble, Speaker | Start the test and feel or listen. Only you can tell whether the motor or the speaker really worked. |

Some details are useful when a result looks odd:

- **Wii Remote without MotionPlus.** 3D tilt works, but gravity alone cannot show which way you are facing. The model always points back at the TV.
- **Opening the gyroscope.** The console briefly disconnects the Wii Remote while it switches MotionPlus on, for longer when a Nunchuk is plugged in. The app waits and keeps the page open. If it shows **MotionPlus not detected**, press **A** to try again.
- **Silent speaker.** Check the Wii Remote volume and try again. The test never changes it.
- **Details.** Press **1**, or **X** on the GamePad, in 3D tilt or Gyroscope to see the graphs, the raw readings and the frame rate.
- **Battery.** Wireless controllers report a level from 0 to 4. It says nothing about the age or capacity of the battery.

## When a Wii Remote keeps disconnecting

Open **Tests → Connection** on the Wii Remote. The page stays open even if the remote turns off. Keep the same batteries for the three parts, so that you can compare them.

1. **Observation**: leave the remote alone. It may simply go to sleep.
2. **Vibration**: press **A** for a short pulse every three seconds, for 30 seconds.
3. **Sound**: press **A** for a tone every six seconds, for 30 seconds.

Press **1** for the summary. Vibration and sound draw more power, so dropouts only in those two parts can point to weak batteries or poor battery contacts. Press **2** to save the events to `sd:/wiiu/gamepad-tester/connection-NNNN.csv`. An existing file is never overwritten.

A **gap** is 250 ms without a reading. A **disconnect** is confirmed when the console itself reports that the remote is gone. These figures describe what the app sees. They do not measure radio quality.

## Languages

The app follows the console language: English, French, German, Spanish, Italian, Dutch, Portuguese, Russian, Japanese, Korean, Simplified Chinese and Traditional Chinese. Native speakers have not reviewed the translations yet.

## What it writes to the SD card

Two things, both in `sd:/wiiu/gamepad-tester/`: the colours you chose (`colors.txt`) and the connection reports you export. The app does not use the network.

## Status

Version 1.0.0 runs on a real Wii U. Live view, the test menu and 3D tilt have been tried there with a Wii Remote and a Nunchuk.

Still to be confirmed on a console:

- the gyroscope staying open with a Nunchuk plugged in, and the direction of each axis;
- 60 frames per second on every page, and the screen margins on different TVs;
- Wii Remote speaker, CSV export, and four wireless controllers at once;
- GameCube adapter, with the WaveBird and with rumble;
- the twelve languages with the console's own fonts.

## Build it yourself

On a Mac, install the Apple command line tools, CMake 3.20 or newer, Python 3 and Docker Desktop. Start Docker, then run `make all`. The first build downloads the devkitPro image. Compilation itself runs offline.

| Command | Result |
| --- | --- |
| `make test` | Run the logic tests on the Mac, without a Wii U SDK. |
| `make build` | Build the app in `dist/wiiu/apps/gamepad-tester/` and check the package. |
| `make check` | Check an existing package again: program, name, author and images. |
| `make preview` | Draw every screen in `build-host/preview/`. Use `LANG_ID=en make preview` for English. |
| `make all` | Run the tests, then build. |

The version is set in `CMakeLists.txt` and drawn on both launch images, `assets/tv.png` and `assets/gamepad.png`. Change them together.

## License

Copyright © 2026 jbdemonte. Free for personal and other noncommercial use, under the [PolyForm Noncommercial License 1.0.0](LICENSE.md). You may use, change and share the app as long as it is not for commercial purposes, and you keep the license with every copy.

**Use it at your own risk.** The app comes as is, without any warranty, and the author is not liable for any damage.

The libraries built into the app keep their own licenses, listed in [THIRD-PARTY-LICENSES.txt](THIRD-PARTY-LICENSES.txt).

This is an unofficial project, not affiliated with Nintendo. Wii, Wii U and GameCube are trademarks of Nintendo.
