# 咖啡杯變化 cups-v1（Issue #6，12/8）

| 模型 | 三角面 | 用途 |
|---|---|---|
| `SM_DirtyCoffeeCup` | 1308 | 客人喝完留在桌上的髒杯：杯底乾掉的咖啡、杯壁咖啡漬、外側一道滴痕、杯口口紅印 |
| `SM_CoffeeCup_Empty` | 464 | 空杯（咖啡機「杯子出現 → 倒滿」用） |
| `SM_CoffeeFill` | 120 | 只有咖啡液面（含奶泡），跟 `SM_CoffeeCup` 的液面同高度 |

- 規格跟 `SM_CoffeeCup` 一樣：真實尺寸（高 10 cm）、軸心在杯底中心、Box 碰撞、握把朝 +X。
- `SM_CoffeeFill` 的軸心也在杯底中心，跟杯子放同一個位置就會剛好在杯裡。倒咖啡動畫：Scale X/Y 從 0 漸變到 1（從中間擴散到滿杯）。沒有碰撞。
- 「髒碗、髒杯」都共用 `M_Art_Palette`。

## 色票 v2
`T_Art_Palette.png` 加了 20 個新顏色（不鏽鋼、薄荷綠、地磚黑白、牆面米色、湖水綠、深木色、黑板綠…），給冰箱、咖啡機和場景用。
**v1 的 37 格位置完全沒變**，重新匯入後已經做好的模型顏色不會變。

## 匯入 UE
```
py "D:/rayyo/restaurantsim01/Content/Developers/rayyo/Scripts/import_art_batch.py" cups-v1
```
- 模型 → `/Game/Art/Props/`，色票覆蓋 `/Game/Art/Textures/T_Art_Palette`。
- 手動匯入的設定：Import Uniform Scale 100（Blender 單位是公尺）、Generate Lightmap UVs 勾、Nanite 不勾、Material = Do Not Create，匯入後套 `M_Art_Palette`。

`scripts/`：`artlib.py`（共用建模工具＋色票 v2）、`make_cups.py`、`render_lib.py`（預覽圖）。重做：`python make_cups.py <輸出資料夾>`（需要 `pip install bpy`）。
