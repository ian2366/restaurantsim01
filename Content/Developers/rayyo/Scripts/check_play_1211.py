"""
12/11 第 6 步：主地圖 L_Restaurant Play 時自動檢查（[Play1211]），截圖存到 Saved/Screenshots/check_1211/play/。
先打開 L_Restaurant，在 Output Log（Cmd）輸入一次（開啟），按 Play；測完停止 Play，再輸入同一行（關閉）：
    py "D:/rayyo/restaurantsim01/Content/Developers/rayyo/Scripts/check_play_1211.py"

只改 Play 裡的複本（不動編輯器裡的地圖，不存任何檔案）：
- 開始時：每個座位量吧台的放腳凹槽（櫃身離檯面邊緣幾 cm）；8 個食材格的托盤模型；
  每格自動放一樣食材 → 量食材底部和托盤頂面的高度差 → 截圖 → 清空；水槽截圖
- 餐具（customer-v3b）：每位客人每個 State 量 3 根餐具骨頭離右前臂多遠，只有吃飯時自己那一根可以露出來；
  吃飯 State 4 湯匙／9 筷子／10 叉子，依自動上的菜檢查
- 客人：綠燈縮短成 GREEN_SECONDS 秒（坐著黃燈 = SitAngry 比較快出現），坐著黃燈 YELLOW_WAIT 秒後自動上菜（菜＋咖啡）→ Eat
- 每個座位在 SitIdle／SitAngry／Eat 從客人右側截圖（只顯示這位客人和附近的吧台、凳子、碗），
  同時量腳（腳踝往前）離吧台櫃身多遠、身體／手有沒有插進吧台、右手離碗和頭多近
"""
import builtins
import math
import os

import unreal

TAG = "[Play1211] "
KEY = "_rayyo_play1211_handle"
SHOT_DIR = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()),
                        "Screenshots", "check_1211", "play").replace("\\", "/")
GREEN_SECONDS = 3.0      # 客人點餐後綠燈幾秒就變黃燈
YELLOW_WAIT = 2.5        # 坐著黃燈（SitAngry）幾秒後自動上菜
EAT_SECONDS = 8.0        # 吃飯時間（原本 5 秒，拉長一點好截圖）
EAT_SHOTS = [0.3, 0.6, 0.9, 1.2]
SHOTS = {3: [1.0], 8: [0.5, 1.0], 4: EAT_SHOTS, 9: EAT_SHOTS, 10: EAT_SHOTS}   # State: 進入後幾秒截圖
STATE_NAMES = {0: "Idle", 1: "Walk", 2: "SitDown", 3: "SitIdle", 4: "Eat(湯匙)", 5: "StandUp", 6: "Angry",
               7: "KnockedOut", 8: "SitAngry", 9: "Eat(筷子)", 10: "Eat(叉子)"}
EAT_STATES = {4: "utensil_spoon", 9: "utensil_chopsticks", 10: "utensil_fork"}
UTENSILS = ["utensil_spoon", "utensil_chopsticks", "utensil_fork"]
HIDDEN_CM = 1.0          # 餐具骨頭離右前臂（lowerarm_r→hand_r 線段）超過這個距離 = 離開藏起來的原位（原位 0.1 cm，拿在手上 1.7～4.6 cm）
DISH_STATE = {"SAUCE_STIR_FRY_MEAT": 9, "SALAD": 10}
BOWL_H = 6.5
TEST_ITEMS = ["EGG", "SCALLION", "RICE", "MEAT", "SAUCE", "VEGETABLE", "CHOPPED_SCALLION", "WASHED_VEGETABLE"]


def log(msg):
    unreal.log(TAG + msg)


def warn(msg):
    unreal.log_warning(TAG + "X " + msg)


def safe(fn, default=None):
    try:
        return fn()
    except Exception:
        return default


def v3(v):
    return "(%.0f, %.0f, %.0f)" % (v.x, v.y, v.z)


def vadd(a, b, k=1.0):
    return unreal.Vector(a.x + b.x * k, a.y + b.y * k, a.z + b.z * k)


