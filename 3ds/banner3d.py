"""Generate the original 3SwitchDS HOME banner as a rigid, untextured glTF.
Original solid-color models and readable vector lettering; no borrowed assets, textures or skinned animation.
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

def capsule(origin, width, height, depth, mat, segments=16):
    """Solid extruded oval-ended plaque with continuous, rounded edges.
    The ring is CCW as viewed from +Z; side normals face outward.
    """
    assert width>height>0 and depth>0 and segments>=8
    ox,oy,oz=origin
    r=height/2
    straight=(width-height)/2
    ring=[]
    for cx,start in [(straight,-math.pi/2),(-straight,math.pi/2)]:
        for k in range(segments+1):
            a=start+math.pi*k/segments
            ring.append((ox+cx+r*math.cos(a),oy+r*math.sin(a)))
    p,n,i=groups[mat]
    count=len(ring)
    # Front/back triangle fans (no overlapping coplanar faces).
    for sign in (1,-1):
        off=len(p)//3
        z=oz+sign*depth/2
        p.extend((ox,oy,z));n.extend((0,0,sign))
        for x,y in ring:
            p.extend((x,y,z));n.extend((0,0,sign))
        for k in range(count):
            a=off+1+k;b=off+1+(k+1)%count
            i.extend((off,a,b) if sign>0 else (off,b,a))
    # Side strips; normals follow each short arc segment.
    za,zb=oz-depth/2,oz+depth/2
    for k,(x1,y1) in enumerate(ring):
        x2,y2=ring[(k+1)%count]
        dx,dy=x2-x1,y2-y1
        length=math.hypot(dx,dy)
        assert length>1e-6
        normal=(dy/length,-dx/length,0)
        off=len(p)//3
        for point in [(x1,y1,za),(x2,y2,za),(x2,y2,zb),(x1,y1,zb)]:
            p.extend(point);n.extend(normal)
        i.extend((off,off+1,off+2,off,off+2,off+3))

# Safe-area composition. The first physical test confirmed the HOME camera,
# but the original floating pair was oversized and lacked a label.
# Build legible raised lettering using original 5x7 glyph geometry: no
# texture, bitmap alignment, font licensing, or alpha dependencies.
GLYPHS={"3":["11110","00001","00001","01110","00001","00001","11110"],"S":["01111","10000","10000","01110","00001","00001","11110"],"W":["10001","10001","10001","10101","10101","10101","01010"],"I":["111","010","010","010","010","010","111"],"T":["11111","00100","00100","00100","00100","00100","00100"],"C":["01111","10000","10000","10000","10000","10000","01111"],"H":["10001","10001","10001","11111","10001","10001","10001"],"D":["11110","10001","10001","10001","10001","10001","11110"],"R":["11110","10001","10001","11110","10100","10010","10001"],"E":["11111","10000","10000","11110","10000","10000","11111"],"M":["10001","11011","10101","10101","10001","10001","10001"],"O":["01110","10001","10001","10001","10001","10001","01110"],"P":["11110","10001","10001","11110","10000","10000","10000"],"L":["10000","10000","10000","10000","10000","10000","11111"],"A":["01110","10001","10001","11111","10001","10001","10001"],"Y":["10001","10001","01010","00100","00100","00100","00100"]," ":["000","000","000","000","000","000","000"]}
def flat_quad(x1,y1,x2,y2,z,mat):
    p,n,i=groups[mat]
    offset=len(p)//3
    for x,y in [(x1,y1),(x2,y1),(x2,y2),(x1,y2)]:
        p.extend((x,y,z));n.extend((0,0,1))
    i.extend((offset,offset+1,offset+2,offset,offset+2,offset+3))

def lettering(text,cy,cell,z,mat):
    width=sum(len(GLYPHS[ch][0])+1 for ch in text)-1
    x=-width*cell/2
    for ch in text:
        g=GLYPHS[ch]
        for row,line in enumerate(g):
            col=0
            while col<len(line):
                if line[col]=='0':
                    col+=1;continue
                first=col
                while col<len(line) and line[col]=='1':col+=1
                y=cy+(3.5-row)*cell
                flat_quad(x+first*cell,y-cell,x+col*cell,y,z,mat)
        x+=(len(g[0])+1)*cell

# A smaller pill-shaped oval instead of the previous square-cornered panel.
# The extra HOME camera margin is intentional; keep every glyph within the
# inner plaque even at its rounded ends. Use raised, non-coplanar layers.
PLATE_Y=4.85
capsule((0,PLATE_Y,.25),23.8,5.4,.60,0)
capsule((0,PLATE_Y,.60),23.35,5.0,.12,1)
capsule((0,PLATE_Y,.72),22.85,4.55,.12,0)
glyph_start=[len(group[0]) for group in groups]
lettering("3SWITCHDS",5.79,.34,.86,4)
lettering("REMOTE PLAY",3.59,.21,.86,2)
assert (5.79-3.5*.34)-(3.59+3.5*.21)>.2
# Test the rounded inner shape, with 0.12 world units of safe inset.
inner_r=4.55/2-.12
inner_straight=(22.85-4.55)/2
for mat,(p,_,_) in enumerate(groups):
    for k in range(glyph_start[mat],len(p),3):
        x,y=p[k:k+2]
        dx=max(0,abs(x)-inner_straight)
        assert dx*dx+(y-PLATE_Y)**2 <= inner_r*inner_r+1e-6, (mat,x,y)
# Scale the previously hardware-tested geometry to 57%; keep recognizable
# silhouettes and center them horizontally underneath the title.
def mini(origin,center,size,mat,angle):
    box(origin,tuple(x*.57 for x in center),tuple(x*.57 for x in size),mat,angle)
# A compact pair of original geometric handhelds.
left=(-6.6,-3.15,.4); la=(14,-7,-6)
mini(left,(0,0,0),(15.2,7.8,1.55),0,la)
mini(left,(0,0,.86),(10.2,6.1,.20),1,la)
mini(left,(0,.20,1.01),(9.25,5.15,.10),3,la)
mini(left,(-6.6,0,.1),(2.35,7.5,1.55),2,la)
mini(left,(6.6,0,.1),(2.35,7.5,1.55),5,la)
for x,y in [(-6.65,1.3),(6.65,-1.3),(-6.65,-1.8),(6.65,1.8)]:
    mini(left,(x,y,1.05),(.85,.85,.30),0,la)
right=(6.6,-3.15,.65); ra=(-15,10,5)
mini(right,(0,3.25,0),(11.1,6.0,1.25),0,ra)
mini(right,(0,3.25,.72),(8.7,4.7,.18),1,ra)
mini(right,(0,3.25,.86),(7.75,3.8,.14),2,ra)
mini(right,(0,-3.0,1.1),(11.1,5.8,1.5),0,ra)
mini(right,(0,-3.0,1.93),(5.9,4.0,.16),1,ra)
mini(right,(0,-3.0,2.02),(5.15,3.3,.13),3,ra)
mini(right,(-3.8,-2.6,1.98),(1.25,1.25,.20),4,ra)
for x,y in [(3.8,-2.0),(4.4,-2.6),(3.8,-3.2),(3.2,-2.6)]:
    mini(right,(x,y,2.0),(.45,.45,.22),4,ra)
mini(right,(0,.13,.60),(10.4,.45,1.2),3,ra)
# A compact three-dot link between both silhouettes.
for index in range(3):
    box((-1.21+index*1.21,-3.02,.8),(0,0,0),(.56,.56,.36),2,(0,0,45))
# Keep the physical safe area conservative, including rotation and depth.
points=[(p[k],p[k+1],p[k+2]) for p,_,_ in groups for k in range(0,len(p),3)]
lo=[min(q[k] for q in points) for k in range(3)]
hi=[max(q[k] for q in points) for k in range(3)]
assert -12.0<=lo[0] and hi[0]<=12.0 and -7.5<=lo[1] and hi[1]<=7.6, (lo,hi)
print("Safe-area bounds:",lo,hi)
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
 "meshes":[{"name":"3SwitchDS Remote Play","primitives":primitives}],
 "materials":[{"name":name,"alphaMode":"OPAQUE","pbrMetallicRoughness":{"baseColorFactor":color,"metallicFactor":0,"roughnessFactor":.82}} for name,color in colors],
 "buffers":[{"byteLength":len(data),"uri":"data:application/octet-stream;base64,"+base64.b64encode(data).decode()}],
 "bufferViews":views,"accessors":access
}
out.parent.mkdir(parents=True, exist_ok=True)
out.write_text(json.dumps(scene,separators=(",",":")))
print(f"{out.name}: {sum(len(g[0])//3 for g in groups)} vertices, {len(primitives)} materials")
