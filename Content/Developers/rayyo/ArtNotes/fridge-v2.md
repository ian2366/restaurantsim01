# fridge-v2：上層能打開的冰箱（#61，12/15）

neil 的新冰箱互動：看著冰箱，**上層兩扇門**自動打開，再看（或光線指）裡面的食材拿出來。下層太低（戴頭盔拿不到），所以下層不開。
外型參考 neil 給的影片（暖色內壁、頂燈、玻璃層板、門內側有門架放瓶子），維持現在薄荷綠復古冰箱的風格。

| 資源 | 路徑 | 說明 |
|---|---|---|
| `SM_Fridge_Open` | `/Game/Art/Kitchen`（**新**） | 外框跟 `SM_Fridge` 一樣：寬 120 × 深 80 × 高 190，軸心底部中心，正面 +X。**下半部實心，兩扇下門直接做在模型裡（不會開）**；上半部（97～186 cm）空心：米白內壁、後牆通風口、**玻璃層板在 141 cm**（前緣白色擋條）、頂上一塊燈面板。內部深 72 cm、寬 112 cm |
| `SM_Fridge_DoorTop` | `/Game/Art/Kitchen`（**新**） | 上層的門，58.5 × 4 × 88 cm。外面：把手（在門的下半部，好看到）、磁鐵、便條；**裡面：白色內襯＋2 層門架**，下層放牛奶／果汁、上層放醬料瓶。軸心規則跟 `SM_Fridge_Door` 一樣（外側前緣底部） |

舊的 `SM_Fridge`、`SM_Fridge_Door` **沒有改**，`BP_Fridge` 換上新模型之前遊戲照舊。

## Socket（`SM_Fridge_Open`，UE 公分）
| Socket | 位置 | 用途 |
|---|---|---|
| `Socket_DoorTopHinge_R` | (40, −59.5, 97.5) | 右上門：`SM_Fridge_DoorTop` 直接放 |
| `Socket_DoorTopHinge_L` | (40, 59.5, 97.5) | 左上門：`SM_Fridge_DoorTop` Scale Y = −1 |
| `Socket_Item_Top1～3` | (2, 33 / 0 / −33, 141.2) | 層板上（從正面看左到右）：蛋、蔥、飯 |
| `Socket_Item_Bottom1～3` | (2, 33 / 0 / −33, 98.2) | 上層底板上：肉、醬、菜 |

## 碰撞（UCX，5 塊）
下半部一整塊、頂蓋、後牆、左右側牆。**上層的開口和層板沒有碰撞**，凝視／光線可以直接打到裡面的食材。門是一塊 Box。

## 給 neil（`BP_Fridge`，neil 的區塊）
1. 冰箱本體換成 `SM_Fridge_Open`。**原本兩扇下門的元件拿掉或隱藏**（下門已經做在本體裡，留著會重疊）。
2. 上層兩扇門 `DoorTopL`／`DoorTopR` 的 Static Mesh 換成 `SM_Fridge_DoorTop`，**Rotation 歸零、不要再上下翻**（這個模型本來就是上門的樣子：把手在下半部、門架朝內）。位置放 `Socket_DoorTopHinge_R`／`_L`（左邊 Scale Y = −1），元件名稱和 Tag `FridgeDoor` 都不用改。
   - 軸心規則跟 `SM_Fridge_Door` 一樣：模型從鉸鏈往 +Y 延伸 58.5 cm，所以你測試裡的 `InnerEdge`（門的 (0, 50, 0)）一樣是把手那一側。
   - `FridgeDoorComponent` 用模型外框抓轉軸（Max.X、外側的 Y）：門架在門的內側（−X），不會改到轉軸；Max.X 一樣是把手前緣（跟舊門同樣凸出 5.8 cm），開門的樣子跟現在一樣。
3. 內壁和層板的暫代方塊可以刪掉；食材照 `Socket_Item_*` 擺，或照你現在的位置（上格 141 cm、下格 98 cm）。
4. 頂燈：燈面板在內頂中間（約 186 cm），你的燈放在它下面就好。

## 匯入 UE
```
py "D:/rayyo/restaurantsim01/Content/Developers/rayyo/Scripts/import_art_batch.py" fridge-v2
```

`preview_fridge.png`：左＝站在冰箱前 1.5 m、眼睛高度看開門的樣子（食材用現有 `SM_Ing_*` 照 Socket 擺）、中＝斜角開門、右＝關門。`reference_stills.png`：參考影片的截圖。
`scripts/`：`make_fridge_open.py`（模型＋Socket）、`render_fridge.py`（預覽）、`artlib.py`（色票 v2）。需要 `pip install bpy`。
