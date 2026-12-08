"""
rayyo 美術 Phase 1 匯入腳本（UE 5.8 Python）

依序匯入：
  1. 色票 + 16 個道具模型 + M_Art_Palette + 拖把 Socket_Grip
  2. 客人角色（SK_Customer + 8 段動畫）+ 4 張配色貼圖 + M_Customer + MI_Customer_A~D
  3. 16 個圖示
  4. 特效貼圖（漫畫字 EN / JP、血漬與煙霧）

只會寫入 /Game/Art/ 底下（rayyo 的區塊）。可以重複執行：匯入會覆蓋同名資源，
材質已存在就沿用不重建。

在 UE 的 Output Log（下方 Cmd 選 Cmd）輸入：
    py "D:/rayyo/restaurantsim01/Content/Developers/rayyo/Scripts/import_art_phase1.py"
只跑某幾步：
    py "D:/rayyo/restaurantsim01/Content/Developers/rayyo/Scripts/import_art_phase1.py" --steps 1 2
素材不在 D:/rayyo/art_src 時：
    py "...import_art_phase1.py" --src "E:/somewhere/art_src"
"""

import os
import re
import sys

import unreal

# ---------------------------------------------------------------- 路徑設定
DEFAULT_SRC = "D:/rayyo/art_src"

DST_ROOT = "/Game/Art"
DST_TEXTURES = DST_ROOT + "/Textures"
DST_ICONS = DST_ROOT + "/Textures/Icons"
DST_PROPS = DST_ROOT + "/Props"
DST_MATERIALS = DST_ROOT + "/Materials"
DST_CUSTOMER = DST_ROOT + "/Characters/Customer"
DST_FX_COMIC = DST_ROOT + "/FX/Comic"
DST_FX_COMIC_JP = DST_ROOT + "/FX/Comic/JP"
DST_FX_BLOOD = DST_ROOT + "/FX/Blood"

PROPS = [
    "SM_CleanBowl", "SM_DirtyBowl",
    "SM_EggFriedRice", "SM_BeefBrisketRice", "SM_SauceStirFryMeat", "SM_Salad",
    "SM_CoffeeCup",
    "SM_Ing_Egg", "SM_Ing_Scallion", "SM_Ing_Rice", "SM_Ing_Meat", "SM_Ing_Sauce", "SM_Ing_Vegetable",
    "SM_Ing_ChoppedScallion", "SM_Ing_WashedVegetable",
    "SM_Mop",
]

ICONS = [
    "Egg", "Scallion", "Rice", "Meat", "Sauce", "Vegetable",
    "ChoppedScallion", "WashedVegetable", "Coffee",
    "EggFriedRice", "BeefBrisketRice", "SauceStirFryMeat", "Salad",
    "DirtyBowl", "CleaningTool", "CleanBowl",
]

CUSTOMER_VARIANTS = ["A", "B", "C", "D"]
CUSTOMER_ANIMS = ["A_Idle", "A_Walk", "A_SitDown", "A_SitIdle", "A_Eat", "A_StandUp", "A_Angry", "A_KnockedOut"]

COMIC_EN = ["T_FX_Comic_POW_4x4", "T_FX_Comic_BAM_4x4", "T_FX_Comic_Pa_4x4", "T_FX_Comic_Peng_4x4"]
COMIC_JP = ["T_FX_Comic_Don_4x4", "T_FX_Comic_Baki_4x4", "T_FX_Comic_Doka_4x4", "T_FX_Comic_Boko_4x4"]
BLOOD = ["T_BloodStain_1", "T_BloodStain_2", "T_BloodStain_3",
         "T_FX_BloodSplat_4x4", "T_FX_Poof_4x4", "T_FX_CleanSparkle_4x4"]

MOP_GRIP_HEIGHT_CM = 110.0

# Blender 匯出的 FBX 單位是公尺；舊版 FBX 匯入器不換算，Scale 1 會變成 1/100。
# （第一次匯入時拖把只有 1.3 cm、客人 1.6 cm，所以這裡固定乘 100。）
FBX_UNIFORM_SCALE = 100.0

# 匯入後用來檢查比例的預期高度（cm）與容許誤差
EXPECTED_HEIGHT_CM = {"SM_Mop": 130.0}
CUSTOMER_HEIGHT_CM = 158.0
HEIGHT_TOLERANCE = 0.15

# ---------------------------------------------------------------- 共用工具
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary

WARNINGS = []
CREATED = []


def log(msg):
    unreal.log("[ArtImport] " + msg)


def warn(msg):
    WARNINGS.append(msg)
    unreal.log_warning("[ArtImport] " + msg)


