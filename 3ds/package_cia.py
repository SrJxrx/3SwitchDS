#!/usr/bin/env python3
"""Build the native DualLink title with original artwork and a silent banner."""
from pathlib import Path
import hashlib
import os
import struct
import re
import subprocess
import wave
from PIL import Image, ImageDraw, ImageFont

app = Path(__file__).resolve().parent
out = app / "cia-build"
out.mkdir(exist_ok=True)
elf = app / "DualLinkNative.elf"
if not elf.is_file():
    raise SystemExit("Build DualLinkNative.elf first")

def icon_art():
    im = Image.new("RGB", (192, 192), "#101d32")
    d = ImageDraw.Draw(im)
    d.rounded_rectangle((14, 14, 178, 178), radius=38, fill="#182d46", outline="#397eb4", width=5)
    # Two original geometric console symbols with a short wireless link.
    d.rounded_rectangle((33, 37, 159, 103), radius=13, fill="#0b1425", outline="#76e6d1", width=6)
    d.rectangle((48, 50, 145, 90), fill="#204f6d")
    d.line((96, 103, 96, 117), fill="#76e6d1", width=5)
    d.rounded_rectangle((53, 119, 139, 157), radius=8, fill="#0b1425", outline="#80b8ff", width=5)
    d.rectangle((68, 127, 124, 149), fill="#316ba1")
    d.ellipse((35, 58, 43, 66), fill="#76e6d1")
    d.ellipse((149, 58, 157, 66), fill="#76e6d1")
    return im.resize((48, 48), Image.Resampling.LANCZOS)

icon = icon_art()
icon.save(out / "icon.png")
banner = Image.new("RGB", (256, 128), "#101d32")
d = ImageDraw.Draw(banner)
banner.paste(icon.resize((90, 90), Image.Resampling.LANCZOS), (11, 19))
fonts = Path("/usr/share/fonts/truetype/dejavu")
d.text((111, 37), "3SwitchDS", font=ImageFont.truetype(str(fonts/"DejaVuSans-Bold.ttf"), 22), fill="#f2f7ff")
d.text((111, 73), "Switch remote play", font=ImageFont.truetype(str(fonts/"DejaVuSans.ttf"), 13), fill="#76e6d1")
banner.save(out/"banner.png")
with wave.open(str(out/"silence.wav"),"wb") as w:
    w.setnchannels(1); w.setsampwidth(2); w.setframerate(22050)
    w.writeframes(bytes(11026))

def run(*args):
    subprocess.run([str(a) for a in args], check=True)

bannertool=os.environ.get("BANNERTOOL","bannertool")
makerom=os.environ.get("MAKEROM","makerom")
use_3d=os.environ.get("DL_BANNER_3D")=="1"
if use_3d:
    cgfx=out/"banner.cgfx"
    assert cgfx.is_file() and cgfx.read_bytes()[:4]==b"CGFX" and cgfx.stat().st_size<=0x80000
run(bannertool,"makesmdh","-s","3SwitchDS","-l","Switch remote play for New Nintendo 3DS","-p","3SwitchDS","-i",out/"icon.png","-r","regionfree","-f","visible,new3ds,allow3d,extendedbanner" if use_3d else "visible,new3ds","-o",out/"icon.icn")
run(bannertool,"makebanner","-ci" if use_3d else "-i",out/("banner.cgfx" if use_3d else "banner.png"),"-a",out/"silence.wav","-o",out/"banner.bnr")
if use_3d:
    assert (out/"banner.bnr").stat().st_size < 350000, "Preview banner exceeds conservative size budget"
cia=app/"DualLink.cia"
version=int(re.search(r"^#define DL_CIA_VERSION (\d+)$",(app/"version.h").read_text(),re.M)[1])
run(makerom,"-f","cia","-o",cia,"-target","t","-exefslogo","-elf",elf,"-rsf",app/"cia.rsf","-ver",str(version),"-icon",out/"icon.icn","-banner",out/"banner.bnr")
data=cia.read_bytes()
header,_,_,cert,ticket,tmd,meta,content=struct.unpack_from("<IHHIIIIQ",data)
align=lambda n:(n+63)&~63
offset=align(header)+align(cert)+align(ticket)+align(tmd)
assert header==0x2020 and content>0 and offset+0x120<=len(data),"Invalid CIA header"
assert data[offset+0x100:offset+0x104]==b"NCCH","Missing NCCH"
assert struct.unpack_from("<Q",data,offset+0x118)[0]==0x000400000F7D4200,"Unexpected title ID"
sha=hashlib.sha256(data).hexdigest()
(app/"DualLink.cia.sha256").write_text(sha+"  DualLink.cia\n")
(app/"latest.txt").write_text(f"DLUP1 {version} {len(data)} {sha}\n")
print(f"{cia.name}: {len(data)} bytes; SHA256={sha}; title ID 000400000F7D4200")

