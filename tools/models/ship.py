# blender -b --factory-startup --disable-autoexec Starship-V2.blend -P ship.py -- out.bin
# "Starship V2" by kain26 (MIT) -> the frame of the game: y up, base at 0, heat shield towards +x, flaps towards +-z.
import bpy, sys, os, math, time
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pack
from pack import Bag, unit, weld, mesh_arrays, decimated

OUT = sys.argv[sys.argv.index("--") + 1]
T0 = time.time()
SR, SY = 1.07 / 4.5, 12.0 / 52.0          # across, along
rng = np.random.default_rng(7)


def place(v): return np.stack([-v[:, 1] * SR, v[:, 2] * SY, -v[:, 0] * SR], axis=1)
def turn(n): return unit(np.stack([-n[:, 1] / SR, n[:, 2] / SY, -n[:, 0] / SR], axis=1))


def clean(s): return " ".join(s.split())


def colour(m):
    if m is None: return (0.3, 0.3, 0.3)
    b = next((x for x in m.node_tree.nodes if x.type == "BSDF_PRINCIPLED"), None)
    return tuple(b.inputs["Base Color"].default_value[:3]) if b else (0.3, 0.3, 0.3)


# What each material is in the game: paint, and how much brighter than in the file.
def paint_of(name):
    n = clean(name)
    if n.startswith("301"): return "steel", 1.0
    if n.startswith("Ceramic"): return "tile", 1.75
    if n.startswith("Refractory"): return "tile", 1.75
    if n.startswith("Inconel / Underlay"): return "felt", 0.35
    if "Shadow gap" in n or "Gasket" in n or "Carbon" in n: return "dark", 1.6
    if "Nickel" in n or "Polished" in n or "Satin" in n: return "bright", 1.0
    if "Heat tint" in n: return "trim", 1.0
    return "trim", 1.15


HINGE = {"Aft / L": 0, "Aft / R": 1, "Fore / L": 2, "Fore / R": 3}
objs = [o for o in bpy.context.scene.objects if o.type in ("MESH", "CURVE")]
empt = {clean(o.name).split(" • ")[0]: o for o in bpy.context.scene.objects if o.type == "EMPTY"}
joints = []
for k in ("Aft / L", "Aft / R", "Fore / L", "Fore / R"):
    m = next(o for n, o in empt.items() if n.startswith(k)).matrix_world
    o = np.array(m.translation[:])[None]; a = np.array(m.col[2][:3])[None]
    a = place(a)[0]; joints.append((place(o)[0], a / np.linalg.norm(a)))
print("@@ hinges", [([round(float(x), 3) for x in o], [round(float(x), 3) for x in a]) for o, a in joints])
MOVES = ("Airfoil", "Windward", "Leeward", "Refractory edge", "Joint lines", "Doubler")


def joint_of(o):
    if not o.parent: return -1
    p = clean(o.parent.name)
    for k, i in HINGE.items():
        if p.startswith(k) and any(w in clean(o.name) for w in MOVES): return i
    return -1


