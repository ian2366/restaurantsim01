"""
rayyo 美術批次匯入腳本（UE 5.8 Python）

讀素材資料夾裡的 manifest.json，把模型、貼圖、材質、Socket 一次匯入 /Game/Art/。
12/8 之後的美術批次（cups-v1、appliances-v1、kit-v1…）都用這支，不用每批再寫一支。

在 UE 的 Output Log（下方 Cmd 選 Cmd）輸入：
    py "D:/rayyo/restaurantsim01/Content/Developers/rayyo/Scripts/import_art_batch.py" cups-v1
一次匯入多批：
    py ".../import_art_batch.py" cups-v1 appliances-v1 kit-v1
素材不在 D:/rayyo/art_src 時：
    py ".../import_art_batch.py" --src "E:/somewhere/art_src" cups-v1

只會寫入 /Game/Art/ 底下（rayyo 的區塊）。可以重複執行：同名資源覆蓋匯入，材質已存在就沿用。

manifest.json 格式（每批一份，放在批次資料夾根目錄）：
{
  "palette": "T_Art_Palette.png",                      # 選填：重新匯入共用色票（舊顏色位置不變）
  "textures": [{"file": "buttons/T_Button_Egg.png", "dst": "/Game/Art/Textures/Buttons", "preset": "world"}],
  "face_materials": [{"name": "MI_Button_Egg", "dst": "/Game/Art/Materials/Faces", "texture": "/Game/Art/Textures/Buttons/T_Button_Egg"}],
  "meshes": [{"file": "fbx/SM_Fridge.fbx", "dst": "/Game/Art/Kitchen", "collision": "ucx",
              "lightmap_res": 128, "lightmap_uv": 1, "height_cm": 190,
              "slots": {"M_ButtonFace": "/Game/Art/Materials/Faces/MI_Button_Egg"},
              "sockets": [{"name": "Socket_Btn_Egg", "loc": [38.3, 36.67, 165.5], "rot": [0, 0, 0]}]}]
}
collision：ucx = 用 FBX 裡的 UCX_ 碰撞（沒有就補 Box）、box = 一個 Box、none = 不要碰撞
lightmap_uv：1 = FBX 有第二組 UV（UVLightmap），用它當 Lightmap 來源（12/9 起的批次）；沒寫 = 由 UV0 產生（舊批次）
"""

import json
import os
import sys

import unreal

DEFAULT_SRC = "D:/rayyo/art_src"
DST_ROOT = "/Game/Art"
PALETTE_DST = "/Game/Art/Textures"
PALETTE_MAT = "/Game/Art/Materials/M_Art_Palette"
FACE_PARENT = "/Game/Art/Materials/M_Art_Face"
FBX_UNIFORM_SCALE = 100.0   # Blender 匯出單位是公尺，舊版 FBX 匯入器不換算
HEIGHT_TOLERANCE = 0.1

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
WARNINGS = []
CREATED = []


def log(msg):
    unreal.log("[ArtBatch] " + msg)


def warn(msg):
    WARNINGS.append(msg)
    unreal.log_warning("[ArtBatch] " + msg)


def assert_own_path(dst):
    if not (dst == DST_ROOT or dst.startswith(DST_ROOT + "/")):
        raise RuntimeError("拒絕寫入 rayyo 區塊以外的路徑：" + dst)


