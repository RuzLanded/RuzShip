# Extracts the "Pad 2" pad groups of the CC BY 4.0 model into the simulator's frame.
# Usage: python convert_pad2.py Ship42-Pad2-refined.glb pad2.bin
# Output: "PAD2", uint32 triangles, then per triangle 9 float positions, 9 float normals, 4 bytes RGBA.
import sys, json, struct
f = open(sys.argv[1], 'rb').read()
n = struct.unpack('<I', f[12:16])[0]
j = json.loads(f[20:20+n]); B = 20+n+8
S, CX, CZ, GROUND = 0.238, -23.0, 22.0, -2.84      # metres -> units, pad centre, ground height
KEEP = ('battered trench', 'chamfered launch deck', 'expansion seams', 'exterior utility', 'flared armored',
        'lined twin exits', 'radial hold-down', 'trench edge caps')
FMT = {5121: ('B', 1), 5123: ('H', 2), 5125: ('I', 4), 5126: ('f', 4)}
NC = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4}
def read(i):
    a = j['accessors'][i]; v = j['bufferViews'][a['bufferView']]; c, s = FMT[a['componentType']]; k = NC[a['type']]
    st = v.get('byteStride', s*k); o = B + v.get('byteOffset', 0) + a.get('byteOffset', 0)
    return [struct.unpack_from('<%d%s' % (k, c), f, o + st*q) for q in range(a['count'])]
def quat(q, p):
    x, y, z, w = q; tx = 2*(y*p[2]-z*p[1]); ty = 2*(z*p[0]-x*p[2]); tz = 2*(x*p[1]-y*p[0])
    return (p[0]+w*tx+y*tz-z*ty, p[1]+w*ty+z*tx-x*tz, p[2]+w*tz+x*ty-y*tx)
srgb = lambda c: max(0, min(255, round(255*(12.92*c if c <= .0031308 else 1.055*c**(1/2.4)-.055))))
out = []
for r in j['scenes'][0]['nodes']:
    N = j['nodes'][r]
    if 'Pad 2' not in N.get('name', '') or not any(k in N['name'] for k in KEEP): continue
    assert 'matrix' not in N and not N.get('children'), N['name']
    T, Q, L = N.get('translation', [0]*3), N.get('rotation', [0, 0, 0, 1]), N.get('scale', [1]*3)
    for p in j['meshes'][N['mesh']]['primitives']:
        P, M, I = read(p['attributes']['POSITION']), read(p['attributes']['NORMAL']), [q[0] for q in read(p['indices'])]
        m = j['materials'][p['material']]; c = m.get('pbrMetallicRoughness', {}).get('baseColorFactor', [1]*4)
        print(N['name'].encode('ascii', 'replace').decode(), '|', m['name'], len(I)//3, 'COLOR_0' in p['attributes'])
        def pos(v):
            q = quat(Q, [v[k]*L[k] for k in range(3)])
            return ((q[0]+T[0]-CX)*S, (q[1]+T[1])*S + GROUND, (q[2]+T[2]-CZ)*S)
        W = [pos(v) for v in P]; NN = [quat(Q, [v[k]/L[k] for k in range(3)]) for v in M]
        for t in range(0, len(I), 3):
            ids = I[t:t+3]
            out.append(struct.pack('<18f4B', *[x for i in ids for x in W[i]], *[x for i in ids for x in NN[i]], *[srgb(x) for x in c[:3]], 255))
open(sys.argv[2], 'wb').write(b'PAD2' + struct.pack('<I', len(out)) + b''.join(out))
print(len(out), 'triangles')
