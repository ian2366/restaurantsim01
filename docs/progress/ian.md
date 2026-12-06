# ian 的進度

**負責項目：** 遊戲系統：客人、排隊、點餐、點餐單、關卡計時（`Content/Systems/`、`Source/restaurantsim01/Systems/`）

## 本週完成
- [x] 客人系統 C++（在本機練習專案寫好並測完，已改成用 alex 的 `Core/`，編譯通過）
  - 客人：到店 → 排隊 → 入座 → 等 3 秒點餐 → 綠 → 黃 → 紅（紅燈離開 -25）
  - 排隊：最多 5 人，排隊時耐心也在算；排滿了新客人不來（不扣分）
  - 點餐：從 4 道菜隨機選一道，隨機要不要咖啡；頭上氣泡顯示「蛋炒飯 + 咖啡」
  - 收餐：對 → 收下；點咖啡的要兩樣都給才離開（+5）；給錯 → -25、客人離開
  - 髒碗：吃完留在桌上，拿走前那個座位不能坐
  - 被打：一拳 25，100 血，打死留血漬、不扣分
  - 點餐單：`OrderSubsystem` 記錄所有單，文字「2 號桌：蛋炒飯 + 咖啡」
  - 關卡：一關 10 分鐘；時間到過關、評分扣到 0 失敗
  - 測試用主控台指令 `restaurant.*`（見下面）

## 進行中
- [ ] 把 C++ 放進 `Source/restaurantsim01/Systems/`（**卡住**：見下面「需要協助」第 1 點）
- [ ] 在正式專案建 `BP_Customer`、`WBP_OrderBubble`，在 `Content/Developers/ian/Maps/L_Ian_Test` 測試

## 遇到的問題 / 需要協助

**給 alex：**
1. **hook 擋住 `Source/restaurantsim01/Systems/`**：`.claude/hooks/common.ps1` 的 `Get-PathViolation` 先檢查 `shared`，
   `Source/` 在 shared 裡，所以組員自己的 `Source/` 資料夾也被當成共用區塊擋掉（Claude 的 Edit/Write 和 git commit 都會擋）。
   建議在 `Get-PathViolation` 最前面加：自己 `paths` 有符合就放行。
   ```powershell
   foreach ($rule in $ctx.Me.paths) { if (Test-RuleMatch $rel $rule) { return $null } }
   ```
2. `ERestaurantItem` 加 **`CleanBowl`（乾淨的碗）**，水槽 `GetWashedResult` 加「髒碗 → 乾淨的碗」（企劃：髒碗洗了變乾淨的碗）。
3. 企劃決定評分**上限 100**：`BP_RestaurantGameMode` 的 `MaxRating` 請設 100（現在是 0 = 沒上限）。

**還要問 achen：**
- 組裝區做菜一定要乾淨的碗嗎？碗的數量 = 座位數 × 2
- 血漬沒清有沒有懲罰？
- 只給菜沒給咖啡（或反過來），確定是「繼續等」不是「給錯」嗎？
- 給錯食物時，東西要被客人拿走，還是留在玩家手上？（目前：留在手上）

---

## 給其他組員：怎麼接我的系統

### 物品名稱（不要搞混）
- **物品一律用 alex 的 `ERestaurantItem`**（`Core/RestaurantTypes.h`）。我沒有另外定義物品。
  - 我之前在 `Content/Systems/Data/` 做的藍圖版 `E_Item`、`S_Recipe`、`DT_Recipes` **已經作廢**（沒有上傳，也不要用）。
- **配方一律用 alex 的 `URestaurantRecipeLibrary`**（`FindDish`、`CanPlaceInAssembly`、`GetChoppedResult`、`GetWashedResult`）。
- **畫面上要顯示中文名稱，用 `UItemNameLibrary::GetItemDisplayName(Item)`**（藍圖搜尋「Get Item Display Name」）。
  因為 `UMETA(DisplayName)` 只有編輯器裡有，打包到 PICO 後會變成英文代號。

