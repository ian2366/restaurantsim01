# customer-v3：客人吃飯動作重做＋依菜色拿餐具（2026-12-11，#46）

ian 在主地圖試玩回報：右手肘插進胸口、手碰不到碗、沒有餐具。原因是舊的 `A_Eat` 是照「碗就在身前」擺的，
而主地圖的碗在 `TablePoint`（凳子中心前 **70 cm**、吧台面 Z 90），Q 版角色手只有 36 cm 長。
這版照主地圖的真實位置算（Blender 裡用兩節 IK 算手臂，再烤成一般關鍵幀），並依菜色拿不同餐具。

## 餐具怎麼來
- `SK_Customer` 多了 3 根骨頭 `utensil_spoon`、`utensil_chopsticks`、`utensil_fork`，掛在右前臂 `lowerarm_r` 底下，
  模型上各有一組餐具（湯匙、叉子金屬灰；筷子黑色）。
- 平常這 3 組餐具**藏在右前臂裡面**（Blender 逐頂點驗證 0 個頂點露出），所以舊的 9 段動畫完全看不到。
- 每段吃飯動畫只把自己的那一根餐具骨頭移到手裡。不需要 Socket、不用改 ian 的 `BP_Customer`。
- 貼圖 `T_Customer_A~D` 第 13 格（之前沒用到、是黑色）改成金屬灰，其他格子沒變。

## 3 段動畫（46 幀、1.5 秒、循環，30 fps，原地）

| 動畫 | 餐具 | 菜色（`GetOrderedDish()`） | 動作 |
|---|---|---|---|
| `A_Eat`（覆寫） | 湯匙 | 蛋炒飯 `EggFriedRice`、牛腩飯 `BeefBrisketRice` | 舀一匙 → 送到嘴邊，頭低下來吃 → 放回碗裡邊嚼邊攪 |
| `A_Eat_Chopsticks`（新增） | 筷子 | 醬炒肉 `SauceStirFryMeat` | 夾一塊 → 送到嘴邊 → 回碗裡撥一撥 |
| `A_Eat_Fork`（新增） | 叉子 | 生菜沙拉 `Salad` | 叉兩下 → 送到嘴邊 → 回到碗上方 |

身體三段都一樣：屁股往凳子前緣挪 7 cm、上半身前傾約 40°、左手平放在碗旁邊的吧台上、腳收到凳子下面
（座位 1 只有 16.6 cm 的放腳凹槽也放得下）。
檢查（Blender 每一幀逐頂點算）：手臂不穿胸口、身體和手不穿過吧台面、腳不插進櫃身；餐具尖端到碗和嘴的誤差在 1.6 cm 以內（移動中的過渡幀除外）。

## 匯入
`Content/Developers/rayyo/Scripts/import_customer_anims.py`（照 `art_src/customer-v3/` 裡有的檔案做）：
貼圖 → `SK_Customer`（合併餐具骨頭進 `SK_Customer_Skeleton`、材質欄位放回原本的）→ 3 段動畫（直接覆寫同路徑，引用不變）。
沒有警告才存檔，只存這些資源和骨架。

## ABP_Customer 要加的東西（rayyo 自己的檔）
1. EventGraph：原本算出 `State` = 4（Eat）的地方，接著讀 `GetOrderedDish()`：
   - `SauceStirFryMeat` → `State` = 9（Eat_Chopsticks）
   - `Salad` → `State` = 10（Eat_Fork）
   - 其他（蛋炒飯、牛腩飯）維持 4
2. AnimGraph 的 Blend Poses by int 加第 10、11 個 pin（index 9、10），分別接 `A_Eat_Chopsticks`、`A_Eat_Fork`（都勾 Loop），Blend Time 和其他 pin 一樣。

## 如果之後碗的位置改了
`TablePoint` 往櫃台邊緣移（例如 y 530 → 515）的話，手會伸過頭。跟 rayyo 說新的位置，改 `scripts/make_eat_v3.py` 最上面的 `BOWL` 重跑就好。
