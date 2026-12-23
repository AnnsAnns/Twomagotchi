# Twomagotchi

RIOT application for the Teamagotchi board: an Adafruit Feather nRF52840 Sense
with an ILI9341 TFT display. The display uses LVGL, and the node provides a
CoAP server (and the unicoap client API) over 6LoWPAN.

## Snake

The display shows a snake game for up to four players. One player opens a meadow
and becomes the host. The other players join. The last snake in the meadow wins.
The board vibrates at the start, for each fruit, and when your snake crashes.

The title 二マゴッチ is "Twomagotchi" in Japanese, with the kanji for 2.

The game does not use the network yet. All matches run on this device, also those
that you join. Bots take the places of the other players.

| Action                     | Button                | Shell                                                 |
|----------------------------|-----------------------|-------------------------------------------------------|
| Steer, select a menu entry | Up, right, down, left | `snake up`, `snake right`, `snake down`, `snake left` |
| Confirm                    | OK                    | `snake ok`                                            |
| Go back                    | Hold OK for 1 s       | `snake back`                                          |

`inc/buttons_params.h` contains the pins of the buttons.

## Structure

| Directory       | Content                                                       |
|-----------------|---------------------------------------------------------------|
| `snake/`        | Rules of the game, and the session that takes part in a match |
| `snake_ui/`     | Scenes, drawing functions, and graphics                       |
| `display/`      | LVGL thread, buttons, and status text                         |
| `sim/`          | Simulator that runs the user interface on a PC                |
| `tests/snake/`  | Unit tests for the rules                                      |

`snake/session.c` is the place for the network. `snake/include/snake_session.h`
shows how its functions map to CoAP requests. The state of a match
(`snake_match_t`) has 98 bytes. It contains no pointers, so the host can send it
as the payload of one message. The user interface draws only this state. Thus a
guest shows the same picture as the host.

## Work on the graphics

You can change and test the graphics without the board. The simulator needs SDL2.
The scripts need Python 3 with Pillow and NumPy. The unit tests also need pexpect.

```sh
git submodule update --init     # get RIOT, only necessary once
make -C sim play                # open a window: arrow keys, Enter, Escape
make -C sim shots               # save pictures of all scenes to sim/shots/
make -C sim art                 # draw the graphics again after a change
make -C tests/snake all test    # run the unit tests for the rules
```

The board has 33 ms to draw and send a frame, but the complete display needs
approximately 280 ms. Thus each frame only contains the areas that change.
`make -C sim shots` prints three types of results:

- `stats` estimates how long the board needs per frame. A frame that takes more
  than 33 ms is late.
- `check` compares each frame with a frame that is drawn completely. The result
  must be 0 frames with old pixels.
- `changed` names each picture that is different from the last run.

To add a sprite:

1. Draw it with a new function in `snake_ui/art/sprites.py`.
2. Add it to the list `SPRITES` in `snake_ui/art/make_art.py`.
3. Declare it in `snake_ui/art.h`.
4. Run `make -C sim art`. The file `sim/shots/art.png` shows all sprites.
5. Draw it with `ui_sprite()`. If it moves, use `ui_actor_frame()` and
   `ui_actor_draw()`.

The file `snake_ui/art.c` contains the result, so the firmware build does not need
Python.

## Hardware

The ILI9341 is connected to the Feather SPI bus:

| ILI9341 | Feather pin | nRF52840 pin |
|---------|-------------|--------------|
| CS      | D10         | P0.27        |
| DC/RS   | D11         | P0.06        |
| SCK     | SCK         | P0.14        |
| MOSI    | MOSI        | P0.13        |
| RST     | not wired   | -            |

The pin configuration is in `inc/ili9341_params.h`.

## Network settings

The settings match the AIT lab setup in `projects/Master/AIT`:

- IEEE 802.15.4 channel 14, PAN ID `0x23`
- Border router: Raspberry Pi `riot-raspi-4`
- Border router address: `2001:67c:254:b0b2:affe:4000::1`
- Advertised prefix: `2001:67c:254:b0b2:affe:4000::/84`
- The Pi runs `radvd`; the Feather forms its global address with SLAAC.

The NIB options (`ARSM`, packet queueing, larger neighbor table) are required so
the address does not stay tentative on the 6LoWPAN interface.

The title of the game shows the global IPv6 address at the top once the router
advertisement has been processed.

## Build and flash

```sh
make BOARD=adafruit-feather-nrf52840-sense
make BOARD=adafruit-feather-nrf52840-sense flash term
```

If the board does not enter the UF2 bootloader automatically, there are two ways
to start it. Then flash again.

- Enter `bootloader` in the shell of RIOT.
- Double-tap the reset button.

For a CoAP-only build without the display (for example on `native`):

```sh
make BOARD=native USE_DISPLAY=0
```

### The display stays white

If the SoftDevice in the flash is damaged, the bootloader still works, but it
cannot start any firmware. The display stays white, and `lsusb` does not show the
board. An interrupted update of the SoftDevice can cause this. `make flash` does
not notice it, because it only reads the version number.

1. Double-tap the reset button. The drive `FTHRSNSBOOT` appears.
2. Copy [`s140_nrf52_6.1.1_softdevice.uf2`][softdevice] to this drive.
3. Do not disconnect the board before the drive disappears.

The firmware that you flashed before starts after this.

[softdevice]: https://github.com/adafruit/Adafruit_nRF52_Bootloader/tree/master/lib/softdevice/s140_nrf52_6.1.1

## CoAP resources

- `GET /` returns `Hello, World!`
- `GET /greeting?name=RIOTeer` returns a greeting
- `GET|POST /ping` displays `Pinged.` and returns `Pinged.`

The speech bubble of the title and the lobby shows the greeting and `Pinged.`.

Example from the Pi once the Feather has a global address:

```sh
aiocoap-client "coap://[<feather-global-address>]/.well-known/core"
aiocoap-client "coap://[<feather-global-address>]/ping"
```

The display polls for the global address and shows it as soon as the router
advertisement has been processed. The boot log also prints the current
interface addresses on USB CDC.

The node registers at the resource directory by itself. To do this by hand, enter
this command in the shell of RIOT:

```
cord_ep register coap://[2001:67c:254:b0b2:affe:4000::1]
```
