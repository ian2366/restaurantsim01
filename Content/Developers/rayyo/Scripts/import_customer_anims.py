"""
rayyo：客人模型／動畫更新（批次 customer-v3，#46，UE 5.8 Python）

會依照 art_src/customer-v3/ 裡「有哪些檔案」決定做哪些事，沒有的就跳過：
1. textures/T_Customer_A~D.png → 覆寫 /Game/Art/Characters/Customer/T_Customer_A~D
   （第 13 格多了湯匙、叉子用的金屬灰，其他格子沒變；匯入後重設 Nearest、No Mipmaps）
2. SK_Customer.fbx → 覆寫 /Game/Art/Characters/Customer/SK_Customer（只有模型，不帶動畫）
   多了 3 根餐具骨頭 utensil_spoon / utensil_chopsticks / utensil_fork（掛在右前臂），
   會合併進 SK_Customer_Skeleton。平常餐具藏在前臂裡，舊的 9 段動畫看不到。
3. A_Eat.fbx（湯匙）、A_Eat_Chopsticks.fbx（筷子）、A_Eat_Fork.fbx（叉子）
   直接匯入到同一個路徑（replace_existing），FBX 匯入器會沿用原本的 AnimSequence 物件，
   所以 ABP_Customer 等引用不用改、也不會產生 Redirector（效果等於 Reimport with New File）。
- 只動 /Game/Art/Characters/Customer/。沒有警告才存檔，而且只存上面這些資源和骨架（不 Save All）。

Output Log（Cmd）：
    py "D:/rayyo/restaurantsim01/Content/Developers/rayyo/Scripts/import_customer_anims.py"
素材不在 D:/rayyo/art_src 時加 --src "E:/xxx/art_src"（這個資料夾底下要有 customer-v3/）
"""
import os
import sys

import unreal

SRC = "D:/rayyo/art_src"
if "--src" in sys.argv:
    SRC = sys.argv[sys.argv.index("--src") + 1]
BASE = os.path.join(SRC, "customer-v3")
DST = "/Game/Art/Characters/Customer"
SKELETON = DST + "/SK_Customer_Skeleton"
MESH = DST + "/SK_Customer"
FBX_UNIFORM_SCALE = 100.0  # 和 import_art_phase1.py 一樣（Blender 公尺 → 舊版 FBX 匯入器）
CUSTOMER_HEIGHT_CM = 161.0
ANIMS = {"A_Eat": 46, "A_Eat_Chopsticks": 46, "A_Eat_Fork": 46}  # 名稱: 關鍵影格數（30 fps）
UTENSIL_BONES = {"A_Eat": "utensil_spoon", "A_Eat_Chopsticks": "utensil_chopsticks", "A_Eat_Fork": "utensil_fork"}

eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
WARN = []


def log(m):
    unreal.log("[CustAnim] " + m)


def warn(m):
    WARN.append(m)
    unreal.log_warning("[CustAnim] " + m)


class LegacyFbxImporter(object):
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


def list_dst():
    return set(p.split(".")[0] for p in eal.list_assets(DST, recursive=True, include_folder=False))


def run_task(src, name, options=None):
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", src)
    task.set_editor_property("destination_path", DST)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    if options is not None:
        task.set_editor_property("options", options)
    with LegacyFbxImporter():
        tools.import_asset_tasks([task])
    return [str(p) for p in task.get_editor_property("imported_object_paths")]


# ---------------------------------------------------------------- 1. 貼圖
def import_textures(done):
    for v in "ABCD":
        name = "T_Customer_" + v
        src = os.path.join(BASE, "textures", name + ".png")
        if not os.path.isfile(src):
            continue
        log("%s 匯入結果：%s" % (name, run_task(src, name) or "（空）"))
        tex = eal.load_asset(DST + "/" + name)
        if tex is None or tex.get_class().get_name() != "Texture2D":
            warn("%s 匯入後不是 Texture2D" % name)
            continue
        tex.set_editor_property("filter", unreal.TextureFilter.TF_NEAREST)
        tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        done.append(DST + "/" + name)


# ---------------------------------------------------------------- 2. 模型（加餐具骨頭）
def import_mesh(skeleton, done):
    src = os.path.join(BASE, "SK_Customer.fbx")
    if not os.path.isfile(src):
        return
    sk_old = eal.load_asset(MESH)
    old_mats = [m.get_editor_property("material_interface") for m in sk_old.get_editor_property("materials")] if sk_old else []
    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", True)
    ui.set_editor_property("import_as_skeletal", True)
    ui.set_editor_property("import_animations", False)
    ui.set_editor_property("import_materials", False)
    ui.set_editor_property("import_textures", False)
    ui.set_editor_property("create_physics_asset", False)
    ui.set_editor_property("automated_import_should_detect_type", False)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
    ui.set_editor_property("skeleton", skeleton)
    ui.get_editor_property("skeletal_mesh_import_data").set_editor_property("import_uniform_scale", FBX_UNIFORM_SCALE)
    log("SK_Customer 匯入結果：%s" % (run_task(src, "SK_Customer", ui) or "（空）"))
    sk = eal.load_asset(MESH)
    if sk is None or sk.get_class().get_name() != "SkeletalMesh":
        warn("SK_Customer 匯入後不是 SkeletalMesh")
        return
    if sk.get_editor_property("skeleton") != skeleton:
        warn("SK_Customer 的骨架不是 SK_Customer_Skeleton（匯入器可能新建了一個骨架），請貼給 Claude")
    h = sk.get_bounds().box_extent.z * 2.0
    log("SK_Customer 高度 %.1f cm（預期約 %.0f，含舉起的餐具不會超過）" % (h, CUSTOMER_HEIGHT_CM))
    if abs(h - CUSTOMER_HEIGHT_CM) > 8:
        warn("SK_Customer 高度 %.1f cm 不對，比例可能錯了" % h)
    # 材質欄位：照匯入前的設定放回去（預設 MI_Customer_A）
    mats = sk.get_editor_property("materials")
    if old_mats and len(mats) == len(old_mats):
        new = []
        for m, old in zip(mats, old_mats):
            m.set_editor_property("material_interface", old)
            new.append(m)
        sk.set_editor_property("materials", new)
    log("SK_Customer 材質：%s" % [str(m.get_editor_property("material_interface").get_name()) if m.get_editor_property("material_interface") else None
                                 for m in sk.get_editor_property("materials")])
    done.append(MESH)
    done.append(SKELETON)


