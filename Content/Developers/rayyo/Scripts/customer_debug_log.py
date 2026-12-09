"""
客人動畫除錯紀錄：Play 時自動把每位客人的狀態寫進 Output Log（也會寫進 Saved/Logs/restaurantsim01.log）。
先打開 L_Restaurant，在 UE 的 Output Log（Cmd）輸入一次：
    py "D:/rayyo/restaurantsim01/Content/Developers/rayyo/Scripts/customer_debug_log.py"
  → 把編輯器地圖上的 CustomerSpawner 暫時改成 BP_Customer_rayyoTest、每 3 秒一位（不存檔就不會改到檔案），
    之後每次 Play 都會記錄。
測完再輸入同一行 = 關掉紀錄並把 Spawner 改回原本的設定。地圖不要存檔。

每行開頭是 [CustDbg]：
  - Play 開始：Spawner 設定（Customer Class、Spawn Interval）、每個座位點／桌面點／排隊點的位置
  - 每位客人第一次出現：類別、Mesh、Anim Class、骨頭名稱
  - 客人狀態有變化時：ABP 的 State、IsMoving/IsSeated/IsEating/IsDead/IsLeaving、Mood、Health、
    膠囊中心高度、最低骨頭高度、骨盆高度
  - 倒地測試（KNOCKOUT_TEST）：每次 Play 自動對第一位排隊站著的客人造成 100 傷害
"""

import builtins
import unreal

TAG = "[CustDbg] "
KEY = "_rayyo_customer_debug_handle"
INTERVAL = 0.1  # 秒
KNOCKOUT_TEST = True   # 每次 Play 自動打倒一位排隊的客人（測 A_KnockedOut）
KNOCKOUT_AFTER = 3.0   # 排隊站著不動幾秒後打倒

STATE_NAMES = ["Idle", "Walk", "SitDown", "SitIdle", "Eat", "StandUp", "Angry", "KnockedOut"]


def log(msg):
    unreal.log(TAG + msg)


def v(vec):
    return "(%.0f, %.0f, %.0f)" % (vec.x, vec.y, vec.z)


def safe(fn, default=None):
    try:
        return fn()
    except Exception:
        return default