def require_file(path):
    if not os.path.isfile(path):
        raise FileNotFoundError("找不到來源檔：" + path)
    return path


def assert_own_path(dst):
    # 保險：只准寫入 rayyo 的 /Game/Art/
    if not (dst == DST_ROOT or dst.startswith(DST_ROOT + "/")):
        raise RuntimeError("拒絕寫入 rayyo 區塊以外的路徑：" + dst)


def import_file(src, dst_path, dst_name=None, options=None):
    assert_own_path(dst_path)
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", require_file(src))
    task.set_editor_property("destination_path", dst_path)
    if dst_name:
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
    for p in paths:
        CREATED.append(p)
    return paths


def load(path):
    obj = eal.load_asset(path)
    if obj is None:
        warn("載入失敗：" + path)
    return obj


def clean_before_import(asset_path):
    """重新匯入前刪掉舊資源，避免殘留舊比例的碰撞或骨架。
    只有在沒有被 /Game/Art 以外的資源引用時才刪；有人引用就保留，改用覆蓋匯入。"""
    assert_own_path(asset_path.rsplit("/", 1)[0])
    if not eal.does_asset_exist(asset_path):
        return True
    refs = [str(r) for r in eal.find_package_referencers_for_asset(asset_path, False)]
    outside = [r for r in refs if not r.startswith(DST_ROOT + "/")]
    if outside:
        warn("%s 已被 %s 引用，不刪除，直接覆蓋匯入" % (asset_path, ", ".join(outside)))
        return False
    eal.delete_asset(asset_path)
    return True


def check_height(label, actual_cm, expected_cm):
    if abs(actual_cm - expected_cm) > expected_cm * HEIGHT_TOLERANCE:
        warn("%s 高度 %.1f cm，預期約 %.0f cm，比例可能不對" % (label, actual_cm, expected_cm))
    else:
        log("%s 高度 %.1f cm（預期 %.0f）OK" % (label, actual_cm, expected_cm))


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


# ---------------------------------------------------------------- 貼圖設定
def apply_texture_settings(tex_path, nearest=False, no_mips=False, ui=False, effects=False, srgb=True):
    tex = load(tex_path)
    if tex is None:
        return None
    tex.set_editor_property("srgb", srgb)
    if nearest:
        tex.set_editor_property("filter", unreal.TextureFilter.TF_NEAREST)
    if no_mips:
        tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    if ui:
        # UserInterface2D (RGBA)
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
        tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    if effects:
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
        tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_EFFECTS)
    return tex


def import_texture(src, dst_path, **settings):
    name = os.path.splitext(os.path.basename(src))[0]
    import_file(src, dst_path, name)
    return apply_texture_settings(dst_path + "/" + name, **settings)


# ---------------------------------------------------------------- 材質
def get_or_create(name, folder, asset_class, factory):
    assert_own_path(folder)
    path = folder + "/" + name
    if eal.does_asset_exist(path):
        log("已存在，沿用：" + path)
        return load(path), False
    obj = asset_tools.create_asset(name, folder, asset_class, factory)
    CREATED.append(path)
    return obj, True


def build_simple_material(name, folder, texture, roughness, param_name=None):
    mat, is_new = get_or_create(name, folder, unreal.Material, unreal.MaterialFactoryNew())
    if mat is None or not is_new:
        return mat
    if param_name:
        tex_node = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -500, 0)
        tex_node.set_editor_property("parameter_name", param_name)
    else:
        tex_node = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -500, 0)
    tex_node.set_editor_property("texture", texture)
    mel.connect_material_property(tex_node, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)

    rough = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -300, 250)
    rough.set_editor_property("r", roughness)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)

    mel.recompile_material(mat)
    return mat


