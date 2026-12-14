# 街景彩蛋 easteregg-v1（12/11）

朋友的競選風海報，當成「選完沒撕掉的舊海報」貼在街景裡，不顯眼的小彩蛋。

| 資源 | 路徑 | 說明 |
|---|---|---|
| `T_Backdrop_Street` | `/Game/Art/Textures/Backdrop`（覆蓋） | 只多了電線杆＋海報，其他像素和 polish-v1 完全一樣（同一支腳本、同一個亂數種子，已比對過） |

`SM_Backdrop_Street`、`MI_Backdrop_Street` 都不用動（`Glow 0.8` 是在材質實例上，重匯貼圖不會被蓋掉），alex 擺好的位置也不用改。

## 海報在哪
對面**「頂讓」店門口新加的一根水泥電線杆**上（有橫擔、礙子、變壓器桶和電線），用兩條黑色束帶綁著。約 60 × 80 cm，下緣離地 165 cm。
從入口往外看是在斑馬線右手邊約 7 m，從門口或右邊的窗戶斜看得到，正對門口看不太到。

## 怎麼讓它不顯眼
- 太陽曬褪色：彩度降、對比降、偏舊紙色
- 紙張皺摺＋兩道對折痕、歪 1.6°
- 三個角貼泛黃紙膠帶，右下角被撕掉一塊（露出鐵門）
- 電線杆上還有幾片更舊的殘紙，像一直有人在這根杆子上貼東西

## 匯入 UE
```
py "D:/rayyo/restaurantsim01/Content/Developers/rayyo/Scripts/import_art_batch.py" easteregg-v1
```

`scripts/`：`make_poster_aged.py`（做舊）、`make_backdrop_tex.py`（polish-v1 的街景貼圖腳本＋`--poster` 選項）、`render_backdrop_preview.py`。
```
python make_poster_aged.py src/poster_original.jpg src/poster_aged.png 60
python make_backdrop_tex.py textures/T_Backdrop_Street.png --poster src/poster_aged.png
```
