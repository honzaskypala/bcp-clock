# BCP Clock

**A tournament round timer for pixel clocks, fed live from [Best Coast Pairings](https://www.bestcoastpairings.com).**
**Works with any game system, as long as the tournament is run on BCP.**

[![PlatformIO](https://img.shields.io/badge/built%20with-PlatformIO-orange?logo=platformio)](https://platformio.org/)
[![ESP32](https://img.shields.io/badge/platform-ESP32-blue?logo=espressif)](https://www.espressif.com/en/products/socs/esp32)
[![Framework: Arduino](https://img.shields.io/badge/framework-Arduino-00979D?logo=arduino)](https://docs.arduino.cc/)
[![License: WTFPL](https://img.shields.io/badge/license-WTFPL-brightgreen)](http://www.wtfpl.net/)
[![Release](https://img.shields.io/github/v/release/honzaskypala/bcp-clock)](https://github.com/honzaskypala/bcp-clock/releases/latest)

![BCP Clock on a gaming table showing a running round countdown](docs/img/cover.jpg)

BCP Clock turns a desktop pixel clock into a tournament round timer. Enter a Best Coast Pairings event once,
and the clock shows the official round timer of that tournament: time to round start, the running countdown,
a paused timer and overtime, with colours that change as the end of the round approaches. Put one on each
table or next to the judges' desk and nobody has to check their phone.

## Contents

- [Supported devices](#supported-devices)
- [Features](#features)
- [Modes](#modes)
- [What the display shows](#what-the-display-shows)
- [Controls](#controls)
- [Installation](#installation)
- [First setup](#first-setup)
- [Configuration](#configuration)
- [How it works](#how-it-works)
- [Testing](#testing)
- [Troubleshooting](#troubleshooting)
- [Roadmap](#roadmap)
- [History](#history)
- [Disclaimer](#disclaimer)
- [License](#license)
- [Credits](#credits)

## Supported devices

| Device | Display | How BCP Clock runs | Status |
|---|---|---|---|
| **Ulanzi TC001** | 32×8 pixels | Replaces the original firmware; installed from the web browser | Released |
| **Ulanzi TC002** | 52×16 pixels | An extra app named **BCP** next to the clock's own apps, which all keep working; installed over WiFi by a small program for the computer. Works with both the original firmware and the alternative firmware [AWTRIX NG](#ulanzi-tc002-awtrix-ng-1); the installer detects which one the clock runs. | In development, not released yet |

Both clocks are easy to buy, e.g. on Amazon ([TC001](https://www.amazon.com/s?k=Ulanzi+TC001),
[TC002](https://www.amazon.com/s?k=Ulanzi+TC002)) or AliExpress
([TC001](https://www.aliexpress.com/w/wholesale-Ulanzi-TC001.html),
[TC002](https://www.aliexpress.com/w/wholesale-Ulanzi-TC002.html)).

### Ulanzi TC001

ESP32-WROOM, 32×8 WS2812 LED matrix, three buttons, RTC, battery. No soldering or opening of the case is
required; the firmware is flashed over USB-C. Detailed hardware documentation is available at
[rroels/ulanzi_tc001_hardware](https://github.com/rroels/ulanzi_tc001_hardware).

> [!NOTE]
> The built-in battery lasts about 2 to 4 hours with a countdown on the display, depending on the display
> brightness. For all-day tournaments, connect the clock to a power bank or a USB power adapter.

### Ulanzi TC002

The larger successor of the TC001: a 52×16 pixel display, a red knob and three buttons, Linux inside. BCP
Clock runs as a program next to the original firmware and shows its display as one of the clock's apps.

> [!WARNING]
> The TC002 version is not released yet; its installer comes with the first release that includes it. This
> README describes how the TC002 version is installed and used, so you know what to expect before you buy a
> TC002 for BCP Clock.

If your TC002 runs [AWTRIX NG](https://github.com/Blueforcer/awtrix-ng) instead of the original firmware, BCP
Clock is an app of AWTRIX NG and some things differ: see the *TC002 (AWTRIX NG)* chapters of
[Controls](#ulanzi-tc002-awtrix-ng), [Installation](#ulanzi-tc002-awtrix-ng-1), [First setup](#ulanzi-tc002-awtrix-ng-2)
and [Configuration](#ulanzi-tc002-awtrix-ng-3).

## Features

- **Live BCP round timer**: follows the timer the tournament organiser runs in Best Coast Pairings.
- **Time to round start**, **running countdown**, **paused timer** and **overtime**, each with its own colour.
- **Configurable yellow and red thresholds** for the last minutes of a round.
- **Round indicator**: which round of how many is being played.
- **Event name and round number** when no timer is running.
- **UTF-8 text** on the display, including Latin Extended-A and Cyrillic, so event names with
  diacritics are shown correctly.
- **Emoji** in event names drawn in colour, including the flags of the countries.
- **Web configuration page** served by the clock itself, usable from a phone.
- **Modes**: BCP mode, an offline countdown and a chess clock; the clock returns to the last mode after a restart.
- **Acoustic signals** at the thresholds, **low battery** and **connection** warnings.

Only on the **TC001**:

- **WiFi manager with captive portal**: stores several networks and connects to whichever is available
  (the TC002 uses the WiFi connection of its own firmware).
- **Accurate time** from NTP, with the built-in RTC as a fallback.
- **Brightness** setting.
- **Self-recovery**: the clock reboots itself after repeated connection failures.

## Modes

The clock works in one of several modes. How to switch them depends on the device (see [Controls](#controls)).

| Mode | Name on the display | What it does |
|---|---|---|
| BCP mode | `BCP mode` | Countdown of the round timer of a tournament on Best Coast Pairings (see below) |
| Offline mode | `Offline` | Countdown of a round length set on the configuration page, started and paused with the buttons; no internet needed |
| Chess clock | `Chess clock` | Two players, each with half of the round length set on the configuration page; no internet needed |

After a mode switch, the display shows the name of the new mode for 5 seconds (a name too long for the
display scrolls once). Any button press ends it right away, and the button does its usual action too. The
clock remembers the mode and returns to it after a restart or power-off.

The buttons are called left, middle and right here; on the TC002 the left one is **−** and the right one **+**.

### Offline mode

A countdown for games without Best Coast Pairings. Its length is set on the configuration page (default
`1:00:00`). It uses the same colours, yellow and red thresholds and acoustic signals as BCP mode;
there is no round indicator and no connection indicator (the low battery warning of the TC001 stays).

| Button | Action |
|---|---|
| Right | Starts the countdown, or resumes it when paused |
| Middle (short) | Running: pauses it (the time blinks magenta). Stopped: TC001 switches to the next mode, TC002 does nothing |
| Left | Stopped: resets it to the configured length. Running: nothing |

The countdown is computed from its end time, so it keeps running while the clock is switched off or in
another mode, and continues as if nothing happened when you come back. A white time is a countdown that has
not been started yet. After zero it keeps counting into overtime in red. A new length from the configuration
page applies at once to a countdown that has not been started, otherwise after the next reset.

### Chess clock

Each player gets half of the round length set on the configuration page (default `1:00:00` for the whole
round, so `30:00` per player). As on a chess clock, a player presses the button on their side to end their
turn and start the opponent's time. The display shows the time of the player on turn, with a blue bar at
that player's side. The yellow and red thresholds are halved too (yellow at `10:00` turns a player's time
yellow and beeps at `5:00`).

| Button | Action |
|---|---|
| Right | Starts the time of the left player (blue bar on the left); nothing if it already runs |
| Left | Starts the time of the right player (blue bar on the right); nothing if it already runs |
| Middle (short) | Running: pauses (blinks magenta), Right or Left continues (and may switch the player). Paused: resets both players to the configured time. Reset: TC001 switches to the next mode, TC002 does nothing |

Like the offline countdown, the chess clock keeps running while the clock is switched off or in another mode,
including which player is on turn and the other player's time. A beep that started continues when the
players switch. There is no round indicator and no connection indicator.

TC001 without WiFi: when the clock starts in a mode that does not need the internet and no stored network is
available, it continues without WiFi (the time comes from the built-in clock chip); the configuration page is
then not available, and holding the middle button shows `No WiFi`. When the clock waits in the WiFi setup portal
for BCP mode, a short press of the middle button leaves it and continues in the next mode that does not need the internet.

## What the display shows

In BCP mode:

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/img/bcp-clock-dark.gif">
  <img src="docs/img/bcp-clock-light.gif" alt="Display states: scrolling event name, green countdown to round start, white round countdown, yellow last minutes, red overtime, blinking paused timer">
</picture>

<sub>The round timer is run by the tournament organiser on the Best Coast Pairings website, not on the
clock. You only enter the event, and the clock fetches everything else from BCP. The pictures show the TC001.</sub>

| Situation | Display |
|---|---|
| Event not started yet, or already finished | Scrolling event name |
| Event running, no timer for the current round | `Round N` |
| Timer set, round not started yet | **Green** countdown to the round start |
| Round running | **White** countdown |
| Remaining time below the yellow threshold | **Yellow** countdown |
| Remaining time below the red threshold, overtime | **Red** countdown, negative values in overtime |
| Timer paused by the organiser | **Blinking magenta** remaining time |
| Configuration page open | Scrolling `Config page http://<IP>` |

If a value no longer fits the display, the digits are replaced by `X`, e.g. `-XX:XX`.

### Ulanzi TC001

Rounds up to one hour are shown as `mm:ss` in a large font, longer rounds as `h:mm:ss` in a smaller
font. While a timer is shown, the bottom row of LEDs is a round indicator: one segment per round, with the
current round highlighted in blue.

Low battery: about 30 minutes before the battery runs out, the top-left LED blinks red. About 10 minutes
before, the display alternates every 5 seconds between the normal content and a red empty battery icon;
plug in the USB cable. The time is estimated from the battery voltage, so it is approximate. A full
battery lasts about 2 to 4 hours with a countdown on the display, depending on the display brightness.

Connection problems: the top-left LED (below the battery one, if that is blinking too) blinks amber when the
clock lost WiFi, or magenta when WiFi works but Best Coast Pairings does not respond correctly. Meanwhile the
countdown keeps running from the last data. After about 4 minutes the display also alternates with a crossed-out WiFi icon
and "Wi-Fi" or an unplugged plug icon (magenta); after about 5 minutes without WiFi or without a connection to BCP
the clock reboots.

### Ulanzi TC002

The countdown uses a font 12 pixels high, `mm:ss` as well as `h:mm:ss`. In BCP mode the round indicator takes
the two bottom rows; without it (offline mode, chess clock) the countdown sits in the middle of the display.
The event name and `Round N` use a larger font than on the TC001, readable from a distance.

Low battery: about 30 minutes before the clock switches off the top-left LED blinks red; about 10 minutes before
the display alternates every 5 seconds between the normal content and an empty battery
icon with a red "LOW"; plug in the USB cable. Connection problems are shown as
on the TC001 (amber or magenta LED, after about 4 minutes the WiFi or plug icon, drawn for the finer display), but
the TC002 does not reboot: its WiFi belongs to the clock's own firmware. Meanwhile the countdown keeps running from
the last data. The LEDs of these warnings are stacked from the top; the green LED of an entered app sits below them.

## Controls

### Ulanzi TC001

| Button | Held while powering on | Pressed while running |
|---|---|---|
| Left | – | Offline mode: resets the countdown. Chess clock: starts the right player's time |
| Middle | Opens the WiFi setup portal | Short press: switches to the next mode (if the firmware has more modes). Hold for 1 second: opens the configuration page (for 5 minutes) |
| Right | – | BCP mode: refreshes the data from BCP immediately. Offline mode: starts / resumes the countdown. Chess clock: starts the left player's time |

<img src="docs/img/buttons-tc001.jpg" alt="Top of the TC001 with the left, middle and right buttons labelled" width="800">

### Ulanzi TC002 (original firmware)

The TC002 has a red **knob** (turn it, or push it like a button) and three buttons on top: **−**, **middle**
and **+**.

<img src="docs/img/buttons-tc002.jpg" alt="Top of the TC002 with the knob and the −, middle and + buttons labelled" width="800">

The knob always belongs to the clock's own menu, which has two levels:

| Level | How you recognise it | Turning the knob | Short knob press |
|---|---|---|---|
| Menus | Dots on the right edge of the display | Switches between the menus (e.g. Tools) | Enters the shown menu |
| Apps of a menu | No dots | Switches between the apps of the menu | Goes back to the menus |

Outside an app, the buttons belong to the clock: **−/+** change the volume (hold them to change the
brightness), the **middle** button switches the clock's BUSY mode on and off.

To use the buttons of an app, you **enter** it:

1. Turn the knob until **BCP** is on the display. BCP sits on the menu level, so the dots are shown on the
   right edge.
2. **Press the knob briefly**: the dots disappear. A long press while the dots are shown does nothing (and
   makes no sound).
3. **Hold the knob for about half a second** to enter BCP. From now on −, middle and + control BCP Clock
   (and no longer change the volume).
4. **Hold the knob again** to leave BCP; the buttons belong to the clock again.

While you are inside BCP, the top-left LED glows dim green (the clock's own apps show no such sign). The
sound tells it too (if the volume is not zero):

| Knob | Sound |
|---|---|
| Short press | A click like a camera shutter |
| Long press that enters or leaves an app | A "bloop" |
| Long press on the menu level (dots shown) | No sound, nothing happens |

Inside BCP, −/+ also no longer show the volume bar.

Inside BCP, a **short knob press switches the mode**: BCP mode → offline mode → chess clock → BCP mode. Unlike
on the TC001, the middle button never switches the mode.

| Button | BCP mode | Offline mode | Chess clock |
|---|---|---|---|
| + | Refreshes the data from BCP immediately | Starts the countdown, or resumes it when paused | Starts the time of the left player (blue bar on the left) |
| − | – | Stopped: resets the countdown to the configured length | Starts the time of the right player (blue bar on the right) |
| Middle (short) | – | Running: pauses the countdown | Running: pauses. Paused: resets both players |
| Middle, hold for 1 second | Opens the configuration page for 5 minutes and scrolls its address | Same | Same |

### Ulanzi TC002 (AWTRIX NG)

While BCP Clock is shown, **hold the knob** for about half a second to enter it: a green dot lights in the top-left
corner and the buttons belong to BCP Clock. Hold the knob again to leave; the buttons then move between the apps
of AWTRIX NG, as usual. Turning the knob always belongs to AWTRIX NG. Inside BCP Clock, a **short knob press
switches the mode**: BCP mode → offline mode → chess clock.

| Button (inside BCP Clock) | BCP mode | Offline mode | Chess clock |
|---|---|---|---|
| + | Refreshes the data from BCP immediately | Starts or resumes the countdown | Starts the time of the left player |
| − | – | Stopped: resets the countdown | Starts the time of the right player |
| Middle (short) | Shows the [address of the settings](#ulanzi-tc002-awtrix-ng-2) | Pauses the countdown | Running: pauses. Paused: resets both players |
| Middle, hold | Menu of AWTRIX NG | Same | Same |

## Installation

### Ulanzi TC001

The firmware is installed straight from the web browser. No software needs to be installed and no
technical knowledge is needed.

#### You need

- A computer with **Google Chrome** or **Microsoft Edge** (Windows, macOS, Linux or ChromeOS).
  Phones, tablets, Safari and Firefox cannot install firmware.
- A USB-C **data** cable. Some cables only charge; if the clock is not found, try another cable.

#### Install

1. Open the **[BCP Clock installer](https://honzaskypala.github.io/bcp-clock/)** in Chrome or Edge.
2. Connect the clock to the computer with the USB-C cable, directly, not through a USB hub.
3. Click **Install**, choose the port of the clock in the list (usually named *USB Serial*, *CH340* or
   *usbserial*) and click **Connect**.
4. Tick **Erase device**, confirm the installation and wait about two minutes until it finishes.
   The clock may beep while it is being installed; that is normal.
5. The clock restarts with BCP Clock. Continue with the [first setup](#first-setup).

> [!NOTE]
> Installing replaces the original Ulanzi firmware. If you may want to go back to it, make a
> [backup](#back-up-the-original-firmware) first.

If no port appears in step 3, try another cable or USB port. On Windows, install the
[CH340 USB driver](https://www.wch-ic.com/downloads/CH341SER_EXE.html) and reload the installer page.

#### Update

Open the [installer](https://honzaskypala.github.io/bcp-clock/) again and follow the same steps, but
leave **Erase device** unticked. The stored WiFi networks and settings are kept. The installed version is shown
at the bottom of the [configuration page](#configuration).

#### Back up the original firmware

Optional, for users comfortable with the command line. Before installing BCP Clock, read the whole
flash memory with [esptool](https://docs.espressif.com/projects/esptool/):

```sh
esptool.py --baud 921600 read_flash 0x0 0x400000 tc001-stock.bin
```

To restore the original firmware later: `esptool.py --baud 921600 write_flash 0x0 tc001-stock.bin`

#### Firmware file

Each [release](https://github.com/honzaskypala/bcp-clock/releases) contains the complete image
`bcp-clock-<version>.bin` for flashing with other tools, at offset `0x0`
(e.g. `esptool.py write_flash 0x0 bcp-clock-1.0.0.bin`). It erases the stored WiFi networks and settings.

### Ulanzi TC002 (original firmware)

The TC002 keeps its own firmware. A small program for the computer, the TC002 installer, adds BCP Clock to it over
WiFi. No cable and no other software are needed.

#### You need

- The clock set up and connected to your WiFi with the Ulanzi app, as described in its manual.
- A computer with macOS, Windows or Linux in the same WiFi network.

#### Install

1. Download the installer for your computer from the
   **[BCP Clock installer page](https://honzaskypala.github.io/bcp-clock/#tc002)** (or from a
   [release](https://github.com/honzaskypala/bcp-clock/releases): `bcp-clock-tc002-installer-<version>-<system>`).
2. Start it:
   - **macOS**: open the zip file and double-click `bcp-clock-tc002-installer`. macOS refuses the first start
     because the program is not signed by Apple: click **Done** (not *Move to Trash*), open **System Settings >
     Privacy & Security** and click **Open Anyway** next to the message about the installer. The installer does
     not start by itself: double-click it again and click **Open Anyway** in the dialog that appears, then confirm
     with Touch ID or an administrator name and password.
   - **Windows**: if the browser warns that the file is not commonly downloaded, choose **Keep**. Double-click
     the `.exe` file. If *Windows protected your PC* appears (the program is not signed), click **More info**
     and **Run anyway**. If Windows says *Smart App Control blocked an app*, it cannot be allowed for one
     program; Smart App Control would have to be turned off (Windows Security > App & browser control), which cannot
     be undone without resetting Windows; use another computer instead.
   - **Linux**: unpack the file and run `./bcp-clock-tc002-installer` in a terminal.
3. The installer searches the network for the clock. Confirm the clock it found, or type the clock's IP address
   (shown in the Ulanzi app).
4. It reads the clock (about 20 seconds), shows whether BCP Clock is installed and offers **Install or update**
   and **Uninstall**. Choose Install.
5. It saves a backup of the part of the clock it changes into the folder `BCP Clock TC002 backup` in your home
   folder and asks for confirmation. The clock restarts, which takes about a minute. Keep it switched on until
   the installer says it is done.
6. Continue with the [first setup](#first-setup).

#### Update and uninstall

- To update BCP Clock, run the installer again and choose Install. The settings are kept.
- An update of the clock's own firmware (in the Ulanzi app) removes BCP Clock from the clock's start; the
  installer then reports it as installed but not started. Run it again and choose Install.
- **Uninstall** puts the clock back into its original state and deletes the settings of BCP Clock.

#### What the installer changes

The clock's user interface starts from its `res` partition. The installer adds a small start-up library there,
which starts BCP Clock next to the user interface, and copies the program `bcpd` to the clock's data partition.
It writes `res` through the clock's own update function, the same way the clock installs Ulanzi's updates, and
it refuses to touch a clock whose `res` it does not recognise. It talks to the clock over adb on port 5555,
which the clock's firmware keeps open on the WiFi. Details: [docs/tc002.md](docs/tc002.md).

### Ulanzi TC002 (AWTRIX NG)

On a TC002 that runs [AWTRIX NG](https://github.com/Blueforcer/awtrix-ng), BCP Clock is an app of AWTRIX NG. It
has the same three [modes](#modes) and shows the countdown the same way. Tested with AWTRIX NG 1.3.0.

#### You need

- AWTRIX NG on the clock, connected to your WiFi; BCP Clock does not install it.
- A computer with macOS, Windows or Linux in the same WiFi network.

#### Install

Run the same [TC002 installer](#ulanzi-tc002-original-firmware-1) as for the original firmware (download and start
it as described there): it recognises which of the two the clock runs. Choose **Install or update**. It copies the
app over WiFi in a few seconds; nothing is flashed and no cable is needed. If the web page of AWTRIX NG has a
login, the installer asks for it. Continue with the [first setup](#ulanzi-tc002-awtrix-ng-2).

#### Update and uninstall

To update BCP Clock, run the installer again and choose Install; the settings are kept. **Uninstall** removes the
app and its settings.

### Build from source

For developers.

#### Ulanzi TC001

You need [PlatformIO](https://platformio.org/install), either as the VS Code extension or the CLI.

```sh
git clone https://github.com/honzaskypala/bcp-clock.git
cd bcp-clock
pio run                       # build (env tc001, the release configuration)
pio run -t upload             # flash over USB
pio device monitor -b 9600    # optional: serial console
```

A build contains a chosen set of features (WiFi manager, mDNS, battery monitoring, connection monitoring, ...).
Each file in `configs/` is one build configuration and defines its PlatformIO envs: `configs/tc001.ini` is the
release (`tc001`, all features) with its dev build `tc001-dev`; `configs/tc001-minimal.ini` leaves out the
optional features. Build another one with `pio run -e <env>`; add your own by copying a file. See
[docs/features.md](docs/features.md).

> [!TIP]
> Plug the TC001 directly into your computer. Uploading through a USB hub often fails.

#### Ulanzi TC002

The program `bcpd` is built with CMake: for the computer (to run the tests) and, with
[zig](https://ziglang.org/) as the cross compiler, as a static ARMv7 program for the clock.

```sh
cmake -S devices/tc002 -B .pio/tc002/host -G Ninja && cmake --build .pio/tc002/host   # computer, with tests
sh tools/tc002_deploy.sh <IP of the clock>                                      # build for the clock, install, restart
```

## First setup

### Ulanzi TC001

1. **Power on** the clock. A splash screen appears and the clock tries to connect to a known WiFi network.
2. On first start there is no known network, so the clock opens an **open WiFi network named
   `BCP-clock`** and scrolls the address of the setup page.
3. **Connect your phone** to `BCP-clock`. The setup page usually opens by itself (captive portal);
   if not, open the address shown on the display.

   <img src="docs/img/wifi-portal.png" alt="WiFi setup page (captive portal) on a phone" width="300">

   <sub>The setup page is optimised for phones, but works on a tablet or computer as well.</sub>

4. **Choose your WiFi network** and enter its password. Click Connect. The clock connects and synchronises its time.
5. With no event configured yet, the clock scrolls **`Config page http://<IP>`**. Open that address
   from a device in the same network.

   <img src="docs/img/config-page.png" alt="Configuration page on a phone" width="300">

   <sub>The configuration page is optimised for phones, but works on a tablet or computer as well.</sub>

6. **Paste the event** (the URL of the event page in BCP, or just its ID) and press Save.
7. The clock shows the event name, the round, or the countdown, depending on the state of the event.

### Ulanzi TC002 (original firmware)

1. Connect the TC002 to your WiFi with the Ulanzi app, as described in its manual; BCP Clock uses the
   clock's own WiFi connection.
2. After the clock is switched on, BCP Clock opens its **configuration page for 5 minutes** and scrolls
   **`Config page http://<IP>:8080`** once. Open that address from a device in the same network. Switching
   the clock off and on again opens the page again.
3. **Paste the event** (the URL of the event page in BCP, or just its ID) and press Save.
4. Turn the knob to **BCP**: it shows the event name, the round, or the countdown, depending on the state of
   the event.

While no event is set, or the event is invalid, the page stays open and the display repeats
`Invalid event ID` and the address.

### Ulanzi TC002 (AWTRIX NG)

The settings are part of the web page of AWTRIX NG: open `http://<IP of the clock>` from a device in the same
network, choose **Apps** and the gear next to **BCP Clock**. Paste the event (the URL of the event page in BCP,
or just its ID) and press **Save**.

To find the address of the clock, any of these shows it on the display:

- **In BCP mode, press the middle button briefly.** The address scrolls for a minute; press the button again to
  go back to the countdown earlier. The buttons have to belong to BCP Clock first: hold the knob until the green
  dot appears (see [Controls](#ulanzi-tc002-awtrix-ng)).
- **From any app, hold the middle button** to open the menu of AWTRIX NG, choose **Scripts**, then **BCP Clock
  settings** (a short press of the middle button confirms each).
- While no event is set, or the event is invalid, BCP mode shows the address by itself.

If you switched on the web login of AWTRIX NG, the clock cannot tell BCP Clock its address; look it up in your
router.

## Configuration

The configuration page is available:

- automatically, with no time limit, while the configured event is missing or invalid;
- after holding the **middle button** for 1 second, for 5 minutes (on the TC002 inside BCP, see
  [Controls](#controls));
- on the TC002 also for 5 minutes after the clock is switched on.

Its address is `http://<IP of the clock>` on the TC001, or `http://bcp-clock.local` (the hostname setting
followed by `.local`); on the TC002 it is `http://<IP of the clock>:8080`.

| Setting | Description | Default |
|---|---|---|
| Event | BCP event URL (e.g. `https://www.bestcoastpairings.com/event/AbCdEf123456`) or just the event ID | empty |
| Yellow | Remaining time below which the countdown turns yellow, as `m:ss` or `h:mm:ss` | `10:00` |
| Red | Remaining time below which the countdown turns red, as `m:ss` or `h:mm:ss` | `0:00` |
| Offline mode: Round | Length of the offline mode countdown, as `h:mm:ss` or `m:ss` | `1:00:00` |
| Chess clock: Round | Length of the whole round, both players together (each gets half), as `h:mm:ss` or `m:ss` | `1:00:00` |
| Acoustic signals | Beep when the countdown reaches a threshold: one long beep at yellow, three long beeps at red. The TC002 plays its own alarm sound at the volume set with its −/+ buttons (outside BCP); at volume 0 it stays silent | on |
| Brightness | TC001: brightness of the display, 10 to 100 %. A lower brightness makes the battery last longer. The TC002 sets its brightness with its own buttons | 100 % |
| Hostname | TC001: device name in the network: shown in the router's client list and used for the `.local` address of the configuration page. Letters, digits and hyphens, up to 32 characters. A change of the router name applies at the next WiFi connection. No effect on the TC002 | `BCP-clock` |
| Connect to unknown open WiFi networks | TC001: when none of the stored networks is in reach, the clock also tries networks without a password. Off: it connects only to the stored networks. Applies at the next WiFi connection. To use one open network, choose it in the WiFi setup portal, which stores it. Not shown on the TC002 | off |
| Password | Password needed to open the configuration page. Type it twice to set or change it; tick **Remove the password** to open the page to everyone again | none |

On the TC001 the same page lists the **stored WiFi networks**, where you can delete individual networks or all
of them. To add a new network, hold the **middle button** while powering on the clock to open the WiFi
setup portal.

The clock stores only a salted hash of the password. The page is plain HTTP, so the password is not encrypted on
its way through your network. The password protects the configuration page, not the WiFi setup portal of the
TC001.

**Forgotten password:** reinstall BCP Clock. It erases all settings, including the password.

- TC001: run the [installer](#ulanzi-tc001-3) again and tick **Erase device** (the stored WiFi networks are
  erased too).
- TC002: run the installer, choose **Uninstall**, then run it again and choose **Install**.

All settings survive reboots and updates: the TC001 stores them in the ESP32's non-volatile memory, the TC002
in the data partition of the clock.

### Ulanzi TC002 (AWTRIX NG)

The settings above are those of the TC001 and of the TC002 with its original firmware. On AWTRIX NG they are in
the web page of AWTRIX NG (**Apps**, the gear next to **BCP Clock**), there is no configuration page on port 8080,
and saving restarts the app:

| Setting | Description | Default |
|---|---|---|
| Event | BCP event URL or event ID | empty |
| Yellow from, Red from | Remaining time below which the countdown turns yellow or red, `m:ss` | `10:00`, `0:00` |
| Acoustic signals | Beep when the countdown reaches a threshold | on |
| Offline countdown: Round | Length of the offline mode countdown, `h:mm:ss` or `m:ss` | `1:00:00` |
| Chess clock: Round, both players | Length of the whole round (each player gets half) | `1:00:00` |
| Stay on screen | AWTRIX NG does not move on to its next app while BCP Clock is shown | on |

Brightness, volume, WiFi and the time are settings of AWTRIX NG, which also looks after the network itself: BCP
Clock shows no warning of a missing WiFi connection there.

## How it works

- Every 60 seconds (or when the right button is pressed), the clock fetches the event overview and
  the timer of the current round from the Best Coast Pairings API.
- The countdown itself is computed locally from the round end time and the system clock, so it runs
  smoothly between fetches. That is why accurate time matters.
- Most of the logic (parsing of the BCP data, countdown text and colours, round indicator, display
  decisions, the offline countdown and the chess clock) is shared by both devices and tested on the computer.

### Ulanzi TC001

- The time comes from NTP (`pool.ntp.org`) after each WiFi connection and is stored in the RTC, which is
  used if NTP is not reachable.
- The display runs in its own FreeRTOS task, so network requests do not freeze the countdown.

### Ulanzi TC002

- BCP Clock is the program `bcpd`, started at boot next to the clock's own firmware. It draws each frame
  of the 52×16 display and hands it to the firmware as the picture of its custom app **BCP**.
- The time and the WiFi connection come from the clock's own firmware.
- `bcpd` reads the buttons and the knob next to the firmware; from the firmware's log it learns when BCP is
  on the display and whether you entered it, so the buttons act only inside BCP.
- The BCP fetch runs in its own thread, so it does not stop the scrolling text.

### Project structure

Shared code is in `lib/`, the code of each device in `devices/<device>/`.

Shared by both devices:

| Path | Contents |
|---|---|
| `lib/core/` | Hardware independent logic: parsing of the BCP data, countdown text and colours, round indicator, display decisions, offline countdown, chess clock |
| `lib/modes/` | The modes on top of the hardware abstraction: BCP mode (data refresh, display decisions), offline mode, chess clock |
| `lib/hw/` | Hardware abstraction (`Hw` interface), implemented by each device |
| `lib/bcp/` | Best Coast Pairings API client |
| `lib/config/` | Settings storage and the configuration web server |
| `lib/webui/` | Shared look of the web pages |
| `lib/gfx/` | Graphics helpers on top of Adafruit GFX: scrolling text, progress indicator, UTF-8 fonts |
| `lib/features/` | Build features (`buildfeatures.h`): checks of the feature switches of a build |
| `lib/devlog/` | Debug output of the dev build |

Ulanzi TC001 (PlatformIO):

| Path | Contents |
|---|---|
| `devices/tc001/src/` | Main loop: modes, buttons, mode switching; serial console of the dev build |
| `devices/tc001/lib/tc001/` | TC001 implementation of the hardware abstraction (matrix, buttons, display task) |
| `devices/tc001/lib/wifimgr/` | WiFi manager with captive portal, NTP and RTC time synchronisation |
| `configs/` | Build configurations: which features a build contains |
| `install/` | Browser installer page |

Ulanzi TC002 (CMake):

| Path | Contents |
|---|---|
| `devices/tc002/daemon/` | The program `bcpd`: main loop, TC002 implementation of the hardware abstraction, display output, buttons |
| `devices/tc002/arduino/` | The Arduino layer for Linux, so the shared code compiles unchanged |
| `devices/tc002/bootstrap/` | The start-up library that starts `bcpd` at boot |
| `devices/tc002/fonts/` | Font drawings, generated into the fonts of `bcpd` |
| `tools/tc002-installer/` | The TC002 installer (Go): finds the clock, adds the start-up library to its `res` partition and copies `bcpd` |

Tests and tools:

| Path | Contents |
|---|---|
| `test/native/` | Unit tests of the shared code, run on the computer (and in the TC002 build) |
| `test/tc001/` | Unit tests run on the TC001 |
| `tools/` | Helper scripts: builds, release, deploy to the TC002, font generator, git pre-commit hook |

## Testing

```sh
pio test -e native                          # unit tests on the computer, no device needed
pio test -e tc001                           # unit tests on the TC001 connected over USB
python tools/bcp_contract.py <eventId>      # checks the live Best Coast Pairings API
sh tools/build_configs.sh                   # builds every build configuration in configs/
```

The tests on the computer cover the hardware independent logic in `lib/core` and the web page helpers: parsing of
the event ID, of the BCP responses and of the times, colour thresholds, the countdown text and colours, the round
indicator, what the display shows, when the clock reboots, and how the TC002 tells that BCP was entered. They
take a few seconds. The TC002 build runs the same tests (`ctest` in its build folder).

The tests on the TC001 cover what needs the real hardware: fonts, UTF-8 text rendering, scrolling text, the
progress indicator, time conversion and settings storage (in a separate namespace, your settings are not touched).
They replace the firmware on the clock, so flash it again afterwards (`pio run -t upload`).

The contract test calls the unofficial BCP API with a real event and checks that the responses still have the
fields and formats the clock expects. Run it by hand, e.g. when the clock stops showing data.

A git pre-commit hook runs the tests before every commit and stops the commit on a failure. The tests on the
computer run always; every build configuration is built when the commit changes code; the tests on the TC001 only when the commit changes code they cover (graphics, settings,
time parsing), and then the production firmware is flashed back. If they are needed and the clock is not
connected, the commit is stopped; `SKIP_DEVICE_TESTS=1 git commit` skips them. Turn the hook on once per clone:
`git config core.hooksPath tools/git-hooks`.

## Troubleshooting

### Ulanzi TC001

| Problem | What to do |
|---|---|
| The WiFi setup portal opens on every start | No stored network is in range, or the clock connected but could not synchronise time (`Error: NTP time sync failed`). Check that the network has internet access. |
| The setup page does not open by itself on iPhone | In Settings → Wi-Fi → ⓘ next to `BCP-clock`, turn on **Auto-Login**, then forget the network and connect again. Or open the address shown on the display in the browser. |
| `Invalid event ID, please configure.` | The event was not found in BCP. Open the configuration page and check the event URL or ID. |
| The clock reboots by itself | It lost WiFi or could not connect to BCP 5 times in a row (about 5 minutes) and restarts to recover. Check the WiFi network and internet access. |
| Installation, upload or serial monitor fails | Connect the clock directly, without a USB hub, and use a data cable. On Windows, install the [CH340 USB driver](https://www.wch-ic.com/downloads/CH341SER_EXE.html). |
| Need more details | Build from source and flash the dev build (`pio run -e tc001-dev -t upload`). It prints debug output and has a command console on the serial port at 9600 baud, see [docs/dev-build.md](docs/dev-build.md). |

### Ulanzi TC002

| Problem | What to do |
|---|---|
| The buttons change the volume instead of controlling BCP Clock | Enter BCP first: short knob press, then hold the knob (see [Controls](#controls)). |
| The configuration page does not open | Use the port: `http://<IP of the clock>:8080`. The page closes 5 minutes after it was opened; hold the middle button inside BCP, or switch the clock off and on. |
| `Invalid event ID` | The event was not found in BCP. Open the configuration page and check the event URL or ID. |
| The installer finds no clock | The clock and the computer must be in the same WiFi network (not a guest network). Run the installer again. Or type the clock's IP address, shown in the Ulanzi app. |
| On macOS the installer does not work from iTerm2, Warp or another terminal app (no clock found, `no route to host`) | Run it in the standard macOS **Terminal**. |
| The clock does not come back after the installation | Wait two more minutes, then switch it off and on. If its own apps work but BCP is missing, run the installer again. |
| Need more details | The log of `bcpd` is in `/tmp/bcpd.log` on the clock, see [docs/tc002.md](docs/tc002.md). |

## Roadmap

Planned features and known tasks are tracked in [TODO.md](TODO.md). Highlights:

- the first release for the Ulanzi TC002 and both chess clock players at once on its larger display

## History

The project started in MicroPython. During development it hit the limits of that environment
(mainly available memory), so it was rewritten from scratch in C++ with the Arduino framework.
The original MicroPython code is still in the repository history up to
[commit f7299192](https://github.com/honzaskypala/bcp-clock/tree/f7299192a644fcca563c471fa8951567b8548e41).
Support for the Ulanzi TC002 followed, reusing the same code on Linux.

## Disclaimer

This project is not affiliated with, endorsed by, or supported by Best Coast Pairings or Ulanzi. It uses an
unofficial, undocumented API that may change or stop working at any time. HTTPS connections to the
API are made without certificate validation.

## License

Released under the [WTFPL](http://www.wtfpl.net/) – Do What The F*ck You Want To Public License.

## Credits

- [Adafruit GFX Library](https://github.com/adafruit/Adafruit-GFX-Library)
- [FastLED](https://github.com/FastLED/FastLED) and [FastLED NeoMatrix](https://github.com/marcmerlin/FastLED_NeoMatrix)
- [ArduinoJson](https://arduinojson.org/)
- [ArduinoFake](https://github.com/FabioBatSilva/ArduinoFake) for the unit tests on the computer
- [RTClib](https://github.com/adafruit/RTClib)
- [Mbed TLS](https://github.com/Mbed-TLS/mbedtls) for HTTPS on the TC002
- [rroels/ulanzi_tc001_hardware](https://github.com/rroels/ulanzi_tc001_hardware) for the TC001 hardware documentation
