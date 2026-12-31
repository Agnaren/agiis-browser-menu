Agii's Browser Menu 1.0.1
A GTA VI mod menu on your phone or computer, and on a Flipper Zero if you have one.
Story mode only.

Mods can fail or crash the game. Make a new save first.

YOU NEED
  GTA VI story mode (build 1.0.2.1) with ViceHook 0.33 or newer already working.
  Windows 10 or 11, and a phone with a normal web browser.

INSTALL
  1. Close the game.
  2. Copy what is inside "mods" into your own "mods" folder, the one with ViceHook.dll.

PLAY
  1. Open AgiisBrowserMenu\ViceLink.exe. Windows may ask about the firewall: allow private networks only.
  2. Phone or other computer on the same Wi-Fi: scan the QR code, or type the address and the PIN.
     No QR code? Make the window wider.
  3. Start the game and get in a car. Keep that window open.
  Next time the phone connects by itself. Press P to pair another phone.

  On a computer: open the same address in its browser. On the gaming PC itself, http://localhost:8765 works too.
  A radio station that another mod added shows as a number. Turn it on, then type its name on the Radio page.
  Cheats: off until you turn them on in Settings.

FLIPPER ZERO (optional)
  Not needed. No Flipper? Skip this and ignore the "Flipper (optional)" folder. Everything else works without it.
  1. Official firmware 1.5.1: use agii_live.fap from "Flipper (optional)\Official".
     Momentum mntm-012: use the one from "Flipper (optional)\Momentum".
     Copy it to SD Card/apps/Tools with qFlipper, then close qFlipper.
  2. Open Apps > Tools > ViceLink Pocket on the Flipper and connect the USB cable. ViceLink shows when it is connected.
  Left and right change channel. Hold OK for quick actions: they need "Use cheats" in Settings. Hold Back to exit.
  Exit the app before you use qFlipper again.

LIVE LOG
  Press L in ViceLink. 0 shows everything, 1 Flipper, 2 Browser, 3 In-game. W shows only warnings and errors.
  "Accepted" means the mod took the command. The game can still ignore it.

FINDING THINGS
  Six places in the menu: Home, Vehicle, Player, World, Troll and Settings. Each has small tabs at the top.
  The magnifying glass finds any option by name.

CARS, PLANES, BOATS AND MORE
  The app shows what you are in and the buttons that fit it.
  Convertible: tap the roof on the drawing. Plane: tap it to move the wheels. Boat: tap it for the anchor.
  Flying (Player > Moving, or Vehicle > Cheats) is steered in the game: W A S D or the left stick.

CUSTOMIZE YOUR CAR
  Open Vehicle > Garage while you sit in the car: colors, rims, body parts, wraps, performance. It lists only what
  that car can use. "Back to original" undoes everything the menu changed on it since the game started.

MY CARS (Vehicle > Garage > My cars)
  Every car you get into is saved by itself. Jason and Lucia each have a tab: choose a main car there.
  Open a car to bring it to you, control it from outside, put its look on your car, or share it.
  Bringing or calling a car needs cheats, and you have to be on foot.
  Share: copy the code or save it as a file. Your friend adds it under "Imported car settings".
  Radio from outside: works while the engine runs and the game keeps the radio on.

UPDATING
  Close the game, press Q in ViceLink, then replace AgiisBrowserMenu.asi AND ViceLink.exe. They must be the same version.
  Keep the data folder, it has your settings, phones and cars.

PLAYER, WORLD AND SPAWN
  Turn on cheats in Settings. That unlocks Player, World, Troll and Vehicle > Cheats.
  Turning cheats off puts everything back to normal. Make a new save before you play with these.

STATS AND WEAPONS (Player > Stats, Player > Weapons)
  Stats: training, weight, muscles, health, stamina and criminal profile for Jason and Lucia, their relationship, and money.
  These stay in your save. "Back to how it was" undoes a character's stats until you close the game. It doesn't undo
  the relationship or money. A new body shows after you switch character, or save and load.
  Weapons: a list of 116. "Yours" means the character you play has it.

STORY (World > Story)
  1. Save your game, then press "Make a save copy". Missions stay locked until you have done that.
  2. Tap a mission. "Skip this mission" finishes one that is on offer now. "Skip it when it comes" waits for one that
     starts by itself. "Jump the story here" moves the whole story: your cash goes to $0 and older progress is lost.
  3. To undo it, pick a copy under "Go back to a save copy" and restart the game.

LET FRIENDS TROLL YOU (Troll > Friends)
  1. Turn on "Friends can troll me". "Allow the rough ones" adds fire, explosions, police, attackers, tornado and meteors.
  2. Press "Make a friend link" and send it. It works for one hour and for up to 10 friends.
     Friends outside your home need internet access, see below.
  Friends only get the troll buttons, one press every 3 seconds. They can't reach your car, cheats or settings.
  Turn the switch off to stop every prank at once. Closing the window removes all friends.

AWAY FROM HOME (optional, off at first)
  Press I in its window, then use ONE of these two ways. T switches the QR code between them.

  A. Port forwarding: nothing to install, works for every friend.
     1. In your router, forward TCP port 8775 to the PC address the window shows.
        NEVER forward port 8765. That one is for your home only.
     2. The window warns you if a second router is in the way, or if your internet provider shares one address
        between homes (CGNAT). Then forwarding can't work until they give you a public IPv4 address.
  B. Tailscale (tailscale.com): works without router settings, also with CGNAT.
     Install it on this PC and on the phone, and sign in with the same account on both.
     Friends only get in if they are in your Tailscale network.

  Then turn off the phone's Wi-Fi and scan the QR code. It works once, for 10 minutes; press P for a new one.
  To pair at home, type the address and the PIN instead.
  The browser warns about the certificate, because your own PC made it. Continue, then save the page.
  Press I again to turn it off when you don't need it.
  To find your public address, the program asks a server of Cloudflare or Google, only while internet is on.

IF SOMETHING IS WRONG
  Page doesn't open      Same Wi-Fi? Is its window open? Did you allow it in the firewall?
  "Game paused"          The game stops all mods while it is paused. What you press then happens when you go back.
  "Game not running"     Is AgiisBrowserMenu.asi in the mods folder?
  Lost or sold a phone   Press U in its window. It unpairs all phones.

REMOVE
  Close the game and the window. Delete AgiisBrowserMenu.asi and the AgiisBrowserMenu folder from "mods".

Made by Agnar. Free to use, change and share under the MIT License: AgiisBrowserMenu\LICENSE.txt
Made with ViceHook and code from Kerosene. Their licenses: AgiisBrowserMenu\THIRD-PARTY.txt
