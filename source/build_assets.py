"""Build original FieldChess P3D meshes and color maps. Python 3 standard library."""
from math import cos, sin, tau, sqrt
from pathlib import Path
from random import Random
from struct import pack
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
output = root / "FieldChess" / "data"
maps = root / "source" / "textures"
maps.mkdir(exist_ok=True)
output.mkdir(exist_ok=True)
materials = ("board", "half", "walnut", "ivory", "ebony", "brass", "marker")

def tga(name, size, base):
    rng = Random(name)
    samples = bytearray()
    knots = [(rng.random(), rng.random(), rng.uniform(0.012, 0.045)) for _ in range(4)]
    for iy in range(size):
        v = (iy + .5) / size
        for ix in range(size):
            u = (ix + .5) / size
            c = base
            if name in ("board", "half"):
                h = 8 if name == "board" else 4
                mx = .056
                my = mx * 8 / h
                if mx <= u < 1-mx and my <= v < 1-my:
                    x = int((u-mx) * 8 / (1-2*mx))
                    y = int((v-my) * h / (1-2*my))
                    c = (198, 169, 123) if (x+y)%2 == 0 else (88, 52, 33)
                elif abs(u-mx+.006)<.0026 or abs(u-1+mx-.006)<.0026 or abs(v-my+.012)<.004 or abs(v-1+my-.012)<.004:
                    c = (167, 127, 54)
            distortion = sum(.032 * sin((u-kx)*14)*cos((v-ky)*17) for kx,ky,_ in knots)
            grain = 4*sin((v+distortion)*630) + 6*sin((v+distortion)*212 + sin(u*14)) + 3*sin(v*1800 + u*2)
            if name in ("brass", "marker"):
                grain *= .22
            grain += rng.gauss(0, 1.65)
            if rng.random() < .0012:
                grain += 14
            rgb = [max(0, min(255, int(k+grain))) for k in c]
            samples.extend(reversed(rgb))
    path = maps / (name + "_co.tga")
    path.write_bytes(pack("<BBBHHBHHHHBB",0,0,2,0,0,0,0,0,size,size,24,32) + samples)
    return path

class Mesh:
    def __init__(self):
        self.vertices = []
        self.faces = []

    def face(self, ids, mat, uv=None):
        self.faces.append((ids, mat, uv or [(0,1),(1,1),(1,0),(0,0)][:len(ids)]))

    def box(self, lo, hi, mat, top=None, top_uv=None):
        x,y,z = lo
        X,Y,Z = hi
        a = len(self.vertices)
        self.vertices.extend([(x,y,z),(X,y,z),(X,y,Z),(x,y,Z),
                              (x,Y,z),(X,Y,z),(X,Y,Z),(x,Y,Z)])
        for group in ((0,1,2,3),(0,4,5,1),(1,5,6,2),(2,6,7,3),(3,7,4,0)):
            self.face([a+i for i in group], mat)
        self.face([a+i for i in (4,7,6,5)], top or mat, top_uv)

    def lathe(self, profile, mat, sides=20):
        base = len(self.vertices)
        for h,r in profile:
            for i in range(sides):
                angle = tau*i/sides
                self.vertices.append((r*cos(angle),h,r*sin(angle)))
        for j in range(len(profile)-1):
            for i in range(sides):
                n = (i+1)%sides
                a = base + j*sides
                self.face([a+i,a+i+sides,a+n+sides,a+n],mat,
                          [(i/sides,1-j/(len(profile)-1)),(i/sides,1-(j+1)/(len(profile)-1)),
                           ((i+1)/sides,1-(j+1)/(len(profile)-1)),((i+1)/sides,1-j/(len(profile)-1))])
        for top in (False, True):
            shift = base
            if top: shift += (len(profile)-1)*sides
            center = len(self.vertices)
            self.vertices.append((0,profile[-1 if top else 0][0],0))
            for i in range(sides):
                ab = [shift+i, shift+(i+1)%sides]
                if top: ab.reverse()
                self.face([center]+ab,mat)

def tag(name,data=b""):
    return b"\1"+name.encode()+b"\0"+pack("<I",len(data))+data

