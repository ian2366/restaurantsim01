# restaurantsim01 — VR 餐廳模擬遊戲

Unreal Engine 5.8 · OpenXR · PICO

## 第一次取得專案

```bash
git lfs install
git clone https://github.com/<owner>/restaurantsim01.git
```

用 UE 5.8 開啟 `restaurantsim01.uproject`。

## 協作規則

1. **改動前先 pull**：`git pull`
2. **地圖 / 藍圖要先鎖定**（`.uasset` / `.umap` 無法合併）：
   ```bash
   git lfs lock Content/Maps/MainMap.umap
   # 改完並 push 後
   git lfs unlock Content/Maps/MainMap.umap
   ```
   查看誰鎖了什麼：`git lfs locks`
3. **功能開分支**：`git checkout -b feature/<名字>-<功能>`，完成後開 Pull Request 合併到 `main`。
4. 每個人的素材盡量放在自己負責的資料夾，減少衝突。

## 進度回報

- 整體規劃：[`docs/PLAN.md`](docs/PLAN.md)
- 每位組員的進度：[`docs/progress/`](docs/progress/)（每人一個檔案，自己更新自己的）
- 也可以用 GitHub Issues / Projects 追蹤任務。
