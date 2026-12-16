# kuoyc 的進度

**負責項目：** UI / 經濟：評分條、物品欄、客人頭上點單與血條、開始／結算／暫停選單（`Content/UI/`、`Content/Economy/`、`Source/restaurantsim01/UI/`、`Source/restaurantsim01/Economy/`）

## 本週完成
- [x] VR 3D HUD 架構（2026-12-07）：不用改 Pawn、GameMode、地圖
  - `URestaurantHUDSubsystem`（WorldSubsystem）：遊戲開始時，GameMode 是 `ARestaurantGameMode` 才自動生成 `ARestaurantHUDActor`
  - `ARestaurantHUDActor`：自己找玩家 Pawn 的 `UCameraComponent` 掛上去，跟著視線移動；VR 和電腦測試模式都看得到
  - HUD 的 WidgetComponent 都沒有碰撞：凝視射線、右手光線、桌面準心都會穿過去
- [x] 餐廳評分條 `URatingBarWidget`（PLAN 第 8 節）
  - 位置：相機前 1.5 公尺、偏左上（寬約 41 cm，2026-12-08 從 80 cm 調遠並等比例放大）
  - 綁 `ARestaurantGameMode::OnRatingChanged`，開始時用 `GetRating()` 初始化
  - 0～100 進度條 + 數字；30 分（含）以下紅、31～60 黃、61 以上綠
  - 加減分跳出「+5」「-25」浮動文字，往上飄、淡出，1 秒後消失；同時好幾個時往上疊（最多 3 層），不會蓋到分數
  - 版面全部用 C++ 的 `WidgetTree` 產生，沒有 WBP
  - PIE 測試（`L_Restaurant`）：HUD 生成、掛到 `BP_RestaurantPawn` 的相機、初始 100；客人紅燈離開時 100 → 75 → 50 → 25 → 0，進度條和紅色「-25」正常
  - 測試工具：`ARestaurantHUDActor` 的 `DebugRatingDelta` 和 `Debug Add Five`／`Debug Subtract Twenty Five` 勾選框，透過 `AddRating` 走正式的加減分路徑（Shipping 版無效）
- [x] 物品欄 `UInventoryBarWidget`（PLAN 4.5、第 8 節，2026-12-08）
  - 綁 `URestaurantInventoryComponent` 的 `OnInventoryChanged`、`OnSelectedSlotChanged`；格數照 `SlotCount`
  - 每格：編號 1～5、物品中文名稱（ian 的 `UItemNameLibrary::GetItemDisplayName`）、底部類別顏色條（食材橘、處理過淺綠、咖啡咖啡色、料理桃紅、其他灰藍）
  - 選取的格子黃框 + 放大；空格變淡；有變動的格子彈一下；上方「手上：xxx」
  - 圖示：`/Game/UI/Icons/T_Item_<英文代號>`（例如 `T_Item_EggFriedRice`）存在就自動顯示，沒有就只顯示文字
  - 位置：VR 掛在 `BP_RestaurantPawn` 的 `MotionControllerLeftGrip`（只讀取，不改 Pawn），手腕上方、永遠面向玩家；電腦測試模式在相機前 1.6 公尺偏下
  - `ARestaurantHUDActor::GetInventorySlotWorldLocation(SlotIndex)`：每一格的世界座標（給 neil 做食材飛進物品欄的動畫，#17）
  - 測試工具：`DebugGiveItem`（走 `AddItem`）、`Debug Give Random Item`、`Debug Clear Selected Slot`、`Debug Select Next Slot`、`Debug Log Slot Locations`（勾選框當按鈕用：勾一下就執行，然後自動取消）
  - PIE 測試：放入 蛋炒飯／咖啡／洗過的菜／髒碗，格子、名稱、顏色條、黃框、「手上：蛋炒飯」都正確；第 1 格到第 5 格從相機看是由左到右
- [x] 效能與暫停（2026-12-08）
  - 兩個 WidgetComponent 都改成手動重繪（`SetManuallyRedraw`），只在資料變動或動畫播放中才 `RequestRedraw()`
  - HUD Actor 和元件都 `Tick Even When Paused`：暫停中動畫不會卡住、手腕上的物品欄會跟著手
  - 底色加深（白牆前也看得清楚）
- [x] HUD 不會被場景擋住（2026-12-08）
  - 新增材質 `Content/UI/Materials/M_HUDWidget_NoDepth`：從引擎的 `Widget3DPassThrough` 複製，勾了 **Disable Depth Test**
  - `ARestaurantHUDActor` 開始時找到這個材質就套用到評分條和物品欄（找不到就用引擎預設材質，會被擋但不會出錯）
  - PIE 測試：站在入口牆前 1 公尺，面板在牆後面（1.5～1.6 公尺），兩個面板照樣畫在最上面
- [x] 凝視進度圈（#10，2026-12-08）
  - 新增 `UI/GazeRingWidget.h/.cpp`：36 小段排成一圈，從正上方順時針亮起，最後一段漸亮；後面有半透明深色底圈；下方深色圓角底顯示提示文字（例如「查看點單」）
  - 看滿（觸發）時整圈變綠並閃一下；視線移開就消失
  - 資料只讀 alex 的 `URestaurantGazeComponent`（`GetGazeTarget`、`GetGazeProgress`、`GetGazeText`），開始後在執行時把 `bShowReticle` 設成 false（關掉 alex 的暫用準心）
  - `ARestaurantHUDActor` 新增 `GazePanel`：放在正在看的東西的距離（0.5～5 公尺，VR 裡不用來回對焦），畫面上的大小固定（`GazeRingDiameter` = 1.5 公尺外 12 cm）；一樣不做深度測試、暫停中照常更新、只在凝視中重繪
  - 中央小圓點只在 VR 顯示（電腦測試模式已經有 alex 畫的準心）
  - PIE 測試：看著 1 號桌的客人，log 出現 `RestaurantGaze: triggered BP_Customer_C_2`、`GazeRing: completed "查看點單"`，截圖確認綠色整圈和文字
- [x] 物品欄長名稱：4 個字以上（例如「洗過的菜」「生菜沙拉」）改用小一號的字，一行放得下，不會碰到編號

