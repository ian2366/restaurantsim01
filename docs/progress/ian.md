# ian 的進度

**負責項目：** 遊戲系統：客人、排隊、點餐、點餐單、關卡計時（`Content/Systems/`、`Source/restaurantsim01/Systems/`）

## 本週完成
- [x] 客人系統 C++ 放進 `Source/restaurantsim01/Systems/`，跟 alex 的 `Core/` 一起編譯通過（2026-12-07）
  - 客人：到店 → 排隊 → 入座 → 等 3 秒點餐 → 綠 35 秒 → 黃 20 秒 → 紅（紅燈離開 -25）（耐心 achen 12/9 改，#33）
  - 來客：**越來越快**，開場每 20 秒一位，前 4 分鐘平均縮短到 8 秒，最後 1 分鐘每 8 秒一位，一局約 26 位（`SpawnIntervalStart`／`SpawnIntervalEnd`／`SpawnRampTime`，achen 12/11，#31，2026-12-11；原本固定 15 秒）
  - 排隊：最多 12 人（PLAN 5.1，2026-12-07 從 5 改成 12），排隊時耐心也在算；排滿了新客人不來（不扣分）
  - 入座：有好幾個空位時隨機選一個（不會永遠先坐 1 號桌）
  - 點餐：從 4 道菜隨機選一道，隨機要不要咖啡；頭上氣泡顯示「蛋炒飯 + 咖啡」
  - 收餐：對 → 收下；點咖啡的要兩樣都給才算完成（+5）；給錯 → -25、客人離開
  - 上菜點：每個座位的桌面自動有一個 `AServingSpot`，光線指桌面按扳機 = 把菜放到桌上給客人，桌上會出現那道菜（先用彩色圓柱代替）
  - 移動：客人從門口（`CustomerSpawner` 的位置）滑到排隊點／座位，吃完滑回門口才消失（`WalkSpeed` 150 cm/s）。之後的走路動畫用 `IsMoving()` 判斷
  - 吃飯：餐點到齊後坐著吃 5 秒（`EatDuration`）才離開，吃的時候不收東西、不會不耐煩
  - 吃完就離開，**座位馬上空出來**：碗的系統刪掉了（achen 12/9，#31），`ADirtyBowl`、`restaurant.RemoveBowl` 都拿掉了（2026-12-10）
  - 第一位客人開始後 1 秒才來（`FirstSpawnDelay`，遊戲時間）：kuoyc 的開始選單在第一幀暫停，門口才不會先站一個被凍住的客人（2026-12-09）
  - 被打：一拳 25，100 血，打死留血漬、不扣分；倒在原地 2 秒（`DeathDelay`）才消失，動畫藍圖用 `IsDead()`
  - 血漬沒清：放著 2 分鐘（`BloodStainPenaltyDelay` 120，achen 12/11 #31 從 5 分鐘改）扣 5 分（`BloodStainPenalty`），每灘只扣一次；拖把清掉就不扣（achen 12/9，#4，2026-12-10）。計時器 `UBloodStainPenaltyComponent` 掛在血漬上，番茄醬清乾淨（neil 的 `OnCleaned`）那一刻就停止，清潔特效還在播也不會被扣
  - 坐著被打倒、**凳子上有番茄醬：清乾淨之前這個座位不安排客人**，清完排隊的人馬上入座（neil #44，用 `ABloodStain::IsSeatStained`／`OnCleaned`，2026-12-10）
  - 客人離開座位時先在原地站起來 0.67 秒（`StandUpDelay`，配合 rayyo 的 `A_StandUp`）再走
  - 客人身體顏色：`BodyMaterials` 隨機挑一個（rayyo 的 `MI_Customer_A～D`）
  - `BP_Customer` 換上 rayyo 的 `SK_Customer`（Z -88、Yaw -90）＋ `ABP_Customer` 動畫，暫用圓柱隱藏（2026-12-09，#6、PR #29）
  - 被打時在出拳位置跳 rayyo 的打擊漫畫字 `NS_HitComic`（`BP_Customer` 的 `PlayHit` 事件，2026-12-10，#5）
  - 點餐單：`OrderSubsystem` 記錄所有單，文字「2 號桌：蛋炒飯 + 咖啡」
  - 凝視客人約 1 秒展開完整點單（#9）：`OnOrderExpanded(Customer, bExpanded)`，UI 由 kuoyc 做
  - 關卡：一關 **5 分鐘**（`LevelDuration` 300，achen 12/11 #31 從 10 分鐘改；ian 2026-12-07 決定的結束規則）
    - 時間到 → **打烊**：不再來客人，排隊的客人離開（不扣分），座位上的客人照常服務完（評分照算）→ 座位都空了才過關
    - 評分扣到 0 → **失敗**：所有客人變紅燈、生氣離開（不再扣分），馬上結束
    - 服務完成第 9 位客人 → **馬上過關**（三星），不用等 5 分鐘，場上剩下的客人開心離開（`ClearServedCount`，achen 12/9，#36，2026-12-10）
  - 結算統計（#13）：服務完成、紅燈離開、給錯、打倒、沒清的血漬的次數，存活時間
  - 桌上的菜用 rayyo 的模型（#6）：4 道菜 + `SM_CleanBowl`、`SM_CoffeeCup`，C++ 預設就填好（`AServingSpot` 的 `ItemMeshes`、`BowlMesh`），主地圖不用另外設定
  - 測試用主控台指令 `restaurant.*`（見下面）
  - 自動測試 22 項（`Restaurant.Ian`，見下面），全部通過