def lod(mesh, resolution, mass=0, selection=None, memory_names=()):
    points,faces=mesh.vertices,mesh.faces
    data = b"P3DM" + pack("<6I",28,256,len(points),len(faces),len(faces),0)
    data += b"".join(pack("<3fI",*p,0) for p in points)
    for ids,_,_ in faces:
        a,b,c = (points[i] for i in ids[:3])
        u = [b[i]-a[i] for i in range(3)]
        v = [c[i]-a[i] for i in range(3)]
        n = [u[(i+1)%3]*v[(i+2)%3]-u[(i+2)%3]*v[(i+1)%3] for i in range(3)]
        length = sqrt(sum(i*i for i in n)) or 1
        data += pack("<3f",*(i/length for i in n))
    uvset = pack("<I",0)
    for k,(ids,material,uv) in enumerate(faces):
        # Real Virtuality faces use clockwise winding.
        corners = list(zip(ids,uv))[::-1]
        data += pack("<I",len(corners))
        for vertex,(u,v) in corners:
            data += pack("<IIff",vertex,k,u,v)
            uvset += pack("<ff",u,v)
        if len(corners)==3: data += bytes(16)
        data += bytes(4)
        texture = "FieldChess\\data\\"+material+"_co.paa" if material else ""
        data += texture.encode()+b"\0\0"
    data += b"TAGG"
    if resolution < 1000:
        data += tag("#UVSet#",uvset)
    if selection:
        data += tag(selection,b"\1"*(len(points)+len(faces)))
    for index, name in enumerate(memory_names):
        mask = bytearray(len(points))
        mask[index] = 1
        data += tag(name, mask)
    if mass:
        data += tag("#Mass#",pack("<f",mass/len(points))*len(points))
        data += tag("#Property#",b"class\0".ljust(64,b"\0")+b"item\0".ljust(64,b"\0"))
    return data+tag("#EndOfFile#")+pack("<f",resolution)

def save(name, mesh, collider=None, mass=0, ghost=False, inventory=False):
    sections = [lod(mesh,1,selection="camo" if ghost else None)]
    if collider:
        bounds = Mesh()
        bounds.box(*collider,"")
        sections += [lod(bounds,1e13,mass,"component01"),lod(bounds,6e15,selection="component01")]
        memory = Mesh()
        memory.vertices = list(collider)
        names = ()
        if inventory:
            lo, hi = collider
            center = tuple((a + b) / 2 for a, b in zip(lo, hi))
            inventory_view = (center[0] + .12, center[1] + .72, center[2] - .48)
            memory.vertices += [center, inventory_view]
            names = ("boundingbox_min", "boundingbox_max", "ce_center", "invView")
        sections += [lod(memory,1e15,memory_names=names)]
    (output/(name+".p3d")).write_bytes(b"MLOD"+pack("<II",257,len(sections))+b"".join(sections))

def board_mesh(folded=False):
    mesh=Mesh()
    uv=[(0,1),(0,0),(1,0),(1,1)]
    if folded:
        mesh.box((-.225,-.027,-.113),(.225,-.001,.113),"walnut")
        mesh.box((-.225,.0005,-.113),(.225,.028,.113),"walnut","half",uv)
        mesh.box((-.017,-.010,-.116),(.017,.015,-.112),"brass")
        mesh.box((-.012,-.014,-.119),(.012,.008,-.115),"brass")
        for x in (-.143,.143):
            mesh.box((x-.017,-.011,.112),(x+.017,.011,.116),"brass")
    else:
        mesh.box((-.225,0,-.225),(.225,.034,-.0007),"walnut","board",
                 [(0,1),(0,.5),(1,.5),(1,1)])
        mesh.box((-.225,0,.0007),(.225,.034,.225),"walnut","board",
                 [(0,.5),(0,0),(1,0),(1,.5)])
        for x in (-.143,.143):
            mesh.box((x-.015,.028,-.006),(x+.015,.035,.006),"brass")
        mesh.box((-.017,.009,-.228),(.017,.029,-.224),"brass")
    return mesh