- [x] 客人展開的完整點單、客人血條（#9、#12，2026-12-08）
  - 不改 ian 的 `ACustomer`／`BP_Customer`：新增 `UI/CustomerUISubsystem`，客人生成時在執行時加上 `UCustomerUIComponent`，元件再自己建立兩個 `UWidgetComponent`
  - 完整點單 `UOrderCardWidget`：綁 `OnOrderExpanded`。內容是「N 號桌」、菜色和咖啡（圖示 + 中文名 + 「等待中」黃字／「已送達」綠字）、耐心條（顏色跟客人燈號一樣）＋「耐心 剩 N 秒」；展開時彈出，視線移開、開始吃、離開、被打倒時收起
  - 血條 `UCustomerHealthBarWidget`：綁 `OnHealthChanged`，第一次被打才出現；扣血時白色殘影慢慢縮、整條彈一下，顏色綠 → 黃 → 紅；被打倒後停在 0，跟著客人一起消失
  - 位置：從玩家看過去放在客人的**右側**、差不多眼睛的高度（點單在上、血條在下），每幀依玩家位置重新算。不放頭上，因為 ian 的點餐氣泡在頭上 Z 140、寬 100 cm，再往上放，站著的玩家要抬頭才看得到；也不放正中間，因為凝視進度圈在客人身上
  - 點單不做深度測試（不會被桌子擋住）；血條有深度測試（不會穿牆）；兩個都沒有碰撞，不會擋住凝視射線
  - 測試工具：`RestaurantHUDActor_0` 的 `Debug Toggle Nearest Order`（走 ian 的凝視介面）、`Debug Damage Nearest Customer`（`ApplyDamage` 25，跟出拳一樣）
  - PIE 測試：準心對著 1 號桌客人 1 秒 → log `RestaurantGaze: triggered`、`OrderCard: ... expanded (醬炒肉 + 咖啡)`，截圖確認點單在客人右側、圖示和文字都正確；展開時剩 12 秒，客人變紅燈離開時自動收起；打 4 拳 100 → 75 → 50 → 25 → 0，`left: Killed`，沒有錯誤
- [x] 物品圖示改用 rayyo 的 `/Game/Art/Textures/Icons/T_Icon_*`（共用 `FRestaurantUIStyle::FindItemIcon`，物品欄和點單都用它）；`/Game/UI/Icons/T_Item_*` 存在時優先，可以拿來覆蓋單一張圖示
- [x] HTC Vive 適配（#19，2026-12-08）
  - Vive 解析度比 PICO 4 低（初代 Vive 每度約 10 像素，PICO 4 約 20），同樣大小的中文字只有一半清楚。以初代 Vive 為最差情況，讓最小的字在眼睛裡至少約 1.1°～1.2°
  - 客人點單和血條**隨距離放大**：1.2 公尺以內原本大小，更遠就等比例放大（最多 2.5 倍），字在眼睛裡一樣大（`ReadableDistance`、`MaxDistanceScale`）。PIE 3 公尺外截圖確認看得清楚
  - 手腕物品欄 20 → 26 cm；物品名稱 15 → 17 號字、圖示 60 → 52 px（4 個字的名稱一行放得下，不會跟圖示重疊）
  - 評分條 41 → 48 cm；凝視圈提示字 22 → 28 號
  - 手腕物品欄掛在 `MotionControllerLeftGrip`：alex 的 Vive 草稿（`alex/vive-headset`）沒有改 Pawn 的元件名稱，OpenXR 對各家手把的 Grip 姿勢定義一致，Vive 手把也適用
  - UI 都是手動重繪、沒有每幀重畫，Vive 90 Hz 不會有額外負擔
  - 還沒有在真的 Vive 上看過；有頭盔時請用 VR Preview 確認字的大小、手腕物品欄的位置
- [x] 共用：`FRestaurantUIStyle::SetupWorldWidget`、`GetNoDepthWidgetMaterial`（HUD 和客人 UI 共用同一套 3D Widget 設定）

- [x] 暫停選單（PLAN 6.1、#10，2026-12-08）
  - `UI/PauseMenuActor`（`ARestaurantPauseMenuActor`）由 `URestaurantHUDSubsystem` 自動生成，綁 alex 的 `OnPauseChanged`；選單鍵（Vive 左手 Menu、鍵盤 M）還是由 alex 的輸入元件處理
  - 內容：「暫停中」、評分／剩餘時間／已服務人數、提示「看著按鈕選擇，或再按一次選單鍵繼續」、三個按鈕
  - 按鈕用 alex 的 `URestaurantGazeButtonComponent`：**繼續**看 1 秒；**重新開始**（重新載入地圖）、**離開遊戲**看 2 秒，避免誤選。看著時按鈕變亮、底部進度條填滿，凝視圈下方也會顯示按鈕名稱
  - 位置：打開的那一刻放在眼睛高度、正前方 1.6 公尺，之後固定在世界中，不跟著頭動（VR 比較不暈）；打開時視線落在資訊列上，不會一打開就誤選；前方有牆就放近（最近 60 cm）並等比例縮小
  - Actor 勾了 Tick Even When Paused（alex 的凝視元件暫停中只認這種 Actor）；收起時按鈕的碰撞全關，不會擋到遊戲中的凝視、右手光線
  - 字的大小以 HTC Vive 為準：1.6 公尺外按鈕文字約 1.7°、資訊約 1.3°
  - 測試工具：`RestaurantPauseMenuActor_0` 的 `Debug Pause`、`Debug Press Resume`
  - PIE 測試：暫停 → 選單出現（評分 100、剩餘 09:57）；凝視「繼續」1 秒 → `resumed`、選單收起；凝視「重新開始」2 秒 → 重新載入 `L_Restaurant`，新的一關正常開始、沒有停在暫停；靠牆暫停 → 放在 60 cm、大小不變；凝視「離開遊戲」2 秒 → PIE 停止；整段 log 沒有錯誤

