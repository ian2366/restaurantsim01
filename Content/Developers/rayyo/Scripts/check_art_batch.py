"""
唯讀檢查：照 manifest.json 列出每個匯入資源的數據，寫進 Output Log（[ArtCheck]）。不改、不存任何資源。
    py "D:/rayyo/restaurantsim01/Content/Developers/rayyo/Scripts/check_art_batch.py" cups-v1
"""
import json
import os
import sys

import unreal

SRC = "D:/rayyo/art_src"
eal = unreal.EditorAssetLibrary


def log(msg):
    unreal.log("[ArtCheck] " + msg)


def name_of(path):
    return os.path.splitext(os.path.basename(path))[0]


def collision_info(mesh):
    body = mesh.get_editor_property("body_setup")
    if body is None:
        return "無 BodySetup"
    agg = body.get_editor_property("agg_geom")
    parts = []
    for key, label in (("box_elems", "Box"), ("convex_elems", "Convex"),
                       ("sphyl_elems", "Capsule"), ("sphere_elems", "Sphere")):
        n = len(agg.get_editor_property(key) or [])
        if n:
            parts.append("%s×%d" % (label, n))
    boxes = []
    for b in agg.get_editor_property("box_elems") or []:
        c = b.get_editor_property("center")
        boxes.append("中心(%.0f,%.0f,%.0f) 尺寸(%.0f,%.0f,%.0f)" % (
            c.x, c.y, c.z, b.get_editor_property("x"), b.get_editor_property("y"), b.get_editor_property("z")))
    for i, cv in enumerate(agg.get_editor_property("convex_elems") or []):
        try:
            eb = cv.get_editor_property("elem_box")
            boxes.append("Convex%d 範圍 X %.0f～%.0f  Y %.0f～%.0f  Z %.0f～%.0f" % (
                i, eb.min.x, eb.max.x, eb.min.y, eb.max.y, eb.min.z, eb.max.z))
        except Exception:
            try:
                vs = cv.get_editor_property("vertex_data") or []
                if vs:
                    boxes.append("Convex%d 範圍 X %.0f～%.0f  Y %.0f～%.0f  Z %.0f～%.0f" % (
                        i, min(v.x for v in vs), max(v.x for v in vs), min(v.y for v in vs),
                        max(v.y for v in vs), min(v.z for v in vs), max(v.z for v in vs)))
            except Exception:
                pass
    return (", ".join(parts) or "沒有碰撞"), boxes


def mesh_sockets(mesh, expected):
    """StaticMesh.Sockets 是 protected：用 GetSocketsByTag("")（沒標籤的全部）＋ FindSocket（manifest 裡的名稱）。"""
    found = {}
    try:
        for s in mesh.get_sockets_by_tag("") or []:
            found[str(s.get_editor_property("socket_name"))] = s
    except Exception:
        pass
    for name in expected:
        if name not in found:
            s = mesh.find_socket(name)
            if s:
                found[name] = s
    return found


def check_mesh(path, expected_sockets=()):
    mesh = eal.load_asset(path)
    if not isinstance(mesh, unreal.StaticMesh):
        log("❌ 找不到模型 " + path)
        return
    box = mesh.get_bounding_box()
    mn, mx = box.min, box.max
    log("%s  寬X %.1f  深Y %.1f  高Z %.1f  最低點Z %.1f  最高點Z %.1f  中心XY (%.1f, %.1f)" % (
        name_of(path), mx.x - mn.x, mx.y - mn.y, mx.z - mn.z, mn.z, mx.z, (mx.x + mn.x) / 2, (mx.y + mn.y) / 2))
    info = collision_info(mesh)
    if isinstance(info, tuple):
        log("  碰撞：" + info[0])
        for b in info[1]:
            log("    " + (b if b.startswith("Convex") else "Box " + b))
    else:
        log("  碰撞：" + info)
    sockets = mesh_sockets(mesh, expected_sockets)
    missing = [n for n in expected_sockets if n not in sockets]
    if sockets or expected_sockets:
        log("  Socket（%d）：%s" % (len(sockets), ", ".join(
            "%s(%.1f,%.1f,%.1f)" % (n, s.get_editor_property("relative_location").x,
                                    s.get_editor_property("relative_location").y,
                                    s.get_editor_property("relative_location").z) for n, s in sockets.items())))
    if missing:
        log("  ❌ manifest 有但模型沒有的 Socket：" + ", ".join(missing))
    for i, sm in enumerate(mesh.get_editor_property("static_materials") or []):
        mi = sm.get_editor_property("material_interface")
        log("  材質槽 %d %s = %s" % (i, sm.get_editor_property("material_slot_name"),
                                    mi.get_name() if mi else "None"))


def check_texture(path):
    tex = eal.load_asset(path)
    if not isinstance(tex, unreal.Texture):
        log("❌ 找不到貼圖 " + path)
        return
    w = h = "?"
    try:
        w, h = tex.blueprint_get_size_x(), tex.blueprint_get_size_y()
    except Exception:
        pass
    log("%s  %sx%s  壓縮=%s  sRGB=%s  LODGroup=%s" % (
        name_of(path), w, h, str(tex.get_editor_property("compression_settings")).split(".")[-1],
        tex.get_editor_property("srgb"), str(tex.get_editor_property("lod_group")).split(".")[-1]))


def check_material(path):
    mi = eal.load_asset(path)
    if mi is None:
        log("❌ 找不到材質 " + path)
        return
    parent = safe_parent(mi)
    texs = []
    try:
        for p in mi.get_editor_property("texture_parameter_values") or []:
            v = p.get_editor_property("parameter_value")
            texs.append("%s=%s" % (p.get_editor_property("parameter_info").get_editor_property("name"),
                                   v.get_name() if v else "None"))
    except Exception:
        pass
    log("%s  父材質=%s  貼圖=%s" % (name_of(path), parent, ", ".join(texs) or "-"))


def safe_parent(mi):
    try:
        p = mi.get_editor_property("parent")
        return p.get_name() if p else "None"
    except Exception:
        return "-"


def list_dir(d):
    assets = sorted(name_of(a) for a in eal.list_assets(d, recursive=False, include_folder=False))
    log("資料夾 %s：%d 個：%s" % (d, len(assets), ", ".join(assets)))


def main():
    for batch in sys.argv[1:]:
        with open(os.path.join(SRC, batch, "manifest.json"), encoding="utf-8") as f:
            m = json.load(f)
        log("===== 檢查 %s =====" % batch)
        dirs = set()
        for t in m.get("textures", []):
            check_texture(t["dst"] + "/" + name_of(t["file"]))
            dirs.add(t["dst"])
        for fm in m.get("face_materials", []):
            check_material(fm["dst"] + "/" + fm["name"])
            dirs.add(fm["dst"])
        for me in m.get("meshes", []):
            check_mesh(me["dst"] + "/" + name_of(me["file"]),
                       [s["name"] for s in me.get("sockets", [])])
            dirs.add(me["dst"])
        for d in sorted(dirs):
            list_dir(d)
        log("===== 檢查完 %s =====" % batch)


main()