- [x] **女生客人**（rayyo #50，2026-12-14）：`ACustomer` 的 `BodyMeshes`（C++ 預設 `SK_Customer`＋`SK_Customer_F`），每位客人開始時隨機選一個，男女各半；`BP_Customer` 不用改
- [x] **客人頭部碰撞**（12/15 學校實測 #60，2026-12-15）：原本拳頭只認膠囊（半徑 34 cm），客人吃飯時頭離中心線 33 cm，打頭沒反應
  - `ACustomer::HeadHitBox`：掛在 `head` 骨頭、半徑 20 cm，跟著動作移動；只跟拳頭（WorldDynamic）重疊，不擋光線、不擋玩家；倒下時關掉
  - rayyo 的 `head` 骨頭帶 **100 倍縮放**，球用絕對縮放、位置除掉骨頭縮放（`PlaceHeadHitBox`）
- [x] **砸食材扣耐心**（neil #63，2026-12-18）：`ACustomer::ScalePatience(Factor)`，剩下的耐心 × Factor，依新的剩餘時間重算綠／黃燈，0 就紅燈離開 -25
  - 只有正在倒數時有效（排隊、等餐）；剛入座還沒點餐、正在吃、正在離開時耐心不變（血照扣）
  - neil 砸飯／肉／醬時呼叫 `ScalePatience(0.5)`；2026-12-20 用 main `8ee87eb` 在編輯器裡測過，正常
- [x] **食材放置區**（PLAN「廚房後牆左段，放置／拿取，一共 8 格，暫放物品」，2026-12-10）：`AItemStorageSlot`，一格一個 Actor
  - 光線指著格子按扳機（電腦 E）：手上有東西、格子空的 → 放上去；空手、格子有東西 → 拿回來；格子滿了又拿著東西 → 放不上去（一格 1 個）
  - 什麼都能放（食材、做好的菜、咖啡、拖把），模型用 neil 的 `UNeilItemVisuals`，太大的會縮進格子（`ItemMaxSize` 22 cm）
  - 托盤：rayyo 的 `/Game/Art/Kitchen/SM_Tray`（#46）自動套用（`TrayMeshAsset`），東西放在托盤上面
  - 做好的菜下面自動加 `SM_CleanBowl`，菜＋碗一起縮進格子；食材、咖啡、拖把不加碗（12/15 實測 #60）
  - `L_Ian_Test` 玩家背後的小檯子放了 4 格；主地圖的 8 格 alex 已經放好（`b4c8248`）

## 進行中
- [ ] 頭盔實測（#64，12/20 打包版）：砸食材扣耐心、打客人的頭、整局玩到結算畫面，結果和 log 回報在 #64

## 遇到的問題 / 需要協助

**給 alex：** 之前請的 3 件事（hook、`CleanBowl`、評分上限 100）都完成了，謝謝！

**問 achen 的都決定了（12/9、12/11，#4、#31、#33、#36）：** 碗的系統刪掉、血漬 2 分鐘沒清 -5、菜和咖啡要給齊、給錯的東西留在手上、一局 5 分鐘。

---

## 給其他組員：怎麼接我的系統

### 物品名稱（不要搞混）
- **物品一律用 alex 的 `ERestaurantItem`**（`Core/RestaurantTypes.h`）。我沒有另外定義物品。
  - 我之前在 `Content/Systems/Data/` 做的藍圖版 `E_Item`、`S_Recipe`、`DT_Recipes` **已經作廢**（沒有上傳，也不要用）。
