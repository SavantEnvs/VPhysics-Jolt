#!/usr/bin/env python3
"""Writes the committed seeds (mayhem/<target>/testsuite/*). Run from the repo root; the outputs are
committed, so neither build.sh nor test.sh runs this. The .phy seeds are hand-assembled IVP compact
surfaces in the layout vjolt_collide.cpp (ivp_compat) reads: phyheader_t, then per solid an int size,
collideheader_t 'VPHY', compactsurfaceheader_t, compactsurface_t 'IVPS', ledges, triangles, points and
a ledge tree, then the KeyValues text tail."""
import os
import struct


def makeid(s):
    return struct.unpack('<i', s.encode())[0]


def ledge(points, tris, ledge_off, client=0):
    """compactledge_t + triangles + points, positioned at ledge_off inside the surface."""
    n = len(tris)
    tri_bytes = b''
    for i, (a, b, c) in enumerate(tris):
        edges = b''.join(struct.pack('<I', idx & 0xFFFF) for idx in (a, b, c))
        tri_bytes += struct.pack('<I', i & 0xFFF) + edges
    pts = b''.join(struct.pack('<4f', x, y, z, 0.0) for (x, y, z) in points)
    point_off = 16 + len(tri_bytes)
    size = 16 + len(tri_bytes) + len(pts)
    flags = (0 << 0) | (1 << 2) | ((size // 16) << 8)
    head = struct.pack('<iiIhh', point_off, client, flags, n, 0)
    return head + tri_bytes + pts


def surface(ledges_data):
    """compactsurface_t followed by the ledges and a ledge tree over them."""
    body = b''
    ledge_offs = []
    off = 48
    for pts, tris in ledges_data:
        ledge_offs.append(off)
        blob = ledge(pts, tris, off)
        body += blob
        off += len(blob)
    tree_off = off
    nodes = b''
    if len(ledge_offs) == 1:
        nodes = struct.pack('<ii4f3BB', 0, ledge_offs[0] - tree_off, 0, 0, 0, 1, 0, 0, 0, 0)
    else:  # root with left child (next node) and right child (node after it), both terminal
        root = tree_off
        left = root + 28
        right = left + 28
        nodes += struct.pack('<ii4f3BB', right - root, 0, 0, 0, 0, 2, 0, 0, 0, 0)
        nodes += struct.pack('<ii4f3BB', 0, ledge_offs[0] - left, 0, 0, 0, 1, 0, 0, 0, 0)
        nodes += struct.pack('<ii4f3BB', 0, ledge_offs[1] - right, 0, 0, 0, 1, 0, 0, 0, 0)
    total = 48 + len(body) + len(nodes)
    hdr = struct.pack('<3f3ff', 0, 0, 0, 1, 1, 1, 1.0)
    hdr += struct.pack('<I', (total & 0xFFFFFF) << 8)
    hdr += struct.pack('<i3i', tree_off, 0, 0, makeid('IVPS'))
    return hdr + body + nodes


def solid(ledges_data):
    surf = surface(ledges_data)
    s = struct.pack('<ihh', makeid('VPHY'), 0x0100, 0)
    s += struct.pack('<i3fi', len(surf), 0, 0, 0, 0) + surf
    return struct.pack('<i', len(s)) + s


def phy(solids, kv):
    return struct.pack('<iiii', 16, 0, len(solids), 0) + b''.join(solids) + kv.encode()


TETRA = ([(0, 0, 0), (1, 0, 0), (0, 1, 0), (0, 0, 1)], [(0, 1, 2), (0, 1, 3), (0, 2, 3), (1, 2, 3)])
CUBE_PTS = [(x, y, z) for x in (2, 3) for y in (0, 1) for z in (0, 1)]
CUBE = (CUBE_PTS, [(0, 1, 2), (1, 3, 2), (4, 5, 6), (5, 7, 6), (0, 1, 4), (1, 5, 4),
                   (2, 3, 6), (3, 7, 6), (0, 2, 4), (2, 6, 4), (1, 3, 5), (3, 7, 5)])
KV_TETRA = ('solid {\n"index" "0"\n"name" "tetra"\n"mass" "25.000000"\n"surfaceprop" "metal"\n'
            '"damping" "0.000000"\n"rotdamping" "0.000000"\n"inertia" "1.000000"\n"volume" "100.0"\n}\n'
            'editparams {\n"rootname" ""\n"totalmass" "25.000000"\n}\n')

SEEDS = {
    'fuzz_vcollide': {
        'tetra.phy': phy([solid([TETRA])], KV_TETRA),
        'compound.phy': phy([solid([TETRA, CUBE])], KV_TETRA),
        'two_solids.phy': phy([solid([TETRA]), solid([CUBE])],
                              KV_TETRA + 'solid {\n"index" "1"\n"name" "cube"\n"mass" "5"\n}\n'),
    },
    'fuzz_keyparser': {
        'ragdoll.txt': KV_TETRA + 'solid {\n"index" "1"\n"name" "arm"\n"parent" "tetra"\n"mass" "3"\n}\n'
                       'ragdollconstraint {\n"parent" "0"\n"child" "1"\n"xmin" "-30"\n"xmax" "30"\n'
                       '"xfriction" "1"\n"ymin" "-10"\n"ymax" "10"\n"zmin" "0"\n"zmax" "45"\n}\n'
                       'collisionrules {\n"selfcollisions" "0"\n"collisionpair" "0,1"\n}\n'
                       'materialtable {\n"metal" "1"\n"wood" "2"\n}\n',
        'fluid.txt': 'fluid {\n"index" "0"\n"surfaceprop" "water"\n"damping" "0.1"\n"surfaceplane" "0 0 1 10"\n'
                     '"currentvelocity" "1 0 0"\n"contents" "32"\n}\n',
        'vehicle.txt': 'vehicle {\n"wheelsperaxle" "2"\n"body" {\n"massCenterOverride" "0 0 8"\n"addgravity" "0.33"\n}\n'
                       '"engine" {\n"horsepower" "200"\n"maxrpm" "4500"\n"maxspeed" "40"\n"gear" "1.5"\n"gear" "2.5"\n'
                       '"boost" {\n"force" "1.5"\n"duration" "1"\n}\n}\n'
                       '"steering" {\n"degreesSlow" "50"\n"degreesFast" "18"\n}\n'
                       '"axle" {\n"wheel" {\n"radius" "16"\n"mass" "100"\n"material" "jeeptire"\n}\n'
                       '"suspension" {\n"springConstant" "160"\n"springDamping" "0.6"\n}\n"torquefactor" "1.0"\n}\n}\n',
    },
    'fuzz_surfaceprops': {
        'surfaceproperties.txt': '"default"\n{\n"density" "2000"\n"elasticity" "0.25"\n"friction" "0.8"\n'
                                 '"dampening" "0.0"\n"stepleft" "Default.StepLeft"\n"stepright" "Default.StepRight"\n'
                                 '"bulletimpact" "Default.BulletImpact"\n"gamematerial" "C"\n}\n'
                                 '"metal"\n{\n"base" "default"\n"elasticity" "0.1"\n"friction" "0.4"\n"density" "2700"\n'
                                 '"thickness" "0.5"\n"audioreflectivity" "0.83"\n"gamematerial" "M"\n'
                                 '"impacthard" "Metal.ImpactHard"\n}\n'
                                 '"metal_box"\n{\n"base" "metal"\n"thickness" "0.1"\n"jumpfactor" "1.2"\n"maxspeedfactor" "0.9"\n}\n',
    },
}

def geometry(mode, pts):
    return bytes([mode, 3]) + b''.join(struct.pack('<3f', *p) for p in pts)


GEO_CUBE = [(x, y, z) for x in (-32, 32) for y in (-32, 32) for z in (-32, 32)]
SEEDS['fuzz_geometry'] = {
    'cube_convex.bin': geometry(0, GEO_CUBE),
    'two_convexes.bin': geometry(2, GEO_CUBE + [(x + 100, y, z) for (x, y, z) in GEO_CUBE]),
    'mesh.bin': geometry(1, [(-64, -64, 0), (64, -64, 0), (64, 64, 0), (-64, -64, 0), (64, 64, 0), (-64, 64, 0),
                             (-64, -64, 0), (0, 0, 64), (64, -64, 0)]),
}

if __name__ == '__main__':
    for target, files in SEEDS.items():
        d = os.path.join('mayhem', target, 'testsuite')
        os.makedirs(d, exist_ok=True)
        for name, data in files.items():
            with open(os.path.join(d, name), 'wb') as f:
                f.write(data if isinstance(data, bytes) else data.encode())
