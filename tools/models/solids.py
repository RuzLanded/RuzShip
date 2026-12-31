# Super Heavy, the launch tower with its arms, from the solids of "As solid as the proof" by Tangle Discovery
# (https://github.com/tangle-discovery/as-solid-as-the-proof, MIT or Apache 2.0: used here under MIT).
#
#   blender -b -P solids.py -- lod <superheavy|tower> <0|1|2> <folder with the .npz/.json> lodN.npz
#   blender -b -P solids.py -- write <superheavy|tower> lod0.npz lod1.npz lod2.npz out.bin
#
# Every kind of piece is thinned out once and then copied to all its places. Pieces that are hidden or too small to be
# seen from the distance of a level are left out. Metres, z up, the rocket's axis at x = y = 0, the tower at +x
# -> the frame of the game: y up, one grid fin towards +z, the tower at -z.
import bpy, sys, os, math, time, re, json
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pack
from pack import Bag, unit, weld, mesh_arrays

A = sys.argv[sys.argv.index("--") + 1:]
STEP, WHAT = A[0], A[1]
T0 = time.time()

# paint of the game, colour
MAT = {"skin": ("booster", (.55, .54, .52)), "tint": ("booster", (.52, .49, .44)), "steel": ("bright", (.50, .49, .47)), "machined": ("bright", (.58, .57, .56)), "plate": ("bright", (.55, .54, .52)),
       "galv": ("bright", (.44, .45, .45)), "weld": ("pipe", (.33, .29, .24)), "cast": ("pipe", (.20, .19, .18)), "forged": ("pipe", (.17, .16, .15)), "wire": ("bright", (.40, .39, .38)), "braid": ("pipe", (.34, .33, .32)),
       "copper": ("pipe", (.50, .27, .16)), "brass": ("pipe", (.48, .37, .18)), "bell": ("bell", (.150, .160, .195)), "bell_hot": ("bell", (.20, .175, .16)), "paint_black": ("dark", (.034, .035, .038)), "rubber": ("dark", (.024, .024, .024)),
       "cable": ("dark", (.024, .024, .026)), "plastic": ("dark", (.09, .09, .092)), "glass": ("dark", (.03, .04, .045)), "paint_white": ("deck", (.60, .59, .565)), "paint_grey": ("deck", (.24, .25, .26)), "paint_tower": ("deck", (.115, .122, .132)),
       "insul": ("deck", (.62, .60, .55)), "felt": ("deck", (.40, .37, .32)), "rust": ("deck", (.22, .105, .050)), "red": ("deck", (.46, .040, .030)), "yellow": ("deck", (.60, .39, .040)), "concrete": ("concrete", (.34, .315, .28)),
       "concrete_clad": ("concrete", (.40, .345, .275)), "lamp": ("lamp", (1.0, .92, .80))}


def records(folder, module):
    z = np.load(os.path.join(folder, module + ".npz"), allow_pickle=False); j = json.load(open(os.path.join(folder, module + ".json"), encoding="utf-8"))
    for i, q in enumerate(j):
        v, f, a = z["%dv" % i].astype(np.float64), z["%df" % i].astype(np.int64), z["%da" % i].astype(np.float64)
        if len(v) and len(a): yield q["name"], q["mat"], v, f, a


def boxed(v, tol=0.07):
    """The box round a piece, if the piece really is box shaped (beams, plates, gratings, thin pipes)."""
    lo, hi = v.min(0), v.max(0); d = np.linalg.norm(hi - lo)
    c = np.array([(lo[0] if i & 1 else hi[0], lo[1] if i & 2 else hi[1], lo[2] if i & 4 else hi[2]) for i in range(8)])
    far = max(np.sqrt(((v - k) ** 2).sum(1).min()) for k in c)
    if far > tol * d + 0.012: return None
    P, N, T = [], [], []
    for ax in range(3):
        for s in (0, 1):
            u, w = (ax + 1) % 3, (ax + 2) % 3; q = np.zeros((4, 3)); q[:, ax] = hi[ax] if s else lo[ax]
            q[:, u] = [lo[u], hi[u], hi[u], lo[u]]; q[:, w] = [lo[w], lo[w], hi[w], hi[w]]
            n = np.zeros(3); n[ax] = 1 if s else -1; o = len(P) * 4
            P.append(q); N.append(np.repeat(n[None], 4, 0)); T += [(o, o + 1, o + 2), (o, o + 2, o + 3)] if s else [(o, o + 2, o + 1), (o, o + 3, o + 2)]
    return np.concatenate(P), np.concatenate(N), np.array(T, np.int64)


