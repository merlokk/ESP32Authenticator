# ESP32Authenticator

Hardware authenticator firmware for the **XTEINK X4 Pro Pocket eReader** (ESP32-S3, ESP-IDF).

Second board: **Seeed reTerminal Sticky**. Its firmware is built and released
(`esp32-authenticator-sticky-<tag>.bin`) but **not finished yet**: no fuel
gauge, SD card (so no stores) or SSD2677 panel drivers, not tried on a unit
([docs/hardware-sticky.md](docs/hardware-sticky.md#porting)).

- Encrypted storage of credentials: site / login / password / TOTP / FIDO2.
- Credentials shown on the e-ink screen.
- Sent to the host via BLE keyboard (HID) or as a FIDO2 / U2F key (BLE, USB).

User manual: [docs/manual](docs/manual/README.md); all docs: [docs/README.md](docs/README.md).

## License

See [LICENSE](LICENSE).