class Monitor:
    def __init__(self):
        self.world_name = None
        self.seen = {}      # actor name -> last snapshot tuple
        self.health = {}
        self.timer = 0.0
        self.clock = 0.0
        self.knocked_out = False
        self.idle_since = {}

    # ---------------------------------------------------------------- helpers
    def get_world(self):
        sub = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
        return sub.get_game_world()

    def anim_state(self, mesh):
        anim = safe(lambda: mesh.get_anim_instance())
        if anim is None:
            return None, "None"
        for name in ("State", "state"):
            val = safe(lambda: anim.get_editor_property(name))
            if val is not None:
                return int(val), anim.get_class().get_name()
        return None, anim.get_class().get_name()

    def maybe_knockout(self, c, snap):
        """倒地測試：每次 Play 只做一次。挑第一位在排隊、站著不動超過 KNOCKOUT_AFTER 秒的客人，直接給 100 傷害。"""
        if self.knocked_out:
            return
        state, moving, seated, eating, dead, leaving, mood = snap
        name = c.get_name()
        if seated or moving or dead or leaving:
            self.idle_since.pop(name, None)
            return
        self.idle_since.setdefault(name, self.clock)
        if self.clock - self.idle_since[name] < KNOCKOUT_AFTER:
            return
        self.knocked_out = True
        log("倒地測試：對 %s 造成 100 傷害" % name)
        unreal.GameplayStatics.apply_damage(c, 100.0, None, None, unreal.DamageType.static_class())

    def bone_heights(self, mesh):
        n = safe(lambda: mesh.get_num_bones(), 0)
        lowest = None
        pelvis = None
        for i in range(n):
            bone = mesh.get_bone_name(i)
            z = mesh.get_socket_location(bone).z
            if lowest is None or z < lowest[1]:
                lowest = (str(bone), z)
            low = str(bone).lower()
            if pelvis is None and ("pelvis" in low or "hip" in low):
                pelvis = (str(bone), z)
        return lowest, pelvis

    # ---------------------------------------------------------------- per world
    def on_new_world(self, world):
        self.seen.clear()
        self.health.clear()
        self.idle_since.clear()
        self.knocked_out = False
        log("==== Play 開始：%s ====" % world.get_name())
        spawners = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.CustomerSpawner)
        for sp in spawners:
            cls = safe(lambda: sp.get_editor_property("customer_class"))
            log("Spawner %s 位置 %s  CustomerClass=%s  SpawnInterval=%s" % (
                sp.get_actor_label(), v(sp.get_actor_location()),
                cls.get_name() if cls else "None",
                safe(lambda: sp.get_editor_property("spawn_interval"))))
            for i, seat in enumerate(safe(lambda: sp.get_editor_property("seats"), [])):
                sp_pt = seat.get_editor_property("seat_point")
                tb_pt = seat.get_editor_property("table_point")
                log("  座位 %d：SeatPoint %s  TablePoint %s" % (
                    i + 1,
                    v(sp_pt.get_actor_location()) if sp_pt else "None",
                    v(tb_pt.get_actor_location()) if tb_pt else "None"))
            for i, q in enumerate(safe(lambda: sp.get_editor_property("queue_points"), [])):
                if q:
                    log("  排隊點 %d：%s" % (i, v(q.get_actor_location())))

    def snapshot(self, world, c):
        mesh = c.get_component_by_class(unreal.SkeletalMeshComponent)
        state, _ = self.anim_state(mesh) if mesh else (None, "None")
        mood = str(safe(lambda: c.get_mood(), "?")).split(".")[-1]
        return (
            state,
            safe(lambda: c.is_moving()),
            safe(lambda: c.is_seated()),
            safe(lambda: c.is_eating()),
            safe(lambda: c.is_dead()),
            safe(lambda: c.is_leaving()),
            mood,
        )

    def describe_new(self, c):
        mesh = c.get_component_by_class(unreal.SkeletalMeshComponent)
        asset = None
        if mesh:
            asset = safe(lambda: mesh.get_editor_property("skeletal_mesh_asset")) or \
                safe(lambda: mesh.get_editor_property("skeletal_mesh"))
        _, anim_cls = self.anim_state(mesh) if mesh else (None, "None")
        log("新客人 %s  類別=%s  Mesh=%s  AnimInstance=%s" % (
            c.get_name(), c.get_class().get_name(),
            asset.get_name() if asset else "None", anim_cls))
        if mesh and asset:
            n = safe(lambda: mesh.get_num_bones(), 0)
            log("  骨頭（%d）：%s" % (n, ", ".join(str(mesh.get_bone_name(i)) for i in range(n))))
            log("  Mesh 相對位置 %s  旋轉 Yaw %.0f" % (
                v(mesh.get_editor_property("relative_location")),
                mesh.get_editor_property("relative_rotation").yaw))

    def log_change(self, world, c, snap):
        state, moving, seated, eating, dead, leaving, mood = snap
        state_txt = "%s %s" % (state, STATE_NAMES[state]) if isinstance(state, int) and 0 <= state < 8 else str(state)
        mesh = c.get_component_by_class(unreal.SkeletalMeshComponent)
        lowest, pelvis = self.bone_heights(mesh) if mesh else (None, None)
        capsule_z = c.get_actor_location().z
        log("%s  State=%s  Moving=%s Seated=%s Eating=%s Dead=%s Leaving=%s Mood=%s HP=%s  膠囊中心Z=%.0f  最低骨頭=%s  骨盆=%s" % (
            c.get_name(), state_txt, moving, seated, eating, dead, leaving, mood,
            safe(lambda: "%.0f" % c.get_health()),
            capsule_z,
            "%s Z=%.0f" % lowest if lowest else "-",
            "%s Z=%.0f" % pelvis if pelvis else "-"))

    # ---------------------------------------------------------------- tick
    def tick(self, dt):
        self.timer += dt
        self.clock += dt
        if self.timer < INTERVAL:
            return
        self.timer = 0.0
        try:
            world = self.get_world()
            if world is None:
                if self.world_name:
                    log("==== Play 結束 ====")
                self.world_name = None
                return
            if world.get_name() != self.world_name or self.world_name is None:
                self.world_name = world.get_name()
                self.on_new_world(world)

            alive = set()
            for c in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Customer):
                name = c.get_name()
                alive.add(name)
                if name not in self.seen:
                    self.describe_new(c)
                    self.seen[name] = None
                snap = self.snapshot(world, c)
                if snap != self.seen[name]:
                    self.seen[name] = snap
                    self.log_change(world, c, snap)
                if KNOCKOUT_TEST:
                    self.maybe_knockout(c, snap)
                hp = safe(lambda: c.get_health())
                if hp is not None and name in self.health and hp != self.health[name]:
                    log("%s 受傷：HP %.0f -> %.0f" % (name, self.health[name], hp))
                self.health[name] = hp
            for gone in [n for n in self.seen if n not in alive]:
                log("%s 消失" % gone)
                del self.seen[gone]
                self.health.pop(gone, None)
        except Exception as e:
            unreal.log_warning(TAG + "紀錄出錯：%s" % e)


