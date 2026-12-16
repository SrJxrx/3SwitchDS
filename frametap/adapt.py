#!/usr/bin/env python3
"""Build-time patch for Switch Frame Tap v0.7.22, for 3SwitchDS.

GPL-2.0-only: modifies upstream GPL-2.0 code in a separate checkout.
No console files are touched by this generator. Fail closed on source drift.
"""
import argparse
import hashlib
import importlib.util
import json
import re
import struct
from pathlib import Path

WIDTH, HEIGHT, FPS = 512, 288, 30
PROFILE, LEVEL = 77, 30  # Main, level 3.0; CABAC but no 8x8 transforms.
BITS = 0x160000        # Preserve the upstream 720p bitstream reservation.
UPSTREAM = "1876149aa8ec4dec2977d454159735a8cfa66a49"

def require(test, msg):
    if not test:
        raise ValueError(msg)

def exact(text, old, new):
    require(text.count(old) == 1, f"Expected exactly one anchor: {old[:100]!r}")
    return text.replace(old, new, 1)

def setup_bytes(path):
    found = re.search(r"Setup\[\d+\]\s*=\s*\{(.*?)\};", path.read_text(), re.S)
    require(found is not None, f"No setup: {path}")
    result = bytes(int(x, 16) for x in re.findall(r"0x[0-9a-fA-F]{2}\b", found[1]))
    require(len(result) == 4096, "Unexpected setup length")
    return result

def word(buf, offset):
    return struct.unpack_from("<I", buf, offset)[0]

def set_word(buf, offset, value):
    struct.pack_into("<I", buf, offset, value)

def adapt_setup(upstream, old):
    # Reuse the upstream geometry generator, not just the SPS dimensions.
    original = upstream.parse_setup(old)
    require(original["width"] == 1280 and original["height"] == 720
            and original["profile_idc"] == 100 and original["level_idc"] == 32
            and original["entropy"] == original["transform_8x8"] == 1,
            "Unexpected upstream encoder preset")
    require(upstream.resize_setup(old, 1280, 720, 32, original["bitstream_buf_size"]) == old,
            "Upstream geometry roundtrip failed")
    new = bytearray(upstream.resize_setup(old, WIDTH, HEIGHT, LEVEL, BITS))
    set_word(new, 0x64, (word(new, 0x64) & ~0xff) | PROFILE)
    # Main supports CABAC, but not High's 8x8 intra prediction / transform.
    set_word(new, 0x6c, word(new, 0x6c) & ~(1 << 7))
    require(new[0x18a] == 0, "More than one MD control")
    md = word(new, 0x194)
    require(md == 0x400 and md + 8 <= len(new), "Unexpected MD control")
    set_word(new, md + 4, word(new, md + 4) & ~(0x1ff << 9))
    parsed = upstream.parse_setup(new)
    require((parsed["width"], parsed["height"], parsed["profile_idc"], parsed["level_idc"])
            == (WIDTH, HEIGHT, PROFILE, LEVEL), "Preset geometry/profile mismatch")
    require(parsed["entropy"] == 1 and not parsed["transform_8x8"]
            and parsed["chroma_format_idc"] == 1 and parsed["frame_mbs_only"] == 1
            and parsed["num_ref_idx_l0_minus1"] == 0
            and parsed["chroma_qp_index_offset"] == parsed["second_chroma_qp_index_offset"],
            "Unsupported Main profile settings")
    require(word(new, 0x170) == WIDTH // 16 * (HEIGHT // 16)
            and (word(new, 0x300) & 0x7ffff) == WIDTH // 16 * (HEIGHT // 16),
            "Slice geometry mismatch")
    return bytes(new)

def emit(name, data):
    rows = ["    " + ", ".join(f"0x{x:02x}" for x in data[i:i+16]) + ","
            for i in range(0, len(data), 16)]
    return f"alignas(256) constexpr unsigned char {name}[{len(data)}] = {{\n" + "\n".join(rows) + "\n};\n"

