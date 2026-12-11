# 食材放置區托盤 tray-v1（Issue #46，12/11）

| 模型 | 三角面 | 尺寸 |
|---|---|---|
| `SM_Tray` | 472 | 30 x 30 x 2.6 cm，軸心在**底部中心** |

- 薄荷綠塑膠托盤（餐館風），圓角＋一圈矮邊，中間底面是深一點的薄荷綠，在不鏽鋼檯面上看得清楚。
- 放東西的底面在 2.0 cm，邊緣頂端 2.6 cm。ian 的 `AItemStorageSlot::GetTrayTopZ()` 用模型邊界的最高點，所以東西會浮在底面上 0.6 cm，VR 裡看不出來（邊故意做矮）。
- 共用 `M_Art_Palette`，有第二組 UV `UVLightmap`（Static 燈不會黑）。Box 碰撞（ian 的格子本來就把托盤設成 NoCollision，不影響）。
- 匯入到 `/Game/Art/Kitchen/SM_Tray` 之後 ian 的格子會**自動套用**，不用改程式也不用改主地圖。

## 匯入 UE
```
py "D:/rayyo/restaurantsim01/Content/Developers/rayyo/Scripts/import_art_batch.py" tray-v1
```
手動匯入：Import Uniform Scale 100、Material = Do Not Create（套 `M_Art_Palette`）、Lightmap 用 UV1。

`scripts/`：`make_tray.py`（建模）、`artlib.py`、`render_lib.py`、`preview_spec.json`。重做：`python make_tray.py <輸出資料夾>`（需要 `pip install bpy`）。
