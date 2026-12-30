# Pebblekin

An original one-button virtual pet for the Heltec WiFi LoRa 32 V4 and V3. Little dinosaurs hatch, grow, train, battle, meet pets on other boards and one day go home to the hills.

## Screenshots

| | | |
|:-:|:-:|:-:|
| ![Title screen](docs/title.png)<br>Title screen | ![A new hatchling](docs/hatch.png)<br>A new hatchling | ![Home, dressed up at the beach](docs/home.png)<br>Home, dressed up at the beach |
| ![The one-button menu](docs/menu.png)<br>The one-button menu | ![Hop mini-game](docs/hop.png)<br>Hop mini-game | ![Boss battle](docs/boss.png)<br>Boss battle |
| ![Finding pets on other boards](docs/meet.png)<br>Finding pets on other boards | ![Two boards against a giant](docs/giant.png)<br>Two boards against a giant | ![Listening to nearby meshes](docs/mesh.png)<br>Listening to nearby meshes |
| ![A gift from the mesh](docs/gift.png)<br>A gift from the mesh | ![Dino album](docs/album.png)<br>Dino album | ![Trophies](docs/trophies.png)<br>Trophies |

## Controls (PRG button)

- **Press**: next item, or jump / strike / block in the mini-games
- **Hold** (about half a second): choose
- **Hold with no menu open**: warm the egg, or pet your creature

## Life

| Stage | Lasts |
|---|---|
| Egg | 3 minutes, less if you warm it |
| Baby (3 kinds) | 1 hour |
| Child (6 kinds) | 1 day |
| Adult (15 kinds) | 7 to 10 days, longer with good care |

The LED blinks when it needs you: hungry, sad, ill, messy, or the light is on at bedtime (21:00 to 07:00). Ignoring a call for 20 minutes is a slip-up. Slip-ups, power, wins and weight decide the adult. Use Settings > Pause when you are away. Half a day unfed while awake, or 18 hours ill, turns it to stone.

## Meeting other pets

**Attach the LoRa antenna to both boards first.** Transmitting without one can damage the radio. Then choose **Meet > Look for pets** on both boards. Nearby pets appear with their power and signal bars. Hold on one to pick **Say hello** (both pets get a friend and a better mood), **Battle**, **Make an egg**, **Give a gift** or **Fight a giant**. Meeting stops after 3 minutes.

### Battles between boards

The other player gets a question they can accept or turn down. Each of up to 6 rounds you strike, then block, and both boards swap results and show the same fight. The first to run out of health loses; after 6 rounds the healthier pet wins. Only children and adults that are awake, well and have 15 energy can fight. If one board leaves, nobody wins or loses.

### Gifts and giants

- **Give a gift** sends a snack from your supply, or a copy of the hat or place you are using.
- **Fight a giant** puts both pets on the same side against one big dinosaur. You strike and block at the same time as your friend, and you win or lose together. Winning adds power and a prize for both.

Radio: LoRa at 917.0 MHz, 500 kHz wide, SF10, for the 902-928 MHz band in the US and Canada. Do not use it where that band is not allowed.

To stay out of the way of Meshtastic and MeshCore it:

- sits 1.5 MHz clear of every default channel they use in the US and Canada (`tools/channel_plan.py` works this out and the tests enforce it)
- uses its own sync word, so their radios do not treat its packets as theirs
- listens before every send and waits if the channel is busy
- sends about 0.1 s at low power every 1.5 to 3 seconds, or about once a second while greeting, battling or sending something, and only after you choose Meet

Mesh gifts, below, tune to the meshes' own channels but only ever receive.

The band is shared, so a mesh that someone has moved onto 917 MHz by hand could still overlap.

## Gifts from the mesh

**Meet > Mesh gifts** listens for MeshCore and Meshtastic traffic passing by. When something is heard, a parcel drops for your pet: a snack, a toy, a cheerful hello, or now and then a hat or place.

- It never transmits, so nodes on the mesh cannot tell it is there. The tests check this.
- It does not decrypt or read anything. It looks only at the part of a packet that travels in the clear, and keeps a fingerprint in memory to ignore repeats.
- From MeshCore, only direct and channel messages count. Meshtastic keeps the kind of packet encrypted, so anything counts, including positions and telemetry.
- The farther a message has come, the better the odds. From close by, about 1 gift in 4 is a toy or a parcel with a hat or place; from 6 or more hops away, about 3 in 4. The screen shows the hops. Hops are not miles, but they are the only distance a packet shows openly. MeshCore messages sent along a known route do not show how far they have come, so they get the close-by odds.
- The radio can hear one mesh at a time, so it takes turns, 15 seconds each. The screen shows which. It misses what is sent during the other one's turn.
- Gifts are at least 10 minutes apart, up to 8 a day from both together. One waits at a time, and the LED blinks until you open it. A gift that comes at night opens in the morning.
- The screen turns off as usual while it keeps listening. It stops after 2 hours, when all 8 are found, or when you hold the button. The board stays awake the whole time, so this uses far more battery than normal play.

