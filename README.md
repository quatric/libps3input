# libps3input

Controllers, keyboards and mice for PS3 homebrew, built on [PSL1GHT](https://github.com/ps3dev/PSL1GHT). It is the PS3
port of [libwiiinput](https://github.com/quatric/libwiiinput) and
[libwiiuinput](https://github.com/quatric/libwiiuinput), with the same `INPUT_*` calls and the same `WPAD_BUTTON_*`
bits, so a program written for those needs few changes.

**It has not been run on a console yet.** It runs in the RPCS3 emulator, and `make test` checks the button, stick and key
decoding on a computer.

- Up to 7 controllers (SIXAXIS, DualShock 3, USB pads the system accepts) and the BD remote
- Buttons with pressure, both sticks, L2 / R2, tilt and turn rate, rumble
- The console's own confirm button: Cross, or Circle on consoles set that way
- USB and Bluetooth keyboards (key events, modifiers, lock lights) and mice, mapped to buttons and a cursor
- An on-screen cursor from a mouse, a stick or tilting the SIXAXIS
- `INPUT_VirtualSet` presses buttons from code, for tests and remote control

## Buttons

| Bit | Controller | Keyboard |
| --- | --- | --- |
| `WPAD_BUTTON_A` | Cross (or Circle, when that confirms) | Enter |
| `WPAD_BUTTON_B` | Circle (or Cross) | Backspace |
| `WPAD_BUTTON_1` | Square | X |
| `WPAD_BUTTON_2` | Triangle | Y |
| `WPAD_BUTTON_PLUS` | R1, R2 | Insert |
| `WPAD_BUTTON_MINUS` | L1, L2, SELECT | Delete |
| `WPAD_BUTTON_HOME` | START (the PS button belongs to the system) | Esc, Home |
| `INPUT_BUTTON_Z`, `INPUT_BUTTON_C` | L3, R3 | |

`input_device.raw` has the controller's own buttons as `PS3_BUTTON_*`.

## Build

Needs [ps3toolchain](https://github.com/ps3dev/ps3toolchain) and PSL1GHT, with `PS3DEV` set.

```sh
make            # lib/libinput-ps3.a
make install    # into $PS3DEV/portlibs/ppu
make test       # the decoding, on the computer
make padtest    # example/padtest/padtest.self
```

## Use

```c
#include <input_ps3.h>

INPUT_Init();
while (running) {
    INPUT_Update();                                  /* once per frame */
    if (INPUT_ButtonsDown() & WPAD_BUTTON_A) select_item();
}
INPUT_Shutdown();
```

Pen tablets (USB HID ones and the PS3's uDraw GameTablet) are in `include/input_tablet.h`, with pressure and the
eraser: `TB_Init()`, then `TB_Pop()` for every report since the last frame. Their decoding is tested on the computer;
no tablet has been tried on a console yet. A program that uses them also links `-lusb`.

Link with `-linput-ps3 -lio -lsysmodule -lsysutil -lrt -llv2 -lm`. `include/input_ps3.h` describes every call.

## License

AGPL-3.0, see `LICENSE`.

## Contact

- Email: quatricsoftware@gmail.com
- Discord: https://discord.gg/GDsUqK498S
