# The game's texts in a spreadsheet

Every text of the game can be changed or translated in a table on your own computer. Ours is `src/app/player_texts.h`.

1. **Write the table:** `msr_native --write-texts`. It takes the texts from your own copy and puts them into `texts.csv`, in the folder of `settings.toml`
   ([config.md](config.md), "The folder"). A table that is there already is never written over.
2. **Change it** in a spreadsheet, and save it as CSV in UTF-8 ("CSV UTF-8" in Excel).
3. **Start the game.** It shows what the table says. What is wrong in the table is in the log, with the row's number, and there the game's own text stays.

Without `texts.csv` nothing is different. The file holds the game's own texts, so keep the written one to yourself: a translation to give to others has only the
columns `key` and its own language. Rows and columns may be left out, and rows may be in any order.

## The table

| column | what |
|---|---|
| `key` | the game's name for the text. It has to stay as it is |
| `context` | a note: how long the longest line is in the game's languages, and what the codes in the text are. The game doesn't read it |
| `en`, `fr`, `de`, `it`, `es`, `nl`, `ja` | the text in each language that the game has |
| any other name | a language of your own, such as `pt`. `[game] language = 'pt'` in `settings.toml` shows it |

- An empty cell is the game's own text, and in a language of your own the English one.
- A language of your own has English's letters and English's way to write numbers.
- Where the program shows words of its own in place of the game's (how to use an ability, the gift bags, the beams' names), those are in the table.
- The names in the credits aren't in it.
- Commas, semicolons and tabs are all understood between the cells.

## Codes

| in a text | what it is |
|---|---|
| `\|` | the line ends |
| `@\|` | the page ends |
| `@@` | an @ |
| ☯ ☰ ☶ ☵ ☮ ⚭ | the buttons A, B, X, Y, L and R |
| ☱ ☲ ☴ ☳ | the D-pad, up, down, left and right |
| ☷ | the Circle Pad |
| `@[A_ALT]`, `@[START]` | the buttons A and START |
| `{fire}`, `{move}`, `{aim}`, `{ball}`, `{super_missile}`, `{switch_beam}` | the player's own button for that |

The game puts the player's own button in the place of each sign ([texts.md](texts.md), "Buttons").

**Left out, with a line in the log:** an @ before anything else, another name in brackets or braces, a character that isn't a letter of 16 bits, and `#NAME?` and the like, which
a spreadsheet writes in the place of a text that it took for a sum. Of two rows with one key the first counts. A file that isn't UTF-8, has no column `key`, or has quotes that never end is left out whole.

## Letters and length

**The game's letters** are those of English and of the six other languages' accents: `À Á Â Ä Æ Ç È É Ê Ë Ì Í Î Ï Ñ Ò Ó Ô Ö Ù Ú Û Ü ß`, the small ones, `¡ ¿ « » ° ©`. Any other letter that stands in
the table's column in use, such as `ã`, `ł` or `ж`, is drawn from a free font, Jura, in the size of each of the game's fonts ([texts.md](texts.md), "Letters that the game never had"). Jura has the letters of the languages that are written with Latin letters, Greek,
and Cyrillic, for Russian, Ukrainian, Belarusian, Serbian, Macedonian and Kazakh among others. One that it hasn't either, as of Japanese or Arabic, is shown as the font's sign for a missing letter, and the log names it at the start.

**A text that is too long** for its label goes on in the next line at a space, and after the label's last line on a next page. The pages about Samus's abilities are turned by the player; what other labels do with a second page isn't checked. So the note gives the longest line that the game has there, and a text with no longer and no more lines fits.

**Pictures with words:** the game has none for a single language. The logo at the title is the same in all.

## Tests

- `player_texts`: made-up language files written and read again, a table with semicolons and one language more, everything that can be wrong, and whose text goes before whose.
- `player_texts_in_play`: the texts of the player's own copy, written and read as they were; then the game with a small made-up table, and a label that shows the changed text and the added language, whose Polish, Czech, Portuguese, Turkish, Greek and Russian letters are in all four fonts.
