# kuoyc 的進度

**負責項目：** UI / 經濟：評分條、物品欄、客人頭上點單與血條、開始／結算／暫停選單（`Content/UI/`、`Content/Economy/`、`Source/restaurantsim01/UI/`、`Source/restaurantsim01/Economy/`）

## 本週完成
- [x] VR 3D HUD 架構（2026-12-07）：不用改 Pawn、GameMode、地圖
  - `URestaurantHUDSubsystem`（WorldSubsystem）：遊戲開始時，GameMode 是 `ARestaurantGameMode` 才自動生成 `ARestaurantHUDActor`
  - `ARestaurantHUDActor`：自己找玩家 Pawn 的 `UCameraComponent` 掛上去，跟著視線移動；VR 和電腦測試模式都看得到
  - HUD 的 WidgetComponent 都沒有碰撞：凝視射線、右手光線、桌面準心都會穿過去
- [x] 餐廳評分條 `URatingBarWidget`（PLAN 第 8 節）
  - 位置：相機前 80 cm、偏左上（寬約 22 cm）
  - 綁 `ARestaurantGameMode::OnRatingChanged`，開始時用 `GetRating()` 初始化
  - 0～100 進度條 + 數字；30 分（含）以下紅、31～60 黃、61 以上綠
  - 加減分跳出「+5」「-25」浮動文字，往上飄、淡出，1 秒後消失
  - 版面全部用 C++ 的 `WidgetTree` 產生，沒有 WBP
  - PIE 測試（`L_Restaurant`）：HUD 生成、掛到 `BP_RestaurantPawn` 的相機、初始 100；客人紅燈離開時 100 → 75 → 50 → 25 → 0，進度條和紅色「-25」正常
  - 測試工具：`ARestaurantHUDActor` 的 `DebugRatingDelta` 和 Details 按鈕，透過 `AddRating` 走正式的加減分路徑（Shipping 版無效）

## 進行中
- [ ] 物品欄 UI（綁 `URestaurantInventoryComponent` 的 `OnInventoryChanged`、`OnSelectedSlotChanged`）
- [ ] 客人血條、凝視展開的完整點單
- [ ] 開始選單、結算畫面、暫停選單

## 遇到的問題 / 需要協助

**中文字型（PICO 打包）：** 現在用引擎預設字型，編輯器和電腦測試模式正常，但 Android 打包後中文可能變方塊。
- 我會把中文字型（Noto Sans TC，OFL 授權）匯入成 `Content/UI/Fonts/F_RestaurantUI`，程式會自動優先使用它。
- **給 alex：** 這個字型只有 C++ 用路徑讀取，打包時可能不會被 cook。麻煩在 `Config/DefaultGame.ini` 的 `[/Script/UnrealEd.ProjectPackagingSettings]` 加一行：
  `+DirectoriesToAlwaysCook=(Path="/Game/UI")`
- ian 的頭上氣泡（`WBP_OrderBubble`）也有同樣的字型問題，可以一起用這個字型。

**給 ian：**
- 「凝視客人 1 秒展開完整點單」需要 `ACustomer` 實作 `IRestaurantGazeTarget`（或在 `BP_Customer` 加一個凝視元件），現在凝視射線打不到客人。
- 客人血條需要一個掛 Widget 的地方：請在 `ACustomer` 加第二個 `UWidgetComponent`（例如 `HealthBar`），Widget Class 之後用我的類別。
- 開始選單需要「等按下開始才開始」：希望 `CustomerSpawner` 有一個不要在 BeginPlay 自動 `StartLevel()` 的選項。

**給 achen：** PLAN 沒有金錢、價格系統；TEAM.md 寫的「價格 / 收入 / 升級」要不要做？結算畫面的內容（PLAN 15 節）我會提一個版本。

## 怎麼測試評分條
1. 打開 `L_Restaurant`，按 Play（不用頭盔就是電腦測試模式）。
2. 畫面左上方會看到「餐廳評分 100」和綠色進度條。
3. 等第一位客人入座點餐（約 5 秒），按 `~` 輸入 `restaurant.Status`，找出 `Green (...) wants ...` 的桌號。
   - 桌號從 1 開始（1～3），客人是隨機選位子的，不一定在 1 號桌。
   - 指令和桌號之間**要有空格**：`restaurant.WrongItem2` 會顯示 `Command not recognized`。
4. 點餐後約 25 秒內（綠燈 15 秒 + 黃燈 10 秒）輸入 `restaurant.WrongItem <桌號>` → 跳出紅色「-25」，分數變 75，客人離開。
   - 桌子沒有已點餐的客人時會顯示 `Table N has no customer with an order`，分數不變。
5. 等下一位客人點餐，再用 `restaurant.Status` 查桌號，輸入 `restaurant.Serve <桌號>` → 綠色「+5」，75 → 80。
   - 分數是 100 時不會再加，也不會跳字，所以要先扣分。
6. 不用 console 的方法：PIE 時在 Outliner 選 `RestaurantHUDActor_0`，Details 的 `Restaurant|Debug` 有 `Debug Add Five`、`Debug Subtract Twenty Five` 按鈕（只在編輯器 / Development 版有效）。
7. Output Log 篩選 `LogRestaurantUI`：會看到 `rating changed -> 80 (+5)`、`floating text "+5" spawned (green)`、`removed after 1.00 s`。

## 更新日期
2026-12-07
