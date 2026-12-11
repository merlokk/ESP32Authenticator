# ESP32Authenticator: user manual

<img src="img/device.jpg" width="300" align="right">

A password manager and a FIDO2 / U2F security key on the XTEINK X4 Pro
and the Seeed reTerminal Sticky (its differences:
[reTerminal Sticky](#reterminal-sticky)). It types logins, passwords and TOTP codes into a computer or a phone as a
Bluetooth keyboard, and signs in to sites as a Bluetooth FIDO2 key.

Buttons: **Left** and **Right** on the side edges, **Home** (the touch key
under the glass), **Power**, and **Reset** (the small one on the top edge,
on the right). The screenshots are the X4 Pro's.

<br clear="right">

## PIN

<img src="img/pin.png" width="240" align="right">

The passwords and the FIDO2 keys are stored encrypted. The **6-digit PIN**
is the key to them (with the device's seed phrase, below): nothing can be
read or used until it is typed.

- After a start, a reset or a power-off, the device shows the PIN pad
  (after a power-off by the idle timer or Power held, not within *PIN
  after sleep*, below). Type the 6 digits: the PIN is checked when the last
  digit is in. **✕** clears the digits, **⌫** removes the last one.
- First start with an empty card: choose a PIN and type it twice.
- 10 wrong PINs in a row lock the pad for a while (Settings > Security >
  *10 wrong PINs: lock*). A restart does not reset the count.
- After a power-off by the idle timer or Power held, no PIN is needed within
  *PIN after sleep* (Settings > Security; by default *Always*: the PIN after
  every power-off). Power x3 always asks for it.
- **Seed phrase**: 12 words made by the device with its first store and
  kept in its own flash, never on the card. The key needs the PIN and these
  words, so the files on the card alone never open. A new phrase: the web
  site's Passwords page (the words are shown once: write them down); the
  current one: the USB console's `seed show <PIN>`.
- Settings > Security: *Change the PIN*, *PIN complexity* (no repeats,
  runs or common PINs), *Wipe PIN* (a second PIN that, typed on this pad,
  **erases** every password and FIDO2 key), *Lock now*.
- The FIDO2 PIN that sites and the browser ask for is a different one: it is
  set from the computer (e.g. Windows: Settings > Accounts > Passkeys / a
  security key).

<br clear="right">

<img src="img/security.png" width="240">

## Status bar

![status bar](img/statusbar.png)

At the top of every screen.

- Left: **Wi-Fi** (`...` connecting, `!` no internet, `AP` the device's own
  access point), **Bluetooth** (`...` no host connected, `pair` the pairing
  window is open), **SD card**, the **sync** with the server (the two
  arrows alone: in sync; with an up arrow: changes to send or to take; `!`:
  waits for you, see *Sync* below; `off`: not registered), a **download arrow** (a newer firmware on
  the server, see *Server* below). Something that is off is not shown.
- Right: the time (once the clock is set), the battery with its charge
  (a lightning bolt: charging).
- The second line (on the password list only) says what a tap in each
  quarter of a record does: type the user, type the password, show the
  password, type the TOTP code.

## Passwords

<img src="img/list.png" width="240" align="right">

The main screen: the records in your order, 6 a page.

- A record: the site with its TOTP code (when it has one, new every 30 s),
  the user, the password hidden.
- Tap a quarter of the record (see the status bar's second line): **user**,
  **pass**word, **show** the password (20 s; a tap hides it), **TOTP** code.
  Typing needs a connected Bluetooth host (see below); the text is typed
  where the cursor is.
- Pages: the tabs at the bottom, or Left / Right; Home: page 1.
- Records are added, edited, deleted and ordered on the web site (below).
- A swipe **down** from the top opens Settings; a swipe **up** from the
  bottom opens the FIDO2 keys; a swipe **right** (left to right) the
  password generator.

<br clear="right">

## Password generator

<img src="img/generator.png" width="240" align="right">

A swipe right on the password list; the back arrow, a swipe left or Home
pressed twice closes it. One password of words, as
[merlokk.com/password-generator](https://merlokk.com/password-generator/)
makes them (the same word lists, in the firmware; the hardware random
number generator).

- **Type** (the bar at the bottom, **Right**, or **Home** pressed once) types
  it on the connected Bluetooth host; **New** (or **Left**) draws another.
- Under it: its strength (bits) and length, then the choices: *Words* (3 to
  12), *List* (EFF 7772 words, BIP-39 2048, SLIP-39 1024), *Separator*
  (`-` `.` `_` space, none), *First 3 letters only*, *Capitalize*, *Add a
  digit*, *Add a symbol* (`!@#$%&*?+=`). A change draws a new password and
  is kept on the device.
- Nothing is stored: the password is gone when the screen closes.

<br clear="right">

## Settings

<img src="img/settings.png" width="240" align="right">

A swipe down from the top quarter of the screen. The back arrow, a swipe up
or Home closes it. The **?** in its title opens Help: what the Power button,
the other buttons and the swipes do on the list, the generator, FIDO2's
prompt and dialogs.

<img src="img/help.png" width="240" align="right">

- **Frontlight**: the switch, Level and Warmth.
- A row per page with its summary, in two pages (Left / Right or the bar at
  the bottom): Wi-Fi (and the web site), Bluetooth, Server, Security (the
  passwords' and the passkeys' stores, the PIN), USB, Display (the
  touchscreen's calibration), Power; then Date & time, About (versions,
  firmware from the SD card's `firmware.bin`, Restart).

<br clear="right">

### Bluetooth

<img src="img/bluetooth.png" width="240" align="right">

- The switch, the state, the device's name.
- **Paired hosts**: a tap: *Use only this host* / *Let any paired host in*,
  *Forget*.
- **Pair a new host**: opens a 60 s window. On the computer or phone:
  Bluetooth settings, add a device, pick the device's name, then type the
  number the device shows. One pairing gives both the keyboard and the
  FIDO2 key.

<br clear="right">

### Wi-Fi

<img src="img/wifi.png" width="240" align="right">

Wi-Fi is needed for the web site and the clock (time sync).

- The switch and the state (the IP address when online).
- **Mode and access point**: client, the device's own access point, or
  both; the access point's name, password and channel; the hostname.
- **Web site**: below.
- **Saved networks**: a tap: *Connect* (tried first), *IP address* (DHCP
  or static), *Forget*.
- **Add a network**: a scan; a tap joins it (the password on the screen
  keyboard). *Other...*: a hidden network.

<br clear="right">

### Web site

Settings > Wi-Fi > Web site.

<img src="img/web.png" width="240" align="right">

- The address and its QR code: open it on a computer or a phone in the same
  network.
- *Runs*: off / on / only on the device's access point. *Changes from the
  site*: off makes the site read-only. *Login*: a user and a password for
  the site (without it anyone on the network may open it).

The site has the passwords (below), the FIDO2 keys, Wi-Fi and the device
settings. Settings changed there are kept until the device restarts unless
saved.

## Server and sync

<img src="img/server.png" width="240" align="right">

Settings > **Server**: the authentication server (`auth.merlokk.com`). It
keeps an encrypted copy of the passwords and the FIDO2 keys, so devices with
the same seed phrase share them. The server cannot read them: it has neither
the PIN nor the phrase.

- The lines: registered, connected, the clock against the server's (from
  15 s off *bad*, from 60 s *critical* for TOTP), signed in, the last status,
  the TOTP code to sign in to the server's site with.
- **Register**: open a registration window on the server's site first, then
  type your e-mail. A new key and TOTP secret replace the old ones.
- **Sync**: the state of the copies, below. **Configure**: how often.
- **Firmware**: the firmware the server offers, newest first (*running*,
  *new*, *offered*); **Check the server** looks again. Tap one to install it
  (hold 4 s): downloaded, checked, then the device restarts into it; if it
  does not start, the running one comes back.

<br clear="right">

<img src="img/server-config.png" width="240" align="right">

### Configure

A row per interval with its value; a tap lists the choices (*Never*, every
minute, 10 or 30 minutes, every hour), a tap on one keeps it.

- **Status report**: how often the device tells the server its firmware,
  battery and radios.
- **Sync**: how often the copies are compared besides the automatic times
  (at the start, right after every change, after the PIN). *Never*: only
  *Sync now*.

<br clear="right">

### Sync

<img src="img/sync.png" width="240" align="right">

- **Passwords**, **Passkeys** (the FIDO2 keys): *in sync* with the version,
  *changes to send*, *newer on the server: unlock* (taken once the PIN is
  in), *conflict*, *its PIN*, *failed* (*Last* says why; tried again in a
  minute).
- **Last sync**, **Automatic** (the Configure choice), **Last** (what the
  last sync did).
- **Other phrases**: copies on the account under another seed phrase. They
  never open here. *ours, moved: type that phrase*: the phrase was changed on
  another device, so give this one the new phrase too. *another device's
  phrase*: a device set up with its own phrase. *ours, an old phrase*: old
  copies from before this device's phrase changed.
- **Sync now**: compares at once.

When only one side changed since the last sync, it goes to the other on its
own. When it cannot, the automatic sync stops and the store waits for you
(`!` in the status bar).

<br clear="right">

<img src="img/sync-conflict.png" width="240" align="right">

**A conflict**: this device and another one both changed the store since
the last sync, or the server's copy is damaged.

- **Keep mine**: this device's copy goes to the server and replaces the
  other one there. The other device takes it at its next sync.
- **Take server's**: the server's copy replaces this device's. **Changes
  made here since the last sync are lost.** Several copies on the server
  under this seed phrase (*N other stores: pick one*): it opens **Which
  copy?**, each with its version, when it was sent and from which device;
  tap the one to take.

The server keeps the last 20 copies of each store.

<br clear="right">

<img src="img/sync-pin.png" width="240" align="right">

**Another PIN**: the PIN was changed on the other device, so the server's
copy opens only with that PIN.

- **Type its PIN**: the copy is taken, and **this device's PIN becomes that
  one** (the other store is re-encrypted with it). A wrong PIN counts as a
  wrong try, as on the PIN pad.
- **Keep mine**: this device's copy, with its own PIN, replaces the server's.

<br clear="right">

## Firmware update

Open the site, then **Device** > **Firmware update**. The device must be
unlocked (PIN) and *Changes from the site* on.

The file is the release's `esp32-authenticator-x4pro-<version>.bin` (X4 Pro)
or `esp32-authenticator-sticky-<version>.bin` (reTerminal Sticky).

- **From this computer**: choose the `.bin`, tap **Upload and install**
  twice.
- **From the SD card**: copy the file to the card's root as
  `firmware.bin`; the page shows its version and check; tap **Install
  firmware.bin** twice.

While it writes, the device's screen shows a window with the version and a
progress bar; nothing can be tapped until it ends. A file for another device or firmware, or a damaged one, is refused and
nothing changes. The device restarts into the new firmware; if it does not
come up and stay up for 30 s, the next restart brings the old one back. The
page then shows *rolled back*.

<br clear="right">

## Passwords on the web site

Open the site, then **Passwords**. A locked device asks for the PIN first.

- Top: **Add a record**, **Sort A to Z**, **Lock**, then **Find** (by site
  or user).
- A record: its number on the device, site / user, then the buttons:
  **⇈** to the top, **↑** up one, **↓** down one, **⇊** to the bottom,
  **×** delete (tap twice).
- Below it: password set or not, when it was changed, the TOTP code, and
  the edit fields. A password or TOTP box left empty keeps the old value.
  Passwords are never sent back to the browser.
- Every change is written to the device at once.

## FIDO2 / U2F keys

<img src="img/fido.png" width="240" align="right">

A swipe up from the bottom quarter of the password list (or Settings >
Security > Passkeys > *Show the keys*).

- The keys by site: the site, the account, when it was made, the
  algorithm, *resident* (a passkey) or not.
- Left / Right or the bar at the bottom flip pages; the number at the top is
  how many keys there are.
- **Delete**: swipe a key to the left, tap the trash can, then hold
  **Yes** for 4 s (*No*, Right or Home x2 cancels).

<br clear="right">

<img src="img/fido-delete.png" width="240">
<img src="img/fido2-settings.png" width="240">

Settings > Security > **Passkeys** (the FIDO2 / U2F page): the state, the keys, the FIDO2 PIN and its
tries, *Reset FIDO2* (held 4 s: **every key and the FIDO2 PIN erased**).

### Signing in

<img src="img/prompt.png" width="240" align="right">

When a site asks for the key, the device shows what is asked (create a key,
sign in, U2F), the site and the account(s).

- **Left** or **Home** pressed once: allow. **Right** or **Home** pressed
  twice: reject. A FIDO2 reset: hold Left or Home 5 s.
- Nothing pressed: the request times out on the computer.
- FIDO2 works only while the device is on and unlocked: not while it is
  off (the idle timer turns it off), and not after a restart until the PIN
  is typed.

<br clear="right">

## Power, frontlight, reset

<img src="img/display.png" width="240" align="right">

- **Power button**: twice: frontlight on / off; three times: off and
  locked (the PIN at the wake); held: off. Power wakes the device.
- Off, the screen keeps a random picture from the card's `wallpapers`
  folder; with none there, "ESP32 Authenticator", the version, "Off.
  Power turns it on." and an arrow to the Power button.
- **Charging**: USB-C; the status bar shows the bolt.
- Settings > **Power**: the battery; *Power off after* (and on USB power);
  *Power in sleep* (*off* saves the battery but forgets the PIN); *Power
  off*.
- Settings > **Display**: *Light off after* (and on USB power);
  *Wallpaper* (grey or black & white); *Fast refreshes* (how many quick
  redraws before a full one with a flash that clears the ghosts; *Always
  full*) and *Full refresh from* (a change this big is redrawn fully anyway;
  *Never*), also on the site (Settings > Screen); *Touchscreen*
  (calibration: tap five crosses).
- Settings > **USB**: *USB port*: *Serial/JTAG (debug)*, *Serial
  port*, or *Serial port + FIDO2* (the key over the USB cable too), at once
  and kept; or *SD card reader* for a while: the card is a drive on the
  computer until you eject it there (or unplug the cable, or *Finish* on
  the screen), then the port is as before; the vault locks, the PIN after.
- **Frontlight**: Settings, at the top (switch, Level, Warmth). It goes off
  after *Light off after* and comes on again at a touch or a button.
- **Reset** (the small button on the top edge, on the right): restarts the
  device, e.g. when it does not answer. Nothing is lost; the PIN is asked
  again.

<br clear="right">

## reTerminal Sticky

The same screens and settings, with these differences:

- Buttons: **Up** and **Down** do what Left and Right do, **Power** as on the
  X4 Pro, **Reset** in the small hole. No Home key: what Home does here is
  done by the back arrow, a swipe, Up (allow) or Down (reject).
- No frontlight: Settings has no frontlight block and Display no *Light off
  after*; Power x2 does nothing.
- USB-C charges and carries the service console only: no FIDO2 over the
  cable and no SD card reader, so Settings has no USB page (and fits on one
  page). FIDO2 works over Bluetooth.
- Two beeps when a site waits for the key's button.
- Bluetooth name: *ESP32 Auth Sticky* (the X4 Pro: *ESP32 Auth X4Pro*).

## The SD card

| Path | What |
|---|---|
| `.authenticator/vault.bin` | the passwords (encrypted: the PIN and the seed phrase) |
| `.authenticator/fido.bin` | the FIDO2 / U2F keys (encrypted the same way) |
| `wallpapers/` | PNG pictures for the power-off screen |
| `firmware.bin` | a firmware update, when you put one there (see above) |
| `Books/`, `Fonts/`, `XTData/`, `XTCache/` | the stock reader firmware's; not used |

- Without a card there are no passwords and no FIDO2 keys.
- Copy `.authenticator` to keep a backup; it is useless without the PIN
  and the seed phrase. The phrase is not on the card: keep the words written
  down, or the backup cannot be opened on a new or wiped device.
  Do not edit or delete these files while the device is on.
- Taking the card out locks the passwords and the FIDO2 keys at once (the
  X4 Pro notices within 5 s); put it back and type the PIN.
- The device's settings (`config.json`) are in its own flash, not on the
  card.
