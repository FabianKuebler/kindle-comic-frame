# kindle-telegram

A picture and message frame made from a jailbroken Kindle Paperwhite 2. It
shows comic strips full screen, and when someone writes to you in a Telegram
chat you have chosen, the message or photo lies on top until you dismiss it.
The frame only reads: it never sends anything and never marks a message as
read.

It is a native framebuffer program (C, FBInk, TDLib) that replaces Amazon's
interface on the device. This is a personal project, built for one device as
a gift. It works, but there is no installer; expect to read the scripts.

## What it does

- **Comics** by default, one half strip per page. Tap the lower right for
  the next page, the lower left to go back. The position is remembered.
- **Telegram messages** from the chosen chats (per chat: off, everything, or
  photos only) lie on top as a pile, oldest first, with sender and time.
  Long texts get several pages. Only the cross at the top right dismisses
  the pile.
- **Front light**: a tap at the top centre toggles it. New messages can
  switch it on until they are dismissed.
- **Settings** (tap the top left): Telegram, Wi-Fi with a list of networks
  and an on-screen keyboard, lighting, orientation, language, reset.
- **Five languages**: German, English, French, Spanish, Italian.
- **First start**: the frame shows only a picture until someone taps it, then
  an assistant leads through language, Wi-Fi, the Telegram login by QR code
  and the choice of chats.
- **Remote maintenance** (optional, off by default): while the owner has
  switched it on, the frame calls a server you start on demand and opens a
  reverse SSH tunnel to itself.

## Pictures are not included

This repository contains no comics, photos or drawings. The frame shows
whatever PNG pages lie in its `comics/` directory, and `splash.png` /
`logo.png` as the boot and welcome pictures. Supply pictures you have the
right to use. `tools/extract-comics` cuts scanned book pages into half
strips for the landscape screen; it expects your own scans.

## Hardware and requirements

- Kindle Paperwhite 2 (758×1024, 8 bpp, front light), firmware 5.12.2.1.1,
  jailbroken, with USBNetwork for SSH. Other Kindles of that family will
  need changes (screen size, light, paths).
- A Linux computer with Podman for the cross build.
- Your own Telegram API credentials from <https://my.telegram.org> in `.env`
  (see `.env.example`). The session the frame stores is full access to the
  Telegram account: it lives only under `/var/local` on the device.

Changing a Kindle's boot path can leave it unable to start. Keep SSH working
and the kill switch in mind (a file `/mnt/us/kindle-telegram-off` makes the
Kindle boot into Amazon's interface). The kernel is never touched.

## Build

The toolchain and the libraries are not in the repository:

- `toolchains/`: koxtoolchain `kindle5` (release 2026.08)
- `vendor/FBInk`: FBInk (commit 886f25f)
- `vendor/src/`: zlib 1.4, OpenSSL 3.5.10, TDLib (commit ba53e6ae),
  Dropbear 2026.95

```sh
./dev image                  # build image (needs containers/Containerfile.base first)
./dev run ./build-deps       # zlib, OpenSSL, TDLib for the Kindle (long)
./dev run ./build-app        # build/bin/kindle-telegram and a host preview binary
./dev run ./build-remote     # optional: SSH client and server for remote maintenance
tests/run                    # tests against the host binary
```

The host binary `build/bin/kindle-telegram-host` has no TDLib: it replays a
recording and writes the screen to a PGM file, which is what the tests use.
The environment variables are listed at the top of `app/main.c`.

## On the device

- `/mnt/us/kindle-telegram/`: the binary, the scripts from `app/`, the fonts
  from `assets/fonts/` in `fonts/`, your pictures in `comics/`.
- `/var/local/kindle-telegram/` (mode 700): `env` with `TG_API_ID` and
  `TG_API_HASH`, the settings, the Telegram session.
- `app/kindle-telegram.conf` and `app/kindle-telegram-boot.conf` are upstart
  jobs for `/etc/upstart/`: the first starts the frame instead of Amazon's
  interface, the second draws a progress bar while booting.
  `app/emergency.sh` is a fallback for the jailbreak's boot hook.

```sh
cp ssh_config.example ssh_config   # then set the Kindle's address
./usb-up                           # address for the USB network link
KINDLE_HOST=kindle ./deploy        # upload binary and scripts, restart the app
./device-shot shot.png             # screenshot of the device
```

Taps can be sent over SSH for testing:
`echo 'tap 900 600' > /var/run/kindle-telegram-control` (landscape
coordinates, 1024×758).

## The frame

The 3D-printable picture frame, its stand and the gift box are in
[`frame/`](frame/README.md): one parametric OpenSCAD file and the STL files.

## Remote maintenance

```sh
tools/remote-prepare your.server.example   # once: keys and scripts in build/remote/
KINDLE_HOST=kindle tools/remote-install    # put client, server and keys on the Kindle
```

`build/remote/` then holds private keys and must be kept. To reach the
frame later: start a fresh Debian or Ubuntu server, run
`build/remote/server-setup.sh` on it as root (or pass it as cloud-init user
data), point the DNS name at it, and have the owner switch "Fernwartung" on.
Within five minutes `ssh -F ssh_config kindle-remote` works. The frame only
accepts a server with the prepared host key; key exchange is limited to the
post-quantum hybrids, keys to Ed25519. `tests/remote-e2e` runs the whole
path against a real OpenSSH server in a container.

## Licence

MIT, see `LICENSE`. Third-party parts in this repository keep their own:

- `assets/fonts/`: Literata, IBM Plex Sans and Noto Emoji (SIL Open Font
  License), DejaVu Sans (its own free licence); the licence texts lie next
  to the fonts.
- `third_party/cjson` (MIT), `third_party/qrcodegen` (MIT).

Telegram is a trademark of Telegram FZ-LLC; this project is not affiliated
with Telegram or Amazon.
