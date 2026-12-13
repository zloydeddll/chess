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
        self.smooth = {}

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

    def lathe(self, profile, mat, sides=24, smooth=True):
        base = len(self.vertices)
        for h,r in profile:
            for i in range(sides):
                angle = tau*i/sides
                self.vertices.append((r*cos(angle),h,r*sin(angle)))
        ring_directions = []
        if smooth:
            for j in range(len(profile)):
                low = profile[max(0, j - 1)]
                high = profile[min(len(profile) - 1, j + 1)]
                height = high[0] - low[0]
                radius = low[1] - high[1]
                length = sqrt(height * height + radius * radius) or 1
                ring_directions.append((height / length, radius / length))
        for j in range(len(profile)-1):
            for i in range(sides):
                n = (i+1)%sides
                a = base + j*sides
                self.face([a+i,a+i+sides,a+n+sides,a+n],mat,
                          [(i/sides,1-j/(len(profile)-1)),(i/sides,1-(j+1)/(len(profile)-1)),
                           ((i+1)/sides,1-(j+1)/(len(profile)-1)),((i+1)/sides,1-j/(len(profile)-1))])
                if smooth:
                    directions = []
                    for ring, side in ((j,i), (j+1,i), (j+1,n), (j,n)):
                        radial, vertical = ring_directions[ring]
                        angle = tau * side / sides
                        directions.append((radial*cos(angle), vertical, radial*sin(angle)))
                    self.smooth[len(self.faces)-1] = directions
        for top in (False, True):
            shift = base
            if top: shift += (len(profile)-1)*sides
            center = len(self.vertices)
            self.vertices.append((0,profile[-1 if top else 0][0],0))
            for i in range(sides):
                ab = [shift+i, shift+(i+1)%sides]
                if top: ab.reverse()
                self.face([center]+ab,mat)

    def loft(self, rings, mat, sides=18):
        first = len(self.vertices)
        for y, xc, zc, rx, rz in rings:
            for i in range(sides):
                angle = tau*i/sides
                self.vertices.append((xc+rx*cos(angle),y,zc+rz*sin(angle)))
        for j in range(len(rings)-1):
            start=first+j*sides
            for i in range(sides):
                n=(i+1)%sides
                self.face([start+i,start+i+sides,start+n+sides,start+n],mat,
                          [(i/sides,j/(len(rings)-1)),(i/sides,(j+1)/(len(rings)-1)),
                           ((i+1)/sides,(j+1)/(len(rings)-1)),((i+1)/sides,j/(len(rings)-1))])
        for end in (0,len(rings)-1):
            y,xc,zc,_,_=rings[end]
            center=len(self.vertices)
            self.vertices.append((xc,y,zc))
            start=first+end*sides
            for i in range(sides):
                edge=[start+i,start+(i+1)%sides]
                if end: edge.reverse()
                self.face([center]+edge,mat)

def tag(name,data=b""):
    return b"\1"+name.encode()+b"\0"+pack("<I",len(data))+data

def lod(mesh, resolution, mass=0, selection=None, memory_names=(), piece_material=False, fixed_origin=False):
    points,faces=mesh.vertices,mesh.faces
    normals = []
    face_indices = []
    for index,(ids,_,_) in enumerate(faces):
        if index in mesh.smooth:
            face_indices.append(list(range(len(normals),len(normals)+len(ids))))
            normals.extend(mesh.smooth[index])
            continue
        a,b,c = (points[i] for i in ids[:3])
        u = [b[i]-a[i] for i in range(3)]
        v = [c[i]-a[i] for i in range(3)]
        n = [u[(i+1)%3]*v[(i+2)%3]-u[(i+2)%3]*v[(i+1)%3] for i in range(3)]
        length = sqrt(sum(i*i for i in n)) or 1
        face_indices.append([len(normals)] * len(ids))
        normals.append(tuple(i/length for i in n))
    data = b"P3DM" + pack("<6I",28,256,len(points),len(normals),len(faces),0)
    data += b"".join(pack("<3fI",*p,0) for p in points)
    data += b"".join(pack("<3f",*normal) for normal in normals)
    uvset = pack("<I",0)
    for k,(ids,material,uv) in enumerate(faces):
        # Real Virtuality faces use clockwise winding.
        corners = list(zip(ids,face_indices[k],uv))[::-1]
        data += pack("<I",len(corners))
        for vertex,normal,(u,v) in corners:
            data += pack("<IIff",vertex,normal,u,v)
            uvset += pack("<ff",u,v)
        if len(corners)==3: data += bytes(16)
        data += bytes(4)
        texture = ""
        surface = ""
        if material == "shade":
            texture = "FieldChess\\data\\shade_ca.paa"
        elif material:
            texture = "FieldChess\\data\\"+material+"_co.paa"
            if piece_material:
                surface = "FieldChess\\data\\piece.rvmat"
        data += texture.encode()+b"\0"+surface.encode()+b"\0"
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
    if fixed_origin:
        data += tag("#Property#",b"autocenter\0".ljust(64,b"\0")+b"0\0".ljust(64,b"\0"))
    return data+tag("#EndOfFile#")+pack("<f",resolution)

