# 廚房裝飾 decor-v1（12/8）

讓廚房看起來有人在用：鍋具、掛鍋架、時鐘、兩張海報。**掛牆的東西軸心在背面（靠牆那面）底部中心，正面朝 +X**。都沒有碰撞（鍋、平底鍋除外），不會擋到瞬移和手。

| 模型 | 尺寸（cm） | 說明 |
|---|---|---|
| `SM_Pot` | 直徑 27，高 27 | 湯鍋（有蓋），放櫃台或爐子上 |
| `SM_Pan` | 46 × 26 | 平底鍋，握把朝 -X |
| `SM_PotRack` | 寬 100，往下 48 | 牆上的掛鍋桿：2 個平底鍋、湯杓、鍋鏟。軸心 = 桿子高度，建議掛 170 |
| `SM_WallClock` | 直徑 30 | 紅框時鐘（10:10），建議掛 220～230 |
| `SM_Poster_50x70` | 50 × 70 | 膠帶貼的海報，預設 `MI_Poster_Rules`（員工守則：客人永遠是對的（大概）、打完客人要拖地…） |
| `SM_WallFrame_60x80` | 60 × 80 | 金色相框，預設 `MI_Poster_Hygiene`（衛生檢查證明書：合格（應該）） |

海報和相框的材質槽 0 可以互換貼圖（都用 `M_Art_Face`）。「本月最佳奧客」相框先不做。

## 匯入 UE
```
py "D:/rayyo/restaurantsim01/Content/Developers/rayyo/Scripts/import_art_batch.py" decor-v1
```
模型 → `/Game/Art/Environment/Decor/`，海報 → `Textures/Faces`、`Materials/Faces`。

`scripts/`：`make_decor.py`、`make_decor_tex.py`（海報、立牌、情緒圖示的 2D 圖）。
