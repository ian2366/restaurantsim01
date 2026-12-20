# alex 的進度

**負責項目：** 技術組長 — 共用區塊、C++ 模組與建置設定、共用介面、VR Pawn、GameMode、輸入設定、主地圖整合、PICO 打包

## 本週完成
- [x] 建立 C++ 模組 `restaurantsim01`，把 `Source/` 子資料夾分給 ian、neil、kuoyc
- [x] `.gitignore` 排除 `*.slnx`，加入 `.vsconfig`
- [x] 更新 `CLAUDE.md`（C++ 規則）、`docs/TEAM.md`、`README.md`，引擎版本改為 5.8.4
- [x] `Build.cs` 加入模組根目錄 include 路徑；Target 改用 UE 5.8 include 順序

- [x] 共用 C++（`Source/restaurantsim01/Core/`）：物品類型、配方、可互動介面、物品欄、餐廳評分 GameMode
- [x] `Build.cs` 加入 `EnhancedInput`、`HeadMountedDisplay`、`UMG`、`Slate`、`SlateCore`

- [x] `Content/Core/`：`BP_RestaurantPawn`（複製 `BP_XRPawn`，加上物品欄元件）、`BP_RestaurantGameMode`（繼承 `RestaurantGameMode`）
- [x] 專案預設 GameMode 改為 `BP_RestaurantGameMode`

- [x] 主地圖 `Content/Maps/L_Restaurant`（15m × 10m 方塊配置，照 PLAN）
- [x] Unreal MCP + EditorToolset（Claude 可以直接操作開著的 UE）
- [x] VR 輸入：右手光線 + 扳機互動、揮拳傷害、物品欄切換格子（C++ 元件，已掛到 `BP_RestaurantPawn`）

- [x] PICO（Android）打包：第一個 APK 打包成功（arm64、Android 10 以上、OpenXR、`pvr.app.type=vr`）
- [x] 修 hook：組員可以改自己 `Source/` 底下的資料夾；新增 `CleanBowl`；評分上限 100（ian 的需求）

- [x] `BP_RestaurantGameMode` 的 Default Pawn Class 改成 `BP_RestaurantPawn`（原本是引擎的 DefaultPawn）
- [x] `L_Restaurant` 的 World Settings 拿掉 GameMode Override（原本是模板的 `BP_XRGameMode`，評分不會動）
- [x] `L_Restaurant` 對齊 `docs/PLAN.md` 7.3 參考座標：
  - 入口在上方牆（x 10.8～12.4m）；排隊區在左上角（0～6.8 × 0～2.0m），12 個排隊點（2 排 × 6）
  - 3 張凳子（x 6.9 / 10.1 / 13.3m，y 4.0m）面向 L 形櫃台；拿掉原本的小桌子
  - L 形櫃台：橫段 x 5.8～15 × y 5.0～6.9、直段 x 5.8～6.7 × y 5.0～8.1；櫃台上由左到右：水槽、組裝區、砧板
  - 廚房後牆：食材放置格 8 格、咖啡機、冰箱；玩家起點 (13.7, 7.9) 面向客人
- [x] 客人接進主地圖：`Customers` 資料夾裡有 Seat1～3、Table1～3（櫃台桌面）、Queue1～12、`CustomerSpawner`（`BP_Customer`，放在門口）
  - Play 測試：客人到店 → 入座 → 點餐 → 轉黃燈正常，評分從 100 開始
- [x] 電腦測試模式 `Core/RestaurantDesktopModeComponent`：沒有頭盔時自動開啟（`RestaurantPlayerInputComponent` 加上去）
  - 滑鼠轉視角、WASD 走路（Shift 快跑）、準心 + E 互動、左鍵出拳、1～5 / Tab / Q 物品欄
  - 光線改從畫面中央射出、加長到 10m；指到東西但太遠會提示
  - 有頭盔（VR Preview、PICO）時完全不啟動
- [x] Gaze 核心元件（PLAN 第 2、6.2 節，課程必用）：
  - `IRestaurantGazeTarget` 介面：Actor 或元件都能實作；看滿停留時間（預設 1 秒）觸發一次，移開再看才會再觸發
  - `URestaurantGazeButtonComponent`：現成凝視按鈕，`Give Item` 看滿就放進物品欄（滿了不觸發）
  - `URestaurantGazeComponent`：玩家身上自動加上；從頭部打射線、畫面中央準心會變大變綠；UI 用 `GetGazeProgress()`
  - 測試：玩家正前方放一個 `Give Item = Coffee` 的凝視按鈕，看 1 秒物品欄拿到 1 杯咖啡（只觸發一次）
  - 用法寫在 `docs/TEAM.md` 的共用 C++ 表格