# ---------------------------------------------------------------- 3. 動畫
def import_anim(name, skeleton):
    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", False)
    ui.set_editor_property("import_as_skeletal", True)
    ui.set_editor_property("import_animations", True)
    ui.set_editor_property("import_materials", False)
    ui.set_editor_property("import_textures", False)
    ui.set_editor_property("create_physics_asset", False)
    ui.set_editor_property("automated_import_should_detect_type", False)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_ANIMATION)
    ui.set_editor_property("skeleton", skeleton)
    anim = ui.get_editor_property("anim_sequence_import_data")
    anim.set_editor_property("import_uniform_scale", FBX_UNIFORM_SCALE)
    anim.set_editor_property("animation_length", unreal.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME)
    return run_task(os.path.join(BASE, name + ".fbx"), name, ui)


def main():
    if not os.path.isdir(BASE):
        raise FileNotFoundError("找不到 " + BASE)
    skeleton = eal.load_asset(SKELETON)
    if skeleton is None:
        raise RuntimeError("找不到骨架 " + SKELETON)
    anims = {n: f for n, f in ANIMS.items() if os.path.isfile(os.path.join(BASE, n + ".fbx"))}
    expected_new = set(DST + "/" + n for n in anims if not eal.does_asset_exist(DST + "/" + n))
    before = list_dst()
    done = []
    import_textures(done)
    import_mesh(skeleton, done)
    has_utensils = os.path.isfile(os.path.join(BASE, "SK_Customer.fbx"))
    for name, frames in anims.items():
        target = DST + "/" + name
        if eal.does_asset_exist(target):
            refs = [str(r) for r in eal.find_package_referencers_for_asset(target, False)]
            log("%s 已存在，直接覆寫（引用不變）：%s" % (name, refs or "（無引用）"))
        imported = import_anim(name, skeleton)
        log("%s 匯入結果：%s" % (name, imported or "（空）"))
        if not eal.does_asset_exist(target):
            warn("%s 匯入後不在 %s（匯入器可能取了別的名字，見上一行），沒有改名，請貼給 Claude" % (name, target))
            continue
        seq = eal.load_asset(target)
        if seq.get_class().get_name() != "AnimSequence":
            warn("%s 不是 AnimSequence（%s）" % (name, seq.get_class().get_name()))
            continue
        seq.set_editor_property("enable_root_motion", False)
        try:
            n = seq.get_editor_property("number_of_sampled_frames")
        except Exception:
            n = None
        length = unreal.AnimationLibrary.get_sequence_length(seq)
        log("%s 完成：長度 %.3f 秒、%s 格間隔（預期 %d 個關鍵影格 = %d 格 ≈ %.2f 秒）"
            % (name, length, n, frames, frames - 1, (frames - 1) / 30.0))
        if abs(length - (frames - 1) / 30.0) > 0.05:
            warn("%s 長度不對：%.3f 秒" % (name, length))
        if has_utensils:
            try:
                if not unreal.AnimationLibrary.does_bone_name_exist(seq, UTENSIL_BONES[name]):
                    warn("%s 的骨架裡找不到 %s（餐具骨頭沒有合併進骨架）" % (name, UTENSIL_BONES[name]))
            except AttributeError:
                log("（這個版本沒有 does_bone_name_exist，略過餐具骨頭檢查，請在 %s 預覽看右手有沒有餐具）" % name)
        done.append(target)
    extra = list_dst() - before - expected_new
    if extra:
        warn("Customer 資料夾多出預期以外的資源（沒有刪）：%s" % sorted(extra))
    refs = [str(r) for r in eal.find_package_referencers_for_asset(DST + "/A_Eat", False)]
    if not any("ABP_Customer" in r for r in refs):
        warn("ABP_Customer 沒有引用 A_Eat，請打開 AnimGraph 檢查 Eat 那個 Sequence Player")
    if WARN:
        log("沒有存檔。%d 個警告：%s" % (len(WARN), WARN))
        return
    for p in done:
        eal.save_asset(p, only_if_is_dirty=False)
        log("已存檔 " + p)
    log("完成，沒有警告")


main()