def patch_source(text):
    text = exact(text, '#include "nvenc_grc_hdrs.h"', '#include "nvenc_grc_hdrs.h"\n#include "duallink_n3ds_profile.h"')
    anchor = "        /* M90/M91: any size up to 1920x1088."
    text = exact(text, anchor, """        /* DualLink: keep the proven 720p arena and its reference/ME
         * reservations, but make VIC and NVENC agree on a smaller picture.
         * The UV address must follow the new luma plane, not the old one. */
        const NvfLayout &LayoutDualLink3DS() {
            static const NvfLayout L = [] {
                NvfLayout n = Layout720();
                n.w = duallink_n3ds_profile::Width;
                n.h = duallink_n3ds_profile::Height;
                n.out = OutDesc{n.w, n.h, n.w, vic::PIXFMT_Y8_U8V8_N420, vic::BLK_KIND_GENERIC_16Bx2, 1};
                n.luma = Nv12LumaBytes(n.out);
                n.chroma = Nv12ChromaBytes(n.out);
                n.off_cur_uv = n.off_cur + n.luma;
                n.off_cur2_uv = n.off_cur2 + n.luma;
                n.idr_setup = duallink_n3ds_profile::Idr;
                n.p_setup = duallink_n3ds_profile::Predictive;
                n.hdrs = duallink_n3ds_profile::Headers;
                n.hdrs_len = sizeof(duallink_n3ds_profile::Headers);
                return n;
            }();
            return L;
        }

""" + anchor)
    text = exact(text, "            s.dyn_vic = uvc;               /* v0.7.16: the viewer scales a dynamic crop itself */",
                  "            const bool dl_3ds = live && g_tx_net && !uvc;\n            s.dyn_vic = uvc;               /* v0.7.16: the viewer scales a dynamic crop itself */")
    text = exact(text, "const bool want1080 = uvc ? uvc_w == 1920\n                                          : (lock != 0 ? lock1080 : src1080);",
                  "const bool want1080 = !dl_3ds && (uvc ? uvc_w == 1920\n                                          : (lock != 0 ? lock1080 : src1080));")
    text = exact(text, "            s.lay = full1080 ? std::addressof(Layout1080()) : nullptr;",
                  """            if (dl_3ds) { full1080 = false; }
            s.lay = dl_3ds ? std::addressof(LayoutDualLink3DS()) :
                            (full1080 ? std::addressof(Layout1080()) : nullptr);""")
    text = exact(text, "const bool big720 = !uvc && !full1080", "const bool big720 = !dl_3ds && !uvc && !full1080")
    text = exact(text, "            const NvfLayout &L = s.Lay();\n            /* M94: at 1080p",
                  """            const NvfLayout &L = s.Lay();
            if (dl_3ds) {
                if ((L.off_cur_uv & 255u) || L.off_cur_uv + L.chroma > L.off_ref_out ||
                    L.off_cur2_uv + L.chroma > L.arena_size_pipe) {
                    LogLine("   DualLink: incompatible arena geometry, refusing to submit");
                    return StreamEnd::Failed;
                }
                LogLine("   3SwitchDS N3DS profile: %ux%u Main L3.0 max 30 fps", L.w, L.h);
            }
            /* M94: at 1080p""")
    # cap at the frame-production stage: never drop an encoded reference frame.
    text = exact(text, "                os::SleepThread(TimeSpan::FromMicroSeconds(500));\n                {\n                    const u64 sl =",
                  """                {
                    u64 wait_us = 500;
                    if (dl_3ds) {
                        const u64 spent = tsl0 - t0;
                        constexpr u64 period_ns = UINT64_C(1000000000) / duallink_n3ds_profile::Fps;
                        if (spent < period_ns) {
                            const u64 remaining_us = (period_ns - spent + 999) / 1000;
                            if (remaining_us > wait_us) { wait_us = remaining_us; }
                        }
                    }
                    os::SleepThread(TimeSpan::FromMicroSeconds(static_cast<s64>(wait_us)));
                }
                {
                    const u64 sl =""")
    # soft video bitrate target integrated with original congestion response.
    text = exact(text, "            u32 rc_frames = 0, rc_busy_sum = 0, rc_busy_n = 0;",
                  """            u32 rc_frames = 0, rc_busy_sum = 0, rc_busy_n = 0;
            u64 dl_bytes = 0, dl_rate_start = armTicksToNs(armGetSystemTick());""")
    text = exact(text, "                if (f.is_idr) { ++idrs; need_idr = false; }",
                  """                if (dl_3ds) { dl_bytes += bytes; }
                if (f.is_idr) { ++idrs; need_idr = false; }""")
    text = exact(text, "                    rc_busy_sum += busy; ++rc_busy_n;",
                  """                    if (dl_3ds) {
                        const u64 now = armTicksToNs(armGetSystemTick());
                        const u64 dt = now > dl_rate_start ? now - dl_rate_start : 1;
                        const u64 bps = dl_bytes * UINT64_C(8000000000) / dt;
                        if (bps > 2000000 && cur_qp < 44) {
                            const u8 raised = static_cast<u8>(cur_qp + 2 > 44 ? 44 : cur_qp + 2);
                            if (nq < raised) { nq = raised; }
                        } else if (bps > 1600000 && nq < cur_qp) { nq = cur_qp; }
                        dl_bytes = 0; dl_rate_start = now;
                    }
                    rc_busy_sum += busy; ++rc_busy_n;""")
    return text

