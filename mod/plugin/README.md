# The mod

Runs the phone's commands on your car and reports its state. Story mode only. It has no keys and no menu of its own.

**Without the PC program it changes nothing.**

**Stats, money and story** (`src/stats.h`, `src/story.h`, mission and weapon keys in `src/story_list.h`, their names in `app/story.js`): training is written only when exactly one
record per character is found and it still holds what was read. Missions are refused until a save copy was made in this session. Test builds use `test/fakes.h`.

**Player, world, spawning and pranks** (`src/fx.h`, names and limits in `shared/features.h`): all need cheats on. A setting goes back to normal
when it is turned off, cheats go off, the player switches character or the mod reloads. Pranks end by themselves.

**Vehicle kinds** (`shared/kinds.h`, else the game is asked), roof, landing gear, anchor and siren are in `src/plugin.cpp`; flying, water, gun effects,
tornado and riot in `src/more.h`.

**Files it adds:** `mods\AgiisBrowserMenu.asi` and `mods\AgiisBrowserMenu\settings.ini` (four switches: cheats, lock, engine and lights when you get
out; all start off). Delete both to remove it.

**Undone when a switch goes off, you change car, or the mod reloads:** speed limit, grip, power, indestructible, invisible,
signals, lights, the engine held off, a lock, police ignoring you. The limit and grip go back to the car's own values, so
another mod's tuning stays. Repairs, paint, parts and cleaning stay.

**Customizing** (`src/garage.h`, `src/parts.h`): the car's own part list comes from two game functions of build 1.0.2.1, checked byte by byte
first. The parts a car had before the first change are kept in memory for the last six cars, until the mod reloads.

**Build and check:** `build.cmd C:\short\folder`, then `python check.py C:\short\folder`. Neither touches the game.
