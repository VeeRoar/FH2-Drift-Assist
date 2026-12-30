# FH2 Drift Assist & Drift Suspension Kits v0.10.0

**Street preset** adds a little more countersteer as the car rotates into a big slide, even near full stick. It backs off as you straighten or actively switch sides. It's inspired by the feel of CarX Street and tuned for FH2.

### Try it

1. Open **Mods → FH2 Drift Assist**. Leave **Drift assist** on and **Countersteer strength** above zero.
2. Turn **Street preset** on. To keep FH2 steering during ordinary corners and bring in the assist as the rear slides, also turn **Native grip steering** on.
3. Compare the same corner with **Street preset** on and off. Switching it off restores the v0.9.0 response without resetting your sliders.

**Defaults** — Drift assist on, Street preset off, Native grip steering off. These switches are independent. The front-wheel traction feedback for AWD and FWD remains active. Street eases back when that correction is working. It doesn't change the differential, torque split or suspension. Both drift kits, cockpit animation setup and the 360° chase camera are included.

**Update** — Close FH2 and Azimuth. Extract the full Windows x64 ZIP to a fresh folder and run `Install.exe`. Pick the same Azimuth and FH2 Mount folders. Existing settings are kept. An absent `StreetPreset` key means off. To configure manually, set `StreetPreset=1` under `[DriftAssist]` in `fh2-mods/FH2DriftAssist.ini` while the game is closed.

[Installation guide and required tools](https://github.com/VeeRoar/FH2-Drift-Assist/blob/v0.10.0/README.md) · [繁體中文說明](https://github.com/VeeRoar/FH2-Drift-Assist/blob/v0.10.0/README.zh-Hant.md)

## 繁體中文

**街道操控預設（Street）** 的靈感來自 CarX Street，並依 FH2 的操控特性調整。大角度漂移時，車身旋轉加快，輔助會略微加強反打，搖桿接近推到底時仍能幫忙接住車尾。車身回正或主動換邊時，額外反打會減弱。

1. 開啟 **Mods → FH2 Drift Assist**，保持「漂移輔助」開啟，並將「自動反打強度」設為高於 0%。
2. 開啟「街道操控預設（Street）」。若想在一般過彎時沿用 FH2 轉向，車尾開始側滑時才接入輔助，請同時開啟「原生抓地轉向」。
3. 可以在同一個彎道比較兩種手感。關閉 Street 即回到 v0.9.0 的反應，保留原有滑桿設定。

**預設值**　漂移輔助開啟，Street 與原生抓地轉向各自預設關閉。四驅與前驅車保留前輪牽引修正，這項修正生效時 Street 會減少額外反打。Street 不更動差速器、扭力分配或懸吊。安裝包仍包含兩套漂移懸吊、座艙動畫安裝工具與 360° 追車鏡頭。

**升級**　退出 FH2 與 Azimuth，將完整 ZIP 解壓縮至新資料夾，執行 `Install.exe`，選擇原本的 Azimuth 與 FH2 Mount。既有設定會保留。若無 `StreetPreset` 設定，預設為關閉。也可在退出遊戲後於 `fh2-mods/FH2DriftAssist.ini` 的 `[DriftAssist]` 區段設定 `StreetPreset=1`。
