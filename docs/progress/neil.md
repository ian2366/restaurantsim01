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

## 進行中
- [ ] #5 水槽洗菜／洗碗、血漬 `BP_BloodStain`
- [ ] 砧板切蔥、組裝區

## 遇到的問題 / 需要協助
- #4 第 1 題（做好的菜拿在手上還是放物品欄）等 achen 決定，目前先照物品欄做
- 食材放置區（8 格）負責人未定
- 主地圖 `L_Restaurant` 是 alex 的：冰箱、咖啡機要請 alex 放進去（#15）

## 更新日期
2026-12-07
