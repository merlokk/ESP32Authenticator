# ESP32Authenticator

Hardware authenticator firmware for the **XTEINK X4 Pro Pocket eReader** (ESP32-S3, ESP-IDF).
Release file: `esp32-authenticator-x4pro-<tag>.bin`.

Second board: **Seeed reTerminal Sticky**, release file
`esp32-authenticator-sticky-<tag>.bin`; stores on its microSD, FIDO2 over BLE
only ([docs/hardware-sticky.md](docs/hardware-sticky.md#porting)).

- Encrypted storage of credentials: site / login / password / TOTP / FIDO2.
- Credentials shown on the e-ink screen.
- Sent to the host via BLE keyboard (HID) or as a FIDO2 / U2F key (BLE, USB).

User manual: [docs/manual](docs/manual/README.md); all docs: [docs/README.md](docs/README.md).

## License

See [LICENSE](LICENSE).
