# kindle-comic-frame

A picture and message frame for a jailbroken Kindle Paperwhite 2 (TDLib,
FBInk). Start with `README.md`.

- This repository is public. Private notes (the device's addresses, Wi-Fi
  names, server names, the log of what was verified when) belong in
  `CLAUDE.local.md`, which is not tracked; read it when it exists.
- Never commit: `.env`, `ssh_config`, anything under `build/` (keys for
  remote maintenance, recordings, screenshots), and no pictures, comics,
  photos or other material whose rights belong to someone else.
- Code: `app/main.c` (loop, touch, TDLib thread, control FIFO, replay),
  `app/model.c` (chats, messages, selection), `app/screens.c` (all screens
  and tap actions), `app/canvas.c` (drawing, fonts, orientation),
  `app/i18n.c` (texts: `T("German text")`, one row per text with all five
  languages), `app/*.sh` (device scripts).
- After a change: `./dev run ./build-app && tests/run`. A new text needs a
  row in `app/i18n.c`. The device scripts run under BusyBox 1.17 ash.
- Test on the device before claiming anything about touch, light, Wi-Fi or
  boot behaviour.
