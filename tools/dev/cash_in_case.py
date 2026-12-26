"""The Money in the Bank briefcase of the 2K25 cash-in scene (docs/univers.md, section 57): its pose in the hand, every
two frames (60 Hz), for tools/dev/svr_scene_convert.cpp's case=...,<keys>.

Usage: python cash_in_case.py <hands.txt, tools/dev/act_hands.cpp <act> <ch100.pac> 2> <out keys.txt> [out world.txt]

BryanCisf's scene has one pose for the whole of it (the handle in the right fist): the briefcase went through the mat as
the holder slides in, and hung from the referee's right hand. As WWE 2K25 plays it (the user's video, 2026-12-26):
in the fist (as his) - pushed ahead of him into the ring - flat on the mat - in the fist again - given - held by its
sides by the referee, the handle towards his fingers.
Model 2557: x its width (+-28), y down from the handle (0) to its bottom (43.7), z its thickness (+-8.7); at 0.8.
A held prop's axes are the hand bone's turned half a turn about x. Out: "frame px py pz rx ry rz" (cm, radians, Rz Ry Rx).
"""
import math
import sys

SCALE = .8
HANDOVER = 630  # (the holder's hand before it, the referee's from it)
GONE = 880  # (given over the ropes, out of the picture: the next shot starts)


def dot(a, b): return sum(x * y for x, y in zip(a, b))
def cross(a, b): return [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]
def unit(a):
    n = math.sqrt(dot(a, a))
    return [x / n for x in a]
def mix(a, b, u): return [x + (y - x) * u for x, y in zip(a, b)]
def smooth(t, a, b):
    u = min(1, max(0, (t - a) / (b - a)))
    return u * u * (3 - 2 * u)


# a rotation: its three axes in the world (columns); quaternions for the turns between two
def quat(c):
    m = [[c[j][i] for j in range(3)] for i in range(3)]
    t = m[0][0] + m[1][1] + m[2][2]
    if t > 0:
        s = 2 * math.sqrt(t + 1)
        return [(m[2][1] - m[1][2]) / s, (m[0][2] - m[2][0]) / s, (m[1][0] - m[0][1]) / s, s / 4]
    i = max(range(3), key=lambda k: m[k][k])
    j, k = (i + 1) % 3, (i + 2) % 3
    s = 2 * math.sqrt(1 + m[i][i] - m[j][j] - m[k][k])
    q = [0, 0, 0, (m[k][j] - m[j][k]) / s]
    q[i], q[j], q[k] = s / 4, (m[j][i] + m[i][j]) / s, (m[k][i] + m[i][k]) / s
    return q


def axes(q):
    out = []
    for v in ([1, 0, 0], [0, 1, 0], [0, 0, 1]):
        t = [2 * x for x in cross(q[:3], v)]
        r = cross(q[:3], t)
        out.append([v[i] + q[3] * t[i] + r[i] for i in range(3)])
    return out


def slerp(a, b, u):
    qa, qb = quat(a), quat(b)
    d = dot(qa, qb)
    if d < 0:
        qb, d = [-x for x in qb], -d
    if d > .9995:
        q = mix(qa, qb, u)
    else:
        w = math.acos(d)
        q = [(math.sin((1 - u) * w) * x + math.sin(u * w) * y) / math.sin(w) for x, y in zip(qa, qb)]
    return axes(unit(q))


def near(a, to):
    """a, or a turned half a turn about its y (the briefcase is the same on both faces): the nearest to `to`."""
    b = [[-x for x in a[0]], a[1], [-x for x in a[2]]]
    return a if abs(dot(quat(a), quat(to))) >= abs(dot(quat(b), quat(to))) else b


def from_yz(y, z):
    y = unit(y)
    x = unit(cross(y, z))
    return [x, y, cross(x, y)]


def main():
    hand, fist = {}, None
    for line in open(sys.argv[1]):
        p = line.rstrip("\n").split("\t")
        if p[0] == "H":
            v = [float(x) for x in p[4:]]
            hand[int(p[1]), int(p[2]), p[3]] = (v[:3], [v[3:6], v[6:9], v[9:12]])
        elif p[0] == "P" and p[1] == "#0c5879e5" and fist is None:
            fist = [float(x) for x in p[3:]]

    def prop_axes(role, f):
        o, a = hand[role, f, "Bip R Hand"]
        return o, [a[0], [-x for x in a[1]], [-x for x in a[2]]]

    def out_of(o, a, v): return [o[i] + sum(a[k][i] * v[k] for k in range(3)) for i in range(3)]

    def in_fist(role, f):
        o, a = prop_axes(role, f)
        local = axes(fist[:4])
        return out_of(o, a, fist[4:]), [[sum(a[k][i] * c[k] for k in range(3)) for i in range(3)] for c in local]

    def by_the_sides(f):
        (r, ra), (l, la) = hand[1, f, "Bip R Hand"], hand[1, f, "Bip L Hand"]
        pr, pl = [r[i] + 9 * ra[0][i] for i in range(3)], [l[i] + 9 * la[0][i] for i in range(3)]
        across = unit([pr[i] - pl[i] for i in range(3)])
        fingers = [ra[0][i] + la[0][i] for i in range(3)]
        d = dot(fingers, across)
        fingers = unit([fingers[i] - d * across[i] for i in range(3)])
        y = [-x for x in fingers]
        a = [across, y, cross(across, y)]
        # (the palms on the sides, a quarter of its height from the bottom: the handle 26 cm further)
        return [(pr[i] + pl[i]) / 2 + 26 * fingers[i] for i in range(3)], a

    lines, world, last = [], [], None
    flat = from_yz([0, 0, -1], [0, 1, 0])
    for f in range(0, GONE + 1, 2):
        role = 2 if f < HANDOVER else 1
        at, a = in_fist(2, f)
        if 434 <= f < 560:
            ahead = near(from_yz([0, .3, -.95], [1, 0, 0]), flat)
            pushed = slerp(ahead, near(flat, ahead), smooth(f, 456, 484))
            u = 1 - smooth(f, 536, 558)
            a = slerp(a, near(pushed, a), u)
            # (on the mat: half its thickness above it)
            floor = -.5 * 17.4 * SCALE - 1
            w = smooth(f, 470, 492) * u
            at = [at[0], at[1] + (floor - at[1]) * w, at[2]]
        elif f >= 600:
            to, b = by_the_sides(f)
            u = smooth(f, 600, 628)
            at, a = mix(at, to, u), slerp(a, near(b, a), u)
        if last and f != 434:
            a = near(a, last)
        last = a
        o, h = prop_axes(role, f)
        d = [at[i] - o[i] for i in range(3)]
        pos = [dot(h[k], d) for k in range(3)]
        m = [[dot(h[i], a[j]) for j in range(3)] for i in range(3)]
        ry = math.asin(max(-1, min(1, -m[2][0])))
        rx, rz = math.atan2(m[2][1], m[2][2]), math.atan2(m[1][0], m[0][0])
        if f in (434, HANDOVER):  # (a cut, another hand: no slide from the pose before)
            lines.append(f"{f - 1} " + lines[-1].split(" ", 1)[1])
        lines.append(" ".join([str(f)] + [f"{x:.5f}" for x in pos + [rx, ry, rz]]))
        world.append(" ".join([str(f)] + [f"{x:.4f}" for x in at + a[0] + a[1] + a[2]]))
    open(sys.argv[2], "w", newline="\n").write("\n".join(lines) + "\n")
    if len(sys.argv) > 3:
        open(sys.argv[3], "w", newline="\n").write("\n".join(world) + "\n")
    print(len(lines), "keys")


if __name__ == "__main__":
    main()
