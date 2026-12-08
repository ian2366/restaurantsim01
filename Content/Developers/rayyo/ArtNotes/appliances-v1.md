# 冰箱、咖啡機、凝視按鈕 appliances-v1（Issue #16，12/8）

全部自製（雲端連不到 Fab），跟道具同一個風格：低面數卡通＋共用色票 `M_Art_Palette`。
**正面一律朝 +X（Actor 的前方箭頭），軸心在底部中心。** 先跑 cups-v1（色票 v2）再跑這批。

| 模型 | 尺寸（cm） | 三角面 | 說明 |
|---|---|---|---|
| `SM_Fridge` | 寬 120 × 深 80 × 高 190 | 1764 | 薄荷綠復古冰箱。上半部是 110 × 70 的平面按鈕區（6 個凹槽），下半部是空的冷藏室（有層板），門另外做 |
| `SM_Fridge_Door` | 58.5 × 4 × 95 | 332 | 冰箱門，軸心在**鉸鏈**。兩扇共用一個模型，左邊那扇 Scale Y = -1 |
| `SM_CoffeeMachine` | 寬 50 × 深 55 × 高 64 | 1480 | 紅色義式咖啡機，放在 90 cm 高的櫃子上。正面上方有 1 個按鈕凹槽 |
| `SM_CoffeeStream` | 長 10 | 76 | 咖啡水柱，軸心在**上端**。掛在 `Socket_Spout`，Scale Z = 長度 ÷ 10 cm |
| `SM_GazeButton` | 28 × 20 × 2.5 | 110 | 凝視按鈕外殼。材質槽 0 = 按鈕面（`MI_Button_<食材>`），槽 1 = 色票。軸心在背面中心、面朝 +X |

## 按鈕圖（7 張）
`T_Button_Egg / Scallion / Rice / Meat / Sauce / Vegetable / Coffee`：大圖示＋大字（蛋、蔥、飯、肉、醬、菜、咖啡），每種食材一個底色，28 × 20 cm 的按鈕在 1～2 公尺外也看得清楚。
貼圖存成 512 × 512（UE 才能產生 mip），貼到按鈕上會自動拉回 28:20。
材質 `M_Art_Face`（貼圖參數 `Face`、自發光 `Glow` 預設 0.25，暗的廚房也看得到）＋ 7 個 `MI_Button_<食材>`。

## Socket（UE 座標，公分）
| 模型 | Socket | 位置 | 用途 |
|---|---|---|---|
| SM_Fridge | `Socket_Btn_Egg` / `Scallion` / `Rice` | (38.3, 36.7 / 0 / -36.7, 165.5) | 上排 3 顆按鈕（從正面看由左到右） |
| SM_Fridge | `Socket_Btn_Meat` / `Sauce` / `Vegetable` | (38.3, 36.7 / 0 / -36.7, 130.5) | 下排 3 顆按鈕 |
| SM_Fridge | `Socket_DoorHinge_R` | (40, -59.5, 10.5) | 右門鉸鏈：`SM_Fridge_Door` 直接放 |
| SM_Fridge | `Socket_DoorHinge_L` | (40, 59.5, 10.5) | 左門鉸鏈：`SM_Fridge_Door` Scale Y = -1 |
| SM_Fridge | `Socket_ItemSpawn` | (55, 0, 130) | 冰箱前方，食材彈出來的起點 |
| SM_CoffeeMachine | `Socket_Btn_Coffee` | (21.5, 0, 47) | 咖啡按鈕 |
| SM_CoffeeMachine | `Socket_Spout` | (15, 0, 28.5) | 出水口（掛 `SM_CoffeeStream`） |
| SM_CoffeeMachine | `Socket_CupSpot` | (15, 0, 4.5) | 杯子放的位置（滴水盤上） |

## 給 neil 的接法（BP_Fridge / 咖啡機藍圖）
1. 外殼的方塊換成 `SM_Fridge`（或 `SM_CoffeeMachine`）。
2. 每顆按鈕：Add Static Mesh `SM_GazeButton`，Parent Socket 選 `Socket_Btn_<食材>`，Location / Rotation 歸零，Materials[0] 換成 `MI_Button_<食材>`。Restaurant Gaze Button 元件也掛在同一個 Socket，Box Extent 約 (3, 14, 10)。
3. 冰箱門（要做開門動畫的話）：兩個 `SM_Fridge_Door` 分別掛在 `Socket_DoorHinge_R`、`Socket_DoorHinge_L`（左邊 Scale Y = -1）。開門 = 右門 Yaw 轉 -100°、左門 Yaw 轉 +100°（往外開）。
4. 咖啡機：空杯 `SM_CoffeeCup_Empty` 放 `Socket_CupSpot`，水柱 `SM_CoffeeStream` 掛 `Socket_Spout`（Scale Z = 2.4 剛好碰到杯裡的液面），液面 `SM_CoffeeFill` 跟杯子同位置、Scale X/Y 0 → 1。

## 匯入 UE
```
py "D:/rayyo/restaurantsim01/Content/Developers/rayyo/Scripts/import_art_batch.py" appliances-v1
```
- 模型 → `/Game/Art/Kitchen/`，按鈕圖 → `/Game/Art/Textures/Faces/`，材質 → `/Game/Art/Materials/Faces/`。
- 碰撞用 FBX 裡的 `UCX_` 方塊（冰箱一整塊、咖啡機一整塊），水柱沒有碰撞。

`scripts/`：`make_appliances.py`（模型＋`sockets.json`）、`make_button_faces.py`（按鈕圖）、`render_icons_v1.py`（大尺寸食材圖示）。
