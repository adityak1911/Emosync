"""EmotionSync robot body: parametric source for every printed part.
Usage:  pip install manifold3d numpy trimesh ;  python emosync_body.py OUTPUT_FOLDER
Units are mm. Front of the robot is -Y, up is +Z, the table is Z = 0.
Measure your own parts, change the numbers under MEASURE THESE, and run it again.
"""
import sys, os
import numpy as np
from manifold3d import Manifold as M, Mesh, CrossSection as CS

# ------------------------------------------------------------ MEASURE THESE
DEVKIT   = (51.5, 28.4)          # ESP32 DevKit V1, length x width
OLED_PCB = (27.3, 27.8)          # 0.96 inch SSD1306 board, width x height
OLED_WIN = (23.4, 12.6)          # window; the lit area is 21.7 x 10.9
TOUCH    = 25.0                  # square pocket, fits 24 x 24 and 15 x 11 TTP223 boards
BATTERY  = (35.0, 53.0, 11.0)    # 103450 cell with its protection board, plus allowance
CHARGER  = (17.6, 28.5, 1.7)     # TP4056 USB-C board, width x length x thickness
SWITCH   = (8.8, 13.6)           # KCD11 rocker cut-out
LED_D    = 5.2                   # 5 mm LED plus clearance
# ------------------------------------------------------------ shape
WALL  = 2.4
HEAD  = dict(a=38.0, b=33.5, c=26.0, z=54.0, p=2.5, q=3.0)
BODY  = dict(a=36.0, b=32.0, c=30.0, z=12.0, p=2.5, q=3.0)
NECK  = 34.0                     # height where head and body part
VISOR = (47.0, 30.0)
EAR_Z = 54.0
HEART = (0.0, 19.0, 17.0)        # x, z, width
SCREW_PILOT, SCREW_CLEAR, SCREW_HEAD = 2.1, 2.9, 5.4   # M2.5 self-tapping
FN = 64

def blob(s, d=0.0, nu=220, nv=120):
    """Rounded head/body shape, shrunk by d on every axis."""
    a, b, c, p, q = s['a']-d, s['b']-d, s['c']-d, s['p'], s['q']
    th = np.linspace(0, np.pi, nv+1)[1:-1]; ph = np.linspace(0, 2*np.pi, nu, endpoint=False)
    T, P = np.meshgrid(th, ph, indexing='ij')
    D = np.stack([np.sin(T)*np.cos(P), np.sin(T)*np.sin(P), np.cos(T)], -1).reshape(-1, 3)
    D = np.vstack([D, [0, 0, 1], [0, 0, -1]])
    F = (np.abs(D[:,0]/a)**p + np.abs(D[:,1]/b)**p)**(q/p) + np.abs(D[:,2]/c)**q
    V = D * (F**(-1/q))[:,None] + [0, 0, s['z']]
    n = nv-1; f = []
    for i in range(n-1):
        for j in range(nu):
            k = (j+1) % nu; A, B, C, E = i*nu+j, i*nu+k, (i+1)*nu+j, (i+1)*nu+k
            f += [[A, C, B], [B, C, E]]
    N, S = n*nu, n*nu+1
    for j in range(nu):
        k = (j+1) % nu; f += [[N, j, k], [S, (n-1)*nu+k, (n-1)*nu+j]]
    m = M(Mesh(V.astype(np.float32), np.array(f, np.uint32)))
    assert m.volume() > 0
    return m

def box(x0, x1, y0, y1, z0, z1): return M.cube([x1-x0, y1-y0, z1-z0]).translate([x0, y0, z0])
def cyl(x, y, z0, z1, r, r2=None): return M.cylinder(z1-z0, r, r if r2 is None else r2, FN).translate([x, y, z0])
def cylx(x0, x1, y, z, r, r2=None):
    return M.cylinder(x1-x0, r, r if r2 is None else r2, FN).rotate([0, 90, 0]).translate([x0, y, z])
