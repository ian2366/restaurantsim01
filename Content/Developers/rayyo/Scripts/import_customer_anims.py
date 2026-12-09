"""
rayyo：客人動畫更新（批次 customer-v2，UE 5.8 Python）

- 用 customer-v2/A_Angry.fbx 覆寫 /Game/Art/Characters/Customer/A_Angry
  直接匯入到同一個路徑（replace_existing），FBX 匯入器會沿用原本的 AnimSequence 物件，
  所以 ABP_Customer 等引用不用改、也不會產生 Redirector（效果等於 Reimport with New File）。
- 新增 /Game/Art/Characters/Customer/A_SitAngry（坐著生氣：舉拳、搥吧台兩下）
- 只動 /Game/Art/Characters/Customer/。沒有警告才存檔，而且只存這兩個資源（不 Save All）。

Output Log（Cmd）：
    py "D:/rayyo/restaurantsim01/Content/Developers/rayyo/Scripts/import_customer_anims.py"
素材不在 D:/rayyo/art_src 時加 --src "E:/xxx/art_src"（這個資料夾底下要有 customer-v2/）
"""
import os
import sys

import unreal

SRC = "D:/rayyo/art_src"
if "--src" in sys.argv:
    SRC = sys.argv[sys.argv.index("--src") + 1]
BASE = os.path.join(SRC, "customer-v2")
DST = "/Game/Art/Characters/Customer"
SKELETON = DST + "/SK_Customer_Skeleton"
FBX_UNIFORM_SCALE = 100.0  # 和 import_art_phase1.py 一樣（Blender 公尺 → 舊版 FBX 匯入器）
ANIMS = {"A_Angry": 41, "A_SitAngry": 41}  # 名稱: 幀數（30 fps）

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


def import_anim(name, skeleton):
    src = os.path.join(BASE, name + ".fbx")
    if not os.path.isfile(src):
        raise FileNotFoundError("找不到 " + src)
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
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", src)
    task.set_editor_property("destination_path", DST)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    task.set_editor_property("options", ui)
    with LegacyFbxImporter():
        tools.import_asset_tasks([task])
    return [str(p) for p in task.get_editor_property("imported_object_paths")]


def main():
    skeleton = eal.load_asset(SKELETON)
    if skeleton is None:
        raise RuntimeError("找不到骨架 " + SKELETON)
    expected_new = set(DST + "/" + n for n in ANIMS if not eal.does_asset_exist(DST + "/" + n))
    before = list_dst()
    done = []
    for name, frames in ANIMS.items():
        target = DST + "/" + name
        existed = eal.does_asset_exist(target)
        if existed:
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
        done.append(target)
    extra = list_dst() - before - expected_new
    if extra:
        warn("Customer 資料夾多出預期以外的資源（沒有刪）：%s" % sorted(extra))
    refs = [str(r) for r in eal.find_package_referencers_for_asset(DST + "/A_Angry", False)]
    if not any("ABP_Customer" in r for r in refs):
        warn("ABP_Customer 沒有引用 A_Angry，請打開 AnimGraph 檢查 Angry 那個 Sequence Player")
    if WARN:
        log("沒有存檔。%d 個警告：%s" % (len(WARN), WARN))
        return
    for p in done:
        eal.save_asset(p, only_if_is_dirty=False)
        log("已存檔 " + p)
    log("完成，沒有警告")


main()
