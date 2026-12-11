# 窗戶玻璃修正 window-v2（12/11）

`SM_Wall_Window_200` 的玻璃原本是不透明的色票方塊，所以窗外街景（polish-v1）只有門口看得到。

| 改了什麼 | 說明 |
|---|---|
| 拿掉玻璃面 | 刪掉 6 個玻璃面，從窗戶看得到外面 |
| 玻璃反光 | 每格窗戶左上角 2 條細的斜白線，看得出有玻璃，不會擋住街景 |
| 碰撞 | 原本 4 個牆的 UCX 不變，**窗洞多一片 2 cm 的 UCX**，手、東西、客人還是穿不過去，跟有玻璃一樣 |
| 沒變 | 尺寸 200 × 300、軸心、UV1（Lightmap）、窗框、窗台都一樣，主地圖不用重擺 |

```
py "D:/rayyo/restaurantsim01/Content/Developers/rayyo/Scripts/import_art_batch.py" window-v2
```

`scripts/fix_window_glass.py`：從 scene-v2 的 blend 改（`python fix_window_glass.py <scene-v2/blend/SM_Wall_Window_200.blend> <輸出資料夾>`），`render_window_preview.py` 出預覽圖。
