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

## 進行中
- [ ] VR 實機測試：光線方向、揮拳速度門檻（要借頭盔，用打包出來的 APK）

## 遇到的問題 / 需要協助
- 我沒有 VR 裝置，只能做一般 Play 測試。需要有 PICO 頭盔的組員幫忙做 VR 測試（移動、抓取、出拳）。

## 更新日期
2026-12-07
