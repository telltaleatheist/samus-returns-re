# Settings, text and the player's folder

## The folder

What belongs to the player goes in one folder, chosen in this order:

1. `--write-dir <folder>`
2. the `MSR_WRITE_DIR` environment variable
3. the user's own folder for the program, `MSR`, where SDL puts it: `~/Library/Application Support` on macOS,
   `~/.local/share` (or `XDG_DATA_HOME`) on Linux, `%APPDATA%` on Windows

With `MSR_NO_USER_FOLDERS` set to anything, the third is refused. Test runs set it, so one that forgets to name a folder
fails instead of writing among a player's files.

## Settings

`settings.toml` in that folder. The program writes a commented one when there is none, and people edit it by hand:

| Setting | Default | What |
|---|---|---|
| `[game] dump` | `''` | the player's dump, as a full path. `--dump` changes it once the dump is found to be right |

- A setting that is missing takes its default. One the program doesn't know, or can't read, is named with its line number
  and skipped.
- Changing a setting from the program rewrites that one value; other lines and comments stay as they are.
- The program reads the part of TOML it uses: `[tables]`, `key = 'text'` or `"text"`, and `#` comments. In
  `"double quotes"` a backslash starts an escape, so Windows paths are easier in `'single quotes'`.

## Text

Every line the program shows is a row of `shared/strings.csv`, copied beside the program: `key`, `context` (a note for
translators), then a column per language. Code names the key. `{places}` are named, so a translation can reorder them, and an
empty cell shows the English. The one line outside the table is the one that says the table is missing. The setup kit's
short technical reason for an unreadable file is shown as the kit words it.