- [x] 結算畫面（PLAN 第 8 節、#13，2026-12-08）
  - `UI/ResultsActor`（`ARestaurantResultsActor`）由 `URestaurantHUDSubsystem` 自動生成，綁 ian 的 `URestaurantLevelSubsystem::OnLevelEnded`
  - 過關：「打烊囉！今天辛苦了」（綠）；失敗：「餐廳倒閉了……」（紅）；最終評分（顏色跟評分條一樣）
  - 統計（#13）：服務完成、等太久離開、給錯餐點、打倒客人、營業時間；數字打開時一行一行從 0 跳到最終值
  - 按鈕（凝視）：**再玩一次**看 1.5 秒（重新載入地圖）、**離開遊戲**看 2 秒
  - 擺放方式跟暫停選單共用（`FRestaurantUIStyle::ComputeFloatingMenuPlacement`）；轉頭或走開超過 1.5 秒看不到，會自動重新擺到面前
  - 下緣不會蓋到手上的物品欄；打開時視線落在統計上，不會一打開就誤選
  - 關卡結束後按選單鍵不會再打開暫停選單（結算畫面上已經有再玩一次、離開遊戲）
  - 收入（#14）還沒加，等企劃回覆；要加的話在 `UResultsWidget` 多一行
  - 測試工具：`RestaurantResultsActor_0` 的 `Debug Preview Cleared`、`Debug Preview Failed`、`Debug Hide`（用目前的統計預覽，關卡不會真的結束）；`Debug End Level Soon`（營業時間剩 3 秒，真的打烊、過關）
  - PIE 測試：真的失敗（4 位客人等太久，評分 0）→ 結算畫面出現（等太久離開 4 位、營業時間 02:02）；凝視「再玩一次」→ 重新載入、新的一關正常開始；走到結算畫面後面 → 1.5 秒後回到面前；凝視「離開遊戲」→ PIE 停止；整段 log 沒有錯誤
  - 真的過關（2026-12-08 合併 main 後）：`Debug End Level Soon` → 打烊 → 最後一位客人離開 →「CLEARED, rating 75」，營業時間 00:31 跟實際一致；之後按暫停 →「level already ended, pause ignored」，暫停選單沒有打開

- [x] 開始選單（PLAN 第 8 節、6.2，2026-12-08）
  - `UI/StartMenuActor`（`ARestaurantStartMenuActor`）由 `URestaurantHUDSubsystem` 自動生成
  - **不用改 ian 的 CustomerSpawner**：關卡一開始就用 alex 的 `SetRestaurantPaused(true)` 暫停（倒數、客人都停住），玩家凝視「開始營業」（1.5 秒）才取消暫停。停在開始選單的時間不算營業時間
  - 之後 ian 如果加了「不要自動開始」（#22），關卡還沒開始時會改成按下開始才呼叫 `StartLevel()`，不用再改
  - 內容：「瘋狂廚房」、營業 N 分鐘・評分扣到 0 就倒閉、4 行操作說明（看客人、光線＋扳機、揮動手把、選單鍵；只寫 Vive 和 PICO 都有的按鍵）、開始營業／離開遊戲
  - 按選單鍵也能開始；開始選單開著時暫停選單不會打開
  - 暫停選單的「重新開始」、結算畫面的「再玩一次」重新載入時加 `?SkipStartMenu`，跳過開始選單直接開始
  - 測試時不想看到：主控台 `restaurant.ui.StartMenu 0`
  - VR 剛進地圖時頭盔位置可能還沒更新，所以暫停後等 0.4 秒才擺放；轉頭超過 1.5 秒看不到會回到面前
- [x] 右手光線的互動提示（TEAM.md：`URestaurantPointerComponent` → 互動提示 UI，2026-12-08）
  - `UI/PointerHintActor`（`ARestaurantPointerHintActor`）由 `URestaurantHUDSubsystem` 自動生成，不用改 Pawn
  - 光線指到可互動的東西時，在指到的點上方顯示「［扳機］給予」「［扳機］放入蛋」；不能互動但物件有說明時顯示黃字（例如血漬「要拿打掃用具才能清」）；沒有文字就不顯示
  - 文字來自各物件自己的 `GetInteractionText`（neil、ian 的程式），我只負責顯示
  - 一直面向玩家、遠近看起來一樣大（1.6 公尺外約 1.3°）、位置有平滑；不會擋到光線和凝視；暫停中不顯示
- PIE 測試（開始選單、互動提示，2026-12-08）：
  - 進地圖 → 暫停、開始選單出現、暫停選單沒有跟著打開；凝視「開始營業」→ `resumed`、`started (gaze)`
  - 第一位客人在開始營業後 31 秒才等太久離開（開始選單期間耐心有停住）
  - 開始選單開著時被取消暫停（等同按選單鍵）→ `started (menu key)`；結算畫面的營業時間 0 秒（停在開始選單的時間沒算）
  - 暫停選單「重新開始」→ `L_Restaurant?SkipStartMenu` → `StartMenu: skipped (restart)`，直接開始
  - 開始選單「離開遊戲」→ PIE 停止
  - 手上拿蛋、光線指著等餐的客人 →「［扳機］給予」；暫停時提示藏起來
  - 整段 log 沒有錯誤
  - 還沒實測：選單鍵真的按下去（MCP 不能按鍵，用同一條「取消暫停」的路徑測過）、黃字說明（主地圖還沒有 neil 的工作台和血漬，程式路徑一樣）、`restaurant.ui.StartMenu 0`（MCP 不能下主控台指令，已確認指令有註冊）

- [x] 選單、凝視按鈕支援光線＋扳機（#30，2026-12-09）
  - 功能本身是 alex 在 `Core/` 做的（`1bf3f32`）：凝視按鈕指著按扳機（電腦測試模式按 E）馬上觸發，凝視照舊
  - 我這邊：光線互動提示改用 `GetHoveredTarget()`，指著凝視按鈕（冰箱、咖啡機、開始／暫停／結算選單）也會顯示「［扳機］開始營業」「［扳機］拿取 蛋」；按鈕不能按（物品欄滿了）時不顯示；暫停中只顯示暫停選單按鈕的提示
  - 選單文字：按鈕下方「看 N 秒」→「看 N 秒或按扳機」；開始選單底部「看著按鈕，或用光線指著按扳機」；暫停選單底部「看著按鈕或用光線按扳機選擇，再按一次選單鍵繼續」
  - 「重新開始」「離開遊戲」保留扳機馬上觸發（#30 要求所有選單都能用扳機；要瞄準再扣扳機，誤按機會低）

