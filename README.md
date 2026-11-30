# 隔空簡報翻頁器（AirSlide）

用 Ameba AMB82-MINI 與一顆 HC-SR04 超音波模組做的非接觸式簡報翻頁器。超音波平放在桌上朝上，手在上方往下壓就翻到下一頁，往上抬就回到上一頁；上台報告時不用拿遙控器，也不用碰電腦。

物聯網概論與應用｜超音波模組創意發想作業

## 材料

| 項目 | 數量 | 說明 |
|---|---|---|
| Ameba AMB82-MINI | 1 | 主控板，USB 接電腦（供電＋傳送手勢） |
| HC-SR04 超音波模組 | 1 | 以 3.3 V 供電 |
| 麵包板、杜邦線 | 若干 | |
| 電腦 | 1 | 執行翻頁程式，開啟 PowerPoint 或 PDF |

## 接線

| HC-SR04 | AMB82-MINI |
|---|---|
| VCC | VDD33（3.3 V） |
| GND | GND |
| Trig | D1 |
| Echo | D2 |

模組以 3.3 V 供電時，Echo 輸出也是 3.3 V，可以直接接 AMB82 的 GPIO，不需要分壓電阻。若改用 5 V 供電，Echo 會輸出 5 V，必須先分壓（例如 1 kΩ＋2 kΩ）才能接 D2。

## 使用方式

1. 開發環境：Arduino IDE 2，板子套件 Realtek AmebaPro2 4.1.1-build20260915，開發板選 `Ameba_AMB82-MINI`。不需要額外函式庫
2. 燒錄 `air_slide/air_slide.ino`：按住 UART_DOWNLOAD → 按一下 RESET → 放開，上傳完成後再按一次 RESET
3. 超音波平放在桌上，兩個圓形換能器朝上，正上方不要有東西
4. 電腦執行翻頁程式（先關掉 Arduino IDE 的 Serial Monitor，序列埠一次只能給一個程式用）：
   ```
   powershell -ExecutionPolicy Bypass -File scripts\slide_control.ps1 -Port COM9
   ```
   COM 編號以裝置管理員中的 `USB-SERIAL CH340` 為準
5. 點一下 PowerPoint 或 PDF 的視窗，讓它在最前面，開始簡報

| 手勢 | 動作 | LED |
|---|---|---|
| 手從側邊伸到上方約 30 cm，往下壓 8 cm 以上 | 下一頁（→ 鍵） | 綠燈快閃 |
| 手從側邊伸到上方約 15 cm，往上抬 8 cm 以上 | 上一頁（← 鍵） | 藍燈快閃 |
| 手在上方、還沒動作 | — | 綠燈恆亮（表示有偵測到） |

手要從側邊水平伸進來；從正上方直接往下放，這個動作本身就會被當成「往下壓」。翻頁後手要先移出模組上方，才能做下一個手勢。

## 判斷規則（`air_slide.ino` 開頭的常數）

| 常數 | 值 | 意義 |
|---|---|---|
| `HAND_CM` | 40 | 小於 40 cm 視為手在上方 |
| `MOVE_CM` | 8 | 以手進入時的距離為起點，往下或往上移動超過 8 cm 就觸發 |
| `GIVE_UP_MS` | 3000 | 手在範圍內 3 秒都沒移動夠 → 忽略 |
| `COOLDOWN_MS` | 500 | 手離開後冷卻，避免一次手勢翻兩頁 |
| `SAMPLES` | 3 | 每筆量 3 次取最近值，快速移動也抓得到 |

舊版（v1：揮過＝下一頁、停留 1.5 秒＝上一頁）保存在 `archive/air_slide_v1_swipe_hold.ino.txt`。

## 測試

測試時加 `-NoKeys` 只記錄不翻頁，紀錄存在 `test-data/`：

```
powershell -ExecutionPolicy Bypass -File scripts\slide_control.ps1 -Port COM9 -Label T1 -NoKeys -Seconds 30
```

| 測試 | v1（揮過／停留） | v2（上下方向，最終版） |
|---|---|---|
| T1 下一頁 10 次 | 初版 7/10 → 改進後 10/10 | 7/10（3 次未觸發，0 次翻錯） |
| T2 上一頁 10 次 | 8/10（2 次翻錯成下一頁） | 10/10 |
| T3 旁邊打字、拿東西 30 秒 | 誤觸 0 次 | 誤觸 0 次 |

v2 的失敗只會「沒反應」，不會翻錯頁，因此選為最終版本。原始紀錄在 `test-data/`，以 `v1_`、`v2_` 區分。

## AI 使用

使用 Claude 協助撰寫程式、翻頁腳本與文件初稿。程式經過編譯並燒錄到開發板實測，測試數據為實際紀錄。