def dist(a, b):
    return math.sqrt((a.x - b.x) ** 2 + (a.y - b.y) ** 2 + (a.z - b.z) ** 2)


def closest(comp, p):
    """離碰撞多遠：0 = 在碰撞裡面，<0 = 沒有碰撞。"""
    r = comp.get_closest_point_on_collision(p)
    return r[0] if isinstance(r, (tuple, list)) else r


CAP_LABEL = "Play1211_Capture"
CAP_KEY = "_rayyo_play1211_capture"


def editor_capture_add():
    """UE 5.8 Python 不能在 Play 的世界生成 Actor：開啟時先在編輯器地圖放一個 SceneCapture2D（Play 會複製一份），關閉時刪掉"""
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    for a in eas.get_all_level_actors():
        if a.get_actor_label() == CAP_LABEL:
            return a
    a = eas.spawn_actor_from_class(unreal.SceneCapture2D, unreal.Vector(0, 0, -5000), unreal.Rotator(0, 0, 0))
    a.set_actor_label(CAP_LABEL)
    c = a.get_editor_property("capture_component2d")
    c.set_editor_property("capture_every_frame", False)
    c.set_editor_property("capture_on_movement", False)
    c.set_mobility(unreal.ComponentMobility.MOVABLE)
    return a


def editor_capture_remove():
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    for a in eas.get_all_level_actors():
        if a.get_actor_label() == CAP_LABEL:
            eas.destroy_actor(a)


def bnd(comp):
    """(中心, 半邊長)"""
    r = unreal.SystemLibrary.get_component_bounds(comp)
    return r[0], r[1]


def mesh_name(comp):
    m = safe(lambda: comp.get_editor_property("static_mesh"))
    return m.get_name() if m else ""


