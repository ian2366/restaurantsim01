# neil 的進度

**負責項目：** 場景互動：冰箱、咖啡機、水槽、砧板、組裝區、血漬與打掃用具、場景擺設

## 本週完成
- [x] 血漬改成卡通番茄醬（故意搞笑，照參考影片的卡通血）：`BP_BloodStain`、材質 `M_Neil_Ketchup`／`M_Neil_ToonKetchupBlob`
  - 打倒時番茄醬從身上噴出來、畫弧線落地，地上「啪」一灘散開（中間一灘＋周圍醬塊＋小醬滴，每次形狀不同）；不再用 rayyo 的血漬貼圖和 NS_BloodSplat
  - 坐著被打倒 → 噴在凳面上（縮到放得下、不噴周圍醬滴）；站著 → 地板。修正坐著時番茄醬被放進實心凳子裡看不到
  - 坐著被打倒時凳面一攤、地上也一攤（噴得到處都是）；地上那攤更散開（小核心＋醬塊＋周圍醬滴）
  - 給 ian 用：`ABloodStain::IsSeatStained(座位位置)`（座位上有沒有還沒清的番茄醬）、`OnCleaned`（清乾淨時通知）→ 請 ian 讓客人不坐有番茄醬的椅子
- [x] 組裝區合成動畫（2 秒，照參考影片）：`BP_AssemblyStation`、材質 `M_Neil_GoldGlow`
  - 食材飄起來 → 繞著中間螺旋轉、越轉越快越靠近，後面拖金色光帶 → 縮進中間、金光爆開＋8 道光芒 → 碗和菜彈出來，周圍閃一圈亮點
  - 播動畫時組裝區不能操作，播完才能拿菜；不用 Niagara（光點是一般元件，不必改共用的 Build.cs）
  - 錄影用：關卡裡的組裝區填 `DemoIngredients`，開始遊戲就自動放食材播一次（正式關卡留空）
- [x] 水槽水柱、水面在有顏色的場景裡加深、加不透明，不會淡到看不見
- [x] 拖地動畫（照參考影片，約 1.7 秒）：`BP_BloodStain` 的 Mop（rayyo 的 `SM_Mop`）、材質 `M_Neil_WetSwipe`／`M_Neil_Sparkle`／`M_Neil_Bubble`
  - 拖把落到番茄醬上、把手朝玩家，左右來回拖 5 排（從遠到近，一下約 0.3 秒）→ 拖過的地方露出青藍色濕亮地板（邊緣白泡沫），拖把頭冒泡泡、乾淨的地方閃金色星星
  - 拖完拖把收起來，濕地板亮一下再乾掉；凳面那灘一起淡掉。拖完才算清乾淨（ian 的座位判斷照這個時間）
  - 錄影用：關卡裡的番茄醬填 `DemoCleanDelay`，生成後幾秒自動拖（正式關卡留 0）
- [x] 切蔥動畫（照參考影片）：`BP_CuttingBoard` 每按一下連剁 6 刀（約 0.9 秒），材質 `M_Neil_ScallionRing`
  - 刀沿著蔥一路往前推，每一刀都剁在切口上；蔥越切越短
  - 每刀切下 2 片有洞的蔥花圈（深綠外圈、淺綠中間），有的黏在刀面上被帶起來再掉；掉在砧板上躺平、越堆越多
  - 每一刀剁到時刀口往外射出卡通速度線（材質 `M_Neil_SpeedLine`，場景偏白所以用深暖棕色）
  - 按 3 下（18 刀）做好：蔥花堆收起來、成品飛向玩家。舊的一下一刀模式還在（`ChopsPerAction` = 1）
- [x] 砧板、水槽自動找物品欄（#17 第 2 點）：手上選的不是蔥／菜也能按，會自動選到物品欄裡那一格來處理；
  物品欄都沒有時提示「需要蔥」「需要蔬菜」，不再只顯示「不能互動」。只改砧板／水槽自己，不用改 alex 的互動流程
- [x] 開 Issue：#44（請 ian 讓客人不坐有番茄醬的椅子）、#45（請 rayyo 把水槽盆子顏色調深）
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