def tiles(o, bag, key, shade=1.75):
    """Every tile: its face, and a ring that slopes down to the gap. The rest of it nobody sees."""
    m = o.data; mw = np.array(o.matrix_world); nv = len(m.vertices)
    co = np.empty(nv * 3, np.float32); m.vertices.foreach_get("co", co)
    co = co.reshape(-1, 3) @ mw[:3, :3].T + mw[:3, 3]
    ps = [tuple(p.vertices) for p in m.polygons]; mi = np.empty(len(ps), np.int32); m.polygons.foreach_get("material_index", mi)
    cols = [colour(s.material) for s in o.material_slots]
    par = np.arange(nv)
    def f(i):
        while par[i] != i: par[i] = par[par[i]]; i = par[i]
        return i
    for p in ps:
        a = f(p[0])
        for q in p[1:]:
            b = f(q)
            if a != b: par[b] = a
    groups = {}
    for i, p in enumerate(ps): groups.setdefault(f(p[0]), []).append(i)
    V = []; N = []; C = []; T = []; n_ = 0
    skew = 0
    for g in groups.values():
        caps = [i for i in g if len(ps[i]) != 4 or len(g) < 8]
        big = sorted(g, key=lambda i: -len(ps[i]))
        ids = sorted({q for i in g for q in ps[i]})
        # the two faces that share no corner with each other and have the most corners
        best = None
        for a in big[:6]:
            for b in big[:6]:
                if a < b and not set(ps[a]) & set(ps[b]) and len(ps[a]) == len(ps[b]):
                    if best is None or len(ps[a]) > len(ps[best[0]]): best = (a, b)
        def nrm(i):
            q = co[list(ps[i])]; c = q.mean(axis=0); s = np.zeros(3)
            for k in range(len(q)): s += np.cross(q[k] - c, q[(k + 1) % len(q)] - c)
            return s / max(np.linalg.norm(s), 1e-12), c, 0.5 * np.linalg.norm(s)
        def whole():                     # a cropped tile that does not fit the scheme: as it is
            nonlocal n_
            mid = co[ids].mean(axis=0)
            for i in g:
                q = co[list(ps[i])]; e, c0, _ = nrm(i); e = e if np.dot(e, c0 - mid) > 0 else -e
                V.append(q); N.append(np.repeat(e[None], len(q), 0)); C.append(np.repeat((np.array(cols[mi[i]]) * shade)[None], len(q), 0))
                T.extend((n_, n_ + a, n_ + a + 1) for a in range(1, len(q) - 1)); n_ += len(q)
        if best is None: skew += 1; whole(); continue
        na, ca, aa = nrm(best[0]); nb, cb, ab = nrm(best[1])
        # Outside is the face whose normal points away from the other one; of the two both do, so take the smaller (chamfered) one.
        rings = len(ids) // len(ps[best[0]])
        top, nt, ct, under = (best[0], na, ca, cb) if aa < ab else (best[1], nb, cb, ca)
        if np.dot(nt, ct - under) < 0: nt = -nt
        ring = list(ps[top]); k = len(ring); out = {}
        for i in g:                      # the chamfer: quads that share an edge with the top
            p = ps[i]
            if i == top or len(set(p) & set(ring)) != 2: continue
            for a in range(len(p)):
                x, y = p[a], p[(a + 1) % len(p)]
                if (x in ring) != (y in ring):
                    out[x if x in ring else y] = y if x in ring else x
        if len(out) != k: skew += 1; whole(); continue
        P = co[ring]; Q = co[[out[r] for r in ring]]
        d = Q - ct; d -= np.outer(d @ nt, nt); d = unit(d)
        tone = shade * float(rng.normal(1.0, 0.085)) * (1.9 if rng.random() < 0.004 else 1.0)
        c = np.array(cols[mi[top]]) * tone
        V += [P, Q]; N += [np.repeat(nt[None], k, 0), unit(nt + 1.15 * d)]
        C.append(np.repeat(c[None], 2 * k, 0))
        t = [(n_, n_ + a, n_ + a + 1) for a in range(1, k - 1)]
        for a in range(k):
            b = (a + 1) % k; t += [(n_ + a, n_ + k + a, n_ + k + b), (n_ + a, n_ + k + b, n_ + b)]
        T += t; n_ += 2 * k
    V = np.concatenate(V); N = np.concatenate(N); C = np.concatenate(C); T = np.array(T)
    bag.add(key, place(V), turn(N), C, T)
    return len(groups), skew


# How much of each part is left, by detail: near, middle, far. 0 = left out.
def ratios(n):
    if n.startswith("Hull"): return 0.22, 0.05, 0.012
    if n.startswith("Ogive"): return 0.30, 0.06, 0.012
    if n.startswith("RVac") or n.startswith("Raptor"): return 0.42, 0.07, 0.012
    if n.startswith("Weld crowns"): return 0.55, 0.0, 0.0
    if n.startswith("Seams"): return 0.45, 0.0, 0.0
    if n.startswith("Felt"): return 0.25, 0.0, 0.0
    if n.startswith("Skirt") and "fluting" in n: return 0.6, 0.0, 0.0
    if n.startswith("Close-out"): return 0.5, 0.05, 0.02
    if "raceway" in n: return 0.8, 0.12, 0.03
    if "Umbilical" in n or "Access covers" in n: return 0.7, 0.08, 0.0
    if "deployment door" in n: return 0.7, 0.10, 0.05
    if "Airfoil" in n: return 1.0, 0.5, 0.15
    if "Shoulder fairing" in n or "Fixed seal" in n or "shoulder ramp" in n or "Lifting lug" in n: return 1.0, 0.5, 0.2
    if "Skirt" in n: return 0.6, 0.1, 0.0
    if "Nose cap" in n: return 0.4, 0.1, 0.04
    if "Boundary trim" in n: return 0.8, 0.3, 0.0
    return 1.0, 0.0, 0.0


