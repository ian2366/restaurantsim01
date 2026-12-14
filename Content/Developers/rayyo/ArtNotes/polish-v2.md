# 美術修細節 polish-v2（12/14）：蔥末改成裝在碗裡

ian 12/13 在 #31 回報：手上看得到物品（#52）之後，蔥末拿在手上是一片扁扁的白盤子放蔥，看起來很怪，希望跟菜一樣放進碗裡。

| 資源 | 路徑 | 說明 |
|---|---|---|
| `SM_Ing_ChoppedScallion` | `/Game/Art/Props`（覆蓋） | 小碗（跟 `SM_CleanBowl` 同款白碗藍邊，縮成 10.8 × 4.7 cm）裝滿蔥花，蔥花一圈一圈（綠、淺綠、白）堆得比碗緣高。10.8 × 10.8 × 7.1 cm，軸心一樣在底部中心，Box 碰撞 |
| `T_Icon_ChoppedScallion` | `/Game/Art/Textures/Icons`（覆蓋） | 用新模型重新算圖，鏡頭、描邊、大小跟其他圖示一樣。蔥花不描邊（描了會糊成一團） |

`preview_scallion.png`：左＝舊圖示、中＝新圖示、右＝沙拉（對照，確認兩個不會搞混：蔥花碗比較小、一圈一圈，沙拉是大片葉子＋紅番茄）。

## 影響
- 只換模型和圖示，名稱、路徑、`ERestaurantItem` 都沒變，大家的程式和藍圖不用改。
- 模型比舊版高（2 cm → 7.1 cm）。放置區托盤、手上（alex 的 `RestaurantHeldItemComponent` 會照大小縮放）、砧板切完冒出來的位置如果看起來浮起來或陷進去，跟 rayyo 說。

## 匯入 UE
```
py "D:/rayyo/restaurantsim01/Content/Developers/rayyo/Scripts/import_art_batch.py" polish-v2
```

`scripts/`：`make_scallion_bowl.py`（模型）、`render_icons_polish.py` + `icons_post_polish.py`（圖示，加 `--noline=green_l,leaf,fat`）、`artlib.py`（色票 v2）。需要 `pip install bpy`。