- [x] 手感強化（分支 `neil/feel-pass`）：切菜、洗碗、咖啡、冰箱都有動作與回饋
  - 砧板：菜刀先碰到蔥、頓一下再一刀剁穿；蔥被壓扁、蔥花噴出來彈在板上；
    蔥每刀變短，旁邊盤子上的蔥花越堆越多；最後一刀成品彈起來飛向玩家；手把震動
  - 水槽：碗晃動、白色水花噴出、水龍頭轉；洗好的碗飛向玩家
  - 咖啡機：整台打嗝、咖啡流出現、杯裡咖啡從中間擴散到滿杯，然後整杯飛向玩家，1 秒後換上新空杯
    （新材質 `/Game/Environment/Materials/MI_Toon_Coffee`）
  - 冰箱：整台打嗝，拿的東西從那顆按鈕彈出來飛向玩家
  - 物品外觀用 rayyo 的 `/Game/Art/Props/SM_Ing_*` 模型（C++ `NeilItemVisuals`），換模型保持檔名即可
  - 新 C++：`ItemFlyout`（成品飛向玩家）、`DispenseFeedbackComponent`（咖啡機／冰箱出貨動畫）
  - 每台機器都有「示範模式」（Debug 分類下的 Demo Item），開了會自己慢動作重播，方便調手感
  - 第二輪打磨：
    - 音效（自己合成的暫用音效，`/Game/Interaction/Audio/SFX_*`）：剁、水花、咖啡嘶嘶聲、機器打嗝、成品「啵」；
      每次播放音高、音量隨機差一點，聽久不膩。rayyo 有正式音效時，直接在藍圖換掉就好
    - 冰箱更誇張：按鈕壓進去再彈出來、整台跳起來＋左右晃（Hop Height / Shake Angle / Press Depth 可調）
    - 水槽水花沿著飛的方向拉長、落地壓扁（Debris Stretch）
    - 成品飛向玩家時前段保持原大小，最後才縮小（之前一路縮小，看起來像飛走）
  - 血漬換上 rayyo 的特效和材質（#5）：
    - 外觀改成 rayyo 的 `MI_BloodStain_1~3`（每次隨機一張），清的時候從邊緣斑駁消失（材質的 `Cleanliness`）
    - 生成時噴濺 `NS_BloodSplat`；1.75 秒後冒煙 `NS_Poof`（蓋住客人消失那一刻）；開始清的時候閃光 `NS_CleanSparkle`
    - 特效不跟著血漬隨機大小變；清完血漬先消失，等 0.7 秒讓閃光播完才刪掉
    - 做法：藍圖裡的 Niagara 元件加 Tag（`FX_Spawn`／`FX_Poof`／`FX_Clean`），C++ 照 Tag 去開，不用改共用的 Build.cs
  - 自動化測試 `Restaurant.Neil.*` 14 個全過（血漬藍圖測試多驗特效時間點）
- [x] 碗的系統刪掉（#31，achen 決定）：水槽只洗蔬菜，不收髒碗／乾淨的碗
- [x] 換上 rayyo 的模型（#16，`/Game/Art/Kitchen/`、`/Game/Art/Props/`）
  - 冰箱 `SM_Fridge` + 兩片門；6 顆按鈕移到 rayyo 標的位置，按鈕面用 `MI_Button_*` 圖示
  - 咖啡機 `SM_CoffeeMachine`、杯子／咖啡液面／咖啡流換成 rayyo 的杯子模型；拿掉 "ESPRESSO OR ELSE" 字
  - 砧板 `SM_CuttingBoard`、菜刀 `SM_Knife`
  - 水槽 `SM_Sink`（整座水槽櫃，140 × 90 × 90）＋ `SM_Sink_FaucetHandle`（洗的時候會轉）。
    藍圖原點還是在檯面高度（90 cm），櫃子往下 90 cm，所以擺法跟以前一樣
  - 拖把架：`SM_MopBucket` + `SM_Mop`（拿走時整支拖把隱藏）＋旁邊放一個「小心地滑」立牌 `SM_WetFloorSign`
  - 我的測試地圖裡，水槽位置的流理台切開讓位給水槽櫃
  - 組裝區：做好的菜換成 `SM_EggFriedRice`／`SM_BeefBrisketRice`／`SM_SauceStirFryMeat`／`SM_Salad`，
    裝在 `SM_CleanBowl` 碗裡（新元件 `DishBowl`，跟客人桌上一樣，放大 1.3 倍比較好認）；
    放進去的食材也換成 `SM_Ing_*`（#31 第 5 點，原本是黃色球）