def import_file(src, dst_path, dst_name, options=None):
    assert_own_path(dst_path)
    if not os.path.isfile(src):
        raise FileNotFoundError("找不到來源檔：" + src)
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", src)
    task.set_editor_property("destination_path", dst_path)
    task.set_editor_property("destination_name", dst_name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    if options is not None:
        task.set_editor_property("options", options)
    asset_tools.import_asset_tasks([task])
    paths = list(task.get_editor_property("imported_object_paths") or [])
    if not paths:
        warn("匯入失敗或沒有產生資源：" + src)
    CREATED.extend(paths)
    return paths


def load(path):
    obj = eal.load_asset(path)
    if obj is None:
        warn("載入失敗：" + path)
    return obj


class LegacyFbxImporter(object):
    """暫時關掉 Interchange 的 FBX 匯入，讓 FbxImportUI 的設定生效，結束後還原。"""
    CVAR = "Interchange.FeatureFlags.Import.FBX"

    def __enter__(self):
        try:
            self.prev = unreal.SystemLibrary.get_console_variable_bool_value(self.CVAR)
        except Exception:
            self.prev = True
        unreal.SystemLibrary.execute_console_command(None, self.CVAR + " 0")
        return self

    def __exit__(self, *exc):
        unreal.SystemLibrary.execute_console_command(None, "%s %d" % (self.CVAR, 1 if self.prev else 0))
        return False


# ---------------------------------------------------------------- 貼圖
def import_texture(src, dst, preset):
    name = os.path.splitext(os.path.basename(src))[0]
    import_file(src, dst, name)
    tex = load(dst + "/" + name)
    if tex is None:
        return None
    tex.set_editor_property("srgb", True)
    if preset == "palette":
        tex.set_editor_property("filter", unreal.TextureFilter.TF_NEAREST)
        tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    elif preset == "ui":
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
        tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
        tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    else:  # world：貼在模型表面的圖（按鈕、菜單板），保留 mip
        tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
    return tex


# ---------------------------------------------------------------- 材質
def get_or_create(path, asset_class, factory):
    folder, name = path.rsplit("/", 1)
    assert_own_path(folder)
    if eal.does_asset_exist(path):
        return load(path), False
    obj = asset_tools.create_asset(name, folder, asset_class, factory)
    CREATED.append(path)
    return obj, True


def face_parent_material():
    """M_Art_Face：貼圖參數 Face → Base Color，再加一點自發光（Glow，預設 0.25），暗的廚房也看得清楚。"""
    mat, is_new = get_or_create(FACE_PARENT, unreal.Material, unreal.MaterialFactoryNew())
    if mat is None or not is_new:
        return mat
    tex = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -600, 0)
    tex.set_editor_property("parameter_name", "Face")
    default_tex = load("/Game/Art/Textures/T_Art_Palette")
    if default_tex is not None:
        tex.set_editor_property("texture", default_tex)
    mel.connect_material_property(tex, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    glow = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -600, 300)
    glow.set_editor_property("parameter_name", "Glow")
    glow.set_editor_property("default_value", 0.25)
    mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -300, 200)
    mel.connect_material_expressions(tex, "RGB", mul, "A")
    mel.connect_material_expressions(glow, "", mul, "B")
    mel.connect_material_property(mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    rough = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -300, 400)
    rough.set_editor_property("r", 0.6)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(mat)
    return mat


