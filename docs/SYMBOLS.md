# Symbols (icons in text)

125 icons (1.7.0), PNG artwork at 12, 14 and 22 px with 4 gray levels, living in the Unicode private use area (U+E000 ...).
They are a normal Unicode font, so they go inside any text:

```cpp
#include <CasioFont_VI_15.h>
#include <CasioFont_SYM_15.h>        // matches the 15 px fonts; SYM_16 matches the 16 px Unifont fonts, SYM_26 the 24 px font
#include <CasioSymbols.h>            // SYM_WIFI, SYM_BATTERY_FULL, ... (UTF-8 string macros)
lcd.addUFont(&UFONT_VI_15); lcd.addUFont(&UFONT_SYM_15);      // symbols AFTER the text font
lcd.print(SYM_WIFI " Home " SYM_BATTERY_2);
// in WraithUI: ui.setFont(label, &UFONT_VI_15); ui.addFallbackFont(&UFONT_SYM_15);
```
`docs/symbols.png` shows all of them, numbered like the table below. The artwork is original to this library (MIT).

## Your own icons (PNG pipeline, 1.7.0)
The icons are PNG files, one per icon and size, in `icons/12`, `icons/14`, `icons/22` (12 x 12, 14 x 14, 22 x 22 px; white / light / dark / black, an alpha
channel also works). `icons/icons.txt` lists name, code point and group; a code point never changes, so adding icons never moves the old ones.
```
python tools/icons2c.py add MYICON action        # new registry entry, prints its code point
#   draw icons/12/MYICON.png, icons/14/MYICON.png, icons/22/MYICON.png in any pixel editor
python tools/icons2c.py check                    # every entry has a valid PNG at every size
python tools/icons2c.py build                    # regenerates src/CasioFont_SYM_15/16/26.h and src/CasioSymbols.h  -> SYM_MYICON
python tools/icons2c.py sheet                    # docs/symbols.png and docs/SYMBOLS_TABLE.md (paste the table below)
```
Every size folder is its own artwork: redraw the 12 px icon by hand if the scaled one looks muddy, it is used exactly as drawn. `export` only writes PNGs that are
missing (it never overwrites your edits; `--force` does). Another size: `build --size 18 --cell 20 --top 1 --name UFONT_SYM_20 --out src/CasioFont_SYM_20.h --dir icons/18`.
Needs Python 3 with Pillow. Unused symbol fonts cost no flash: the linker drops what you do not use.

