"""
12/11 tray-v1 / sink-v2 / customer-v3 匯入後的第 5 步檢查（唯讀）：結果寫進 Output Log（[Check1211]），
截圖存到 Saved/Screenshots/check_1211/。**不存任何資源或地圖**：關 UE 時存檔視窗一律按 Don't Save。

    py "D:/rayyo/restaurantsim01/Content/Developers/rayyo/Scripts/check_tray_sink_eat.py"

1. SM_Tray、SM_Sink、SM_Sink_FaucetHandle：Light Map Coordinate Index、Socket、尺寸
2. 同上三個模型：每個三角形的 UV0 對到色票哪一格（artlib.py 的格子名稱），照顏色分組列出位置範圍
3. A_Eat：幀數／長度、骨頭長度和參考姿勢比（看縮放對不對）、每幾幀右手／左手／頭／手肘位置、前傾角度，
   和 A_SitIdle 的骨盆、腳的高度比較
4. 打開 rayyo 的示範地圖 L_Rayyo_KitDemo（不是 Content/Maps/），在房間外面擺水槽、托盤和 5 個定格在
   A_Eat 第 1/6/16/20/30 幀的客人，從客人右側截一張圖（eat_side.png）
"""
import math
import os

import unreal

TAG = "[Check1211] "
DEMO_MAP = "/Game/Developers/rayyo/Maps/L_Rayyo_KitDemo"
CUST = "/Game/Art/Characters/Customer/"
SHOT_DIR = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()),
                        "Screenshots", "check_1211").replace("\\", "/")
EAT_FRAMES = [1, 6, 16, 20, 30]  # 跟 customer-v3/preview_A_Eat.png 一樣（1 起算）
FPS = 30.0

# 色票 v2 的格子順序（D:/rayyo/art_src/*/scripts/artlib.py 的 PAL，8 x 8 格）
PAL_NAMES = [
    'white', 'blue', 'rice', 'rice_y', 'egg', 'egg_w', 'green', 'green_d',
    'green_l', 'meat', 'meat_d', 'sauce', 'red', 'coffee', 'cream', 'dirt',
    'stain', 'orange', 'grey', 'wood', 'sack', 'soy', 'label', 'fat', 'mop',
    'water', 'meat_r', 'shell', 'cap',
    'steel', 'steel_d', 'black', 'mint', 'mint_d', 'tile_w', 'tile_k', 'wall',
    'teal', 'wood_d', 'wood_l', 'yellow', 'glass', 'lamp', 'pink', 'chalk',
    'coffee_d', 'brick', 'ceiling', 'leaf',
]
PAL_N = 8

eal = unreal.EditorAssetLibrary
FAILS = []


def log(msg):
    unreal.log(TAG + msg)


def fail(msg):
    FAILS.append(msg)
    unreal.log_warning(TAG + "X " + msg)


def make_id(cls, i):
    try:
        return cls(i)
    except Exception:
        o = cls()
        o.set_editor_property("id_value", i)
        return o


def v3(v):
    return "(%.1f, %.1f, %.1f)" % (v.x, v.y, v.z)


# ---------------------------------------------------------------- 1 + 2. 模型
def cell_name(u, v, flip):
    x = int(math.floor(u * PAL_N))
    y = int(math.floor(((1.0 - v) if flip else v) * PAL_N))
    if not (0 <= x < PAL_N and 0 <= y < PAL_N):
        return "超出(%.2f,%.2f)" % (u, v)
    i = y * PAL_N + x
    return PAL_NAMES[i] if i < len(PAL_NAMES) else "空格%d" % i


def color_groups(mesh, flip):
    md = mesh.get_static_mesh_description(0)
    groups = {}
    for t in range(md.get_triangle_count()):
        tid = make_id(unreal.TriangleID, t)
        try:
            if not md.is_triangle_valid(tid):
                continue
        except Exception:
            pass
        vis = md.get_triangle_vertex_instances(tid)
        if len(vis) != 3:
            continue
        uvs = [md.get_vertex_instance_uv(vi, 0) for vi in vis]
        u = sum(q.x for q in uvs) / 3.0
        v = sum(q.y for q in uvs) / 3.0
        ps = [md.get_vertex_position(md.get_vertex_instance_vertex(vi)) for vi in vis]
        c = unreal.Vector(sum(p.x for p in ps) / 3.0, sum(p.y for p in ps) / 3.0, sum(p.z for p in ps) / 3.0)
        name = cell_name(u, v, flip)
        g = groups.setdefault(name, {"n": 0, "lo": [1e9] * 3, "hi": [-1e9] * 3})
        g["n"] += 1
        for k, val in enumerate((c.x, c.y, c.z)):
            g["lo"][k] = min(g["lo"][k], val)
            g["hi"][k] = max(g["hi"][k], val)
    return groups


