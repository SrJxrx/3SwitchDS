# DualLink 0.2.1 startup diagnostic

Use this build if the previous NRO immediately returned to hbmenu or HOME.

1. Run DualLinkBootTest.nro in full application mode (hold R while opening a game, then keep it held until hbmenu appears). It does not initialize networking. Press A to confirm input.
2. Exit with + and run DualLinkHost.nro. The screen should display "Boot OK", even without Wi-Fi.
3. Press A to initialize BSD, attempt the TCP listener, then display the IP. The configuration requests one BSD session and smaller/fixed socket buffers. There is no background module or capture service.
4. If the app closes before displaying anything, check sdmc:/switch/duallink-boot.log or sdmc:/switch/duallink-host.log; each is created when main starts. An absent log means main was not confirmed (or SD file creation failed). If it closes after A, the last completed log step narrows the cause. Do not repeatedly retry a fatal crash.
5. No firmware update, NAND edits, custom patches or writes to atmosphere/contents are required.
6. Previous DualLinkClient.3dsx remains protocol-compatible.

NROs now include canonical NACP metadata and an SDK default icon. This build is diagnostic, not a claim of fixing the unidentified hardware failure.