- [x] 瞬移範圍（PLAN 7.4）：`L_Restaurant` 的 NavMeshBoundsVolume 收緊到餐廳地板（x 0～15m、y 0～10m、z -0.5～0.5m）
  - 原本高度到 2m，櫃台、後牆櫃、凳子、冰箱頂面都會長出 NavMesh，可以瞬移上去；現在只有地板有
  - 不含門外；廚房走道、排隊區都可以瞬移
  - 客人移動不用 NavMesh，不受影響
- [x] 暫停（PLAN 6.1 選單鍵）：`ARestaurantGameMode` 加 `TogglePause` / `SetRestaurantPaused` / `OnPauseChanged`
  - 選單鍵：PICO 左手 Menu、鍵盤 M；暫停中也能按
  - 暫停中凝視只對勾了 Tick Even When Paused 的 Actor（暫停選單）有效；電腦測試模式只能轉視角
  - 暫停選單畫面由 kuoyc 做（綁 `OnPauseChanged`）
- [x] 共用物品標籤 `Core/RestaurantItemComponent`（#3 第 3 點、#4）：實體物件標記是哪種 `ERestaurantItem`
  - `GetItemOfActor`、`FindItemComponent`、`SetItem` + `OnItemChanged`
  - 先做好備用：achen 在 #4 選 A/C（實體料理）時 neil、ian 直接用；選 B 也不影響任何東西
- [x] 主地圖放入 neil 的冰箱、咖啡機（#15，已關閉）：
  - 刪掉原本的冰箱、咖啡機方塊和文字標籤（咖啡櫃保留）
  - `BP_Fridge` (1400, 955, 0)、`BP_CoffeeMachine` (1200, 955, 90)，Yaw -90 面向餐廳，放在 `Blockout/Counter`
  - 電腦測試模式：冰箱 6 顆凝視按鈕、咖啡機招牌都能拿到東西
- [x] 主地圖燈光（#17，neil 回報廚房和左下角太暗）：
  - 原因：燈光資料是重新排版前建置的，一直沒重建；室內也沒有任何燈
  - 新增 6 盞 Static 暖色點光源（`Lighting & Nav/Interior`）：廚房 2 盞 15 cd，座位、用餐區、排隊區、打掃用具區各 10 cd
  - 太陽 10 → 5 lux，白色方塊比較有明暗；重新 Build Lighting
  - Static 燈只在建置時烘焙，PICO 上沒有執行成本
- [x] 關閉 #13（結算統計）：ian 的 getter 已經在 main，kuoyc 有缺再重開

### 2026-12-09
- [x] 主地圖放 neil 的工作台（#17，`76668e5`）：
  - `BP_Sink` (800, 645, 90)、`BP_AssemblyStation` (970, 645, 90)、`BP_CuttingBoard` (1445, 645, 90)，Yaw 90（正面朝廚房，水龍頭在客人側）
  - `BP_CleaningToolStand` (80, 900, 0) 左下角；刪掉這 4 個的方塊和文字標籤；重新 Build Lighting
  - 血漬不用擺：客人被打倒時 `BP_Customer` 會自己生成 `BP_BloodStain`
  - 電腦測試模式：砧板切蔥、水槽洗菜、組裝區做沙拉、拖把架拿和放都正常
- [x] 凝視按鈕也能用光線＋扳機選（#30，`60a6e85`）：
  - `URestaurantGazeButtonComponent` 實作 `IRestaurantInteractable`：扳機（電腦測試模式 E）馬上觸發，跟看滿一樣；`bAllowPointer` 可以個別關掉
  - `URestaurantPointerComponent` 先找打到的元件再找 Actor（新增 `GetHoveredTarget()`）；暫停中也能用，但只認暫停選單（跟凝視同規則）
  - `URestaurantGazeComponent::MarkTriggered`：按了扳機繼續盯著不會再觸發一次
  - 開始選單、暫停選單、結算、冰箱、咖啡機都自動支援，kuoyc 和 neil 的程式不用改；PIE 測過，24 個自動化測試全過