def check_mesh(name, sockets_expected=None):
    mesh = eal.load_asset("/Game/Art/Kitchen/" + name)
    if not isinstance(mesh, unreal.StaticMesh):
        fail(name + " 找不到")
        return
    b = mesh.get_bounding_box()
    lmci = mesh.get_editor_property("light_map_coordinate_index")
    socks = []
    try:  # StaticMesh.Sockets 是 protected，跟 check_art_batch.py 一樣用 GetSocketsByTag("") + FindSocket
        socks = [str(x.get_editor_property("socket_name")) for x in (mesh.get_sockets_by_tag("") or [])]
    except Exception:
        pass
    for sn in ("Socket_Faucet", "Socket_FaucetHandle", "Socket_Basin"):
        if sn not in socks and mesh.find_socket(sn):
            socks.append(sn)
    log("%s  尺寸 %.1f x %.1f x %.1f  最低 Z %.1f  中心 XY (%.1f, %.1f)  LightMapCoordinateIndex %d  Socket %d 個 %s" % (
        name, b.max.x - b.min.x, b.max.y - b.min.y, b.max.z - b.min.z, b.min.z,
        (b.max.x + b.min.x) / 2, (b.max.y + b.min.y) / 2, lmci, len(socks), [str(s) for s in socks]))
    if lmci != 1:
        fail("%s LightMapCoordinateIndex = %d（應該 1）" % (name, lmci))
    if sockets_expected is not None and len(socks) != sockets_expected:
        fail("%s Socket %d 個（應該 %d）" % (name, len(socks), sockets_expected))
    for flip in (True, False):
        groups = color_groups(mesh, flip)
        log("  %s UV0 色票分組（%s）：" % (name, "V 翻轉" if flip else "V 不翻轉"))
        for cname, g in sorted(groups.items(), key=lambda kv: -kv[1]["n"]):
            log("    %-8s %4d 面  X %.1f～%.1f  Y %.1f～%.1f  Z %.1f～%.1f" % (
                cname, g["n"], g["lo"][0], g["hi"][0], g["lo"][1], g["hi"][1], g["lo"][2], g["hi"][2]))


# ---------------------------------------------------------------- 3. A_Eat
class Rig(object):
    def __init__(self, comp):
        self.bones = [str(comp.get_bone_name(i)) for i in range(comp.get_num_bones())]
        self.parent = {}
        for b in self.bones:
            p = str(comp.get_parent_bone(b))
            self.parent[b] = p if p in self.bones else None
        self.ref_local = {}
        for i, b in enumerate(self.bones):
            try:
                self.ref_local[b] = comp.get_ref_pose_position(i)
            except Exception:
                pass

    def local(self, seq, bone, t):
        try:
            return unreal.AnimationLibrary.get_bone_pose_for_time(seq, bone, t, False)
        except Exception:
            return unreal.AnimationLibrary.get_bone_poses_for_time(seq, [bone], t, False)[0]

    def pose(self, seq, t):
        out = {}

        def get(b):
            if b in out:
                return out[b]
            loc = self.local(seq, b, t)
            p = self.parent[b]
            out[b] = loc if p is None else loc.multiply(get(p))
            return out[b]

        for b in self.bones:
            get(b)
        return {b: tr.translation for b, tr in out.items()}


def sub(a, b):
    return unreal.Vector(a.x - b.x, a.y - b.y, a.z - b.z)


def dot(a, b):
    return a.x * b.x + a.y * b.y + a.z * b.z


def length(a):
    return math.sqrt(dot(a, a))


def norm(a):
    n = length(a) or 1.0
    return unreal.Vector(a.x / n, a.y / n, a.z / n)


def flat(a):
    return unreal.Vector(a.x, a.y, 0.0)


