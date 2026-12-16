# 團隊分工

| 代號（分支前綴） | 職位 | 負責區塊（只有本人能改） | 內容範例 |
|---|---|---|---|
| `alex` | 組長 / 技術組長 | 共用區塊：`Content/Core/`、`Content/Maps/`、`Config/`、`Source/`、`Plugins/`、`.uproject`、團隊規則（`CLAUDE.md`、`.claude/`、`.githooks/`） | VR Pawn 基底、GameMode、輸入設定、主地圖整合、建置設定 |
| `ian` | 遊戲系統 | `Content/Systems/`、`Source/restaurantsim01/Systems/` | 點餐 / 出餐流程、料理狀態、計時與關卡進程、存檔 |
| `neil` | 場景互動 | `Content/Interaction/`、`Content/Environment/`、`Source/restaurantsim01/Interaction/` | 可抓取物件、廚具互動、場景擺設、互動觸發 |
| `kuoyc` | UI / 經濟 | `Content/UI/`、`Content/Economy/`、`Source/restaurantsim01/UI/`、`Source/restaurantsim01/Economy/` | VR 選單（開始／暫停／結算）、HUD（評分條、物品欄、凝視圈）、客人點單與血條、配方畫面、音效（經濟系統決定不做，#14） |
| `rayyo` | 美術 | `Content/Art/` | 模型、材質、貼圖、動畫、特效 |
| `achen` | 企劃 | `docs/PLAN.md`、`docs/design/` | 遊戲規劃、關卡與數值設計文件 |

每個人另外都有自己的測試區 `Content/Developers/<代號>/` 和進度檔 `docs/progress/<代號>.md`。

## 共用區塊

`Content/Core/`、`Content/Maps/`、`Config/`、模板資料夾（`XRFramework` 等）、本檔案等共用區塊，
只有組長 `alex` 能改，包括 `owners.json` 的分工與權限調整。需要修改請開 Issue 或找 alex。完整清單在 [`.claude/owners.json`](../.claude/owners.json)。

## 跨區塊合作

- 需要用到別人的資源：在自己的區塊裡**引用或繼承**它，不要直接修改原檔。
- 需要別人改東西：開 GitHub Issue 指派給負責人，或直接找他。
- 主地圖 `Content/Maps/` 由 alex 整合；大家先在 `Content/Developers/<代號>/` 裡用自己的測試地圖開發。
- `Content/` 底下各區塊的資料夾由負責人第一次放資源時自己建立；`Source/restaurantsim01/` 底下的 C++ 資料夾已經建好了。
- C++ 的寫法規則見 [`CLAUDE.md`](../CLAUDE.md) 第 3.1 節。`.Build.cs` 和共用介面由 alex 負責，需要時請找他。
- 共用 C++ 放在 `Source/restaurantsim01/Core/`（alex 維護），大家直接 include 來用：

  | 檔案 | 內容 | 主要使用者 |
  |---|---|---|
  | `Core/RestaurantTypes.h` | `ERestaurantItem`（所有食材、菜色、咖啡、髒碗、打掃用具）、`FRestaurantRecipe` | 全部 |
  | `Core/RestaurantRecipeLibrary.h` | 配方查詢：`FindDish`、`CanPlaceInAssembly`、`GetChoppedResult`、`GetWashedResult`、`IsDish` | neil（組裝區、砧板、水槽）、ian（點餐） |
  | `Core/RestaurantInteractable.h` | 可互動介面 `IRestaurantInteractable`：`GetInteractionText`、`CanInteract`、`Interact` | neil（冰箱、水槽…）、ian（客人） |
  | `Core/RestaurantInventoryComponent.h` | 玩家物品欄（5 格、不可疊加、`OnInventoryChanged` 事件） | kuoyc（物品欄 UI） |
  | `Core/RestaurantItemComponent.h` | 實體物品標籤：掛在可以拿在手上的東西上，Details 設 `Item`。`GetItemOfActor(Actor)` 讀出是哪種物品（沒有元件就是 None），`SetItem` 改種類（切蔥、洗碗）並觸發 `OnItemChanged` | neil（可抓取的食材、料理、碗…）、ian（上菜點判斷放上來的是哪道菜） |
  | `Core/RestaurantGameMode.h` | 餐廳評分：`ReportCustomerServed`（+5）、`ReportCustomerFailed`（-25）、`OnRatingChanged`、`OnGameOver`。暫停：`TogglePause`、`SetRestaurantPaused`、`IsRestaurantPaused`、`OnPauseChanged(bool)` | ian（客人）、kuoyc（評分條、暫停選單） |
  | `Core/RestaurantPointerComponent.h` | 右手光線：指到實作 `IRestaurantInteractable` 的東西就記為目前目標，`OnHoverChanged` 事件 | kuoyc（互動提示 UI） |
  | `Core/RestaurantPunchComponent.h` | 揮拳判定：手速 ≥ 200 cm/s 碰到 Pawn 就 `ApplyDamage` 25 | ian（客人受傷） |
  | `Core/RestaurantPlayerInputComponent.h` | 按鍵。**Focus 3／Cosmos（蘑菇頭）**：右扳機互動、右握把用手抓／放、左蘑菇頭平滑移動、左手 X／Y 往左／右轉 45°、右蘑菇頭左右換物品欄、右蘑菇頭前推瞬移、左 Menu 暫停、B 看配方。**初代 Vive**：右扳機互動、右／左握把下一格／上一格（右手邊有能抓／放的東西時，右握把是抓／放）、左觸控板按左右轉向、按住上下走路、右觸控板瞬移（模板 `IA_Move`）、左 Menu 暫停、右 Menu 看配方。**鍵盤**：E、Tab／Q、M、R。蘑菇頭的 IA 一律用 Axis1D（Axis2D 在 OpenXR 綁不到單軸）。按鍵設定在 `Content/Core/Input/IMC_Restaurant`、`IMC_RestaurantVR`，**兩個都要列在 Project Settings → Enhanced Input → Default Mapping Contexts，不然頭盔收不到手把按鍵**（#19） | — |
  | `Core/RestaurantGazeTarget.h` | 凝視目標介面 `IRestaurantGazeTarget`：`CanGaze`、`GetGazeText`、`OnGazeBegin`／`OnGazeEnd`／`OnGazeTriggered`（看滿約 1 秒） | ian（客人展開點單）、kuoyc（選單按鈕） |
  | `Core/RestaurantGazeButtonComponent.h` | 現成的凝視按鈕（方塊範圍）：設 `Give Item` 看 1 秒就放進物品欄，或綁 `On Gaze Triggered` | neil（冰箱 6 個拿取鍵、咖啡機） |
  | `Core/RestaurantGazeComponent.h` | 玩家的凝視（PLAN 6.2）：從頭部打射線、計時、畫面中央準心。`GetGazeProgress()`（0～1）、`GetGazeText()`、`OnGazeTargetChanged` | kuoyc（凝視進度圈） |
  | `Core/RestaurantHandGrabComponent.h` | 用手抓、放、按（#31，只有 VR）：右手伸到東西旁邊按握把 = 空手互動；拿著東西握住握把，伸到上菜點／放置格／設備旁鬆開 = 放下；手碰到凝視按鈕就觸發（冰箱食材除外，要按握把）。範圍調 `GrabRadius`、`TouchRadius`。玩家身上自動加上 | 不用呼叫：光線指得到、有實作 `IRestaurantInteractable` 的東西手就抓得到。要有**簡單碰撞**擋 Visibility |
  | `Core/RestaurantHeldItemComponent.h` | 手上看得到物品（PLAN 4.5、#31）：物品欄選到的那一格掛在右手（`MotionControllerRightGrip`），電腦測試模式在相機右下方；空格就空手。模型用 neil 的 `UNeilItemVisuals::ApplyItemMesh`，大小調 `IngredientSize`／`DishSize`／`CleaningToolSize`（電腦模式另外用 `DesktopSizeOverrides`）。飛進物品欄的動畫到了手上才出現。戴頭盔調位置：主控台 `restaurant.HandOffset 前 右 上`、`restaurant.HandRotation Pitch Yaw Roll`。玩家身上自動加上 | 不用呼叫；rayyo 換模型會自動更新 |
  | `Core/RestaurantDesktopModeComponent.h` | 電腦測試模式：沒有頭盔時自動開啟，滑鼠轉視角、WASD 走路、準心 + E 互動、左鍵出拳、1～5 物品欄 | 全部（沒有頭盔時測試） |