- [x] 打包 cook 資料夾（kuoyc 要的）：`DefaultGame.ini` 加 `/Game/UI`、`/Game/Art/Textures/Icons`
- [x] 座位（#25 rayyo 的建議，`69ab95e`）：
  - 座位點 Seat1～3：Z 160 → 90（客人原本浮在半空）、y 4.0 → 4.6（凳子中心離櫃台 40 cm）
  - 白色凳子方塊換成 rayyo 的 `SM_Stool`（座高 66 cm）
  - 坐著時腳會插進櫃台 → 開 #32 請 rayyo 調坐姿或確認吧台模型下方有放腳的空間
- [x] Issue 整理：關閉 ian 做完的 #7、#9；開 #31 請 ian 整局試玩（回報：碗沒有用途，等 achen 決定）
- [x] 主地圖換上 rayyo 的場景套件 kit-v1（`f0628c3`）：地板、天花板、牆、門窗、柱子、吊燈、菜單板、層架、盆栽、排隊欄杆

### 2026-12-10
- [x] 吧台（#32）：`櫃台_橫` 白色方塊換成 9 個 `SM_Counter_Bar_100`（x 630～1430、y 595、Yaw 90，`Kit/Counter`），客人側下方凹 32 cm 放腳
- [x] 門口空氣牆（#31 第三輪第 1 點）：`EntranceBlocker`（x 1060～1260、y -20～0，InvisibleWall、遊戲中隱藏）；客人在 y 60 生成／離開，不會碰到
- [x] 有光沒燈具（#31 第三輪第 2 點）：6 盞天花板燈都加上 `SM_PendantLamp`（`Kit/Lights`），燈降到 z 222（跟吧台吊燈一樣）
- [x] 燈光調整：
  - 試過改回 Static（rayyo 修好 Lightmap UV）→ **不採用**：neil 的互動物件（水槽、砧板、組裝區、咖啡機）是 Movable，Static 燈照不到；吧台 Lightmap 解析度低，陰影一塊一塊。室內燈維持 Movable
  - 廚房（西、東、工具區）改偏黃 RGB 255/200/120，亮度 50→30、40→25 cd
  - 吧台 3 盞吊燈照射範圍 800→250，只照吧台，不讓廚房檯面泛白；用餐區不變
- [x] 水龍頭改金屬色的建議補在 #45（rayyo 的模型）
- [x] 水槽和吧台重疊（#43）：拿掉 `Counter_Bar_730`、`830`，改成只有客人側的吧台（深度 ×0.52，y 500～600）＋水槽兩側補 `SM_Counter_100`（x 680～729、870～880）；`BP_Sink` 沒動。座位 1 的放腳凹槽變 16.6 cm（其他 32 cm）
- [x] `ERestaurantItem` 的 `DirtyBowl`、`CleanBowl` 決定**保留**，只在 `RestaurantTypes.h`、`RestaurantRecipeLibrary.cpp` 標註「已不使用（#31）」：enum 不能刪中間的值（已存檔的資源用數字記錄），neil、ian 的程式和測試也還有用到
- [x] 審核並合併 achen 的 PR #35（PLAN.md，`6939537`）：對照程式碼，耐心、來客、血漬、過關、星星、結局的數字都一致
- [x] Issue 整理：關閉已完成的 #4、#5、#6、#8、#16、#33、#36；#19 提醒 ian 回覆 Vive 型號；#44 通知 ian neil 的 `IsSeatStained`／`OnCleaned` 已在 main
- [x] Vive 草稿分支 `alex/vive-headset` 合進最新 main（`41081aa`，能編過，**還沒合進 main**）：假設 Vive / Vive Pro（PC VR）；如果是一體機要再改按鍵和 `DefaultEngine.ini` 的 Android 設定
- [x] 自動化測試 33 個全過（ian、neil、kuoyc 12/10 的變更合在一起）
  - 命令列要用 `-RenderOffscreen`，**不要用 `-nullrhi`**：不開渲染時 Niagara 特效不會啟動，`Restaurant.Neil.Blueprint.BloodStain` 會誤報失敗

