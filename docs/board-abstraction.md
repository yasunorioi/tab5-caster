# ボード抽象化 — Tab5 (ESP32-P4) / PaperColor C151 (ESP32-S3) 両対応

## 目的

現行ファーム（caster / client）は M5Stack **Tab5 (ESP32-P4)** 専用。これを
**M5Stack PaperColor C151 (ESP32-S3)** にも載せられるよう、ハード依存部を薄い
seam の裏に隔離する。純ロジック（RTCM/SBF/cut-fill/caster）とネットワーク層は
一切触らず、**ハード層だけを差し替え可能**にするのがゴール。

## 2機種のハード差分

| | Tab5 (現行) | PaperColor C151 (追加) |
|---|---|---|
| SoC | ESP32-**P4** | ESP32-**S3**R8 (16MB flash / 8MB PSRAM) |
| WiFi | 無線なし → C6 を **ESP-Hosted/SDIO** で従える（`esp_wifi_remote`） | **ネイティブ** `esp_wifi`（C6層まるごと不要） |
| Mosaic接続 | USB **HS-OTG ホスト** CDC-ACM（sweep+CRC latch） | **UART/RS232**（固定・sweep不要）※本プロジェクト決定 |
| 表示 | MIPI-DSI 720×1280 ILI9881C/ST7123 + LVGL 高速 | E Ink **Spectra6 400×600**・全面数秒・6色（M5GFX 駆動） |
| 入力 | 静電タッチ（ST7123/GT911） | **ボタン3個**（タッチ無し） |
| バックライト | LEDC PWM (GPIO22) | 無し（電子ペーパー） |
| USB-A 5V | PI4IOE5V6408 #2 でゲート | 該当なし（UART給電/別電源） |
| コンソール | USB-Serial-JTAG (USB-C) | USB-Serial-JTAG (USB-C) — 同じ |
| 電源 | 常時給電前提 | 1250mAh電池 + M5PM1（任意） |
| 付属センサ | — | SHT40 / RTC(RX8130CE) / microSD |

**設計上の含意**: 電子ペーパー＝静止・低消費・低リフレッシュ。**基準局(caster)の
ステータス表示に自然**。rover の cut/fill（client）はリアルタイム大数字・ライトバー
なので E Ink は原理的に不向き（数秒リフレッシュ）。よってこの抽象化は **caster を
先行ターゲット**に実装・実証し、client は同じ seam を継承しつつ UI は P4 のまま残す。

## モジュール分類

### A. 完全ポータブル（無変更）
`rtcm_sink` `rtcm_monitor` `sbf_parser` `cutfill` `fieldmap` `gnss_state`
`leveler` `ntrip_client` `upstream` `net_mdns` `web_server` `debug_console`
`logger`。`mosaic_config`（Septentrioコマンド文字列）はロジックは不変で、
**送出先だけ** seam（下記 mosaic_link）に付け替える。

### B. ボードseam（機種ごと実装）

| seam ヘッダ | 契約 | Tab5 実装 | C151 実装 |
|---|---|---|---|
| `board.h` | 電源/GPIO/I2C bus 初期化、USB-VBUSゲート、機種名 | 共有コンポーネント `tab5-board` の `board_power`（PI4IOE #1/#2, system I2C 31/32）。`board.h` が P4 で取り込む | `board_c151.c`（VBUSゲート no-op、任意で SHT40/RTC I2C） |
| `mosaic_link.h` | バイト源コールバック登録 + writer（コマンド/RTCM注入） + 状態 | `usb_cdc_source.c`+`nmea_source.c`（ファイル名は据置、sweep+latch、itfトポロジ） | `mosaic_link_uart.c`（固定UART、sweep無し、単一/複数UART） |
| `display.h`（統合） | `lv_display_t*` を返す／LVGL disp を立てる | 共有コンポーネント `tab5-board` の `display`（`esp_lvgl_port`+ILI9881C/ST7123） | `display_epaper.c`（M5GFX→LVGL flush、部分/全面リフレッシュ制御） |
| `input.h` | 入力イベント（ページ送り/決定/戻る） | `input_touch.c`（現 `touch`） | `input_buttons.c`（3ボタン） |
| `backlight.h` | duty 0..100（現状のまま） | 現 `backlight.c`（LEDC + 電源学習） | no-op（電子ペーパー） |
| `wifi_sta.h` | STA接続/状態/creds（**APは現行通り**） | 現 `wifi_sta.c` + C6 reset(GPIO15) | 同じAPI・ネイティブ init（C6 reset無し） |

