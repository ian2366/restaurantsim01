"""
rayyo：用 Python 讀／改藍圖節點圖（UE 5.8 的 BlueprintGraphEditor）

直接執行只會「讀」，不修改、不存檔。Output Log（Cmd）：

    # 把藍圖每張圖的節點、pin 數值、連線印出來（[BPGraph]）
    py "D:/rayyo/restaurantsim01/Content/Developers/rayyo/Scripts/bp_graph_tools.py" dump /Game/Art/Characters/Customer/ABP_Customer
    py ".../bp_graph_tools.py" dump /Game/Art/Characters/Customer/ABP_Customer AnimGraph

    # 某張圖可以加哪些節點（名稱給 create_node_from_name 用），用關鍵字篩選
    py ".../bp_graph_tools.py" find /Game/Art/Characters/Customer/ABP_Customer AnimGraph A_SitAngry

要改圖時，另外寫一支腳本 import 這支，用下面的小工具（customer-v2 的 State 8 就是這樣改的）：

    import sys; sys.path.append("D:/rayyo/restaurantsim01/Content/Developers/rayyo/Scripts")
    import bp_graph_tools as g
    bp = unreal.EditorAssetLibrary.load_asset("/Game/...")
    ev = g.editor(bp, "EventGraph")
    n = g.nodes_by_name(ev)                       # 節點名稱用 dump 印出來的（例如 K2Node_Select_1）
    sel = g.add_function(ev, "KismetMathLibrary", "SelectInt", (10360, 420))
    g.set_value(g.pin(sel, "A"), "8")
    g.relink(g.pin(sel, "ReturnValue"), g.pin(n["K2Node_Select_1"], "Option 0"))
    g.compile_and_check(bp)                       # 不存檔：打開藍圖看過再自己 Save

UE 5.8 實際踩過的坑（2026-12-10，customer-v2）
- BlueprintGraphEditor 要先拿「實例」：BlueprintGraphEditor.get_graph_editor_by_name(bp, "EventGraph")，
  直接呼叫 BlueprintGraphEditor.list_all_nodes(graph) 會失敗。EdGraph 物件本身讀不到節點。
- add_node_pin 只支援 Switch、Sequence、Add 這類節點；Blend Poses by int 會回傳 False
  → 先在 UE 裡手動右鍵 Add Blend Pin，腳本再接線。
- AnimGraph 裡同一個動畫有兩種節點：Evaluate'X'（Sequence Evaluator，只停在某一格）和 Play'X'（Sequence Player）。
  要播動畫一定要選結尾是 Play'X' 的那個（add_anim_player 已經這樣做）。Compile 不會因為選錯而報錯。
- Select 節點（K2Node_Select）不好用名稱建，改用函式節點：KismetMathLibrary.SelectInt(A, B, bPickA)、
  EqualEqual_IntInt、BooleanOR，pin 名稱就是函式參數名稱，輸出叫 ReturnValue。
- 輸入 pin 已經接了線時，先 break 再接（relink 已經這樣做），不然可能會失敗或多一條線。
- 改圖前先檢查結構和預期一樣（節點在不在、接的是誰），不一樣就停；改完 compile_and_check 看有沒有錯誤節點。
- 改圖不會自動存檔；consolidate 之類的資源操作才會自己存，要小心。
"""
import sys

import unreal

BEL = unreal.BlueprintEditorLibrary
PIN = unreal.BlueprintGraphPinLibrary
BGE = unreal.BlueprintGraphEditor


def log(m):
    unreal.log("[BPGraph] " + m)


class GraphError(Exception):
    pass


# ---------------- 讀 ----------------
def editor(bp, graph_name):
    ed = BGE.get_graph_editor_by_name(bp, graph_name)
    if ed is None:
        raise GraphError("%s 沒有圖 %s（有：%s）" % (bp.get_name(), graph_name, list(BEL.list_graph_names(bp))))
    return ed


def nodes_by_name(ed):
    return dict((n.get_name(), n) for n in ed.list_all_nodes())


def title(node):
    try:
        return BEL.get_node_title(node).replace("\n", " / ")
    except Exception:
        return ""


def pin_names(node):
    return [str(PIN.get_pin_name(p)) for p in BEL.list_all_pins(node)]


def pin(node, name):
    for p in BEL.list_all_pins(node):
        if str(PIN.get_pin_name(p)) == name:
            return p
    raise GraphError("%s 找不到 pin %s（有：%s）" % (node.get_name(), name, pin_names(node)))


def links(p):
    """這個 pin 接到哪些節點（節點名稱）"""
    return [PIN.get_owning_node(o).get_name() for o in PIN.list_connected_pins(p)]


