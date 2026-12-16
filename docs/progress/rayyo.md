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
  - `State`：0 Idle、1 Walk、2 SitDown、3 SitIdle、4 Eat、5 StandUp、6 Angry、7 KnockedOut、8 SitAngry；SitDown／StandUp 播 0.667 秒再換下一段
  - AnimGraph（2026-12-09，12/10 加 pin 8 `A_SitAngry`）：Blend Poses by int，9 個 Sequence Player，Active Child Index = `State`；混合 0.1 秒、Reset Child on Activation；`A_SitDown`／`A_StandUp`／`A_KnockedOut` 不循環
  - 在主地圖 `L_Restaurant` 實測（測試藍圖，不改 ian 的 `BP_Customer`）：Walk、SitDown→SitIdle、排隊 Idle→黃燈 Angry、紅燈 StandUp→Walk、被打倒 KnockedOut 躺 2 秒後消失，都正確；`A_Eat` 只在預覽確認（要上菜才會出現）
- [x] 測試工具（`Content/Developers/rayyo/`，只給自己測試用）
  - `Scripts/create_customer_test_bp.py` → `Test/BP_Customer_rayyoTest`：繼承 `BP_Customer`，裝上 `SK_Customer`（Z -88、Yaw -90）、`ABP_Customer`、`MI_Customer_A~D`，隱藏暫用圓柱
  - `Scripts/customer_debug_log.py`：Play 時把每位客人的 `State`、Mood、HP、高度寫進 Output Log（`[CustDbg]`），並暫時把編輯器裡的 Spawner 換成測試客人、每 3 秒一位，再執行一次就還原；每次 Play 自動打倒一位排隊客人測倒地。地圖不要存檔
  - `Scripts/bp_graph_tools.py`（2026-12-10）：用 Python 讀／改藍圖節點圖（UE 5.8 `BlueprintGraphEditor`）。直接執行只讀：`dump` 印出節點、pin 數值和連線，`find` 列出可以加的節點；改圖時給其他腳本 import（連線、設值、加函式節點、加 Sequence Player、Compile 檢查）。檔頭記了 5.8 踩過的坑（Blend Poses by int 不能用腳本加 pin、Evaluate 和 Play 節點分不清等）

- [x] 12/8 雲端做的 6 批素材（2026-12-09 匯入，都已合進 main），用通用匯入腳本 `Content/Developers/rayyo/Scripts/import_art_batch.py <批次>`，各批的規格和接法在 `Content/Developers/rayyo/ArtNotes/<批次>.md`
  - `cups-v1`（#23，#6）：`SM_DirtyCoffeeCup`（ian 要的髒杯）、`SM_CoffeeCup_Empty`、`SM_CoffeeFill`；色票 v2（v1 的顏色位置不變）
  - `appliances-v1`（#24，#16）：`SM_Fridge`（190 cm、9 個 Socket）＋`SM_Fridge_Door`、`SM_CoffeeMachine`、`SM_CoffeeStream`、`SM_GazeButton`、7 張按鈕圖 `T_Button_*`＋`MI_Button_*`
  - `kit-v1`（#25）：`Art/Environment/` 地板、牆（窗、門洞可通行）、天花板、吧台、廚房櫃、層架、吧台凳（座高 66）、吊燈、菜單板、排隊欄杆、盆栽，共 18 件；示範地圖 `Content/Developers/rayyo/Maps/L_Rayyo_KitDemo`
  - `kitchen-tools-v1`（#26）：`Art/Kitchen/` 水槽（3 個 Socket、水槽中空）、水龍頭把手、砧板（`Socket_Chop`）、菜刀（`Socket_Grip`）；`Art/Props/` 拖把桶、小心地滑立牌
  - `decor-v1`（#27）：`Art/Environment/Decor/` 鍋、平底鍋、掛鍋架、時鐘、海報、相框
  - `mood-icons-v1`（#28）：`Art/Textures/Moods/` 客人情緒圖示 6 張（UserInterface2D）
  - 匯入腳本修正：UCX 碰撞的模型不再多加一個 Box；共用的臉部材質 `Art/Materials/M_Art_Face` 只有一份
