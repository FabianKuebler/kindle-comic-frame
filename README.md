# kindle-comic-frame

A picture frame made from a jailbroken Kindle Paperwhite 2. It shows comic
strips, and when a message or photo arrives in a Telegram chat you picked, it
lies on top until you dismiss it. The frame only reads: it never sends
anything and never marks a message as read.

![The frame on its stand, the open box and the lid](docs/frame.jpg)

I built it as a Christmas present and wrote about it here:
[My Most Ambitious Christmas Present Runs on a 13-Year-Old Kindle](https://fabian-kuebler.com/posts/ambitious-christmas-present/).

This is one device's software, published as it is. It works, but there is no
installer; expect your AI agent to read the scripts ;)

## What is in here

- `app/`: the program (C, [FBInk](https://github.com/NiLuJe/FBInk),
  [TDLib](https://github.com/tdlib/td)) and the scripts that run on the
  Kindle. It replaces Amazon's interface at boot.
- `frame/`: the 3D-printable frame, stand and gift box as one OpenSCAD file
  plus STL files. See [`frame/README.md`](frame/README.md).
- `tests/`: 98 tests that run a laptop build of the same program and tap
  through every screen.
- `tools/`: cutting book pages into half strips, and remote maintenance.

![All printed parts](docs/parts.jpg)

## What is not in here

No comics, photos or drawings: the rights to the ones my frame shows are not
mine. The frame shows whatever PNG pages lie in its `comics/` directory
(`0000.png`, `0001.png`, …, up to 1024×758), plus `splash.png` and `logo.png`
at boot. The lid of the box is plain for the same reason. The welcome page
names the strip my frame was made for; change it in `app/i18n.c`.

## Build

You need a Linux computer with Podman, a jailbroken Paperwhite 2 (firmware
5.12.2.1.1) with USBNetwork, and your own Telegram API credentials from
<https://my.telegram.org> in `.env` (see `.env.example`).

Not in the repository: the koxtoolchain `kindle5` toolchain in `toolchains/`,
FBInk in `vendor/FBInk`, and the sources of zlib, OpenSSL, TDLib and Dropbear
in `vendor/src/`.

```sh
./dev image                  # build image
./dev run ./build-deps       # zlib, OpenSSL, TDLib for the Kindle (long)
./dev run ./build-app        # build/bin/kindle-telegram and a laptop build
tests/run
```

## Install

```sh
cp ssh_config.example ssh_config   # set the Kindle's address
./usb-up                           # address for the USB network link
KINDLE_HOST=kindle ./deploy        # upload binary and scripts, restart
```

The binary, scripts, fonts and your pictures go to `/mnt/us/kindle-telegram/`;
credentials, settings and the Telegram session to `/var/local/kindle-telegram/`.
The two `.conf` files in `app/` are upstart jobs for `/etc/upstart/`.

Changing a Kindle's boot path can leave it unable to start. Keep SSH working.
A file `/mnt/us/kindle-telegram-off` makes the Kindle boot into Amazon's
interface again. The kernel is never touched.

The stored Telegram session is full access to the account. It lives only
under `/var/local` on the device.

## Remote maintenance

Optional and off by default. While the owner has switched it on, the frame
opens a reverse SSH tunnel to a server you start for the occasion.
`tools/remote-prepare` creates the keys and a set-up script for that server,
`tools/remote-install` puts client and keys on the Kindle.

## Licence

MIT, see `LICENSE`. Bundled third-party parts keep their own licences:

- Fonts in `assets/fonts/` and `frame/fonts/`: Literata, IBM Plex Sans, Noto
  Emoji (SIL Open Font License 1.1) and DejaVu Sans (Bitstream Vera licence).
  The licence texts lie next to them.
- `third_party/cjson` (MIT) and `third_party/qrcodegen` (MIT).

The device binary links FBInk (GPL-3.0-or-later), TDLib (Boost Software
License 1.0), OpenSSL (Apache License 2.0) and zlib. A binary you pass on is
therefore under the GPL as a whole; this repository publishes source only.

Not affiliated with Amazon or Telegram.
