# 3SwitchDS Host 0.1.2-beta — Switch

Standalone adaptation of Switch Frame Tap v0.7.26 (TomasUribe, GPL-2.0-only).
This beta compiles from pinned sources. The earlier 0.7.22 adaptation was tested on
Switch 22.5.0 / Atmosphère 1.12.2 and New 3DS XL. The new identity and v0.7.26
capture stack still need hardware testing. No firmware update is required.
The host now enables the HOME/game capture handoff at boot and at configuration reload, including existing installations.

## Install

1. If Switch Frame Tap (including the old 3SwitchDS replacement) is installed,
   **disable its automatic start in Sysmodules and reboot**. Do not delete its
   files. Both installs can coexist on SD but must never run simultaneously:
   they intercept the same system services and use the same network port.
2. Power off. Unzip the host archive at the root of the Switch SD card, merging
   the `atmosphere` and `switch` folders. Keep other existing files.
3. Boot EmuMMC normally. The memory helper waits for the HOME menu and checks
   free system memory before starting the host. It refuses to start if original
   Frame Tap is enabled or running. Wait approximately 30 seconds.
4. Open **3SwitchDS Host** from the Homebrew Menu. The graphical dashboard shows the IP, port 9950,
   installation and launcher status, and whether a viewer is connected.
   A toggles streaming, Y toggles auto-start (reboot required), X refreshes,
   + closes the manager. All four controls also support touch. You can return to HOME and open games.
5. In New 3DS, open 3SwitchDS, enter the displayed IP with Y if needed, then A
   to connect. Both consoles must be on the same trusted private LAN.

The LAN profile defaults to 512×288 H.264 Main L3.0, up to 30 fps,
~2 Mbps adaptive target, game audio, HOME and virtual controls. The 200 ms
neutral-input watchdog is retained. It still needs physical verification;
neither 60 fps nor lower latency is guaranteed. This beta does not include
an overlay or optional third-party DVR sound patches, so sound in some
games may be limited. Never forward the stream port to the Internet.

## Update without copying a ZIP manually

In the graphical manager press L / Updates to check the official 3SwitchDS GitHub releases. If a newer release exists, turn auto-start OFF and restart the Switch so neither 3SwitchDS module is resident. Reopen the manager and press L twice (check, then confirm install). It checks the release SHA-256, stages only its explicitly allowed files, keeps backups, and leaves the auto-start flag off. Exit and reopen the new manager, enable auto-start, and reboot. The updater is experimental and requires internet access to GitHub; the original ZIP remains a recovery option. It never changes other sysmodules or existing settings. If interrupted during installation, keep auto-start off, restore matching .3swds-backup files or reinstall the full ZIP manually, then remove config/3switchds/update-incomplete only after confirming all host files match.

## Recover or uninstall

Disable 3SwitchDS Host auto-start (Y in manager or Sysmodules), then reboot.
If necessary use Hekate's SD access and remove **only**
`atmosphere/contents/4200000000035D51/flags/boot2.flag`.
After shutting down, the new host may be removed by deleting only
`atmosphere/contents/4200000000035D50`,
`atmosphere/contents/4200000000035D51`, and `switch/3switchds`.
Original Frame Tap remains untouched and can be re-enabled after this reboot.
Diagnostic logs are under `config/3switchds`. Keep your existing backup.

## Source and credits

Based on https://github.com/TomasUribe/switch-frame-tap/tree/68767a9d84b3bba373643bca807a6cdac2defa20
(v0.7.26). The source archive in the release includes modified sources, the
identity and encoder generators, build instructions, upstream notices, and
license. Atmosphère reference 1.11.2 is used for this build (not installed).
Original manager and adaptation: SrJxrx / 3SwitchDS contributors.
