"""Deterministic pinhole geometry experiment; no real camera or IMU data."""
import math

W, H, F, CX, CY = 160, 120, 145.0, 79.5, 59.5
POINTS = [(x, y) for y in (19.5, 44.5, 74.5, 99.5)
          for x in (19.5, 59.5, 99.5, 139.5)]


def project(p, deg, tx=0.0, depth=1.0):
    """Rotate coordinates about camera +Y, then translate +X in current frame.

    Pixels: +x right, +y down, +z forward; depth is reference Z in metres.
    deg describes current-from-previous coordinate rotation, NOT body rotation.
    """
    a = math.radians(deg)
    c, s = math.cos(a), math.sin(a)
    x, y = (p[0] - CX) / F, (p[1] - CY) / F
    z = c - s * x
    if z <= 0:
        raise ValueError('nonpositive projected depth')
    return (CX + F * (c*x + s + tx/depth) / z, CY + F*y/z)


def top_left(p):
    # Patch centre is top-left + (3.5, 3.5); ties round towards +infinity.
    return tuple(math.floor(v - 3.5 + 0.5) for v in p)


def fits(p, r):
    x, y = top_left(p)
    return r <= x <= W-8-r and r <= y <= H-8-r


def covered(truth, pred, r):
    # Existing sparseSad rejects boundary minima and incomplete windows.
    return fits(pred, r) and max(abs(a-b) for a, b in
                                zip(top_left(truth), top_left(pred))) < r


def report(name, truth_deg, pred_deg, tx=0.0, depth=1.0):
    pairs = [(project(p, truth_deg, tx, depth), project(p, pred_deg)) for p in POINTS]
    pairs = [(t, p) for t, p in pairs if fits(t, 0)]
    err = max(max(abs(a-b) for a, b in zip(t, p)) for t, p in pairs)
    n2 = sum(covered(t, p, 2) for t, p in pairs)
    n4 = sum(covered(t, p, 4) for t, p in pairs)
    # Nominal comparison budget: full r2 then full r4 on geometric misses.
    cost = 64 * (25*len(pairs) + 81*(len(pairs)-n2))
    print(f'{name:22} {len(pairs):2} {err:6.3f} {n2:2} {n4:2} {cost:6}')
    return n2, n4, err


def main():
    for p in POINTS:
        assert math.dist(project(p, 0), p) < 1e-10
        assert math.dist(project(project(p, 6), -6), p) < 1e-10
    assert project((CX, CY), 6)[0] > CX
    assert not covered((80.5, 60.5), (82.5, 60.5), 2)
    assert not covered((3.5, 3.5), (3.5, 3.5), 2)
    print('case                  visible maxLinf r2 r4 oracle_cost')
    assert report('no prediction', 6, 0)[:2] == (0, 0)
    assert report('exact rotation', 6, 6)[:2] == (12, 12)
    report('endpoint +5ms', 6, 6+180*0.005)
    report('common +5ms const', 6, 6)
    # Fixed-axis angular acceleration: interval integral error = alpha*T*delta.
    report('common +5ms accel', 6, 6+1000*(1/30)*0.005)
    for depth in (0.5, 1.0, 2.0):
        report(f'translation 10mm Z={depth}', 6, 6, 0.01, depth)
    for deg in (3, 6, 12):
        warp = max(max(abs((a-b)-d) for a,b,d in zip(project((p[0]+dx,p[1]+dy),deg),
                   project(p,deg),(dx,dy))) for p in POINTS
                   for dx in (-3.5,3.5) for dy in (-3.5,3.5))
        print(f'patch warp {deg:2} deg: {warp:.3f} px max L_inf')
    print('PASS: identity, inverse, sign, edge and complete-window checks')


if __name__ == '__main__':
    main()