- **配方一律用 alex 的 `URestaurantRecipeLibrary`**（`FindDish`、`CanPlaceInAssembly`、`GetChoppedResult`、`GetWashedResult`）。
- **畫面上要顯示中文名稱，用 `UItemNameLibrary::GetItemDisplayName(Item)`**（藍圖搜尋「Get Item Display Name」）。
  因為 `UMETA(DisplayName)` 只有編輯器裡有，打包成遊戲後會變成英文代號。

| `ERestaurantItem` | 中文 | | `ERestaurantItem` | 中文 |
|---|---|---|---|---|
| `Egg` | 蛋 | | `Coffee` | 咖啡 |
| `Scallion` | 蔥 | | `EggFriedRice` | 蛋炒飯 |
| `Rice` | 飯 | | `BeefBrisketRice` | 牛腩飯 |
| `Meat` | 肉 | | `SauceStirFryMeat` | 醬炒肉 |
| `Sauce` | 醬 | | `Salad` | 生菜沙拉 |
| `Vegetable` | 菜 | | `DirtyBowl` | 髒碗 |
| `ChoppedScallion` | 蔥末 | | `CleaningTool` | 打掃用具 |
| `WashedVegetable` | 洗過的菜 | | `CleanBowl` | 乾淨的碗 |

### 我的類別（都在 `Source/restaurantsim01/Systems/`）

| 類別 | 是什麼 | 誰會用到 |
|---|---|---|
| `ACustomer` | 客人。實作 `IRestaurantInteractable`（光線指著按扳機就把手上的東西給他）和 `IRestaurantGazeTarget`（凝視展開點單） | 全部 |
| `ACustomerSpawner` | 放在場景裡：生客人、排隊、座位。放了它就會自動開始一關 | alex（主地圖） |
| `AServingSpot` | 桌上的上菜點（Spawner 自動生成）。`PlaceItem(Item)` = 把東西放到桌上給客人；`ItemMeshes`、`BowlMesh` 設定桌上的模型 | neil、rayyo |
| `AItemStorageSlot` | 食材放置區的一格：放上／拿取，一格 1 個。`GetStoredItem`、`SetStoredItem`、`OnStoredItemChanged` | alex（主地圖放 8 個） |
| `UBloodStainPenaltyComponent` | 血漬沒清扣分的計時器（客人被打倒時自動掛在血漬上） | — |
| `URestaurantLevelSubsystem` | 一關 5 分鐘倒數、服務滿 9 位過關、過關／失敗、結算統計 | kuoyc |
| `UOrderSubsystem` | 點餐單 | 做點餐架的人 |
| `UItemNameLibrary` | 物品中文名稱 | kuoyc |
| `UOrderBubbleWidget` | 頭上氣泡的父類別（`WBP_OrderBubble` 繼承它） | — |

**評分**不在我這裡，在 alex 的 `ARestaurantGameMode`（+5／-25、`OnRatingChanged`、`OnGameOver`）。我的客人只是去呼叫它。

### neil（場景互動）
- 把食物交給客人：**不用寫**。客人和桌上的上菜點都實作了 `IRestaurantInteractable`，玩家光線指客人或桌面按扳機就好。
- 之後做「抓起實體食物放到桌上」：食物在桌上放開時，找到下面的 `AServingSpot`，呼叫 `PlaceItem(這個食物的 ERestaurantItem)`。
  回傳 true → 把實體食物 Destroy（桌上會自己顯示那道菜）；false → 不要吸附。需要 alex 在 Core 加共用的物品標籤，才知道實體食物是什麼。
- 髒碗：**刪掉了**（#31），客人吃完不留碗。
- 血漬：`BP_Customer` 的 `BloodStainClass` 選你的血漬藍圖，客人被打死就會生成。
  番茄醬清乾淨時 `OnCleaned` 會停止 2 分鐘沒清的扣分計時，Spawner 也會讓排隊的人坐到清好的凳子上（#44）。
- 給客人的東西不能是 `None`、`DirtyBowl`、`CleanBowl`、`CleaningTool`（這些客人不收）。
- 砸食材（#63）：扣血用客人的 `TakeDamage`，扣耐心呼叫 `ScalePatience(Factor)`（UFUNCTION，名字和參數不會改）。

### rayyo（美術）
- `SK_Customer` 的 `head` 骨頭帶 **100 倍縮放**（匯出單位設定）。掛在骨頭上的東西（餐具、帽子、特效）會被放大 100 倍，要用絕對縮放或除掉骨頭縮放。我的 `HeadHitBox` 已經處理好了。
- 新的客人模型要共用 `SK_Customer_Skeleton`，加進 `ACustomer` 的 `BodyMeshes` 就會隨機出現。