# ---------------------------------------------------------------- Step 1：色票 + 道具
def step1_props(src):
    log("===== Step 1：色票與道具模型 =====")
    palette = import_texture(os.path.join(src, "props-v1", "T_Art_Palette.png"), DST_TEXTURES,
                             nearest=True, no_mips=True, srgb=True)
    mat = build_simple_material("M_Art_Palette", DST_MATERIALS, palette, 0.8)

    sms = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)

    for name in PROPS:
        clean_before_import(DST_PROPS + "/" + name)

    with LegacyFbxImporter():
        for name in PROPS:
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
            data.set_editor_property("auto_generate_collision", True)
            try:
                data.set_editor_property("build_nanite", False)
            except Exception:
                pass
            import_file(os.path.join(src, "props-v1", "fbx", name + ".fbx"), DST_PROPS, name, ui)

    # 不管匯入器有沒有吃設定，匯入後再強制套一次
    for name in PROPS:
        mesh = load(DST_PROPS + "/" + name)
        if mesh is None:
            continue

        try:
            ns = mesh.get_editor_property("nanite_settings")
            if ns.get_editor_property("enabled"):
                ns.set_editor_property("enabled", False)
                sms.set_nanite_settings(mesh, ns, True)
        except Exception as e:
            warn("%s 無法關閉 Nanite：%s" % (name, e))

        try:
            sms.set_generate_lightmap_uv(mesh, True)
        except Exception as e:
            warn("%s 無法設定 Lightmap UV：%s" % (name, e))

        if name == "SM_Mop":
            # 拖把細長，方塊會把握把包成粗方柱，改用凸包（握把 1 塊 + 拖把頭數塊）
            sms.remove_collisions(mesh)
            sms.set_convex_decomposition_collisions(mesh, 6, 16, 100000)
            log("SM_Mop 使用凸包碰撞（%d 個）" % sms.get_convex_collision_count(mesh))
        elif sms.get_simple_collision_count(mesh) == 0:
            sms.add_simple_collisions(mesh, unreal.ScriptCollisionShapeType.BOX)
            log("%s 匯入後沒有碰撞，已補一個 Box 碰撞" % name)

        if mat is not None:
            for i in range(len(mesh.get_editor_property("static_materials"))):
                mesh.set_material(i, mat)

        if name in EXPECTED_HEIGHT_CM:
            box = mesh.get_bounding_box()
            check_height(name, box.max.z - box.min.z, EXPECTED_HEIGHT_CM[name])

    mop = load(DST_PROPS + "/SM_Mop")
    if mop is not None and mop.find_socket("Socket_Grip") is None:
        sock = unreal.StaticMeshSocket(mop)
        sock.set_editor_property("socket_name", "Socket_Grip")
        sock.set_editor_property("relative_location", unreal.Vector(0.0, 0.0, MOP_GRIP_HEIGHT_CM))
        mop.add_socket(sock)
        log("SM_Mop 加上 Socket_Grip（Z = %.0f cm）" % MOP_GRIP_HEIGHT_CM)


# ---------------------------------------------------------------- Step 2：客人
def step2_customer(src):
    log("===== Step 2：客人角色與動畫 =====")
    base = os.path.join(src, "customer-v1")

    textures = {}
    for v in CUSTOMER_VARIANTS:
        textures[v] = import_texture(os.path.join(base, "textures", "T_Customer_%s.png" % v), DST_CUSTOMER,
                                     nearest=True, no_mips=True, srgb=True)

    m_customer = build_simple_material("M_Customer", DST_CUSTOMER, textures["A"], 0.85, param_name="Body")

    instances = {}
    for v in CUSTOMER_VARIANTS:
        mi, is_new = get_or_create("MI_Customer_" + v, DST_CUSTOMER, unreal.MaterialInstanceConstant,
                                   unreal.MaterialInstanceConstantFactoryNew())
        if mi is None:
            continue
        if is_new:
            mel.set_material_instance_parent(mi, m_customer)
            mel.set_material_instance_texture_parameter_value(mi, "Body", textures[v])
        instances[v] = mi

    # 先清掉舊的模型、骨架、物理資產和動畫（沒有被別人引用才刪），避免舊比例殘留
    # 依引用順序刪：動畫 → 模型 → 物理資產 → 骨架
    order = ["AnimSequence", "SkeletalMesh", "PhysicsAsset", "Skeleton"]
    old = []
    for path in eal.list_assets(DST_CUSTOMER, recursive=False, include_folder=False):
        data = eal.find_asset_data(path)
        cls = str(data.asset_class_path.asset_name)
        if cls in order:
            old.append((order.index(cls), str(data.package_name)))
    for _, pkg in sorted(old):
        clean_before_import(pkg)

    with LegacyFbxImporter():
        ui = unreal.FbxImportUI()
        ui.set_editor_property("import_mesh", True)
        ui.set_editor_property("import_as_skeletal", True)
        ui.set_editor_property("import_animations", True)
        ui.set_editor_property("import_materials", False)
        ui.set_editor_property("import_textures", False)
        ui.set_editor_property("create_physics_asset", True)
        ui.set_editor_property("automated_import_should_detect_type", False)
        ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
        ui.get_editor_property("skeletal_mesh_import_data").set_editor_property("import_uniform_scale", FBX_UNIFORM_SCALE)
        anim = ui.get_editor_property("anim_sequence_import_data")
        anim.set_editor_property("import_uniform_scale", FBX_UNIFORM_SCALE)
        anim.set_editor_property("animation_length", unreal.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME)
        import_file(os.path.join(base, "SK_Customer.fbx"), DST_CUSTOMER, "SK_Customer", ui)

    sk = load(DST_CUSTOMER + "/SK_Customer")
    if sk is not None:
        b = sk.get_bounds()
        check_height("SK_Customer", b.box_extent.z * 2.0, CUSTOMER_HEIGHT_CM)
    if sk is not None and "A" in instances:
        # 陣列裡的 struct 取出來是複本，要改完重新組成清單再寫回去
        new_mats = []
        for m in sk.get_editor_property("materials"):
            m.set_editor_property("material_interface", instances["A"])
            new_mats.append(m)
        sk.set_editor_property("materials", new_mats)
        for m in sk.get_editor_property("materials"):
            if m.get_editor_property("material_interface") != instances["A"]:
                warn("SK_Customer 的材質沒有成功換成 MI_Customer_A，請手動設定")

    # 匯入器會把動畫取名成 SK_Customer_Anim_<Take>，改回 README 的 A_Idle 等名稱
    found = set()
    for path in eal.list_assets(DST_CUSTOMER, recursive=False, include_folder=False):
        data = eal.find_asset_data(path)
        if str(data.asset_class_path.asset_name) != "AnimSequence":
            continue
        name = str(data.asset_name)
        m = re.search(r"(A_[A-Za-z]+)$", name)
        if not m or m.group(1) not in CUSTOMER_ANIMS:
            warn("無法對應的動畫：" + name)
            continue
        target = m.group(1)
        found.add(target)
        if name != target:
            if eal.does_asset_exist(DST_CUSTOMER + "/" + target):
                # 不自動刪掉舊的 A_*：別人的 ABP 可能已經引用它
                warn("%s 已存在，新匯入的 %s 沒有改名，請手動決定要留哪一個" % (target, name))
                continue
            eal.rename_asset(DST_CUSTOMER + "/" + name, DST_CUSTOMER + "/" + target)
    missing = [a for a in CUSTOMER_ANIMS if a not in found]
    if missing:
        warn("缺少動畫：" + ", ".join(missing))


