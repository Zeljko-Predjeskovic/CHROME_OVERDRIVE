"""Humanoid skeleton shared by the miniboss and the boss: joint positions from a pose dict.

Pose keys (all optional, see DEFAULT):
  root   (x, y, z)  pelvis offset from its rest position
  hips   deg        pelvis yaw (walk)
  lean / twist / roll  deg  chest pitch forward / yaw / side tilt, relative to the model
  head   (pitch, yaw, roll) deg relative to the chest
  hr, hl (x, y, z)  right / left hand target in the chest frame, relative to the shoulder
  pr, pl (x, y, z)  elbow pole hints in the chest frame
  fr, fl (x, y, z)  right / left ankle target in model space (y = height of the ankle above ground)
  kr, kl (x, y, z)  knee pole hints in model space
  yaw    deg        whole figure turned about the vertical axis through the root
  fall   (px, py, pz, pitch, roll)  whole figure tipped about a pivot (relative to the root in x/z)
Right is the figure's right = model -X.
"""
import numpy as np
from .boss_rig import v3, rx, ry, rz, ik, norm, Prim

DEFAULT = {
    "root": (0.0, 0.0, 0.0), "hips": 0.0, "lean": 0.0, "twist": 0.0, "roll": 0.0,
    "head": (0.0, 0.0, 0.0),
    "hr": (-4.0, -30.0, 4.0), "hl": (4.0, -30.0, 4.0),
    "pr": (-0.6, -0.2, -1.0), "pl": (0.6, -0.2, -1.0),
    "fr": (-9.0, 5.0, 0.0), "fl": (9.0, 5.0, 0.0),
    "kr": (-0.25, 0.0, 1.0), "kl": (0.25, 0.0, 1.0),
    "yaw": 0.0, "fall": (0.0, 0.0, 0.0, 0.0, 0.0),
}


class Skeleton:
    def __init__(self, hip_h, hip_w, thigh, shin, spine, sh_w, sh_up, upper, fore, neck, head_fwd=0.0):
        self.__dict__.update(locals())
        del self.__dict__["self"]

    def solve(self, pose):
        p = dict(DEFAULT); p.update(pose)
        J = {}
        P = v3(0, self.hip_h, 0) + v3(p["root"])
        Rp = ry(p["hips"])
        Rc = ry(p["twist"]) @ rx(p["lean"]) @ rz(p["roll"])
        J["pelvis"], J["Rp"], J["Rc"] = P, Rp, Rc
        J["hip_r"] = P + Rp @ v3(-self.hip_w, 0, 0)
        J["hip_l"] = P + Rp @ v3(self.hip_w, 0, 0)
        J["chest"] = P + Rc @ v3(0, self.spine * 0.62, 0)
        J["neck"] = P + Rc @ v3(0, self.spine, 0)
        for side, sx in (("r", -1), ("l", 1)):
            S = P + Rc @ v3(sx * self.sh_w, self.sh_up, 0)
            H = S + Rc @ v3(p["h" + side])
            E, H = ik(S, H, self.upper, self.fore, Rc @ v3(p["p" + side]))
            J["sh_" + side], J["el_" + side], J["ha_" + side] = S, E, H
            hip = J["hip_" + side]
            F = v3(p["f" + side])
            K, F = ik(hip, F, self.thigh, self.shin, norm(v3(p["k" + side])))
            J["kn_" + side], J["an_" + side] = K, F
        hp, hy, hr_ = p["head"]
        Rh = Rc @ ry(hy) @ rx(hp) @ rz(hr_)
        J["Rh"] = Rh
        J["head"] = J["neck"] + Rc @ v3(0, self.neck, self.head_fwd)
        return J, p


def transform(prims, pose):
    """Apply the whole-figure yaw and the death fall to finished primitives (in place)."""
    G = ry(pose.get("yaw", 0.0))
    px, py, pz, pitch, roll = pose.get("fall", (0.0, 0.0, 0.0, 0.0, 0.0))
    F = rx(pitch) @ rz(roll)
    root = v3(pose.get("root", (0, 0, 0)))
    piv = v3(root[0] + px, py, root[2] + pz)
    yaw_c = v3(root[0], 0, root[2])

    def tp(x):
        x = F @ (x - piv) + piv
        return G @ (x - yaw_c) + yaw_c
    M = G @ F
    for pr in prims:
        if pr.kind == "cap":
            pr.a, pr.b = tp(pr.a), tp(pr.b)
        else:
            pr.c = tp(pr.c)
            pr.R = M @ pr.R
    return prims


def limb_frame(a, b, hint):
    """Rotation with local Y along a->b and local Z towards hint (for boxes on limbs)."""
    from .boss_rig import frame_from
    return frame_from(b - a, hint)