### 2026-12-11
- [x] 審核並合併 ian 的 PR #51（Vive，#19）：`Vive_*` 按鍵名稱在 UE 5.8 都有；`PICOController` 不在 repo 的 `Plugins/`，從 `.uproject` 拿掉沒問題
- [x] `Config/DefaultEngine.ini` 刪掉 `AndroidRuntimeSettings` 整段（含 PICO 的 `pvr.app.type`），PR #51 的請求；`Config/Android/AndroidEngine.ini` 是模板預設，只影響 Android，保留
- [x] 看配方鍵（#31 第 3 點、PLAN 6.1）：Vive **右手 Menu**、電腦測試模式 **R**
  - `ARestaurantGameMode`：`ToggleRecipe` / `SetRecipeVisible` / `IsRecipeVisible` / `OnRecipeVisibilityChanged`；不會暫停遊戲
  - 暫停、評分扣到 0 時自動關閉，暫停中、扣到 0 之後打不開
  - 配方畫面由 kuoyc 做（綁 `OnRecipeVisibilityChanged`），用法寫在 `docs/TEAM.md`
  - 新增 `Core/RestaurantCoreTests.cpp`：`Restaurant.Alex.Recipe.Toggle`；`Restaurant` 自動化測試 37 個全過（`-RenderOffscreen`）
- [x] 主地圖放置區（#31，ian 的 `AItemStorageSlot`）：廚房後牆 8 格 `StorageSlot1～8`（x 716～1074、y 955、z 90，`Blockout/Storage`）
  - 放在 `食材櫃` 頂面；rayyo 的托盤已經自動套用，原本當記號的 8 塊白板 `食材放置格1～8` 刪掉
  - HitBox 用預設 30 × 30 × 20 cm（格子間距 51 cm，不會重疊）
- [x] 主地圖 13 個 TextRender 標記（入口、排隊區、座位 1～3、放置格 1～8）設成 Actor Hidden In Game，編輯器裡照樣看得到
- [x] 窗外街景（#31，rayyo 的 `SM_Backdrop_Street`，`Kit/Backdrop`）：只有兩面外牆有窗或門
  - 入口牆 (1160, -10, 0) Yaw 90（兩扇窗＋門）、左牆 (-10, 500, 0) Yaw 0（一扇窗）；右牆、後牆沒有窗，不用放
  - Cast Shadow 關掉、NoCollision、Movable（不用烘焙光照）
  - PIE：托盤顯示正常、文字標記不見、窗外看得到街景，log 沒有錯誤

### 2026-12-12
- [x] Vive 手把按鍵修正（#19，分支 `alex/vive-input`）
  - **發現：頭盔上我們的按鍵全部收不到。** OpenXR 只為 Project Settings 的 Default Mapping Contexts 建立手把動作（引擎 `OpenXRInput.cpp`），
    `RestaurantPlayerInputComponent` 原本在執行時 `NewObject` 建 IMC → 扳機互動、切格子、暫停、看配方在 Vive 上都沒反應；電腦測試模式走鍵盤所以測不出來
  - 模板 `IMC_Default` 的衝突：右觸控板一碰就瞄準瞬移、左觸控板一碰就轉向、左右 Menu 會開模板的 `BP_Menu`
  - 新增 `Content/Core/Input/`：`IMC_Restaurant`（Vive＋鍵盤）、`IMC_RestaurantVR`（取代 `IMC_Default`，只留瞬移）、7 個 `IA_Restaurant_*`；`DefaultInput.ini` 改列這兩個；`BP_RestaurantPawn` BeginPlay 改加 `IMC_RestaurantVR`
  - 按鍵分配：右扳機＝互動、**右握把／左握把＝下一格／上一格**、左 Menu＝暫停、右 Menu＝看配方、**左觸控板按左右＝快速轉向 45°**（以頭為中心，C++）、**右觸控板按下＝瞬移**（只碰到不會動）
  - 握把鍵原本是模板的抓取，主地圖和 neil 的互動都沒有用到 `GrabComponent`
  - 新測試 `Restaurant.Alex.Input.ViveMapping`（每個 Vive 鍵只設定一次、`IMC_Default` 沒有回來）、`Restaurant.Alex.Input.SnapTurn`；`Restaurant` 自動化測試 40 個全過
  - 已合進 main（`3996770`）
