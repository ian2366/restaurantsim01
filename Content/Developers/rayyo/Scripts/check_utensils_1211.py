"""
customer-v3b（餐具）第 5 步檢查（唯讀，不開地圖、不擺東西、不存檔）：[Utensil1211]
    py "D:/rayyo/restaurantsim01/Content/Developers/rayyo/Scripts/check_utensils_1211.py"

1. SK_Customer / SK_Customer_Skeleton：3 根餐具骨頭在不在、掛在誰底下；材質、物理資產、高度
2. 11 段動畫逐幀算 3 根餐具骨頭離右前臂（lowerarm_r→hand_r 線段）多遠：
   - 一般動畫（Idle、Walk、SitDown、SitIdle、StandUp、Angry、KnockedOut、SitAngry）：3 根都要藏在前臂裡
   - A_Eat 只露湯匙、A_Eat_Chopsticks 只露筷子、A_Eat_Fork 只露叉子
3. 吃飯動畫：露出來的餐具離碗、離頭最近多少（碗的位置照 customer-v3.md：凳子中心前 70 cm、吧台面 90 + 碗高 6.5，
   動畫原點 = 凳子中心的地板；前方用右手最遠那一幀的方向）
4. ABP_Customer：AnimGraph 9、10 接的動畫
"""
import math

import unreal

TAG = "[Utensil1211] "
C = "/Game/Art/Characters/Customer/"
UTENSILS = ["utensil_spoon", "utensil_chopsticks", "utensil_fork"]
EAT = {"A_Eat": "utensil_spoon", "A_Eat_Chopsticks": "utensil_chopsticks", "A_Eat_Fork": "utensil_fork"}
OTHERS = ["A_Idle", "A_Walk", "A_SitDown", "A_SitIdle", "A_StandUp", "A_Angry", "A_KnockedOut", "A_SitAngry"]
HIDDEN_CM = 1.0  # 藏在前臂的原位是 0.1 cm；拿在手上時握把在掌心，離前臂 1.7～4.6 cm
BOWL_FWD, BOWL_Z = 70.0, 96.5
eal = unreal.EditorAssetLibrary
AL = unreal.AnimationLibrary
FAILS = []


def log(m):
    unreal.log(TAG + m)


def fail(m):
    FAILS.append(m)
    unreal.log_warning(TAG + "X " + m)


def vec(t):
    return (t.translation.x, t.translation.y, t.translation.z)


def sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def norm(a):
    return math.sqrt(dot(a, a))


def seg_dist(p, a, b):
    ab, ap = sub(b, a), sub(p, a)
    t = max(0.0, min(1.0, dot(ap, ab) / (dot(ab, ab) or 1.0)))
    q = (a[0] + ab[0] * t, a[1] + ab[1] * t, a[2] + ab[2] * t)
    return norm(sub(p, q))


class Pose(object):
    def __init__(self, seq):
        self.seq = seq
        self.paths = {}

    def path(self, bone):
        if bone not in self.paths:
            p = AL.find_bone_path_to_root(self.seq, bone)
            self.paths[bone] = [str(x) for x in p]
        return self.paths[bone]

    def at(self, t, bones):
        cache = {}

        def world(b):
            if b in cache:
                return cache[b]
            chain = self.path(b)   # [b, 父, …, root]
            tr = None
            for name in reversed(chain):
                loc = AL.get_bone_pose_for_time(self.seq, name, t, False)
                tr = loc if tr is None else loc.multiply(tr)
                cache.setdefault(name, tr)
            cache[b] = tr
            return tr

        return {b: vec(world(b)) for b in bones}


def check_mesh():
    sk = eal.load_asset(C + "SK_Customer")
    skel = sk.get_editor_property("skeleton")
    log("SK_Customer：骨架 %s、高度 %.1f cm、材質 %s、物理資產 %s" % (
        skel.get_name() if skel else None, sk.get_bounds().box_extent.z * 2,
        [m.get_editor_property("material_interface").get_name() if m.get_editor_property("material_interface") else None
         for m in sk.get_editor_property("materials")],
        (sk.get_editor_property("physics_asset").get_name() if sk.get_editor_property("physics_asset") else None)))
    seq = eal.load_asset(C + "A_Idle")
    for u in UTENSILS:
        try:
            ok = AL.does_bone_name_exist(seq, u)
        except Exception:
            ok = None
        chain = []
        try:
            chain = [str(x) for x in AL.find_bone_path_to_root(seq, u)]
        except Exception as e:
            chain = ["讀不到：%s" % e]
        log("  %s：骨架裡%s，往上：%s" % (u, "有" if ok else ("沒有" if ok is False else "?"), " → ".join(chain)))
        if ok is False:
            fail("%s 不在骨架裡" % u)
        elif len(chain) > 1 and chain[1] != "lowerarm_r":
            fail("%s 的父骨頭是 %s（預期 lowerarm_r）" % (u, chain[1]))
    for v in "ABCD":
        tex = eal.load_asset(C + "T_Customer_" + v)
        log("  T_Customer_%s：%dx%d  Filter %s  Mip %s  sRGB %s" % (
            v, tex.blueprint_get_size_x(), tex.blueprint_get_size_y(), tex.get_editor_property("filter"),
            tex.get_editor_property("mip_gen_settings"), tex.get_editor_property("srgb")))


