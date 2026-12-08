# 水槽、砧板、菜刀、打掃用具 kitchen-tools-v1（12/8）

先照 PLAN 7.3 的範圍做預設尺寸（neil 的文件沒寫尺寸），**neil 確認後可以再調**。正面朝 +X（廚房側），軸心在底部中心。先跑 cups-v1（色票 v2）。

| 模型 | 尺寸（cm） | 說明 |
|---|---|---|
| `SM_Sink` | 寬 140 × 深 90 × 高 90（水龍頭到 134） | 水槽櫃，直接取代那一段櫃台（PLAN：x 7.3～8.7、y 6.0～6.9）。水槽 100 × 50、深 26，有洗碗精和海綿。碰撞是空心的，東西放得進槽裡 |
| `SM_Sink_FaucetHandle` | 13 × 13 | 水龍頭的十字把手，獨立出來給 neil 做「水龍頭轉」，掛 `Socket_FaucetHandle`，轉 Yaw |
| `SM_CuttingBoard` | 30 × 45 × 3 | 木砧板（有刀痕），放在櫃台上 |
| `SM_Knife` | 長 32 | 卡通剁刀，軸心在握把中心，刀刃朝 +X、刀口朝下 |
| `SM_MopBucket` | 直徑 40，高 54 | 黃色拖把桶（有水），放打掃區 |
| `SM_WetFloorSign` | 30 × 30 × 63 | 「小心地滑」立牌，材質槽 0 = `MI_WetFloor`。可以在客人被打倒、血漬出現時放一個，黑色幽默 |

## Socket（UE 座標，公分）
| 模型 | Socket | 位置 | 用途 |
|---|---|---|---|
| SM_Sink | `Socket_Faucet` | (-11, 0, 115) | 出水口（水柱、水花從這裡出來） |
| SM_Sink | `Socket_FaucetHandle` | (-33, -10, 90) | 掛 `SM_Sink_FaucetHandle` |
| SM_Sink | `Socket_Basin` | (0, 0, 64) | 槽底中心（菜、碗出現的位置） |
| SM_CuttingBoard | `Socket_Chop` | (0, 0, 3) | 砧板面中心（蔥放這裡） |
| SM_Knife | `Socket_Grip` | (-5.5, 0, 0) | 手握的位置 |

## 匯入 UE
```
py "D:/rayyo/restaurantsim01/Content/Developers/rayyo/Scripts/import_art_batch.py" kitchen-tools-v1
```
水槽、砧板、刀 → `/Game/Art/Kitchen/`；拖把桶、立牌 → `/Game/Art/Props/`；`T_WetFloor` / `MI_WetFloor` → `Textures/Faces`、`Materials/Faces`。

`scripts/`：`make_tools.py`。
