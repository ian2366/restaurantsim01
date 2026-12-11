# CLAUDE.md — restaurantsim01 團隊協作規則

這是多人協作的 VR 餐廳模擬遊戲（Unreal Engine 5.8.4 · OpenXR · HTC Vive / Vive Pro，PC VR）。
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

## 3.1 C++ 程式碼（Source/）

- 專案只有一個模組 `restaurantsim01`。每個人的 C++ 只放在自己的資料夾：

  | 組員 | 資料夾 |
  |---|---|
  | ian | `Source/restaurantsim01/Systems/` |
  | neil | `Source/restaurantsim01/Interaction/` |
  | kuoyc | `Source/restaurantsim01/UI/`、`Source/restaurantsim01/Economy/` |

- UE 的 New C++ Class：Class Type **不要選 Public / Private**，Path 填自己的資料夾。
  `.h` 和 `.cpp` 放在同一個資料夾，不要再建 `Public/`、`Private/`。
- include 別人資料夾的檔案時，路徑從模組根目錄開始寫，例如 `#include "Systems/OrderManager.h"`。
  可以 include、繼承、呼叫別人的類別，但不能改別人的檔案。
- `.Build.cs`、`.Target.cs`、模組主檔（`restaurantsim01.h/.cpp`）和 `Source/` 底下其他沒分配的路徑都是共用區塊。
  需要新增模組相依（例如 `UMG`、`EnhancedInput`）或共用介面，請找組長。
- 改到 header（新增類別、`UPROPERTY`、`UFUNCTION`）時，建議關掉 UE、用 Visual Studio 編譯；Live Coding 容易出錯。
- pull 到別人的 C++ 變更後要重新編譯：打開 `.uproject`，UE 問要不要重建模組時按 Yes。
- `*.sln`、`*.slnx`、`Binaries/`、`Intermediate/` 是自動產生的，不要 commit。

## 4. 分支規則

`<名字>` 就是 `owners.json` 裡的組員代號（例如 `ian`）。

| 動作 | 自己的分支 `<名字>/*` | 別人的分支 | `main` |
|---|---|---|---|
| 讀取（fetch、log、diff、show） | ✅ | ✅ | ✅ |
| 修改檔案、commit | ✅ | ❌ | ❌（只能做合併整合） |
| push | ✅ | ❌ | ✅ 功能完成後做最終整合，**要先問使用者** |

- **一定要開分支才能開始工作**：`git switch -c <名字>/<功能名稱>`，例如 `ian/kitchen-stove`。
- 在 `main` 或別人的分支上，Edit/Write 會被 hook 擋下來。如果被擋了，先切回自己的分支。
- 讀別人的分支時不要切過去改，用這些指令讀：
  ```bash
  git fetch origin
  git log origin/<別人>/<功能>
  git diff main...origin/<別人>/<功能>
  git show origin/<別人>/<功能>:<檔案路徑>
  ```
- 不要 `git merge` 別人的分支到自己的分支；要用到別人的成果，等它先進 `main`，再把 `main` 合進來。

### 功能完成後的最終整合（推到 main）

```bash
git fetch origin
git switch <名字>/<功能>
git merge origin/main          # 1. 先把最新的 main 合進自己的分支，衝突在自己的分支解決
# 2. 在 UE 裡測試沒問題
git switch main
git pull
git merge --no-ff <名字>/<功能>  # 3. 合進 main
git push origin main           # 4. 推上去（Claude 會先問使用者）
git switch <名字>/<功能>          # 5. 切回自己的分支，或開新分支做下一個功能
```

也可以開 Pull Request 合併：`gh pr create --base main`。

## 5. Git 其他規則

- 每次 clone 下來後要先執行一次：`git config core.hooksPath .githooks`（沒設定的話 Claude 的 Edit/Write 會被擋）。
  `.githooks/` 會在 commit 和 push 前檢查分支規則與區塊所有權。
- `git add` 只加自己區塊的檔案，不要 `git add -A` 或 `git add .`；commit 前先用 `git status` 確認清單。
  看到別人區塊的檔案出現在變更清單裡（通常是 UE 自動存檔造成的），先問使用者，不要直接 commit。
- 禁止：`--no-verify`（跳過檢查）、`push --force`、`reset --hard`、`git clean`、刪除別人的分支、改寫已 push 的歷史。
- commit 或 push 之前要先問過使用者。

## 6. 進度回報

- 每個人只更新自己的 `docs/progress/<名字>.md`（範本在 `docs/progress/_TEMPLATE.md`）。
- 整體規劃在 `docs/PLAN.md`（企劃 achen 負責），分工與各區塊說明在 `docs/TEAM.md`。開始做功能前先讀這兩份。

## 7. 專案資訊

- 引擎：UE 5.8.4，VR 用 OpenXR（HTC Vive / Vive Pro，透過 SteamVR 在電腦上執行）。
- `Intermediate/`、`Saved/`、`DerivedDataCache/`、`Binaries/` 是自動產生的，不要 commit。
- 模板資料夾（`XRFramework`、`XRMannequins`、`LevelPrototyping`、`VRSpectator`、`Weapons`）
  屬於共用區塊，要客製化請複製到自己的區塊再改。