| US and Canada settings | Frequency | Bandwidth | SF |
|---|---|---|---|
| MeshCore | 910.525 MHz | 62.5 kHz | 7 |
| Meshtastic LongFast, its default | 906.875 MHz | 250 kHz | 11 |

If your local mesh uses others, change the `MESH_` or `TASTIC_` values in `src/main.cpp`, and the matching check in `tools/channel_plan.py`.

## Dinosaurs and coats

There are 30 dinosaurs: 24 you can raise and 6 wild ones to battle. Each egg also has a coat, which shows on the shell and stays for life. There are 10 everyday coats, and Shadow is the rare one, about 1 egg in 20. Four more only turn up at certain times of year, on about half of the eggs started then:

| Coat | When |
|---|---|
| Frost | December 20 to January 5 |
| Bloom | April 1 to 14 |
| Sunny | July 1 to 14 |
| Ember | October 24 to November 3 |

| Raised like this | Adult |
|---|---|
| 3 slip-ups or fewer, power 40+, 5+ wins | Prismaw, Garnox or Opalisk |
| 3 slip-ups or fewer | Micaneck, Willowback or Feldspire |
| More slip-ups, power 30+ | Basalhorn, Shaleram or Gneissaw |
| More slip-ups, weight 25+ | Bouldoze, Loambelly or Tarnback |
| Anything else | Slateback, Rubblefin or Crookneck |

The egg and every dinosaur in every coat:

![All dinosaurs and coats](docs/coats.png)

## Personalities

| | Good at | But |
|---|---|---|
| Brave | hits harder, better finds | gets bored sooner |
| Lazy | more health, recovers energy faster | slow on trips |
| Greedy | meals cheer it up, finds more snacks | hungry sooner |
| Shy | easier blocks, stays content longer | keeps to itself |

## Wild battles

After three wins, wild dinosaurs start to fight in different ways: speedy, sneaky (it hangs back, then darts in) or reckless. After five, the strike target moves around. Every sixth battle is a boss with more health and harder hits; beating it gives power and a prize.

## Expeditions

**Explore** sends a child or adult out for 30 minutes, 1 hour or 2 hours. It needs 25 energy and must be home by 21:00. It needs nothing while away, then returns with snacks, one of 8 toys, a story or extra power; farther places tend to give better finds. The LED blinks when it is back. Snacks are in the Feed menu, and owning a toy makes playing more fun. Snacks and toys are kept for your next pet.

## Eggs from friends

Two adults can choose **Meet > (a pet) > Make an egg**. If the other player agrees, both boards get their own egg, which hatches as your next pet. Coat and personality usually come from one parent or the other, with a small chance of a surprise, and some of the parents' power is passed on. You can hold one egg at a time.

## Book

- **Dino album**: every dinosaur and coat you have raised, and every wild one you have beaten
- **Friends**: every pet you have greeted, battled or traded with, latest first, with your battle record against each. It holds 250, then forgets the one met longest ago
- **Trophies**: 16 to earn

All three survive new eggs. Boss wins, giant wins and every third trophy give a prize: one of 7 hats or 5 places to live. Put them on in **Settings > Dress up**.

## Weather

The date sets the season: snow in winter, rain in spring, leaves in autumn. Rain washes messes away, and snow makes playing more fun.

## Settings

Set the clock and date, pause, start a new egg, name your pet (up to 6 letters), dress up, change the screen brightness and how soon it turns off, and see how to back up.

To name a pet, press when the group you want lights up, then again on the letter. `<` deletes. Hold to save.

## Backup

Plug the board in, wake it, and open the serial monitor:

    .venv\Scripts\pio device monitor

A V3 cannot tell that a computer is connected, so it sleeps as usual: press PRG first, then type.

Type `backup` for a code that holds the pet, album, trophies and friends. Type `restore` and a code to load one; it first prints a code for the pet being replaced. The browser version has the same thing under **Backup code**, so a pet can move between the two. The code gets longer as you make friends, up to about 4,500 characters.

