"""Generate the original 3SwitchDS HOME banner as a rigid, untextured glTF.
No borrowed assets, texture-alignment hazards, skinned animation or shaders.
The 3DS HOME camera is roughly z=44.8 and sees ~40x24 world units.
"""
import base64
import json
import math
from pathlib import Path
import struct
import sys

out=Path(sys.argv[1])
colors=[
    ("Midnight", [0.035,0.075,0.14,1]),
    ("Ocean", [0.06,0.40,0.53,1]),
    ("Mint", [0.10,0.88,0.68,1]),
    ("Sky", [0.18,0.55,0.95,1]),
    ("Ivory", [0.91,0.96,0.98,1]),
    ("Coral", [0.93,0.29,0.36,1]),
]
groups=[([],[],[]) for _ in colors]
faces=[
    ((0,0,1), [(-1,-1,1),(1,-1,1),(1,1,1),(-1,1,1)]),
    ((0,0,-1), [(1,-1,-1),(-1,-1,-1),(-1,1,-1),(1,1,-1)]),
    ((1,0,0), [(1,-1,1),(1,-1,-1),(1,1,-1),(1,1,1)]),
    ((-1,0,0), [(-1,-1,-1),(-1,-1,1),(-1,1,1),(-1,1,-1)]),
    ((0,1,0), [(-1,1,1),(1,1,1),(1,1,-1),(-1,1,-1)]),
    ((0,-1,0), [(-1,-1,-1),(1,-1,-1),(1,-1,1),(-1,-1,1)]),
]
def rotate(v, yaw, pitch, roll):
    x,y,z=v
    a,b,c=map(math.radians,(yaw,pitch,roll))
    x,z=x*math.cos(a)+z*math.sin(a),-x*math.sin(a)+z*math.cos(a)
    y,z=y*math.cos(b)-z*math.sin(b),y*math.sin(b)+z*math.cos(b)
    return x*math.cos(c)-y*math.sin(c),x*math.sin(c)+y*math.cos(c),z

def box(origin, center, size, mat, angle=(0,0,0)):
    p,n,i=groups[mat]
    for normal,corners in faces:
        offset=len(p)//3
        norm=rotate(normal,*angle)
        for corner in corners:
            position=rotate(tuple(center[j]+corner[j]*size[j]/2 for j in range(3)),*angle)
            p.extend(position[j]+origin[j] for j in range(3))
            n.extend(norm)
        i.extend((offset,offset+1,offset+2,offset,offset+2,offset+3))
# A pair of original geometric handhelds, floating in a diagonal composition.
left=(-7,3.8,0); la=(18,-9,-11)
box(left,(0,0,0),(15.2,7.8,1.55),0,la)
box(left,(0,0,.86),(10.2,6.1,.20),1,la)
box(left,(0,.20,1.01),(9.25,5.15,.10),3,la)
box(left,(-6.6,0,.1),(2.35,7.5,1.55),2,la)
box(left,(6.6,0,.1),(2.35,7.5,1.55),5,la)
for x,y in [(-6.65,1.3),(6.65,-1.3),(-6.65,-1.8),(6.65,1.8)]:
    box(left,(x,y,1.05),(.85,.85,.30),0,la)
right=(7.0,-2.0,2.2); ra=(-21,13,9)
box(right,(0,3.25,0),(11.1,6.0,1.25),0,ra)
box(right,(0,3.25,.72),(8.7,4.7,.18),1,ra)
box(right,(0,3.25,.86),(7.75,3.8,.14),2,ra)
box(right,(0,-3.0,1.1),(11.1,5.8,1.5),0,ra)
box(right,(0,-3.0,1.93),(5.9,4.0,.16),1,ra)
box(right,(0,-3.0,2.02),(5.15,3.3,.13),3,ra)
box(right,(-3.8,-2.6,1.98),(1.25,1.25,.20),4,ra)
for x,y in [(3.8,-2.0),(4.4,-2.6),(3.8,-3.2),(3.2,-2.6)]:
    box(right,(x,y,2.0),(.45,.45,.22),4,ra)
box(right,(0,.13,.60),(10.4,.45,1.2),3,ra)
# Three small dimensional 'connection' accents.
for index in range(3):
    box((-.6+index*1.5, -1.9+index*.75, 2.9), (0,0,0),(.9,.9,.9),2,(25,15,45))
data=bytearray(); views=[]; access=[]; primitives=[]
def accessor(values, fmt, typ, component, target, bounds=False):
    while len(data)%4:data.append(0)
    offset=len(data);data.extend(struct.pack("<"+fmt*len(values),*values))
    v=len(views);views.append({"buffer":0,"byteOffset":offset,"byteLength":len(data)-offset,"target":target})
    width={"SCALAR":1,"VEC3":3}[typ]
    a={"bufferView":v,"componentType":component,"count":len(values)//width,"type":typ}
    if bounds:a.update(min=[min(values[j::width]) for j in range(width)],max=[max(values[j::width]) for j in range(width)])
    access.append(a);return len(access)-1
for mat,(p,n,i) in enumerate(groups):
    if not i:continue
    primitives.append({"attributes":{"POSITION":accessor(p,"f","VEC3",5126,34962,True),"NORMAL":accessor(n,"f","VEC3",5126,34962)},"indices":accessor(i,"H","SCALAR",5123,34963),"material":mat,"mode":4})
scene={
 "asset":{"version":"2.0","generator":"3SwitchDS original model generator"},
 "scene":0,"scenes":[{"nodes":[0]}],"nodes":[{"name":"3SwitchDS","mesh":0}],
 "meshes":[{"name":"Handheld pair","primitives":primitives}],
 "materials":[{"name":name,"alphaMode":"OPAQUE","pbrMetallicRoughness":{"baseColorFactor":color,"metallicFactor":0,"roughnessFactor":.82}} for name,color in colors],
 "buffers":[{"byteLength":len(data),"uri":"data:application/octet-stream;base64,"+base64.b64encode(data).decode()}],
 "bufferViews":views,"accessors":access
}
out.parent.mkdir(parents=True, exist_ok=True)
out.write_text(json.dumps(scene,separators=(",",":")))
print(f"{out.name}: {sum(len(g[0])//3 for g in groups)} vertices, {len(primitives)} materials")
