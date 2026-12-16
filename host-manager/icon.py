from PIL import Image,ImageDraw
from pathlib import Path
p=Path(__file__).resolve().parent
im=Image.new('RGB',(256,256),'#101d32')
d=ImageDraw.Draw(im)
d.rounded_rectangle((17,17,239,239),radius=47,fill='#182d46',outline='#397eb4',width=7)
d.rounded_rectangle((39,49,217,131),radius=17,fill='#0b1425',outline='#76e6d1',width=8)
d.rectangle((59,67,197,113),fill='#204f6d')
d.line((128,131,128,153),fill='#76e6d1',width=7)
d.rounded_rectangle((71,154,185,212),radius=12,fill='#0b1425',outline='#80b8ff',width=7)
d.rectangle((92,170,164,196),fill='#316ba1')
im.save(p/'icon.jpg',quality=95)
