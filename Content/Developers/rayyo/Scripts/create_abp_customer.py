"""
建立 ABP_Customer（綁 SK_Customer_Skeleton）。

在 UE 的 Output Log（Cmd）輸入：
    py "D:/rayyo/restaurantsim01/Content/Developers/rayyo/Scripts/create_abp_customer.py"

已經存在就不重建，只檢查 Target Skeleton。
"""

import unreal

FOLDER = "/Game/Art/Characters/Customer"
NAME = "ABP_Customer"
SKELETON = FOLDER + "/SK_Customer_Skeleton"
PREVIEW_MESH = FOLDER + "/SK_Customer"

eal = unreal.EditorAssetLibrary


def log(msg):
    unreal.log("[ABP] " + msg)


def main():
    path = FOLDER + "/" + NAME
    skeleton = eal.load_asset(SKELETON)
    if not isinstance(skeleton, unreal.Skeleton):
        unreal.log_error("[ABP] 找不到骨架：" + SKELETON)
        return

    if eal.does_asset_exist(path):
        abp = eal.load_asset(path)
        log("已存在，不重建：" + path)
    else:
        factory = unreal.AnimBlueprintFactory()
        factory.set_editor_property("target_skeleton", skeleton)
        factory.set_editor_property("parent_class", unreal.AnimInstance)
        try:
            factory.set_editor_property("preview_skeletal_mesh", eal.load_asset(PREVIEW_MESH))
        except Exception:
            pass
        abp = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, FOLDER, None, factory)
        if abp is None:
            unreal.log_error("[ABP] 建立失敗")
            return
        log("已建立：" + path)

    target = abp.get_editor_property("target_skeleton")
    if target == skeleton:
        log("Target Skeleton 正確：" + target.get_path_name())
    else:
        unreal.log_error("[ABP] Target Skeleton 不對：%s" % (target.get_path_name() if target else "None"))
        return

    eal.save_asset(path, only_if_is_dirty=False)
    log("已存檔")


main()