- [x] 清掉 Android 設定（分支 `alex/cleanup-config`）：
  - `.uproject` 關掉引擎預設開啟的 `AndroidFileServer` 插件；不關的話編輯器每次啟動都會把 `DefaultEngine.ini` 的 `AndroidFileServerRuntimeSettings` 段落（含隨機 token）寫回去
  - 刪掉 `DefaultEngine.ini` 的那段設定、刪掉 `Config/Android/AndroidEngine.ini`（模板給一體機的設定，我們只打包 Windows）
  - `DefaultEngine.ini` 的 `r.Mobile.*`、`vr.MobileMultiView` 是 VR 模板預設，PC 上不會用到但也沒影響，保留；`LinuxTargetSettings` 的 Vulkan 是 Linux 用的，不是 Android
- [x] `docs/TEAM.md` kuoyc 那行拿掉「價格 / 收入 / 升級系統、經濟數值表」（#14 決定不做經濟系統），改成實際在做的 UI 項目

### 2026-12-13
- [x] 審核並合併 achen 的 `achen/plan-1213`（PLAN.md：Vive 按鍵、左手配方卡、手上看得到物品，`306eba8`）
- [x] 手上看得到物品（#31、PLAN 4.5，PR #52，**已合進 main `466eae2`**）：
  - 新增 `Core/RestaurantHeldItemComponent`：物品欄選到的那一格掛在右手 `MotionControllerRightGrip`；電腦測試模式掛在相機右下方；空格就空手
  - 模型用 neil 的 `UNeilItemVisuals::ApplyItemMesh`，模型中心對準手；大小：食材／咖啡 12 cm、菜 18 cm、拖把 70 cm（`SizeOverrides` 可以個別調）
  - 沒有碰撞，不擋光線、出拳、凝視；`RestaurantPlayerInputComponent` 自動加上，`BP_RestaurantPawn` 不用改
  - 新測試 `Restaurant.Alex.HeldItem.FollowsSelectedSlot`
  - 待確認：VR 握把的位置和角度要戴頭盔調（`HandOffset`、`HandRotation`）
  - 已推上 origin（`2b229c8`），在 #31 留言通知大家；問 kuoyc 能不能加「物品欄這一格現在顯示什麼」的函式，讓手上的模型等飛入動畫到了再換
  - 開 PR #52（`alex/held-item` → `main`），在 #31 通知大家
  - 這台電腦的 UE 在 `C:/Users/alex9/Epic Games/UE_5.8`：命令列編譯成功，`Restaurant` 自動化測試 43 個全過
  - PIE 截圖（MCP，用 kuoyc HUD 的 `DebugGiveItem`）：電腦測試模式原本太低（蛋炒飯只看得到上半部）→ `DesktopOffset` 改成 (50, 22, -13)，新增 `RotationOverrides`，拖把往前傾 25 度（`52bf404`）；蛋、咖啡、蛋炒飯、拖把都正常
  - PR #52 合進 main（`466eae2`），在 #31 通知大家 pull 後要重建模組
  - 還沒做：VR 實機看右手位置（等 ian，#19）；飛入動畫還沒到右手就先拿著（等 kuoyc 的 HUD 函式）
- [x] 關閉 #43（neil 的試玩回報）：水槽和櫃台重疊（12/10 修好）、物品欄提早彈一下（kuoyc `bca3337`＋neil `03460ab`）、洗過的菜模型（rayyo PR #49）都處理完了
- [x] #19 提醒 ian 借頭盔實機測試：附上 9 項測試清單（光線、扳機、揮拳、握把、左右 Menu、左右觸控板、開始選單）和回報方式
- [x] Windows 打包（PC VR，Development）：`RunUAT BuildCookRun` 成功，10 分 48 秒，cook 沒有錯誤和警告（只有 Visual Studio 版本比建議的新）
  - 輸出在 repo 外：`Documents/restaurantsim01_builds/Windows/restaurantsim01.exe`（約 1.1 GB），整個資料夾複製過去就能跑，不用裝 UE
  - 沒頭盔自動進電腦測試模式；開 SteamVR + Vive 就是 VR 模式，ian 借到頭盔可以直接用這個測