- [x] 遊戲音效系統第一版（分支 `kuoyc/audio`，2026-12-09）
  - `UI/Audio/RestaurantAudioSubsystem`：WorldSubsystem，自動監聽別人公開的事件，不改地圖、Pawn、`BP_Customer`、別人的程式
  - `UI/Audio/RestaurantSoundSet`（`Content/UI/Audio/DA_RestaurantSounds`）：每個事件播哪個音效、各類音量；一個事件可放多個版本隨機挑
  - 事件：客人點餐／變黃／生氣離開／道謝／給錯／挨打／被打倒、進門門鈴、拳頭打中（客人扣血時）、選單按鈕和看客人的「嗶」、光線指到東西、物品進物品欄、換格子、加分／扣分、暫停／繼續、開始營業、打烊提醒、過關／倒閉、背景音樂、環境音
  - 客人、拳頭、門鈴是 3D（從那個位置發出來）；每位客人固定一個音高，聽起來像不同的人；客人語音同時最多 2 個
  - 暫用音效是程式合成的（`VO_*`、`SFX_*`、`UI_*`、`MUS_*`），換正式音效：用同樣的名字覆蓋，或在 `DA_RestaurantSounds` 選新檔案
  - 不包含廚房動作（切菜、洗碗、咖啡、冰箱）：那是 neil 機器上的音效欄位，正式音效做好後請他在藍圖換
  - 主控台 `restaurant.audio.Enable 0` 關掉全部音效

- [x] 迷因音效（2026-12-09）：18 個事件換成迷因音效（kuoyc 從 YouTube 下載，Claude 裁剪重點段落、轉單聲道、統一音量、淡出）
  - 進門 Discord 加入聲、點餐 Huh 貓、變黃 Wait a minute who are you、生氣離開 Bruh、道謝 Owen Wilson Wow、給錯 Vine boom、拳頭 Bonk、挨打 Roblox Oof、打倒 Wilhelm 慘叫
  - 加分 馬力歐金幣、扣分 答錯蜂鳴器、開始 Let's go、打烊 A few moments later、暫停 唱片刮擦＋Yep that's me、過關 Yippee、倒閉 棺材舞（第 8～16 秒）、拿東西 Minecraft 撿東西、背景音樂 Monkeys Spinning Monkeys
  - 光線指到東西、換格子、凝視「嗶」、繼續、環境音維持合成音效（很短又常響，用迷因會太吵）
  - 客人音高偏移改成 ±5%（`DA_RestaurantSounds` 的 `CustomerPitchVariation`），迷因才聽得出原本的梗
  - **版權**：迷因音效版權屬於原作者，只用於學校作業、不販賣；公開上傳遊戲影片可能被版權偵測，到時候換回合成音效即可
  - ~~背景音樂 "Monkeys Spinning Monkeys"~~ 已換掉（見下一項），不用再標註
- [x] 背景音樂換成〈又三郎〉（2026-12-09）：湊友希那翻唱版的前 18 秒，循環播放（`MUS_Music`，立體聲，音量和原本一樣）
  - 原曲是ヨルシカ〈又三郎〉，有版權，只用於學校作業；公開發布要換掉
  - 備註：前奏剛好在 19.2 秒（8 小節）結束，改剪 19.2 秒的話循環會更順

- [x] 中文字型（2026-12-09）：匯入 Noto Sans TC（OFL 授權，Google 開源字型）到 `Content/UI/Fonts/`
  - `FF_NotoSansTC_Bold` / `FF_NotoSansTC_Regular`（FontFace，字型檔本體）、`FF_NotoSansTC_Bold_Font` / `FF_NotoSansTC_Regular_Font`（Font，UI 用這個）
  - 所有 UI 文字自動改用它（粗體用 Bold、一般用 Regular），打包後中文不會變方塊；沒有這些資源時退回引擎預設字型
  - 確認方法：PIE 時 Output Log 篩選 `LogRestaurantUI`，`RatingBar: bound to ...` 那行最後是 `(font: project font)`
  - ian 的頭上氣泡（`WBP_OrderBubble`）想統一字型的話，在 UMG 的 Font Family 選 `FF_NotoSansTC_Bold_Font`

- [x] 牆上的配方圖（2026-12-09，#33 B：achen 決定牆上放一張圖）
  - `UI/RecipeBoardActor`、`UI/RecipeBoardWidget`：4 道菜＝食材圖示＋名稱，要先處理的標「蔥→砧板切」「菜→水槽洗」；內容讀 alex 的 `URestaurantRecipeLibrary`，配方改了會跟著變
  - 位置：廚房後牆、置物架正上方（900, 985, 250），160×90 cm，站在櫃台約 2.7 公尺。左牆的菜單板離櫃台約 11 公尺，VR 看不清楚所以沒放那裡
  - 不用改主地圖：`L_Restaurant` 開始時自動生成（不存進地圖）。alex 想調位置的話，在主地圖放一個 `RestaurantRecipeBoardActor`，就會改用地圖裡的那個
- [x] 結算畫面星星（2026-12-09，#33 C：achen 決定依服務人數）
  - 服務完成 9 位以上 3 星、6～8 位 2 星、3～5 位 1 星、0～2 位沒有星星；倒閉沒有星星
  - 數字跳完後星星一顆一顆蹦出來，下面寫「再服務 N 位就能拿到 X 星」
  - 門檻在 `RestaurantResultsActor` 的 `ThreeStarServed` / `TwoStarServed` / `OneStarServed`，試玩後可以調
- [x] #14 決定不做經濟系統（achen 2026-12-09），結算畫面不加收入欄

## 進行中

- [x] 打人結局（#36，achen 2026-12-10 確認照提議做；2026-12-12 照 achen 12/11 #31 的決定把門檻從 5／15／30 改成 5／12／20）
  - 過關時依打死人數：≥ 5 黑心名廚（黃）、≥ 12 警察查封（紅）、≥ 20 都市傳說（紫）；倒閉不變
  - 標題換成結局名稱，星星下面那行換成結局說明；星星和統計照常顯示
  - 門檻在 `RestaurantResultsActor` 的 `Villain Kills`／`Police Kills`／`Legend Kills`（**Restaurant → Results**）
  - 專屬音效：`UI_EndingVillain`／`UI_EndingPolice`／`UI_EndingLegend`，還沒有音效檔時播過關音效