- 玩家（`Content/Core/BP_RestaurantPawn`）已經掛好以上元件，大家要接的方式：
  - **可互動的東西**（冰箱、水槽、砧板、食材格、客人…）：實作 `IRestaurantInteractable`。玩家「手上拿的東西」就是物品欄目前選的那格，`Interact` 回傳值會放回那一格。物件要有碰撞（Visibility 通道要擋住），光線才指得到。
  - **客人受傷**：覆寫 `TakeDamage` 或綁 `OnTakeAnyDamage`，每拳 25。
  - **物品欄 UI**：綁 `URestaurantInventoryComponent` 的 `OnInventoryChanged`、`OnSelectedSlotChanged`。
  - **凝視**（冰箱拿取鍵、咖啡機、客人點單、選單）：最簡單是加一個 `Restaurant Gaze Button` 元件，擺到按鈕位置、調大小。
    要自己處理的（例如客人）就實作 `IRestaurantGazeTarget`。玩家身上的 `URestaurantGazeComponent` 會自動加上，不用另外掛。
    目標要擋 Visibility 通道，視線才打得到。
  - **暫停選單**（PLAN 6.1）：選單鍵（Vive 左手 Menu、鍵盤 M）會暫停整個遊戲。綁 GameMode 的 `OnPauseChanged`：true 顯示選單、false 收起；
    「繼續」按鈕呼叫 `TogglePause` 或 `SetRestaurantPaused(false)`。暫停中只有勾了 **Tick Even When Paused** 的 Actor 能被凝視
    （Class Defaults → Actor Tick），暫停選單 Actor 記得勾。
  - **配方畫面**（PLAN 6.1、#31）：看配方鍵（Vive 右手 Menu、鍵盤 R）會呼叫 GameMode 的 `ToggleRecipe`，**不會暫停遊戲**。
    綁 `OnRecipeVisibilityChanged`：true 顯示、false 收起；「關閉」按鈕呼叫 `ToggleRecipe` 或 `SetRecipeVisible(false)`。
    暫停、評分扣到 0 時會自動關掉；暫停中、評分扣到 0 之後打不開。關卡時間到／過關的結算畫面要關掉配方的話，呼叫 `SetRecipeVisible(false)`。
  - **沒有頭盔時測試**：直接按 Play 就是電腦測試模式；看著凝視目標不動約 1 秒就會觸發，左上角會顯示凝視進度。
