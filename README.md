# Katagami

A lightweight desktop app for translating HTML and XHTML files (like EPUB chapters) line by line while keeping the markup intact. Built with C++17 and Qt 6 Widgets.

It pulls readable text out into plain lines with numbered placeholders for inline tags, lets you paste your translation back in, and rebuilds the HTML around it.

## How it works

1. **Source HTML:** Paste your source HTML or XHTML into panel 1 and click **Extract** (`Ctrl+E`).
2. **Extracted Source:** Copy the plain text from panel 2. Inline tags show up as numbered markers, while ruby annotations and leading `U+3000` indents are kept internally.
3. **Translation:** Paste your translated lines into panel 3. If the line counts don't match, fix them in **Align View** (`Ctrl+1`), then click **Merge** (`Ctrl+M`). Missing markers are flagged and restored automatically.
4. **Final HTML:** Copy the merged markup from panel 4 back into your editor. Click **Delete All** to clear the panels before starting another file.

## Features

- **Inline tag placeholders:** Turns tags like `<span>` and `<em>` into numbered markers (`[1]...[/1]`, `[2/]`) and restores them on merge. Also recognizes fullwidth and lenticular bracket variants.
- **Ruby and indent handling:** Optionally strips `<rt>`/`<rp>` reading guides on extract, removes remaining `<ruby>` tags in the final output, and preserves leading fullwidth spaces (`U+3000`).
- **Align View (`Ctrl+1`):** Table view for fixing mismatched lines. Jump between flagged rows, insert blank lines, delete extra lines, copy a source line over, or undo changes.
- **Split View (`Ctrl+2`):** Side-by-side window for panels 2 and 3 with live line counts.
- **Selective Replace (`Ctrl+3`):** Replaces lines in a base text containing a given marker with the matching line numbers from a reference text.
- **Appearance and editor options (`Ctrl+S`):** Follow System, Light (native OS style), or Dark (Fusion), custom editor font and size, word wrap, active-line sync (`Ctrl+L`), and a collapsible Find bar (`Ctrl+F`) inside each panel.

## Screenshots

<img width="1282" height="711" alt="image" src="https://github.com/user-attachments/assets/bc7abff5-8873-4099-8be4-1319ea892d7b" />

## Keyboard shortcuts

| Shortcut | Action |
| --- | --- |
| `Ctrl+S` | Open Settings |
| `Ctrl+Q` | Exit |
| `Ctrl+E` | Extract text from Source HTML |
| `Ctrl+M` | Merge translation into Final HTML |
| `Ctrl+L` | Toggle active-line sync across all four panels |
| `Ctrl+F` | Find in active panel |
| `Ctrl+1` | Open Align View |
| `Ctrl+2` | Open Split View |
| `Ctrl+3` | Open Selective Replace |

## Build

Requires CMake 3.16+, a C++17 compiler, and Qt 6 (`Qt6::Widgets`).

```bash
cd katagami
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

On Debian/Ubuntu, install `cmake`, `build-essential`, and `qt6-base-dev`. On Windows, run these commands from your Qt shell.

## License

Licensed under the [GNU General Public License v3.0](LICENSE).