- [x] 物品欄等東西飛到才換（#43，2026-12-10，分支 `kuoyc/inventory-arrival`）
  - 問題：物品欄資料一變就馬上換圖示、彈一下，但 neil 的 `AItemFlyout` 要約 0.8 秒才飛到（咖啡要先倒、砧板要等最後一刀，差更久）
  - 新增 `ARestaurantHUDActor::ExpectItemFlyout(this, Item)`、`NotifyItemFlyoutLanded(this, Item)`（static，Blueprint 也能呼叫）：
    Expect 之後那一格先維持原本的樣子（空格／原本的蔥），Landed 才換成新的東西並彈一下；「手上：xxx」也一起等
  - Expect 在物品欄更新的前後同一幀呼叫都可以（冰箱：AddItem 之後；砧板：`Interact` 回傳之前）
  - 保底：最多等 4 秒（`MaxWaitSeconds`），沒收到 Landed 也會照常顯示；暫停中不計時；等的時候那格被拿走就直接顯示現在的內容
  - **neil 那邊加呼叫之前，行為跟以前完全一樣**
  - 自動化測試 `Restaurant.UI.InventoryFlyout`（冰箱、砧板、保底、被拿走、過期 6 種情況）通過；neil 的 `Restaurant.Neil.Flyout`／`FlyoutSlot` 也通過
  - 測試工具：`Debug Give Item With Flyout`（隨機物品從相機前方飛進物品欄）
  - 2026-12-12 PIE 用 neil 真的呼叫（`03460ab`）驗證：凝視冰箱「蛋」→ `slot 1 waits for Egg to fly in` → 0.7 秒後飛到才顯示，沒有逾時

- [x] 選單開著時藏起物品欄＋音效全部驗證（2026-12-11，分支 `kuoyc/ui-polish`）
  - 開始選單、暫停選單、結算畫面開著時物品欄自動藏起來，關掉就恢復（之前電腦模式下物品欄會蓋住結算畫面下緣）
  - 新增測試工具 `Debug Serve Nearest Customer`、`Debug Wrong Item Nearest Customer`（跟 `restaurant.Serve`／`restaurant.WrongItem` 一樣呼叫 `ACustomer::ReceiveItem`），不用主控台也能測上菜
  - PIE 驗證（Log 篩 `Audio: play`，主控台 `log LogRestaurantUI Verbose`）：暫停／繼續、出拳、受傷、打倒、上菜道謝、加分、上錯菜、扣分、生氣離開、打烊鐘、過關、黑心名廚結局音效都有播
  - 還沒用耳朵確認：暫停時音樂變小聲的程度（程式路徑有跑到）

- [x] 看配方的畫面（#31，achen 12/11 決定，2026-12-12，分支 `kuoyc/recipe-view`）
  - 按看配方鍵（Vive 右手 Menu、電腦模式 `R`，alex 做的 `ToggleRecipe`）→ 配方出現在眼前 1.6 公尺、100 cm 寬，再按一次收起來
  - 內容跟廚房後牆的配方圖一樣（`URecipeViewWidget` 裡放一個 `URecipeBoardWidget`），配方改了兩邊一起變
  - **不會暫停**：客人照樣在等，物品欄照常顯示；畫面固定在世界中（VR 比較不暈），轉頭超過 70° 或走到 2.8 公尺外、2 秒後就重新擺到面前（開著配方邊走邊做菜也會跟過來）
  - 右下「關閉」按鈕：看 1 秒或用光線按扳機（電腦模式準心對著按 E）
  - 會自動收起：暫停、評分扣到 0（GameMode 自動關）、關卡結束（時間到打烊完、服務滿 9 位提早過關：結算畫面和配方畫面都會呼叫 `SetRecipeVisible(false)`）；結束後再按也打不開
  - 打開／收起有輕的 UI 音效（跟換格子同一個），暫停、倒閉、結束時不出聲
  - 新增：`UI/RecipeViewActor`、`UI/RecipeViewWidget`（`URestaurantHUDSubsystem` 自動生成，不用改地圖）
  - 自動化測試 `Restaurant.UI.RecipeView`（開、關、關閉按鈕、轉身／走遠重新擺放、提早過關自動收起、結束後打不開）、`Restaurant.UI.EndingThresholds`（5／12／20）通過；`Restaurant` 全部 42 個通過（合進最新 main `1d1ccca` 後）
  - PIE 測過：版面（沒擋到評分條、物品欄）、準心看「關閉」1 秒收起、轉身／走遠移回眼前、暫停和評分扣到 0 自動收起
  - 還沒測：Vive 實機的右手 Menu（alex 的按鍵 `1d1ccca` 已在 main，等 ian 借頭盔試）

- [x] 開始選單操作說明照新的 Vive 按鍵（#19，alex main `3996770`，2026-12-12，分支 `kuoyc/howto-vive`）
  - 原本只寫「選單鍵＝暫停」，但現在左手選單鍵暫停、右手選單鍵看配方，玩家分不出來；也沒寫換物品欄和移動
  - 改成 8 行：看客人、光線＋扳機、握把換物品欄、揮動手把、左手選單鍵暫停、右手選單鍵看配方、右觸控板按下瞬間移動、左觸控板左右轉向
  - 字的大小不變（26），面板加高（640 → 782 像素），按鈕跟著往下移；PIE 截圖確認沒重疊，凝視「開始營業」照常開始
  - 暫停選單底部改成「再按一次**左手**選單鍵繼續」

- [x] 左手配方卡＋物品欄位置（#59、#31，2026-12-14，分支 `kuoyc/recipe-card`）
  - 原因：物品欄的位置照手把 Grip 的座標軸算，實機軸向不同，「上方」變成下面
  - 改成從玩家的眼睛看：**物品欄在左手右邊、配方卡在左手上方**，都面向眼睛、保持水平、不重疊；不管哪一種手把都一樣（`FRestaurantUIStyle::ComputeHandPanelTransform`）
  - 配方改成 30 cm 寬的卡片跟著左手；電腦測試模式縮小放在畫面左下角。拿掉「關閉」按鈕（跟著手動會誤觸），再按一次看配方鍵收起
  - 要調位置：`RestaurantHUDActor_0` 的 `Inventory Hand Right / Up`、`RestaurantRecipeViewActor_0` 的 `Card Hand Right / Up`、`Card Hand World Width`
  - **還沒在頭盔上看過**：只用模擬的左手檢查過
