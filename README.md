# restaurantsim01 — VR 餐廳模擬遊戲

Unreal Engine 5.8.4 · OpenXR · HTC Vive / Vive Pro（SteamVR）

## 第一次取得專案

```bash
git lfs install
git clone https://github.com/<owner>/restaurantsim01.git
cd restaurantsim01
git config core.hooksPath .githooks   # 啟用團隊規則檢查（必做）
git config user.email "<你在 .claude/owners.json 登記的 email>"
```

專案有 C++，需要先安裝 **Visual Studio**（含「使用 C++ 的遊戲開發」工作負載；用 VS 打開專案時，`.vsconfig` 會提示安裝缺少的元件）。

用 UE 5.8.4 開啟 `restaurantsim01.uproject`，第一次打開時 UE 會問要不要編譯模組，按 **Yes**。
如果編譯失敗：在 `restaurantsim01.uproject` 上按右鍵 → Generate Visual Studio project files，再用 VS 打開 `restaurantsim01.sln` 編譯。

## 協作規則

1. **改動前先 pull**：`git pull`
2. **地圖 / 藍圖要先鎖定**（`.uasset` / `.umap` 無法合併）：
   ```bash
   git lfs lock Content/Maps/MainMap.umap
   # 改完並 push 後
   git lfs unlock Content/Maps/MainMap.umap
   ```
   查看誰鎖了什麼：`git lfs locks`
3. **一定要開自己的分支**：`git switch -c <名字>/<功能>`（例如 `ian/kitchen-stove`）。
   - 只能在自己的 `<名字>/*` 分支上 commit / push。
   - 別人的分支可以讀（`git fetch` 後用 `git log`、`git diff`、`git show`），不能改、不能推。
   - 不能直接在 `main` 上 commit。
4. **功能完成 → 推到 `main` 做最終整合**：先把 `origin/main` 合進自己的分支並測試，再 `git merge --no-ff` 進 `main` 後 push（詳細步驟見 [`CLAUDE.md`](CLAUDE.md) 第 4 節）。
5. 只改自己負責的資料夾（見 [`docs/TEAM.md`](docs/TEAM.md)），共用區塊只有組長 alex 能改。
6. 以上規則由 `.githooks/`（commit / push 前檢查）和 `.claude/`（限制每個人的 Claude）自動檢查。

## 進度回報

- 團隊分工：[`docs/TEAM.md`](docs/TEAM.md)
- 整體規劃：[`docs/PLAN.md`](docs/PLAN.md)（企劃 achen 負責）
- 每位組員的進度：[`docs/progress/`](docs/progress/)（每人一個檔案，自己更新自己的）
- 也可以用 GitHub Issues / Projects 追蹤任務。