# ---------------------------------------------------------------- Step 3：圖示
def step3_icons(src):
    log("===== Step 3：16 個圖示 =====")
    for item in ICONS:
        import_texture(os.path.join(src, "props-v1", "icons", "T_Icon_%s.png" % item), DST_ICONS,
                       no_mips=True, ui=True, srgb=True)


# ---------------------------------------------------------------- Step 4：特效貼圖
def step4_fx(src):
    log("===== Step 4：特效貼圖 =====")
    for name in COMIC_EN:
        import_texture(os.path.join(src, "fx-comic-v1", name + ".png"), DST_FX_COMIC, effects=True, srgb=True)
    for name in COMIC_JP:
        import_texture(os.path.join(src, "fx-comic-v1", "jp", name + ".png"), DST_FX_COMIC_JP, effects=True, srgb=True)
    for name in BLOOD:
        import_texture(os.path.join(src, "fx-blood-v1", name + ".png"), DST_FX_BLOOD, effects=True, srgb=True)


# ---------------------------------------------------------------- 主程式
STEPS = {1: step1_props, 2: step2_customer, 3: step3_icons, 4: step4_fx}


def parse_args(argv):
    src, steps = DEFAULT_SRC, [1, 2, 3, 4]
    i = 0
    while i < len(argv):
        if argv[i] == "--src" and i + 1 < len(argv):
            src = argv[i + 1]
            i += 2
        elif argv[i] == "--steps":
            steps = []
            i += 1
            while i < len(argv) and argv[i].isdigit():
                steps.append(int(argv[i]))
                i += 1
        else:
            i += 1
    return src.replace("\\", "/"), steps


def main():
    src, steps = parse_args(sys.argv[1:])
    if not os.path.isdir(src):
        unreal.log_error("[ArtImport] 找不到素材資料夾：" + src)
        return
    log("素材來源：%s，執行步驟：%s" % (src, steps))

    for s in steps:
        if s not in STEPS:
            warn("沒有第 %d 步，略過" % s)
            continue
        try:
            STEPS[s](src)
        except Exception as e:
            unreal.log_error("[ArtImport] 第 %d 步失敗：%s" % (s, e))
            raise

    eal.save_directory(DST_ROOT, only_if_is_dirty=True, recursive=True)

    log("===== 完成：%d 個資源 =====" % len(CREATED))
    if WARNINGS:
        unreal.log_warning("[ArtImport] 有 %d 個警告：" % len(WARNINGS))
        for w in WARNINGS:
            unreal.log_warning("[ArtImport]   - " + w)
    else:
        log("沒有警告")


main()
