import sys, struct, zlib
import numpy as np
P = ["steel", "shield", "tile", "felt", "trim", "bright", "dark", "bell", "pipe", "fin", "booster", "arm", "tower", "deck", "yellow", "concrete", "lamp"]
d = open(sys.argv[1], "rb").read(); r = zlib.decompress(d[8:], -15); want = eval(sys.argv[2]) if len(sys.argv) > 2 else None
o = 0; n, = struct.unpack_from("<I", r, o); o += 4
for i in range(n): print("joint", i, [round(x, 3) for x in struct.unpack_from("<6f", r, o)]); o += 24
c, = struct.unpack_from("<I", r, o); o += 4
for i in range(c):
    lod, paint, joint, eng, band, nv, ni, *b = struct.unpack_from("<BBbBBxxxII6f", r, o); o += 40
    q = np.frombuffer(r, np.uint16, nv * 3, o).reshape(-1, 3) / 65535 * np.array(b[3:]) + np.array(b[:3]); col = np.frombuffer(r, np.uint8, nv * 4, o + 9 * nv).reshape(-1, 4)
    o += 13 * nv + 2 * ni
    if want is None or want(lod, P[paint], joint, band):
        rr = np.hypot(q[:, 0], q[:, 2]); print(lod, P[paint], "j", joint, "e", eng, "b", band, "tri", ni // 3, "y %.2f..%.2f" % (q[:, 1].min(), q[:, 1].max()), "x %.2f..%.2f" % (q[:, 0].min(), q[:, 0].max()), "z %.2f..%.2f" % (q[:, 2].min(), q[:, 2].max()), "r %.3f..%.3f" % (rr.min(), rr.max()), "colour", np.round((col[:, :3].mean(0) / 255) ** 2.2, 3).tolist(), "shade %.2f" % (col[:, 3].mean() / 255))