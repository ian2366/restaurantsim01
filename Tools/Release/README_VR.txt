restaurantsim01 測試版：在測試電腦上執行
==========================================

【只要做這些】
1. 把整個資料夾複製到測試電腦，放在路徑沒有中文的地方（例如 D:\restaurantsim01\）。
2. 打開 SteamVR，確認頭盔和兩支手把都有連上（綠色）。
   - Vive / Vive Pro / Cosmos：直接接電腦。
   - Vive Focus 3：先開串流軟體（VIVE Streaming / VIVE Business Streaming）連上電腦，再開 SteamVR。
3. 雙擊 StartVR_SteamVR.bat 開遊戲（不要直接開 restaurantsim01.exe）。
   它會自動找到 SteamVR，讓遊戲用 SteamVR 的 OpenXR，不會改到電腦的設定。

不用安裝 Unreal、Visual Studio 或其他套件：VC++ 執行檔已經放在遊戲資料夾裡。

【測試電腦需要】
- Windows 10 / 11 64 位元
- 支援 DirectX 12 的顯示卡（能跑 VR 的電腦都可以）
- Steam + SteamVR（VR 頭盔本來就需要）

【按鍵】（所有手把位置都一樣）
- 右扳機：互動（光線指著東西按）
- 右握把／左握把：物品欄下一格／上一格
- 左 Menu：暫停
- 右 B（初代 Vive 是右 Menu）：看配方
- 右蘑菇頭往前推→放開：瞬移（初代 Vive：按住右觸控板→放開）
- 左蘑菇頭往左／右推：轉向 45 度（初代 Vive：按左觸控板左／右）
- 凝視（看著按鈕 1 秒）一樣可以用

【如果出問題】
- 跳出「缺少 VCRUNTIME140.dll／MSVCP140.dll」：
  執行 Engine\Extras\Redist\en-us\vc_redist.x64.exe 安裝後再開。
- 手把沒反應：關掉遊戲，確認 SteamVR 裡手把是綠色的，再用 StartVR_SteamVR.bat 開一次。
- 不管什麼問題，都請把這個檔案帶回來（遊戲關掉後）：
    restaurantsim01\Saved\Logs\restaurantsim01.log
  裡面這幾行可以看出用了哪個執行環境、哪種手把：
    RestaurantXRControllers: Focus 3 controller ..., Cosmos controller ...
    RestaurantPlayerInput: XR system ..., runtime ...
    RestaurantPlayerInput: left controller profile ..., right controller profile ...