- [x] 特效材質與 Niagara（2026-12-10，#5，PR #38，已合進 main，批次 `fx-mat-v1`），腳本 `Content/Developers/rayyo/Scripts/setup_fx_materials.py`，說明和接法在 `Content/Developers/rayyo/ArtNotes/fx-mat-v1.md`
  - 母材質（`Art/FX/Materials/`）：`M_FX_Flipbook`（Translucent／Unlit，用粒子壽命自己播 4×4 序列圖，Niagara 不用 Sub UV）、`M_FX_Comic`（一個材質 4 張字、隨機挑一張，不做深度測試，不會插進客人身體）、`M_BloodStain`（Masked，`Cleanliness` 1→0 從邊緣斑駁消失，邊緣有一圈泡沫白）
  - 材質實例：`MI_FX_BloodSplat`、`MI_FX_Poof`、`MI_FX_CleanSparkle`、`MI_FX_Comic_EN`／`_JP`、`MI_BloodStain_1~3`；清除用噪聲 `Art/FX/Textures/T_FX_DissolveNoise`；特效貼圖改成 Effects 群組，序列圖最大 1024
  - Niagara（`Art/FX/`，手動建，都只有 1 顆粒子）：`NS_BloodSplat`（0.5 秒、100 cm、貼地）、`NS_Poof`（0.6 秒、140 cm）、`NS_CleanSparkle`（0.6 秒、90 cm）、`NS_HitComic`（0.5 秒、50 cm、英文字）
- [x] 匯入檢查工具（`Content/Developers/rayyo/Scripts/`）
  - `check_art_batch.py <批次…>`：唯讀，照 manifest 把貼圖、材質、模型尺寸、碰撞、Socket、材質槽寫進 Output Log（`[ArtCheck]`）
  - `build_kit_demo.py`：重建示範地圖 `L_Rayyo_KitDemo`（地圖已存在就停止）
  - `check_scene_v2.py`：scene-v2 匯入後檢查（UV1／Lightmap 設定、吧台凹槽深度、示範地圖 Static 燈光烘焙＋截圖到 `Saved/Screenshots/scene_v2_check/`），不存任何資源或地圖
- [x] #32 修正（2026-12-10，PR #37，已合進 main）：`scene-v2` 批次，說明在 `Content/Developers/rayyo/ArtNotes/scene-v2.md`
  - Static 燈光全黑：35 個場景模型（kit、冰箱／咖啡機、水槽等、廚房裝飾）加第二組 UV `UVLightmap`，Lightmap 改用 UV1 產生（Src/Dst Lightmap Index 1/1）；`import_art_batch.py` 支援 manifest `"lightmap_uv": 1`
  - 客人腳插進櫃台：`SM_Counter_Bar_100` 客人側（-X）下方凹 32 cm，腳踏桿移進凹槽；尺寸、軸心、朝向不變
  - 驗證：`check_scene_v2.py` 0 個問題；`L_Rayyo_KitDemo` 燈全部改 Static、Build Lighting 後牆、地板、凳子正常亮（地圖沒存）
- [x] 客人生氣動作加大（2026-12-10，批次 `customer-v2`，分支 `rayyo/angry-anim`），說明在 `Content/Developers/rayyo/ArtNotes/customer-v2.md`，匯入腳本 `Content/Developers/rayyo/Scripts/import_customer_anims.py`
  - `A_Angry` 重做（原路徑覆寫，引用不變）：前傾、雙手輪流舉拳／往下捶、左右跺腳、抬頭大叫，1.33 秒
  - 新增 `A_SitAngry`：坐著舉拳搥吧台兩下、揮拳大叫，1.33 秒（左手固定靠在吧台上）
  - `ABP_Customer` 加 `State` 8 SitAngry：坐著、沒吃飯、黃燈；「已經坐著」的判斷（原本 2～4）加上 8，不然會跳回 SitDown、離座時不播 StandUp
  - 主地圖實測：坐著 Walk→SitDown→SitIdle→黃燈 SitAngry→紅燈 StandUp→Walk；排隊黃燈 Angry；被打倒 KnockedOut；沒有在 2／8 之間來回跳
- [x] 托盤、水槽、吃飯動作（2026-12-11，#45 #46，PR #48，已合進 main），說明在 `Content/Developers/rayyo/ArtNotes/tray-v1.md`、`sink-v2.md`、`customer-v3.md`
  - 食材托盤 `Art/Kitchen/SM_Tray`：30 × 30 × 2.6 cm，ian 的 `AItemStorageSlot` 會自動套用；在 `L_Ian_Test` 實測 4 格，食材放在托盤正中間
  - 水槽變色：水槽盆改深灰、水龍頭／把手改金屬灰（只改色票 UV，形狀和 Socket 不變）
  - 吃飯動作重做（#46）：照主地圖碗的位置（凳子中心前 70 cm）前傾、送到嘴邊、左手放吧台，46 幀循環；依菜色拿餐具：`A_Eat` 湯匙（蛋炒飯、牛腩飯）、`A_Eat_Chopsticks` 筷子（醬炒肉）、`A_Eat_Fork` 叉子（生菜沙拉），餐具是 `SK_Customer` 的 3 根骨頭，平常藏在前臂裡；`ABP_Customer` 新增 State 9、10
  - 主地圖實測：3 種餐具都會依菜色出現，走路、排隊、生氣、被打倒時都藏著；手肘不會插進胸口，身體不會穿過吧台
  - #32 複查：3 個座位所有姿勢的腳和小腿都沒有插進吧台（座位 1 凹槽 17 cm、座位 2、3 是 32 cm）