`wifi_sta` の公開APIは既に機種非依存（`esp_wifi_*` は `esp_wifi_remote` が
ドロップイン互換）。seam は **init/reset と Kconfig** だけ。

## 機種選択メカニズム

- 1ターゲット＝1機種（P4=Tab5, S3=C151）なので **`CONFIG_IDF_TARGET` で分岐**。
  余分な BOARD フラグは持たない（必要になったら足す）。
- seam の `.c` は CMake の `if(CONFIG_IDF_TARGET_ESP32P4)` / `..._ESP32S3` で
  ソース選択。ヘッダ契約（`board.h` 等）は共通。`main/app_main.c` は seam の
  ヘッダしか見ず**ターゲット非依存**にする。
- `sdkconfig.defaults` を機種別に分割：
  `sdkconfig.defaults`（共通）+ `sdkconfig.defaults.esp32p4` / `.esp32s3`。
  IDF は `sdkconfig.defaults.$IDF_TARGET` を自動で重ねる。
- **置き場所**: 当面は各 repo の `main/` 内に seam を置き、既存の upstream remote
  同期で caster→client に流す（現行ワークフロー通り）。安定後に独立コンポーネント
  （git submodule / IDF registry）へ切り出す判断は後回し。

## フェーズ計画（caster 先行）

- **Phase 0 — seam 導入・挙動不変（回帰ゲート）**
  現 Tab5 コードを `board.h`/`mosaic_link.h`/`display.h`/`input.h` の裏へ移動。
  `usb_cdc_source`→`mosaic_link` の usbcdc 実装にリネーム。app_main を seam
  ヘッダのみ参照に。**P4 ビルド＆実機挙動が完全に不変**であることを確認。
- **Phase 1 — C151 が起動する**
  `sdkconfig.defaults.esp32s3`、`board_c151.c`（電源/I2C）、ネイティブ
  `wifi_sta`、S3 の USB-Serial-JTAG コンソール、E Ink の hello-world（M5GFX 塗り）。
  Mosaic はまだ繋がない。
- **Phase 2 — UART mosaic_link（機能の核）**
  `mosaic_link_uart.c`：固定UARTピン→`rtcm_sink`、provisioning/RTCM注入の
  writer、`mosaic_config` を UART 経由に。**RTCM3 が流れて caster が配信**まで。
- **Phase 3 — E Ink ステータスUI**
  低リフレッシュのステータス頁（衛星数/RTCMレート/fix/IP）。再描画ガバナ
  （N秒毎 or 変化時のみ）、6色パレット、ボタンで頁送り。
- **Phase 4 — 仕上げ**
  電池/RTC/SHT40、mDNS、cloud upstream、web admin（いずれもポータブル層なので
  ネイティブWiFi上でそのまま動く想定）。

## 未確定・要実機確認

- C151 の **UART 露出ピン**（HY2.0-4P Grove が UART か、別ヘッダか）と Mosaic-Go
  COM ポートの結線・給電。→ Phase 2 前に実機/データシートで確定。
- M5GFX を **ESP-IDF コンポーネント**として引く手順（`idf_component.yml` 登録）と
  LVGL flush バインドの実在例。
- Spectra6 の **部分リフレッシュ**可否とゴースティング挙動（頻繁更新の可否）。