- [x] 給 alex（#31）：`ARestaurantHUDActor::GetDisplayedItemAt(this, 格子, Item)` 和 `OnDisplayedItemChanged`，右手的模型可以等飛入動畫到了再換
- [x] 打包版拿菜等很久（#54）：菜、蔥的模型沒有打包進去（執行時才用路徑載入），所以沒有飛入動畫、等到逾時
  - 物品欄這邊：沒有模型就不等，直接顯示（已改）。模型本身要 alex 在 `DefaultGame.ini` 加 cook 資料夾 `/Game/Art/Props`
- [x] 開始選單操作說明加上 Focus 3／Cosmos 按鍵（#60，2026-12-14）：右手 B 看配方、右蘑菇頭瞬移、左蘑菇頭轉向；初代 Vive 的寫在括號裡
- [x] VR 物品欄改到視線正下方（#60，12/15 實測後 ian 決定，取代 #59 的「左手右邊」，2026-12-15，分支 `kuoyc/inventory-bottom`）
  - 眼睛前方 1 公尺、往下 28°，50 cm 寬，面向眼睛、上緣水平。**不跟著頭動**：抬頭、低頭、轉頭 35° 以內都不動，眼睛可以往下看它；身體轉超過 35° 才慢慢跟過來。瞬移、走路、蹲下都跟著眼睛的位置
  - 不掛在相機底下（VR 的 Late Update 會讓它跟著頭晃），每幀自己算位置
  - 配方卡維持在左手上方，不用改。電腦測試模式不變
  - 要調：`RestaurantHUDActor_0` 的 `Inventory VR Distance / Down Angle / World Width`、`Inventory Follow Dead Zone / Speed`
  - 新測試 `Restaurant.UI.InventoryBelowView`；全部 52 個 `Restaurant` 測試通過；PIE 截圖確認位置、方向、左右沒反
  - **還沒在頭盔上看過**
- [x] 開始選單操作說明改成 12/16 的新按鍵（#60、#31，2026-12-16，分支 `kuoyc/howto-keys`）
  - 照 alex 在 Release `focus3-2026-12-14` 的按鍵表：右握把用手抓放／碰按鈕、左蘑菇頭走路、右蘑菇頭左右換物品欄、左手 X／Y 轉向；初代 Vive 的寫在括號裡
  - 8 行 → 10 行，字的大小不變（26），面板加高 782 → 866 像素，按鈕往下移（約在視線下方 17.5°）
  - 58／58 個 `Restaurant` 測試通過；PIE 截圖確認每一行都放得下、沒蓋到按鈕，「開始營業」照常

## 遇到的問題 / 需要協助

**給 neil（#43）：** 物品欄等飛入動畫的 API 好了，請在你的檔案加呼叫：
- 給東西的那一刻：`ARestaurantHUDActor::ExpectItemFlyout(this, Item);`（`GlowGazeButtonComponent` 確認有拿到之後、`FoodProcessorStation::Interact` 處理好 `return Result` 之前）
- `AItemFlyout::EndPlay`：`ARestaurantHUDActor::NotifyItemFlyoutLanded(this, Item);`

**給 ian：**
- ~~客人凝視、點單事件、血條~~：已在 #9 完成（`OnOrderExpanded`、`OnHealthChanged`；血條由我在執行時動態加 `UWidgetComponent`）。
- ~~開始選單需要 `CustomerSpawner` 不要自動 `StartLevel()`（#22）~~：已改用「開場暫停」做好，不需要改 Spawner。#22 加了選項的話，開始選單也會自動配合。

**~~給 Huang-Tzu-Chen（#14）~~：** 已決定不做經濟系統。

## 怎麼測試配方圖和星星
1. 打開 `L_Restaurant` 按 Play，走到櫃台後面、轉身面向廚房後牆（冰箱那面牆）：置物架上方有「配方表」。
2. Output Log 篩選 `LogRestaurantUI`：`HUD: spawned RestaurantRecipeBoardActor_0`、`RecipeBoard: ... at V(X=900.00, Y=985.00, Z=250.00)`。
3. 星星：`Shift+F1` → Outliner 選 `RestaurantResultsActor_0` → Details 的 **Restaurant → Debug** 勾 `Debug Preview Cleared`（用目前的服務人數預覽）。想看 3 星可以先把 **Restaurant → Results** 的 `Three Star Served` 改成 0 再勾一次（只影響這次 Play）。
4. Log：`Results: CLEARED, ... stars 2 (next +3)`。

**~~打包注意~~（已完成）：** `M_HUDWidget_NoDepth`、字型、圖示是 C++ 用路徑讀取的，alex 已在 `DefaultGame.ini` 加上 `+DirectoriesToAlwaysCook=(Path="/Game/UI")` 和 `(Path="/Game/Art/Textures/Icons")`，打包時會被 cook。

**~~main 從乾淨狀態編譯會失敗~~（#21）：** ian 已修好並合進 main（`87933c2`），合併後不加 `-BytesPerUnityCPP=1` 也能正常編譯（2026-12-08 確認）。

## 怎麼測試配方卡和左手的面板
1. 打開 `L_Restaurant` 按 Play，開始營業。
2. 按 `R` → 畫面左下角出現配方卡，沒有擋到物品欄；客人照樣在動。再按 `R` 收起來。
3. 打開後按 `M` 暫停 → 配方收起；繼續後要再按 `R` 才會打開。結算畫面出現時也會收起，之後按 `R` 打不開。
4. 沒有頭盔時檢查 VR 的位置：`Shift+F1` → Outliner 選 `RestaurantHUDActor_0` → **Restaurant → Debug** → `Debug Hand Offset` 填 (45, -15, -12)、勾 `Debug Force Hand Panels` → 配方卡在假左手上方、物品欄在視線下方（電腦畫面看不到 28°，可以暫時把 `Inventory VR Down Angle` 改成 14）。改 `Debug Hand Rotation`，配方卡的位置應該都不變。
5. VR：按看配方鍵（Focus 3／Cosmos 右手 B、初代 Vive 右手 Menu），配方卡在左手上方；物品欄在視線正下方。
6. 自動化測試：`Restaurant.UI.RecipeView`、`Restaurant.UI.HandPanelPlacement`、`Restaurant.UI.DisplayedItem`、`Restaurant.UI.InventoryBelowView`。
7. Output Log 篩選 `LogRestaurantUI`：`inventory panel below the view (VR: ...)`、`RecipeView: opened (left hand)`／`(desktop, lower left)`。