def ell(r, pos, rot=(0,0,0)): return M.sphere(1, 96).scale(list(r)).rotate(list(rot)).translate(list(pos))
def prism(cs, y0, y1, x=0, z=0):
    """Extrude an X-Z outline along Y."""
    return cs.extrude(y1-y0).rotate([90, 0, 0]).translate([x, y1, z])
def rrect(w, h, r): return CS.square([w-2*r, h-2*r], True).offset(r, quality=96)
def heart(w):
    t = np.linspace(0, 2*np.pi, 160, endpoint=False)
    x = 16*np.sin(t)**3; y = 13*np.cos(t)-5*np.cos(2*t)-2*np.cos(3*t)-np.cos(4*t)
    pts = np.stack([x, y+2.4], 1)[::-1]*(w/32)
    return CS([pts.tolist()]).offset(0.6, quality=48)
def union(l):
    r = l[0]
    for m in l[1:]: r = r + m
    return r

H, B = (lambda d=0: blob(HEAD, d)), (lambda d=0: blob(BODY, d))
BIG = 200
above = lambda z: box(-BIG, BIG, -BIG, BIG, z, BIG)
below = lambda z: box(-BIG, BIG, -BIG, BIG, -BIG, z)
LUGS   = [(sx*15.5, y) for sx in (-1, 1) for y in (-19.5, 19.5)]
BOSSES = [(sx*26.3, sy*14.6) for sx in (-1, 1) for sy in (-1, 1)]
POSTS  = [(sx*20.7, sy*20.0) for sx in (-1, 1) for sy in (-1, 1)]
PLATE0, PLATE1 = 1.0, 3.4                       # base plate
DECK0 = PLATE1 + BATTERY[2] + 1.0; DECK1 = DECK0 + 2.0
CH_Z  = DECK1 + 1.2                             # underside of charger board
USB_Z = CH_Z + CHARGER[2] + 1.6                 # centre of the USB-C socket
PCB_Y = 1.6                                     # DevKit: solder side
SP0, SP1 = 12.4, 14.8                           # spine plate
OLED_PLANE = -30.0
SWX = -25.0

def antenna_xf(m, s): return m.rotate([0, s*14, 0]).translate([s*17.0, 0, 76.5])

