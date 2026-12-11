# ESP32Authenticator

Hardware authenticator firmware for the **XTEINK X4 Pro Pocket eReader** (ESP32-S3, ESP-IDF).
Release file: `esp32-authenticator-x4pro-<tag>.bin`.

Second board: **Seeed reTerminal Sticky**. Its firmware is built and released
(`esp32-authenticator-sticky-<tag>.bin`) and runs on our unit,
stores on its microSD (SPI on the panel's bus), but is **not finished yet**
([docs/hardware-sticky.md](docs/hardware-sticky.md#porting)).

- Encrypted storage of credentials: site / login / password / TOTP / FIDO2.
- Credentials shown on the e-ink screen.
- Sent to the host via BLE keyboard (HID) or as a FIDO2 / U2F key (BLE, USB).

User manual: [docs/manual](docs/manual/README.md); all docs: [docs/README.md](docs/README.md).

## License

See [LICENSE](LICENSE).
