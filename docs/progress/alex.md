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
- [x] `L_Restaurant` 照 `docs/VR企劃.pdf` 草圖重排方塊：
  - 入口改到上方牆（x 10.8～12.4m）；排隊區在左上角沿上方牆（7m × 2m）
  - 3 張凳子（x 7 / 10.2 / 13.3m）面向 L 型吧檯；拿掉原本的小桌子
  - 吧檯裡面是工作台：水槽、組裝區、砧板（玩家正前方）
  - 下方牆邊：食材放置格 8 格、咖啡機、冰箱（玩家背後）
  - 玩家起點在工作台和下方牆中間，面向客人
- [x] 客人接進主地圖：`Customers` 資料夾裡有 Seat1～3、Table1～3（吧檯桌面）、Queue1～5、`CustomerSpawner`（`BP_Customer`）
  - Play 測試：客人到店 → 入座 → 點餐 → 轉黃燈正常，評分從 100 開始
- [x] 電腦測試模式 `Core/RestaurantDesktopModeComponent`：沒有頭盔時自動開啟（`RestaurantPlayerInputComponent` 加上去）
  - 滑鼠轉視角、WASD 走路（Shift 快跑）、準心 + E 互動、左鍵出拳、1～5 / Tab / Q 物品欄
  - 光線改從畫面中央射出、加長到 10m；指到東西但太遠會提示
  - 有頭盔（VR Preview、PICO）時完全不啟動

## 進行中
- [ ] VR 實機測試：光線方向、揮拳速度門檻（要借頭盔，用打包出來的 APK）

- [ ] 共用物品標籤（`URestaurantItemComponent`）：等 achen 決定做好的菜是不是實體物件

## 遇到的問題 / 需要協助
- **給 achen：** 草圖和 PLAN.md 文字不一樣的地方，地圖先照草圖做了，請確認：
  - 水槽、組裝區、砧板在吧檯裡面（草圖），還是在最下方牆邊（PLAN.md 寫「下方工作台」）？
  - 入口在上方牆（草圖），排隊區沒有緊鄰入口，可以嗎？
  - 草圖排隊區畫了 12 個位置，目前程式最多排 5 人（ian 的 `MaxQueueLength`）
- **給 neil：** 主地圖的互動物件（水槽、冰箱…）位置以新的 `L_Restaurant` 方塊為準。
- 我沒有 VR 裝置，只能做一般 Play 測試。需要有 PICO 頭盔的組員幫忙做 VR 測試（移動、抓取、出拳）。

## 更新日期
2026-12-07
