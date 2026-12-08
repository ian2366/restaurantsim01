# 餐廳場景套件 kit-v1（12/8）

美式小餐館（diner）風：米色牆＋湖水綠護牆板、黑白格廚房地板、木地板用餐區、紅色吧台凳、黃色吊燈。
全部共用 `M_Art_Palette`（菜單板另有一張貼圖），先跑 cups-v1（色票 v2）再跑這批。

## 擺放規則
- **地板、牆、天花板**：軸心在**角落**，長度沿 +X，對齊 100 cm 格線。牆厚 20 cm（以 Y = 0 為中心），高 300 cm。
- **家具、櫃台**：軸心在底部中心，正面朝 +X（跟冰箱、咖啡機一樣）。

| 模型 | 尺寸（cm） | 說明 |
|---|---|---|
| `SM_Floor_Check_200` | 200 × 200（厚 5，頂面 Z = 0） | 黑白格地磚（廚房） |
| `SM_Floor_Wood_200` | 200 × 200 | 木地板（用餐區、排隊區） |
| `SM_Ceiling_200` | 200 × 200，在 Z 300 | 天花板 |
| `SM_Wall_200` / `SM_Wall_100` | 長 200 / 100，高 300 | 牆：下半湖水綠護牆板＋木飾條、上半米色 |
| `SM_Wall_Window_200` | 200 | 有窗的牆（窗 120 × 110） |
| `SM_Wall_Door_200` | 200 | 入口牆，門洞寬 160、高 230（PLAN 入口 x 10.8～12.4 m 剛好 160），上方有招牌 |
| `SM_Wall_Pillar` | 20 × 20 × 300 | 牆角柱，蓋住接縫 |
| `SM_Door_80` | 79 × 4 × 228 | 門片（兩片＝雙開門），軸心在鉸鏈 |
| `SM_Counter_100` | 寬 100 × 深 90 × 高 90 | 廚房櫃（後牆的食材區、咖啡櫃，或 L 形櫃台的直段） |
| `SM_Counter_Bar_100` | 寬 100 × 深 190 × 高 90 | 雙面吧台（L 形櫃台橫段）：+X 是廚房側（櫃門＋不鏽鋼檯面），-X 是客人側（木檯面＋腳踏桿） |
| `SM_BackShelf_100` | 100 × 30 | 牆上的層架（有調味罐），軸心在靠牆那面 |
| `SM_Stool` | 直徑 42，座高 **66** | 吧台凳，座高配合客人坐姿（66 cm） |
| `SM_PendantLamp` | 直徑 46，垂下 81 | 吊燈，軸心在**上端**（天花板），沒有碰撞。燈泡位置約 Z -74，可以在那裡放 Point Light |
| `SM_MenuBoard` | 120 × 80 | 黑板菜單（4 道菜＋咖啡），掛牆，軸心在背面底部中心 |
| `SM_Stanchion` / `SM_QueueRope_100` | 高 98 / 長 100 | 排隊區的欄杆柱和紅絨繩（繩子掛在 Z 90，沒有碰撞） |
| `SM_Plant` | 高 76 | 盆栽裝飾 |

## 照 PLAN 7.3 的擺法（15 m × 10 m）
- 牆：外圍一圈 `SM_Wall_200`，入口換成 `SM_Wall_Door_200`（x 10.6～12.6），轉角放 `SM_Wall_Pillar`，上方牆可換幾片 `SM_Wall_Window_200`。
- 地板：櫃台以下的廚房（y 5～10、x 5.8～15）用黑白格，其他用木地板。
- L 形櫃台：橫段 x 5.8～15、y 5～6.9 → 9～10 個 `SM_Counter_Bar_100` 排成一列（廚房側朝廚房）；直段 x 5.8～6.7、y 6.9～8.1 → `SM_Counter_100`。
- 座位：3 張 `SM_Stool` 放在 Seat1～3（x 6.9 / 10.1 / 13.3、y 4.0）。
- 後牆（y 9.1～10）：`SM_Counter_100` 一排當食材區和咖啡櫃，上面掛 `SM_BackShelf_100`；冰箱放 x 13～15。
- 吊燈掛在櫃台上方，菜單板掛在用餐區牆上，排隊區用欄杆圍起來。

主地圖 `Content/Maps/` 是 alex 的共用區塊，這些模型由 alex 擺進主地圖（或先在 `Content/Developers/rayyo/Maps/` 擺一張示範地圖給他參考）。

## 匯入 UE
```
py "D:/rayyo/restaurantsim01/Content/Developers/rayyo/Scripts/import_art_batch.py" kit-v1
```
- 模型 → `/Game/Art/Environment/`，菜單貼圖 → `/Game/Art/Textures/Faces/T_MenuBoard`，材質 `MI_MenuBoard`。
- 碰撞用 FBX 裡的 `UCX_` 方塊（窗、門洞是空的，人走得過去）；吊燈、繩子沒有碰撞。
- 大片的地板、牆、吧台 Lightmap 解析度 128，其他 32～64（主地圖是 Static 燈光，需要重新 Build Lighting）。

`scripts/`：`make_kit.py`、`make_menu.py`。
