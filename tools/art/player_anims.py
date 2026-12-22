"""Key poses of every player animation (docs/ASSETS.md 5.1), one pose per frame.

Local space: x = the player's right, y = up, z = forward (units ~ px). Hands are wrist targets,
wdir = (yaw, pitch) of the weapon from the grip (yaw 0 = forward, +90 = right; pitch + = up).
Attacks follow the play-test note H1: frame 0 is a clear wind-up, then a sharp strike frame with
the blade extended, then follow-through and recovery."""
import math
from tools.art.player_rig import pose

STANCE = dict(footL=(-2.8, 2.3, 2.0), footR=(2.8, 2.3, -1.9))


def P(**kw):
    return pose(**kw)


def S(**kw):          # fighting stance defaults
    d = dict(STANCE); d.update(kw); return pose(**d)


def idle():
    out = []
    for b, sway in ((0.0, 0.0), (0.7, 0.5), (1.4, 0.9), (0.7, 0.5)):
        out.append(P(breath=b, pelvis=(0, 20.2 - 0.15 * b, 0), coat_flow=(sway, -sway * 0.5),
                     handR=(5.4, 19.4 + 0.35 * b, 1.6), handL=(-5.2, 19.6 + 0.35 * b, 1.0),
                     wdir=(25, -58 + 2 * b)))
    return out


def run():
    out = []
    for k in range(6):
        ph = 2 * math.pi * k / 6
        s, c = math.sin(ph), math.cos(ph)
        liftR, liftL = 4.2 * max(0.0, c), 4.2 * max(0.0, -c)
        out.append(P(
            pelvis=(0, 19.4 + 0.9 * abs(c), 0.8), lean=15, twist=-12 * s,
            footR=(2.3, 2.3 + liftR, 6.0 * s - 0.3), footL=(-2.3, 2.3 + liftL, -6.0 * s - 0.3),
            kneeR=(0.2, 0, 1), kneeL=(-0.2, 0, 1),
            handL=(-4.6, 21.0 + 2.0 * max(0.0, s), 1.0 + 5.0 * s), elbowL=(-0.6, -0.2, -1),
            handR=(5.0, 20.0, -2.0 - 2.5 * s), elbowR=(1, 0, -0.4), wdir=(160, -22),
            head_pitch=-8, coat_flow=(0.6 * s, -4.5 + 0.9 * math.sin(2 * ph)), coat_flare=0.6))
    return out


def dash():
    out = []
    for lean, py, fz, bz, by, flow, flare in ((28, 18.2, 4.0, -6.5, 3.8, -6.5, 1.5),
                                               (40, 16.6, 5.2, -8.5, 6.0, -9.5, 2.5),
                                               (32, 17.6, 3.5, -6.0, 4.6, -7.5, 2.0)):
        out.append(P(lean=lean, pelvis=(0, py, 0.5), footL=(-2.5, 2.3, fz), footR=(2.5, by, bz),
                     kneeR=(0.2, -0.5, 1),
                     handR=(4.8, py - 1.0, -6.0), wdir=(172, 8), elbowR=(1, 0.5, 0),
                     handL=(-4.5, py + 0.5, -4.5), elbowL=(-1, 0.5, 0),
                     head_pitch=-(lean - 8), coat_flow=(0, flow), coat_flare=flare))
    return out


def katana_light1():
    return [
        S(twist=35, lean=2, handR=(6.5, 31, -2.5), wdir=(150, 40), handL=(-1.5, 27, 4), footR=(2.8, 2.3, -2.6),
          head_yaw=-25, coat_flow=(1, 0), elbowR=(1, -0.2, -0.3)),
        S(twist=-25, lean=12, pelvis=(0, 19.2, 1.5), handR=(-1, 26.5, 10.5), wdir=(-75, -4),
          handL=(-5.5, 21, 1.5), footL=(-2.8, 2.3, 5.0), head_yaw=20, coat_flow=(1.5, -2.5), coat_flare=0.8),
        S(twist=-45, lean=12, pelvis=(0, 19.2, 1.5), handR=(-6.5, 22, 5.5), wdir=(-150, -15),
          handL=(-5.5, 19, -1), footL=(-2.8, 2.3, 5.0), head_yaw=35, coat_flow=(2, -2), coat_flare=0.5),
        S(twist=-15, lean=7, pelvis=(0, 19.8, 0.8), handR=(3, 21, 5), wdir=(-20, -40), footL=(-2.8, 2.3, 3.0),
          head_yaw=10, coat_flow=(0.8, -0.8)),
    ]


