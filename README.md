<p align="center"><img src="docs/banner.webp" alt="Agii's Browser Menu. GTA VI in your browser and on your Flipper Zero"></p>

<p align="center">
  <img src="https://img.shields.io/badge/version-1.0.1-ff5aa8?style=for-the-badge&labelColor=160d2f" alt="Version 1.0.1">
  <img src="https://img.shields.io/badge/GTA_VI-story_mode-3fe0e8?style=for-the-badge&labelColor=160d2f" alt="GTA VI story mode">
  <img src="https://img.shields.io/badge/Flipper_Zero-optional-ff8e1a?style=for-the-badge&labelColor=160d2f" alt="Flipper Zero optional">
  <img src="https://img.shields.io/badge/Windows-10_%7C_11-9a6bff?style=for-the-badge&labelColor=160d2f" alt="Windows 10 and 11">
</p>

<p align="center">
  <a href="../../releases/latest"><b>Download</b></a> &nbsp;·&nbsp;
  <a href="#install">Install</a> &nbsp;·&nbsp;
  <a href="#vicelink-pocket">Flipper Zero</a> &nbsp;·&nbsp;
  <a href="#live-log">Live log</a> &nbsp;·&nbsp;
  <a href="#what-has-been-tested">What works</a> &nbsp;·&nbsp;
  <a href="../../issues/new/choose">Report a problem</a>
</p>

<p align="center">Control your car, your player and the world while you play.<br>Open the menu on a phone, tablet or PC. Nothing to install on your phone. A Flipper Zero is optional.</p>

<p align="center"><img src="docs/overview.webp" alt="The menu on a PC and a phone, next to ViceLink Pocket on a Flipper Zero"></p>

## In your browser

| Page | What you can do |
|---|---|
| **Home** | Live speed, trip, radio, health and money, with a skyline that follows the game's place, time and weather. Move the widgets and pin favorites. |
| **Vehicle** | Doors, windows, lights, hazards, engine, lock, radio and speed limit. Tap the car to open things. |
| **Garage** | Colors, rims, body parts, wraps and performance. Your cars are saved by themselves and can be shared with a code. |
| **Player** | God mode, training for Jason and Lucia, money, weapons, movement and teleport |
| **World** | Weather, time, gravity, traffic, spawning and story tools |
| **Troll** | Send friends a link and let them mess with your game. You choose what they can do. |

Planes, helicopters, boats and motorbikes get their own controls. Everything beyond the normal car controls stays locked until you turn on **Use cheats** in Settings.

<p align="center"><img src="docs/phone.webp" alt="Vehicle controls, a thunderstorm over Vice City, training and weather on a phone"></p>
<p align="center"><img src="docs/garage.webp" alt="The garage on a PC"></p>

## ViceLink Pocket

**Optional.** You don't need a Flipper Zero: the mod and the browser menu work fully without one.

<p align="center"><img src="docs/flipper.webp" alt="The dashboard of ViceLink Pocket on a Flipper Zero"></p>

A second dashboard and a controller for the **Flipper Zero**, over USB. It has 11 illustrated channels, including Dashboard, Radio, Weather, Highway, Flight and Wanted, and 32 quick actions.

<p align="center"><img src="docs/flipper-screens.webp" alt="City, radio, weather, highway, wanted and cheats screens"></p>

| Button | What it does |
|---|---|
| **Left / Right** | Change channel. On Radio: change station |
| **Hold Left / Right** | Open the channel deck |
| **Hold Up / Down** | Next or previous station from any channel, in a vehicle |
| **OK** | Turn the radio on, open the station list, or send the selected action |
| **Hold OK** | Quick actions: Me, Car, World and Fun |
| **Hold Back** | Exit |

The screen stays lit while the app is open.

**Works with official and Momentum firmware.** Each needs its own file, and both are in the download:

| Your firmware | Use the file in | Status |
|---|---|---|
| **Official** 1.5.1 | `Flipper (optional)/Official` | Built and checked for this version, not tried on a device yet |
| **Momentum** `mntm-012` | `Flipper (optional)/Momentum` | Used in the game |

If the Flipper says the app is outdated or doesn't match the firmware, you have the other file or another firmware version. For other firmware, [build it](flipper/README.md) with that firmware's SDK.

## ViceLink

The small PC program that connects everything. It shows a QR code for your phone and tells you when the game and your Flipper are connected.

<p align="center"><img src="docs/vicelink.webp" alt="ViceLink with the game, a phone and a Flipper connected"></p>

### Live log

Press **L** to follow every command as it happens. Each line shows whether it came from the **Flipper**, the **Browser** or the **game**, with warnings and errors in their own colors.

<p align="center"><img src="docs/live-log.webp" alt="The live log with color-coded events"></p>

<sub>The pictures use sample data. The Flipper is a rendering with the app's own screens.</sub>

## Install

Everything is in one zip. The PC part is all you need.

### PC