def check_eat(rig):
    seq = eal.load_asset(CUST + "A_Eat")
    sit = eal.load_asset(CUST + "A_SitIdle")
    n = unreal.AnimationLibrary.get_num_frames(seq)
    dur = unreal.AnimationLibrary.get_sequence_length(seq)
    log("A_Eat  %s 格、%.3f 秒、Root Motion %s" % (n, dur, seq.get_editor_property("enable_root_motion")))
    need = ["pelvis", "chest", "head", "hand_r", "hand_l", "lowerarm_r", "upperarm_r", "foot_l", "foot_r"]
    missing = [b for b in need if b not in rig.bones]
    if missing:
        fail("骨架少了 %s（骨頭：%s）" % (missing, rig.bones))
        return None

    # 縮放：第 0 幀每根骨頭的位移長度 ÷ A_SitIdle（遊戲裡已經確認大小正常的坐姿動畫）
    ratios = []
    for b in rig.bones:
        if rig.parent[b] in (None, "root") or b == "pelvis":
            continue
        ref = rig.local(sit, b, 0.0).translation if sit is not None else None
        if ref is None or length(ref) < 1.0:
            continue
        cur = rig.local(seq, b, 0.0).translation
        ratios.append((b, length(cur) / length(ref)))
    bad = [(b, r) for b, r in ratios if abs(r - 1.0) > 0.05]
    log("骨頭長度 A_Eat / A_SitIdle（%d 根）：%s" % (len(ratios), ", ".join("%s %.2f" % br for br in ratios)))
    if not ratios:
        fail("沒辦法比對骨頭長度")
    elif bad:
        fail("A_Eat 骨頭長度跟 A_SitIdle 差超過 5%%（縮放可能不對）：%s" % bad)
    else:
        log("OK 骨頭長度都和 A_SitIdle 一樣（縮放正常）")

    poses = [(f, rig.pose(seq, min(f / FPS, dur))) for f in range(0, int(round(dur * FPS)) + 1)]
    # 前方 = 右手離骨盆最遠那一幀的水平方向；右方 = 第 0 幀右手 - 左手，扣掉前方分量
    far = max(poses, key=lambda fp: length(flat(sub(fp[1]["hand_r"], fp[1]["pelvis"]))))
    fwd = norm(flat(sub(far[1]["hand_r"], far[1]["pelvis"])))
    lr = flat(sub(poses[0][1]["hand_r"], poses[0][1]["hand_l"]))
    right = norm(sub(lr, unreal.Vector(fwd.x * dot(lr, fwd), fwd.y * dot(lr, fwd), 0)))
    log("前方（元件座標）%s，右方 %s；右手最遠在第 %d 幀" % (v3(fwd), v3(right), far[0] + 1))

    log("幀  骨盆Z  前傾°  右手(前/側/高)        右手-頭  右手肘離胸中線(側)  左手(前/側/高)        頭(前/高)")
    for f, P in poses:
        if f % 3 and (f + 1) not in EAT_FRAMES:
            continue
        pel = P["pelvis"]
        up = sub(P["head"], pel)
        lean = math.degrees(math.atan2(dot(up, fwd), up.z))
        hr = sub(P["hand_r"], pel)
        hl = sub(P["hand_l"], pel)
        elbow_side = dot(sub(P["lowerarm_r"], P["chest"]), right)
        log("%2d  %5.1f  %5.1f  (%5.1f, %5.1f, %5.1f)  %6.1f  %6.1f              (%5.1f, %5.1f, %5.1f)  (%5.1f, %5.1f)%s" % (
            f + 1, pel.z, lean, dot(hr, fwd), dot(hr, right), P["hand_r"].z,
            length(sub(P["hand_r"], P["head"])), elbow_side,
            dot(hl, fwd), dot(hl, right), P["hand_l"].z, dot(up, fwd), P["head"].z,
            "  <- 預覽幀" if (f + 1) in EAT_FRAMES else ""))
    reach = max(dot(sub(P["hand_r"], P["pelvis"]), fwd) for _, P in poses)
    mouth = min(length(sub(P["hand_r"], P["head"])) for _, P in poses)
    elbow_min = min(dot(sub(P["lowerarm_r"], P["chest"]), right) for _, P in poses)
    log("右手最遠伸到骨盆前 %.1f cm；右手離頭最近 %.1f cm；右手肘離胸中線最近 %.1f cm（>0 = 在身體右側）" % (
        reach, mouth, elbow_min))
    if elbow_min <= 0:
        fail("右手肘有幾幀跑到胸中線左邊（可能插進胸口）")

    if sit is not None:
        S = rig.pose(sit, 0.0)
        E = poses[0][1]
        log("A_SitIdle 第 1 幀：骨盆 Z %.1f、腳 Z %.1f/%.1f、腳在骨盆前 %.1f/%.1f" % (
            S["pelvis"].z, S["foot_l"].z, S["foot_r"].z,
            dot(sub(S["foot_l"], S["pelvis"]), fwd), dot(sub(S["foot_r"], S["pelvis"]), fwd)))
        log("A_Eat    第 1 幀：骨盆 Z %.1f、腳 Z %.1f/%.1f、腳在骨盆前 %.1f/%.1f、骨盆比 SitIdle 往前 %.1f" % (
            E["pelvis"].z, E["foot_l"].z, E["foot_r"].z,
            dot(sub(E["foot_l"], E["pelvis"]), fwd), dot(sub(E["foot_r"], E["pelvis"]), fwd),
            dot(sub(E["pelvis"], S["pelvis"]), fwd)))
        if abs(E["pelvis"].z - S["pelvis"].z) > 5:
            fail("A_Eat 骨盆高度和 A_SitIdle 差 %.1f cm（坐的高度不一樣）" % (E["pelvis"].z - S["pelvis"].z))
    return seq, fwd, right