def katana_light2():
    return [
        S(twist=-40, lean=6, pelvis=(0, 19.8, 0.5), handR=(-6, 19.5, 1.5), wdir=(-150, -25), handL=(-3, 23, 4),
          head_yaw=30, coat_flow=(-1, 0)),
        S(twist=25, lean=10, pelvis=(0, 19.4, 1.5), handR=(5.5, 28.5, 9.5), wdir=(70, 25), handL=(-5, 22, 2),
          footR=(2.8, 2.3, 3.5), footL=(-2.8, 2.3, -1.0), head_yaw=-20, coat_flow=(-1.5, -2.5), coat_flare=0.8),
        S(twist=45, lean=8, pelvis=(0, 19.4, 1.5), handR=(6.5, 33, 2), wdir=(140, 50), handL=(-5, 21, 1),
          footR=(2.8, 2.3, 3.5), footL=(-2.8, 2.3, -1.0), head_yaw=-35, coat_flow=(-2, -2)),
        S(twist=15, lean=7, pelvis=(0, 19.8, 0.8), handR=(4, 22, 4.5), wdir=(30, -35), head_yaw=-10,
          footR=(2.8, 2.3, 1.5), coat_flow=(-0.8, -0.8)),
    ]


def katana_light3():
    b = dict(grip="both", elbowL=(-1, 0, -0.2), elbowR=(1, 0, -0.2))
    return [
        S(lean=-4, handR=(1.0, 37.5, 1.0), wdir=(180, 45), **b),
        S(lean=-8, pelvis=(0, 20.6, -0.5), handR=(0.5, 39.0, -0.5), wdir=(180, 12), head_pitch=-6, **b),
        S(lean=20, pelvis=(0, 18.0, 2.0), handR=(0.5, 24.5, 10.5), wdir=(0, -12), footL=(-2.8, 2.3, 6.5),
          footR=(2.8, 2.3, -3.0), coat_flow=(0, -3.5), coat_flare=1.0, **b),
        S(lean=26, pelvis=(0, 17.6, 2.0), handR=(0.5, 16.0, 8.5), wdir=(0, -62), footL=(-2.8, 2.3, 6.5),
          footR=(2.8, 2.3, -3.0), coat_flow=(0, -2.5), coat_flare=0.6, **b),
        S(lean=12, pelvis=(0, 19.2, 1.0), handR=(2.0, 19.5, 6.0), wdir=(10, -45), footL=(-2.8, 2.3, 3.5),
          coat_flow=(0, -1), **b),
    ]


