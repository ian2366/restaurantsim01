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
  - AnimGraph（2026-12-09）：Blend Poses by int，8 個 Sequence Player，Active Child Index = `State`；混合 0.1 秒、Reset Child on Activation；`A_SitDown`／`A_StandUp`／`A_KnockedOut` 不循環
  - 在主地圖 `L_Restaurant` 實測（測試藍圖，不改 ian 的 `BP_Customer`）：Walk、SitDown→SitIdle、排隊 Idle→黃燈 Angry、紅燈 StandUp→Walk、被打倒 KnockedOut 躺 2 秒後消失，都正確；`A_Eat` 只在預覽確認（要上菜才會出現）
- [x] 測試工具（`Content/Developers/rayyo/`，只給自己測試用）
  - `Scripts/create_customer_test_bp.py` → `Test/BP_Customer_rayyoTest`：繼承 `BP_Customer`，裝上 `SK_Customer`（Z -88、Yaw -90）、`ABP_Customer`、`MI_Customer_A~D`，隱藏暫用圓柱
  - `Scripts/customer_debug_log.py`：Play 時把每位客人的 `State`、Mood、HP、高度寫進 Output Log（`[CustDbg]`），並暫時把編輯器裡的 Spawner 換成測試客人、每 3 秒一位，再執行一次就還原；每次 Play 自動打倒一位排隊客人測倒地。地圖不要存檔

## 進行中
- [ ] 髒咖啡杯 `SM_DirtyCoffeeCup`（ian 在 #6 的新請求）：規格同 `SM_CoffeeCup`，軸心在杯底中心、真實大小、Box 碰撞
- [ ] #16（neil）：冰箱（約 120×80×190 cm，正面上半部留 110×70 cm 按鈕面）、咖啡機（正面 1 顆按鈕）的 Fab 模型；6 個食材圖示（蛋、蔥、飯、肉、醬料、蔬菜，按鈕面約 28×20 cm）
- [ ] 特效材質與 Niagara：`M_FX_Flipbook`、`NS_HitComic`、`M_BloodStain`、`NS_BloodSplat`、`NS_Poof`、`NS_CleanSparkle`
- [ ] `A_Angry` 實機看起來不明顯，考慮加大動作

## 遇到的問題 / 需要協助
- ian：`ABP_Customer` 已完成，請設定 `BP_Customer`（Mesh `SK_Customer`、Location Z -88、Yaw -90、Anim Class `ABP_Customer`、`BodyMaterials` = `MI_Customer_A~D`），並**刪掉或隱藏暫用圓柱 `Cylinder`**，不然會把模型整個包住（可參考 `Content/Developers/rayyo/Test/BP_Customer_rayyoTest` 的設定）
- ian：`NS_HitComic` 做好後通知你，在 `BP_Customer` 覆寫 `PlayHit` 接上（不用 `HitEffect` 欄位）
- alex：主地圖 `L_Restaurant` 的 3 個座位點是 Z 160，排隊點是 Z 90。客人走到座位會被抬高 70 cm，坐著時腳離地 70 cm（實測最低骨頭 Z 72）。座位點請改成 Z 90（站著的身體中心），凳子座面 66 cm
- `A_Angry` 是站姿，所以只在排隊時播；坐著的客人變黃燈仍然播 `A_SitIdle`

## 更新日期
2026-12-09
