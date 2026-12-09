"""
scene-v2（#32）匯入後的檢查：結果寫進 Output Log（[SceneV2Check]），截圖存到 Saved/Screenshots/scene_v2_check/。
**不存任何資源或地圖**：跑完關 UE 時，存檔視窗一律按 Don't Save。

    py "D:/rayyo/restaurantsim01/Content/Developers/rayyo/Scripts/check_scene_v2.py"

1. 35 個模型（照 manifest）：UV 組數、UV1 是否攤開（不是擠成一點）、UV1 重疊比例、
   Light Map Coordinate Index、Build Settings 的 Src/Dst Lightmap Index、Lightmap 解析度
2. SM_Counter_Bar_100：尺寸、碰撞塊數與範圍、客人側（-X）凹槽深度
3. 打開 L_Rayyo_KitDemo（rayyo 的示範地圖，不是 Content/Maps/）：
   所有燈改 Static → Build Lighting（Preview）→ 截一張全景圖（B_static_overview.png）
"""
import json
import os

import unreal

TAG = "[SceneV2Check] "
MANIFEST = "D:/rayyo/art_src/scene-v2/manifest.json"
DEMO_MAP = "/Game/Developers/rayyo/Maps/L_Rayyo_KitDemo"
SHOT_DIR = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()),
                        "Screenshots", "scene_v2_check").replace("\\", "/")
RECESS_EXPECTED = 32.0
UV_GRID = 64

eal = unreal.EditorAssetLibrary
FAILS = []


def log(msg):
    unreal.log(TAG + msg)


def fail(msg):
    FAILS.append(msg)
    unreal.log_warning(TAG + "❌ " + msg)


def make_id(cls, i):
    try:
        return cls(i)
    except Exception:
        o = cls()
        o.set_editor_property("id_value", i)
        return o


# ---------------------------------------------------------------- 1. 模型
def uv_layout(mesh, channel):
    """回傳 (三角形數, UV 面積總和, 範圍, 覆蓋格數比例, 重疊格數比例)。面積總和 ≈ 0 表示擠成一點。"""
    md = mesh.get_static_mesh_description(0)
    n_tri = md.get_triangle_count()
    grid = {}
    area_sum = 0.0
    umin = vmin = 1e9
    umax = vmax = -1e9
    for t in range(n_tri):
        tid = make_id(unreal.TriangleID, t)
        try:
            if not md.is_triangle_valid(tid):
                continue
        except Exception:
            pass
        vis = md.get_triangle_vertex_instances(tid)
        p = [md.get_vertex_instance_uv(vi, channel) for vi in vis]
        if len(p) != 3:
            continue
        (ax, ay), (bx, by), (cx, cy) = [(q.x, q.y) for q in p]
        umin, umax = min(umin, ax, bx, cx), max(umax, ax, bx, cx)
        vmin, vmax = min(vmin, ay, by, cy), max(vmax, ay, by, cy)
        cross = (bx - ax) * (cy - ay) - (cx - ax) * (by - ay)
        area_sum += abs(cross) / 2.0
        if abs(cross) < 1e-12:
            continue
        x0 = max(0, int(min(ax, bx, cx) * UV_GRID))
        x1 = min(UV_GRID - 1, int(max(ax, bx, cx) * UV_GRID))
        y0 = max(0, int(min(ay, by, cy) * UV_GRID))
        y1 = min(UV_GRID - 1, int(max(ay, by, cy) * UV_GRID))
        for gx in range(x0, x1 + 1):
            px = (gx + 0.5) / UV_GRID
            for gy in range(y0, y1 + 1):
                py = (gy + 0.5) / UV_GRID
                w0 = (bx - ax) * (py - ay) - (by - ay) * (px - ax)
                w1 = (cx - bx) * (py - by) - (cy - by) * (px - bx)
                w2 = (ax - cx) * (py - cy) - (ay - cy) * (px - cx)
                if (w0 >= 0 and w1 >= 0 and w2 >= 0) or (w0 <= 0 and w1 <= 0 and w2 <= 0):
                    grid[(gx, gy)] = grid.get((gx, gy), 0) + 1
    hit = len(grid)
    over = sum(1 for v in grid.values() if v > 1)
    return n_tri, area_sum, (umin, umax, vmin, vmax), hit / float(UV_GRID * UV_GRID), (over / float(hit) if hit else 0.0)


