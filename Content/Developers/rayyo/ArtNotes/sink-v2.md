# sink-v2（12/11）：水槽盆子變深、水龍頭和把手改金屬灰（#45）

## 改了什麼
只改了色票 UV（UV0），**形狀、尺寸、Lightmap UV（UV1）、碰撞、Socket 全部和 scene-v2 一樣**，所以同名覆蓋匯入就好，`BP_Sink` 不用改。

| 部位 | 原本 | 現在 |
|---|---|---|
| 盆子內側＋盆底（SM_Sink） | `steel_d` 中灰 | `tile_k` 深灰（明顯比邊框深） |
| 水龍頭彎管＋底座（SM_Sink） | `steel` 淺銀（暖光下看起來像白色） | `steel_d` 金屬灰 |
| 把手的柱子和十字（SM_Sink_FaucetHandle） | `steel` | `steel_d`（紅藍小球不變） |
| 檯面邊框、櫃門、白磁磚櫃身 | 不變 | 不變（issue 說邊框可以維持淺色） |

用的都是**色票裡已經有的格子**，`T_Art_Palette` 不用重新匯入，也不會影響別的模型。

預覽：`preview_sink.png`（左：原本，右：新版）。

## 匯入 UE
1. 先鎖檔：
   ```
   git lfs lock Content/Art/Kitchen/SM_Sink.uasset
   git lfs lock Content/Art/Kitchen/SM_Sink_FaucetHandle.uasset
   ```
2. 把這個資料夾放到 `D:/rayyo/art_src/sink-v2/`，在 UE 的 Output Log（Python）執行：
   ```
   py "D:/rayyo/restaurantsim01/Content/Developers/rayyo/Scripts/import_art_batch.py" sink-v2
   ```
   同名覆蓋匯入，材質、Socket、碰撞、Lightmap（UV1）由腳本照 manifest 重設。
3. 檢查：打開 `SM_Sink`，盆子裡是深灰、水龍頭是灰色；Details 的 `Light Map Coordinate Index` = 1；Socket 還是 3 個（Faucet、FaucetHandle、Basin）。
   再到主地圖 Play 一下，看暖色燈光下盆子和檯面分得出來。
4. 存檔 → commit（只加這兩個 .uasset）→ push → `git lfs unlock` 兩個檔。

> 如果在暖光下水龍頭還是太淺，可以在色票加一個更深的金屬灰格子再重匯，跟 Claude 說就好。

`scripts/recolor_sink.py`：從 `scene-v2/blend` 讀原檔、只搬 UV0 到別的色格、重新匯出（可重跑）。