def save(name, mesh, collider=None, mass=0, ghost=False, inventory=False, shadow=None, surface_height=None):
    sections = [lod(mesh,1,selection="camo" if ghost else None, piece_material=shadow is not None)]
    if shadow:
        sections.append(lod(shadow,10000))
        # A symmetric Geometry LOD keeps the model origin at the foot.
        anchor = Mesh()
        anchor.box((-.003,-.002,-.003),(.003,.002,.003),"")
        sections.append(lod(anchor,1e13,mass=.032,selection="component01",fixed_origin=True))
        memory = Mesh()
        memory.vertices = [(0,0,0)]
        sections.append(lod(memory,1e15,memory_names=("fc_foot",)))
    if collider:
        bounds = Mesh()
        bounds.box(*collider,"")
        sections += [lod(bounds,1e13,mass,"component01",fixed_origin=inventory),lod(bounds,6e15,selection="component01")]
        memory = Mesh()
        memory.vertices = list(collider)
        names = ()
        if inventory:
            lo, hi = collider
            center = tuple((a + b) / 2 for a, b in zip(lo, hi))
            inventory_view = (center[0] - .48, center[1] + .12, center[2] + .72)
            memory.vertices += [center, inventory_view]
            names = ("boundingbox_min", "boundingbox_max", "ce_center", "invView")
        elif surface_height is not None:
            memory.vertices = []
        if surface_height is not None:
            memory.vertices.append((0, surface_height, 0))
            names += ("fc_surface",)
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
    base=[(0,.016),(.001,.019),(.004,.020),(.006,.020),(.008,.0185),(.0095,.016),(.011,.016),(.012,.017),(.014,.017),(.016,.013)]
    profiles = {
        1:[(.021,.009),(.032,.0055),(.035,.0057),(.037,.0095),(.039,.010),(.041,.008),(.043,.006),(.045,.0085),(.049,.010),(.054,.0095),(.058,.007),(.060,.0035),(.0605,.001)],
        2:[(.02,.011),(.027,.010),(.031,.013)],
        3:[(.024,.0095),(.042,.006),(.045,.008),(.046,.013),(.048,.013),(.051,.009),(.054,.0085),(.058,.0115),(.064,.011),(.071,.008),(.077,.0038),(.079,.0028),(.082,.0038),(.085,.001)],
        4:[(.019,.015),(.023,.0125),(.041,.011),(.045,.0135),(.048,.017),(.050,.018),(.055,.018),(.057,.016)],
        5:[(.023,.011),(.045,.006),(.049,.009),(.051,.014),(.054,.014),(.057,.009),(.062,.009),(.073,.015),(.075,.015),(.077,.007),(.081,.005),(.084,.0055),(.089,.0035),(.090,.001)],
        6:[(.024,.012),(.050,.0065),(.053,.010),(.055,.015),(.058,.015),(.061,.010),(.065,.009),(.070,.012),(.074,.014),(.078,.014),(.082,.012),(.084,.006)]
    }
    m.lathe(base+profiles[kind],color)
    if kind==2:
        # A rounded neck sweeps into the poll. The muzzle and paired ears
        # stay legible from a player's downward view of the board.
        m.loft([
            (.026,0,-.001,.012,.013),(.034,0,-.003,.011,.014),
            (.041,0,-.005,.009,.012),(.048,0,-.006,.008,.010),
            (.055,0,-.006,.008,.010),(.062,0,-.004,.009,.011),
            (.069,0,-.002,.008,.009),(.073,0,-.003,.006,.007),
            (.075,0,-.004,.003,.004),
        ],color)
        m.loft([
            (.049,0,.015,.004,.005),(.051,0,.015,.006,.007),
            (.055,0,.013,.0075,.010),(.060,0,.009,.009,.013),
            (.065,0,.005,.009,.013),(.069,0,.001,.008,.010),
            (.072,0,-.003,.005,.007),
        ],color)
        for side in (-1,1):
            x=.0045*side
            m.loft([(.068,x,-.007,.0035,.004),(.074,x,-.008,.003,.003),
                    (.079,x,-.007,.002,.002),(.083,x*1.1,-.005,.001,.001)],color,sides=10)
            accent="ebony" if color=="ivory" else "walnut"
            m.loft([(.061,.0078*side,.0035,.001,.0015),
                    (.062,.0083*side,.0035,.0015,.0017),
                    (.0634,.0078*side,.0035,.001,.0012)],accent,sides=8)
        m.loft([(.035,0,-.014,.003,.003),(.045,0,-.016,.004,.003),
                (.053,0,-.016,.0039,.003),(.061,0,-.014,.003,.0035),
                (.068,0,-.011,.0028,.003),(.072,0,-.008,.002,.002)],color,sides=12)
    elif kind==4:
        for i in range(6):
            angle=tau*i/6
            x,z=.0125*cos(angle),.0125*sin(angle)
            m.box((x-.0037,.055,z-.0037),(x+.0037,.066,z+.0037),color)
    elif kind==5:
        for i in range(6):
            angle=tau*i/6
            x,z=.0115*cos(angle),.0115*sin(angle)
            m.box((x-.0025,.073,z-.0025),(x+.0025,.080,z+.0025),color)
    elif kind==6:
        m.box((-.0025,.080,-.003),(.0025,.098,.003),color)
        m.box((-.008,.087,-.003),(.008,.093,.003),color)
    # Translucent contact shadow follows the piece over either tile color.
    r=.0245
    i=len(m.vertices)
    m.vertices.extend([(-r,-.0009,-r),(-r,-.0009,r),(r,-.0009,r),(r,-.0009,-r)])
    m.face([i,i+1,i+2,i+3],"shade")
    return m