def piece_mesh(kind,color):
    m=Mesh()
    base=[(0,.014),(.003,.019),(.007,.019),(.011,.016),(.013,.013)]
    profiles = {
        1:[(.02,.008),(.035,.005),(.038,.009),(.041,.009),(.042,.006),(.046,.009),(.051,.010),(.057,.007),(.059,.002)],
        2:[(.02,.011),(.027,.010),(.031,.013)],
        3:[(.023,.011),(.042,.006),(.046,.012),(.051,.010),(.055,.007),(.062,.011),(.070,.008),(.076,.002),(.079,.001)],
        4:[(.018,.014),(.042,.012),(.045,.017),(.054,.017),(.057,.015)],
        5:[(.023,.012),(.047,.006),(.05,.013),(.054,.015),(.057,.009),(.063,.012),(.074,.015),(.076,.004),(.082,.005),(.085,.001)],
        6:[(.024,.012),(.051,.007),(.054,.013),(.059,.015),(.063,.009),(.069,.014),(.078,.013),(.081,.005)]
    }
    m.lathe(base+profiles[kind],color)
    if kind==2:
        # Angular carved horse head (profile in the vertical plane).
        silhouette=[(-.012,.03),(-.009,.055),(-.001,.072),(.001,.079),(.006,.069),(.011,.060),(.019,.050),(.018,.043),(.009,.042),(.003,.038),(.011,.030)]
        count=len(silhouette)
        for x in (-.007,.007):
            m.vertices.extend((x,h,z) for z,h in silhouette)
        offset=len(m.vertices)-2*count
        # Ear and muzzle are covered by a hand-triangulated profile.
        triangles=[(0,1,9),(0,9,10),(1,2,9),(2,3,4),(2,4,5),(2,5,8),(2,8,9),(5,6,7),(5,7,8)]
        for a,b,c in triangles:
            m.face([offset+i for i in (a,b,c)],color)
            m.face([offset+count+i for i in (c,b,a)],color)
        for i in range(count):
            n=(i+1)%count
            m.face([offset+i,offset+count+i,offset+count+n,offset+n],color)
    elif kind==4:
        for i in range(4):
            angle=tau*i/4
            x,z=.012*cos(angle),.012*sin(angle)
            m.box((x-.004,.056,z-.004),(x+.004,.063,z+.004),color)
    elif kind==6:
        m.box((-.0025,.080,-.003),(.0025,.098,.003),color)
        m.box((-.008,.087,-.003),(.008,.093,.003),color)
    return m

def save_kit():
    mesh = board_mesh(True)
    # The right-hand proxy holds the model at the origin. Put the long clasp
    # edge at the fingers and extend the case away from that edge.
    offset = .067
    mesh.vertices = [(x * .74, y * .74, z * .74 + offset) for x, y, z in mesh.vertices]
    collider = ((-.167, -.020, -.089 + offset), (.167, .021, .086 + offset))
    save("kit", mesh, collider, .9, inventory=True)

if __name__ == "__main__":
    palette = dict(board=(110,68,43),half=(110,68,43),walnut=(109,67,44),
                   ivory=(190,161,117),ebony=(53,34,28),brass=(139,105,49),marker=(179,146,62))
    images = [tga(name,512 if name in ("board","half","walnut") else 128,palette[name]) for name in materials]
    save_kit()
    bounds=((-0.225,0,-.225),(.225,.034,.225))
    save("board",board_mesh(),bounds,.9)
    save("projection",board_mesh(),bounds,.9,True)
    for prefix,color in (("w","ivory"),("b","ebony")):
        for kind in range(1,7):
            save(prefix+str(kind),piece_mesh(kind,color))
    marker=Mesh()
    for lo,hi in [((-.024,.001,-.024),(.024,.002,-.021)),((-.024,.001,.021),(.024,.002,.024)),
                  ((-.024,.001,-.021),(-.021,.002,.021)),((.021,.001,-.021),(.024,.002,.021))]:
        marker.box(lo,hi,"marker")
    save("marker",marker)
    if len(sys.argv)>1:
        for image in images:
            subprocess.run([sys.argv[1],str(image),str(output/(image.stem+".paa"))],check=True)
