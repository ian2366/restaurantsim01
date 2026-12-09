"""
rayyo 特效材質設定腳本（UE 5.8 Python）— 批次 fx-mat-v1

做什麼（只寫入 /Game/Art/，rayyo 的區塊）：
  1. 匯入 T_FX_DissolveNoise（血漬清除用的噪聲），整理已匯入的特效貼圖設定（Effects 群組、最大 1024）
  2. 建立母材質（節點全部用腳本接好）：
       M_FX_Flipbook  序列圖粒子：Translucent／Unlit，用 Particle Relative Time 自己算 4x4 格子
                      （Niagara 不用加 Sub UV 模組，粒子壽命 = 播完一輪）
       M_FX_Comic     打擊漫畫字：同上，但一個材質放 4 張圖，依粒子位置隨機挑一張；不做深度測試（不會插進客人身體）
       M_BloodStain   地上的血漬：Masked／Default Lit，Cleanliness 1 = 髒、0 = 乾淨（從邊緣斑駁地消失，邊緣有泡沫白）
  3. 建立材質實例：MI_FX_BloodSplat、MI_FX_Poof、MI_FX_CleanSparkle、MI_FX_Comic_EN、MI_FX_Comic_JP、MI_BloodStain_1~3
Niagara 系統（NS_*）Python 做不了，照 ArtNotes/fx-mat-v1.md 手動建（每個約 2 分鐘）。

在 UE 的 Output Log（Cmd）輸入：
    py "D:/rayyo/restaurantsim01/Content/Developers/rayyo/Scripts/setup_fx_materials.py"
來源不在 D:/rayyo/art_src/fx-mat-v1 時：
    py ".../setup_fx_materials.py" --src "E:/somewhere/fx-mat-v1"
可以重複執行：材質已存在就清掉節點重接（材質實例和引用不會斷）。
"""

import os
import sys

import unreal

DEFAULT_SRC = "D:/rayyo/art_src/fx-mat-v1"
ART = "/Game/Art"
FX = "/Game/Art/FX"
MAT_DIR = "/Game/Art/FX/Materials"
TEX_DIR = "/Game/Art/FX/Textures"

BLOOD = FX + "/Blood"
COMIC = FX + "/Comic"
COMIC_JP = FX + "/Comic/JP"
SHEETS = [BLOOD + "/T_FX_BloodSplat_4x4", BLOOD + "/T_FX_Poof_4x4", BLOOD + "/T_FX_CleanSparkle_4x4",
          COMIC + "/T_FX_Comic_BAM_4x4", COMIC + "/T_FX_Comic_POW_4x4", COMIC + "/T_FX_Comic_Pa_4x4",
          COMIC + "/T_FX_Comic_Peng_4x4", COMIC_JP + "/T_FX_Comic_Don_4x4", COMIC_JP + "/T_FX_Comic_Baki_4x4",
          COMIC_JP + "/T_FX_Comic_Doka_4x4", COMIC_JP + "/T_FX_Comic_Boko_4x4"]
STAINS = [BLOOD + "/T_BloodStain_1", BLOOD + "/T_BloodStain_2", BLOOD + "/T_BloodStain_3"]
NOISE = TEX_DIR + "/T_FX_DissolveNoise"

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
WARNINGS = []
SAVED = []


def log(msg):
    unreal.log("[ArtFX] " + msg)


def warn(msg):
    WARNINGS.append(msg)
    unreal.log_warning("[ArtFX] " + msg)


def own(path):
    if not (path == ART or path.startswith(ART + "/")):
        raise RuntimeError("拒絕寫入 rayyo 區塊以外的路徑：" + path)
    return path


def save(path):
    own(path)
    if eal.save_asset(path, only_if_is_dirty=False):
        SAVED.append(path)
    else:
        warn("存檔失敗：" + path)


