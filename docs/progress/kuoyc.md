# kuoyc 的進度

**負責項目：** UI / 經濟：評分條、物品欄、客人頭上點單與血條、開始／結算／暫停選單（`Content/UI/`、`Content/Economy/`、`Source/restaurantsim01/UI/`、`Source/restaurantsim01/Economy/`）

## 本週完成
- [x] VR 3D HUD 架構（2026-12-07）：不用改 Pawn、GameMode、地圖
  - `URestaurantHUDSubsystem`（WorldSubsystem）：遊戲開始時，GameMode 是 `ARestaurantGameMode` 才自動生成 `ARestaurantHUDActor`
  - `ARestaurantHUDActor`：自己找玩家 Pawn 的 `UCameraComponent` 掛上去，跟著視線移動；VR 和電腦測試模式都看得到
  - HUD 的 WidgetComponent 都沒有碰撞：凝視射線、右手光線、桌面準心都會穿過去
- [x] 餐廳評分條 `URatingBarWidget`（PLAN 第 8 節）
  - 位置：相機前 1.5 公尺、偏左上（寬約 41 cm，2026-12-08 從 80 cm 調遠並等比例放大）
  - 綁 `ARestaurantGameMode::OnRatingChanged`，開始時用 `GetRating()` 初始化
  - 0～100 進度條 + 數字；30 分（含）以下紅、31～60 黃、61 以上綠
  - 加減分跳出「+5」「-25」浮動文字，往上飄、淡出，1 秒後消失；同時好幾個時往上疊（最多 3 層），不會蓋到分數
  - 版面全部用 C++ 的 `WidgetTree` 產生，沒有 WBP
  - PIE 測試（`L_Restaurant`）：HUD 生成、掛到 `BP_RestaurantPawn` 的相機、初始 100；客人紅燈離開時 100 → 75 → 50 → 25 → 0，進度條和紅色「-25」正常
  - 測試工具：`ARestaurantHUDActor` 的 `DebugRatingDelta` 和 `Debug Add Five`／`Debug Subtract Twenty Five` 勾選框，透過 `AddRating` 走正式的加減分路徑（Shipping 版無效）
- [x] 物品欄 `UInventoryBarWidget`（PLAN 4.5、第 8 節，2026-12-08）
  - 綁 `URestaurantInventoryComponent` 的 `OnInventoryChanged`、`OnSelectedSlotChanged`；格數照 `SlotCount`
  - 每格：編號 1～5、物品中文名稱（ian 的 `UItemNameLibrary::GetItemDisplayName`）、底部類別顏色條（食材橘、處理過淺綠、咖啡咖啡色、料理桃紅、其他灰藍）
  - 選取的格子黃框 + 放大；空格變淡；有變動的格子彈一下；上方「手上：xxx」
  - 圖示：`/Game/UI/Icons/T_Item_<英文代號>`（例如 `T_Item_EggFriedRice`）存在就自動顯示，沒有就只顯示文字
  - 位置：VR 掛在 `BP_RestaurantPawn` 的 `MotionControllerLeftGrip`（只讀取，不改 Pawn），手腕上方、永遠面向玩家；電腦測試模式在相機前 1.6 公尺偏下
  - `ARestaurantHUDActor::GetInventorySlotWorldLocation(SlotIndex)`：每一格的世界座標（給 neil 做食材飛進物品欄的動畫，#17）
  - 測試工具：`DebugGiveItem`（走 `AddItem`）、`Debug Give Random Item`、`Debug Clear Selected Slot`、`Debug Select Next Slot`、`Debug Log Slot Locations`（勾選框當按鈕用：勾一下就執行，然後自動取消）
  - PIE 測試：放入 蛋炒飯／咖啡／洗過的菜／髒碗，格子、名稱、顏色條、黃框、「手上：蛋炒飯」都正確；第 1 格到第 5 格從相機看是由左到右
- [x] 效能與暫停（2026-12-08）
  - 兩個 WidgetComponent 都改成手動重繪（`SetManuallyRedraw`），只在資料變動或動畫播放中才 `RequestRedraw()`
  - HUD Actor 和元件都 `Tick Even When Paused`：暫停中動畫不會卡住、手腕上的物品欄會跟著手
  - 底色加深（白牆前也看得清楚）
- [x] HUD 不會被場景擋住（2026-12-08）
  - 新增材質 `Content/UI/Materials/M_HUDWidget_NoDepth`：從引擎的 `Widget3DPassThrough` 複製，勾了 **Disable Depth Test**
  - `ARestaurantHUDActor` 開始時找到這個材質就套用到評分條和物品欄（找不到就用引擎預設材質，會被擋但不會出錯）
  - PIE 測試：站在入口牆前 1 公尺，面板在牆後面（1.5～1.6 公尺），兩個面板照樣畫在最上面
- [x] 凝視進度圈（#10，2026-12-08）
  - 新增 `UI/GazeRingWidget.h/.cpp`：36 小段排成一圈，從正上方順時針亮起，最後一段漸亮；後面有半透明深色底圈；下方深色圓角底顯示提示文字（例如「查看點單」）
  - 看滿（觸發）時整圈變綠並閃一下；視線移開就消失
  - 資料只讀 alex 的 `URestaurantGazeComponent`（`GetGazeTarget`、`GetGazeProgress`、`GetGazeText`），開始後在執行時把 `bShowReticle` 設成 false（關掉 alex 的暫用準心）
  - `ARestaurantHUDActor` 新增 `GazePanel`：放在正在看的東西的距離（0.5～5 公尺，VR 裡不用來回對焦），畫面上的大小固定（`GazeRingDiameter` = 1.5 公尺外 12 cm）；一樣不做深度測試、暫停中照常更新、只在凝視中重繪
  - 中央小圓點只在 VR 顯示（電腦測試模式已經有 alex 畫的準心）
  - PIE 測試：看著 1 號桌的客人，log 出現 `RestaurantGaze: triggered BP_Customer_C_2`、`GazeRing: completed "查看點單"`，截圖確認綠色整圈和文字
