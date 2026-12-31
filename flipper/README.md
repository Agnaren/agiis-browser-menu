# ViceLink Pocket

The Flipper Zero app. It asks ViceLink for the newest reading over USB about ten times a second and sends one action at a time.

| File | What's in it |
|---|---|
| `live.c` | USB, input and the main loop |
| `model.h` | Channels, buttons and animations |
| `views.h`, `brand.h` | Drawing |
| `deck.h`, `clips.h`, `assets/live.bin` | Channel art and animation frames |
| `wire.h` | The USB format. Keep it the same as `shared/pocket.h` |

## Build

The code is the same for every firmware, but the app has to be built with the SDK of the firmware it runs on. In this folder:

| Firmware | Choose the SDK | Then |
|---|---|---|
| Official | `python -m ufbt update --index-url=https://update.flipperzero.one/firmware/directory.json` | `python -m ufbt` |
| Momentum | `python -m ufbt update --index-url=https://up.momentum-fw.dev/firmware/directory.json` | `python -m ufbt` |

The app is `dist/agii_live.fap`. Keep that name and the app ID `agii_live`. For `pack.py`, copy the two builds to `dist/official` and `dist/momentum`.