def fewer(v, t, want, angle):
    u, inv = np.unique(np.round(v / 0.0005).astype(np.int64), axis=0, return_inverse=True); inv = inv.reshape(-1)
    first = np.zeros(len(u), np.int64); first[inv] = np.arange(len(v)); t = inv[t]
    t = t[(t[:, 0] != t[:, 1]) & (t[:, 1] != t[:, 2]) & (t[:, 0] != t[:, 2])]
    if not len(t): return None
    m = bpy.data.meshes.new("f"); p = v[first]
    m.vertices.add(len(p)); m.vertices.foreach_set("co", p.astype(np.float32).ravel())
    m.loops.add(len(t) * 3); m.loops.foreach_set("vertex_index", t.astype(np.int32).ravel())
    m.polygons.add(len(t)); m.polygons.foreach_set("loop_start", np.arange(0, len(t) * 3, 3, dtype=np.int32))
    m.update(calc_edges=True); m.validate()
    if want < len(t):
        o = bpy.data.objects.new("f", m); bpy.context.scene.collection.objects.link(o)
        d = o.modifiers.new("d", "DECIMATE"); d.ratio = max(want / len(t), 0.002)
        dg = bpy.context.evaluated_depsgraph_get(); r = bpy.data.meshes.new_from_object(o.evaluated_get(dg), depsgraph=dg)
        bpy.data.objects.remove(o); bpy.data.meshes.remove(m); m = r
    if not len(m.polygons): bpy.data.meshes.remove(m); return None
    m.polygons.foreach_set("use_smooth", np.ones(len(m.polygons), bool)); m.set_sharp_from_angle(angle=math.radians(angle)); m.update()
    a, n, q, _ = mesh_arrays(m); bpy.data.meshes.remove(m)
    return a, n, q


def place_all(bag, key, colour, piece, mats, frame, seed, vary=0.07):
    """All copies of one piece at once."""
    v, n, t = piece; k = len(mats); R = mats[:, :3, :3]
    V = np.einsum("nij,kj->nki", R, v) + mats[:, None, :3, 3]
    try: I = np.linalg.inv(R).transpose(0, 2, 1)
    except np.linalg.LinAlgError: I = R
    N = np.einsum("nij,kj->nki", I, n); T = np.repeat(t[None], k, 0)
    mirrored = np.linalg.det(R) < 0; T[mirrored] = T[mirrored][:, :, ::-1]
    N = unit(N)
    T = T + (np.arange(k) * len(v))[:, None, None]
    tone = 1 + vary * (np.random.default_rng(seed).random(k) * 2 - 1)
    C = np.asarray(colour)[None, None, :] * tone[:, None, None] * np.ones((k, len(v), 1))
    place, turn = frame
    bag.add(key, place(V.reshape(-1, 3)), turn(N.reshape(-1, 3)), C.reshape(-1, 3), T.reshape(-1, 3))


def extents(v, a):
    lo, hi = v.min(0), v.max(0); c = np.array([(x, y, z, 1) for x in (lo[0], hi[0]) for y in (lo[1], hi[1]) for z in (lo[2], hi[2])])
    w = np.einsum("nij,kj->nki", a, c)[..., :3]
    size = np.linalg.norm((hi - lo)[None] * np.linalg.norm(a[:, :3, :3], axis=1), axis=1)
    return w.min(1), w.max(1), size


# ---------------------------------------------------------------- Super Heavy
SR, SY = 1.07 / 4.5, 17.0 / 72.0
ROCKET = (lambda v: np.stack([-v[:, 1] * SR, v[:, 2] * SY, -v[:, 0] * SR], 1), lambda n: unit(np.stack([-n[:, 1] / SR, n[:, 2] / SY, -n[:, 0] / SR], 1)))
HIDDEN = re.compile(r"bottle|strap liner|manifold|cable loom|avionics|tray stand|box cable|chine rib|rib edge|half-bay|longeron|hull rail|side stringer|cross bar|nose inner|foot weld|splice plate with bolts|"
                    r"stringer|inside|ring frame|frame splice|spot weld|frame clip|motor|gear|tie rod|heat tint beside|inner fitting|serial plate|ring weld back|grease|cable bracket|label|hull ring sheet$|bolts$|rivet|screw|gasket")


