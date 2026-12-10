#pragma once

// The board's microSD card, FAT at /sdcard (sd_policy.h for the mount plan):
// native SDMMC 1-bit (X4 Pro), or SPI on the panel's bus (Sticky, spi_bus.h;
// mounted after epd::Init). Mounted once at boot; never formatted: the card
// holds the reader's books too. A card-detect line (Sticky) is read before
// mounting and then watched (a task): a card put in is mounted, one pulled
// out unmounted. Without it (X4 Pro) the same task polls the card itself
// (sd_policy.h NextProbe): CMD13 to a mounted card, a quiet mount attempt
// at an empty slot.

#include <cstdint>

#include "esp_err.h"
#include "sd_policy.h"
#include "sd_protocol_types.h"

namespace sd_card {

inline constexpr const char *kBasePath = "/sdcard";
// The store files (fido.bin, vault.bin; encrypted), apart from the reader's.
inline constexpr const char *kStoreDir = "/sdcard/.authenticator";

// After boards::Init. Not fatal: Mounted() is false and Status() says why.
esp_err_t Init();

bool Mounted();
Outcome Status();

// Called from the card watcher (task stack 4 KB): false before the
// unmount of a card pulled out, true after a card put in was mounted (or
// failed to: Mounted() says). Set at boot.
void SetChangeHook(void (*hook)(bool in));

// The card reader (usb.h): FAT unmounted (files under /sdcard fail
// meanwhile), the card itself kept powered and initialised for a USB host's
// block reads and writes. TakeBack mounts FAT again, as at boot (the host may
// have changed anything). Lend: ESP_ERR_NOT_FOUND without a mounted card,
// ESP_ERR_NOT_SUPPORTED on SPI.
esp_err_t Lend(sdmmc_card_t **card);
// Mounts FAT again as at boot when it is not (and the card is not lent).
esp_err_t Remount();
esp_err_t TakeBack();
bool Lent();

struct Info {
    char name[8];         // from the CID
    uint64_t bytes;       // card capacity
    uint32_t khz;         // bus clock
    bool high_capacity;   // SDHC/SDXC
    uint64_t fs_total;    // FAT
    uint64_t fs_free;
};
esp_err_t GetInfo(Info *out);

// Console `sd` / hwinfo `[sd card]`.
void PrintInfo();

}  // namespace sd_card
