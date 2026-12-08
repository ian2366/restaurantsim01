# rayyo 的進度

**負責項目：** 美術：自製素材（道具、客人、圖示、特效）、材質風格統一、`Content/Art/`

## 本週完成
- [x] 美術 Phase 1 匯入（`Content/Art/`），匯入腳本 `Content/Developers/rayyo/Scripts/import_art_phase1.py`
  - 道具 16 個（`Art/Props/`）：碗（乾淨／髒）、4 道菜、咖啡杯、8 種食材、拖把；真實公分大小，全部套 `Art/Materials/M_Art_Palette`
  - 拖把 `SM_Mop`：握把 Socket `Socket_Grip`（Z 110 cm）、凸包碰撞（握把 1 塊 + 拖把頭）；其他道具是 Box 碰撞
  - 客人（`Art/Characters/Customer/`）：`SK_Customer`（約 161 cm、18 根骨頭）、8 段動畫 `A_Idle`、`A_Walk`、`A_SitDown`、`A_SitIdle`、`A_Eat`、`A_StandUp`、`A_Angry`、`A_KnockedOut`
  - 客人材質：`M_Customer`（參數 `Body`）+ `MI_Customer_A~D`（藍／黃／綠／粉），預設 A
  - 物品圖示 16 張（`Art/Textures/Icons/T_Icon_<ERestaurantItem>`），給 kuoyc 的物品欄與點單
  - 特效貼圖：漫畫打擊字英文 4 張（`Art/FX/Comic/`）＋日文 4 張（`Art/FX/Comic/JP/`）、血漬 3 張＋噴濺／煙霧／清潔閃光序列圖（`Art/FX/Blood/`）
- [x] `ABP_Customer`（綁 `SK_Customer_Skeleton`），建立腳本 `Content/Developers/rayyo/Scripts/create_abp_customer.py`
  - EventGraph：讀 ian 的 `ACustomer`（`IsDead`、`IsMoving`、`IsSeated`、`IsEating`、`GetMood`）算出 `State`
  - `State`：0 Idle、1 Walk、2 SitDown、3 SitIdle、4 Eat、5 StandUp、6 Angry、7 KnockedOut；SitDown／StandUp 播 0.667 秒再換下一段

## 進行中
- [ ] 12/8 雲端做好的三批素材（來源在 project files `art_src_1208.zip`，解壓到 `D:/rayyo/art_src`），用新的通用匯入腳本 `Content/Developers/rayyo/Scripts/import_art_batch.py <批次>` 匯入：
  - `cups-v1`（#6，分支 `rayyo/dirty-coffee-cup`）：`SM_DirtyCoffeeCup`（ian 要的髒杯）、`SM_CoffeeCup_Empty`、`SM_CoffeeFill`；色票 v2（v1 的顏色位置不變）
  - `appliances-v1`（#16，分支 `rayyo/fridge-coffee-machine`）：`SM_Fridge`＋`SM_Fridge_Door`、`SM_CoffeeMachine`、`SM_CoffeeStream`、`SM_GazeButton`、7 張按鈕圖 `T_Button_*`＋`MI_Button_*`
  - `kit-v1`（分支 `rayyo/restaurant-kit`）：地板、牆（窗、門）、天花板、吧台、廚房櫃、層架、吧台凳（座高 66）、吊燈、菜單板、排隊欄杆、盆栽，共 18 件
- [ ] `ABP_Customer` 的 AnimGraph：Blend Poses by int（8 個 Sequence Player，Active Pose Index = `State`）
- [ ] 請 ian 設定 `BP_Customer`：Mesh = `SK_Customer`、Location Z = -膠囊半高、Yaw -90、Anim Class = `ABP_Customer`
- [ ] 特效材質與 Niagara：`M_FX_Flipbook`、`NS_HitComic`、`M_BloodStain`、`NS_BloodSplat`、`NS_Poof`、`NS_CleanSparkle`

## 遇到的問題 / 需要協助
- ian：髒咖啡杯 `SM_DirtyCoffeeCup` 在 `/Game/Art/Props/`，規格跟 `SM_CoffeeCup` 一樣（軸心杯底中心、Box 碰撞），可以照髒碗的方式換上
- neil：冰箱、咖啡機的模型、Socket 和接法寫在 `Content/Developers/rayyo/ArtNotes/appliances-v1.md`
- alex：場景套件的擺法（照 PLAN 7.3）寫在 `Content/Developers/rayyo/ArtNotes/kit-v1.md`，主地圖是共用區塊，請 alex 擺
- ian：`BP_Customer` 的設定（上面那項）；`DeathDelay` 建議改成 2 秒（倒地動畫 0.93 秒）；客人起身時會一邊滑動一邊站起來，太明顯的話麻煩延遲 0.67 秒再開始走
- ian：Issue #6 的 `HitEffect` 欄位開好後，我再把漫畫字特效接上去
- `A_Angry` 是站姿，所以只在排隊時播；坐著的客人變黃燈仍然播 `A_SitIdle`

## 更新日期
2026-12-08