- [x] 成品飛進物品欄那一格（#17，用 kuoyc 的 `GetInventorySlotWorldLocation`）
  - 冰箱拿的東西飛進新放進去的空格；檯面做好的東西飛進手上選的那格；沒有 HUD 時照舊飛到視線下方
  - 自動化測試 `Restaurant.Neil.*` 15 個全過（新增 FlyoutSlot、組裝區驗碗）；實際在 VR 裡飛進格子的畫面還沒親眼確認

- [x] 接 kuoyc 的物品欄（#43）：冰箱、咖啡機、砧板、水槽給東西時呼叫 `ExpectItemFlyout`，成品飛到時 `NotifyItemFlyoutLanded`，那一格等東西飛到才換、彈一下
- [x] 洗過的菜改用 rayyo 重做的 `SM_Ing_WashedVegetable`（扁平反光，不再像蟲），鮮豔光澤的疊加材質保留
- [x] 冰箱自動開門（#61，分支 `neil/fridge-open`）：看冰箱 0.4 秒（或雷射指著按扳機）→ **上層**兩扇門往外彈開（頭盔實測人高，下層太低拿不到，改上層）
  - 看的過程中門先開一條縫；開門有回彈、噴冷氣白霧、裡面的燈慢慢亮、食材一個接一個彈出來，開著時食材輕輕上下浮動
  - 面向冰箱（40 度內）就一直開著，不看 2.5 秒自己關（關門擠出一小團白霧）
  - 拿食材：看 1 秒、雷射指著按扳機、或**看著按扳機**（馬上拿）
    - 看的時候食材邊緣發藍光（原本的藍色進度光圈 12/16 依實測意見拿掉）
    - 拿到時食材往上、往玩家浮起來變大轉半圈 → 藍色星星 → 飛進物品欄 → 架上再「補貨」彈回來
  - 下層兩扇門不開（原本販賣機式的 6 個食材圖示拿掉了）
  - 新 C++：`FridgeDoorComponent`、`NeilBurstComponent`（小粒子特效）；`GlowGazeButton` 加拿取動畫、浮動、補貨
  - 新材質：`M_Neil_Mist`、`M_Neil_FoodHighlight`、`M_Neil_StarBlue`
  - 冰箱本體是實心的，裡面的層板、背板、燈先用方塊暫代（凸出門外，門開過 30 度才出現）；rayyo 的空心冰箱（#61）到了再換
  - 自動化測試新增 FridgeDoor、FridgeRefill，全專案 54 個全過

## 進行中
- [ ] 冰箱：等 rayyo 的空心冰箱模型（#61），到了把暫代層板拿掉、食材往裡面移
- [ ] 揮刀切菜／刷碗的手部動作：achen 決定先維持按扳機，主要流程穩了再考慮（#17，PLAN 6.3）
- [ ] 成品飛進物品欄那一格：自動化測試過了，還要戴頭盔親眼確認

## 遇到的問題 / 需要協助
- #4 第 1 題（做好的菜拿在手上還是放物品欄）等 achen 決定，目前先照物品欄做
- 食材放置區（8 格）負責人未定
- #44 等 ian：客人不要坐到有番茄醬的椅子（用 `ABloodStain::IsSeatStained`）
- #45 等 rayyo：水槽 `SM_Sink` 盆子顏色調深
- （已解決）冰箱、咖啡機、水槽、組裝區、砧板、拖把架 alex 都放進主地圖了（#15、#17），拖把那角也加了燈；
  `BP_Customer` 會自己生成 `BP_BloodStain`

## 更新日期
2026-12-15