- [x] 美術修細節（2026-12-11，批次 `polish-v1`，PR #49，已合進 main），說明在 `Content/Developers/rayyo/ArtNotes/polish-v1.md`
  - 洗過的菜 `SM_Ing_WashedVegetable` 重做：扁平反光貼在葉面上，取代凸出來像蟲的水珠，葉子更鮮綠；大小不變（14 × 14 × 12.4 cm）
  - 沙拉 `SM_Salad` 重做：大片亮綠生菜＋紅色小番茄，小圖跟醬炒肉分得開；一樣放在 `SM_CleanBowl` 裡，沒有穿出碗
  - 2 張圖示 `T_Icon_WashedVegetable`、`T_Icon_Salad` 用新模型重新算圖
  - 窗外街景 `Art/Environment/SM_Backdrop_Street`（地面＋對面一排店面，`MI_Backdrop_Street` 的 Glow 0.8），主地圖由 alex 擺
  - 驗證：`L_Rayyo_KitDemo` 左牆外擺街景，從門口看得到街道、門檻沒有黑縫、字是正的（地圖沒存）；主地圖 Play 物品欄圖示是新的，客人點沙拉時叉子伸得到碗裡
  - 窗戶牆 `SM_Wall_Window_200` 拿掉不透明玻璃（留反光線，窗洞有碰撞），從窗戶也看得到街景（批次 `window-v2`，說明在 `Content/Developers/rayyo/ArtNotes/window-v2.md`）
  - 街景頂讓店門口加了一根電線杆，綁著一張褪色舊海報（彩蛋，只改 `T_Backdrop_Street`；批次 `easteregg-v1`，說明在 `Content/Developers/rayyo/ArtNotes/easteregg-v1.md`）
- [x] 材質勾 Used with Static Lighting（2026-12-14，#53，分支 `rayyo/palette-static-lighting`）：打包版才不會變灰格子
  - `M_Art_Palette`：主地圖 Map Check 的 `missing the usage flag StaticLighting` 警告（12/10 起每次都有）
  - `M_Art_Face`：菜單板 `MI_MenuBoard` 每次開 UE 都有 `needed to set usage flag StaticLighting`（Display，不在 Map Check 清單裡，同樣的問題），勾在母材質上，`MI_Backdrop_Street`、按鈕、海報等子材質一起修好
  - 只勾這個選項，其他設定沒動；重開 UE 載入 `L_Restaurant` 後兩個訊息都沒了
  - `MI_Backdrop_Street` 的 Glow 確認是 0.8（有覆寫在材質實例上），不用改
- [x] 女性客人、蔥末裝碗（2026-12-14，#50 #31，分支 `rayyo/customer-f-scallion`），說明在 `Content/Developers/rayyo/ArtNotes/customer-f-v1.md`、`polish-v2.md`
  - 女性客人 `Art/Characters/Customer/SK_Customer_F`：同一副骨架 `SK_Customer_Skeleton`，`ABP_Customer` 和全部動畫（含 3 種吃飯＋餐具）直接共用；身高（161.7 cm）、手臂跟男生一樣，吃飯碰得到碗；材質共用 `MI_Customer_A～D`、Physics Asset 共用 `SK_Customer_PhysicsAsset`；匯入腳本 `Scripts/import_customer_f.py`
  - 蔥末 `SM_Ing_ChoppedScallion` 改成小碗裝蔥花（10.8 × 7.1 cm，跟 `SM_CleanBowl` 同款白碗藍邊），圖示 `T_Icon_ChoppedScallion` 重畫（#31 ian 12/13 回饋：手上拿著像一片盤子）
  - 驗證：主地圖 Play 時把客人換成女生（只改 Play 裡的複本），座位 1 筷子、座位 3 叉子吃飯：右手離碗口 10.7～12.3 cm（男生 11.1），裙子、腳、身體沒穿過吧台，只有吃飯那一根餐具露出來；蔥末放在托盤上底部剛好貼齊（+0.0 cm）、物品欄圖示和手上都是碗裝的；骨架沒有被改到