- [x] 查 Message Log 的 `M_Art_Palette` 地圖檢查警告：rayyo 的材質沒勾 `Used with Static Lighting`（12/10 開始出現），開 #53 請 rayyo 修，附上修法；材質是 rayyo 的區塊，我們沒改
- [x] 清分支：本機 34 個已合進 main 的 `alex/*` 分支用 `git branch -d` 刪掉；origin 上 7 個已合併的 alex 分支要在 GitHub 或自己下指令刪
- [x] 12/14 Focus 3 實測手把完全沒反應（#19）→ `alex/focus3-input`：任何 HTC 頭盔都能玩
  - 原因：IMC 只有 `Vive_*`（初代觸控板手把），UE 5.8 內建 OpenXR 不認得 Focus 3／Cosmos 手把
  - 新外掛 `Plugins/RestaurantXRControllers`：註冊 Focus 3、Cosmos 的 interaction profile（HTC 的 OpenXR 擴充，選用：執行環境不支援就跳過）和 KHR Simple Controller 的按鍵
  - IMC 加上 `ViveFocus3_*`、`ViveCosmos_*`、`OculusTouch_*`、`ValveIndex_*`、`SimpleController_*`：右扳機互動、握把換格、左 Menu 暫停、B 看配方、右蘑菇頭瞬移（`IA_Move`）、左蘑菇頭轉向（新的 `IA_Restaurant_TurnStick`，推一次轉 45°，回中間才能再轉）
  - log 會寫執行環境和手把的 interaction profile（`RestaurantPlayerInput: left/right controller profile ...`）
  - **MSVC 14.52 的坑**：`IModularFeature` 是空的基底，14.52 轉指標時位移 7、Epic 編的 OpenXRHMD 用 8 → 外掛一載入就當機。改成自己算位移註冊（見外掛裡 `GetFeaturePointer` 的註解）
  - `Tools/Release/StartVR_SteamVR.bat`：自動找 SteamVR，用 `XR_RUNTIME_JSON` 讓遊戲用 SteamVR 的 OpenXR（不改電腦設定）；**只能用 ASCII**（UTF-8 中文 cmd 會讀錯），路徑有 `(x86)` 要用 `goto`＋延遲展開
  - 打包加 `bIncludeAppLocalPrerequisites`／`bIncludePrerequisites`：VC++ DLL（14.50）放在 exe 旁邊，確認過涵蓋 exe（14.52 編譯）用到的全部函式，測試電腦不用另外裝
  - `Tools/Release/README_VR.txt`：測試電腦需求、怎麼開、按鍵、出問題帶回哪個 log
  - 新測試 `Restaurant.Alex.Input.ThumbstickMapping`、`Restaurant.Alex.Input.TurnStick`
  - 新 Release `focus3-2026-12-14`、開 #60 給 ian（打包版操作說明＋測試清單）
- [x] 合 rayyo 的 PR #56（女性客人、蔥末裝碗）、#57（街景彩蛋）：衝突只在 `docs/progress/rayyo.md`，兩邊的內容都保留，沒改文字
- [x] 手上物品（#31 ian 12/13 回饋，`alex/held-bowl-mop`）
  - 做好的菜放在碗裡：菜下面加 `SM_CleanBowl`（跟上菜點一樣疊法），菜＋碗一起縮放到 `DishSize`
  - 清血漬時出現兩支拖把：neil 的拖地動畫（`ABloodStain::IsMopping`）播放中，手上的拖把先藏起來，播完再出現；neil 的程式沒改
  - `Restaurant.Alex.HeldItem.FollowsSelectedSlot` 加碗、拖把的檢查；遊戲截圖確認蛋炒飯在碗裡
  - 合進 main（`2670edc`），在 #31 通知 ian、neil、rayyo
  - 「電腦模式拖把太長擋畫面」這次沒改，等 VR 實測看手上的位置再一起調
- [x] 重新打包（main `2670edc`）並更新 Release `focus3-2026-12-14` 的 zip（541 MB），#60 的連結不用換
  - 打包版截圖確認菜在碗裡、不會當機；`Restaurant` 自動化測試 45 個通過（只有 neil 的 `BloodStain` 在 nullrhi 下照舊失敗）
  - 場景顏色正常（#53 的材質修正 PR #55 已經在 main）
- [x] 整理分支和 issue
  - 刪掉已經合進 main 的 `alex/*` 分支：本機 3 個（`git branch -d`）、origin 4 個（`focus3-input`、`held-bowl-mop`、`progress-1214`、`vr-startup-fix`）
  - 關閉 #50（女性客人已經跟著 PR #56 進 main）
  - 檢查其他 open 的 issue：#60、#59、#54、#31 都還在進行，不能關；#17 大部分做完，留言問 neil 能不能關、揮手切菜／刷洗另外開新 issue
