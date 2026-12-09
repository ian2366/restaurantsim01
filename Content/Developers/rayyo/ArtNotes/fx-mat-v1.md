# fx-mat-v1：特效材質＋Niagara（rayyo）

貼圖在 12/8 已匯入（`Art/FX/Blood/`、`Art/FX/Comic/`、`Art/FX/Comic/JP/`）。這批做「怎麼看起來」，什麼時候出現由 neil（血漬）和 ian（打中客人）決定。

## 腳本做好的（`Scripts/setup_fx_materials.py`）
| 資源 | 說明 |
|---|---|
| `Art/FX/Materials/M_FX_Flipbook` | Translucent、Unlit、雙面。用 **Particle Relative Time** 自己算 4×4 格子：粒子壽命 = 播完一輪，Niagara **不用** Sub UV 模組。參數 `Flipbook`、`Tint`、`Glow`、`FadeOutStart`（最後一段淡出，1 = 不淡） |
| `M_FX_Comic` | 同上，一個材質放 4 張（`SheetA~D`），依粒子位置隨機挑一張；**不做深度測試**，字不會插進客人身體。`ForceIndex` -1 = 隨機，0~3 = 固定 |
| `M_BloodStain` | Masked、Default Lit。`Cleanliness` 1 = 髒、0 = 乾淨：從邊緣斑駁地消失，消失的邊緣有一圈泡沫白（`Foam`）。`NoiseScale`、`Roughness` 0.25（濕亮） |
| `MI_FX_BloodSplat` / `MI_FX_Poof` / `MI_FX_CleanSparkle` | 三種序列圖 |
| `MI_FX_Comic_EN` / `MI_FX_Comic_JP` | POW/BAM/啪/碰、ドン/バキ/ドカ/ボコ |
| `MI_BloodStain_1~3` | 三種血漬形狀，給 `BP_BloodStain` 的 `StainMaterials` |
| `Art/FX/Textures/T_FX_DissolveNoise` | 清除用噪聲（256、可平鋪、Masks） |
| 序列圖貼圖 | Texture Group = Effects、最大 1024（每格 256 px，記憶體省 3/4） |

## 手動建 Niagara（Python 做不了，每個約 2 分鐘）
在 `Content/Art/FX/` 右鍵 → FX → **Niagara System** → New system from selected emitter(s) → **Simple Sprite Burst** → 取名。打開後每個都做這幾步：

1. **Emitter State**：Life Cycle Mode = Self、Loop Behavior = **Once**
2. **Spawn Burst Instantaneous**：Spawn Count = **1**
3. **Initialize Particle**：Lifetime = 下表、Color = 白 (1,1,1,1)、Sprite Size Mode = Uniform、Uniform Sprite Size = 下表
4. **Particle Update** 底下除了 Particle State 以外的模組（Scale Color、Gravity、Drag、Add Velocity…）全部取消勾選；Particle Spawn 的 Add Velocity 也取消
5. **Sprite Renderer**：Material = 下表；Sub Image Size 保持 1×1（材質自己切格子）
6. 存檔，在 Niagara 預覽按 Play 看一次

| 系統 | Material | Lifetime | Size (cm) | 其他 |
|---|---|---|---|---|
| `NS_BloodSplat` | `MI_FX_BloodSplat` | 0.5 | 100 | 貼地：Particle Spawn 加 **Sprite Facing and Alignment**，Sprite Facing = (0,0,1)、Sprite Alignment = (1,0,0)；Renderer 的 Facing Mode = Custom Facing Vector、Alignment = Custom Alignment |
| `NS_Poof` | `MI_FX_Poof` | 0.6 | 140 | Initialize Particle 的 Sprite Rotation Mode = Random |
| `NS_CleanSparkle` | `MI_FX_CleanSparkle` | 0.6 | 90 | 同上 Random 旋轉 |
| `NS_HitComic` | `MI_FX_Comic_EN` | 0.5 | 50 | 不要旋轉（字要正的）；要日文版就另存 `NS_HitComic_JP` 換 `MI_FX_Comic_JP` |

## 怎麼接（給 neil／ian，不改他們的檔，只是說明）
- **neil `BP_BloodStain`**
  - Class Defaults → `StainMaterials` = `MI_BloodStain_1`、`_2`、`_3`（模型用 1×1 m 平面、UV 0~1）
  - `OnStainSpawned` → Spawn System at Location `NS_BloodSplat`（Actor 位置 + Z 1）
  - `OnStainSpawned` → **Delay 1.75** → Spawn System at Location `NS_Poof`（Actor 位置 + Z 50）：客人倒地 2 秒（`DeathDelay`）後才消失，煙要蓋在消失那一刻
  - `OnCleaningStarted` → Spawn System at Location `NS_CleanSparkle`（Actor 位置 + Z 20）
  - C++ 已經會把 `Cleanliness` 1→0，材質接得起來；縮小效果可以保留或關掉（看起來太快的話）
- **ian `BP_Customer`**：覆寫 `PlayHit` → Spawn System at Location `NS_HitComic`，Location = `HitLocation`

## 預覽
`preview_clean_dissolve.png`：`Cleanliness` 1 → 0.75 → 0.5 → 0.25 → 0.05 的樣子（跟材質同一套公式）。

## 效能
全部 1 顆粒子、Translucent 只有短暫的 0.5~0.6 秒；血漬是 Masked 不是 Decal（PICO 友善）。