def katana_heavy():
    b = dict(grip="both", elbowL=(-1, 0, -0.3))
    return [
        S(pelvis=(0, 17.6, -0.5), lean=14, twist=50, handR=(5.5, 20, -3.5), wdir=(170, 5),
          footL=(-3.2, 2.3, 4.0), footR=(3.2, 2.3, -4.0), coat_flow=(0, -1), head_yaw=-40, **b),
        S(pelvis=(0, 16.8, -0.8), lean=17, twist=68, handR=(6.0, 19.0, -4.8), wdir=(178, 14),
          footL=(-3.4, 2.3, 4.2), footR=(3.4, 2.3, -4.2), coat_flow=(0, -1.5), coat_flare=0.5, head_yaw=-58, **b),
        S(pelvis=(0, 17.5, 2.5), lean=22, twist=15, handR=(3, 22, 9.5), wdir=(40, 0),
          footL=(-3.0, 2.3, 6.5), footR=(3.0, 2.3, -3.5), coat_flow=(0, -5), coat_flare=1.0, head_yaw=-10, **b),
        S(pelvis=(0, 17.5, 3.0), lean=20, twist=-40, handR=(-3.5, 22, 10.5), wdir=(-85, 2),
          footL=(-3.0, 2.3, 6.5), footR=(3.0, 2.3, -3.5), coat_flow=(2, -5), coat_flare=1.5, head_yaw=30, **b),
        S(pelvis=(0, 17.8, 3.0), lean=18, twist=-65, handR=(-7, 20, 3), wdir=(-160, -10),
          footL=(-3.0, 2.3, 6.5), footR=(3.0, 2.3, -3.5), coat_flow=(3, -3), coat_flare=1.0, head_yaw=45, **b),
        S(pelvis=(0, 19.0, 1.5), lean=10, twist=-20, handR=(2, 19.5, 5), wdir=(-10, -45),
          footL=(-2.8, 2.3, 4.0), coat_flow=(1, -1)),
    ]


H = dict(weapon="hammer", grip="both", elbowL=(-1, 0, -0.2), elbowR=(1, 0, -0.3))


def hammer_light1():
    return [
        S(twist=25, lean=-2, handR=(4.0, 28.0, -1.0), wdir=(165, 50), head_yaw=-20, **H),
        S(twist=15, lean=-7, pelvis=(0, 20.5, -0.4), handR=(2.5, 33.5, 0.0), wdir=(178, 76), head_yaw=-12, **H),
        S(lean=24, pelvis=(0, 17.8, 1.5), handR=(0.5, 18.5, 7.0), wdir=(0, -55), footL=(-3.0, 2.3, 5.0),
          footR=(3.0, 2.3, -3.0), coat_flow=(0, -3), coat_flare=1.0, **H),
        S(lean=28, pelvis=(0, 17.0, 1.5), handR=(0.5, 16.5, 7.0), wdir=(0, -62), footL=(-3.0, 2.3, 5.0),
          footR=(3.0, 2.3, -3.0), coat_flow=(0, -1.5), coat_flare=0.6, **H),
        S(lean=12, pelvis=(0, 19.0, 1.0), handR=(3.0, 20.0, 4.0), wdir=(10, 20), footL=(-2.8, 2.3, 3.0), **H),
    ]


def hammer_light2():
    return [
        S(twist=50, lean=6, handR=(6.0, 21.0, -3.0), wdir=(150, 10), wup=(60, 0), head_yaw=-35, **H),
        S(twist=25, lean=8, pelvis=(0, 19.6, 0.8), handR=(5.0, 22.0, 5.0), wdir=(70, 2), wup=(-20, 0),
          head_yaw=-15, coat_flow=(-1, -1), **H),
        S(twist=-20, lean=12, pelvis=(0, 19.0, 1.5), handR=(0.5, 22.0, 8.0), wdir=(-35, 0), wup=(-125, 0),
          footL=(-3.0, 2.3, 5.0), head_yaw=15, coat_flow=(1.5, -2.5), coat_flare=1.0, **H),
        S(twist=-55, lean=10, pelvis=(0, 19.0, 1.5), handR=(-5.5, 21.0, 3.0), wdir=(-125, -5), wup=(145, 0),
          footL=(-3.0, 2.3, 5.0), head_yaw=35, coat_flow=(2.5, -2), coat_flare=0.8, **H),
        S(twist=-20, lean=8, pelvis=(0, 19.6, 1.0), handR=(2.0, 19.0, 5.0), wdir=(-20, -50),
          footL=(-2.8, 2.3, 3.0), **H),
    ]


