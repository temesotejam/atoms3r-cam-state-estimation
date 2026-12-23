"""Independent planar delayed-clone reference (NumPy, synthetic noiseless measurements)."""
import numpy as np

def run(initial_yaw_variance):
    dt = .005
    p = np.diag([initial_yaw_variance, .02])
    x = np.zeros(2)
    f2 = np.array([[1., -dt], [0., 1.]])
    q = np.array([[1e-5*dt+1e-7*dt**3/3, -1e-7*dt**2/2], [-1e-7*dt**2/2, 1e-7*dt]])
    ref = pending = None
    counts = dict(seed=0, accepted=0, skipped=0, invalidated=0)
    min_eigen = 1.
    for k in range(1, 6012):
        n = len(x)
        f = np.eye(n); f[:2, :2] = f2
        p = f @ p @ f.T; p[:2, :2] += q
        x[0] += (.33-x[1])*dt
        if k % 20 == 0:
            assert pending is None
            frame = k//20
            idx = [*range(n), 0]
            p = p[np.ix_(idx, idx)]; x = x[idx]
            pending = (frame, k+(11 if frame % 17 == 0 else 2), ref)
        if pending and k == pending[1]:
            frame, _, old = pending; pending = None
            if frame % 17 == 0:
                x = x[:2]; p = p[:2, :2]; ref = None
                counts['invalidated'] += 1
            elif old is None:
                ref = frame; counts['seed'] += 1
            else:
                if frame % 11 != 0:
                    h = np.array([0., 0., 50., -50.])
                    z = 50*((x[3]-x[2])-.3*(frame-old)*.1)
                    u = p @ h; gain = u/(1+h @ u)
                    x += gain*z
                    a = np.eye(4)-np.outer(gain,h)
                    p = a @ p @ a.T+np.outer(gain,gain)
                    counts['accepted'] += 1
                else:
                    counts['skipped'] += 1
                x = x[[0,1,3]]; p = p[np.ix_([0,1,3],[0,1,3])]; ref = frame
        min_eigen = min(min_eigen, np.linalg.eigvalsh(p).min())
    assert pending is None and min_eigen > -1e-12
    return counts, x, p, min_eigen

if __name__ == '__main__':
    counts, x, p, e = run(.02)
    counts2, x2, p2, _ = run(.22)
    assert counts == counts2 and sum(counts.values()) == 300
    assert np.max(np.abs(x-x2)) < 1e-10
    gauge = np.array([1.,0.,1.])
    gauge_error = np.max(np.abs(p2-p-.2*np.outer(gauge,gauge)))
    assert gauge_error < 1e-10
    truth = .3*6011*.005
    print('counts', counts, 'bias_error_rad_s', abs(x[1]-.03), 'yaw_error_deg', np.degrees(x[0]-truth), 'imu_only_deg', np.degrees(.03*6011*.005), 'min_eigen',e,'gauge_error',gauge_error)