def make():
    P = {}
    visor_cs = rrect(*VISOR, 11.0)
    pocket = CS.square([OLED_PCB[0]+1.0, OLED_PCB[1]+1.4], True)
    front = lambda cs, y1=0: prism(cs, -60, y1, 0, HEAD['z'])

    # ---------------- head
    cavity = H(WALL) - (front(visor_cs.offset(3, quality=48)) - H(5.0))
    # touch pocket: flat 1.8 mm under the crown
    top = HEAD['z']+HEAD['c']
    cavity = cavity + box(-TOUCH/2, TOUCH/2, -TOUCH/2, TOUCH/2, top-12, top-1.8)
    # screw bosses at the neck, tapered so that they print without support
    bosses = union([cyl(x, y, NECK, NECK+10, 3.4) + cyl(x, y*1.13, NECK, NECK+10, 3.4) for x, y in LUGS])
    head = (H() - cavity) + (bosses ^ H(0.5))
    head = head - (front(visor_cs.offset(0.2)) - H(2.9)) - front(pocket)
    for x, y in LUGS: head = head - cyl(x, y, NECK-1, NECK+8, SCREW_PILOT/2)
    head = head - cylx(-60, 60, 0, EAR_Z, 8.0)
    for s in (-1, 1): head = head - antenna_xf(cyl(0, 0, -20, 20, 2.6), s)
    passage = box(-27.8, 27.8, -4.2, 11.6, NECK-8, NECK+8)              # lets the DevKit through the neck
    P['head'] = (head - passage) ^ above(NECK)

    # ---------------- visor
    v = (front(visor_cs) ^ H(0.5))
    glass = CS.square([OLED_PCB[0]+1.0, 22.0], True)
    v = v - (H(2.9) - front(pocket)) - prism(glass, OLED_PLANE, 0, 0, HEAD['z']) - prism(pocket, OLED_PLANE+1.4, 0, 0, HEAD['z'])
    w0 = CS.square([OLED_WIN[0], OLED_WIN[1]], True)
    flare = w0.extrude(6, scale_top=(1.30, 1.55)).rotate([90, 0, 0]).translate([0, OLED_PLANE+0.6, HEAD['z']])
    P['visor'] = v - flare - prism(w0, -40, 0, 0, HEAD['z'])

    # ---------------- body
    arms = union([ell((12.8, 8.4, 8.2), (s*23.0, -23.2, 17.0), (0, s*20, s*30)) for s in (-1, 1)])
    body = (B() + arms) - B(WALL)
    hx, hz, hw = HEART
    lug = union([cyl(x, y, NECK-3, NECK, 3.6) + cyl(x, y*1.2, NECK-3, NECK, 3.6) for x, y in LUGS])
    boss = union([(cyl(x, y, PLATE1, PLATE1+9, 3.2) + cyl(x*1.12, y*1.12, PLATE1, PLATE1+9, 3.2)) for x, y in BOSSES])
    # sloped top of the boss, so the body prints upside down without support
    boss = boss + union([cyl(x*1.12, y*1.12, PLATE1+9, PLATE1+14, 3.2, 0.4) for x, y in BOSSES])
    body = body + ((lug + boss) ^ B(0.5))
    for x, y in LUGS:   body = body - cyl(x, y, NECK-4, NECK+1, SCREW_CLEAR/2)
    for x, y in BOSSES: body = body - cyl(x, y, 0, PLATE1+8, SCREW_PILOT/2)
    body = body - prism(heart(hw).offset(0.2), -60, -20, hx, hz)
    body = body - prism(rrect(13.4, 7.8, 3.8), 15, 60, 0, USB_Z)       # USB-C plug
    for i in range(-2, 3): body = body - prism(rrect(2.2, 5.0, 1.0), 15, 60, i*4.4, NECK-5.6)  # vents
    inner = B(WALL).slice(PLATE1).offset(-0.05)
    body = body - (inner.extrude(PLATE1+1).translate([0, 0, -1]) - B(0.9))
    body = body - box(-BATTERY[0]/2-.4, BATTERY[0]/2+.4, -BATTERY[1]/2-.4, BATTERY[1]/2+.4, -1, 12) - passage
    P['body'] = body ^ below(NECK) ^ above(0)

    # ---------------- heart window with LED socket
    yf = -BODY['b'] - 0.8
    h = prism(heart(hw), yf, -27.5, hx, hz)
    fl = (prism(heart(hw).offset(1.8, quality=48), -40, -27.5, hx, hz) ^ B(WALL+0.1))
    cone = M.cylinder(12.5, 9.2, 4.4, FN).rotate([-90, 0, 0]).translate([hx, -28.5, hz])
    hol  = M.cylinder(7.5, 7.0, 3.6, FN).rotate([-90, 0, 0]).translate([hx, -28.5, hz])
    hol  = hol + prism(heart(hw).offset(-1.6), yf+1.6, -28.45, hx, hz)
    socket = M.cylinder(20, LED_D/2, LED_D/2, FN).rotate([-90, 0, 0]).translate([hx, -24, hz])
    cone = (cone ^ B(WALL+0.1)) - box(-20, 20, -27.0, 0, 0, DECK0-0.5)   # clears the battery
    hol = hol - box(-20, 20, -28.4, 0, 0, DECK0+0.8)
    P['heart'] = (h + fl + cone) - hol - socket

    # ---------------- base plate
    outline = B(WALL+0.35).slice(PLATE0)
    base = outline.extrude(PLATE1-PLATE0).translate([0, 0, PLATE0])
    bw, bl, bh = BATTERY[0]/2+0.3, BATTERY[1]/2+0.3, PLATE1+6
    fence = box(-bw-1.6, bw+1.6, -13, 13, PLATE0, bh) - box(-bw, bw, -14, 14, 0, 20)
    ends = box(-10, 10, -bl-1.4, bl+1.4, PLATE0, PLATE1+4.5) - box(-11, 11, -bl, bl, 0, 20)
    base = base + (((fence + ends)) ^ B(WALL+0.8))
    # raised pocket so the switch never touches the table
    sw, sl, up = SWITCH[0], SWITCH[1], 5.0
    pk = box(SWX-6.9, SWX+5.2, -10.2, 10.2, PLATE0, PLATE1+up)
    pi = box(SWX-5.4, SWX+5.4-1.7, -8.7, 8.7, PLATE0-1, PLATE1+up-1.8)
    base = base - box(SWX-6.9, -bw, -10.2, 10.2, PLATE1, 20) + (pk ^ B(WALL+0.5)) - pi
    base = base - box(SWX-sw/2-0.6, SWX+sw/2-0.6, -sl/2, sl/2, 0, 20)
    base = base + union([cyl(x, y, PLATE0, DECK0, 2.9) for x, y in POSTS])
    for x, y in POSTS:  base = base - cyl(x, y, DECK0-9, DECK0+1, SCREW_PILOT/2)
    for x, y in BOSSES: base = base - cyl(x, y, 0, 6, SCREW_CLEAR/2) - cyl(x, y, 0, PLATE0+0.9, SCREW_HEAD/2)
    for y in (-18, -9, 0, 9, 18): base = base - prism(rrect(2, 2, 0.4), 0, 0.01) - box(-11, 11, y-1, y+1, 0, PLATE1+0.1)
    P['base'] = base

    # ---------------- chassis: deck, charger rails, spine for the DevKit
    deck = CS.square([47.5, 46], True).offset(-3).offset(3, quality=48).extrude(2).translate([0, 0, DECK0])
    deck = deck ^ B(WALL+1.6)
    deck = deck - box(-13, 13, -40, -8, 0, 40)
    for x, y in BOSSES: deck = deck - cyl(x, y, 0, 40, 4.0) - cyl(x*1.12, y*1.12, 0, 40, 4.0)
    deck = deck - box(-40, -20.4, -8.6, 8.6, 0, 40)                    # switch terminals
    deck = deck - box(-7, 7, 2, 24, 0, 40)                             # air under the charger
    cw, cl, ct = CHARGER; cy1 = 28.0; cy0 = cy1-cl
    rail = box(-cw/2-2, cw/2+2, cy0-2, 23.5, DECK0, CH_Z+ct+1.6)
    rail = rail - box(-cw/2-0.2, cw/2+0.2, cy0-0.1, 40, CH_Z, CH_Z+ct+0.3) - box(-cw/2+1.0, cw/2-1.0, cy0-0.1, 40, 0, 60)
    ch = deck + rail
    dz0 = EAR_Z - DEVKIT[1]/2
    spine = box(-22, 22, SP0, SP1, DECK0, EAR_Z+13)
    spine = spine - box(-cw/2-0.2, cw/2+0.2, 0, 40, DECK1, DECK1+13.5)
    spine = spine - box(-15, 15, 0, 40, EAR_Z-7, EAR_Z+7) + box(-1.2, 1.2, SP0, SP1, EAR_Z-8, EAR_Z+8)
    fins = union([box(x-1.4, x+1.4, PCB_Y, SP0+0.5, EAR_Z-8.5, EAR_Z+8.5) for x in (-18, 0, 18)])
    stop = box(-27.3, -25.9, PCB_Y-1.6, 11, EAR_Z-7, EAR_Z+7) + box(-27.3, -17, 8.4, 11, EAR_Z-7, EAR_Z+7)
    gus = union([box(s*18.6-1.2, s*18.6+1.2, 0, SP0+0.5, DECK0, DECK1+12) for s in (-1, 1)])
    gus = gus - M.cube([60, 40, 40]).rotate([45, 0, 0]).translate([-30, -0.5, DECK1+0.0])
    ch = ch + spine + fins + stop
    for x in (-12.5, 9.0):                                            # cable-tie slots
        for z in (EAR_Z-11, EAR_Z+9): ch = ch - box(x-2, x+2, 0, 40, z, z+2)
    for x, y in POSTS: ch = ch + (cyl(x, y, DECK0, DECK1, 3.4)) - cyl(x, y, 0, 40, SCREW_CLEAR/2)
    P['chassis'] = ch

    # ---------------- ears
    def ear(usb):
        a = np.linspace(0, np.pi/2, 24)            # disc with a soft 4.5 mm edge
        prof = [[0, 0], [14.5, 0]] + [[10.0+4.5*np.cos(t), 8.2+4.5*np.sin(t)] for t in a] + [[0, 12.7]]
        e = CS([[[float(u), float(w)] for u, w in prof]]).revolve(128).rotate([0, 90, 0]).translate([30, 0, EAR_Z])
        e = e - (cylx(41.5, 45, 0, EAR_Z, 9.6) - cylx(41, 46, 0, EAR_Z, 8.6)) - H(-0.1)
        if usb:                                   # push-in cap over the Micro-USB port
            e = e + (ell((3.0, 8.6, 8.6), (41.8, 0, EAR_Z)) ^ box(41, 60, -20, 20, 0, 100))
            t = cylx(33.5, 41, 0, EAR_Z, 7.8) - cylx(30, 40.2, 0, EAR_Z, 6.2)
            t = t - box(30, 38.4, -1.0, 1.0, 0, 100) - box(30, 38.4, -10, 10, EAR_Z-1, EAR_Z+1)
            return e + t - cylx(35, 40.5, 0, EAR_Z-14.6, 2.2)              # fingernail notch
        e = e + cylx(30.5, 41, 0, EAR_Z, 7.8)     # glued ear that carries the push button
        return e - cylx(30, 40.2, 0, EAR_Z, 6.2) - cylx(40, 50, 0, EAR_Z, 5.2)
    P['ear_usb']    = ear(True)
    P['ear_button'] = ear(False).mirror([1, 0, 0])
    cap = cylx(38.9, 40.1, 0, EAR_Z, 5.9) + cylx(40, 43.0, 0, EAR_Z, 4.95) + (ell((1.8, 4.95, 4.95), (43.0, 0, EAR_Z)) ^ box(42.9, 60, -9, 9, 0, 100))
    P['button_cap'] = cap.mirror([1, 0, 0])
    plug = cylx(31.6, 33.8, 0, EAR_Z, 6.05) - box(30, 40, -1.2, 1.2, EAR_Z+3.6, EAR_Z+9) - box(30, 40, -1.2, 1.2, EAR_Z-9, EAR_Z-3.6)
    P['button_plug'] = plug.mirror([1, 0, 0])

    # ---------------- antenna stem and ball (made upright, moved by antenna_xf)
    collar = antenna_xf(cyl(0, 0, -4, 4.6, 4.4, 3.0), 1) - H(-0.05)      # follows the head surface
    collar = collar.translate([-17.0, 0, -76.5]).rotate([0, -14, 0])
    P['stem'] = cyl(0, 0, -5, 17, 2.4) + collar - cyl(0, 0, -6, 18, 1.3)
    b = M.sphere(6.6, 96).translate([0, 0, 18.6]) - box(-9, 9, -9, 9, 0, 13.4)
    P['ball'] = b - cyl(0, 0, 10, 17.1, 2.5) - cyl(0, 0, 17, 21.6, 2.0) 

    # ---------------- bow
    lobe = lambda s: (ell((8.6, 3.6, 6.0), (s*8.0, 0, 0), (0, -s*14, 0)) ^ box(min(0,s*20), max(0,s*20), -9, 9, -12, 12))
    bow = lobe(1) + lobe(-1) + ell((3.3, 4.3, 3.7), (0, 0, 0))
    for s in (-1, 1):
        bow = bow - ell((3.6, 1.2, 0.7), (s*6.5, -3.8, 0.6), (0, -s*14, 0))
    bow = bow.scale([1.12, 1.12, 1.12]).rotate([-28, 22, -14]).translate([20.5, -13.0, 77.0])
    P['bow'] = bow - H(-0.05)
    return P