- [x] 12/15 重新打包（main `73460d3`）並更新 Release `focus3-2026-12-14`（zip 568 MB），給明天 15:00 實機測試用
  - 包含 kuoyc 的 #59（物品欄在左手右邊、配方卡在左手上方、開始選單 Focus 3／Cosmos 按鍵說明）、ian 的 #50（客人隨機男女）
  - #54：`DefaultGame.ini` 加 `+DirectoriesToAlwaysCook=(Path="/Game/Art/Props")`（`alex/cook-props` → main `73460d3`）；菜、蔥的模型是執行時用路徑載入，之前沒打包進去
  - 打包版電腦模式 `restaurant.GiveMe Vegetable`：菜馬上出現在手上、不會當機；build manifest 有 `SM_Ing_Vegetable`、`SM_Ing_Scallion`
  - 在 #60 通知 ian、kuoyc；另外列給 ian 的操作變化：按鍵沒改，配方卡跟著左手、沒有關閉按鈕（再按一次看配方鍵收起）、暫停時自動收起
  - 還沒在頭盔上看物品欄和配方卡的位置，等 12/15 實測

### 2026-12-16
- [x] 12/15 實測回饋（#60 第 3、4 點，`alex/stick-move`）：
  - **平滑移動**：左蘑菇頭像 WASD 一樣走（`SmoothMove`，照頭看的方向，`MoveSpeed` 200 cm/s），撞到櫃台、牆、客人會停或沿著滑；碰撞跟電腦模式共用 `MoveWithCollision`。右蘑菇頭瞬移保留
  - **轉向**從左蘑菇頭改到左手 X（左）／Y（右）；**換物品欄**從握把改到右蘑菇頭左右推；握把空出來（之後 #31 用手抓）
  - 初代 Vive 沒有空的按鍵：握把換格不變，左觸控板左右轉向不變，新增按住上／下走路
  - 瞬移門檻 0.2 → 約 0.68（`IMC_RestaurantVR` 的 DeadZone）：不然右蘑菇頭往旁邊推換格時稍微偏上就會瞬移
  - 蘑菇頭的 IA 一個軸一個 Axis1D：UE 的 OpenXR 把 Axis2D 的 IA 宣告成向量，綁不到 `thumbstick/x`
  - **打不到客人**：拳頭半徑 8 → 15 cm、手速門檻 200 → 150 cm/s；手已經在客人身上再揮也算（每幀檢查手掃過的地方）；手速改算相對玩家的，走路、瞬移不會變成出拳
  - 測試：新增 `SlotStick`、`SmoothMove`、`Punch.SwingInsideTarget`；56 個通過（只有 neil 的 `BloodStain` 在 nullrhi 下照舊失敗）
  - 還沒在頭盔上測
- [x] 用手直接抓、直接按（#31 ian 的提案，`alex/hand-grab`）：新元件 `URestaurantHandGrabComponent`，只有 VR 有作用，光線和凝視照舊
  - 右握把按下 = 抓、鬆開 = 放（新 IA `IA_Restaurant_Grab`）；初代 Vive 的右握把手邊有東西時抓／放，沒有時照舊換格；手碰到凝視按鈕就觸發（冰箱食材要按握把）
  - 防誤觸：抓起來原地鬆開不會放回去；打到人或手還在揮時鬆開不會放；不會直接塞給客人，只能放桌上
  - 光線和手共用 `URestaurantPointerComponent::InteractWith`，其他人的藍圖和程式都不用改
- [x] 手上的東西等飛入動畫到了才出現（#31）：`GetDisplayedItemAt`；在主地圖拿蛋確認物品欄和手上同時出現
- [x] 電腦模式的拖把縮短（70 → 32 cm）、往右移，整支看得到、不擋畫面
- [x] 測試：新增 `HandGrab.GrabPlaceTouch`；57 個通過（`BloodStain` 在 nullrhi 下照舊失敗）。主地圖的砧板、水槽、組裝區、拖把架、咖啡機、冰箱手都碰得到。**還沒在頭盔上測**
- [x] Issue：關 #54、#61，更新 #60 的按鍵表

