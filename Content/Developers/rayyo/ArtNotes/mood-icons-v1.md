# 客人頭上的情緒圖示 mood-icons-v1（12/8）

256 × 256 透明 PNG，粗深色外框＋白邊，在任何背景上都看得清楚。給 kuoyc 的頭上顯示（PLAN 5.4）或 ian 的客人用。

| 圖示 | 建議用在 |
|---|---|
| `T_Mood_Happy` | 綠燈（耐心充足） |
| `T_Mood_Impatient` | 黃燈（流汗、皺眉） |
| `T_Mood_Angry` | 紅燈（青筋） |
| `T_Mood_Eating` | 吃飯中 |
| `T_Mood_Dizzy` | 被打中、倒地（眼睛轉圈、頭上星星） |
| `T_Mood_Love` | 上對菜的那一刻（+5） |

## 匯入 UE
```
py "D:/rayyo/restaurantsim01/Content/Developers/rayyo/Scripts/import_art_batch.py" mood-icons-v1
```
→ `/Game/Art/Textures/Moods/`，設定 UserInterface2D、沒有 mip（跟 `Textures/Icons` 一樣）。
