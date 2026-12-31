# Shared by the exporters: collects geometry in the frame of the game, bakes contact shadows, writes the file.
#
# File "VEH2": uint32 raw size, then raw DEFLATE of
#   uint32 joints; each: 3 float origin, 3 float axis
#   uint32 parts;  each: uint8 lod, uint8 paint, int8 joint, uint8 engines, uint8 band, 3 bytes 0, uint32 vertices, uint32 indices,
#                        3 float lowest corner, 3 float size, vertices * (3 uint16 place, 3 int8 normal, 4 uint8 colour + shade), indices * uint16
import bpy, struct, zlib, math
import numpy as np

PAINTS = ["steel", "shield", "tile", "felt", "trim", "bright", "dark", "bell", "pipe", "fin", "booster", "arm", "tower", "deck", "yellow", "concrete", "lamp"]


def srgb(c):
    c = np.clip(np.asarray(c, float), 0, 1)
    return np.power(c, 1 / 2.2)          # the shader undoes exactly this


class Bag:
    """Triangles of one kind: paint, joint, engines."""
    def __init__(self):
        self.parts = {}

    def add(self, key, v, n, c, t):
        if len(t):
            self.parts.setdefault(key, []).append((np.asarray(v, np.float64), np.asarray(n, np.float64), np.asarray(c, np.float64), np.asarray(t, np.int64)))

    def joined(self):
        out = {}
        for k, l in self.parts.items():
            off = 0; V = []; N = []; C = []; T = []
            for v, n, c, t in l:
                V.append(v); N.append(n); C.append(c); T.append(t + off); off += len(v)
            out[k] = [np.concatenate(V), np.concatenate(N), np.concatenate(C), np.concatenate(T)]
        return out


def unit(n):
    l = np.linalg.norm(n, axis=-1, keepdims=True)
    return n / np.maximum(l, 1e-12)


def weld(v, n, c, t, pd=4e-5, nd=0.03, cd=0.01):
    """The same corner only once."""
    key = np.concatenate([np.round(v / pd), np.round(n / nd), np.round(c / cd)], axis=1).astype(np.int64)
    _, first, inv = np.unique(key, axis=0, return_index=True, return_inverse=True)
    inv = inv.reshape(-1)
    t = inv[t]
    ok = (t[:, 0] != t[:, 1]) & (t[:, 1] != t[:, 2]) & (t[:, 0] != t[:, 2])
    return v[first], n[first], c[first], t[ok]


def mesh_arrays(m):
    """Corners of a Blender mesh: place, normal, triangle corners, material of each triangle."""
    m.calc_loop_triangles()
    nv, nl, nt = len(m.vertices), len(m.loops), len(m.loop_triangles)
    co = np.empty(nv * 3, np.float32); m.vertices.foreach_get("co", co)
    vi = np.empty(nl, np.int32); m.loops.foreach_get("vertex_index", vi)
    cn = np.empty(nl * 3, np.float32); m.corner_normals.foreach_get("vector", cn)
    lt = np.empty(nt * 3, np.int32); m.loop_triangles.foreach_get("loops", lt)
    mi = np.empty(nt, np.int32); m.loop_triangles.foreach_get("material_index", mi)
    return co.reshape(-1, 3)[vi].astype(np.float64), cn.reshape(-1, 3).astype(np.float64), lt.reshape(-1, 3).astype(np.int64), mi


def decimated(o, ratio, angle=35.0, planar=0.0):
    """The evaluated object as a new mesh with fewer triangles, smooth where it bends little."""
    dg = bpy.context.evaluated_depsgraph_get()
    m = bpy.data.meshes.new_from_object(o.evaluated_get(dg), depsgraph=dg)
    q = bpy.data.objects.new("tmp", m)
    bpy.context.scene.collection.objects.link(q)
    w = q.modifiers.new("w", "WELD"); w.merge_threshold = 0.0004
    if planar > 0:
        d = q.modifiers.new("p", "DECIMATE"); d.decimate_type = "DISSOLVE"; d.angle_limit = math.radians(planar); d.delimit = {"MATERIAL"}
    if ratio < 1:
        d = q.modifiers.new("d", "DECIMATE"); d.ratio = ratio; d.use_collapse_triangulate = True
    dg.update()
    r = bpy.data.meshes.new_from_object(q.evaluated_get(dg), depsgraph=dg)
    bpy.data.objects.remove(q); bpy.data.meshes.remove(m)
    if "sharp_face" in r.attributes:
        r.attributes.remove(r.attributes["sharp_face"])
    r.set_sharp_from_angle(angle=math.radians(angle))
    r.update()
    return r