| # | Macro | Code point | Group |
|---|---|---|---|
| 1 | `SYM_WIFI` | U+E000 | system |
| 2 | `SYM_BLUETOOTH` | U+E001 | system |
| 3 | `SYM_BATTERY_EMPTY` | U+E002 | system |
| 4 | `SYM_BATTERY_1` | U+E003 | system |
| 5 | `SYM_BATTERY_2` | U+E004 | system |
| 6 | `SYM_BATTERY_FULL` | U+E005 | system |
| 7 | `SYM_CHARGE` | U+E006 | system |
| 8 | `SYM_LEFT` | U+E007 | navigation |
| 9 | `SYM_RIGHT` | U+E008 | navigation |
| 10 | `SYM_UP` | U+E009 | navigation |
| 11 | `SYM_DOWN` | U+E00A | navigation |
| 12 | `SYM_PLAY` | U+E00B | media |
| 13 | `SYM_PAUSE` | U+E00C | media |
| 14 | `SYM_STOP` | U+E00D | media |
| 15 | `SYM_HOME` | U+E00E | navigation |
| 16 | `SYM_SETTINGS` | U+E00F | system |
| 17 | `SYM_CHECK` | U+E010 | action |
| 18 | `SYM_CLOSE` | U+E011 | action |
| 19 | `SYM_PLUS` | U+E012 | action |
| 20 | `SYM_MINUS` | U+E013 | action |
| 21 | `SYM_WARNING` | U+E014 | status |
| 22 | `SYM_INFO` | U+E015 | status |
| 23 | `SYM_BELL` | U+E016 | status |
| 24 | `SYM_LOCK` | U+E017 | status |
| 25 | `SYM_UNLOCK` | U+E018 | status |
| 26 | `SYM_MAIL` | U+E019 | status |
| 27 | `SYM_HEART` | U+E01A | status |
| 28 | `SYM_STAR` | U+E01B | status |
| 29 | `SYM_SUN` | U+E01C | time-weather |
| 30 | `SYM_MOON` | U+E01D | time-weather |
| 31 | `SYM_TRASH` | U+E01E | action |
| 32 | `SYM_EDIT` | U+E01F | action |
| 33 | `SYM_REFRESH` | U+E020 | navigation |
| 34 | `SYM_SEARCH` | U+E021 | navigation |
| 35 | `SYM_MENU` | U+E022 | navigation |
| 36 | `SYM_POWER` | U+E023 | system |
| 37 | `SYM_VOLUME` | U+E024 | system |
| 38 | `SYM_MUTE` | U+E025 | system |
| 39 | `SYM_CLOCK` | U+E026 | time-weather |
| 40 | `SYM_FILE` | U+E027 | misc |
| 41 | `SYM_FOLDER` | U+E028 | misc |
| 42 | `SYM_DOWNLOAD` | U+E029 | misc |
| 43 | `SYM_UPLOAD` | U+E02A | misc |
| 44 | `SYM_IMAGE` | U+E02B | media |
| 45 | `SYM_USER` | U+E02C | misc |
| 46 | `SYM_PIN` | U+E02D | misc |
| 47 | `SYM_SIGNAL` | U+E02E | system |
| 48 | `SYM_CLOUD` | U+E02F | time-weather |
| 49 | `SYM_CALENDAR` | U+E030 | time-weather |
| 50 | `SYM_MUSIC` | U+E031 | media |
| 51 | `SYM_KEYBOARD` | U+E032 | misc |
| 52 | `SYM_LIGHT` | U+E033 | system |
| 53 | `SYM_BAN` | U+E034 | misc |
| 54 | `SYM_BACK` | U+E035 | navigation |
| 55 | `SYM_FORWARD` | U+E036 | navigation |
| 56 | `SYM_ARROW_UP` | U+E037 | navigation |
| 57 | `SYM_ARROW_DOWN` | U+E038 | navigation |
| 58 | `SYM_ZOOM_IN` | U+E039 | navigation |
| 59 | `SYM_ZOOM_OUT` | U+E03A | navigation |
| 60 | `SYM_FULLSCREEN` | U+E03B | navigation |
| 61 | `SYM_EXIT_FULLSCREEN` | U+E03C | navigation |
| 62 | `SYM_GPS` | U+E03D | navigation |
| 63 | `SYM_PREV` | U+E03E | media |
| 64 | `SYM_NEXT` | U+E03F | media |
| 65 | `SYM_REWIND` | U+E040 | media |
| 66 | `SYM_FASTFWD` | U+E041 | media |
| 67 | `SYM_RECORD` | U+E042 | media |
| 68 | `SYM_SHUFFLE` | U+E043 | media |
| 69 | `SYM_REPEAT` | U+E044 | media |
| 70 | `SYM_VIDEO` | U+E045 | media |
| 71 | `SYM_CAMERA` | U+E046 | media |
| 72 | `SYM_MIC` | U+E047 | media |
| 73 | `SYM_EJECT` | U+E048 | media |
| 74 | `SYM_COPY` | U+E049 | action |
| 75 | `SYM_PASTE` | U+E04A | action |
| 76 | `SYM_CUT` | U+E04B | action |
| 77 | `SYM_SAVE` | U+E04C | action |
| 78 | `SYM_SHARE` | U+E04D | action |
| 79 | `SYM_UNDO` | U+E04E | action |
| 80 | `SYM_REDO` | U+E04F | action |
| 81 | `SYM_FILTER` | U+E050 | action |
| 82 | `SYM_SORT` | U+E051 | action |
| 83 | `SYM_LINK` | U+E052 | action |
| 84 | `SYM_FLAG` | U+E053 | action |
| 85 | `SYM_BOOKMARK` | U+E054 | action |
| 86 | `SYM_SEND` | U+E055 | action |
| 87 | `SYM_CHECK_CIRCLE` | U+E056 | action |
| 88 | `SYM_CLOSE_CIRCLE` | U+E057 | action |
| 89 | `SYM_HELP` | U+E058 | action |
| 90 | `SYM_EYE` | U+E059 | action |
| 91 | `SYM_EYE_OFF` | U+E05A | action |
| 92 | `SYM_THUMB_UP` | U+E05B | action |
| 93 | `SYM_DRAG` | U+E05C | action |
| 94 | `SYM_MORE` | U+E05D | action |
| 95 | `SYM_MORE_V` | U+E05E | action |
| 96 | `SYM_LIST` | U+E05F | action |
| 97 | `SYM_GRID` | U+E060 | action |
| 98 | `SYM_LAYERS` | U+E061 | action |
| 99 | `SYM_BATTERY_ALERT` | U+E062 | system |
| 100 | `SYM_BATTERY_CHARGING` | U+E063 | system |
| 101 | `SYM_SYNC` | U+E064 | system |
| 102 | `SYM_WIFI_OFF` | U+E065 | system |
| 103 | `SYM_HOURGLASS` | U+E066 | system |
| 104 | `SYM_ALARM` | U+E067 | system |
| 105 | `SYM_TIMER` | U+E068 | system |
| 106 | `SYM_RAIN` | U+E069 | time-weather |
| 107 | `SYM_SNOW` | U+E06A | time-weather |
| 108 | `SYM_WIND` | U+E06B | time-weather |
| 109 | `SYM_TEMPERATURE` | U+E06C | time-weather |
| 110 | `SYM_GLOBE` | U+E06D | tech |
| 111 | `SYM_CHAT` | U+E06E | tech |
| 112 | `SYM_PHONE` | U+E06F | tech |
| 113 | `SYM_CODE` | U+E070 | tech |
| 114 | `SYM_TERMINAL` | U+E071 | tech |
| 115 | `SYM_CHIP` | U+E072 | tech |
| 116 | `SYM_USB` | U+E073 | tech |
| 117 | `SYM_SD_CARD` | U+E074 | tech |
| 118 | `SYM_BUG` | U+E075 | tech |
| 119 | `SYM_SHIELD` | U+E076 | tech |
| 120 | `SYM_KEY` | U+E077 | tech |
| 121 | `SYM_TAG` | U+E078 | tech |
| 122 | `SYM_GAMEPAD` | U+E079 | tech |
| 123 | `SYM_CALCULATOR` | U+E07A | tech |
| 124 | `SYM_BOOK` | U+E07B | tech |
| 125 | `SYM_DATABASE` | U+E07C | tech |