def load(path):
    a = eal.load_asset(path) if eal.does_asset_exist(path) else None
    if a is None:
        warn("找不到：" + path + "（先跑 import_art_batch 匯入特效貼圖）")
    return a


# ---------------------------------------------------------------- 1. 貼圖
def setup_textures(src):
    f = os.path.join(src, "textures", "T_FX_DissolveNoise.png")
    if not os.path.isfile(f):
        raise FileNotFoundError("找不到 " + f + "，請確認 fx-mat-v1 已解壓到 " + src)
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", f)
    task.set_editor_property("destination_path", own(TEX_DIR))
    task.set_editor_property("destination_name", "T_FX_DissolveNoise")
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    asset_tools.import_asset_tasks([task])
    noise = eal.load_asset(NOISE)
    noise.set_editor_property("srgb", False)
    noise.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
    noise.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_EFFECTS)
    save(NOISE)
    log("T_FX_DissolveNoise 匯入（Masks、線性）")

    for p in SHEETS + STAINS:
        t = load(p)
        if t is None:
            continue
        t.set_editor_property("srgb", True)
        t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
        t.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_EFFECTS)
        # 序列圖 2048 → 1024（每格 256 px，PICO/Vive 夠用，記憶體 1/4）；血漬 512 不動
        if p in SHEETS:
            t.set_editor_property("max_texture_size", 1024)
        save(p)
    log("特效貼圖設定完成：%d 張序列圖、%d 張血漬" % (len(SHEETS), len(STAINS)))