# ---------------------------------------------------------------- 測試用 Spawner 設定
# 改的是「編輯器裡打開的地圖」上的 Spawner（Play 會複製一份），不存檔就不會改到檔案。
# 關掉紀錄時自動改回 BP_Customer / 原本的 Spawn Interval。
TEST_BP = "/Game/Developers/rayyo/Test/BP_Customer_rayyoTest"
ORIGINAL_BP = "/Game/Systems/BP_Customer"
TEST_INTERVAL = 3.0
ORIG_KEY = "_rayyo_customer_debug_originals"


def editor_spawners():
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
    return [a for a in actors if isinstance(a, unreal.CustomerSpawner)]


def apply_test_spawner():
    test_bp = unreal.EditorAssetLibrary.load_asset(TEST_BP)
    if not test_bp:
        unreal.log_error(TAG + "找不到 " + TEST_BP)
        return
    test_cls = test_bp.generated_class()
    originals = {}
    with unreal.ScopedEditorTransaction("rayyo: 測試客人"):
        for sp in editor_spawners():
            cls = sp.get_editor_property("customer_class")
            interval = sp.get_editor_property("spawn_interval")
            if cls == test_cls:  # 上次沒改回來
                orig_bp = unreal.EditorAssetLibrary.load_asset(ORIGINAL_BP)
                cls = orig_bp.generated_class() if orig_bp else None
                interval = 30.0 if interval == TEST_INTERVAL else interval
            originals[sp.get_path_name()] = (cls, interval)
            sp.modify()
            sp.set_editor_property("customer_class", test_cls)
            sp.set_editor_property("spawn_interval", TEST_INTERVAL)
            log("編輯器 Spawner %s：CustomerClass %s -> %s，SpawnInterval %.0f -> %.0f" % (
                sp.get_actor_label(), cls.get_name() if cls else "None", test_cls.get_name(),
                interval, TEST_INTERVAL))
    setattr(builtins, ORIG_KEY, originals)
    if not originals:
        log("目前打開的地圖沒有 CustomerSpawner（請先打開 L_Restaurant 再執行）")


def restore_spawner():
    originals = getattr(builtins, ORIG_KEY, None) or {}
    with unreal.ScopedEditorTransaction("rayyo: 還原客人"):
        for sp in editor_spawners():
            if sp.get_path_name() in originals:
                cls, interval = originals[sp.get_path_name()]
                sp.modify()
                sp.set_editor_property("customer_class", cls)
                sp.set_editor_property("spawn_interval", interval)
                log("已還原 Spawner %s：CustomerClass=%s SpawnInterval=%.0f" % (
                    sp.get_actor_label(), cls.get_name() if cls else "None", interval))
    setattr(builtins, ORIG_KEY, None)


def main():
    old = getattr(builtins, KEY, None)
    if old is not None:
        unreal.unregister_slate_post_tick_callback(old)
        setattr(builtins, KEY, None)
        restore_spawner()
        log("已關閉紀錄。地圖不要存檔（關 UE 時 L_Restaurant 選不存）")
        return
    apply_test_spawner()
    mon = Monitor()
    handle = unreal.register_slate_post_tick_callback(mon.tick)
    setattr(builtins, KEY, handle)
    builtins._rayyo_customer_debug_monitor = mon
    log("已開啟紀錄：之後每次 Play 都會記錄客人狀態（再執行一次這個腳本就關掉並還原 Spawner）")


main()