def describe_pin(p):
    d = "in " if PIN.get_pin_direction(p) == unreal.EdGraphPinDirection.EGPD_INPUT else "out"
    v = PIN.get_pin_value(p)
    to = ["%s.%s" % (PIN.get_owning_node(o).get_name(), PIN.get_pin_name(o)) for o in PIN.list_connected_pins(p)]
    return "%s %s : %s%s%s" % (d, PIN.get_pin_name(p), PIN.get_pin_type_display_string(p),
                               (" = " + v) if v else "", (" -> " + ", ".join(to)) if to else "")


def dump(bp, graph_names=None):
    for gname in graph_names or [str(x) for x in BEL.list_graph_names(bp)]:
        ed = editor(bp, gname)
        nodes = list(ed.list_all_nodes())
        log("=== %s：%d 個節點" % (gname, len(nodes)))
        for n in nodes:
            pos = BEL.get_node_pos(n)
            log("  節點 %s「%s」[%s] (%d,%d)" % (n.get_name(), title(n), n.get_class().get_name(), pos.x, pos.y))
            for p in BEL.list_all_pins(n):
                try:
                    log("    " + describe_pin(p))
                except Exception as e:
                    log("    pin 讀取失敗：%s" % e)
        log("%s 有錯誤的節點：%s" % (gname, [x.get_name() for x in ed.list_nodes_with_errors()] or "無"))


def find_nodes(ed, keyword=""):
    return [s for s in ed.list_available_nodes([]) if keyword in s]


# ---------------- 改（給其他腳本 import 用） ----------------
def connect(out_pin, in_pin):
    if not PIN.try_create_connection(out_pin, in_pin):
        raise GraphError("連線失敗：%s → %s" % (describe_pin(out_pin), describe_pin(in_pin)))


def relink(out_pin, in_pin):
    """輸入 pin 原本的線拔掉，改接 out_pin"""
    PIN.break_pin_links(in_pin)
    connect(out_pin, in_pin)


def set_value(p, value):
    if not PIN.set_pin_value(p, str(value)):
        raise GraphError("設定數值失敗：%s = %s" % (PIN.get_pin_name(p), value))


def add_function(ed, library, func, pos=(0, 0)):
    """例如 add_function(ev, "KismetMathLibrary", "SelectInt")；兩種路徑寫法都試"""
    for path in ("/Script/Engine.%s:%s" % (library, func), "/Script/Engine.%s.%s" % (library, func)):
        try:
            n = ed.add_call_function_node(path)
        except Exception:
            n = None
        if n:
            BEL.set_node_pos(n, unreal.IntPoint(int(pos[0]), int(pos[1])))
            return n
    raise GraphError("建不出函式節點 %s.%s" % (library, func))


def add_anim_player(ed, anim_name, pos=(0, 0)):
    """AnimGraph 加某段動畫的 Sequence Player（不是 Evaluator）"""
    opts = [s for s in ed.list_available_nodes([]) if s.endswith("Play'%s'" % anim_name)]
    if len(opts) != 1:
        raise GraphError("找不到唯一的 Play'%s'：%s" % (anim_name, opts))
    n = ed.create_node_from_name(opts[0], unreal.Vector2D(pos[0], pos[1]), [])
    if not n:
        raise GraphError("建立失敗：" + opts[0])
    return n


def compile_and_check(bp):
    """Compile，回傳 {圖名: [有錯誤的節點]}；不存檔"""
    BEL.compile_blueprint(bp)
    errors = {}
    for gname in [str(x) for x in BEL.list_graph_names(bp)]:
        bad = [n.get_name() for n in editor(bp, gname).list_nodes_with_errors()]
        if bad:
            errors[gname] = bad
            unreal.log_warning("[BPGraph] %s 有錯誤的節點：%s" % (gname, bad))
    log("Compile 完成，%s（沒有存檔）" % ("沒有錯誤" if not errors else "有錯誤：%s" % errors))
    return errors


# ---------------- 直接執行：只讀 ----------------
def _main(argv):
    if len(argv) < 2 or argv[0] not in ("dump", "find"):
        log("用法：dump <藍圖路徑> [圖名…]  或  find <藍圖路徑> <圖名> [關鍵字]")
        return
    bp = unreal.EditorAssetLibrary.load_asset(argv[1])
    if bp is None:
        log("找不到 " + argv[1])
        return
    if argv[0] == "dump":
        dump(bp, argv[2:] or None)
    else:
        if len(argv) < 3:
            log("find 要給圖名，例如 AnimGraph")
            return
        found = find_nodes(editor(bp, argv[2]), argv[3] if len(argv) > 3 else "")
        log("%s 可以加的節點（%d 個）：" % (argv[2], len(found)))
        for s in found:
            log("  " + s)
    log("結束（只讀，沒有修改）")


if __name__ == "__main__":
    try:
        _main(sys.argv[1:])
    except GraphError as e:
        unreal.log_error("[BPGraph] " + str(e))
