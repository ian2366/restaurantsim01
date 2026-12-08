# alex 的進度

**負責項目：** 技術組長 — 共用區塊、C++ 模組與建置設定、共用介面、VR Pawn、GameMode、輸入設定、主地圖整合、Vive（PC VR）建置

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

- [x] PICO（Android）打包：第一個 APK 打包成功（arm64、Android 10 以上、OpenXR、`pvr.app.type=vr`）（已改用 Vive，不再打包 Android）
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
  - 有頭盔（VR Preview、Vive）時完全不啟動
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
  - 選單鍵：Vive 左手 Menu、鍵盤 M；暫停中也能按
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
  - Static 燈只在建置時烘焙，執行時沒有執行成本
- [x] 關閉 #13（結算統計）：ian 的 getter 已經在 main，kuoyc 有缺再重開

## 進行中
- [ ] VR 實機測試：光線方向、揮拳速度門檻（要借頭盔，用 Vive 跑 VR Preview）

## 等其他人
- [ ] 主地圖放水槽、組裝區、砧板、拖把架（#17）：等 neil 的 `neil/counter-stations` 合進 main
- [ ] #4 第 1 題「做好的菜怎麼拿」：等 achen 決定（影響物品欄、`RestaurantItemComponent` 的用法）


## 遇到的問題 / 需要協助
- **給 neil：** 主地圖的互動物件（水槽、冰箱…）位置以新的 `L_Restaurant` 方塊為準。
- 我沒有 VR 裝置，只能做一般 Play 測試。需要有 Vive 頭盔的組員幫忙做 VR 測試（移動、抓取、出拳）。

## 更新日期
2026-12-08