def bake(parts, reach, samples=48, floor=0.0):
    """Contact shadows for all corners at once, by ray tracing. Returns {key: shade}."""
    keys = list(parts); V = []; N = []; T = []; off = 0; cut = []
    for k in keys:
        v, n, c, t = parts[k]
        V.append(v); N.append(n); T.append(t + off); cut.append((off, off + len(v))); off += len(v)
    V = np.concatenate(V); N = np.concatenate(N); T = np.concatenate(T)
    # Corners that look different but are at the same place stay separate: every one has its own normal.
    m = bpy.data.meshes.new("bake")
    m.vertices.add(len(V)); m.vertices.foreach_set("co", V.astype(np.float32).ravel())
    m.loops.add(len(T) * 3); m.loops.foreach_set("vertex_index", T.astype(np.int32).ravel())
    m.polygons.add(len(T)); m.polygons.foreach_set("loop_start", np.arange(0, len(T) * 3, 3, dtype=np.int32))
    m.polygons.foreach_set("use_smooth", np.ones(len(T), bool))
    m.update(calc_edges=True)
    m.normals_split_custom_set_from_vertices(N.astype(np.float32).tolist())
    a = m.color_attributes.new("ao", "FLOAT_COLOR", "POINT"); m.color_attributes.active_color = a
    mat = bpy.data.materials.new("bake"); m.materials.append(mat)
    o = bpy.data.objects.new("bake", m)
    sc = bpy.data.scenes.new("bake"); sc.collection.objects.link(o)
    sc.world = bpy.data.worlds.new("bake"); sc.world.light_settings.distance = reach
    sc.render.engine = "CYCLES"; sc.cycles.samples = samples; sc.cycles.device = "CPU"; sc.cycles.use_adaptive_sampling = False
    sc.render.bake.target = "VERTEX_COLORS"; sc.render.bake.margin = 0
    with bpy.context.temp_override(scene=sc, view_layer=sc.view_layers[0], object=o, active_object=o, selected_objects=[o], selected_editable_objects=[o]):
        sc.view_layers[0].objects.active = o; o.select_set(True)
        bpy.ops.object.bake(type="AO")
    r = np.empty(len(V) * 4, np.float32); m.color_attributes["ao"].data.foreach_get("color", r)
    ao = r.reshape(-1, 4)[:, 0]
    bpy.data.scenes.remove(sc); bpy.data.objects.remove(o); bpy.data.meshes.remove(m)
    print("@@ baked", len(V), "corners, mean", round(float(ao.mean()), 3))
    return {k: np.clip(floor + (1 - floor) * ao[a:b], 0, 1) for k, (a, b) in zip(keys, cut)}


def pieces(v, n, c, t, most=65000):
    """Split so that 16 bit indices do."""
    order = np.argsort(v[t].mean(axis=1)[:, 1], kind="stable")
    t = t[order]; at = 0
    while at < len(t):
        hi = min(len(t), at + 120000)
        while True:
            u, inv = np.unique(t[at:hi], return_inverse=True)
            if len(u) <= most: break
            hi = at + int((hi - at) * most / len(u) * 0.97)
        yield v[u], n[u], c[u], inv.reshape(-1, 3)
        at = hi


def nice_order(t, nv):
    """Triangles that share corners after each other: the graphics card works each corner out once."""
    # Tipsify would be better; the meshes come out of Blender in strips already, so keep them.
    return t


def write(path, joints, lods, shades, bands=()):
    """bands: heights at which what does not move is cut, so that every slice can have its own level of detail."""
    b = bytearray(struct.pack("<I", len(joints)))
    for o, a in joints: b += struct.pack("<6f", *o, *a)
    parts = bytearray(); count = 0; stat = {}
    for lod, bag in enumerate(lods):
        for key, (v, n, c, t) in bag.items():
            paint, joint, eng = key
            rgba = np.concatenate([np.round(srgb(c[:, :3]) * 255), np.round(shades[lod][key][:, None] * 255)], axis=1).clip(0, 255).astype(np.uint8)
            which = np.searchsorted(np.asarray(bands, float), v[t].mean(axis=1)[:, 1]) if joint < 0 and len(bands) else np.zeros(len(t), int)
            for band, pv, pn, pc, pt in ((b, *q) for b in np.unique(which) for q in pieces(v, n, rgba, t[which == b])):
                lo = pv.min(axis=0); size = np.maximum(pv.max(axis=0) - lo, 1e-6)
                q = np.round((pv - lo) / size * 65535).astype(np.uint16); m = np.round(unit(pn) * 127).astype(np.int8)
                rec = np.empty(len(pv), dtype=[("p", "<u2", 3), ("n", "i1", 3), ("c", "u1", 4)])
                rec["p"] = q; rec["n"] = m; rec["c"] = pc
                parts += struct.pack("<BBbBBxxxII6f", lod, PAINTS.index(paint), joint, eng, int(band), len(pv), len(pt) * 3, *lo, *size)
                parts += rec["p"].tobytes() + rec["n"].tobytes() + rec["c"].tobytes() + pt.astype(np.uint16).tobytes()
                count += 1; e = stat.setdefault(lod, [0, 0]); e[0] += len(pt); e[1] += len(pv)
    b += struct.pack("<I", count) + parts
    z = zlib.compressobj(9, zlib.DEFLATED, -15); d = z.compress(bytes(b)) + z.flush()
    open(path, "wb").write(b"VEH2" + struct.pack("<I", len(b)) + d)
    print("@@ wrote", path, "raw", len(b), "packed", len(d), "pieces", count, "lods (triangles, corners)", stat)


def keep(path, parts, shade):
    d = {"names": np.array([repr(k) for k in parts])}
    for i, k in enumerate(parts):
        v, n, c, t = parts[k]; d.update({"v%d" % i: v, "n%d" % i: n, "c%d" % i: c, "t%d" % i: t, "s%d" % i: shade[k]})
    np.savez(path, **d)


def fetch(path):
    import ast
    z = np.load(path); parts = {}; shade = {}
    for i, k in enumerate(z["names"]):
        k = ast.literal_eval(str(k)); parts[k] = [z["%s%d" % (q, i)] for q in "vnct"]; shade[k] = z["s%d" % i]
    return parts, shade