# ---------------------------------------------------------------- 材質工具
def get_material(name):
    path = own(MAT_DIR + "/" + name)
    if eal.does_asset_exist(path):
        mat = eal.load_asset(path)
        mel.delete_all_material_expressions(mat)
        log(name + " 已存在：清掉節點重接")
    else:
        mat = asset_tools.create_asset(name, MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
        log(name + " 建立")
    return mat


def node(mat, cls, x, y, **props):
    n = mel.create_material_expression(mat, cls, x, y)
    for k, v in props.items():
        n.set_editor_property(k, v)
    return n


def scalar(mat, name, value, x, y, group="FX"):
    return node(mat, unreal.MaterialExpressionScalarParameter, x, y,
                parameter_name=name, default_value=value, group=group)


def vector(mat, name, color, x, y, group="FX"):
    return node(mat, unreal.MaterialExpressionVectorParameter, x, y,
                parameter_name=name, default_value=unreal.LinearColor(*color), group=group)


def texparam(mat, name, tex_path, sampler, x, y, group="FX"):
    n = node(mat, unreal.MaterialExpressionTextureSampleParameter2D, x, y, parameter_name=name, group=group)
    tex = load(tex_path)
    if tex is not None:
        n.set_editor_property("texture", tex)
    n.set_editor_property("sampler_type", sampler)
    return n


def custom(mat, desc, code, inputs, out_type, x, y):
    n = node(mat, unreal.MaterialExpressionCustom, x, y, code=code, description=desc, output_type=out_type)
    ins = []
    for name in inputs:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", name)
        ins.append(ci)
    n.set_editor_property("inputs", ins)
    return n


def link(src, src_out, dst, dst_in):
    if not mel.connect_material_expressions(src, src_out, dst, dst_in):
        warn("接線失敗：%s.%s → %s.%s" % (src.get_name(), src_out, dst.get_name(), dst_in))


def out(n, n_out, prop):
    if not mel.connect_material_property(n, n_out, prop):
        warn("接到輸出失敗：%s.%s → %s" % (n.get_name(), n_out, prop))


def usage(mat, u):
    try:
        mel.set_material_usage(mat, u)
    except Exception as e:  # 沒設也沒關係，第一次用到時 UE 會自動補
        warn("Usage 設定失敗（可忽略）：%s" % e)


FLIP_CODE = """
float n = Cols * Rows;
float f = min(floor(saturate(T) * n), n - 1);
float2 cell = float2(fmod(f, Cols), floor(f / Cols));
return (frac(UV) + cell) / float2(Cols, Rows);
"""

FADE_CODE = """
float fade = 1 - smoothstep(FadeOutStart, 1.0001, T);
return A * PCa * fade;
"""


def flip_common(mat, x0):
    """格子 UV（4x4 依粒子壽命播）＋淡出。回傳 (uv 節點, 時間節點, 粒子顏色節點, fadestart 節點)"""
    uv = node(mat, unreal.MaterialExpressionTextureCoordinate, x0, 0)
    t = node(mat, unreal.MaterialExpressionParticleRelativeTime, x0, 120)
    cols = scalar(mat, "Cols", 4.0, x0, 220, "Flipbook")
    rows = scalar(mat, "Rows", 4.0, x0, 300, "Flipbook")
    flip = custom(mat, "FlipbookUV", FLIP_CODE, ["UV", "T", "Cols", "Rows"],
                  unreal.CustomMaterialOutputType.CMOT_FLOAT2, x0 + 250, 100)
    link(uv, "", flip, "UV")
    link(t, "", flip, "T")
    link(cols, "", flip, "Cols")
    link(rows, "", flip, "Rows")
    pc = node(mat, unreal.MaterialExpressionParticleColor, x0, 420)
    fs = scalar(mat, "FadeOutStart", 1.0, x0, 540)
    return flip, t, pc, fs


def translucent_unlit(mat, depth_test_off=False):
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("disable_depth_test", depth_test_off)
    usage(mat, unreal.MaterialUsage.MATUSAGE_NIAGARA_SPRITES)


# ---------------------------------------------------------------- 2a. M_FX_Flipbook
def build_flipbook():
    mat = get_material("M_FX_Flipbook")
    translucent_unlit(mat)
    flip, t, pc, fs = flip_common(mat, -1400)
    tex = texparam(mat, "Flipbook", BLOOD + "/T_FX_Poof_4x4", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, -900, 0)
    link(flip, "", tex, "UVs")
    tint = vector(mat, "Tint", (1, 1, 1, 1), -900, 300)
    glow = scalar(mat, "Glow", 1.0, -900, 420)
    col = custom(mat, "Color", "return RGB * Tint * PC * Glow;", ["RGB", "Tint", "PC", "Glow"],
                 unreal.CustomMaterialOutputType.CMOT_FLOAT3, -500, 0)
    link(tex, "RGB", col, "RGB")
    link(tint, "", col, "Tint")
    link(pc, "", col, "PC")
    link(glow, "", col, "Glow")
    op = custom(mat, "Opacity", FADE_CODE, ["A", "PCa", "T", "FadeOutStart"],
                unreal.CustomMaterialOutputType.CMOT_FLOAT1, -500, 250)
    link(tex, "A", op, "A")
    link(pc, "A", op, "PCa")
    link(t, "", op, "T")
    link(fs, "", op, "FadeOutStart")
    out(col, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    out(op, "", unreal.MaterialProperty.MP_OPACITY)
    mel.recompile_material(mat)
    save(MAT_DIR + "/M_FX_Flipbook")
    return mat


# ---------------------------------------------------------------- 2b. M_FX_Comic
PICK_CODE = """
float r = frac(sin(dot(floor(P / 7.0), float3(12.9898, 78.233, 37.719))) * 43758.5453);
float i = Force >= 0 ? Force : floor(r * 3.999);
float4 c = i < 1 ? A : (i < 2 ? B : (i < 3 ? C : D));
return c;
"""


def build_comic():
    mat = get_material("M_FX_Comic")
    translucent_unlit(mat, depth_test_off=True)
    flip, t, pc, fs = flip_common(mat, -1600)
    names = ["A", "B", "C", "D"]
    defaults = [COMIC + "/T_FX_Comic_POW_4x4", COMIC + "/T_FX_Comic_BAM_4x4",
                COMIC + "/T_FX_Comic_Pa_4x4", COMIC + "/T_FX_Comic_Peng_4x4"]
    pos = node(mat, unreal.MaterialExpressionParticlePositionWS, -900, 700)
    force = scalar(mat, "ForceIndex", -1.0, -900, 800, "Comic")
    pick = custom(mat, "PickRandomSheet", PICK_CODE, ["A", "B", "C", "D", "P", "Force"],
                  unreal.CustomMaterialOutputType.CMOT_FLOAT4, -500, 300)
    for k, (nm, d) in enumerate(zip(names, defaults)):
        tex = texparam(mat, "Sheet" + nm, d, unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, -1000, k * 170, "Comic")
        link(flip, "", tex, "UVs")
        link(tex, "RGBA", pick, nm)
    link(pos, "", pick, "P")
    link(force, "", pick, "Force")
    glow = scalar(mat, "Glow", 1.0, -500, 600)
    col = custom(mat, "Color", "return C.rgb * PC * Glow;", ["C", "PC", "Glow"],
                 unreal.CustomMaterialOutputType.CMOT_FLOAT3, -200, 200)
    link(pick, "", col, "C")
    link(pc, "", col, "PC")
    link(glow, "", col, "Glow")
    op = custom(mat, "Opacity", "float fade = 1 - smoothstep(FadeOutStart, 1.0001, T);\nreturn C.a * PCa * fade;",
                ["C", "PCa", "T", "FadeOutStart"], unreal.CustomMaterialOutputType.CMOT_FLOAT1, -200, 400)
    link(pick, "", op, "C")
    link(pc, "A", op, "PCa")
    link(t, "", op, "T")
    link(fs, "", op, "FadeOutStart")
    out(col, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    out(op, "", unreal.MaterialProperty.MP_OPACITY)
    mel.recompile_material(mat)
    save(MAT_DIR + "/M_FX_Comic")
    return mat


# ---------------------------------------------------------------- 2c. M_BloodStain
STAIN_MASK = """
float k = Cleanliness * 1.1 - 0.05 - N;
return A * saturate(k * 8);
"""
STAIN_COLOR = """
float k = Cleanliness * 1.1 - 0.05 - N;
float edge = saturate(1 - abs(k) * 6) * (Cleanliness < 0.999 ? 1 : 0);
return lerp(RGB * Tint, Foam, edge * 0.8);
"""


def build_stain():
    mat = get_material("M_BloodStain")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    mat.set_editor_property("two_sided", False)
    mat.set_editor_property("opacity_mask_clip_value", 0.333)
    uv = node(mat, unreal.MaterialExpressionTextureCoordinate, -1400, 0)
    tex = texparam(mat, "Stain", STAINS[0], unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, -1100, 0, "Stain")
    link(uv, "", tex, "UVs")
    nscale = scalar(mat, "NoiseScale", 2.0, -1400, 300, "Clean")
    nuv = node(mat, unreal.MaterialExpressionMultiply, -1200, 300)
    link(uv, "", nuv, "A")
    link(nscale, "", nuv, "B")
    noise = texparam(mat, "DissolveNoise", NOISE, unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, -1000, 300, "Clean")
    link(nuv, "", noise, "UVs")
    clean = scalar(mat, "Cleanliness", 1.0, -1000, 550, "Clean")
    tint = vector(mat, "Tint", (1, 1, 1, 1), -1000, 650, "Stain")
    foam = vector(mat, "Foam", (1.0, 0.95, 0.95, 1), -1000, 780, "Clean")
    rough = scalar(mat, "Roughness", 0.25, -1000, 900, "Stain")

    mask = custom(mat, "CleanMask", STAIN_MASK, ["A", "N", "Cleanliness"],
                  unreal.CustomMaterialOutputType.CMOT_FLOAT1, -600, 300)
    link(tex, "A", mask, "A")
    link(noise, "R", mask, "N")
    link(clean, "", mask, "Cleanliness")
    col = custom(mat, "CleanColor", STAIN_COLOR, ["RGB", "Tint", "Foam", "N", "Cleanliness"],
                 unreal.CustomMaterialOutputType.CMOT_FLOAT3, -600, 0)
    link(tex, "RGB", col, "RGB")
    link(tint, "", col, "Tint")
    link(foam, "", col, "Foam")
    link(noise, "R", col, "N")
    link(clean, "", col, "Cleanliness")
    out(col, "", unreal.MaterialProperty.MP_BASE_COLOR)
    out(mask, "", unreal.MaterialProperty.MP_OPACITY_MASK)
    out(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(mat)
    save(MAT_DIR + "/M_BloodStain")
    return mat


# ---------------------------------------------------------------- 3. 材質實例
def mi(name, parent, textures=None, scalars=None, vectors=None):
    path = own(MAT_DIR + "/" + name)
    if eal.does_asset_exist(path):
        inst = eal.load_asset(path)
    else:
        inst = asset_tools.create_asset(name, MAT_DIR, unreal.MaterialInstanceConstant,
                                        unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(inst, parent)
    for k, p in (textures or {}).items():
        t = load(p)
        if t is not None:
            mel.set_material_instance_texture_parameter_value(inst, k, t)
    for k, v in (scalars or {}).items():
        mel.set_material_instance_scalar_parameter_value(inst, k, v)
    for k, v in (vectors or {}).items():
        mel.set_material_instance_vector_parameter_value(inst, k, unreal.LinearColor(*v))
    mel.update_material_instance(inst)
    save(path)
    log("%s ← %s" % (name, parent.get_name()))


def main(argv):
    src = DEFAULT_SRC
    if "--src" in argv:
        src = argv[argv.index("--src") + 1]
    if not eal.does_directory_exist(MAT_DIR):
        eal.make_directory(own(MAT_DIR))
    setup_textures(src)
    flip = build_flipbook()
    comic = build_comic()
    stain = build_stain()

    mi("MI_FX_BloodSplat", flip, {"Flipbook": BLOOD + "/T_FX_BloodSplat_4x4"}, {"FadeOutStart": 0.75, "Glow": 0.9})
    mi("MI_FX_Poof", flip, {"Flipbook": BLOOD + "/T_FX_Poof_4x4"}, {"FadeOutStart": 1.0, "Glow": 1.0})
    mi("MI_FX_CleanSparkle", flip, {"Flipbook": BLOOD + "/T_FX_CleanSparkle_4x4"}, {"FadeOutStart": 1.0, "Glow": 1.3})
    mi("MI_FX_Comic_EN", comic, {"SheetA": COMIC + "/T_FX_Comic_POW_4x4", "SheetB": COMIC + "/T_FX_Comic_BAM_4x4",
                                 "SheetC": COMIC + "/T_FX_Comic_Pa_4x4", "SheetD": COMIC + "/T_FX_Comic_Peng_4x4"})
    mi("MI_FX_Comic_JP", comic, {"SheetA": COMIC_JP + "/T_FX_Comic_Don_4x4", "SheetB": COMIC_JP + "/T_FX_Comic_Baki_4x4",
                                 "SheetC": COMIC_JP + "/T_FX_Comic_Doka_4x4", "SheetD": COMIC_JP + "/T_FX_Comic_Boko_4x4"})
    for i, p in enumerate(STAINS, 1):
        mi("MI_BloodStain_%d" % i, stain, {"Stain": p})

    log("完成：存了 %d 個資源" % len(SAVED))
    if WARNINGS:
        log("警告 %d 個（上面黃字），整段貼給 Claude：" % len(WARNINGS))
        for w in WARNINGS:
            unreal.log_warning("[ArtFX]   - " + w)
    else:
        log("沒有警告。下一步：照 ArtNotes/fx-mat-v1.md 手動建 4 個 Niagara（NS_*）")


main(sys.argv[1:])