def dummies():
    """Stand-ins for the electronics, used by the fit check."""
    D = {}
    L, W = DEVKIT; x0 = -L/2
    pcb = box(x0, x0+L, 0, PCB_Y, EAR_Z-W/2, EAR_Z+W/2)
    pins = union([box(-18.5, 19.5, PCB_Y, 10.2, EAR_Z+s*12.7-1.3, EAR_Z+s*12.7+1.3) for s in (-1, 1)])
    D['devkit'] = pcb + pins + box(x0+1, x0+26, -3.2, 0, EAR_Z-9, EAR_Z+9) + box(x0+L-5, x0+L+0.8, -2.8, 0, EAR_Z-4, EAR_Z+4)
    D['battery'] = box(-BATTERY[0]/2, BATTERY[0]/2, -BATTERY[1]/2, BATTERY[1]/2, PLATE1, PLATE1+BATTERY[2])
    cw, cl, ct = CHARGER
    D['charger'] = box(-cw/2, cw/2, 28-cl, 28, CH_Z+.05, CH_Z+ct) + box(-4.5, 4.5, 21, 28.6, CH_Z+ct, CH_Z+ct+3.2) + box(-3, 3, 5, 12, CH_Z+ct, CH_Z+ct+2)
    D['buzzer'] = cyl(17, -7, DECK1+.05, DECK1+9.5, 6.0)
    D['tact'] = box(-38.8, -33.85, -3, 3, EAR_Z-3, EAR_Z+3)
    D['boost'] = box(-10, 10, SP1+.05, SP1+7, 38, 64)
    z = HEAD['z']; w, h = OLED_PCB
    D['oled'] = box(-w/2, w/2, OLED_PLANE+1.5, OLED_PLANE+2.8, z-h/2, z+h/2) + box(-13.3, 13.3, OLED_PLANE+.05, OLED_PLANE+1.5, z-9.6, z+9.6)
    D['touch'] = box(-12, 12, -12, 12, 75.4, 78.1)
    D['switch'] = box(SWX-.6-4.3, SWX-.6+4.3, -6.7, 6.7, 3.0, 17.5)
    D['led'] = M.cylinder(9, 2.5, 2.5, 32).rotate([-90, 0, 0]).translate([0, -23, HEART[1]]) + M.cylinder(9, 1.6, 1.6, 32).rotate([-90, 0, 0]).translate([0, -14, HEART[1]])
    return D