def make_face_instance(path, texture_path):
    parent = face_parent_material()
    mi, is_new = get_or_create(path, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    tex = load(texture_path)
    if mi is None or parent is None or tex is None:
        return None
    mel.set_material_instance_parent(mi, parent)
    mel.set_material_instance_texture_parameter_value(mi, "Face", tex)
    return mi


# ---------------------------------------------------------------- 模型
def fbx_options():
    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", True)
    ui.set_editor_property("import_as_skeletal", False)
    ui.set_editor_property("import_animations", False)
    ui.set_editor_property("import_materials", False)
    ui.set_editor_property("import_textures", False)
    ui.set_editor_property("automated_import_should_detect_type", False)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
    data = ui.get_editor_property("static_mesh_import_data")
    data.set_editor_property("import_uniform_scale", FBX_UNIFORM_SCALE)
    data.set_editor_property("combine_meshes", True)
    data.set_editor_property("generate_lightmap_u_vs", True)
    data.set_editor_property("auto_generate_collision", False)   # 用 FBX 裡的 UCX_，下面再檢查
    try:
        data.set_editor_property("build_nanite", False)
    except Exception:
        pass
    return ui


COLLISION_KINDS = (("box_elems", "Box"), ("convex_elems", "Convex"),
                   ("sphyl_elems", "Capsule"), ("sphere_elems", "Sphere"))


def collision_counts(mesh):
    """直接讀 BodySetup 的簡單碰撞，回傳 {"Box": n, "Convex": n, ...}。"""
    counts = {}
    try:
        agg = mesh.get_editor_property("body_setup").get_editor_property("agg_geom")
        for key, label in COLLISION_KINDS:
            counts[label] = len(agg.get_editor_property(key) or [])
    except Exception:
        pass
    return counts


def collision_count(mesh, sms):
    return max(sms.get_simple_collision_count(mesh), sum(collision_counts(mesh).values()))


def collision_summary(mesh):
    parts = ["%s×%d" % (k, n) for k, n in collision_counts(mesh).items() if n]
    return ", ".join(parts) or "沒有碰撞"


def verify_collisions(meshes):
    """存檔前再看一次：ucx 的模型同時有補上的 Box 和 UCX 的 Convex → 警告（碰撞重複）。"""
    for spec in meshes:
        if spec.get("collision", "ucx") != "ucx":
            continue
        name = os.path.splitext(os.path.basename(spec["file"]))[0]
        mesh = load(spec["dst"] + "/" + name)
        if mesh is None:
            continue
        c = collision_counts(mesh)
        if c.get("Box") and c.get("Convex"):
            warn("%s 碰撞重複（%s）：刪掉這個 .uasset 後重新匯入" % (name, collision_summary(mesh)))


def finish_mesh(spec, palette_mat):
    name = os.path.splitext(os.path.basename(spec["file"]))[0]
    path = spec["dst"] + "/" + name
    mesh = load(path)
    if mesh is None:
        return
    sms = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)

    # 碰撞要在改 Nanite／Lightmap 之前處理：那兩個設定會讓 UE 在背景重建模型，
    # 重建中途讀碰撞會讀到 0 個，誤以為沒有 UCX 又補一個 Box（12/9 appliances-v1 的 Box＋Convex 重複）。
    mode = spec.get("collision", "ucx")
    if mode == "none":
        sms.remove_collisions(mesh)
    elif mode == "box":
        sms.remove_collisions(mesh)
        sms.add_simple_collisions(mesh, unreal.ScriptCollisionShapeType.BOX)
    elif collision_count(mesh, sms) == 0:
        sms.add_simple_collisions(mesh, unreal.ScriptCollisionShapeType.BOX)
        warn("%s 沒有讀到 UCX 碰撞，已補一個 Box" % name)
    log("%s 碰撞：%s（%s）" % (name, mode, collision_summary(mesh)))

    try:
        ns = mesh.get_editor_property("nanite_settings")
        if ns.get_editor_property("enabled"):
            ns.set_editor_property("enabled", False)
            sms.set_nanite_settings(mesh, ns, True)
    except Exception as e:
        warn("%s 無法關閉 Nanite：%s" % (name, e))
    # Lightmap：UV0 是色票 UV（每個面縮成一個點），不能拿來產生 Lightmap UV，Static 燈會烘成全黑（#32）。
    # 12/9 起 FBX 帶第二組 UV「UVLightmap」，manifest 寫 "lightmap_uv": 1 → 用 UV1 當來源重新排版到 UV1。
    try:
        src_uv = int(spec.get("lightmap_uv", 0))
        if src_uv >= 1:
            n_uv = sms.get_num_uv_channels(mesh, 0)
            if n_uv < 2:
                warn("%s 只有 %d 組 UV，FBX 可能是舊版（沒有 UVLightmap）" % (name, n_uv))
            bs = sms.get_lod_build_settings(mesh, 0)
            bs.set_editor_property("generate_lightmap_u_vs", True)
            bs.set_editor_property("src_lightmap_index", 1)
            bs.set_editor_property("dst_lightmap_index", 1)
            sms.set_lod_build_settings(mesh, 0, bs)
        else:
            sms.set_generate_lightmap_uv(mesh, True)
        mesh.set_editor_property("light_map_coordinate_index", 1)
        mesh.set_editor_property("light_map_resolution", int(spec.get("lightmap_res", 64)))
        if src_uv >= 1:
            log("%s Lightmap：UV1（來源 UV1，%d px）" % (name, int(spec.get("lightmap_res", 64))))
    except Exception as e:
        warn("%s 無法設定 Lightmap：%s" % (name, e))

    # 材質：依 FBX 的材質槽名稱套用；沒指定的槽一律用 M_Art_Palette
    slots = spec.get("slots", {})
    statics = mesh.get_editor_property("static_materials")
    for i, sm in enumerate(statics):
        slot = str(sm.get_editor_property("material_slot_name"))
        target = None
        for key, mat_path in slots.items():
            if slot.startswith(key):
                target = load(mat_path)
        if target is None:
            target = palette_mat
        if target is not None:
            mesh.set_material(i, target)

    # Socket（UE 座標，公分）
    for s in spec.get("sockets", []):
        old = mesh.find_socket(s["name"])
        if old is not None:
            mesh.remove_socket(old)
        sock = unreal.StaticMeshSocket(mesh)
        sock.set_editor_property("socket_name", s["name"])
        sock.set_editor_property("relative_location", unreal.Vector(*s["loc"]))
        r = s.get("rot", [0, 0, 0])
        sock.set_editor_property("relative_rotation", unreal.Rotator(roll=r[0], pitch=r[1], yaw=r[2]))
        mesh.add_socket(sock)
    if spec.get("sockets"):
        log("%s 加上 %d 個 Socket" % (name, len(spec["sockets"])))

    if "height_cm" in spec:
        box = mesh.get_bounding_box()
        h = box.max.z - box.min.z
        exp = float(spec["height_cm"])
        if abs(h - exp) > exp * HEIGHT_TOLERANCE:
            warn("%s 高度 %.1f cm，預期 %.0f cm，比例可能不對" % (name, h, exp))
        else:
            log("%s 高度 %.1f cm OK" % (name, h))


