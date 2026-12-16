# Twomagotchi

RIOT application for the Teamagotchi board: an Adafruit Feather nRF52840 Sense
with an ILI9341 TFT display. The display uses LVGL, and the node provides a
CoAP server (and the unicoap client API) over 6LoWPAN.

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

The display shows `Hello World` after boot, and the global IPv6 address at the
bottom once the router advertisement has been processed.

## Build and flash

```sh
make BOARD=adafruit-feather-nrf52840-sense
make BOARD=adafruit-feather-nrf52840-sense flash term
```

If the board does not enter the UF2 bootloader automatically, double-tap the
reset button and copy the generated image manually:

```sh
make BOARD=adafruit-feather-nrf52840-sense uf2
# copy bin/adafruit-feather-nrf52840-sense/twomagotchi.uf2 to the mounted drive
```

For a CoAP-only build without the display (for example on `native`):

```sh
make BOARD=native USE_DISPLAY=0
```

## CoAP resources

- `GET /` returns `Hello, World!`
- `GET /greeting?name=RIOTeer` returns a greeting
- `GET|POST /ping` displays `Pinged.` and returns `Pinged.`

Example from the Pi once the Feather has a global address:

```sh
aiocoap-client "coap://[<feather-global-address>]/.well-known/core"
aiocoap-client "coap://[<feather-global-address>]/ping"
```

The display polls for the global address and shows it as soon as the router
advertisement has been processed. The boot log also prints the current
interface addresses on USB CDC.

`cord_ep register coap://[2001:67c:254:b0b2:affe:4000::1`