def check_mesh(spec, sms):
    name = os.path.splitext(os.path.basename(spec["file"]))[0]
    path = spec["dst"] + "/" + name
    mesh = eal.load_asset(path)
    if not isinstance(mesh, unreal.StaticMesh):
        fail("%s 找不到" % path)
        return
    bad = []
    n_uv = sms.get_num_uv_channels(mesh, 0)
    if n_uv < 2:
        bad.append("UV 只有 %d 組" % n_uv)
    lmci = mesh.get_editor_property("light_map_coordinate_index")
    if lmci != 1:
        bad.append("LightMapCoordinateIndex=%d" % lmci)
    res = mesh.get_editor_property("light_map_resolution")
    if res != int(spec.get("lightmap_res", 64)):
        bad.append("Lightmap 解析度 %d（manifest %s）" % (res, spec.get("lightmap_res")))
    bs = sms.get_lod_build_settings(mesh, 0)
    gen = bs.get_editor_property("generate_lightmap_u_vs")
    src = bs.get_editor_property("src_lightmap_index")
    dst = bs.get_editor_property("dst_lightmap_index")
    if not gen or src != 1 or dst != 1:
        bad.append("BuildSettings Generate=%s Src=%d Dst=%d" % (gen, src, dst))
    uv_txt = "-"
    if n_uv >= 2:
        try:
            n_tri, area, (u0, u1, v0, v1), cover, over = uv_layout(mesh, 1)
            uv_txt = "UV1 面積 %.2f 覆蓋 %.0f%% 重疊 %.0f%% 範圍 U %.2f～%.2f V %.2f～%.2f（%d 三角形）" % (
                area, cover * 100, over * 100, u0, u1, v0, v1, n_tri)
            if area < 0.02:
                bad.append("UV1 擠成一點（面積 %.4f）" % area)
            if u0 < -0.01 or v0 < -0.01 or u1 > 1.01 or v1 > 1.01:
                bad.append("UV1 超出 0～1")
            if over > 0.05:
                bad.append("UV1 重疊 %.0f%%" % (over * 100))
        except Exception as e:
            uv_txt = "UV1 讀取失敗：%s" % e
    line = "%s  UV %d 組  LMCI %d  Src/Dst %d/%d  %dpx  %s" % (name, n_uv, lmci, src, dst, res, uv_txt)
    if bad:
        fail(line + "  → " + "；".join(bad))
    else:
        log("✅ " + line)


def collision_count(mesh):
    agg = mesh.get_editor_property("body_setup").get_editor_property("agg_geom")
    return sum(len(agg.get_editor_property(k) or []) for k in
               ("box_elems", "convex_elems", "sphyl_elems", "sphere_elems"))