def hammer_heavy():
    spin = dict(lean=6, pelvis=(0, 19.2, 0.0), handR=(6.0, 24.0, 3.0), wdir=(88, 6), wup=(0, 0),
                coat_flare=2.2, coat_flow=(0, -2.0), footL=(-3.0, 2.3, 1.5), footR=(3.0, 2.3, -1.5))
    return [
        S(pelvis=(0, 17.5, -0.5), lean=16, twist=35, handR=(5.5, 16.5, -3.0), wdir=(160, -30),
          footL=(-3.2, 2.3, 4.0), footR=(3.2, 2.3, -4.0), head_yaw=-30, **H),
        S(pelvis=(0, 16.8, -0.8), lean=18, twist=58, handR=(6.5, 18.0, -2.0), wdir=(118, -8), wup=(28, 0),
          footL=(-3.4, 2.3, 4.2), footR=(3.4, 2.3, -4.2), head_yaw=-50, coat_flare=0.6, **H),
        P(body_yaw=-90, **dict(spin, **H)),
        P(body_yaw=-180, **dict(spin, **H)),
        P(body_yaw=-270, **dict(spin, **H)),
        S(lean=26, pelvis=(0, 17.0, 2.0), handR=(0.5, 17.5, 7.5), wdir=(0, -58), footL=(-3.0, 2.3, 5.0),
          footR=(3.0, 2.3, -3.0), coat_flow=(0, -2), coat_flare=1.4, **H),
        S(lean=12, pelvis=(0, 19.0, 1.0), handR=(3.0, 20.0, 4.0), wdir=(10, 20), footL=(-2.8, 2.3, 3.0), **H),
    ]


def guard():
    b = dict(grip="both", elbowL=(-1, -0.4, 0), elbowR=(1, -0.4, 0))
    return [S(handR=(4.0, 23.5, 4.5), wdir=(-70, -5), lean=6, **b),
            S(handR=(4.2, 26.5, 5.5), wdir=(-92, 12), lean=8, pelvis=(0, 19.4, 0), **b)]


def parry():
    return [
        S(handR=(3.0, 29.0, 6.0), wdir=(-45, 52), twist=-10, lean=4, handL=(-4.5, 22, 3)),
        S(handR=(1.5, 26.5, 11.5), wdir=(0, 4), twist=-15, lean=16, pelvis=(0, 19.3, 2.0),
          footL=(-2.8, 2.3, 5.5), handL=(-5, 21, 0), coat_flow=(0, -2.5), coat_flare=0.6),
        S(handR=(3.5, 22.0, 5.0), wdir=(-20, -25), lean=8, handL=(-5, 20, 1)),
    ]


SHOOT_R = dict(handR=(5.0, 19.5, -1.0), wdir=(150, -50))


def shoot():
    return [
        S(twist=-20, lean=4, handL=(-3.5, 25.5, 6.5), elbowL=(-1, -0.6, -0.3), head_yaw=15, **SHOOT_R),
        S(twist=-22, lean=5, handL=(-2.0, 29.5, 12.0), elbowL=(-1, -0.6, -0.2), head_yaw=18, **SHOOT_R),
        S(twist=-18, lean=1, pelvis=(0, 20.2, -0.5), handL=(-2.3, 31.0, 10.5), elbowL=(-1, -0.6, -0.2),
          head_yaw=14, **SHOOT_R),
    ]


def hack():
    e = dict(elbowL=(-1, 0.2, 0.2), handR=(5.2, 19.5, 1.0), wdir=(30, -60))
    return [
        S(handL=(-4.5, 29.5, 3.5), lean=3, **e),
        S(handL=(-4.0, 35.8, 1.4), lean=2, head_pitch=10, head_yaw=10, glow=True, **e),
        S(handL=(-4.1, 36.3, 1.6), lean=1, head_pitch=12, head_yaw=12, glow=True, breath=0.6, **e),
    ]


