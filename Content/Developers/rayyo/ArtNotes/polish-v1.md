# 美術修細節 polish-v1（12/11）

這批修 3 件事：洗過的菜看起來像有蟲、沙拉和醬炒肉的圖示分不出來、窗外和門外一片黑（#31 ian 試玩回報）。

| 資源 | 路徑 | 說明 |
|---|---|---|
| `SM_Ing_WashedVegetable` | `/Game/Art/Props`（覆蓋） | 舊版的藍色水珠凸出來，像蟲（neil 在 `NeilItemVisuals.cpp` 寫的）。改成**貼在葉面上的扁平反光**＋葉子顏色更鮮綠，洗前洗後一眼分得出來。大小和舊版一樣（14 × 14 × 12.4 cm，軸心底部中心） |
| `SM_Salad` | `/Game/Art/Props`（覆蓋） | 舊版是深綠碎塊，小圖看起來跟醬炒肉一樣。改成大片亮綠生菜堆高過碗緣＋紅色小番茄。一樣只有食物、放在碗的同一個位置（軸心 = 碗的軸心），`SM_CleanBowl` 不用改 |
| `T_Icon_WashedVegetable`、`T_Icon_Salad` | `/Game/Art/Textures/Icons`（覆蓋） | 用新模型重新算圖，跟其他 14 張的鏡頭、描邊、大小完全一樣。水珠反光不描邊（描了會變黑點） |
| `SM_Backdrop_Street` | `/Game/Art/Environment`（新） | 窗外街景：地面（人行道、馬路、斑馬線）＋對面一排店面，兩端往內折 35°，從斜角看也看不到邊。沒有碰撞 |
| `T_Backdrop_Street` | `/Game/Art/Textures/Backdrop`（新） | 4096 × 4096：上半是店面、下半是地面（從上往下看） |
| `MI_Backdrop_Street` | `/Game/Art/Materials/Faces`（新） | 繼承 `M_Art_Face`。**`Glow` 要調成 0.8**（匯入腳本預設 0.25 太暗），外面看起來像白天 |

## 街景內容
台灣街道：騎樓、頂樓水塔、路邊停機車。對面從左到右是洗衣店、**派出所**、**仁心診所（24H 急診）**、幸福麵包、**拉下鐵門貼「頂讓」的店**、手搖飲、五金行。派出所和診所剛好在打客人的餐廳正對面，是黑色幽默的小彩蛋（也呼應「警察查封」結局）。斑馬線在整條的正中間，擺的時候對準門口。

## 擺法（主地圖是共用區塊，給 alex）
- 軸心 = 貼著外牆**外側**那條邊的中點，正面朝 +X（跟其他家具一樣）。地面頂部在 Z −1 cm，比室內地板低 1 cm 不會閃爍；地面往 +X 多伸 30 cm，藏在牆和地板下面，門檻不會露出黑縫。
- 範圍：地面 X −600～+30、Y −1700～1700；店面在 X −600，高 10 m（從窗邊往上看也看不到頂）。
- 有窗或門的外牆各放一個，讓 +X 朝向室內：
  - 入口那面牆（y = 0）：Location (1160, −10, 0)、Yaw 90（斑馬線對準門口 x 1060～1260）
  - 左牆（x = 0）：Location (−10, 牆中點, 0)、Yaw 0
  - 右牆（x = 1500）：Location (1510, 牆中點, 0)、Yaw 180
  - 後牆（y = 1000）有窗才需要：Location (牆中點, 1010, 0)、Yaw −90
- Details 建議：**Cast Shadow 關掉**（不然會擋到窗戶進來的光）、Collision 已經是 NoCollision。轉角兩片重疊沒關係。

## 匯入 UE
```
py "D:/rayyo/restaurantsim01/Content/Developers/rayyo/Scripts/import_art_batch.py" polish-v1
```

`scripts/`：`make_polish_props.py`（洗過的菜、沙拉）、`make_backdrop_tex.py`（街景貼圖）、`make_backdrop.py`（背景模型）、`render_icons_polish.py` + `icons_post_polish.py`（圖示，設定和 props-v1 一樣）、`render_backdrop_preview.py`、`render_lib.py`、`artlib.py`（色票 v2）。需要 `pip install bpy`。