class Checker:
    def __init__(self):
        self.world_name = None
        self.reset()

    def reset(self):
        self.world = None
        self.seats = []          # [(seat_loc, table_loc)]
        self.counters = []       # StaticMeshComponent（SM_Counter*）
        self.cap = None
        self.rt = None
        self.clock = 0.0
        self.cust = {}           # name -> dict
        self.done_shots = set()  # (seat, state, idx)
        self.eat_stats = {}      # seat -> dict
        self.feet = {}           # (seat, state) -> list
        self.slot_phase = 0
        self.slot_t = 0.0
        self.utensil = {}        # State -> {骨頭: 最遠距離}
        self.utensil_t = 0.0
        self.served = []         # (座位, 菜, 預期 State)

    # ---------------------------------------------------------------- 截圖
    def ensure_capture(self):
        if self.cap is not None:
            return
        caps = [a for a in unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.SceneCapture2D)
                if safe(lambda: a.get_actor_label()) == CAP_LABEL]
        if not caps:
            raise RuntimeError("Play 裡找不到 %s（要先打開地圖再開啟檢查）" % CAP_LABEL)
        self.rt = unreal.RenderingLibrary.create_render_target2d(
            self.world, 1280, 720, unreal.TextureRenderTargetFormat.RTF_RGBA8, unreal.LinearColor(0, 0, 0, 1))
        self.cap = caps[0]
        c = self.cap.get_editor_property("capture_component2d")
        c.set_editor_property("texture_target", self.rt)
        c.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
        c.set_editor_property("capture_every_frame", False)
        c.set_editor_property("capture_on_movement", False)
        self.capc = c

    def shoot(self, name, loc, target, fov=55.0, only=None):
        try:
            self.ensure_capture()
            c = self.capc
            self.cap.set_actor_location_and_rotation(loc, unreal.MathLibrary.find_look_at_rotation(loc, target), False, False)
            c.set_editor_property("fov_angle", fov)
            if only:
                c.set_editor_property("primitive_render_mode", unreal.SceneCapturePrimitiveRenderMode.PRM_USE_SHOW_ONLY_LIST)
                c.set_editor_property("show_only_actors", only)
            else:
                c.set_editor_property("primitive_render_mode", unreal.SceneCapturePrimitiveRenderMode.PRM_RENDER_SCENE_PRIMITIVES)
                c.set_editor_property("show_only_actors", [])
            c.capture_scene()
            unreal.RenderingLibrary.export_render_target(self.world, self.rt, SHOT_DIR, name + ".png")
            log("截圖 %s.png" % name)
        except Exception as e:
            warn("截圖 %s 失敗：%s" % (name, e))

    # ---------------------------------------------------------------- 開始
    def on_new_world(self, world):
        self.reset()
        self.world = world
        log("==== Play 開始：%s ====" % world.get_name())
        for sp in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.CustomerSpawner):
            for s in safe(lambda: sp.get_editor_property("seats"), []) or []:
                a, b = s.get_editor_property("seat_point"), s.get_editor_property("table_point")
                if a and b:
                    self.seats.append((a.get_actor_location(), b.get_actor_location()))
        for a in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor):
            for comp in a.get_components_by_class(unreal.StaticMeshComponent) or []:
                if mesh_name(comp).startswith("SM_Counter"):
                    self.counters.append(comp)
        log("座位 %d 個；吧台元件 %d 個：%s" % (len(self.seats), len(self.counters),
                                         sorted(set("%s(%s)" % (c.get_owner().get_name(), mesh_name(c)) for c in self.counters))))
        for i, (seat, table) in enumerate(self.seats):
            self.measure_recess(i, seat, table)

    def counter_dist(self, p):
        best = None
        for c in self.counters:
            d = closest(c, p)
            if d is None or d < 0:
                continue
            best = d if best is None else min(best, d)
        return best

    def floor_z(self):
        return min((bnd(c)[0].z - bnd(c)[1].z) for c in self.counters) if self.counters else 0.0

    def fwd_of(self, seat, table):
        d = unreal.Vector(table.x - seat.x, table.y - seat.y, 0)
        n = math.sqrt(d.x * d.x + d.y * d.y) or 1.0
        return unreal.Vector(d.x / n, d.y / n, 0)

    def march(self, start, fwd, max_cm=150):
        for k in range(0, max_cm * 2):
            d = self.counter_dist(vadd(start, fwd, k * 0.5))
            if d is not None and d <= 0.01:
                return k * 0.5
        return None

    def measure_recess(self, i, seat, table):
        fwd = self.fwd_of(seat, table)
        fz = self.floor_z()
        top = self.march(unreal.Vector(seat.x, seat.y, fz + 88), fwd)
        body = {h: self.march(unreal.Vector(seat.x, seat.y, fz + h), fwd) for h in (20, 40, 60, 75)}
        txt = "  ".join("Z%d:%s" % (h, "%.1f" % d if d is not None else "-") for h, d in body.items())
        rec = (min(d for d in body.values() if d is not None) - top) if (top is not None and any(d is not None for d in body.values())) else None
        log("座位 %d：SeatPoint %s TablePoint %s（前方 %s）  凳子中心→檯面邊 %s cm；→櫃身 %s  → 放腳凹槽 %s cm" % (
            i + 1, v3(seat), v3(table), v3(fwd), "%.1f" % top if top is not None else "-", txt,
            "%.1f" % rec if rec is not None else "?"))

    # ---------------------------------------------------------------- 托盤、水槽
    def slots(self):
        return list(unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.ItemStorageSlot))

    def check_slots(self, dt):
        slots = self.slots()
        if self.slot_phase == 0:
            if not slots:
                warn("找不到 ItemStorageSlot（這張地圖沒放食材格）")
                self.slot_phase = 99
                self.shoot_sink()
                return
            log("食材格 %d 個" % len(slots))
            for i, s in enumerate(slots):
                tray = s.get_editor_property("tray")
                log("  格 %d %s：托盤 %s  看得到 %s  位置 %s" % (
                    i + 1, s.get_name(), mesh_name(tray) or "（沒有模型）", safe(lambda: tray.is_visible()), v3(s.get_actor_location())))
                if mesh_name(tray) != "SM_Tray":
                    warn("格 %d 的托盤不是 SM_Tray" % (i + 1))
            self.shoot_slots(slots, "slots_empty")
            for i, s in enumerate(slots):
                item = getattr(unreal.RestaurantItem, TEST_ITEMS[i % len(TEST_ITEMS)], None)
                if item is not None:
                    s.set_stored_item(item)
            self.slot_phase = 1
            self.slot_t = 0.0
        elif self.slot_phase == 1:
            self.slot_t += dt
            if self.slot_t < 0.3:
                return
            for i, s in enumerate(slots):
                tray = s.get_editor_property("tray")
                disp = s.get_editor_property("item_display")
                (to, te), (io, ie) = bnd(tray), bnd(disp)
                tray_top = to.z + te.z
                item_bot = io.z - ie.z
                log("  格 %d 放 %s：食材底 Z %.1f  托盤頂 Z %.1f  差 %+.1f cm  食材中心離托盤中心 %.1f cm" % (
                    i + 1, str(s.get_stored_item()).split(".")[-1], item_bot, tray_top, item_bot - tray_top,
                    math.hypot(io.x - to.x, io.y - to.y)))
                if item_bot < tray_top - 2.7:
                    warn("格 %d 食材底部低於托盤底面（插進托盤）" % (i + 1))
                elif item_bot - tray_top > 3:
                    warn("格 %d 食材浮在托盤上 %.1f cm" % (i + 1, item_bot - tray_top))
            self.shoot_slots(slots, "slots_with_items")
            for s in slots:
                s.set_stored_item(unreal.RestaurantItem.NONE)
            self.slot_phase = 2
            self.shoot_sink()

    def shoot_slots(self, slots, name):
        locs = [s.get_actor_location() for s in slots]
        c = unreal.Vector(sum(p.x for p in locs) / len(locs), sum(p.y for p in locs) / len(locs), sum(p.z for p in locs) / len(locs))
        span = max(dist(p, c) for p in locs) + 30
        # 從房間中心那一側斜上方往格子看
        room = self.seats[0][1] if self.seats else unreal.Vector(0, 0, c.z)
        d = unreal.Vector(room.x - c.x, room.y - c.y, 0)
        n = math.hypot(d.x, d.y) or 1.0
        cam = unreal.Vector(c.x + d.x / n * span * 1.4, c.y + d.y / n * span * 1.4, c.z + span * 0.9)
        self.shoot(name, cam, c, fov=60.0)

    def shoot_sink(self):
        sinks = [a for a in unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.Actor) if "BP_Sink" in a.get_class().get_name()]
        if not sinks:
            warn("找不到 BP_Sink")
            return
        s = sinks[0]
        loc = s.get_actor_location()
        fw = s.get_actor_forward_vector()
        rt = s.get_actor_right_vector()
        for name, side in (("sink_front", 1.0), ("sink_front_b", -1.0)):
            cam = unreal.Vector(loc.x + fw.x * 150 * side + rt.x * 60, loc.y + fw.y * 150 * side + rt.y * 60, loc.z + 190)
            self.shoot(name, cam, unreal.Vector(loc.x, loc.y, loc.z + 75), fov=60.0)
        log("水槽 %s 位置 %s（截兩張：前／後，看哪張不是牆）" % (s.get_name(), v3(loc)))

    # ---------------------------------------------------------------- 客人
    def state_of(self, c):
        mesh = c.get_component_by_class(unreal.SkeletalMeshComponent)
        anim = safe(lambda: mesh.get_anim_instance())
        val = safe(lambda: anim.get_editor_property("State"))
        return (int(val) if val is not None else None), mesh

    def bone(self, mesh, b):
        return mesh.get_socket_location(b)

    def feet_check(self, seat_i, st, mesh, fwd):
        res = []
        for b in ("foot_l", "foot_r", "calf_l", "calf_r"):
            p = self.bone(mesh, b)
            d0 = self.counter_dist(p)
            k = None
            if b.startswith("foot"):
                for step in range(0, 41):
                    dd = self.counter_dist(vadd(p, fwd, step * 0.5))
                    if dd is not None and dd <= 0.01:
                        k = step * 0.5
                        break
            res.append((b, p, d0, k))
        for part in ("pelvis", "chest", "head", "hand_l", "hand_r", "lowerarm_l", "lowerarm_r"):
            p = self.bone(mesh, part)
            res.append((part, p, self.counter_dist(p), None))
        return res

    def log_feet(self, seat_i, st, res):
        parts = []
        for b, p, d0, k in res:
            if b.startswith("foot"):
                parts.append("%s 離櫃身 %s、往前 %s cm 碰到" % (b, "%.1f" % d0 if d0 is not None else "-",
                                                         "%.1f" % k if k is not None else ">20"))
                if d0 is not None and d0 <= 0.01:
                    warn("座位 %d %s：%s 在吧台碰撞裡面（插進櫃身）" % (seat_i + 1, STATE_NAMES.get(st, st), b))
            elif b.startswith("calf"):
                parts.append("%s %s" % (b, "%.1f" % d0 if d0 is not None else "-"))
                if d0 is not None and d0 <= 0.01:
                    warn("座位 %d %s：%s（膝蓋）插進吧台" % (seat_i + 1, STATE_NAMES.get(st, st), b))
            elif b in ("pelvis", "chest", "head") and d0 is not None and d0 <= 0.01:
                warn("座位 %d %s：%s 穿進吧台" % (seat_i + 1, STATE_NAMES.get(st, st), b))
        body = ", ".join("%s %s" % (b, "%.1f" % d0 if d0 is not None else "-") for b, p, d0, k in res
                         if b in ("pelvis", "chest", "head", "hand_l", "hand_r", "lowerarm_r"))
        log("座位 %d %s 腳：%s ｜ 離吧台碰撞：%s" % (seat_i + 1, STATE_NAMES.get(st, st), "；".join(parts), body))

    def side_shot(self, c, seat_i, st, idx):
        seat, table = self.seats[seat_i]
        fwd = self.fwd_of(seat, table)
        right = unreal.Vector(-fwd.y, fwd.x, 0)
        fz = self.floor_z()
        mid = unreal.Vector(seat.x + fwd.x * 30, seat.y + fwd.y * 30, fz + 75)
        cam = unreal.Vector(mid.x + right.x * 230, mid.y + right.y * 230, fz + 95)
        only = [c]
        for a in unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.Actor):
            if a == c or isinstance(a, unreal.Customer) or isinstance(a, unreal.Pawn):
                continue
            comps = a.get_components_by_class(unreal.PrimitiveComponent) or []
            if any(math.hypot(bnd(p)[0].x - mid.x, bnd(p)[0].y - mid.y) < 120 for p in comps):
                only.append(a)
        self.shoot("seat%d_%s_%d" % (seat_i + 1, STATE_NAMES.get(st, st), idx), cam, mid, fov=55.0, only=only)

    def handle_customer(self, c, dt):
        name = c.get_name()
        info = self.cust.get(name)
        if info is None:
            info = {"state": None, "t": 0.0, "yellow": 0.0, "served": False, "tuned": False}
            self.cust[name] = info
            # 不在玩家視野時 UE 預設會少算或不算姿勢（省效能），量到的骨頭會是舊的；檢查時強制每格都算（只改 Play 裡的複本）
            m = c.get_component_by_class(unreal.SkeletalMeshComponent)
            if m is not None:
                before = (safe(lambda: m.get_editor_property("visibility_based_anim_tick_option")),
                          safe(lambda: m.get_editor_property("enable_update_rate_optimizations")))
                safe(lambda: m.set_editor_property("visibility_based_anim_tick_option",
                                                   unreal.VisibilityBasedAnimTickOption.ALWAYS_TICK_POSE_AND_REFRESH_BONES))
                safe(lambda: m.set_editor_property("enable_update_rate_optimizations", False))
                if not getattr(self, "tick_logged", False):
                    self.tick_logged = True
                    log("客人 Mesh 原本：VisibilityBasedAnimTickOption=%s、UpdateRateOptimizations=%s → 檢查時改成每格都算" % before)
        # 坐下之後才縮短綠燈（排隊時也在計時，太早改會讓排隊的客人變紅燈離開）；點餐時才開始用新的秒數
        if not info["tuned"] and safe(lambda: c.is_seated(), False) and not safe(lambda: c.has_ordered(), True):
            info["tuned"] = True
            safe(lambda: c.set_editor_property("green_duration", GREEN_SECONDS))
            safe(lambda: c.set_editor_property("eat_duration", EAT_SECONDS))
        st, mesh = self.state_of(c)
        if st != info["state"]:
            info["state"] = st
            info["t"] = 0.0
        else:
            info["t"] += dt
        seat_i = safe(lambda: c.get_seat_index(), -1)
        if seat_i is None or seat_i < 0 or seat_i >= len(self.seats) or mesh is None:
            return
        seat, table = self.seats[seat_i]
        fwd = self.fwd_of(seat, table)
        if st in SHOTS and not safe(lambda: c.is_moving(), False):
            for idx, at in enumerate(SHOTS[st]):
                key = (seat_i, st, idx)
                if key not in self.done_shots and info["t"] >= at:
                    self.done_shots.add(key)
                    res = self.feet_check(seat_i, st, mesh, fwd)
                    self.log_feet(seat_i, st, res)
                    self.side_shot(c, seat_i, st, idx)
        if st in EAT_STATES:
            bowl = unreal.Vector(table.x, table.y, table.z + BOWL_H)
            s = self.eat_stats.setdefault((seat_i, st), {"bowl": 1e9, "head": 1e9, "zmax": -1e9, "elbow": 1e9, "n": 0,
                                                         "ubowl": 1e9, "uhead": 1e9})
            ub = self.bone(mesh, EAT_STATES[st])
            s["ubowl"] = min(s["ubowl"], dist(ub, bowl))
            s["uhead"] = min(s["uhead"], dist(ub, self.bone(mesh, "head")))
            hr = self.bone(mesh, "hand_r")
            s["bowl"] = min(s["bowl"], dist(hr, bowl))
            s["head"] = min(s["head"], dist(hr, self.bone(mesh, "head")))
            s["zmax"] = max(s["zmax"], hr.z - table.z)
            right = unreal.Vector(-fwd.y, fwd.x, 0)
            el = self.bone(mesh, "lowerarm_r")
            ch = self.bone(mesh, "chest")
            s["elbow"] = min(s["elbow"], (el.x - ch.x) * right.x + (el.y - ch.y) * right.y)
            s["n"] += 1
        # 坐著黃燈一陣子 → 自動上菜
        if st == 8:
            info["yellow"] += dt
        if not info["served"] and safe(lambda: c.is_waiting_for_food(), False) and (info["yellow"] >= YELLOW_WAIT):
            info["served"] = True
            dish = c.get_ordered_dish()
            ok1 = c.receive_item(dish)
            ok2 = c.receive_item(unreal.RestaurantItem.COFFEE) if safe(lambda: c.wants_coffee(), False) else None
            dn = getattr(dish, "name", None) or str(dish).split(".")[-1].split(":")[0]
            self.served.append((seat_i, dn, DISH_STATE.get(dn.upper(), 4)))
            log("座位 %d 自動上菜 %s → %s，咖啡 %s（應該播 State %d %s）" % (
                seat_i + 1, dn, ok1, ok2, DISH_STATE.get(dn.upper(), 4), STATE_NAMES[DISH_STATE.get(dn.upper(), 4)]))

    def report_eat(self):
        for (i, st) in sorted(self.eat_stats):
            s = self.eat_stats[(i, st)]
            log("座位 %d %s（%d 次取樣）：餐具骨頭離碗口最近 %.1f cm、離頭最近 %.1f cm；右手離碗口 %.1f、離頭 %.1f、最高到檯面上 %.1f cm；右手肘離胸中線最近 %.1f cm（>0 = 在身體右側）" % (
                i + 1, STATE_NAMES[st], s["n"], s["ubowl"], s["uhead"], s["bowl"], s["head"], s["zmax"], s["elbow"]))
        log("上過的菜：%s" % [("座位 %d" % (i + 1), d, STATE_NAMES[e]) for i, d, e in self.served])
        log("看到的吃飯動畫：%s" % sorted(set(STATE_NAMES[st] for (_, st) in self.eat_stats)))
        for st in sorted(self.utensil):
            far = self.utensil[st]
            hidden = [b for b in UTENSILS if far.get(b, 0) <= HIDDEN_CM]
            shown = [b for b in UTENSILS if far.get(b, 0) > HIDDEN_CM]
            log("State %d %s：餐具離前臂最遠 %s ｜ 藏著 %s ｜ 露出 %s" % (
                st, STATE_NAMES.get(st, st), ", ".join("%s %.1f" % (b, far.get(b, 0)) for b in UTENSILS), hidden, shown))
            expect = [EAT_STATES[st]] if st in EAT_STATES else []
            if shown != expect:
                warn("State %d %s 露出的餐具 %s（應該是 %s）" % (st, STATE_NAMES.get(st, st), shown, expect or "沒有"))

    def seg_dist(self, p, a, b):
        ab = unreal.Vector(b.x - a.x, b.y - a.y, b.z - a.z)
        ap = unreal.Vector(p.x - a.x, p.y - a.y, p.z - a.z)
        l2 = ab.x * ab.x + ab.y * ab.y + ab.z * ab.z or 1.0
        t = max(0.0, min(1.0, (ap.x * ab.x + ap.y * ab.y + ap.z * ab.z) / l2))
        return dist(p, unreal.Vector(a.x + ab.x * t, a.y + ab.y * t, a.z + ab.z * t))

    def check_utensils(self, dt):
        self.utensil_t += dt
        if self.utensil_t < 0.2:
            return
        self.utensil_t = 0.0
        for c in unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.Customer):
            st, mesh = self.state_of(c)
            if st is None or mesh is None:
                continue
            a, b = self.bone(mesh, "lowerarm_r"), self.bone(mesh, "hand_r")
            rec = self.utensil.setdefault(st, {})
            for u in UTENSILS:
                d = self.seg_dist(self.bone(mesh, u), a, b)
                if d > rec.get(u, -1):
                    rec[u] = d
                    if d > HIDDEN_CM and EAT_STATES.get(st) != u and (st, u) not in self.done_shots:
                        self.done_shots.add((st, u))
                        warn("%s State %d %s：%s 露出來（離前臂 %.1f cm）" % (c.get_name(), st, STATE_NAMES.get(st, st), u, d))

    # ---------------------------------------------------------------- tick
    def tick(self, dt):
        try:
            sub = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
            world = sub.get_game_world()
            if world is None:
                if self.world_name:
                    self.report_eat()
                    log("==== Play 結束（截圖在 %s）====" % SHOT_DIR)
                self.world_name = None
                self.world = None
                return
            if world.get_name() != self.world_name:
                self.world_name = world.get_name()
                self.on_new_world(world)
            self.clock += dt
            if self.slot_phase < 2 and self.clock > 1.0:
                self.check_slots(dt)
            for c in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Customer):
                self.handle_customer(c, dt)
            self.check_utensils(dt)
        except Exception as e:
            unreal.log_warning(TAG + "出錯：%s" % e)


def main():
    old = getattr(builtins, KEY, None)
    if old is not None:
        unreal.unregister_slate_post_tick_callback(old)
        mon = getattr(builtins, "_rayyo_play1211", None)
        if mon is not None and mon.world is not None:
            mon.report_eat()
        setattr(builtins, KEY, None)
        safe(editor_capture_remove)
        log("已關閉。地圖不要存檔（關 UE 時 L_Restaurant 選 Don't Save）")
        return
    if not os.path.isdir(SHOT_DIR):
        os.makedirs(SHOT_DIR)
    editor_capture_add()
    mon = Checker()
    setattr(builtins, KEY, unreal.register_slate_post_tick_callback(mon.tick))
    builtins._rayyo_play1211 = mon
    log("已開啟：按 Play 開始自動檢查（再輸入同一行關閉）。截圖存到 " + SHOT_DIR)


main()