def superheavy(folder, lod):
    bag = Bag(); least = (0.12, 0.50, 1.60)[lod]
    for module in ("booster_hull", "booster_ext", "booster_engines", "gridfins", "hotstage"):
        for i, (name, mat, v, f, a) in enumerate(records(folder, module)):
            if HIDDEN.search(name) and not (module == "hotstage" and "bolts" not in name): continue
            lo, hi, size = extents(v, a); c = (lo + hi) / 2; r = np.hypot(c[:, 0], c[:, 1]); engine = module == "booster_engines"
            far = np.maximum(np.maximum(abs(lo[:, 0]), abs(hi[:, 0])), np.maximum(abs(lo[:, 1]), abs(hi[:, 1])))
            small = {"booster_engines": (0.22, 0.60, 1.5), "gridfins": (0.12, 0.44, 1.70)}.get(module, (least,) * 3)[lod]
            ok = size >= small; paint, col = MAT.get(mat, ("dark", (.05,) * 3)); joint = np.full(len(a), -1); eng = np.zeros(len(a), int)
            if engine:
                ok &= lo[:, 2] < 4.35
                ringed = size > 3.0                                   # a ring line round all of them
                joint = np.where((r < 3.0) & ~ringed, 5, -1); eng = np.where(r < 1.35, 1, np.where(r < 3.0, 2, 3))
                if mat not in ("bell", "bell_hot"): eng[:] = 0
            elif module == "gridfins":
                if lod < 2: ok &= far > 4.50
                ang = np.degrees(np.arctan2(c[:, 1], c[:, 0])) % 360; which = np.where(abs(ang - 270) < 40, 0, np.where(abs(ang - 180) < 40, 1, 2)); joint = np.where(far > 4.95, which, -1)
            elif module == "booster_hull": ok &= (far > 4.40) | (r > 3.0)
            if not ok.any(): continue
            big = float(size[ok].max()); bell = mat in ("bell", "bell_hot") and engine
            if module == "booster_hull" and mat in ("skin", "steel", "paint_black") and big > 8:       # the inside of the skin is never seen
                w = v @ a[0][:3, :3].T + a[0][:3, 3]; q = w[f]; nn = np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]); m = q.mean(1); f = f[(nn[:, 0] * m[:, 0] + nn[:, 1] * m[:, 1]) > -0.2 * np.linalg.norm(nn, axis=1) * 4.5]
                want = (1900, 420, 130)[lod]
            elif name == "ring weld bead": want = (512, 0, 0)[lod]
            elif bell: want = (760, 110, 44)[lod] if big > 1.9 else (300, 60, 0)[lod]
            elif engine: want = (16 + 95 * big, 12 + 22 * big, 12 + 6 * big)[lod]
            else: want = (20 + 120 * big, 12 + 26 * big, 12 + 7 * big)[lod]
            if not want: continue
            thin = np.sort((v.max(0) - v.min(0)) * np.linalg.norm(a[0][:3, :3], axis=0))[1] < 0.05
            p = boxed(v) if (lod or thin) and len(f) > 12 and not bell else None
            if p is None: p = fewer(v, f, int(want), 32 if lod == 0 else 48)
            if p is None: continue
            if module == "gridfins" and mat in ("paint_black", "cast", "forged"): paint, col = "fin", {"paint_black": (.060, .061, .065), "cast": (.17, .165, .16), "forged": (.12, .115, .11)}[mat]
            for jo, en in sorted(set(zip(joint[ok].tolist(), eng[ok].tolist()))):
                k = ok & (joint == jo) & (eng == en); place_all(bag, (paint, jo, en), col, p, a[k], ROCKET, i * 7 + jo + 3)
    # The rolled rings: a turned skin with the colours of the welds in it.
    seg = (144, 72, 36)[lod]; rng = np.random.default_rng(4); B, RING = 4.77, 1.834
    prof = []
    for k in range(1, 32):
        z = B + k * RING; tone = 1 + 0.05 * (rng.random() * 2 - 1); base = np.array((.55, .54, .52)) * tone
        mark = [(0.0, .62), (0.03, .80), (0.10, .93), (0.24, 1.0), (RING - 0.24, 1.0), (RING - 0.10, .93), (RING - 0.03, .80), (RING, .62)] if lod == 0 else [(0.0, .74), (0.12, 1.0), (RING - 0.12, 1.0), (RING, .74)] if lod == 1 else [(0.0, .95), (RING, .95)]
        prof.append([(z + d, base * np.array([1, 1 - (1 - s) * 0.12, 1 - (1 - s) * 0.34]) * (0.35 + 0.65 * s)) for d, s in mark])
    an = np.arange(seg + 1) / seg * 2 * math.pi; ring = np.stack([np.cos(an), np.sin(an)], 1)
    for p in prof:
        V = np.concatenate([np.concatenate([ring * 4.5, np.full((seg + 1, 1), z)], 1) for z, _ in p]); N = np.concatenate([np.concatenate([ring, np.zeros((seg + 1, 1))], 1)] * len(p)); C = np.concatenate([np.repeat(c[None], seg + 1, 0) for _, c in p])
        T = [t for i in range(len(p) - 1) for s in range(seg) for t in ((i * (seg + 1) + s, i * (seg + 1) + s + 1, (i + 1) * (seg + 1) + s + 1), (i * (seg + 1) + s, (i + 1) * (seg + 1) + s + 1, (i + 1) * (seg + 1) + s))]
        bag.add(("booster", -1, 0), ROCKET[0](V), ROCKET[1](N), C, np.array(T))
    # Closed towards the engines; and a plate for the fins far away.
    V = np.concatenate([np.concatenate([ring * 4.42, np.full((seg + 1, 1), 4.40)], 1), [[0, 0, 4.40]]]); N = np.repeat([[0, 0, -1.0]], len(V), 0)
    bag.add(("dark", -1, 0), ROCKET[0](V), ROCKET[1](N), np.full((len(V), 3), .07), np.array([(s + 1, s, seg + 1) for s in range(seg)]))
    if lod == 2:
        for jo, (dx, dy) in enumerate(((0, -1), (-1, 0), (0, 1))):
            c = np.array([dx, dy, 0.0]) * 6.9; e = np.array([1.75, 1.95, 0.16]) if dy else np.array([1.95, 1.75, 0.16])
            b = boxed(np.array([c + e * np.array(s) + [0, 0, 65.09] for s in ((1, 1, 1), (1, 1, -1), (1, -1, 1), (1, -1, -1), (-1, 1, 1), (-1, 1, -1), (-1, -1, 1), (-1, -1, -1))]))
            place_all(bag, ("fin", jo, 0), (.05, .05, .055), b, np.eye(4)[None], ROCKET, 1)
    y = 65.09 * SY
    return bag.joined(), [((0, y, 0), (1, 0, 0)), ((0, y, 0), (0, 0, 1)), ((0, y, 0), (-1, 0, 0))], 0.45