# orientation in which each part goes on the print bed
PRINT = {'head': (0,0,0), 'visor': (-90,0,0), 'body': (180,0,0), 'heart': (90,0,0), 'base': (0,0,0), 'chassis': (0,0,0),
         'ear_usb': (0,90,0), 'ear_button': (0,-90,0), 'button_cap': (0,90,0), 'button_plug': (0,90,0), 'stem': (0,0,0), 'ball': (0,0,0), 'bow': (62,0,0)}

def to_trimesh(m):
    import trimesh
    g = m.to_mesh(); return trimesh.Trimesh(np.array(g.vert_properties)[:, :3], np.array(g.tri_verts), process=False)

if __name__ == '__main__':
    out = sys.argv[1] if len(sys.argv) > 1 else 'stl'; os.makedirs(out, exist_ok=True)
    for n, m in make().items():
        m = m.rotate(list(PRINT[n])); b = m.bounding_box(); m = m.translate([-(b[0]+b[3])/2, -(b[1]+b[4])/2, -b[2]])
        t = to_trimesh(m); t.merge_vertices(); t.export(f'{out}/{n}.stl')
        print(f'{n:9s} watertight={t.is_watertight} pieces={len(m.decompose())} size={np.round(t.extents,1)} volume={m.volume()/1000:.1f} cm3')
