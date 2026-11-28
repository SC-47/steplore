# Steplore

English | [正體中文](README.zh-TW.md)

**Learn algorithms one step at a time.**

![Steplore stepping through quick sort](share/screenshot.png)

Steplore runs an algorithm on sixteen numbers and shows every step: the bars are the list, the highlighted line is the code that just ran, and the sentence underneath says what it did. Step forwards and backwards at your own pace, or let it play.

It covers bubble sort, selection sort, insertion sort, merge sort, quick sort, and binary search. Every sort gets the same numbers, so their comparison and write counts can be compared. Each one shows its best, average, and worst time and the extra space it needs.

The code is shown in C#, Python, TypeScript, JavaScript, or Rust, each written to its own conventions. Switching language keeps the run where it is, so the same step can be read in each, and the choice is remembered.

Steplore follows the Omarchy theme and language live. It ships in English and Traditional Chinese.

## Write code

Select **Write code**, choose an exercise, and pick C#, Python, TypeScript, JavaScript, or Rust using the same language tabs as **View examples**. Each exercise keeps a separate draft per language. **Run** checks the input on screen and additional test cases. **Play** replays array writes for sorting or array reads for binary search. **Show example** opens the reference for the selected language.

| Language | Required tools |
| --- | --- |
| C# | .NET SDK 8 or later |
| Python | Python 3.9 or later |
| TypeScript | Node.js and the TypeScript compiler (`tsc`) |
| JavaScript | Node.js |
| Rust | `rustc` |

Steplore runs your code locally with your user permissions. C# uses `TracedArray` for recorded index and slice writes and provides `a.CopyFrom(buffer)` to copy a temporary array into the input. Rust also uses `TracedArray`. Call `a.slice(range)` for a tracked mutable slice. Binary search returns a zero-based index, or `-1` if the target is missing. Rust uses `None` for a missing target.

## Shortcuts

**View examples** and **Write code** share the same playback keys. When editing code or input, press `Esc` to return to playback.

| Key | Action |
| --- | --- |
| `Space` | Play or pause |
| `→` or `L` | One step forward |
| `←` or `H` | One step back |
| `Home` / `End` | Jump to the start or the end |
| `1` to `6` | Choose an algorithm |
| `T` / `Shift+T` | Next or previous programming language |
| `R` | Shuffle or generate new input |
| `+` / `-` | Faster or slower |
| `F1` or `?` | Show or hide the shortcuts |
| `F2` | Switch between View examples and Write code |
| `F3` | Show the example or return to your code |
| `F6` / `Shift+F6` | Cycle through playback, code and input |
| `Esc` | Focus playback |
| `Ctrl+Enter` | Run or stop the current run |
| `Q` | Quit |

## Building

```bash
bin/build                                 # builds build/steplore
bin/test                                  # builds, then runs the tests offscreen
cmake --install build --prefix ~/.local   # adds Steplore to the app launcher
```

It needs `cmake`, a C++ compiler, and Qt 6 (`qt6-base`, `qt6-declarative`, `qt6-svg`, `qt6-wayland`), all part of Omarchy.

## License

MIT. The theme, translator, and build scaffolding come from Omarchy's own apps.
