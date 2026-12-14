"""
rayyo：女性客人 SK_Customer_F 匯入（批次 customer-f-v1，#50，UE 5.8 Python）

- art_src/customer-f-v1/SK_Customer_F.fbx → /Game/Art/Characters/Customer/SK_Customer_F（只有模型、不帶動畫）
- 骨架指定 SK_Customer_Skeleton：骨頭名稱、階層、靜止姿勢都跟 SK_Customer 一模一樣（含 3 根餐具骨頭），
  所以 ABP_Customer 和全部動畫直接共用，骨架不會被改到。
- 材質欄位 M_Customer → MI_Customer_A（色票格子跟 SK_Customer 一樣，MI_Customer_A~D 都能直接用）
- Physics Asset 指向 SK_Customer_PhysicsAsset（同一副骨架，共用就好）
- 只動 /Game/Art/Characters/Customer/。沒有警告才存檔，只存 SK_Customer_F（骨架沒變就不存）。

Output Log（Cmd）：
    py "D:/rayyo/restaurantsim01/Content/Developers/rayyo/Scripts/import_customer_f.py"
素材不在 D:/rayyo/art_src 時加 --src "E:/xxx/art_src"（底下要有 customer-f-v1/）
"""
import os
import sys

import unreal

SRC = "D:/rayyo/art_src"
if "--src" in sys.argv:
    SRC = sys.argv[sys.argv.index("--src") + 1]
BASE = os.path.join(SRC, "customer-f-v1")
DST = "/Game/Art/Characters/Customer"
SKELETON = DST + "/SK_Customer_Skeleton"
MESH = DST + "/SK_Customer_F"
MALE = DST + "/SK_Customer"
PHYS = DST + "/SK_Customer_PhysicsAsset"
DEFAULT_MI = DST + "/MI_Customer_A"
FBX_UNIFORM_SCALE = 100.0
HEIGHT_CM = 161.7

eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
WARN = []


def log(m):
    unreal.log("[CustF] " + m)


def warn(m):
    WARN.append(m)
    unreal.log_warning("[CustF] " + m)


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


def main():
    src = os.path.join(BASE, "SK_Customer_F.fbx")
    if not os.path.isfile(src):
        raise FileNotFoundError("找不到 " + src)
    skeleton = eal.load_asset(SKELETON)
    if skeleton is None:
        raise RuntimeError("找不到骨架 " + SKELETON)
    existed = eal.does_asset_exist(MESH)
    if existed:
        log("SK_Customer_F 已存在，覆寫（引用不變）")
    before = list_dst()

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

    task = unreal.AssetImportTask()
    task.set_editor_property("filename", src)
    task.set_editor_property("destination_path", DST)
    task.set_editor_property("destination_name", "SK_Customer_F")
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    task.set_editor_property("options", ui)
    with LegacyFbxImporter():
        tools.import_asset_tasks([task])
    log("匯入結果：%s" % [str(p) for p in task.get_editor_property("imported_object_paths")])

    sk = eal.load_asset(MESH)
    if sk is None or sk.get_class().get_name() != "SkeletalMesh":
        warn("SK_Customer_F 匯入後不是 SkeletalMesh")
        return finish(before, existed)
    if sk.get_editor_property("skeleton") != skeleton:
        warn("SK_Customer_F 的骨架不是 SK_Customer_Skeleton（匯入器可能新建了一個），請貼給 Claude")
    h = sk.get_bounds().box_extent.z * 2.0
    log("SK_Customer_F 高度 %.1f cm（預期約 %.1f，跟 SK_Customer 一樣）" % (h, HEIGHT_CM))
    if abs(h - HEIGHT_CM) > 8:
        warn("高度 %.1f cm 不對，比例可能錯了" % h)
    male = eal.load_asset(MALE)
    if male is not None:
        hm = male.get_bounds().box_extent.z * 2.0
        log("對照 SK_Customer 高度 %.1f cm" % hm)

    mi = eal.load_asset(DEFAULT_MI)
    mats = sk.get_editor_property("materials")
    new = []
    for m in mats:
        m.set_editor_property("material_interface", mi)
        new.append(m)
    sk.set_editor_property("materials", new)
    log("材質欄位：%s → MI_Customer_A" % [str(m.get_editor_property("material_slot_name")) for m in new])
    if len(new) != 1:
        warn("材質欄位應該只有 1 個（M_Customer），現在有 %d 個" % len(new))

    phys = eal.load_asset(PHYS)
    if phys is not None:
        sk.set_editor_property("physics_asset", phys)
        log("Physics Asset → SK_Customer_PhysicsAsset")
    else:
        warn("找不到 SK_Customer_PhysicsAsset，Physics Asset 沒設")
    return finish(before, existed)


def finish(before, existed):
    expected = set() if existed else {MESH}
    extra = list_dst() - before - expected
    if extra:
        warn("Customer 資料夾多出預期以外的資源（沒有刪）：%s" % sorted(extra))
    if WARN:
        log("沒有存檔。%d 個警告：%s" % (len(WARN), WARN))
        return
    eal.save_asset(MESH, only_if_is_dirty=False)
    log("已存檔 " + MESH)
    log("完成，沒有警告")


main()
