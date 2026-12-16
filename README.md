# Steplore

English | [正體中文](README.zh-TW.md)

**Learn algorithms one step at a time.**

![Steplore stepping through quick sort](share/screenshot.png)

Steplore runs an algorithm on sixteen numbers and shows every step: the bars are the list, the highlighted line is the code that just ran, and the sentence underneath says what it did. Step forwards and backwards at your own pace, or let it play.

It covers bubble sort, selection sort, insertion sort, merge sort, quick sort, and binary search. Every sort gets the same numbers, so their comparison and write counts can be compared. Each one shows its best, average, and worst time and the extra space it needs.

The tree traversal demos share a binary search tree. Morris traversal uses temporary threads to visit it in order, breadth-first search uses a queue to visit it level by level, and depth-first search uses a stack to visit it in preorder. Press **R** or click **Shuffle** to try a different tree shape.

The code is shown in Python, C#, TypeScript, JavaScript, or Rust, each written to its own conventions. Python is the default. Switching language keeps the run where it is, so the same step can be read in each, and the choice is remembered.

Steplore follows the Omarchy theme and language live. It ships in English and Traditional Chinese.

## Write code

Open an algorithm from its category, select **Write code**, and pick Python, C#, TypeScript, JavaScript, or Rust using the same language tabs as **View examples**. Each exercise keeps a separate draft per language. **Run** checks the input on screen and additional test cases. **Play** replays array writes for sorting or array reads for binary search. **Show example** opens the reference for the selected language.

| Language | Required tools |
| --- | --- |
| Python | Python 3.9 or later |
| C# | .NET SDK 8 or later |
| TypeScript | Node.js and the TypeScript compiler (`tsc`) |
| JavaScript | Node.js |
| Rust | `rustc` |

Steplore runs your code locally with your user permissions. C# uses `TracedArray` for recorded index and slice writes and provides `a.CopyFrom(buffer)` to copy a temporary array into the input. Rust also uses `TracedArray`. Call `a.slice(range)` for a tracked mutable slice. Binary search returns a zero-based index, or `-1` if the target is missing. Rust uses `None` for a missing target.

## Shortcuts

**View examples** and **Write code** share the playback keys. Press `Esc` in a practice text field to focus playback. For two-key commands, press the second key within about one second.

| Key | Home | Category page | Demo |
| --- | --- | --- | --- | --- |
| `l` / `Enter` | Open the focused category | Open the focused algorithm | `l` steps forward |
| `h` / `Esc` | | Return home | `h` steps back. `Esc` returns to the category page. |
| `j` / `k` | Focus next / previous card | Focus next / previous row | Next / previous algorithm in the category |
| Arrow keys | Move focus between cards | Move focus between rows | `→` / `←` step forward / back |
| `gg` / `G` | Focus first / last card | Focus first / last row | First / last step |
| `1` to `9` | Open a category by position | Open an algorithm by position in the category | Choose an algorithm by position in the category |

`?` or `F1` shows the shortcuts for the current screen. `ZZ` or `q` quits.

| Additional demo keys | Action |
| --- | --- |
| `0` or `Home` / `$` or `End` | First / last step |
| `Ctrl+D` / `Ctrl+U` | Jump five steps forward / back |
| `Space` | Play or pause |
| `t` / `T` | Next / previous programming language |
| `r` | Shuffle or generate new input |
| `+` or `=` / `-` | Faster / slower |
| `F2` | Switch between View examples and Write code |
| `F3` | Show the example or return to your code |
| `Ctrl+W w`, `Ctrl+W l`, or `F6` | Focus the next practice area |
| `Ctrl+W h`, `Ctrl+W p`, or `Shift+F6` | Focus the previous practice area |
| `Ctrl+W Ctrl+W` | Focus the next practice area, including from a text field |
| `i` or `a` | Focus your code editor from outside a text field |
| `Ctrl+Enter` | Run or stop the current run |

## Building

```bash
bin/build                                 # builds build/steplore
bin/test                                  # builds, then runs the tests offscreen
cmake --install build --prefix ~/.local   # adds Steplore to the app launcher
```

It needs `cmake`, a C++ compiler, and Qt 6 (`qt6-base`, `qt6-declarative`, `qt6-svg`, `qt6-wayland`), all part of Omarchy.

## License

MIT. The theme, translator, and build scaffolding come from Omarchy's own apps.