### 2026-12-20
- [x] Issue：關 #60（VR 實測操作說明）、#31（整局試玩回報）
- [x] 回覆 #63（neil 的砸食材）：`IA_Restaurant_Throw` 先不加，照 neil 現在自己讀左扳機和 F 的做法
  - `Config/DefaultInput.ini` 的 `IMC_Weapon_Left` 要留著（左扳機靠它送給 OpenXR）
  - 確認過 `IMC_RestaurantVR` 沒有綁左扳機，互動只在右扳機；左扳機先保留給丟食材
  - 之後要加 `IA_Restaurant_Throw` 的話，要同時綁左扳機和 F，加之前先跟 neil 說
- [x] 重新打包並更新 Release `focus3-2026-12-14`（zip 566 MB）：含 neil 的砸食材（#63）、kuoyc 的開始選單新按鍵（`3fdf351`）、neil 的互動細節調整
  - 第一次打包發現砸食材的資源沒打包進去（`DA_FoodThrow`、`SFX_EggMeme_*`、`SFX_Throw*`、`M_Neil_FoodSplat*`、`M_Neil_FoodBurst`）：跟 #54 一樣是執行時用路徑載入
  - `DefaultGame.ini` 加 `DirectoriesToAlwaysCook`：`/Game/Interaction`、`/Game/Environment/Materials`；重新打包後 cook 清單都有了
  - 打包版電腦模式開過：主地圖載入、電腦測試模式、`restaurant.GiveMe Egg` 正常（`IA_Restaurant_Throw` 找不到的警告是預期的）
  - `Tools/Release/README_VR.txt` 加上丟食材（左扳機／F）和砸食材規則；Release 說明拿掉「開始選單還是舊按鍵」
  - 左扳機丟食材還沒在頭盔上測

## 進行中
- [ ] VR 實機測試（ian，#60 已關，結果還沒回報）：頭盔每次不一定（Focus 3／Cosmos／初代 Vive），用 `StartVR_SteamVR.bat` 開，確認扳機、握把、左 Menu、B、左蘑菇頭走路、X／Y 轉向、右蘑菇頭換格和瞬移，帶回 log 看 interaction profile
  - 手把還是沒反應 → 看 log 的 `controller profile` 決定下一步
- [ ] 手上物品在 VR 的位置和角度（`HandOffset`、`HandRotation`）：等 ian 戴頭盔用主控台 `restaurant.HandOffset`／`restaurant.HandRotation` 調好，把數字改成預設值
- [ ] 用手抓／放／按的手感（`GrabRadius` 12、`TouchRadius` 7）：等頭盔實測

## 等其他人
- [x] 左手配方卡（#31，PLAN 12/13 改的）：kuoyc 做完，已在 main（`660f2d4`）
- [x] 物品欄改到左手右邊、配方卡在左手上方（#59）：kuoyc 做完，已在 main；等 12/15 頭盔實測確認
- [x] 打包版從冰箱拿「菜」很久才顯示（#54）：kuoyc 改物品欄＋我加 cook 資料夾，打包版確認過
- [ ] #17 能不能關（揮手切菜／刷洗另外開 issue）：等 neil 回覆
- [ ] #63 左扳機丟食材：等頭盔實測確認能丟，再關
- [x] HUD「物品欄這一格現在顯示什麼」函式（#31）：kuoyc 做完（`GetDisplayedItemAt`、`OnDisplayedItemChanged`）


## 遇到的問題 / 需要協助
- **給 neil：** 主地圖的互動物件（水槽、冰箱…）位置以新的 `L_Restaurant` 方塊為準。
- 我沒有 VR 裝置，只能做一般 Play 測試。需要有頭盔的組員幫忙做 VR 測試（移動、抓取、出拳、扳機選選單）。
- **12/14 起多了外掛 `RestaurantXRControllers`**：pull 之後一定要重建模組（UE 問要不要重建時按 Yes）。
- **Visual Studio 版本**：這台是 MSVC 14.52（比 UE 5.8 建議的 14.50 新）。自己寫 OpenXR 擴充外掛時不能用 `RegisterOpenXRExtensionModularFeature()`，要照 `RestaurantXRControllers` 的寫法。
- **pull 之後一定要重建模組**：12/9 很多 C++ 進 main，沒重建的話會出現 `BP_BloodStain`、`ABP_Customer` load error，冰箱的 `Glow_*` 按鈕也不會出現。這時**不要存檔**，關掉 UE 重新編譯再開。

## 更新日期
2026-12-20