def check_counter_bar():
    """UE 5.8 的 Python 讀不到 Convex 的頂點，凹槽改用模型頂點量：每 10 cm 一層，看客人側（-X）最前面在哪。"""
    mesh = eal.load_asset("/Game/Art/Environment/SM_Counter_Bar_100")
    if mesh is None:
        fail("SM_Counter_Bar_100 找不到")
        return
    b = mesh.get_bounding_box()
    log("SM_Counter_Bar_100 尺寸 X %.1f × Y %.1f × Z %.1f（X %.1f～%.1f，Z %.1f～%.1f）" % (
        b.max.x - b.min.x, b.max.y - b.min.y, b.max.z - b.min.z, b.min.x, b.max.x, b.min.z, b.max.z))
    if abs((b.max.z - b.min.z) - 90) > 1:
        fail("SM_Counter_Bar_100 高度不是 90")
    n_col = collision_count(mesh)
    if n_col != 2:
        fail("SM_Counter_Bar_100 碰撞 %d 塊（預期 2）" % n_col)
    else:
        log("✅ SM_Counter_Bar_100 碰撞 2 塊")

    md = mesh.get_static_mesh_description(0)
    bands = {}
    for i in range(md.get_vertex_count()):
        p = md.get_vertex_position(make_id(unreal.VertexID, i))
        k = int(p.z // 10)
        bands[k] = min(bands.get(k, 1e9), p.x)
    for k in sorted(bands, reverse=True):
        log("  Z %2d～%2d cm：客人側最前面 X %.1f（離邊緣 %.1f cm）" % (k * 10, k * 10 + 10, bands[k], bands[k] - b.min.x))
    body = [x for k, x in bands.items() if 4 <= k <= 7]   # Z 40～80：櫃身中段（避開檯面和腳踏桿）
    if body:
        recess = min(body) - b.min.x
        txt = "SM_Counter_Bar_100 櫃身（Z 40～80）離客人側邊緣 %.1f cm（預期 %.0f）" % (recess, RECESS_EXPECTED)
        if abs(recess - RECESS_EXPECTED) > 3:
            fail(txt)
        else:
            log("✅ " + txt)


# ---------------------------------------------------------------- 3. 示範地圖燈光
# 一口氣做完（不靠每一格畫面往下走）：開地圖 → 所有燈改 Static → Build Lighting（會卡住 UE 直到烘完）
# → 排一張全景截圖。截圖在腳本結束後的下一兩格畫面才會存檔，log 會出現 "High resolution screenshot saved"。
CAM_LOC = unreal.Vector(700, -250, 320)
CAM_TARGET = unreal.Vector(250, 350, 80)


def lighting_test():
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    log("3a. 打開 " + DEMO_MAP)
    if not les.load_level(DEMO_MAP):
        fail("打不開 " + DEMO_MAP)
        return
    log("3b. 燈改成 Static")
    changed = []
    for a in eas.get_all_level_actors():
        comp = a.get_component_by_class(unreal.LightComponentBase)
        if comp is None:
            continue
        if isinstance(comp, unreal.SkyLightComponent):
            try:
                comp.set_editor_property("real_time_capture", False)
            except Exception:
                pass
        comp.set_mobility(unreal.ComponentMobility.STATIC)
        changed.append(a.get_actor_label())
    log("    %d 盞：%s" % (len(changed), ", ".join(changed)))
    if not changed:
        fail("示範地圖裡找不到燈")
        return
    q = getattr(getattr(unreal, "LightingBuildQuality", None), "QUALITY_PREVIEW", None)
    log("3c. Build Lighting（Preview）開始，UE 會卡住一下…")
    ok = les.build_light_maps(q, True) if q is not None else les.build_light_maps()
    if ok:
        log("✅ Build Lighting 完成")
    else:
        fail("Build Lighting 失敗（看 Message Log 的 Lighting Results）")
    log("3d. 排全景截圖")
    cam = eas.spawn_actor_from_class(unreal.CameraActor, CAM_LOC,
                                     unreal.MathLibrary.find_look_at_rotation(CAM_LOC, CAM_TARGET))
    cam.set_actor_label("SceneV2Check_Cam")
    cc = cam.get_component_by_class(unreal.CameraComponent)
    cc.set_editor_property("field_of_view", 80.0)
    cc.set_editor_property("constrain_aspect_ratio", False)
    filename = SHOT_DIR + "/B_static_overview.png"
    if os.path.exists(filename):
        os.remove(filename)
    unreal.AutomationLibrary.take_high_res_screenshot(1280, 720, filename, cam)
    log("    截圖會存到 " + filename)


def summary():
    log("===== 檢查結束：%d 個問題 =====" % len(FAILS))
    for f in FAILS:
        unreal.log_warning(TAG + "  - " + f)
    log("等 log 出現 High resolution screenshot saved 再關 UE；存檔視窗請按 Don't Save（示範地圖和 BuiltData 都不要存）。")


def main():
    log("===== 開始檢查 scene-v2 =====")
    with open(MANIFEST, "r", encoding="utf-8") as f:
        man = json.load(f)
    sms = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    meshes = man.get("meshes", [])
    log("1. 模型 Lightmap 設定與 UV1（%d 個）" % len(meshes))
    for spec in meshes:
        try:
            check_mesh(spec, sms)
        except Exception as e:
            fail("%s 檢查失敗：%s" % (spec["file"], e))
    log("2. 吧台凹槽")
    try:
        check_counter_bar()
    except Exception as e:
        fail("吧台檢查失敗：%s" % e)
    log("3. 示範地圖 Static 燈光（截圖存到 %s）" % SHOT_DIR)
    if not os.path.isdir(SHOT_DIR):
        os.makedirs(SHOT_DIR)
    try:
        lighting_test()
    except Exception as e:
        fail("燈光測試中斷：%s" % e)
    summary()


main()