| `ERestaurantItem` | 中文 | | `ERestaurantItem` | 中文 |
|---|---|---|---|---|
| `Egg` | 蛋 | | `Coffee` | 咖啡 |
| `Scallion` | 蔥 | | `EggFriedRice` | 蛋炒飯 |
| `Rice` | 飯 | | `BeefBrisketRice` | 牛腩飯 |
| `Meat` | 肉 | | `SauceStirFryMeat` | 醬炒肉 |
| `Sauce` | 醬 | | `Salad` | 生菜沙拉 |
| `Vegetable` | 菜 | | `DirtyBowl` | 髒碗 |
| `ChoppedScallion` | 蔥末 | | `CleaningTool` | 打掃用具 |
| `WashedVegetable` | 洗過的菜 | | | |

### 我的類別（都在 `Source/restaurantsim01/Systems/`）

| 類別 | 是什麼 | 誰會用到 |
|---|---|---|
| `ACustomer` | 客人。實作 `IRestaurantInteractable`：光線指著按扳機就把手上的東西給他 | 全部 |
| `ACustomerSpawner` | 放在場景裡：生客人、排隊、座位、髒碗。放了它就會自動開始一關 | alex（主地圖） |
| `ADirtyBowl` | 桌上的髒碗。空手按扳機 → 物品欄拿到 `DirtyBowl`、座位空出來 | neil |
| `URestaurantLevelSubsystem` | 一關 10 分鐘倒數、過關／失敗 | kuoyc |
| `UOrderSubsystem` | 點餐單 | 做點餐架的人 |
| `UItemNameLibrary` | 物品中文名稱 | kuoyc |
| `UOrderBubbleWidget` | 頭上氣泡的父類別（`WBP_OrderBubble` 繼承它） | — |

**評分**不在我這裡，在 alex 的 `ARestaurantGameMode`（+5／-25、`OnRatingChanged`、`OnGameOver`）。我的客人只是去呼叫它。

### neil（場景互動）
- 把食物交給客人：**不用寫**。客人已經實作 `IRestaurantInteractable`，玩家光線指客人按扳機就好。
- 髒碗：預設的 `ADirtyBowl` 可以直接拿。想換成你的碗：`CustomerSpawner` 的 `DirtyBowlClass` 選你的藍圖，
  拿起時 `Destroy` 它，或呼叫 `CustomerSpawner->NotifyDirtyBowlRemoved(Bowl)`。
- 水槽洗髒碗：等 alex 加 `CleanBowl`。
- 血漬：`BP_Customer` 的 `BloodStainClass` 選你的血漬藍圖，客人被打死就會生成。
- 給客人的東西不能是 `None`、`DirtyBowl`、`CleaningTool`（這三個客人不收）。

### kuoyc（UI）
- 評分條：綁 `ARestaurantGameMode` 的 `OnRatingChanged(NewRating, Delta)`。
- 倒數計時：`URestaurantLevelSubsystem` 的 `GetRemainingTime()`（秒）。
- 結算畫面：綁 `URestaurantLevelSubsystem` 的 `OnLevelEnded(Result)`，`Result` 是 `Cleared`（過關）或 `Failed`（失敗）。
- 客人血條：綁 `ACustomer` 的 `OnHealthChanged`（第一次被打才顯示）；心情顏色綁 `OnMoodChanged`。
- 點餐架／點餐單：`UOrderSubsystem` 的 `OnOrderAdded`、`OnOrderRemoved`，文字用 `GetOrderText(Order)`。

### 測試指令（遊戲中按 `~`）

| 指令 | 作用 |
|---|---|
| `restaurant.Serve 1` | 1 號桌上對的菜和咖啡 |
| `restaurant.Serve 1 dish`／`coffee` | 只給菜／只給咖啡 |
| `restaurant.WrongItem 1` | 1 號桌給錯的菜 |
| `restaurant.RemoveBowl 1` | 拿走 1 號桌的髒碗 |
| `restaurant.LevelTime 30` | 這一關剩下的時間改成 30 秒 |
| `restaurant.Orders` | 列出所有點餐單 |
| `restaurant.Status` | 分數、時間、排隊、每桌狀態 |
| `restaurant.Debug 0` | 關掉畫面左上角的測試訊息 |

## 更新日期
2026-12-07