def armblade():
    l = dict(handL=(-5.0, 20.5, 0.5), weapon=None, elbowR=(0.6, -0.4, -1))   # katana away: the arm blade reads
    return [
        S(twist=-30, lean=2, handR=(3.0, 25.0, -3.5), armblade=4.0, head_yaw=20, **l),
        S(twist=-5, lean=10, pelvis=(0, 19.6, 0.8), handR=(2.5, 27.0, 8.5), armblade=9.0, **l),
        S(twist=30, lean=20, pelvis=(0, 18.0, 3.0), handR=(1.5, 27.0, 17.0), armblade=10.0,
          footR=(2.8, 2.3, 7.0), footL=(-2.8, 2.3, -3.0), head_yaw=-20, coat_flow=(0, -4), coat_flare=1.0, **l),
        S(twist=10, lean=8, pelvis=(0, 19.5, 1.0), handR=(4.0, 22.0, 4.0), armblade=5.0, coat_flow=(0, -1), **l),
    ]


def switch():
    return [S(handR=(2.5, 25.0, 4.5), wdir=(0, 80), handL=(-2.0, 24.0, 4.0), lean=4),
            S(handR=(4.0, 30.0, -1.0), wdir=(170, -60), handL=(-4.0, 20.0, 2.0), lean=6, elbowR=(1, 0.3, 0))]


def hit():
    return [
        S(lean=-14, pelvis=(0, 20.0, -1.5), head_pitch=-16, handR=(6.5, 21, -2), handL=(-6.5, 21, -1),
          wdir=(60, -40), coat_flow=(0, 2.5)),
        S(lean=-6, pelvis=(0, 20.0, -1.0), head_pitch=-6, handR=(6, 20, 0), handL=(-6, 20.5, 0),
          wdir=(45, -50), coat_flow=(0, 1.2)),
    ]


def stagger():
    return [
        S(lean=-16, roll=8, pelvis=(0, 19.8, -2.0), footR=(2.8, 3.8, -4.5), handL=(-8.5, 25, 0),
          handR=(8.5, 23, 1), wdir=(80, 10), head_pitch=-12, coat_flow=(0, 2.5), coat_flare=0.6),
        S(lean=-8, roll=-6, pelvis=(0, 18.8, -2.5), footR=(2.8, 2.3, -4.8), footL=(-2.8, 4.0, 0.5),
          handL=(-7.5, 22, 2), handR=(7.5, 21, 2), wdir=(60, -20), coat_flow=(1, 1.5)),
        S(lean=22, roll=4, pelvis=(0, 17.5, -2.0), footR=(2.8, 2.3, -4.8), footL=(-2.8, 2.3, 1.5),
          head_pitch=10, handL=(-4, 15.5, 3), handR=(4.5, 15.5, 3), wdir=(10, -70), coat_flow=(0, 0.5)),
        S(lean=10, pelvis=(0, 19.2, -1.0), footR=(2.8, 2.3, -3.0), handR=(5, 19, 2), wdir=(25, -55)),
    ]


def finisher():
    b = dict(grip="both", elbowL=(-1, 0, 0), elbowR=(1, 0, 0))
    return [
        S(handR=(1.0, 26.0, 5.0), wdir=(0, 40), lean=6, pelvis=(0, 19.8, 1.0), footL=(-2.8, 2.3, 4.0), **b),
        S(handR=(0.5, 37.5, 2.0), wdir=(0, -70), lean=-6, footL=(-2.8, 2.3, 4.0), **b),
        S(handR=(0.5, 39.0, 1.5), wdir=(5, -76), lean=-9, pelvis=(0, 20.6, 0.5), footL=(-2.8, 2.3, 4.0),
          head_pitch=12, **b),
        S(handR=(0.5, 18.5, 8.0), wdir=(0, -80), lean=28, pelvis=(0, 16.5, 1.5), footL=(-2.8, 2.3, 5.0),
          footR=(2.8, 2.3, -3.5), coat_flow=(0, -2), coat_flare=1.2, **b),
        S(handR=(0.5, 15.0, 8.0), wdir=(0, -82), lean=34, pelvis=(0, 14.8, 1.5), footL=(-2.8, 2.3, 5.0),
          footR=(2.8, 2.3, -3.5), coat_flow=(0, -1), coat_flare=1.0, head_pitch=10, **b),
        S(handR=(1.5, 24.0, 6.5), wdir=(0, -70), lean=18, pelvis=(0, 17.5, 1.0), footL=(-2.8, 2.3, 4.0), **b),
        S(handR=(7.5, 25.0, 3.0), wdir=(100, -10), twist=30, lean=8, handL=(-4.5, 21, 2), head_yaw=-15),
        S(handR=(5.5, 20.0, 2.0), wdir=(30, -55), lean=5),
    ]