**You need** GTA VI story mode, build 1.0.2.1, with [ViceHook](https://github.com/0x000NULL/vicehook) 0.33 or newer already working, on Windows 10 or 11.

1. Download `AgiisBrowserMenu-1.0.1.zip` from [Releases](../../releases/latest), unzip it and close the game.
2. Copy what is inside `mods` to your own `mods` folder, the one with `ViceHook.dll`.
3. Open `AgiisBrowserMenu\ViceLink.exe`. If Windows asks about the firewall, allow **private networks** only.
4. Scan the QR code with a phone on the same Wi-Fi, or type the address and PIN. On the gaming PC, open `http://localhost:8765`.
5. Start the game. Keep ViceLink open while you play.

Windows may warn about an unknown publisher, because the program isn't signed.

### Flipper Zero (optional)

**No Flipper? Skip this part** and ignore the `Flipper (optional)` folder. Nothing in the menu needs it.

**If you have one, you need** the PC part above, an SD card in the Flipper, a USB **data** cable and [qFlipper](https://flipperzero.one/update).

1. Pick the file for [your firmware](#vicelink-pocket): `agii_live.fap` from `Flipper (optional)/Official` or `Flipper (optional)/Momentum`.
2. Connect the Flipper and copy the file to `SD Card/apps/Tools` with qFlipper.
3. Close qFlipper. It can't share the USB connection with the app.
4. Open ViceLink on the PC.
5. On the Flipper, open **Apps > Tools > ViceLink Pocket**, with the cable connected.
6. Start story mode. ViceLink shows **ViceLink Pocket connected** and the Flipper shows your game.

The quick actions need **Use cheats**, in the menu's Settings. Hold **Back** to exit the app before you use qFlipper again.

**Not connecting?**

| The Flipper shows | What to do |
|---|---|
| **USB / Start ViceLink** | Open ViceLink on the PC. The first time, give Windows a moment to set up the new USB port. Then reconnect the cable with the app open, or try another data cable. |
| **USB busy, Close qFlipper** | Close qFlipper and anything else that uses the Flipper's USB. Exit the app and open it again. |
| **Waiting for story mode** | The connection works. Load story mode and leave the pause menu. |
| **Artwork unavailable** | Copy the `.fap` to the SD card again. |
| **A message about the app or firmware version** | Use the file for your firmware, or update to the version in [the table](#vicelink-pocket). |

## What has been tested

**Make a new save before you use it.** Mods can fail or crash the game.

| Status | What |
|---|---|
| **Used in the game** | Car controls, radio, repair, speed limit, boost and jump, live weather, and the Flipper connection with radio and god mode |
| **Passes automated tests, not confirmed in the game** | Headlights and hazards, training changes, single weapons, story tools, most vehicles other than cars, and many Player, World and Troll options |
| **Unreliable** | Opening a convertible's roof while you stand outside the car |

> [!WARNING]
> Stats, money, weapons and story changes stay in your save. Make a save copy on the Story page before you skip missions.

> [!NOTE]
> The Story page lists mission names, so it has spoilers.

If something fails, [open an issue](../../issues/new/choose) with the button's name, what happened and the matching lines from the live log. Remove addresses, codes and names first.

## Playing away from home

Internet access is off until you press **I** in ViceLink. Then use one of these:

- **Port forwarding:** forward TCP port **8775** in your router. Never forward 8765, that one is for home only.
- **Tailscale:** works without router settings. Press **T** to switch.

New devices can only pair at home or with a one-time link. The connection is encrypted with a certificate your own PC makes, so the browser shows a warning. No outside security expert has checked this, so turn internet access off when you don't need it.

## Build it yourself

<details>
<summary>Steps, tests and folders</summary>
<br>

You need Visual Studio 2026 with C++, CMake 3.21 or newer and Python 3. The Flipper app needs [uFBT](https://pypi.org/project/ufbt/) with the SDK of your firmware: see [flipper](flipper/README.md).

```
cmake -S mod/plugin -B C:/abm/mod -G "Visual Studio 18 2026" -A x64
cmake --build C:/abm/mod --config Release
cmake -S bridge -B C:/abm/pc -G "Visual Studio 18 2026" -A x64
cmake --build C:/abm/pc --config Release
python pack.py C:/abm/mod C:/abm/pc
```

Tests, which never touch the game:

```
python mod/plugin/check.py C:/abm/mod
python bridge/check.py C:/abm/pc C:/abm/mod
```

`node preview-server.mjs` shows the app with a pretend car at `http://localhost:8799`.

| Folder | What's in it |
|---|---|
| `app` | The web app |
| `bridge` | ViceLink, the PC program |
| `flipper` | ViceLink Pocket |
| `mod/plugin` | The mod |
| `mod/sdk` | ViceHook's SDK and simulator |
| `shared` | What the mod, ViceLink and the Flipper have in common |

`CarLink` is the project's old internal name. It is still used inside the code.

</details>

## License

Made by **Agnar**. Free to use, change and share under the [MIT License](LICENSE), as long as the license and copyright notice stay with it. The parts from other projects, listed below, keep their own licenses.

## Credits

Uses code and lists from [ViceHook](https://github.com/0x000NULL/vicehook), [Kerosene](https://github.com/ACDevkit/Kerosene) and the GTA VI NativeDB. Their licenses are in [THIRD-PARTY.txt](mod/plugin/THIRD-PARTY.txt).

This is a fan project with no game files. It isn't connected to or approved by Rockstar Games, Take-Two Interactive or Flipper Devices. Their names are their own trademarks.