def piece_shadow(kind):
    height=[.060,.073,.085,.064,.089,.092][kind-1]
    shadow=Mesh()
    shadow.lathe([(0,.017),(.007,.018),(.014,.013),(height*.65,.009),
                  (height*.86,.011),(height,.004)],"",sides=10,smooth=False)
    triangles=[]
    for ids,mat,uv in shadow.faces:
        triangles.append((ids[:3],mat,uv[:3]))
        if len(ids)==4:
            triangles.append(([ids[0],ids[2],ids[3]],mat,[uv[0],uv[2],uv[3]]))
    shadow.faces=triangles
    return shadow

def contact_map(size=128):
    pixels=bytearray()
    for y in range(size):
        for x in range(size):
            radius=sqrt(((x+.5)/size-.5)**2+((y+.5)/size-.5)**2)*2
            alpha=int(118*max(0,1-radius*radius)**2)
            pixels.extend((12,17,21,alpha))
    file=maps/"shade_ca.tga"
    file.write_bytes(pack("<BBBHHBHHHHBB",0,0,2,0,0,0,0,0,size,size,32,40)+pixels)
    return file

def save_pieces():
    for prefix,color in (("w","ivory"),("b","ebony")):
        for kind in range(1,7):
            save(prefix+str(kind),piece_mesh(kind,color),shadow=piece_shadow(kind))

def save_legal_marker():
    marker=Mesh()
    marker.lathe([(.0005,.006),(.0015,.008),(.002,.006)],"marker",sides=16,smooth=False)
    save("legal_marker",marker)

def save_kit():
    mesh = board_mesh(True)
    # Match the cleaning kit's held axes: long side along Y, broad face normal along Z.
    mesh.vertices = [(z * .65 + .0035, x * .65 + .0045, y * .90 + .00175) for x, y, z in mesh.vertices]
    axes = tuple(zip(*mesh.vertices))
    collider = (tuple(min(axis) for axis in axes), tuple(max(axis) for axis in axes))
    save("kit", mesh, collider, .9, inventory=True)

if __name__ == "__main__":
    palette = dict(board=(110,68,43),half=(110,68,43),walnut=(109,67,44),
                   ivory=(206,180,136),ebony=(76,51,39),brass=(139,105,49),marker=(179,146,62))
    images = [tga(name,512 if name in ("board","half","walnut") else (256 if name in ("ivory","ebony") else 128),palette[name]) for name in materials]
    save_kit()
    bounds=((-0.225,0,-.225),(.225,.034,.225))
    save("board",board_mesh(),bounds,.9,surface_height=bounds[1][1])
    save("projection",board_mesh(),bounds,.9,True)
    save_pieces()
    images.append(contact_map())
    marker=Mesh()
    for lo,hi in [((-.024,.001,-.024),(.024,.002,-.021)),((-.024,.001,.021),(.024,.002,.024)),
                  ((-.024,.001,-.021),(-.021,.002,.021)),((.021,.001,-.021),(.024,.002,.021))]:
        marker.box(lo,hi,"marker")
    save("marker",marker)
    save_legal_marker()
    if len(sys.argv)>1:
        for image in images:
            subprocess.run([sys.argv[1],str(image),str(output/(image.stem+".paa"))],check=True)
