"""
建立 rayyo 的示範地圖 /Game/Developers/rayyo/Maps/L_Rayyo_KitDemo：用 kit-v1 擺一個 6 m × 6 m 的餐廳角落給 alex 參考。
只會建立／儲存這張地圖，不動 Content/Maps/。地圖已經存在就停止（不覆蓋）。
    py "D:/rayyo/restaurantsim01/Content/Developers/rayyo/Scripts/build_kit_demo.py"

擺法照 Content/Developers/rayyo/ArtNotes/kit-v1.md：
  - 牆：軸心在一端，長度沿 +X；以 Y = 0 為中心、厚 20、高 300
  - 地板：軸心在角落，往 +X 和 -Y 延伸（所以軸心放在格子的 +Y 那一邊）
  - 家具、櫃台：軸心在底部中心，正面朝 +X
角落配置（公分）：
  y 0～200 木地板（用餐／排隊區），y 200～600 黑白格（廚房）
  左牆 x = 0：入口牆（y 0～200）、窗牆（y 200～400）、牆（y 400～600）
  後牆 y = 600：牆 ×3；牆前一排廚房櫃、層架、菜單板（朝用餐區）
  吧台 SM_Counter_Bar_100 ×3（x 150～450，y 200～390，廚房側朝 +Y），前面 3 張吧台凳
  吧台上方 2 盞吊燈（各配一顆 Point Light），入口旁排隊欄杆，角落盆栽
  沒放：天花板（擋視角）、門片 SM_Door_80（門洞位置要在 UE 裡對）
"""
import unreal

MAP = "/Game/Developers/rayyo/Maps/L_Rayyo_KitDemo"
ENV = "/Game/Art/Environment/"
eal = unreal.EditorAssetLibrary
MISSING = []


def log(msg):
    unreal.log("[KitDemo] " + msg)


def rot(yaw=0.0):
    return unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw)


def put(eas, name, x, y, z=0.0, yaw=0.0, folder="KitDemo"):
    mesh = eal.load_asset(ENV + name)
    if mesh is None:
        MISSING.append(name)
        return None
    a = eas.spawn_actor_from_object(mesh, unreal.Vector(x, y, z), rot(yaw))
    a.set_actor_label("%s_%d_%d" % (name, x, y))
    a.set_folder_path(folder)
    return a


def movable(actor, cls):
    comp = actor.get_component_by_class(cls)
    if comp:
        comp.set_mobility(unreal.ComponentMobility.MOVABLE)
    return comp


def main():
    if not MAP.startswith("/Game/Developers/rayyo/"):
        unreal.log_error("[KitDemo] 只能建在 /Game/Developers/rayyo/")
        return
    if eal.does_asset_exist(MAP):
        unreal.log_error("[KitDemo] %s 已經存在，不覆蓋。要重建請先在 Content Browser 刪掉它" % MAP)
        return
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if not les.new_level(MAP):
        unreal.log_error("[KitDemo] 建立地圖失敗")
        return
    log("已建立 " + MAP)

    # 地板：實測軸心在角落、往 +X 和 -Y 延伸（中心 (100, -100)），所以軸心放在格子的 +Y 那一邊
    for x in (0, 200, 400):
        put(eas, "SM_Floor_Wood_200", x, 200, folder="KitDemo/Floor")    # y 0～200
        put(eas, "SM_Floor_Check_200", x, 400, folder="KitDemo/Floor")   # y 200～400
        put(eas, "SM_Floor_Check_200", x, 600, folder="KitDemo/Floor")   # y 400～600

    # 左牆（x = 0，yaw 90 讓長度沿 +Y）
    put(eas, "SM_Wall_Door_200", 0, 0, yaw=90, folder="KitDemo/Wall")
    put(eas, "SM_Wall_Window_200", 0, 200, yaw=90, folder="KitDemo/Wall")
    put(eas, "SM_Wall_200", 0, 400, yaw=90, folder="KitDemo/Wall")
    # 後牆（y = 600）
    for x in (0, 200, 400):
        put(eas, "SM_Wall_200", x, 600, folder="KitDemo/Wall")
    put(eas, "SM_Wall_Pillar", 0, 600, folder="KitDemo/Wall")

    # 後牆前：廚房櫃（正面朝 -Y → yaw -90），層架、菜單板掛在牆面 y 590
    for x in (150, 250, 350, 450):
        put(eas, "SM_Counter_100", x, 545, yaw=-90, folder="KitDemo/Kitchen")
    put(eas, "SM_BackShelf_100", 150, 590, 150, yaw=-90, folder="KitDemo/Kitchen")
    put(eas, "SM_BackShelf_100", 450, 590, 150, yaw=-90, folder="KitDemo/Kitchen")
    put(eas, "SM_MenuBoard", 300, 590, 190, yaw=-90, folder="KitDemo/Kitchen")

    # 吧台：廚房側（+X）朝 +Y → yaw 90；深 190 → y 200～390
    for x in (200, 300, 400):
        put(eas, "SM_Counter_Bar_100", x, 295, yaw=90, folder="KitDemo/Bar")
        put(eas, "SM_Stool", x, 160, folder="KitDemo/Bar")

    # 吊燈（軸心在上端 = 天花板 Z 300），燈泡約 Z 226 放 Point Light
    for x in (200, 400):
        put(eas, "SM_PendantLamp", x, 295, 300, folder="KitDemo/Lights")
        pl = eas.spawn_actor_from_class(unreal.PointLight, unreal.Vector(x, 295, 222), rot())
        pl.set_actor_label("PointLight_Lamp_%d" % x)
        pl.set_folder_path("KitDemo/Lights")
        c = movable(pl, unreal.PointLightComponent)
        if c:
            c.set_editor_property("intensity", 60.0)          # 約一顆 60 W 燈泡（candela）
            c.set_editor_property("attenuation_radius", 500.0)

    # 排隊欄杆（入口旁）、盆栽
    put(eas, "SM_Stanchion", 100, 50, folder="KitDemo/Queue")
    put(eas, "SM_Stanchion", 200, 50, folder="KitDemo/Queue")
    put(eas, "SM_QueueRope_100", 100, 50, folder="KitDemo/Queue")
    put(eas, "SM_Plant", 550, 40, folder="KitDemo/Decor")

    # 環境光（全部 Movable，不用 Build Lighting）
    sun = eas.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 800),
                                     unreal.Rotator(roll=0.0, pitch=-50.0, yaw=-135.0))
    sun.set_folder_path("KitDemo/Env")
    movable(sun, unreal.DirectionalLightComponent)
    sky = eas.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 600), rot())
    sky.set_folder_path("KitDemo/Env")
    sc = movable(sky, unreal.SkyLightComponent)
    if sc:
        try:
            sc.set_editor_property("real_time_capture", True)
        except Exception:
            pass
    atm = eas.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0), rot())
    atm.set_folder_path("KitDemo/Env")
    ps = eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(300, 60, 100), rot(90))
    ps.set_folder_path("KitDemo/Env")

    if MISSING:
        unreal.log_warning("[KitDemo] 找不到這些模型（先跑 kit-v1 匯入）：" + ", ".join(sorted(set(MISSING))))
    ok = les.save_current_level()
    log("已存檔" if ok else "存檔失敗")


main()