# ---------------------------------------------------------------- the tower
TH, TV, TZ, GROUND = 1.6 / 6.0, 37.5 / 146.03, -7.0, -2.84
TOWER = (lambda v: np.stack([-v[:, 1] * TH, GROUND + (v[:, 2] + 14.43) * TV, TZ - (v[:, 0] - 27.0) * TH], 1), lambda n: unit(np.stack([-n[:, 1] / TH, n[:, 2] / TV, -n[:, 0] / TH], 1)))
SKIP = re.compile(r"bolts|gusset nut|rivet|screw$|butt weld|splice weld|end weld|clamp bar|oil pipe$|clevis|cable tie|lamp cable|pipe clip|gauge|label|wind sheet|hose end|chain link|hose guard|main joint|lamp guard|arm swing cylinder|lower swing cylinder|^hoist rope$|conduit")
CARRIAGE = re.compile(r"^carriage|^roller|^guide roller|^gangway|^oil tank|^pump and motor|^oil pressure|^bottle|^cable ladder|^sheave block|^rope sheave|^foot stop|^plan bracing|^girder stiffener|^cable down the carriage|^cable on the carriage|^pipe up the carriage|^ladder|^cylinder trunnion|^cable chain|^hose bulkhead$")


def tower(folder, lod):
    bag = Bag(); least = (0.40, 1.30, 3.20)[lod]
    for module in ("tower", "arms"):
        for i, (name, mat, v, f, a) in enumerate(records(folder, module)):
            if SKIP.search(name): continue
            lo, hi, size = extents(v, a); c = (lo + hi) / 2; ok = size >= least; joint = np.full(len(a), -1)
            _, col = MAT.get(mat, ("deck", (.1,) * 3)); paint = "concrete" if mat.startswith("concrete") else "lamp" if mat == "lamp" else "tower"
            if mat == "galv": col = (.36, .37, .375)
            if module == "arms":
                ship = c[:, 2] < 82; ride = bool(CARRIAGE.search(name)) | (lo[:, 0] > 18.55)
                fixed = ship & (("tower bracket" in name) | ("bracket foot" in name) | ("side bracket" in name) | ("bracket knee" in name) | ("post bearing" in name) | ("cylinder lug" in name) | ("hose bulkhead" in name))
                joint = np.where(ship, np.where(fixed, -1, 3), np.where(ride, 0, np.where(c[:, 1] > 0, 1, 2)))
                if "hose loop" in name: ok[:] = False
                ok &= ~(ship & fixed)                                       # the game holds this arm in its own way
                paint = "arm" if paint == "tower" else paint
                if mat == "paint_black": col = (.052, .054, .058)
            elif name.startswith("hoist rope, 3 m"): ok &= c[:, 0] > 21              # the ones down to the carriage move: the game draws them
            if name in ("camera mast", "wind sensor") and lod: continue
            if not ok.any(): continue
            big = float(size[ok].max())
            want = (12 + 26 * min(big, 6), 12 + 7 * min(big, 6), 12)[lod]
            dims = np.sort((v.max(0) - v.min(0)) * np.linalg.norm(a[0][:3, :3], axis=0))
            p = boxed(v, 0.09) if (lod or dims[1] < 0.13 or "grating" in name or "tread" in name or "H section" in name) and len(f) > 12 else None
            if p is None: p = fewer(v, f, int(want), 34 if lod == 0 else 48)
            if p is None: continue
            for jo in sorted(set(joint[ok].tolist())):
                k = ok & (joint == jo); place_all(bag, (paint, jo, 0), col, p, a[k], TOWER, i * 5 + jo + 2, 0.06)
    P = lambda x, y, z: tuple(TOWER[0](np.array([[x, y, z]], float))[0])
    return bag.joined(), [((0, 0, 0), (0, 1, 0)), (P(19.5, 5.4, 112.4), (0, 1, 0)), (P(19.5, -5.4, 112.4), (0, 1, 0)), (P(*QD_HINGE), (0, 1, 0))], 0.55


QD_HINGE = (19.5, 3.2, 75.0)

if STEP == "lod":
    l, joints, reach = (superheavy if WHAT == "superheavy" else tower)(A[3], int(A[2]))
    print("@@", WHAT, "lod", A[2], sum(len(p[3]) for p in l.values()), "triangles", {k: len(p[3]) for k, p in l.items()}, round(time.time() - T0, 1), "s")
    l = {k: list(weld(*p)) for k, p in l.items()}
    pack.keep(A[4], l, pack.bake(l, reach, 24, (0.0, 0.18, 0.45)[int(A[2])]))
    json.dump(joints, open(A[4] + ".json", "w"))
else:
    got = [pack.fetch(p) for p in A[2:5]]; joints = [(tuple(o), tuple(a)) for o, a in json.load(open(A[2] + ".json"))]
    pack.write(A[5], joints, [g[0] for g in got], [g[1] for g in got], (1.13, 4.5, 8.5, 12.5, 14.6) if WHAT == "superheavy" else (1.5, 5.5, 9.5, 13.5, 17.5, 21.5, 25.5, 29.5, 33.0))
print("@@", STEP, "done in", round(time.time() - T0, 1), "s")
