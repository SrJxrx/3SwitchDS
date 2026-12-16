## 3SwitchDS — Nintendo Switch Remote Play on New Nintendo 3DS

Standalone Switch host beta, based on **Switch Frame Tap v0.7.26**.

| Asset | Purpose |
| --- | --- |
| `3SwitchDS-Switch.zip` | Switch host + memory launcher + original manager. Merge the two folders into SD root. |
| `3SwitchDS-New3DS.cia` | New 3DS client with 3D HOME banner and official repository updater. |
| `3SwitchDS-FBI.png` | Scan in FBI → Remote Install → Scan QR Code (permanent latest client URL). |
| `3SwitchDS-Recovery.cia` / `3SwitchDS-Recovery-FBI.png` | Flat banner fallback. |
| `3SwitchDS-Host-source.zip` | Complete modified host source and license; upstream build references. |
| `SHA256SUMS.txt` | File integrity checks. |

**Important:** Disable original Switch Frame Tap autostart and reboot before starting the separate 3SwitchDS Host. No original files are overwritten, but both cannot run concurrently. The launcher also checks for conflicts. After copying the ZIP, reboot, open 3SwitchDS Host from Homebrew Menu, and connect using the displayed IP.

The older 0.7.22 profile was confirmed on Switch 22.5.0 / Atmosphère 1.12.2 and New 3DS XL. The standalone 0.7.26 host is compiled but not yet hardware verified. No firmware update is required. Keep the previous working host as a fallback. For more details: [installation and recovery](https://github.com/SrJxrx/3SwitchDS/blob/main/frametap/INSTALL.md).

Thanks to **SrJxrx** and **TomasUribe / Switch Frame Tap** (GPL-2.0-only), the devkitPro community, and the projects credited in the repository.
