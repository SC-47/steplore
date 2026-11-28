# Steplore

[English](README.md) | 正體中文

**一步一步，看懂演算法。**

![Steplore 一步一步執行快速排序](share/screenshot.zh-TW.png)

Steplore 用十六個數字執行演算法，並顯示每一步：長條是串列，反白的那一行是剛執行的程式碼，下面那句話說明它做了什麼。可以照自己的步調前進、後退，也可以讓它自動播放。

內容包含氣泡排序、選擇排序、插入排序、合併排序、快速排序和二分搜尋。每種排序用的是同一組數字，所以比較次數和寫入次數可以互相對照。每種演算法都會顯示最好、平均、最壞時間，以及需要的額外空間。

程式碼可以用 C#、Python、TypeScript、JavaScript 或 Rust 顯示，各自照該語言的慣例寫成。切換語言時執行進度不變，所以同一步可以對照不同語言來讀，選過的語言也會記住。

Steplore 會即時跟著 Omarchy 的主題和語言切換，內建英文和正體中文。

## 自己寫

在「自己寫」選一道題，再用和「看範例」相同的頁籤選 C#、Python、TypeScript、JavaScript 或 Rust。每道題會為各語言保存各自的草稿。按「執行」可用畫面上的輸入和額外測資驗證結果。按「播放」可回放排序的陣列寫入，或查看二分搜尋讀過的索引。需要提示時，按「顯示範例」會開啟目前語言的範例。

| 語言 | 執行所需工具 |
| --- | --- |
| C# | .NET SDK 8 或更新版本 |
| Python | Python 3.9 或更新版本 |
| TypeScript | Node.js 和 TypeScript 編譯器（`tsc`） |
| JavaScript | Node.js |
| Rust | `rustc` |

程式會以你的帳號權限在本機執行。C# 用 `TracedArray` 記錄索引和切片的寫入，並可用 `a.CopyFrom(buffer)` 把暫存陣列寫回去。Rust 也使用 `TracedArray`，以 `a.slice(range)` 取得可記錄寫入的切片。二分搜尋傳回從 0 開始的索引，找不到時傳回 `-1`，Rust 則傳回 `None`。

## 快捷鍵

「看範例」和「自己寫」共用播放快捷鍵。編輯程式碼或測資時，方向鍵和空白鍵可正常輸入。按 `Esc` 回到播放區即可步進或播放。

| 按鍵 | 功能 |
| --- | --- |
| `Space` | 播放或暫停 |
| `→` 或 `L` | 前進一步 |
| `←` 或 `H` | 後退一步 |
| `Home` / `End` | 跳到開頭或結尾 |
| `1` 到 `6` | 選擇演算法 |
| `T` / `Shift+T` | 下一種或上一種程式語言 |
| `R` | 換一組新數字或測資 |
| `+` / `-` | 加快或放慢 |
| `F1` 或 `?` | 顯示或隱藏快捷鍵 |
| `F2` | 在「看範例」與「自己寫」之間切換 |
| `F3` | 顯示範例或回到自己的程式 |
| `F6` / `Shift+F6` | 在播放區、程式碼與測資之間切換 |
| `Esc` | 將焦點移回播放區 |
| `Ctrl+Enter` | 執行或停止目前的執行 |
| `Q` | 離開 |

## 編譯

```bash
bin/build                                 # 編譯出 build/steplore
bin/test                                  # 編譯後在背景執行測試
cmake --install build --prefix ~/.local   # 把 Steplore 加進 app launcher
```

需要 `cmake`、C++ 編譯器和 Qt 6（`qt6-base`、`qt6-declarative`、`qt6-svg`、`qt6-wayland`），這些 Omarchy 都已內建。

## 授權

MIT。主題、翻譯器和建置骨架來自 Omarchy 自家的 app。
