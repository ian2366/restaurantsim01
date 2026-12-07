# neil 的進度

**負責項目：** 場景互動：冰箱、咖啡機、水槽、砧板、組裝區、血漬與打掃用具、場景擺設

## 本週完成
- [x] #8 冰箱 `/Game/Interaction/BP_Fridge`（分支 `neil/fridge-coffee`）
  - 6 個凝視拿取鍵：上排 蛋／蔥／飯，下排 肉／醬料／蔬菜，看 1 秒拿到一份（同一顆要先移開視線才能再拿）
  - 按鈕用新的 C++ 元件 **Glow Gaze Button**（`Source/restaurantsim01/Interaction/GlowGazeButtonComponent`）：
    繼承 alex 的 Restaurant Gaze Button，多了「看著慢慢變亮、拿到時彈一下」的回饋
  - 卡通風格外觀（共用材質 `/Game/Environment/Materials/M_ToonBase` + `MI_Toon_*` 色票），門上有番茄醬噴濺
  - 放在 PLAN 7.3 的位置：(1400, 955, 0)、Yaw -90（面向餐廳）
  - 測試地圖：`/Game/Developers/neil/Maps/L_Neil_Kitchen`
- [x] #8 咖啡機 `/Game/Interaction/BP_CoffeeMachine`
  - 紅色復古咖啡機，頂上大圓招牌（冒煙咖啡杯圖示）就是凝視按鈕，看 1 秒拿到咖啡
  - 招牌中心高約 167 cm（站著平視）；放在咖啡櫃上：(1200, 955, 90)、Yaw -90
- [x] 開 Issue：#15（請 alex 把冰箱、咖啡機放進主地圖）、#16（請 rayyo 挑 Fab 模型和食材圖示）

- [x] #5 櫃台與打掃（分支 `neil/counter-stations`，都在 `/Game/Interaction/`）
  - `BP_Sink` 水槽：拿菜按 2 下 → 洗過的菜；拿髒碗 → 乾淨的碗（會出水柱、菜／碗出現在槽裡）
  - `BP_CuttingBoard` 砧板：拿蔥剁 3 刀 → 蔥末（蔥出現在板上、菜刀往下剁）
  - `BP_AssemblyStation` 組裝區：放入食材，湊齊配方變成菜；空手拿走菜（沒做好就拿回最後放的食材）；湊不出菜的食材放不進去
  - `BP_BloodStain` 血漬：拿打掃用具按一下，0.5 秒內縮小消失；隨機角度、大小；不影響 NavMesh
  - `BP_CleaningToolStand` 拖把架（水桶＋拖把）：空手拿拖把、拿著拖把放回去
  - C++ 在 `Source/restaurantsim01/Interaction/`；自動化測試 `Restaurant.Neil.*` 10 個全過

## 進行中
- [ ] 等 rayyo 的模型（#16）、特效（NS_BloodSplat 等）進來後換上

## 遇到的問題 / 需要協助
- #4 第 1 題（做好的菜拿在手上還是放物品欄）等 achen 決定，目前先照物品欄做
- 食材放置區（8 格）負責人未定
- 主地圖 `L_Restaurant` 是 alex 的：冰箱、咖啡機要請 alex 放進去（#15）；水槽、組裝區、砧板、拖把架也要
- 血漬要請 ian 在 `BP_Customer` 的 `BloodStainClass` 選 `BP_BloodStain`
- 主地圖左下角（拖把位置）完全沒有光，VR 裡會看不到拖把
- 水槽洗好的「乾淨的碗」目前沒有用途（客人不收），會佔一格物品欄

## 更新日期
2026-12-07
