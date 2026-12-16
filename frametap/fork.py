#!/usr/bin/env python3
"""Isolate 3SwitchDS Host from upstream Frame Tap's on-card identity.
Run after adapt.py on a clean v0.7.26 checkout. GPL-2.0-only.
Never operates on an SD card or installs anything.
"""
from pathlib import Path
import argparse
import json
import re
from adapt import exact, require

HOST = "4200000000035D50"
HELPER = "4200000000035D51"
OLD_HOST = "0100000000000C20"
OLD_HELPER = "0100000000000C21"
SERVICE = "3swds"
DEFAULTS = "connection = network\nhome_menu = 1\noverlays = 1\nviewer_input = 1\naudio = 1\ndetach_on_home = 1\nmax_resolution = 720\nkeyframe_interval = 60\nstart_delay = 20\nmemory_boost = 0\n"

def isolate(root):
    dirs = [root/"tier4/applet-mitm", root/"tier4/donor"]
    count = 0
    for d in dirs:
        for p in sorted(d.rglob("*")):
            if not p.is_file() or p.suffix not in (".c", ".cpp", ".h", ".hpp", ".json"):
                continue
            t=p.read_text()
            n=re.sub(OLD_HOST,HOST,t,flags=re.I)
            n=re.sub(OLD_HELPER,HELPER,n,flags=re.I)
            n=n.replace("config/switch-frame-tap","config/3switchds")
            n=n.replace("switch/switch-frame-tap","switch/3switchds")
            n=n.replace("exefs_patches/switch-frame-tap-sound","exefs_patches/3switchds-sound")
            n=n.replace("sdmc:/applet-mitm.","sdmc:/3switchds.")
            n=n.replace('"sftap"', '"3swds"').replace('"sftap:s"', '"3swds:s"')
            if n!=t:
                p.write_text(n)
                count+=1
    for path,tid,name in [
        ("tier4/applet-mitm/applet-mitm.json",HOST,"3swds-host"),
        ("tier4/donor/donor.json",HELPER,"3swds-helper")]:
        f=root/path
        d=json.loads(f.read_text())
        require(all(d[k]=="0x"+tid for k in ("title_id","title_id_range_min","title_id_range_max")), "ID mismatch")
        d["name"]=name
        f.write_text(json.dumps(d,indent=4)+"\n")
    src=root/"tier4/applet-mitm/source"
    main=src/"applet_mitm_main.cpp"
    t=main.read_text()
    anchor='            g_arm_len = mitm::applet::armfile::BuildReleaseArm(ini, n, g_arm_buf, sizeof(g_arm_buf));'
    t=exact(t,anchor,'''            // This is the dedicated New 3DS LAN host. A blank configuration
            // starts with the tested transport and control profile.
            constexpr const char default_ini[] = '''+json.dumps(DEFAULTS)+''';
            g_arm_len = mitm::applet::armfile::BuildReleaseArm(n ? ini : default_ini,
                n ? n : sizeof(default_ini)-1, g_arm_buf, sizeof(g_arm_buf));''')
    # Dedicated Remote Play must hand off from the old game to HOME, even\n    # if an existing config retained the v0.1.0 default. Apply at boot and reload.\n    t=exact(t, 'mitm::applet::g_detach_on_home = !mitm::applet::armfile::Contains(g_arm_buf, g_arm_len, "nodethome");',\n            'mitm::applet::g_detach_on_home = true;' )\n    t=exact(t, 'mitm::applet::g_detach_on_home = !ArmFileContains("nodethome");',\n            'mitm::applet::g_detach_on_home = true;' )\n    main.write_text(t)
    net=src/"applet_mitm_net.cpp"
    net.write_text(exact(net.read_text(),"SFTAP1 %s %u Switch Frame Tap","SFTAP1 %s %u 3SwitchDS Host"))
    launcher=root/"tier4/donor/source/launcher.c"
    t=launcher.read_text()
    anchor="    if (Running(SFT_TID)) {\n        snprintf(text + len"
    t=exact(t,anchor,'''    // Never start our nvdrv/applet MITM alongside upstream Frame Tap.
    // Both packages may stay installed, but only one capture stack can run.
    FsDirEntryType old_flag_type;
    const bool original_enabled = have_sd &&
        (R_SUCCEEDED(fsFsGetEntryType(&sd, "/atmosphere/contents/0100000000000C20/flags/boot2.flag", &old_flag_type)) ||
         R_SUCCEEDED(fsFsGetEntryType(&sd, "/atmosphere/contents/0100000000000C21/flags/boot2.flag", &old_flag_type)));
    if (original_enabled || Running(0x0100000000000C20ull) || Running(0x0100000000000C21ull)) {
        snprintf(text + len, sizeof(text) - len, "result=conflict\\nDisable original Switch Frame Tap auto-start and reboot. Files were not changed.\\n");
    } else if (Running(SFT_TID)) {
        snprintf(text + len''')
    t=t.replace('"Switch Frame Tap launcher,','"3SwitchDS Host launcher,').replace('sizeof(o[no].name), "Switch Frame Tap"','sizeof(o[no].name), "3SwitchDS Host"')
    launcher.write_text(t)
    require(count>=8,"Too few identity changes")
    print(f"Isolated {count} files; host={HOST}, helper={HELPER}, service={SERVICE}")

if __name__=="__main__":
    p=argparse.ArgumentParser()
    p.add_argument("upstream",type=Path)
    isolate(p.parse_args().upstream.resolve())
