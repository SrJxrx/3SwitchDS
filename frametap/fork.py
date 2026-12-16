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


def patch_home(src):
    # Record only the rising edge of a successfully delivered virtual HOME.
    # Leave the HID worker responsible for controller state, and the capture
    # worker responsible for detaching; no debug/encoder work on the HID thread.
    vpad=src/"applet_mitm_vpad.cpp"
    t=vpad.read_text()
    t=exact(t, '    constinit std::atomic<bool> g_vpad_enabled{false};',
            '    constinit std::atomic<bool> g_vpad_enabled{false};\n    static constinit std::atomic<u64> g_remote_home_ns{0};')
    t=exact(t, '        if (SetLocked(s)) {\n            g_neutral =',
            '''        constexpr u64 HomeBit = UINT64_C(1) << 18;
        const bool home_edge = (s.buttons & HomeBit) && !(g_state.buttons & HomeBit);
        if (SetLocked(s)) {
            if (home_edge) { g_remote_home_ns.store(NowNs(), std::memory_order_release); }
            g_neutral =''')
    t=exact(t, '    void VPadTick() {', '''    bool VPadHomeRetargetReady(u64 session_started_ns) {
        u64 at = g_remote_home_ns.load(std::memory_order_acquire);
        if (at == 0 || at < session_started_ns) { return false; }
        const u64 now = NowNs();
        if (now < at || now - at < UINT64_C(350000000)) { return false; }
        return g_remote_home_ns.compare_exchange_strong(at, 0, std::memory_order_acq_rel);
    }

    void VPadTick() {''')
    vpad.write_text(t)
    h=src/"applet_mitm_vpad.hpp"
    h.write_text(exact(h.read_text(), '    void VPadTick();',
                       '    void VPadTick();\n    bool VPadHomeRetargetReady(u64 session_started_ns);'))
    nv=src/"applet_mitm_nv.cpp"
    t=nv.read_text()
    t=exact(t, '        enum class StreamEnd { Done, GameGone, ViewerGone, EngineStall, Failed, Reconfigure, Disabled, Regrow };',
            '''        enum class StreamEnd { Done, GameGone, ViewerGone, EngineStall, Failed, Reconfigure, Disabled, Regrow };
        // Owned by the capture thread; consumed once by RunLive after detach.
        static bool g_3swds_home_probe = false;''')
    t=exact(t, '                /* exp/detach-on-home: present stall is a probe only - loads also',
            '''                if (dl_3ds && live && VPadHomeRetargetReady(loop_t0)) {
                    // The HOME event has reached HID. An applet can still
                    // present while hidden; do not wait for its queue to stall.
                    g_3swds_home_probe = true;
                    LogLine("3SwitchDS: remote HOME - renew capture target");
                    why = "remote HOME requested";
                    end = StreamEnd::GameGone;
                    break;
                }
                /* exp/detach-on-home: present stall is a probe only - loads also''')
    t=exact(t, '                ::ams::os::ProcessId pid{};\n                const u32 q_before = g_queue_count.load(std::memory_order_relaxed);',
            '''                // On a remote HOME edge, try the normal compositor before
                // trusting a last-presenting applet/game. If the UI is not
                // available (e.g. HOME returned to the game), fall back to
                // upstream target selection. Never disconnect the viewer.
                if (g_3swds_home_probe) {
                    g_3swds_home_probe = false;
                    if (g_ui_stream_armed) {
                        LogLine("3SwitchDS: HOME handoff - probing compositor");
                        if (RunUiSession(vfd, nvmap_fd, cmd_handle, syncpt, cfg_addr, sessions)) {
                            said_wait_game = false;
                            continue;
                        }
                    }
                }
                ::ams::os::ProcessId pid{};
                const u32 q_before = g_queue_count.load(std::memory_order_relaxed);''')
    nv.write_text(t)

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
    # Dedicated Remote Play must hand off from the old game to HOME, even\n    # if an existing config retained the v0.1.0 default. Apply at boot and reload.\n    t=exact(t, 'mitm::applet::g_detach_on_home = !mitm::applet::armfile::Contains(g_arm_buf, g_arm_len, "nodethome");',\n            'mitm::applet::g_detach_on_home = true;' )\n    t=exact(t, 'mitm::applet::g_detach_on_home = !ArmFileContains("nodethome");',\n            'mitm::applet::g_detach_on_home = true;' )\n    t=exact(t, 'mitm::applet::g_ui_stream_armed = ArmFileContains("homemenu");', 'mitm::applet::g_ui_stream_armed = true;')
    main.write_text(t)
    patch_home(src)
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