def death():
    arms_out = dict(handL=(-7.5, 24, -1), handR=(7.5, 24, -1))
    return [
        S(lean=-15, pelvis=(0, 20.0, -1.0), head_pitch=-20, wdir=(80, -10), coat_flow=(0, 2), **arms_out),
        S(lean=10, pelvis=(0, 15.5, -0.5), head_pitch=15, handR=(5, 13.5, 3), handL=(-5, 13.5, 3),
          wdir=(20, -80), footL=(-2.8, 2.3, 2.5)),
        S(lean=-10, pelvis=(0, 11.8, -1.0), head_pitch=-10, handR=(5.5, 12.5, 1), handL=(-5.5, 12.5, 1),
          wdir=(60, -50), footL=(-2.8, 2.3, 3.0), footR=(2.8, 2.3, -1.0), kneeL=(-0.2, 0, 1), kneeR=(0.2, 0, 1)),
        S(lean=-6, pelvis=(0, 15.5, -1.0), head_pitch=-20, handR=(7.5, 17, -1), handL=(-7.5, 17, -1),
          wdir=(70, -20), footL=(-2.8, 2.3, 1.5), footR=(2.8, 2.3, -0.5), fall={"s": (0, 40, (0, 0, 0)), "e": (-40, 0, (0, 0, 0))},
          offset={"s": (-5, 0, 0), "e": (0, 0, 6)}),
        P(lean=-4, head_pitch=-15, handR=(9, 20, -1), handL=(-9, 20, -1), wdir=(90, -10),
          footL=(-2.4, 2.3, 0.5), footR=(2.6, 2.3, -0.5), fall={"s": (0, 72, (0, 0, 0)), "e": (-72, 0, (0, 0, 0))},
          offset={"s": (-13, 0, 0), "e": (0, 0, 14)}, coat_flow=(0, 1)),
        P(lean=0, head_pitch=-8, handR=(10.5, 23, 0), handL=(-10.5, 23, 0), wdir=(100, 0),
          footL=(-3.2, 2.3, 0.3), footR=(3.0, 2.3, -0.3), fall={"s": (0, 88, (0, 0, 0)), "e": (-88, 0, (0, 0, 0))},
          offset={"s": (-19, 0, 0), "e": (0, 0, 19)}, coat_flow=(0, 2), coat_flare=1.0),
    ]


ANIMS = {   # name: (frames function, directions)
    "player_idle": (idle, None), "player_run": (run, None), "player_dash": (dash, None),
    "player_katana_light1": (katana_light1, None), "player_katana_light2": (katana_light2, None),
    "player_katana_light3": (katana_light3, None), "player_katana_heavy": (katana_heavy, None),
    "player_hammer_light1": (hammer_light1, None), "player_hammer_light2": (hammer_light2, None),
    "player_hammer_heavy": (hammer_heavy, None),
    "player_guard": (guard, None), "player_parry": (parry, None), "player_shoot": (shoot, None),
    "player_hack": (hack, None), "player_armblade": (armblade, None), "player_switch": (switch, None),
    "player_hit": (hit, None), "player_stagger": (stagger, None),
    "player_finisher_katana": (finisher, ("s", "e", "n")), "player_death": (death, ("s", "e")),
}