### kuoyc（UI）
- 評分條：綁 `ARestaurantGameMode` 的 `OnRatingChanged(NewRating, Delta)`。
- 倒數計時：`URestaurantLevelSubsystem` 的 `GetRemainingTime()`（秒）。
- 結算畫面：綁 `URestaurantLevelSubsystem` 的 `OnLevelEnded(Result)`，`Result` 是 `Cleared`（過關）或 `Failed`（失敗）。
  - **時間到不會馬上結算**：先進入打烊（`OnClosingStarted`，狀態 `Closing`，`GetRemainingTime()` 是 0），
    座位上的客人服務完、最後一位離開才發 `OnLevelEnded(Cleared)`。想顯示「打烊了，服務完最後的客人」可以綁 `OnClosingStarted`。
  - 失敗（評分扣到 0）馬上發 `OnLevelEnded(Failed)`，客人在背景生氣離開。
  - 服務完成第 9 位（`ClearServedCount`）馬上發 `OnLevelEnded(Cleared)`，`WasClearedByServedCount()` 是 true（#36）。
  - 客人離開原因多了 `Closed`（打烊被請走／失敗時生氣離開），不扣分、不算統計。
  - 統計（#13）：`GetServedCount()`（服務完成）、`GetRanOutCount()`（紅燈離開）、`GetWrongItemCount()`（給錯）、
    `GetKilledCount()`（打倒）、`GetUncleanedStainCount()`（放太久沒清的血漬）、`GetElapsedTime()`（存活秒數，暫停不算）。關卡結束後數字停住，開始新的一關歸零。
- 客人狀態：`IsMoving()`（走路中）、`IsSeated()`（坐著）、`IsEating()`（吃飯中）、`IsDead()`（被打倒）。動畫藍圖也用這些。
- 完整點單（#9，PLAN 5.4）：綁客人的 `OnOrderExpanded(Customer, bExpanded)`，true 顯示、false 收起（視線移開、開始吃、離開都會收起）。
  - 內容：`GetOrderText()`（「蛋炒飯 + 咖啡」）、`WantsCoffee()`、`IsDishDelivered()`、`IsCoffeeDelivered()`、`GetTableNumber()`
  - 剩下的耐心：`GetRemainingPatience()`（再幾秒變紅燈離開）、`GetPatienceRatio()`（0～1，耐心條用）、`GetMoodTimeRemaining()`（目前燈號還剩幾秒）。都是 BlueprintPure，每幀讀就好。
  - 想知道現在是不是展開的：`IsOrderExpanded()`。凝視提示文字是「查看點單」。
  - 客人現在能不能上菜：`IsWaitingForFood()`。
- 客人血條：綁 `ACustomer` 的 `OnHealthChanged`（第一次被打才顯示）；心情顏色綁 `OnMoodChanged`。
- 點餐架／點餐單：`UOrderSubsystem` 的 `OnOrderAdded`、`OnOrderRemoved`，文字用 `GetOrderText(Order)`。

### 測試指令（遊戲中按 `~`）

| 指令 | 作用 |
|---|---|
| `restaurant.Serve 1` | 1 號桌上對的菜和咖啡 |
| `restaurant.Serve 1 dish`／`coffee` | 只給菜／只給咖啡 |
| `restaurant.WrongItem 1` | 1 號桌給錯的菜 |
| `restaurant.LevelTime 30` | 這一關剩下的時間改成 30 秒 |
| `restaurant.Orders` | 列出所有點餐單 |
| `restaurant.Status` | 分數、時間、排隊、結算統計、每桌狀態 |
| `restaurant.GiveMe EggFriedRice` | 把一個物品放進玩家物品欄（名稱用上面表格的英文代號），用來測試光線給東西 |
| `restaurant.Debug 0` | 關掉畫面左上角的測試訊息 |

### 自動測試（`Systems/CustomerSystemTests.cpp`）
UE 裡 **Tools → Session Frontend → Automation**，搜尋 `Restaurant.Ian`，勾起來按 **Start Tests**，幾秒跑完。
22 項：點餐延遲、男女隨機、給對 +5、給錯 -25、咖啡要給齊、綠黃紅耐心、砸食材扣耐心、不收非食物、打倒、拳頭打頭、起身再走、血漬沒清扣分、排隊上限、來客越來越快、第一位延遲、吃完座位空出來、凳子有番茄醬要清完才能坐、服務滿 9 位過關、打烊過關、扣到 0 失敗、食材放置區放上／拿取、放置格的菜加碗。
改了客人、Spawner、關卡的程式之後跑一次，確認規則沒壞。

## 更新日期
2026-12-20
