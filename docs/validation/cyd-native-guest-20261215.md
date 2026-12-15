# PowerManga on the native 240×240 LCD, 15 December 2026

The display owner ran the visible SDL regression against the earlier
Xtensa integration executable. The retained report and terminal show
**33 checks passed and exit 0**. The report covers the panel implementation
in `388818e164`. It predates the software reset change `413a3f7271`.

## Setup

Use the display checkout `202bc9229068d1efe45a5b915f111c7d128c7895` of
PowerManga with the original engine built at
`712c3fb7f4c52ccc3f28213ce07460251c54c1ec`. The owner used the local
`build/validation/run_native_square_visible.py` wrapper, the two-CPU board
profile and the native SD image with snapshots. The observer specialized
the dimensions and menu pixel slice of `qemu/original_engine_test.py`.
The relevant emulator options were

```sh
-M esp32,st7789=on,dac-rate=22050,dac-volume=100,audiodev=pm_audio,sdspi=on,st7789-square=on \
  -smp 2 -accel tcg,thread=single -icount shift=3,align=off,sleep=off \
  -display sdl -audiodev none,id=pm_audio -snapshot -nic none
```

| Artifact | SHA-256 |
| --- | --- |
| Xtensa executable | `b996fd893f1a53a1e6d8b595d05666eafdade6db7bb0c5419672567347a081af` |
| Flash | `cf71c2368e241e87e2b57a32bea2fd90a3afac84f6df94c77912b24041f3f04d` |
| SD image | `ef2bf57543fa1eb31fe0edfc5bcd8684961d98ce810b86030fef52607535efe0` |
| Wrapper | `3279bab29c7cd6fc16558985cdf30c08f8f1666d1a53f55d2f592485e3878c95` |
| Specialized observer | `8b8bde246133c25b1786cade4eed6bd1d68d69aa881d5035bff8b78da6cfecb8` |
| Game PPM including controls | `997c46dce010229a7c887d87ce30b8e93bfe4947479bec5530e13a2468746fea` |
| Owner report | `8461055ec4078c67ec2b8b45bce8be9270b04c699f96ecf4328b6471b1350696` |
| Owner terminal | `a93d3ae6e2a1ad8498d2f8033eecd07b27947945bef569068527b7f44dd2f79d` |

## Observations and scope

The local evidence directory in that checkout is
`.cache/qemu/native-square-visible-20261215-01`. All nine P6 captures
contained a full 240×284 console. They cover the intro, menu, GPL screen,
credits, movement in both directions, gameplay and two paused states.
The game capture had black LCD rows 0–5 and 234–239. The input checks
verified settings, movement, pause and return to the menu. Firmware
checks covered 42 level phases, 14 guardians, progression and the final
movie. Both input image hashes were unchanged at shutdown.

The smoke test did not compare the full LCD to an independent input
frame, issue a board reset, measure playback quality or validate hardware.
The audio backend was disabled. The [wire observer](../../tests/cyd-square/README.md)
is a separate diagnostic for a future matched capture. The retained
screenshots alone cannot supply the missing SPI input.
