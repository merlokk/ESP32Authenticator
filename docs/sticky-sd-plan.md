# microSD on the Sticky (plan)

The X4 Pro card is SDMMC 1-bit and works. The Sticky's is SPI on the panel's
bus ([hardware-sticky.md](hardware-sticky.md#pinout)): SCK 13 and MOSI 14
shared with the e-ink, MISO 12, CS 8 (10 k pull-up), detect 11 (low = card,
internal pull-up), power 10 (active-high). Today `sd_card::Init` refuses SPI:
no stores.

## Why not just `sdspi`

1. **Shared bus.** `epd::Init` owns SPI2 without MISO and drives CS by hand:
   one CS pulse spans several transactions. `sdspi` takes the bus per command
   (`spi_device_acquire_bus`); the panel does not, so an SD read during a
   refresh (the wallpaper task) clocks card traffic into the panel.
2. **Boot order.** `sd_card::Init` runs before `epd::Init`, whose probe
   bit-bangs GPIO13/14 (`gpio_reset_pin`): that would unroute a bus the card
   already set up.
3. **Power cycle.** `BusLow()` resets CLK/CMD/D0 to GPIO outputs before each
   attempt: on a shared bus it cuts SCK/MOSI from the panel.

## Steps

1. **Shared bus** (`devices/spi_bus`): SPI2 set up once with MOSI, SCK and
   MISO (when the board's card is SPI), `max_transfer_sz` 4000, DMA auto;
   `Init()`, `Host()`. `epd::Init` calls it after its probe instead of its own
   `spi_bus_initialize`.
2. **EPD takes the bus** around every CS-low block (`Command`, `Send`,
   `SendBytes`, `Plane`, `PlanePairs`, `ReadAfter`); never across a BUSY wait,
   so the card is not held off for a refresh.
3. **SPI branch in `sd_card.cpp`**: `sdspi_host_init_device` on the shared
   bus, CS 8, `esp_vfs_fat_sdspi_mount`; power cycle on GPIO10 with only CS and
   MISO driven low (shared lines left alone); card detect first (no card: no
   attempts); `Lend` gives `ESP_ERR_NOT_SUPPORTED` (no USB); `PrintInfo` names
   the bus instead of "1-bit".
4. **Pure policy** (`sd_policy.h`, host tests): `AttemptKhz(bus, i)` (SPI:
   20 MHz twice, then 10 MHz; SDMMC 40/20 as now); `MountAfterPanel(board)`
   (an SPI card on the panel's lines); a `CheckPins` rule: shared SPI lines
   must be the panel's SCK / MOSI.
5. **Boot order** (`main.cpp`): SDMMC boards mount early as now; an SPI card
   right after `epd::Init`. Stores open later, so nothing waits on it.
6. **Hot plug** (a later commit): poll GPIO11; out: `vault::Lock()` and
   unmount; in: `Remount()`.
7. **Sleep**: the SD switch is already held low; check CS / MISO do not feed
   the card through their pull-ups.
8. **Docs**: hardware-sticky.md (porting), README ("no microSD driver"),
   `sticky.h`, `board_spec.h` and `sd_card.h` comments; drop this plan.

## Checks on the board

- Sticky (COM4): `sd info`, `sd ls`, `hwinfo`; `vault.bin` / `fido.bin` in
  `/sdcard/.authenticator` after the PIN; refreshes while the card is read
  (wallpapers, `sd ls` in a loop): no panel garbage, no card errors; boot
  without a card: "no card".
- X4 Pro (COM7): SDMMC mount, the card reader, drawing unchanged.

## Risks

- 20 MHz over the panel's FPC may fail: 10 MHz fallback.
- SSD2677 reads on MOSI (3-wire device): the flag is per device, so MISO on
  the bus should not matter; check on a unit with that controller.
- Alternative: 1-bit SDMMC on 13/14/12 through the GPIO matrix, switching the
  pins between the panel's SPI and SDMMC on every access: more fragile, not
  chosen.
