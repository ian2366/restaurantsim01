"""
建立測試用的 BP_Customer_rayyoTest（繼承 ian 的 BP_Customer，不改原檔）。
裝上 SK_Customer、ABP_Customer、MI_Customer_A~D，用來在 Play 時檢查客人動畫。

在 UE 的 Output Log（Cmd）輸入：
    py "D:/rayyo/restaurantsim01/Content/Developers/rayyo/Scripts/create_customer_test_bp.py"

已經存在就不重建，只重新套用設定。
"""

import unreal

ART = "/Game/Art/Characters/Customer"
PARENT = "/Game/Systems/BP_Customer"
FOLDER = "/Game/Developers/rayyo/Test"
NAME = "BP_Customer_rayyoTest"

eal = unreal.EditorAssetLibrary


def log(msg):
    unreal.log("[CustomerTest] " + msg)


def err(msg):
    unreal.log_error("[CustomerTest] " + msg)


def set_first(obj, names, value):
    """依序嘗試屬性名稱（不同 UE 版本名稱不同），回傳成功的名稱。"""
    for n in names:
        try:
            obj.set_editor_property(n, value)
            return n
        except Exception:
            continue
    return None


def gather_components(bp):
    """這個藍圖裡所有元件（含繼承來的），回傳 [(變數名稱, 元件)]。"""
    result = []
    sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
    lib = unreal.SubobjectDataBlueprintFunctionLibrary
    for h in sds.k2_gather_subobject_data_for_blueprint(bp):
        data = lib.get_data(h)
        try:
            obj = lib.get_object_for_blueprint(data, bp)
        except Exception:
            obj = lib.get_object(data)
        if isinstance(obj, unreal.ActorComponent):
            result.append((str(lib.get_variable_name(data)), obj))
    return result


def find_mesh_template(bp):
    """找到 Character 繼承來的 Mesh 元件（在這個藍圖裡的版本）。"""
    try:
        for _, obj in gather_components(bp):
            if isinstance(obj, unreal.SkeletalMeshComponent):
                return obj
    except Exception as e:
        err("SubobjectDataSubsystem 失敗，改用 CDO：%s" % e)
    cdo = unreal.get_default_object(bp.generated_class())
    return cdo.get_editor_property("mesh")


def hide_placeholders(bp):
    """BP_Customer 裡 ian 的暫用圓柱（Static Mesh 元件 Cylinder）會把模型包住：只在測試藍圖裡隱藏。
    碰撞保留：出拳、凝視、光線可能是打在這根圓柱上，關掉會跟正式的 BP_Customer 行為不一樣。"""
    for name, obj in gather_components(bp):
        if isinstance(obj, unreal.StaticMeshComponent) and name.startswith("Cylinder"):
            obj.set_editor_property("visible", False)
            obj.set_editor_property("hidden_in_game", True)
            log("已隱藏暫用圓柱（碰撞保留）：" + name)


def main():
    parent_bp = eal.load_asset(PARENT)
    mesh = eal.load_asset(ART + "/SK_Customer")
    abp = eal.load_asset(ART + "/ABP_Customer")
    mats = [eal.load_asset(ART + "/MI_Customer_" + c) for c in "ABCD"]
    if not parent_bp or not mesh or not abp or None in mats:
        err("找不到需要的資源（BP_Customer / SK_Customer / ABP_Customer / MI_Customer_A~D）")
        return

    path = FOLDER + "/" + NAME
    if eal.does_asset_exist(path):
        bp = eal.load_asset(path)
        log("已存在，重新套用設定：" + path)
    else:
        factory = unreal.BlueprintFactory()
        factory.set_editor_property("parent_class", parent_bp.generated_class())
        bp = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, FOLDER, None, factory)
        if bp is None:
            err("建立失敗")
            return
        log("已建立：" + path)

    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    cdo = unreal.get_default_object(bp.generated_class())

    # 膠囊半高 → Mesh 往下移，腳才會踩在地上
    half = cdo.get_editor_property("capsule_component").get_unscaled_capsule_half_height()

    comp = find_mesh_template(bp)
    used = set_first(comp, ["skeletal_mesh_asset", "skeletal_mesh"], mesh)
    if not used:
        err("無法設定 Skeletal Mesh")
        return
    comp.set_editor_property("animation_mode", unreal.AnimationMode.ANIMATION_BLUEPRINT)
    comp.set_editor_property("anim_class", abp.generated_class())
    comp.set_editor_property("relative_location", unreal.Vector(0.0, 0.0, -half))
    comp.set_editor_property("relative_rotation", unreal.Rotator(roll=0.0, pitch=0.0, yaw=-90.0))

    cdo.set_editor_property("body_materials", mats)

    hide_placeholders(bp)

    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    eal.save_asset(path, only_if_is_dirty=False)

    # 讀回來確認
    comp = find_mesh_template(bp)
    cdo = unreal.get_default_object(bp.generated_class())
    got_mesh = comp.get_editor_property(used)
    got_anim = comp.get_editor_property("anim_class")
    log("Mesh = %s" % (got_mesh.get_name() if got_mesh else "None"))
    log("Anim Class = %s" % (got_anim.get_name() if got_anim else "None"))
    log("Location = %s  Rotation = %s" % (comp.get_editor_property("relative_location"),
                                         comp.get_editor_property("relative_rotation")))
    log("BodyMaterials = %d 個" % len(cdo.get_editor_property("body_materials")))
    log("膠囊半高 = %.1f" % half)
    log("已存檔")


main()
