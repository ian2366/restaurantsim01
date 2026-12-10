# customer-v2：客人生氣動作加大（2026-12-10）

實機上 `A_Angry` 太小看不出在生氣，這批把它重做成大動作，並補上坐著的版本。骨架、名稱、30 fps、原地（沒有 Root Motion）都和 v1 一樣，模型沒改。

| 動畫 | 幀數 | 循環 | 內容 |
|---|---|---|---|
| `A_Angry`（取代舊的） | 41（1.33 秒） | 是 | 身體前傾，兩手輪流高舉拳頭、另一手往下捶，左右腳各跺一次，跺腳時頭甩一下，中間抬頭大叫 |
| `A_SitAngry`（新增） | 41（1.33 秒） | 是 | 坐在 66 cm 吧台凳上：舉拳 → 搥吧台（手落在 Z ≈ 94 cm，吧台面 90）兩次，中間朝前揮拳大叫，腳亂踢 |

- 匯入：`Content/Developers/rayyo/Scripts/import_customer_anims.py`（直接匯入到同一個路徑覆寫 `A_Angry`，等於 Reimport with New File：`ABP_Customer` 的引用不變、不產生 Redirector）。
- `ABP_Customer` 要加一個狀態：`State` 8 = SitAngry，條件是「坐著（原本會算成 3 SitIdle）而且 `GetMood()` = Yellow」。AnimGraph 的 Blend Poses by int 加第 9 個 pin，接 `A_SitAngry`（Loop）。
- 原始檔：雲端 `art/customer-v2/`（`scripts/make_customer.py` 可重跑；`A_Angry`、`A_SitAngry` 在檔案最後半段）。
