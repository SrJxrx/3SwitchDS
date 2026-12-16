"""Rasterize DejaVu Sans glyphs for the standalone Switch manager.
The font license is shipped as FONT-LICENSE.txt with the host.
"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
import os
root=Path(os.environ.get("DEJAVU_FONT_DIR","/usr/share/fonts/truetype/dejavu"))
out=Path(__file__).with_name("fonts.generated.h")
faces=[("small",18,False),("body",22,False),("label",18,True),("title",32,True),("subhead",26,True),("ip",48,True)]
with out.open("w") as f:
    f.write("/* Generated: DejaVu Sans bitmap glyphs; see FONT-LICENSE.txt. */\n#pragma once\n")
    for name,size,bold in faces:
        font=ImageFont.truetype(str(root/("DejaVuSans-Bold.ttf" if bold else "DejaVuSans.ttf")),size)
        data=[]; metrics=[]
        for code in range(32,127):
            ch=chr(code)
            x0,y0,x1,y1=font.getbbox(ch,anchor="ls")
            w,h=x1-x0,y1-y0
            im=Image.new("L",(max(w,1),max(h,1)),0)
            if w and h:
                ImageDraw.Draw(im).text((-x0,-y0),ch,anchor="ls",font=font,fill=255)
            offset=len(data)
            if w and h:data.extend(im.getdata())
            metrics.append((offset,w,h,x0,y0,max(1,round(font.getlength(ch)))))
        f.write(f"static const uint8_t bits_{name}[] = {{\n")
        for i in range(0,len(data),32):f.write(",".join(map(str,data[i:i+32]))+",\n")
        f.write("};\n")
        f.write(f"static const UiGlyph glyphs_{name}[95] = {{\n")
        for m in metrics:f.write("{"+",".join(map(str,m))+"},\n")
        f.write(f"}};\nstatic const UiFont font_{name} = {{glyphs_{name},bits_{name}}};\n")