- [x] 物品欄長名稱：4 個字以上（例如「洗過的菜」「生菜沙拉」）改用小一號的字，一行放得下，不會碰到編號

## 進行中
- [ ] 客人展開的完整點單、客人血條（ian 的 API 已經在 main，#9）
- [ ] 暫停選單（alex 的 `OnPauseChanged` 已經在 main，#10）
- [ ] 開始選單、結算畫面（統計 API 已經在 main，#13；收入等 #14 回覆）

## 遇到的問題 / 需要協助

**中文字型（PICO 打包）：** 現在用引擎預設字型，編輯器和電腦測試模式正常，但 Android 打包後中文可能變方塊。
- 我會把中文字型（Noto Sans TC，OFL 授權）匯入成 `Content/UI/Fonts/F_RestaurantUI`，程式會自動優先使用它。
- **給 alex：** 這個字型只有 C++ 用路徑讀取，打包時可能不會被 cook。麻煩在 `Config/DefaultGame.ini` 的 `[/Script/UnrealEd.ProjectPackagingSettings]` 加一行：
  `+DirectoriesToAlwaysCook=(Path="/Game/UI")`
- ian 的頭上氣泡（`WBP_OrderBubble`）也有同樣的字型問題，可以一起用這個字型。

**給 ian：**
- ~~客人凝視、點單事件、血條~~：已在 #9 完成（`OnOrderExpanded`、`OnHealthChanged`；血條由我在執行時動態加 `UWidgetComponent`）。
- 開始選單需要「等按下開始才開始」：希望 `CustomerSpawner` 有一個不要在 BeginPlay 自動 `StartLevel()` 的選項（做開始選單時再確認）。

**給 Huang-Tzu-Chen（#14）：** PLAN 沒有金錢、價格系統；TEAM.md 寫的「價格 / 收入 / 升級」要不要做？結算畫面要不要顯示收入取決於這張，已請 12/10 前回覆。

**打包注意：** `M_HUDWidget_NoDepth`、字型、圖示都是 C++ 用路徑讀取的，打包時要靠上面請 alex 加的 `+DirectoriesToAlwaysCook=(Path="/Game/UI")` 才會被 cook。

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
6. 不用 console 的方法：PIE 時按 `Shift+F1` 叫出滑鼠，在 Outliner 搜尋並選 `RestaurantHUDActor_0`，Details（Window → Details）的 **Restaurant → Debug** 有 `Debug Add Five`、`Debug Subtract Twenty Five` 勾選框，勾一下就執行（只在編輯器 / Development 版有效）。1 秒內勾兩次 `Debug Subtract Twenty Five` 可以看到兩個「-25」上下疊著。
7. Output Log 篩選 `LogRestaurantUI`：會看到 `rating changed -> 80 (+5)`、`floating text "+5" spawned (green)`、`removed after 1.00 s`。

## 怎麼測試物品欄
1. 打開 `L_Restaurant`，按 Play（電腦測試模式）。畫面下方會看到 5 個空格和「手上：（空）」。
2. 拿東西：走到冰箱前，準心對著食材按鈕約 1 秒；或按 `Shift+F1`，在 Outliner 選 `RestaurantHUDActor_0` → Details 的 **Restaurant → Debug** → 勾 `Debug Give Random Item`。
3. 放進去的格子會彈一下、顯示中文名稱和顏色條；按 `1`～`5`、`Tab`、`Q` 切換格子，黃框和「手上：xxx」會跟著變。
4. 暫停測試：按 `M` 暫停，再勾 `Debug Give Random Item`，物品欄照樣更新。
5. VR：戴上頭盔用 VR Preview 開，抬起左手看手腕，物品欄會在手腕上方面向你。
6. 遮擋測試：走到桌子或牆前面（1 公尺以內），物品欄和評分條都不會被擋住。
7. Output Log 篩選 `LogRestaurantUI`：`HUD: using /Game/UI/Materials/M_HUDWidget_NoDepth...`、`Inventory: bound to ...`、`slot 1 None -> Egg`、`selected slot 2`、`inventory panel on left wrist / camera`。

## 怎麼測試凝視進度圈
1. 打開 `L_Restaurant`，按 Play（電腦測試模式），等客人坐下。
2. 準心對著坐著的客人：準心外圍出現一圈，大約 1 秒從正上方順時針填滿，下方顯示「查看點單」。
3. 填滿時整圈變綠、閃一下，客人的點單會展開。視線移開，圈和文字就消失。
4. 遠近測試：從不同距離看客人，圈在畫面上的大小都一樣。
5. VR：戴上頭盔用 VR Preview 開，畫面正中央會有一個小白點（取代 alex 的暫用準心）；看著客人時一樣會出現進度圈。
6. 想看數值：`Shift+F1` → Outliner 選 `RestaurantHUDActor_0` → Details 的 **Restaurant → Debug** → 勾 `Debug Log Gaze`，Output Log 會印出目前目標、進度、圈的距離。
7. 圈太大或太小：同一個 Details 的 **Restaurant → HUD** 改 `Gaze Ring Diameter`（1.5 公尺外的直徑，cm）。

## 更新日期
2026-12-08