bags = [Bag(), Bag(), Bag()]
count = 0; odd = 0
for o in objs:
    n = clean(o.name)
    if n.startswith(("Atmosphere", "Ocean", "Distant", "Cloud", "Star")) or any("EARTH" in c.name for c in o.users_collection): continue
    j = joint_of(o)
    tiled = o.type == "MESH" and (n.startswith("TPS 0") or n.startswith("TPS 1") or "Windward" in n or "Leeward" in n or "Hinge tiles" in n)
    if tiled:
        a, b = tiles(o, bags[0], ("shield" if n.startswith("TPS") else "tile", j, 0)); count += a; odd += b
        continue
    r = ratios(n); mw = np.array(o.matrix_world)
    for lod in range(3):
        if r[lod] <= 0: continue
        m = decimated(o, r[lod], 35 if lod == 0 else 50)
        v, nr, t, mi = mesh_arrays(m)
        v = v @ mw[:3, :3].T + mw[:3, 3]; nr = unit(nr @ np.linalg.inv(mw[:3, :3]))
        if np.linalg.det(mw[:3, :3]) < 0: t = t[:, ::-1]
        names = [s.name if s else "" for s in m.materials] or [""]
        cols = [colour(s) for s in m.materials] or [(0.3,) * 3]
        eng = 3 if n.startswith("RVac") else 1 if n.startswith("Raptor") else 0
        for k in range(len(names)):
            q = t[mi == k]
            if not len(q): continue
            p, s = paint_of(names[k])
            if n.startswith("Felt"): p, s = "felt", 0.30
            if "Airfoil" in n and n.startswith("Fore") and p == "steel":
                p = "bright"
                if lod:              # no single tiles here: paint the side they are on
                    under = nr[q].mean(axis=1)[:, 1] < 0.0
                    if under.any():
                        u, inv = np.unique(q[under], return_inverse=True)
                        bags[lod].add(("tile", j, 0), *weld(place(v[u]), turn(nr[u]), np.full((len(u), 3), 0.046), inv.reshape(-1, 3)))
                    q = q[~under]
                    if not len(q): continue
            if eng:
                mn = clean(names[k])
                p, s = ("bell", 1.0) if ("lining" in mn or "Rolled" in mn or "Satin" in mn) else ("dark", 2.0) if "Carbon" in mn else ("pipe", 1.2)
                if "lining" in mn: s = 1.7
            jj = 5 if eng == 1 else 4 if "deployment door" in n else j
            u, inv = np.unique(q, return_inverse=True)
            c = np.repeat(np.array(cols[k])[None] * s, len(u), 0)
            if p == "steel": c = np.repeat(np.array([[0.605, 0.625, 0.645]]), len(u), 0) * (1 if "Fore" not in n else 1.0)
            a = weld(place(v[u]), turn(nr[u]), c, inv.reshape(-1, 3))
            bags[lod].add((p, jj, eng if p == "bell" else 0), *a)
        bpy.data.meshes.remove(m)
print("@@ tiles", count, "odd ones", odd, round(time.time() - T0, 1), "s")

# The shield of the two simpler models: the backing, moved out to where the tiles are. The shader draws the hexagons.
for lod, ratio in ((1, 0.14), (2, 0.020)):
    for o in objs:
        n = clean(o.name)
        if not n.startswith("Felt"): continue
        m = decimated(o, ratio, 60); v, nr, t, mi = mesh_arrays(m); mw = np.array(o.matrix_world)
        v = v @ mw[:3, :3].T + mw[:3, 3]
        r = np.hypot(v[:, 0], v[:, 1]); out = np.where(r > 0.05, 1 + 0.035 / np.maximum(r, 0.05), 1)
        v[:, 0] *= out; v[:, 1] *= out
        bags[lod].add(("shield", -1, 0), *weld(place(v), turn(nr), np.full((len(v), 3), 0.046), t))
        bpy.data.meshes.remove(m)

lods = [b.joined() for b in bags]
for i, l in enumerate(lods):
    print("@@ lod", i, sum(len(p[3]) for p in l.values()), "triangles", {k: len(p[3]) for k, p in l.items()})
shades = [pack.bake(l, 0.42 if i == 0 else 0.5, 32, (0.0, 0.18, 0.45)[i]) for i, l in enumerate(lods)]
pack.write(OUT, joints, lods, shades, (0.9, 2.6, 5.3, 8.0, 10.2))
print("@@ done in", round(time.time() - T0, 1), "s")
