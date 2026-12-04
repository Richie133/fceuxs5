**fceuxs5 1.2**

- **Cheats, found for you.** About 43,000 cheats for 2,180 NES games are built in, from the libretro-database collection. fceuxs5 recognises your game from the ROM's checksum, so it works even if the file has an odd name. In a game, press **L3 + R3** and choose **Cheats**. Press ✕ to turn a cheat on or off, and it takes effect at once. Press △ to turn them all off.
- **Your own codes.** Add Game Genie (6 or 8 letters), Pro Action Replay (8 hex digits) or raw `AAAA:VV` codes. Join several with `+`. What you turn on is remembered for each game.
- **Fix: ROM hacks with a different name are found now** (issue #1). A BPS or UPS patch made for your ROM is used even when its file name doesn't match the game's. This works beside the game or in `/data/fceuxs5/patches/`. The only patch in a folder that holds one game is used too. If a patched game still crashes, please send the files in `/data/fceuxs5/logs`.

**Install or update:** in the app, go to Settings → Updates. Or unzip `fceuxs5-v1.2-PPSA51855.zip` into `/data/homebrew/`, or send `fceuxs5-v1.2.elf` to your ELF loader (port 9021).