def run_batch(src_root, batch):
    base = os.path.join(src_root, batch)
    man_path = os.path.join(base, "manifest.json")
    if not os.path.isfile(man_path):
        raise FileNotFoundError("找不到 " + man_path)
    with open(man_path, "r", encoding="utf-8") as f:
        man = json.load(f)
    log("===== 批次 %s =====" % batch)

    if man.get("palette"):
        import_texture(os.path.join(base, man["palette"]), PALETTE_DST, "palette")
        log("色票 T_Art_Palette 已更新")
    palette_mat = load(PALETTE_MAT)
    if palette_mat is None:
        warn("找不到 M_Art_Palette，請先跑 import_art_phase1.py 第 1 步")

    for t in man.get("textures", []):
        import_texture(os.path.join(base, t["file"]), t["dst"], t.get("preset", "world"))
    for fm in man.get("face_materials", []):
        make_face_instance(fm["dst"] + "/" + fm["name"], fm["texture"])

    meshes = man.get("meshes", [])
    with LegacyFbxImporter():
        for spec in meshes:
            name = os.path.splitext(os.path.basename(spec["file"]))[0]
            import_file(os.path.join(base, spec["file"]), spec["dst"], name, fbx_options())
    for spec in meshes:
        finish_mesh(spec, palette_mat)
    verify_collisions(meshes)


def main():
    argv = sys.argv[1:]
    src, batches, i = DEFAULT_SRC, [], 0
    while i < len(argv):
        if argv[i] == "--src" and i + 1 < len(argv):
            src = argv[i + 1]
            i += 2
        else:
            batches.append(argv[i])
            i += 1
    src = src.replace("\\", "/")
    if not batches:
        unreal.log_error("[ArtBatch] 請指定批次名稱，例如 cups-v1")
        return
    for b in batches:
        run_batch(src, b)
    eal.save_directory(DST_ROOT, only_if_is_dirty=True, recursive=True)
    log("===== 完成：%d 個資源 =====" % len(CREATED))
    if WARNINGS:
        unreal.log_warning("[ArtBatch] 有 %d 個警告：" % len(WARNINGS))
        for w in WARNINGS:
            unreal.log_warning("[ArtBatch]   - " + w)
    else:
        log("沒有警告")


main()