Boards need the same version of the game to meet.

## Flash it

Connect the board by USB-C, then from this folder:

    .venv\Scripts\pio run -e heltec_v4 -t upload

For a V3, use `heltec_v3` instead. The two can meet each other. With both plugged in, add `--upload-port` and the right port.

If no port is found on a V4, the board is probably asleep: hold PRG, tap RST, release PRG, then upload again. Tap RST afterwards.

The first flash replaces whatever is on the board, such as Meshtastic.

## 3D-printed case

A snap-together case, about 75 x 54 x 26 mm plus a strap loop, that fits either board. The files are in [`case/`](case).

> [!WARNING]
> **The 3D print files are still a work in progress.** They may change, and parts may not fit yet.

These are version 2 files, checked on the computer but not printed yet. A test print of version 1 fitted, but its button sat off-center and the antenna was only held once the case was shut. Version 2 changes both. Print the front shell and button first and try your board in them.

| File | What it prints |
|---|---|
| `1-shells-snap-v2.3mf` | Front shell with its cream ring and orange footprint, back shell, antenna plug |
| `2-tray-snap.3mf` | Tray that holds the board and battery |
| `3-button-v2.3mf` | PRG button |

Use PLA or PETG, about 40 g in all. Keep the parts the way up they are in the files. Only the antenna plug needs supports. The files were made for a Bambu Lab X1 Carbon with several colours, but one colour works too.

You also need a U.FL (IPEX) to SMA bulkhead cable and a 915 MHz SMA antenna (SMA, not RP-SMA), or an inside 915 MHz antenna with a U.FL plug. The board must have **no header pins soldered on**.

### Put it together

1. Push the SMA socket out through the round hole in the back shell from inside, and tighten its nut outside. For an inside antenna, push the printed plug into the hole from outside instead.
2. Lay the front shell face down and drop the button in from behind. It should slide freely.
3. Press the antenna's U.FL plug onto the board until it clicks. The cable joins the board to the back shell, so keep them close together.
4. Lay the board in, screen down, USB socket first.
5. Lay the tray over it, with the battery socket showing beside the USB end.
6. Add the battery, if you are using one (see below). USB power works without it.
7. Check that no wire crosses a clip, a post or the edge, then press the back on until all six clips click.

To open it, twist a coin gently in the slot on the lower edge. A paper clip through the small slot in the case presses RST.

### Battery

The bay is sized for a replacement PS4 controller pack (for the CUH-ZCT1), up to about 56 x 36 x 9.2 mm. Packs vary, so measure yours. With an SMA socket fitted, a pack of about 8 mm or less leaves it room. The board has an SH1.25 2-pin socket, so you will probably need an adapter lead.

- **Check + and - with a multimeter, through the adapter, against the marks on the board before plugging in.** Swapped wires can burn the board or start a fire.
- Use a single-cell 3.7 V lithium pack with a built-in protection circuit.
- It must lie loose in the bay, held with thin foam tape. If it needs any force, it is too big. Never pinch, bend or pierce it.

## Good to know

- The screen turns off after 30 seconds unless you change it in Settings. Press PRG to wake it. On battery the board deep sleeps and checks the pet every 5 minutes, or every 30 seconds while it is calling.
- There is no battery-backed clock. After a full power loss it asks for the time and carries on from the last save. The internal clock can drift by minutes over several days; fix it in Settings.
- The LoRa radio sleeps except while meeting pets or listening for mesh gifts.
- Pins are for the V3 and the standard V4 (ESP32-S3R2). The V4's R8 variant reportedly moves OLED power to GPIO40 and the LED to GPIO46; try `-D PIN_VEXT=40 -D PIN_LED=46` and check its schematic, including the battery control pin (`PIN_BAT_CTRL`).

## Working on it

- `core/` game rules, screens and generated art (no hardware code)
- `src/main.cpp` the board
- `tools/make_art.py` sprites, icons and font
- `sim/pebblekin.html` playable browser version, rebuilt by `tools/build_sim.py`
- `sim/board/` a pretend board, so the tests also run the real `src/main.cpp`
- `tools/test.py` all tests plus `build/screens.png`
- `tools/make_screens.py` the pictures in `docs/`, from the screens the tests save

First time: `python -m venv .venv`, then `.venv\Scripts\pip install platformio ziglang pillow`. Run the tools with `.venv\Scripts\python`. Timings are at the top of `core/game.h`.

## License

MIT, see [LICENSE](LICENSE).