# ---------------------------------------------------------------- 4. 截圖
def screenshot(seq, fwd, right):
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    base = unreal.Vector(300, -900, 0)   # 示範房間（x 0～600, y 0～600）外面

    def at(k):
        return unreal.Vector(base.x + fwd.x * k, base.y + fwd.y * k, base.z)

    yaw = math.degrees(math.atan2(fwd.y, fwd.x))
    sk = eal.load_asset(CUST + "SK_Customer")
    for i, f in enumerate(EAT_FRAMES):
        a = eas.spawn_actor_from_object(sk, at(i * 130), unreal.Rotator(0, 0, 0))
        a.set_actor_label("Check1211_Eat_f%d" % f)
        c = a.get_component_by_class(unreal.SkeletalMeshComponent)
        c.set_update_animation_in_editor(True)
        c.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
        c.override_animation_data(seq, False, False, (f - 1) / FPS, 0.0)
        c.set_position((f - 1) / FPS, False)
    sink = eas.spawn_actor_from_object(eal.load_asset("/Game/Art/Kitchen/SM_Sink"), at(-260), unreal.Rotator(0, 0, yaw))
    sink.set_actor_label("Check1211_Sink")
    tray = eas.spawn_actor_from_object(eal.load_asset("/Game/Art/Kitchen/SM_Tray"),
                                       unreal.Vector(at(-130).x + right.x * 40, at(-130).y + right.y * 40, 0),
                                       unreal.Rotator(0, 0, yaw))
    tray.set_actor_label("Check1211_Tray")
    sun = eas.spawn_actor_from_class(unreal.DirectionalLight, base, unreal.Rotator(0, -45, yaw + 150))
    sun.set_actor_label("Check1211_Sun")
    sky = eas.spawn_actor_from_class(unreal.SkyLight, base, unreal.Rotator(0, 0, 0))
    sky.set_actor_label("Check1211_Sky")
    try:
        sky.get_component_by_class(unreal.SkyLightComponent).set_editor_property("real_time_capture", True)
    except Exception:
        pass
    center = at(150)
    cam_loc = unreal.Vector(center.x + right.x * 820, center.y + right.y * 820, 260)
    target = unreal.Vector(center.x, center.y, 60)
    cam = eas.spawn_actor_from_class(unreal.CameraActor, cam_loc, unreal.MathLibrary.find_look_at_rotation(cam_loc, target))
    cam.set_actor_label("Check1211_Cam")
    cc = cam.get_component_by_class(unreal.CameraComponent)
    cc.set_editor_property("field_of_view", 62.0)
    cc.set_editor_property("constrain_aspect_ratio", False)
    filename = SHOT_DIR + "/eat_side.png"
    if os.path.exists(filename):
        os.remove(filename)
    unreal.AutomationLibrary.take_high_res_screenshot(1920, 1080, filename, cam)
    log("截圖會存到 %s（左：水槽、托盤；右：A_Eat 第 %s 幀）" % (filename, EAT_FRAMES))


def main():
    log("===== 開始檢查 12/11 tray-v1 / sink-v2 / customer-v3 =====")
    if not os.path.isdir(SHOT_DIR):
        os.makedirs(SHOT_DIR)
    for name, socks in (("SM_Tray", None), ("SM_Sink", 3), ("SM_Sink_FaucetHandle", None)):
        try:
            check_mesh(name, socks)
        except Exception as e:
            fail("%s 檢查失敗：%s" % (name, e))
    # 先切到 rayyo 的示範地圖，之後生的暫時角色才不會弄髒 L_Restaurant
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if not les.load_level(DEMO_MAP):
        fail("打不開 " + DEMO_MAP + "，停止（不在其他地圖生角色）")
        return
    log("已打開 %s（只是擺東西截圖，不要存）" % DEMO_MAP)
    eat = None
    try:
        eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
        tmp = eas.spawn_actor_from_object(eal.load_asset(CUST + "SK_Customer"), unreal.Vector(0, 0, -10000), unreal.Rotator(0, 0, 0))
        rig = Rig(tmp.get_component_by_class(unreal.SkeletalMeshComponent))
        eas.destroy_actor(tmp)
        eat = check_eat(rig)
    except Exception as e:
        fail("A_Eat 檢查失敗：%s" % e)
    if eat:
        try:
            screenshot(*eat)
        except Exception as e:
            fail("截圖中斷：%s" % e)
    log("===== 檢查結束：%d 個問題 =====" % len(FAILS))
    for f in FAILS:
        unreal.log_warning(TAG + "  - " + f)
    log("等 log 出現 High resolution screenshot saved 再告訴 Claude；關 UE 時存檔視窗按 Don't Save。")


main()
