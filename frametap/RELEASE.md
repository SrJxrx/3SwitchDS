## 3SwitchDS — Nintendo Switch Remote Play on New Nintendo 3DS

Standalone Switch host beta, based on **Switch Frame Tap v0.7.26**.

### What is new in v0.5.7

- Host v0.1.2: on a successful virtual HOME button press, renew the capture session after a short settling period and try the normal HOME compositor first, without dropping the viewer.
- Force HOME capture enabled at boot, including existing configurations.
- Client marks stale video rather than showing a misleading LIVE badge when the capture age exceeds 1.5 seconds or no new picture arrives.
- Experimental fix for a reported stuck capture on normal HOME with a custom Themezer theme. The reconnection crash still needs a crash dump and hardware diagnosis; this beta does not claim that it is fixed.
- Both the graphical dashboard and host updater from v0.5.6 are retained. Hardware verification of this change is pending.

### Install on New 3DS with FBI

Open **FBI → Remote Install → Scan QR Code** and scan the permanent QR below. It installs the latest verified 3SwitchDS client, not necessarily the version of this release. To install this exact version, use the CIA attachment.

![QR for FBI — 3SwitchDS latest client](https://raw.githubusercontent.com/SrJxrx/3SwitchDS/main/updates/install-qr.png)

[Flat-banner recovery QR and instructions](https://github.com/SrJxrx/3SwitchDS#instalar-en-new-3ds-mediante-qr).

### Downloads

| Asset | Purpose |
| --- | --- |
| `3SwitchDS-Switch.zip` | Switch host + memory launcher + original manager. Merge the two folders into SD root. |
| `3SwitchDS-New3DS.cia` | New 3DS client with 3D HOME banner and official repository updater. |
| `3SwitchDS-Recovery.cia` | Flat banner fallback. |
| `3SwitchDS-Host-source.zip` | Complete modified host source and license; upstream build references. |
| `SHA256SUMS.txt` | File integrity checks. |

**Important:** Disable original Switch Frame Tap autostart and reboot before starting the separate 3SwitchDS Host. No original files are overwritten, but both cannot run concurrently. The launcher also checks for conflicts. After copying the ZIP, reboot, open 3SwitchDS Host from Homebrew Menu, and connect using the displayed IP.

The older 0.7.22 profile was confirmed on Switch 22.5.0 / Atmosphère 1.12.2 and New 3DS XL. The standalone 0.7.26 host is compiled but not yet hardware verified. No firmware update is required. Keep the previous working host as a fallback. For more details: [installation and recovery](https://github.com/SrJxrx/3SwitchDS/blob/main/frametap/INSTALL.md).

Thanks to **SrJxrx** and **TomasUribe / Switch Frame Tap** (GPL-2.0-only), the devkitPro community, and the projects credited in the repository.
