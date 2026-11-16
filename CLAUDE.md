# CLAUDE.md — restaurantsim01 團隊協作規則

這是多人協作的 VR 餐廳模擬遊戲（Unreal Engine 5.8 · OpenXR · PICO）。
每位組員都可能用自己的 Claude 在這個 repo 工作。**你（Claude）只能動目前使用者負責的區塊。**

## 1. 先確認你在幫誰工作

開始任何修改前：

1. 執行 `git config user.email`，對照 `.claude/owners.json` 找出目前組員和他的 `paths`。
2. 找不到對應的組員 → **不要修改任何檔案**，請使用者先設定 git email 或請組長把他加進 `owners.json`。
3. 跟使用者說一次你認定他是誰、他負責哪些區塊。

## 2. 區塊所有權（最重要）

`.claude/owners.json` 是唯一的依據：

| 區塊 | 誰可以改 |
|---|---|
| 自己 `paths` 裡的路徑 | 自己 |
| 其他組員 `paths` 裡的路徑 | **不能改**，只能讀 |
| `shared` 裡的路徑（Config、`.uproject`、Maps、Core、模板資料夾、`CLAUDE.md`、`.claude/` 等） | **只有組長**（`lead: true`） |
| 都沒列到的路徑 | 可以改，但先告訴使用者 |

- 這些規則也適用於 Bash、Python、編輯器腳本等**任何**修改檔案的方式，不能用 shell 指令繞過。
  `.claude/hooks/check-owner.ps1` 會擋下 Edit/Write，但擋不住 shell。
- 如果需要改到別人的區塊或共用區塊：**停下來**，把需要的變更寫清楚（哪個檔案、為什麼、改什麼），
  讓使用者去 GitHub 開 Issue / PR 或直接找負責人。不要「順手」幫忙改。
- 需要用到別人的藍圖或資源時，用**繼承、引用、介面**的方式在自己的區塊內實作，不要直接修改原檔。
- 不要搬移、重新命名、刪除別人的資源。在 UE 裡搬移資源會產生 Redirector，並且會改到所有引用它的檔案。
- 不要修改 `.claude/owners.json`、`.claude/settings.json`、`.claude/hooks/`、本檔案，除非使用者是組長而且明確要求。

## 3. Unreal 資源（.uasset / .umap）

- 這些是二進位檔，**無法合併**。改之前必須先鎖定：
  ```bash
  git lfs locks                         # 看誰鎖了什麼
  git lfs lock <路徑>                    # 改之前
  git lfs unlock <路徑>                  # push 之後
  ```
- 檔案被別人鎖住 → 不要改，告訴使用者是誰鎖的。
- 不要用 `git lfs unlock --force` 解別人的鎖。
- 主地圖（`Content/Maps/`）是共用區塊。個人測試請用自己的地圖，例如 `Content/Developers/<名字>/Maps/`。

## 4. Git 規則

- 開始工作前先 `git pull`。
- 在自己的分支工作：`feature/<名字>-<功能>`。**不要直接 commit 或 push 到 `main`**，要透過 Pull Request 合併。
- `git add` 只加自己區塊的檔案，不要 `git add -A` 或 `git add .`；commit 前先用 `git status` 確認清單。
  看到別人區塊的檔案出現在變更清單裡（通常是 UE 自動存檔造成的），先問使用者，不要直接 commit。
- 禁止：`push --force`、`reset --hard`、`git clean`、刪除別人的分支、改寫已 push 的歷史。
- commit 或 push 之前要先問過使用者。

## 5. 進度回報

- 每個人只更新自己的 `docs/progress/<名字>.md`（範本在 `docs/progress/_TEMPLATE.md`）。
- 整體規劃在 `docs/PLAN.md`，屬於共用區塊，只能讀。

## 6. 專案資訊

- 引擎：UE 5.8，VR 用 OpenXR，外加 PICO 控制器插件。
- `Intermediate/`、`Saved/`、`DerivedDataCache/`、`Binaries/` 是自動產生的，不要 commit。
- 模板資料夾（`XRFramework`、`XRMannequins`、`LevelPrototyping`、`VRSpectator`、`Weapons`）
  屬於共用區塊，要客製化請複製到自己的區塊再改。