## 怎麼測試打人結局
1. Play → `Shift+F1` → Outliner 選 `RestaurantResultsActor_0`。
2. Details 的 **Restaurant → Debug**：`Debug Preview Killed Count` 填 5（或 12、20），再勾 `Debug Preview Cleared`。
3. 看到「黑心名廚／警察查封／都市傳說」標題和說明，聽到結局音效；Log：`Results: CLEARED (Police), ...`。
4. `Debug Preview Killed Count` 改回 -1 就是用真的打死人數。

## 怎麼測試評分條
1. 打開 `L_Restaurant`，按 Play（不用頭盔就是電腦測試模式）。
2. 畫面左上方會看到「餐廳評分 100」和綠色進度條。
3. 等第一位客人入座點餐（約 5 秒），按 `~` 輸入 `restaurant.Status`，找出 `Green (...) wants ...` 的桌號。
   - 桌號從 1 開始（1～3），客人是隨機選位子的，不一定在 1 號桌。
   - 指令和桌號之間**要有空格**：`restaurant.WrongItem2` 會顯示 `Command not recognized`。
4. 點餐後約 25 秒內（綠燈 15 秒 + 黃燈 10 秒）輸入 `restaurant.WrongItem <桌號>` → 跳出紅色「-25」，分數變 75，客人離開。
   - 桌子沒有已點餐的客人時會顯示 `Table N has no customer with an order`，分數不變。
5. 等下一位客人點餐，再用 `restaurant.Status` 查桌號，輸入 `restaurant.Serve <桌號>` → 綠色「+5」，75 → 80。
   - 分數是 100 時不會再加，也不會跳字，所以要先扣分。
6. 不用 console 的方法：PIE 時按 `Shift+F1` 叫出滑鼠，在 Outliner 搜尋並選 `RestaurantHUDActor_0`，Details（Window → Details）的 **Restaurant → Debug** 有 `Debug Add Five`、`Debug Subtract Twenty Five` 勾選框，勾一下就執行（只在編輯器 / Development 版有效）。1 秒內勾兩次 `Debug Subtract Twenty Five` 可以看到兩個「-25」上下疊著。
7. Output Log 篩選 `LogRestaurantUI`：會看到 `rating changed -> 80 (+5)`、`floating text "+5" spawned (green)`、`removed after 1.00 s`。

## 怎麼測試物品欄
1. 打開 `L_Restaurant`，按 Play（電腦測試模式）。畫面下方會看到 5 個空格和「手上：（空）」。
2. 拿東西：走到冰箱前，準心對著食材按鈕約 1 秒；或按 `Shift+F1`，在 Outliner 選 `RestaurantHUDActor_0` → Details 的 **Restaurant → Debug** → 勾 `Debug Give Random Item`。
3. 放進去的格子會彈一下、顯示中文名稱和顏色條；按 `1`～`5`、`Tab`、`Q` 切換格子，黃框和「手上：xxx」會跟著變。
4. 暫停測試：按 `M` 暫停，再勾 `Debug Give Random Item`，物品欄照樣更新。
5. VR：戴上頭盔用 VR Preview 開，物品欄在視線正下方（眼睛往下看就看到）；抬頭、低頭、稍微轉頭都不會動，身體轉過去它才慢慢跟過來（#60）。
6. 遮擋測試：走到桌子或牆前面（1 公尺以內），物品欄和評分條都不會被擋住。
7. Output Log 篩選 `LogRestaurantUI`：`HUD: using /Game/UI/Materials/M_HUDWidget_NoDepth...`、`Inventory: bound to ...`、`slot 1 None -> Egg`、`selected slot 2`、`inventory panel below the view (VR: ...)` / `on camera`。

8. 飛入動畫（#43）：勾 `Debug Give Item With Flyout`，東西從相機右前方飛進物品欄，那一格要等東西飛到才換、才彈一下。Log：`with flyout, lands in 0.78 s`、`slot N waits for Egg to fly in`、`slot N None -> Egg`。

## 怎麼測試凝視進度圈
1. 打開 `L_Restaurant`，按 Play（電腦測試模式），等客人坐下。
2. 準心對著坐著的客人：準心外圍出現一圈，大約 1 秒從正上方順時針填滿，下方顯示「查看點單」。
3. 填滿時整圈變綠、閃一下，客人的點單會展開。視線移開，圈和文字就消失。
4. 遠近測試：從不同距離看客人，圈在畫面上的大小都一樣。
5. VR：戴上頭盔用 VR Preview 開，畫面正中央會有一個小白點（取代 alex 的暫用準心）；看著客人時一樣會出現進度圈。
6. 想看數值：`Shift+F1` → Outliner 選 `RestaurantHUDActor_0` → Details 的 **Restaurant → Debug** → 勾 `Debug Log Gaze`，Output Log 會印出目前目標、進度、圈的距離。
7. 圈太大或太小：同一個 Details 的 **Restaurant → HUD** 改 `Gaze Ring Diameter`（1.5 公尺外的直徑，cm）。

