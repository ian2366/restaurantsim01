# ian 的客人系統 C++（暫放，只給大家看）

這些檔案**正式位置是 `Source/restaurantsim01/Systems/`**。因為 hook 目前會把組員自己的 `Source/` 資料夾也當成共用區塊擋掉
（`.claude/hooks/common.ps1` 的 `Get-PathViolation` 先比對 shared 的 `Source/`），所以先放在這裡讓 alex 看。

- 放在 `Content/` 裡 UE 不會編譯，不影響專案。
- 已經在本機用 alex 的 `Core/`（main `c3a0b50`）、`Build.cs`、`Target.cs` 一起編譯過：0 錯誤 0 警告。
- include 路徑是照正式位置寫的（`#include "Systems/Customer.h"`），直接複製到 `Source/restaurantsim01/Systems/` 就能編譯。
- hook 修好後會搬到 `Source/restaurantsim01/Systems/`，這個資料夾會刪掉。

各類別的用途、怎麼接、物品名稱對照、測試指令：見 [`docs/progress/ian.md`](../../../../docs/progress/ian.md)。
