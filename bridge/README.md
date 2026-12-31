# ViceLink, the PC program

Open it and scan the QR code, or open the address it shows on your phone and enter the PIN. Keep the window open while you play.

| Key | What it does |
|---|---|
| L | Live log in its own window |
| P | New PIN, for one phone, 10 minutes |
| I | Internet access on or off (off at first, remembered) |
| T | QR code and links use port forwarding (normal) or Tailscale, remembered. Shown when Tailscale runs on this PC |
| U | Unpair all phones, and remove all friends |
| Q | Quit |

## From outside your home

1. Press **I** in its window.
2. In your router, forward **TCP port 8775** to the PC address the window shows. Never forward 8765.
3. Turn the phone's Wi-Fi off and scan the QR code: it holds your public address and a one-time secret. Or make a link at home in
   Settings > Away from home.
4. Accept the browser's certificate warning, then save the page.

It can't work if your internet provider shares one address between customers (often called CGNAT): port forwarding then has
nothing to forward. The window says so when it sees signs of that, or of a second router. The public address comes from a STUN server
(Cloudflare, else Google), asked only while internet access is on. If your public address changes, open the page at the new one and make a new link at home.

## Tailscale instead

For connections where forwarding can't work. Tailscale on the PC and the phone, same account, then **T**. Port 8775 is used there too.

## Friends

The Troll page makes a friend link: a code for one hour and ten friends. Each gets a key that is kept in memory only and reaches nothing but
the pranks marked 1 (or 2, when rough ones are allowed) in `shared/features.h`. One press per 3 seconds each, one per second together.

## Files

The `data` folder beside the exe: `settings.ini` (`homePort`, `internetPort`, `internet`, `publicAddress` for a name or address of your own, `tailscale`), `stations.txt` (the names you gave), `phones.txt` (hashes of the phones' keys) and
`certificate.der`. The certificate's private key is in Windows' key store, under your account.

`src/parts.txt` has the names of parts and slots, made by `make_parts.py` from Kerosene's data.

## Build and check

`cmake -S bridge -B C:/short/folder -G "Visual Studio 18 2026" -A x64`, `cmake --build C:/short/folder --config Release`, then
`python bridge/check.py C:/short/folder MOD_BUILD_FOLDER`. It can run beside the game.

`src/pocket.h` talks to the Flipper on its second USB port. `pocket=0` in `settings.ini` turns that off.