## 怎麼測試客人點單和血條
1. 打開 `L_Restaurant`，按 Play（電腦測試模式），等客人坐下、頭上出現點餐氣泡。
2. 準心對著客人約 1 秒：進度圈填滿，客人**右側**出現點單卡：「N 號桌」、菜色和咖啡的圖示與名稱、黃色「等待中」、耐心條和「耐心 剩 N 秒」。
3. 視線移開 → 點單收起。客人變紅燈離開時也會自動收起。
4. 走到客人的另一邊再看：點單還是在你看過去的右側、面向你。
5. 已送達：按 `~` 輸入 `restaurant.Serve <桌號> dish`（只送菜），再凝視客人 → 菜那一行變灰、顯示綠色「已送達」，咖啡還是「等待中」。
6. 血條：對客人出拳（或 `Shift+F1` → Outliner 選 `RestaurantHUDActor_0` → Details 的 **Restaurant → Debug** → 勾 `Debug Damage Nearest Customer`）。第一次被打才出現在點單下方，白色殘影慢慢縮；打 4 次客人倒下，血條跟著客人消失。
7. 不用凝視也能打開點單：同一個 Debug 區勾 `Debug Toggle Nearest Order`。
8. 位置、大小可以在 PIE 中選客人身上的 `KuoycCustomerUI` 元件調 `Order Card Offset`、`Health Bar Offset`（X 朝玩家、Y 玩家的右邊、Z 上方）。
9. VR：用 VR Preview 開，確認點單站著看得清楚、不用抬頭（我只在電腦測試模式驗證過）。
10. Output Log 篩選 `LogRestaurantUI`：`CustomerUI: attached to ...`、`OrderCard: ... expanded/collapsed`、`HealthBar: ... 75 / 100`、`Icons: ... -> /Game/Art/Textures/Icons/...`。

## 怎麼測試暫停選單
1. 打開 `L_Restaurant`，按 Play，按 `M`（VR：左手 Menu 鍵）暫停。正前方出現「暫停中」選單，客人和倒數都停住。
2. 用滑鼠（VR：轉頭）把準心移到「繼續」上：按鈕變亮、底部進度條 1 秒填滿 → 遊戲繼續、選單收起。再按一次 `M` 也可以繼續。
3. 「重新開始」「離開遊戲」要看 2 秒。重新開始會重新載入這張地圖；離開遊戲在 PIE 中是停止 Play。
4. 打開後轉頭：選單固定在原地，不會跟著頭動。
5. 站在牆前面暫停：選單會放近，但看起來一樣大，按鈕選得到。
6. 不用按鍵：`Shift+F1` → Outliner 選 `RestaurantPauseMenuActor_0` → **Restaurant → Debug** → `Debug Pause`、`Debug Press Resume`。
7. Output Log 篩選 `LogRestaurantUI`：`PauseMenu: opened 160 cm in front of the player`、`PauseMenu: Resume`、`closed`。

## 怎麼測試結算畫面
1. 打開 `L_Restaurant`，按 Play，什麼都不做：大約 2 分鐘後 4 位客人等太久離開、評分歸 0 → 結算畫面「餐廳倒閉了……」。
2. 不想等：`Shift+F1` → Outliner 選 `RestaurantResultsActor_0` → **Restaurant → Debug** → `Debug Preview Cleared` / `Debug Preview Failed`，`Debug Hide` 收起。
3. 看「再玩一次」1.5 秒 → 重新開始；看「離開遊戲」2 秒 → 停止 Play。
4. 轉身背對結算畫面，1.5 秒後它會回到面前。
5. 過關測試：主控台 `restaurant.LevelTime 5`（或 `RestaurantResultsActor_0` 的 `Debug End Level Soon`）→ 打烊 → 座位上的客人服務完或離開 → 結算畫面「打烊囉！今天辛苦了」。
6. Output Log 篩選 `LogRestaurantUI`：`Results: FAILED, rating 0, served ...`。

## 怎麼測試開始選單
1. 打開 `L_Restaurant`，按 Play：正前方出現「瘋狂廚房」開始選單，客人和倒數都停住。
2. 準心看著「開始營業」1.5 秒 → 開始營業；或按 `M`（VR：選單鍵）也能開始。
3. 「離開遊戲」看 2 秒 → 停止 Play。
4. 暫停選單按「重新開始」、結算畫面按「再玩一次」→ 重新載入後**不會**再出現開始選單。
5. 不想每次都看到：Play 之前在主控台打 `restaurant.ui.StartMenu 0`。
6. Output Log 篩選 `LogRestaurantUI`：`StartMenu: level running, paused until the player starts`、`StartMenu: started (gaze)`。

## 怎麼測試光線互動提示
1. Play 之後開始營業。電腦測試模式的光線就是畫面中央。
2. `Shift+F1` → Outliner 選 `RestaurantHUDActor_0` → **Restaurant → Debug** → `Debug Give Item` 選一樣食物（例如蛋）。
3. 準心指著坐好、等餐的客人 → 指到的地方上方出現「［扳機］給予」。空手指著客人不會出現（客人空手不能互動）。
4. 指著 neil 的工作台、血漬（場景裡有的話）→ 出現「放入蛋」「要拿打掃用具才能清」等文字。
5. 準心指著冰箱的按鈕 → 出現「［扳機］拿取 xxx」；物品欄滿了 → 不出現。
6. 按 `M` 暫停 → 準心指著暫停選單的按鈕 → 出現「［扳機］繼續」；指著場景裡的東西不出現。按 `E` → 馬上繼續。
7. 開始選單：準心指著「開始營業」→ 出現「［扳機］開始營業」，按 `E` 馬上開始。

## 怎麼測試音效
1. Play → 聽到背景音樂和低沉的環境音；開始選單看「開始營業」→「嗶」＋開店鈴聲。
2. 客人進門 → 門口方向「叮咚」；入座點餐 → 從客人位置傳來「嗯？」；等太久變黃 →「哼哼」；離開 → 生氣的長音、扣分「嗡」。
3. 打客人 → 拳頭聲＋慘叫；打倒 → 長長的「喔～」。
4. 出餐正確 → 道謝＋加分「叮」；給錯 → 抱怨＋扣分。
5. 冰箱拿東西 → 物品欄「啵」；滾輪換格子 →「滴」；準心指到客人 → 很輕的「嗒」。
6. 按 `M` 暫停 →「降音」，音樂變小聲；繼續 →「升音」，音樂恢復。
7. 打烊 → 三聲鐘響；結算 → 過關號角或失敗的「哇哇哇」，音樂淡出。
8. Output Log：`Audio: ready in L_Restaurant (... 23 sounds loaded)`、`Audio: bound to ...`；要看每次播放，主控台打 `log LogRestaurantUI Verbose`，會出現 `Audio: play ...`。

## 更新日期
2026-12-14