- [x] 上層能打開的冰箱（2026-12-15，#61，分支 `rayyo/fridge-open`），說明在 `Content/Developers/rayyo/ArtNotes/fridge-v2.md`
  - `Art/Kitchen/SM_Fridge_Open`（190 cm，外框跟 `SM_Fridge` 一樣）：上半部空心（米白內壁）、玻璃層板 141 cm、頂上一塊燈面板；兩扇下門直接做在本體裡（不會開）；UCX 5 塊（下半部、頂蓋、後牆、兩側），**上層開口和層板沒有碰撞**
  - 上門 `Art/Kitchen/SM_Fridge_DoorTop`（88 cm）：外面把手、磁鐵，裡面白色內襯＋2 層門架（瓶子）；軸心規則跟 `SM_Fridge_Door` 一樣
  - Socket 8 個：上門鉸鏈 `Socket_DoorTopHinge_R/L`、食材位置 `Socket_Item_Top1～3`、`Socket_Item_Bottom1～3`
  - 舊的 `SM_Fridge`、`SM_Fridge_Door` 沒改
  - 驗證（示範地圖，沒存）：兩扇門開 ±105° 沒有穿進本體；6 個食材照 Socket 擺，從冰箱前 150 cm、眼睛 160 cm 看都沒被碰撞擋住

## 進行中

## 遇到的問題 / 需要協助
- ian：`ABP_Customer` 已完成，請設定 `BP_Customer`（Mesh `SK_Customer`、Location Z -88、Yaw -90、Anim Class `ABP_Customer`、`BodyMaterials` = `MI_Customer_A~D`），並**刪掉或隱藏暫用圓柱 `Cylinder`**，不然會把模型整個包住（可參考 `Content/Developers/rayyo/Test/BP_Customer_rayyoTest` 的設定）；`DeathDelay` 建議改成 2 秒（倒地動畫 0.93 秒）；客人起身時會一邊滑動一邊站起來，太明顯的話麻煩延遲 0.67 秒再開始走
- ian：髒咖啡杯 `SM_DirtyCoffeeCup` 在 `/Game/Art/Props/`，規格跟 `SM_CoffeeCup` 一樣（軸心杯底中心、Box 碰撞），可以照髒碗的方式換上
- ian：`NS_HitComic` 已完成（`/Game/Art/FX/NS_HitComic`）：在 `BP_Customer` 覆寫 `PlayHit` → Spawn System at Location `NS_HitComic`，Location = `HitLocation`（不用 `HitEffect` 欄位）；要日文字的話之後可以再做 `NS_HitComic_JP`
- neil：冰箱、咖啡機的模型、Socket 和接法寫在 `Content/Developers/rayyo/ArtNotes/appliances-v1.md`
- alex：場景套件的擺法寫在 `Content/Developers/rayyo/ArtNotes/kit-v1.md`，主地圖是共用區塊，請 alex 擺
- alex：窗外街景 `SM_Backdrop_Street` 請照 `Content/Developers/rayyo/ArtNotes/polish-v1.md` 的擺法放在有窗或門的外牆外（入口 Location (1160, −10, 0)、Yaw 90），Details 把 Cast Shadow 關掉、Collision Presets 改成 NoCollision（模型沒有碰撞形狀，但預設 Preset 是 BlockAll）
- neil：洗過的菜模型已經重做，PR 合進 main 後可以把 `NeilItemVisuals.cpp` 的 `FindMesh` 裡「WashedVegetable 換成 Vegetable」那行拿掉
- alex：PR #37 合進 main 之後，主地圖 `櫃台_橫` 可以換成 9 個 `SM_Counter_Bar_100`（中心 y 595、Z 0、Yaw 90、x 630～1430），室內燈可以改回 Static 再 Build Lighting（Production 品質陰影比較平滑）
- alex／achen：座位點（#25 留言）
  - 高度：主地圖 `L_Restaurant` 的座位點是 Z 160，排隊點是 Z 90，客人坐著時腳離地 70 cm（實測最低骨頭 Z 72），請改成 Z 90，凳子座面 66 cm
  - 距離：PLAN 7.3 的座位中心離櫃台邊緣 1 m，客人和菜隔 1.3 m，建議改到 y ≈ 4.6（凳子中心離櫃台 40 cm）
- 坐著的客人變黃燈會播 `A_SitAngry`（`State` 8）；排隊黃燈仍然播站姿的 `A_Angry`

## 更新日期
2026-12-16
