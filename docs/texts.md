# Texts: what the game says

Ours is `src/game/text/`. The game's texts are its data: they are read from the player's copy and are nowhere in this
repo. Tests on the player's files show a text only as a hash and a length.

## The language files

`system/localization/*.txt`, one for each language: 8 bytes (`BTXT`, then two numbers the game doesn't look at), then
pairs of a key and a text up to the end. A key is bytes up to a zero, a text 16-bit characters up to a zero.

**Reading one** (0x1345DC) empties the table, then takes the pairs in order.

- A pair with an empty key or an empty text is left out.
- Of two with one key, the first counts.
- A key with `CREDIT_` in it isn't a text but a line of the credits, kept in order. `CREDIT_TITLE` and `CREDIT_SUBTITLE`
  make it a title or a subtitle (0x149024). A title or subtitle that reads `_END_`, or the key `CREDIT_END`, marks the
  end: that line and all after it have a mark.
- The credits read the studio's file, `mse_english.txt`, once more in every language (0x263218). Only its credits lines
  are taken then, and the texts stay.
- A file that isn't there leaves the table empty.

**Which one** (0x11F844, once, at boot): by the console's language.

| console | the game's number | file |
|---|---|---|
| English, Chinese, Korean, anything else | 1 | `us_english` |
| French | 4 | `us_french` |
| Spanish | 6 | `us_spanish` |
| German | 2 | `eu_german` |
| Italian | 3 | `eu_italian` |
| Dutch | 8 | `eu_dutch` |
| Portuguese | 7 | `us_english` |
| Japanese | 5 | `japanese` |
| none | 0 | `mse_english`, the studio's |

A script function changes it later (0x234554, 0x2F3B0C). On a PC no console says which. Ours takes the number of a
console's language (`Texts::start`); how the player's choice becomes that number belongs to the settings.

## Keys

`Texts::find` (0x183F70) gives a key's text. For a key without one it gives the key itself between `[!:` and `]`, which
is how a text that is missing shows on the screen. An empty text counts as missing: the US files have 54 of those. In
that form a byte 1 and the byte after it are one kana (0x19157C).

**In a label's text** a key goes from `#` to the next `#`, or to the end (0x503A9C). Both marks go. Keys in the files
are written without the mark. Replaced text isn't looked through again. A label has a switch for this (+0x181).
`Texts::with_keys` is the replacing; the label itself isn't ported.

## Where the original runs out of room

Each of these is a FIX (A) in ours, which has no such bounds.

- **0x1B2C20 adds to a text by way of the stack.** Up to 511 characters are copied there, where 265 and a zero fit.
  Adding to a text of 266 or more overwrites what the function saved and crashes it, as I saw in the emulator. The
  longest text in the files has 375 characters; it is safe because it is put in whole, with nothing after it.
- A key of 256 characters or more that has no text, a key of 256 or a text of 4,096 in a file, and a file cut off in a
  pair: it reads on in its own memory. The longest key has 55.
- Credits of more than 1,024 lines overwrite the language's number behind them. The files have at most 178.

## Tests

- `text_requests`: made-up files and requests, the original's functions against ours.
- `text_requests_real`: the player's own files (`MSR_DUMP`), each of the nine numbers, every key and every text of up to
  265 characters.
- `texts`: what ours does where the original runs out of room.