def main():
    p = argparse.ArgumentParser()
    p.add_argument("upstream", type=Path)
    a = p.parse_args()
    root = a.upstream.resolve()
    src = root / "tier4/applet-mitm/source"
    spec = importlib.util.spec_from_file_location("sft_encoder", root / "tools/nvenc_replay.py")
    upstream = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(upstream)
    idr = adapt_setup(upstream, setup_bytes(src / "nvenc_grc_idr.h"))
    pred = adapt_setup(upstream, setup_bytes(src / "nvenc_grc_p.h"))
    original_vui = upstream.vui_bt709
    upstream.vui_bt709 = lambda refs: original_vui(refs, fps=FPS)
    hdr = upstream.headers_from_setup(upstream.parse_setup(idr), vui=True)
    nals = [payload for _, payload in upstream.split_nals(hdr)]
    require([n[0] & 31 for n in nals] == [7, 8], "Invalid SPS/PPS")
    sps = upstream.sps_parse(upstream.ep_remove(nals[0][1:]))
    pps = upstream.pps_parse(upstream.ep_remove(nals[1][1:]))
    require(sps["profile_idc"] == PROFILE and sps["level_idc"] == LEVEL
            and sps["width_mbs_minus1"] == WIDTH // 16 - 1
            and sps["height_map_units_minus1"] == HEIGHT // 16 - 1
            and not sps["cropping"] and pps["entropy"] == 1 and not pps["ext"],
            "Generated parameter sets fail compatibility checks")
    original = (src / "applet_mitm_nv.cpp").read_text()
    patched = patch_source(original)
    header = ("/* Generated DualLink compatibility preset; GPL-2.0-only. */\n#pragma once\n"
              "namespace ams::mitm::applet::duallink_n3ds_profile {\n"
              f"constexpr unsigned Width={WIDTH}, Height={HEIGHT}, Fps={FPS};\n"
              + emit("Idr", idr) + emit("Predictive", pred) + emit("Headers", hdr) + "}\n")
    (src / "duallink_n3ds_profile.h").write_text(header)
    (src / "applet_mitm_nv.cpp").write_text(patched)
    # Keep the version visible in the original manager's logs, but never install
    # a different boot program or alter its program IDs.
    main = src / "applet_mitm_main.cpp"
    if main.exists():
        main.write_text(exact(main.read_text(), "applet-mitm v0.7.22: up", "applet-mitm v0.7.22-3SwitchDS: up"))
    # A stopped/stalled viewer should release controls promptly. The upstream
    # 500 ms neutral timer only ran around a 250 ms network poll.
    vpad = src / "applet_mitm_vpad.cpp"
    vpad.write_text(exact(vpad.read_text(),
        'constexpr u64 NeutralNs = UINT64_C(500000000);    /* no message for 0.5 s: let go of everything */',
        'constexpr u64 NeutralNs = UINT64_C(200000000);    /* no message for 0.2 s: neutral */'))
    net = src / "applet_mitm_net.cpp"
    net.write_text(exact(net.read_text(), 'bsdPoll(&cp, 1, 250)', 'bsdPoll(&cp, 1, 50)'))
    (root / "duallink-sps-pps.h264").write_bytes(hdr)
    manifest = {"base": UPSTREAM, "width": WIDTH, "height": HEIGHT, "fps_cap": FPS,
                "profile": PROFILE, "level": LEVEL, "soft_video_bps": 2000000,
                "headers_sha256": hashlib.sha256(hdr).hexdigest(),
                "idr_setup_sha256": hashlib.sha256(idr).hexdigest(),
                "p_setup_sha256": hashlib.sha256(pred).hexdigest(),
                "neutral_timeout_ms": 200, "active_poll_ms": 50, "hardware_verified": False}
    (root / "duallink-profile.json").write_text(json.dumps(manifest, indent=2) + "\n")
    print(json.dumps(manifest, indent=2))

if __name__ == "__main__":
    main()

