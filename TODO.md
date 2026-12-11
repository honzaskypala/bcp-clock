# TODO for BCP-clock project

## main related

## TC001 hardware related
- [ ] bliking every 0.5 sec instead of 1 sec
- [ ] blink red (over time) always
- [ ] blink green (time to start) last 2 minutes
- [ ] show finished tables + config top / bottom / none

## TC002 support (see docs/tc002.md)
Requirements: stock firmware and its apps stay, BCP Clock is an extra app; everything runs on the clock (no NAS/PC). Device available since 2026-12 (firmware 2.0.4).
- [ ] TC002: does a custom app join the automatic carousel or only via `switchDiyApp`? real frame rate of the display
- [ ] TC002: colours tuned for the TC002 panel (now the TC001 values); higher-resolution fonts
- [ ] TC002: acoustic signals at the thresholds (the setting has no effect on the TC002 yet)
- [ ] TC002: recovery test (reset key / zkdaemon recovery reflash the older `res`); reinstall after official OTA updates
- [ ] TC002: installer for end users (today developer tools, adb and flashing `res`)
- [ ] TC002: AWTRIX NG test on the device (overwrites `res` and the bootstrap; ask first)

## GFX related
- [ ] add negative chars to the font, eg. 🅽
- [ ] [emojis](https://unicode.org/emoji/charts/full-emoji-list.html) support
- [ ] emoji graphens support, eg. country flags
- [ ] clip on text buffer
- [ ] rainbow effect on screen, option to limit it on a clipped area

## Config related
- [ ] option to have config web password protected
- [ ] refresh interval configurable
- [ ] option to use small font always (even when displaying mm:ss only)
- [ ] option to show rounds at top / bottom / none

## WiFi Manager related
- [ ] add callback to to validate established connection. Move NTP timesync out of WiFi Manager and have it run through the callback.
- [ ] test for captive portal and consider a failure if we cannot get real public internet response

## General

## Done
- [x] [TC002] Visible sign while our app is entered: the top left pixel glows dim green (0, 96, 0), drawn by `Tc002Hw` over the pushed frame (top left like the TC001 status alerts); README and docs/tc002.md updated
- [x] [GFX] [Bugfix] `GFXanimation::step()`/`draw()` pure virtual (were declared but never defined, so the TC002 build linked only with optimisation and `-fno-rtti`); the TC002 `-fno-rtti` workaround removed
- [x] [Security] TLS certificate of the BCP API verified on the TC001 and the TC002 (was `setInsecure()`): roots in `lib/bcp/bcproots.cpp` (Amazon Root CA 1–4, Starfield Services G2, ISRG Root X1/X2, GTS Root R1, 10.5 KB PEM), `setCACert()` in `requestBcp()`; TC002 shim `WiFiClientSecure::setCACert()`; dev console `badca on|off` (wrong root, TLS must fail); tests `test_bcp_tls` (TC002 build, live API) and `tools/tc001_tls_check.sh`. TC001 +10 532 B flash (86.0 → 86.8 %), RAM unchanged
- [x] [TC002] Font bitmaps packed with overlaps as F3x5: `pack()` and `repack` in `tools/tc002_fontgen.py` (contained glyphs reuse bytes, the longest overlap goes to the end or start, free bits of the last byte); F4x6Text 1533 → 864 bytes, F7x12 125 → 121 bytes, glyph pixels unchanged (checked glyph by glyph)
- [x] [Docs] README "Project structure" grouped: shared code, Ulanzi TC001, Ulanzi TC002, tests and tools; missing `lib/webui`, `lib/devlog`, `install/`, `tools/` added
- [x] [Docs] docs/tc002.md revised: "Ulanzi TC002" with a status summary and code map, shared code section for the current `lib/` reuse, stale headings and `bcpd --run` fixed, open issues list; TODO TC002 items updated
- [x] [Docs] CLAUDE.md describes BCP Clock as software for pixel clocks with a table of supported devices (TC001 released, TC002 in development), TC002 build/deploy/log notes and invariants; MicroPython history dropped (stays in README)
- [x] [TC002] [Bug] Config page did not load after its first 5 minutes: the `logcat` child of `bcpd` inherited the listening socket (and the PID file lock), so a restarted config server failed with "Address in use"; the child now closes all inherited descriptors
- [x] [TC002] [Refactor] `Hw` implementation for 52x16 on top of `Tc002Screen` so the TC001 modes run on the TC002: modes moved to `lib/modes/` (`modelist.h` = `modes[]` of the build), shared by both devices; `Tc002Hw` (`devices/tc002/daemon/tc002hw.*`) with a display thread (keys, stock log, screen, frames), knob short press = `BUTTON_MODE`; `bcpd` uses the shared modes, `timermodes.*` and its own BCP logic removed; `Hw::reconnect()` replaces `WiFi` calls in the BCP mode; `bcpd` built with `BCP_DEV` (debug lines in its log). No status overlay on the TC002 (no connection monitor there). TC001 +96 B flash, RAM unchanged
- [x] [Refactor] Device code in `devices/<device>/`: TC001 application `devices/tc001/src/` (was `src/`), `Tc001` in `devices/tc001/lib/tc001/` (was `lib/hw/`), `devices/tc001/lib/wifimgr/`, TC002 in `devices/tc002/` (was `tc002/`), device tests in `test/tc001/`; shared code stays in `lib/`. TC001 firmware code unchanged (only the ELF hash in the image differs)
- [x] [Docs] README for more devices: "A tournament round timer for pixel clocks", "Supported devices", a subsection per device (Ulanzi TC001, Ulanzi TC002) in the chapters where they differ; TC002 controls, setup, configuration, how it works, troubleshooting
- [x] [TC002] [Feature] Text font F4x6Text (own design, the whole F3x5 range: ASCII, Latin, Cyrillic, punctuation, arrows, flag letters; 503 glyphs) drawn in `tc002/fonts/f4x6text.txt`, generated by `tools/tc002_fontgen.py` (accents composed, previews); event name and "Round N" on the TC002 in F4x6Text, messages stay F3x5
- [x] [TC002] [Bugfix] Arduino shim `Print::write(buffer, size)` stopped at the first byte a sink returned 0 for, as UTF8canvas16 does inside a UTF-8 sequence: texts on the TC002 were cut at their first non-ASCII character; now every byte is written, as the ESP32 core
- [x] [TC002] [Feature] Countdown font F7x12 (`tc002/daemon/f7x12.h`, own design: digits 7×12 px, 2 px strokes, fixed width) instead of F4x6 scaled 2×; 2 px around the colon for mm:ss, 1 px for h:mm:ss so it fits the 52 px width
- [x] [TC002] [Feature] `bcpd`: offline mode and chess clock of the TC001 (`tc002/daemon/timermodes.*` over `lib/core`, state and mode saved); inside our app a short knob press switches BCP → offline → chess clock, the middle button no longer switches the mode; mode name for 5 s; the countdown sits in the middle of the height without a round indicator, the chess clock bar at the edge; `AppFocus` tracks the stock UI level, so a long knob press on the menu level no longer counts as entering; README TC002 buttons per mode
- [x] [TC002] [Feature] `bcpd`: −/middle/+ act as on the TC001 while the user has entered our app in the stock UI (long knob press); entering derived from the stock UI log (`logcat`, `tc002/daemon/stocklog.*`) and the knob (`lib/core/appfocus`, native tests); + = refresh, long middle = config page; the knob stays with the stock UI (the 3 s knob press is gone)
- [x] [TC002] [Feature] `bcpd`: long knob press (3 s) opens the config page for 5 minutes and scrolls its address, read from `/dev/input` next to the stock UI (`tc002/daemon/inputkeys.*`, `PressDetector` from `lib/core`); buttons and knob mapped in docs/tc002.md "Buttons and knob"; a text scrolled once clears behind it (right padding 8 as on the TC001, before a lit bar stayed after the address)
- [x] [TC002] [Bugfix] `bcpd`: BCP refresh in its own thread (pthread, 512 KB stack), the display loop keeps running; before, the ~1 s refresh every minute stopped the scrolling text, which then caught up fast
- [x] [TC002] [Feature] Daemon phase 5: `bcpd --from-bootstrap` (detached, log in `/tmp/bcpd.log` trimmed over 256 KB, single instance via `/tmp/bcpd.pid`, waits for the display firmware, network and clock, clean stop on SIGTERM removes the app); `tools/tc002_deploy.sh` builds, installs to `/data/bcp` and restarts it; installed on our TC002, starts at boot (3 s, ready ~11 s); docs/tc002.md "Deploy and autostart"
- [x] [TC002] [Feature] Daemon phase 4: `lib/config` unchanged over shims (`Preferences` in `$BCP_DATA_DIR/settings.json`, default `/data/bcp`, atomic writes; own small `WebServer` on port 8080 instead of cpp-httplib; FreeRTOS mutex, NVS, `Serial`, `WifiMgr` stand-ins); `bcpd --run <clock>` takes the event from the settings, the config page runs 5 minutes after the start (its address scrolls once) and with no timeout while the event ID is invalid (no buttons on the stock firmware), a saved event is fetched at once; tested on the TC002 from `/tmp`; TC001 firmware byte-identical; docs/tc002.md "Settings and config page"
- [x] [TC002] [Feature] Daemon phase 3: 52×16 rendering with Adafruit_GFX and `lib/gfx` unchanged (`Tc002Screen`), layout agreed with the user (countdown 12 px high on top: mm:ss F4x6 2×, h:mm:ss F3x5 2× with a narrow colon, hh:mm:ss F4x6 1×2; round indicator on the two bottom rows, centred), frame output to the stock custom app (`db`) or AWTRIX NG (`bitmap`, untested) with auto-detection; `bcpd --run <clock> <event>` shows a live event on the TC002 (CPU ~0.2 %, RSS 832 KB); TC001 firmware byte-identical; docs/tc002.md "Display layout"
- [x] [TC002] [Build] Daemon phase 2: `lib/bcp` compiles unchanged for Linux over a shim `HTTPClient`/`WiFiClientSecure` (mbedTLS 3.6 LTS, HTTP/1.0, 5 s timeouts) plus `Stream`/`Print`; no certificate verification, as on the TC001; `bcpd --fetch <id>` fetches a live event on the TC002 in ~1.4 s with 748 KB peak RSS (binary 634 KB); TC001 firmware byte-identical; docs/tc002.md "Daemon `bcpd`: build"
- [x] [TC002] [Build] Daemon phase 1: CMake project `tc002/` (host build and static ARMv7 musl build with zig), Arduino shim (`String` on `std::string`, `millis()`) so `lib/core` compiles unchanged, `bcpd --version`; all 13 native test suites pass on the Mac and on the TC002; TC001 firmware byte-identical; docs/tc002.md "Daemon `bcpd`: build"
- [x] [TC002] [Research] AWTRIX NG on the TC002 from its docs (nothing installed): replaces `res` with its own loader (exclusive with our bootstrap), own native program via `/data/awtrix-ng/state/autostart`, pushed apps with a full 52×16 `bitmap`, Berry scripts with HTTPS/settings/buttons; one native daemon with two output backends serves both paths; docs/tc002.md "AWTRIX NG path"
- [x] [TC002] [Firmware] Modified res (bootstrap `libbcpboot.so`) flashed to mtd3 of our unit through the vendor upgrade path: verified byte for byte, the stock UI starts through the bootstrap, the clock behaves as before (no daemon yet); upgrade properties restored; docs/tc002.md "Flashing res"
- [x] [TC002] [Research] Flash procedure for res prepared (not executed): vendor upgrade path (`/data/update.img`, `zkupgrade` properties, UI restart), `update.img` format checked with atomicstack's tool (byte-exact repack of our recovery image), modified image and a return image of the stock res built and verified, ways back documented; docs/tc002.md "Flashing res"
- [x] [TC002] [Research] Volatile test of the bootstrap (everything in `/tmp`, nothing flashed): the stock UI starts through `libbcpboot.so`, the detached daemon reaches the stock API after ~4 s and shows its custom app, a second instance exits on the lock, restore leaves only `libzkgui.so` mapped; docs/tc002.md
- [x] [TC002] [Build] Bootstrap library `tc002/bootstrap/bcpboot.c` (keeps the stock UI via `DT_NEEDED /res/lib/libzkgui.so`, starts `/data/bcp/bcpd` detached unless missing or `/data/bcp/disable`) and `tools/tc002_build_res.sh` (builds a res image from a stock mtd3 dump and verifies that only `EasyUI.cfg` and the library differ); image for our unit built, not flashed
- [x] [TC002] [Research] Flash backup of all mtd partitions (read-only nodes, verified twice) and boot analysis: init.rc, zkdaemon, libzkgui – no autostart hook in writable storage, `res` patch stays the only route (bootstrap via `startupLibPath`, or an `hciattach` wrapper); recovery image holds an older `res` (2026-08-21); docs/tc002.md "Flash backup and boot analysis"
- [x] [TC002] [Research] Feasibility check on the stock firmware 2.0.4 (adb, `/tmp` only): custom app pushed over HTTP shows a 1/s countdown and a full 52×16 `db` bitmap, does not survive a reboot; loopback push from a binary on the clock, DNS and UTC time work; system OpenSSL 1.1.0i unusable, HTTPS to BCP works with a static Zig binary and an embedded CA bundle (~850 ms, 1.4 MB RSS); Zig 0.17 `statx` pitfall on kernel 4.9; docs/tc002.md "Feasibility results"
- [x] [TC002] [Docs] Network exploration of the user's TC002 (read only): firmware 2.0.4, ports 80 + 5555, stock web UI `/settings/*` and its read endpoints, adb over WiFi without AUTH, how Ulanzi Studio talks to the clock; GitHub/web check: official protocol unchanged since 2026-09-22, AWTRIX NG now supports the TC002 (alternative if the stock-firmware requirement is dropped); docs/tc002.md "Our unit"
- [x] [Config] [Bug] Reboot on a long Mid press: when the previous config server had stopped on its timeout, the event task saw the stale timeout while `loop()` was still starting the new server and stopped it (`MDNS.end()` during `MDNS.begin()` → `assert failed: vQueueDelete`); start, stop and `handleClient()` of the config server now run under a recursive mutex in `CConfig` (also covers BCP mode stopping the server while a request is served); reproduced and verified on the TC001 with `midlong` after the timeout
- [x] [Config] [Feature] Display brightness 10–100 % (step 10, default 100 %) on the config page (section Display, range slider), NVS `config/bright`, applied at startup and after a save (`Hw::setBrightness`, FastLED brightness); build feature `BCP_FEATURE_BRIGHTNESS` (+1 KB flash in `tc001`); `lib/core/brightness` with native tests
- [x] [Main] [Feature] Chess clock (feature `BCP_MODE_CHESS`): round length on the config page (default 1:00:00), half per player; Right = left player on turn (blue bar at the left), Left = right player (bar at the right), short Mid = pause / reset / next mode; thresholds halved, beeps per player; TC001 shows the player on turn, `CountdownDisplay` carries both (TC002 can show both); a time touching the bar (hh:mm:ss) moves one pixel; state in NVS (`state/chess`), runs on while the clock is off; logic in `lib/core/chessclock` (two `ManualTimer`s)
- [x] [Main] [Feature] Offline mode (feature `BCP_MODE_OFFLINE`): countdown of a length set on the config page (default 1:00:00), Right = start / resume, short Mid = pause / next mode, Left = reset when stopped; same colours, thresholds and beeps as BCP, no round indicator, no connection monitoring; computed from the end time and saved in NVS (`state/offline`), so it runs on while the clock is off; logic in `lib/core/manualtimer`; boot without WiFi in a mode that does not need it (stored networks only, then time from the RTC), short Mid leaves the portal of BCP mode to offline mode, long Mid without WiFi shows `No WiFi`; durations accept h:mm:ss (`1:00:00`, also the thresholds; signed values fixed); countdown without round indicator one row lower; a finished scrolling text no longer ends the next message; new build config `tc001-offline` (no WiFi, ~370 KB)
- [x] [Main] [Feature] Modes: `Mode` interface (`src/mode.h`), the former main loop is BCP mode (`src/bcpmode.*`, feature `BCP_MODE_BCP`); short Mid = next mode, long Mid (1 s, without waiting for the release) = config page; mode name in f3x5 for 5 s or scrolled once, any button ends it (also the config page address); last mode stored in NVS (`config/mode`); buttons polled in handleEvents (`lib/core/buttons`, 30 ms debounce, queue to loop), Left button read; countdown passed to the Hw as a `CountdownDisplay` copy; mm:ss shows total minutes (a one hour countdown starts at 60:00); dev console `left`, `right`, `mid`, `midlong`
- [x] [General] [Build] Build by features: build configurations in `configs/*.ini` (PlatformIO `extra_configs`, `-D BCP_FEATURE_*=0|1`), checks and dependencies in `lib/features/buildfeatures.h`; WiFi manager, mDNS, battery monitoring and connection monitoring are features (code, config page sections, dev console commands); envs renamed `nodemcu-32s` → `tc001`, `dev` → `tc001-dev`, new `tc001-minimal` (-33 KB flash); `tools/build_configs.sh` builds every configuration (pre-commit hook, release workflow); docs/features.md
- [x] [Hw] [Battery] Battery thresholds calibrated by one discharge (full brightness, white countdown, 112 min on battery, ADC median 2514 -> 2256): low < 2321 (~30 min left), critical < 2288 (~10 min left), hysteresis 10; percentages removed; dev console `battery [raw|off]` and `battlog [start [sec]|stop]` (calibration log in NVS)
- [x] [Hw] Rounds >= 10 hours: countdown in hh:mm:ss shifted 2 px left (x=1) so it fits the display; a round starting with two-digit hours keeps them until the end (09:59:59, ...), also paused and time to start >= 10 h; over time stays -h:mm:ss (-hh:mm:ss does not fit)
- [x] [Main] [Hw] Connection indicator: blinking status pixel amber (WiFi lost) or magenta (WiFi up, BCP connection or HTTP error), from the 4th failed refresh in a row a WiFi icon / unplugged plug icon in the alert cycle (content, battery, connection icon, 5 s each); WiFi outages now count toward the reboot after 5 failures like BCP connection errors; icon cycle moved to `lib/core/statusalert`; dev console `wififail on|off`, connection alert in `status`, `A` (amber) in `screen`; flash stays at 85.4 %
- [x] [Hw] [Battery] Low battery warning: < 10 % blinking red status pixel top left, < 5 % red empty battery icon alternating with the content every 5 s (not during the config message after Mid); battery on GPIO 34, median of 15 readings, hysteresis 2 %; status overlay in `Tc001::showMatrix()` ready for more indicators stacked in column 0; dev console `battery [pct|off]`; flash +6.7 kB (84.9 % -> 85.4 %, of which 5.6 kB is the Arduino ADC driver), RAM +1 kB
- [x] [Config] [Refactor] mDNS moved from main.cpp to CConfig: announced only while the config server runs, restarted there on a hostname change
- [x] [General] [Release] v1.0.2: install page loads the manifest bypassing the GitHub Pages cache (max-age=600 kept showing and offering the previous release)
- [x] [General] [Release] v1.0.1: installer page and README say to tick "Erase device" on the first installation (ESP Web Tools leaves it unticked by default)
- [x] [General] [Release] First release v1.0.0: browser installer (ESP Web Tools, `install/index.html`) on GitHub Pages, `tools/build_release.sh` builds the firmware with `BCP_VERSION` and the merged image, `.github/workflows/release.yml` publishes a GitHub Release and the installer on a pushed `v*` tag; firmware version in the configuration page footer (+128 B, 84.9 %); README Installation rewritten for non-developers, work-in-progress warning removed
- [x] [General] [Docs] README tagline: works with any game system, as long as the tournament is run on BCP
- [x] [General] [Docs] README pictures in `docs/img`: cover photo, animated GIF of all display states (dark/light variant via `<picture>`), WiFi portal and configuration page screenshots, labelled button photo; "Acoustic signals" row in the Configuration table, "Click Connect" in First setup
- [x] [General] [Docs] CLAUDE.md slimmed to ~100 lines to save context; details moved to `docs/` (`architecture.md`, `dev-build.md`, `bcp-api.md`, `contracts.md`, `tc002.md`)
- [x] [TC001] [Feature] Acoustic signals at thresholds: one 2 s beep when the countdown reaches the yellow threshold, three 2 s beeps (1 s gaps) at red. Non-blocking (`Tc001::stepBeep` in `handleEvents`, LEDC square wave on GPIO 15, pin pulled down again afterwards), no beep on the first redraw or while paused. Crossing detection and patterns in `lib/core/countdown` (native tests). Config checkbox "Acoustic signals" (NVS `beep`, default on), dev console `beep yellow|red`. Production firmware 7 628 B larger (84.3 % → 84.9 %)
- [x] [General] [Refactor] Debug output merged with the dev build: `DEV_LOG` macro (`lib/devlog/devlog.h`) prints to `Serial` only with `BCP_DEV`, in production it emits nothing; `Print *debugOut` parameters/members removed from `Tc001`, `WifiMgr.connect`, `Config` and `main.cpp`, unused `Tc001::debugPrintln` removed. Production firmware 10 348 B smaller (85.1 % → 84.3 %)
- [x] [General] [Refactor] Long functions split (target ≤ 30 lines): WiFiMgr `startConfigPortal` (`startAccessPoint`, `registerPortalRoutes`), `connect` (`runPortal`), `handleRoot` (`appendScannedNetworksHtml`, page CSS/script as constants); Config `handleConfigRoot` (`statusMessage`, `appendConfigFormHtml`, CSS/script constants); `updateDisplay` (`collectDisplayInputs`, `applyDisplayAction`); `formatCountdown` (`formatTime`); `decideDisplay` (`decideValidEvent`); Tc001 `showMessage` (`showErrorMessage`, `showInfoMessage`); `ScrollingText::append` reuses `createCanvas`. No behaviour change, firmware 196 B larger
- [x] [WiFi Manager] [Bugfix] Memory leak: `scanAndSort()` now calls `freeScanData()` before scanning, so a Rescan in the captive portal no longer leaks the previous scan arrays (a failed Rescan leaves the list empty)
- [x] [General] [Refactor] Less nesting (guard clauses, extracted functions): WiFiMgr `connect` (known/open network passes) and `scanAndSort` (driver/fallback results, sort), shared `readStoredList`; Tc001 `handleEvents` (`handleMidButton`, `stepAnimations`) and `write` (`showMessage`); `loop()` (`handleConfigUpdate`, `refreshEventData`); round indicator layout; Config guard clauses. UTF-8 decoding and font segment lookup shared by UTF8canvas16 and ScrollingText (`lib/gfx/fontsegment.h`, inline). No behaviour change, firmware 20 B smaller
- [x] [General] [Refactor] Function and method names start with a verb (e.g. `updateDisplay`, `sealSnapshot`, `showSplashScreen`, `handleEvents`, `WebUI::buildPageStart`/`escapeHtml`); bool getters use `is`/`has` (`isValid`, `isStarted`, `hasTimeSyncFailed`), value getters stay nouns. No behaviour change, firmware size unchanged
- [x] [General] [Tests] Device test firmware silences the buzzer as the first thing in `setup()` (the TC001 whistled during and after device tests)
- [x] [BCP] JSON responses parsed directly from the HTTP stream instead of `getString()` (no ~6 KB body String on every refresh); requests use HTTP/1.0 so the body is never chunked
- [x] [General] [Refactor] String replaced where it pays off: countdown text built with snprintf into a char buffer (no heap allocations in the per-second redraw), BCPEvent/Config getters return `const String&`, "Round N" and splash text without String. String cannot be removed completely (ESP32 core WebServer/HTTPClient/Preferences APIs use it)
- [x] [BCP] Event overview fetched from BCP API v2 (`/v2/events/<id>`) with a JSON filter keeping only name and status; the timer stays on v1 (no v2 exists)
- [x] [General] [Tests] Git pre-commit hook (tools/git-hooks): native tests on every commit, TC001 tests only when related files are staged, then production firmware is flashed back
- [x] [GFX] [Bugfix] Scrolling text width skips invalid UTF-8 bytes like the canvas does (a lone byte 0xA0–0xFF was counted as a Latin-1 character)
- [x] [Hw] [Bugfix] Round indicator centred also in the last round (16–30 rounds): only the gaps actually drawn around the current round are reserved
- [x] [GFX] [Bugfix] Text appended to a scrolling text (e.g. a message after an error) keeps the UTF-8 segmented font, so non-ASCII characters are drawn
- [x] [General] [Tests] Unit tests: `pio test -e native` on the Mac (event ID, BCP JSON and time parsing, thresholds, hostname, WiFi list, countdown text/colour, round indicator, display/refresh decisions, message prefixes, RTC snapshot, web UI), `pio test -e nodemcu-32s` on the TC001 (fonts, UTF-8 canvas, scrolling text, progress indicator, newlib time, config in NVS), `tools/bcp_contract.py` for the live BCP API; testable logic moved to lib/core without behaviour change
- [x] [General] [Docs] Documented that loop() and the display task both run on Core 1 (time-sliced); Core 0 is left to the WiFi stack
- [x] [WiFiMgr] [Minor] Time zone set to plain UTC (no daylight offset), so logged times match the console and BCP times
- [x] [General] [Refactor] Code review cleanup: unused urlEncode and _serverTimedOut removed, lastDataRefresh typed as millis(), named RTC plausibility constant, GFXanimation virtual destructor and isActive default
- [x] [Hw] [Bugfix] Progress indicator moves between columns 0 and 31 (was -1 and 30)
- [x] [Config] [Feature] Hostname setting applied: DHCP hostname and mDNS (config page at `http://<hostname>.local`), sanitized to letters, digits and hyphens
- [x] [General] [Feature] Dev build: `portal` console command (reboot into captive portal), portal HTTP request logging; README notes iPhone Auto-Login for the captive portal
- [x] [Config] [Refactor] Captive portal and config page share one page template and CSS (lib/webui); main buttons labelled Save / Connect; styled "Connected" page
- [x] [Hw] [Bugfix] Countdown redrawn once per second on the second change instead of ~47 times per second (stopAnimations() reset the redraw timer)
- [x] [Hw] [Refactor] Display state only says what is shown and is set only by the Hw implementation (CONFIG_REQUIRED / CONFIG_MESSAGE instead of DONT_UPDATE / ENFORCE_REFRESH, redrawRequested flag, Hw::displayCountdown()); Hw methods use the event parameter; unused serial.h removed
- [x] [BCP] [Bugfix] Timer data (incl. pause state) cleared on round change, for a round without timer (`{}`) and on 404; connection errors keep the last timer data
- [x] [Hw] [Bugfix] No crash (division by zero) when the event has a running timer but zero rounds; the round indicator is skipped
- [x] [Hw] [Bugfix] Invalid event ID message shown in red before the looping config page address; no extra static text print in the message display
- [x] [GFX] [Bugfix] Looping scrolling text with appended part (newStart) no longer flashes the first part before restarting; bitmap drawn with correct row stride
- [x] [Config] [Bugfix] Config page: no double URL decoding of form values, HTML-escaped values in the form, deleting stored WiFi networks works again (route mismatch) and uses the DELETE method in both config page and captive portal
- [x] [Hw] [Bugfix] Display mutex: loop() and eventHandler no longer draw to the matrix or delete animations concurrently; UTF-8 decoder state per object instead of static
- [x] [Main] [Bugfix] Recover from WiFi/BCP outages: reboot only on connection errors with WiFi up, keep event data across reboot (RTC memory), config page only for invalid event ID, captive portal times out after 5 min and retries stored networks
- [x] [General] [Feature] Dev build (`pio run -e dev`) with debug output and serial console (status, screen dump, buttons, timeshift, fake event data)
- [x] [Hw] [Feature] Pressing right button refreshes data and updates display immediately
- [x] [Config] [Feature] Event field gets ⨂ at the right end to erase the content
- [x] [WiFiMgr] [Minor] Move button to delete all stored networks to the same line as section header, far right; this is for the user to not mistake the button with the main submit button of the form
- [x] [Config] [Minor] Align the Config web page appearance with WiFi Manager web config, displaying nice on tablets and computers (so far optimized for cell phones only)
- [x] [WiFiMgr] [Minor] change emoji at Refresh button to ↻
- [x] [Config] [Bugfix] Handling of invalid event in config form (both entering invalid event as well invalid event stored and entering valid event)
- [x] [GFX] [Bugfix] Short delay in stopAnimations to get all display routines finish
- [x] [Hw] [Refactor] Create Hw abstract interface and Tc001 class to handle hardware-dependent stuff
- [x] [Main] [Bugfix] Update event name or round number if previously displayed the same but different value
- [x] [GFX] [Refactor] Drop own implementation of framebuffer, instead use [Adafruit_GFX](https://github.com/adafruit/Adafruit-GFX-Library), including fonts
- [x] [WiFiMgr] [Refactor] Use Print object for both user and debug messages
- [x] [Main] [Feature] Support for paused timer
- [x] [Main] [Feature] Support for time to round start
- [x] [GFX] [Feature] Support for [UTF8](https://www.charset.org/utf-8) in texts on display
- [x] [Main] [Bugfix] Remove resetting displayState after every data fetch
- [x] [GFX] [Feature] Support for proportional fonts
- [x] [Main] [Bugfix] Check for event being valid and bring Config if not
- [x] [Main] [Feature] Reboot device after 5 consecutive data fetch failures
- [x] [WiFiMgr] [Feature] Add RTC support for time synchronization
- [x] [WiFiMgr] [Bugfix] If connecting to multiple networks and failing on NTP sync, display the error only once after the last network processed
- [x] [WiFiMgr] [Feature] Enforce WiFi Manager if mid button pressed on starting up the device
- [x] [WiFiMgr] [Feature] Button to delete all stored networks in WiFi config
- [x] [Config] [Feature] Read/write config to persistent storage instead of filesystem
- [x] [GFX] [Refactor] One hardware timer for animations
- [x] [GFX] [Refactor] Run GFX updates in a separate FreeRTOS task, so they are not blocked by data fetching in loop() (both run on Core 1, time-sliced)
- [x] [General] [Refactor] Rewrite from scratch in [Arduino C++](https://docs.arduino.cc/arduino-cloud/guides/arduino-c/) / [PlatformIO](https://platformio.org/) to mitigate limitations of [microPython](https://micropython.org/)
- [x] [Main] [Feature] Mid button to start Config http server
- [x] [WiFiMgr] [Refactor] Config webserver as separate module loaded on demand to save resources
- [x] [Main] [Feature] 3x5 font added, use to display time if displaying h:mm:ss
- [x] [WiFiMgr] [Feature] Captive portal for Wifi Manager
- [x] [WiFiMgr] [Feature] WiFi manager instead of fixed connection
- [x] [GFX] [Bugfix] Utilize asyncio to not block display countdown when fetching new data