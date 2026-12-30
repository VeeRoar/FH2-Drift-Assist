# FH2 Drift Assist & Drift Suspension Kits v0.9.0

**New in v0.9.0** — AWD and FWD steering now accounts for front-wheel traction. Full-time drift assistance stays on by default.

**Native grip steering is optional and defaults to Off.** Turn it on under **Mods → FH2 Drift Assist** to let FH2 handle normal cornering. When rear slip and vehicle motion indicate a slide, countersteer blends in. It can stay with you through a quick transition, then fades out as grip returns.

- Prefer full-time assistance? Open **Mods → FH2 Drift Assist** and turn **Native grip steering** off. Keep **Drift assist** on and **Countersteer strength** above zero. Turn the main assist off to drive with just the suspension upgrades.
- When the front wheels help pull the car through a slide, the assist can ease countersteer slightly. It uses wheel force and slip feedback for AWD and FWD. With rear drive alone or insufficient data, it keeps the previous steering calculation. This feature does not change the differential or torque split.
- Both suspension kits, steering animation setup, cockpit sync and 360° chase camera support are included.

**Upgrade** — Exit FH2 and Azimuth, extract the complete Windows x64 ZIP to a new folder and run `Install.exe`. Select your existing Azimuth and FH2 Mount folders. The installer keeps your INI. Saved values of `NativeGripSteering` are preserved. If the key is missing, the plugin adds `0` at startup. Restart FH2 after switching modes for the Polestar 1 steering rates to refresh.

See the [English guide](https://github.com/VeeRoar/FH2-Drift-Assist/blob/v0.9.0/README.md) for prerequisites, animation tools and setup. Offline checks cover steering, recorded inputs, simulated axle loads, menus and installer upgrades. The front-drive adjustment still needs in-game feedback across cars and tunes.

## 繁體中文

**0.9.0 版新增四驅與前驅車的牽引修正，預設仍使用全程漂移輔助。**

「**原生抓地轉向**」預設關閉。請到 **Mods → FH2 Drift Assist** 開啟此項，正常過彎時沿用 FH2 轉向。後輪側滑與車身動態顯示車尾開始滑動時，自動反打會平順介入。快速換邊時輔助可短暫維持，恢復抓地後再交回遊戲控制。

- 想全程使用輔助，請到 **Mods → FH2 Drift Assist** 關閉「原生抓地轉向」，保持「漂移輔助」開啟並將「自動反打強度」設為高於 0%。只想用懸吊時可關閉「漂移輔助」總開關。
- 四驅及前驅車在側滑時，若前輪仍有牽引力，輔助可依輪胎受力及滑移狀態略微減少反打。只有後輪驅動或資料不足時沿用原先的計算方式。此調整不修改差速器或扭力分配。
- 仍包含兩套漂移懸吊、方向盤動畫安裝工具、座艙同步與 360° 追車鏡頭。

**升級方式**　退出 FH2 與 Azimuth，完整解壓縮至新資料夾，執行 `Install.exe` 並選擇原本的 Azimuth 與 FH2 Mount。安裝程式保留既有 INI。已儲存的 `NativeGripSteering` 數值會沿用。若沒有此設定，外掛啟動時會補上 `0`。切換後請重新啟動 FH2 以更新 Polestar 1 的轉向速率。

需要的工具、動畫來源與安裝步驟請見[繁體中文說明](https://github.com/VeeRoar/FH2-Drift-Assist/blob/v0.9.0/README.zh-Hant.md)。已離線測試轉向、輸入回放、模擬前後軸受力、選單與安裝升級。前輪牽引修正仍需不同車款與調校的實際試駕回饋。
