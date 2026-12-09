# scene-v2（12/9）：Lightmap UV 修正＋吧台放腳空間（#32）

素材：`art_src_1209.zip` → `D:/rayyo/art_src/scene-v2`。匯入：
```
py "D:/rayyo/restaurantsim01/Content/Developers/rayyo/Scripts/import_art_batch.py" scene-v2
```

## 1. Static 燈光全黑（#32 alex 補充）
- 原因：色票 UV0 每個面縮成一點，UE 從 UV0 產生的 Lightmap UV 全擠在一起。
- 修法：35 個場景模型（kit 18、冰箱／咖啡機 5、水槽等 6、廚房裝飾 6）加第二組 UV `UVLightmap`；
  匯入腳本看到 manifest 的 `"lightmap_uv": 1` 就把 Build Settings 設成 Src Lightmap Index 1 → Dst 1，`Light Map Coordinate Index` = 1。
- 形狀、尺寸、碰撞、Socket 都沒變。主地圖要改回 Static 燈的話：Build Lighting 後檢查牆、地板、凳子不再是黑的（alex）。

## 2. 客人腳插進櫃台（#32）
- `SM_Counter_Bar_100` 客人側（-X）下方往內凹 **32 cm**，木檯面照舊伸到邊緣（Z 85～90），腳踏桿移到凹槽裡。
- 坐姿實測：腳尖最前到凳子中心前 58 cm、膝蓋 46 cm；凳子中心離邊緣 40 cm → 伸進櫃台 18 cm，凹 32 cm 夠放。
- 尺寸、軸心、朝向不變（100 × 190 × 90，+X 廚房側）。主地圖 `櫃台_橫`（x 580～1500、y 500～690）換法：
  `SM_Counter_Bar_100` 中心 y 595、Z 0、**Yaw 90**（廚房側朝 +Y、客人側朝座位），x 630、730…1430 共 9 個（580～1480，剩 20 cm 可以用端板或把最後一個往右推）。
- 碰撞 2 塊：檯面整片＋櫃身（客人側邊緣往內 32 cm 起），上菜點（櫃台內 30 cm 的木檯面）不受影響。