def check_anim(name):
    seq = eal.load_asset(C + name)
    if seq is None:
        fail(name + " 找不到")
        return
    n = AL.get_num_frames(seq)
    length = AL.get_sequence_length(seq)
    pose = Pose(seq)
    bones = UTENSILS + ["lowerarm_r", "hand_r", "head", "pelvis"]
    far = {u: 0.0 for u in UTENSILS}
    near = {u: 1e9 for u in UTENSILS}
    frames = []
    for f in range(0, int(n) + 1):
        t = min(f / 30.0, length)
        P = pose.at(t, bones)
        frames.append(P)
        for u in UTENSILS:
            d = seg_dist(P[u], P["lowerarm_r"], P["hand_r"])
            far[u] = max(far[u], d)
            near[u] = min(near[u], d)
    shown = [u for u in UTENSILS if far[u] > HIDDEN_CM]
    expect = [EAT[name]] if name in EAT else []
    log("%-17s %2d 格 %.2f 秒 ｜ 餐具離前臂（最近～最遠 cm）：%s ｜ 露出 %s" % (
        name, n, length, "  ".join("%s %.1f～%.1f" % (u.split("_")[1], near[u], far[u]) for u in UTENSILS), shown or "無"))
    if shown != expect:
        fail("%s 露出的餐具 %s（應該 %s）" % (name, shown or "無", expect or "無"))
    if name in EAT:
        u = EAT[name]
        if near[u] <= HIDDEN_CM:
            fail("%s：%s 有幾格縮回前臂裡（最近 %.1f cm）" % (name, u, near[u]))
        # 前方 = 右手離骨盆最遠那一幀的水平方向
        best = max(frames, key=lambda P: norm((P["hand_r"][0] - P["pelvis"][0], P["hand_r"][1] - P["pelvis"][1], 0)))
        fw = (best["hand_r"][0] - best["pelvis"][0], best["hand_r"][1] - best["pelvis"][1], 0)
        k = norm(fw) or 1.0
        fw = (fw[0] / k, fw[1] / k, 0)
        bowl = (fw[0] * BOWL_FWD, fw[1] * BOWL_FWD, BOWL_Z)
        d_bowl = [norm(sub(P[u], bowl)) for P in frames]
        d_head = [norm(sub(P[u], P["head"])) for P in frames]
        fb = min(range(len(frames)), key=lambda i: d_bowl[i])
        fh = min(range(len(frames)), key=lambda i: d_head[i])
        log("    %s 骨頭：離碗（假設 %s）最近 %.1f cm（第 %d 格）、離頭骨頭最近 %.1f cm（第 %d 格）" % (
            u, "(%.0f, %.0f, %.1f)" % bowl, d_bowl[fb], fb + 1, d_head[fh], fh + 1))


def check_abp():
    try:
        import sys
        sys.path.append("D:/rayyo/restaurantsim01/Content/Developers/rayyo/Scripts")
        import bp_graph_tools as g
        bp = eal.load_asset(C + "ABP_Customer")
        ag = g.nodes_by_name(g.editor(bp, "AnimGraph"))
        blend = [n for n in ag.values() if n.get_class().get_name() == "AnimGraphNode_BlendListByInt"][0]
        for i in range(11):
            src = g.links(g.pin(blend, "BlendPose_%d" % i))
            log("  ABP BlendPose_%d ← %s" % (i, [g.title(ag[s]) for s in src]))
    except Exception as e:
        fail("ABP 讀取失敗：%s" % e)


def main():
    log("===== 餐具檢查開始 =====")
    try:
        check_mesh()
    except Exception as e:
        fail("模型檢查失敗：%s" % e)
    for name in OTHERS + list(EAT):
        try:
            check_anim(name)
        except Exception as e:
            fail("%s 檢查失敗：%s" % (name, e))
    check_abp()
    log("===== 結束：%d 個問題 =====" % len(FAILS))
    for f in FAILS:
        unreal.log_warning(TAG + "  - " + f)


main()
