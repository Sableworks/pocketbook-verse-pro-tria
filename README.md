# Tria — PocketBook Verse Pro Color

A match-3 game for the **PocketBook Verse Pro Color (B300 / Kaleido 3)**. Built with InkView / SDK 6. Other PocketBook models are untested.

The on-device UI is in **English**. The title comes from Latin *tria*: three.

## Download

**[Download the latest release](https://github.com/Sableworks/pocketbook-verse-pro-tria/releases/latest)** — ZIP with `tria.app`, ready for your PocketBook. No build tools required.

(GitHub does not allow uploading bare `.app` files, so the binary ships inside a ZIP.)

## Install on device

1. Download the ZIP from the [latest release](https://github.com/Sableworks/pocketbook-verse-pro-tria/releases/latest) and unzip it to get `tria.app`.
2. Connect the PocketBook via USB (PC Link / mass storage).
3. Copy `tria.app` to `applications/` on device storage (`/mnt/ext1/applications/`).
4. **Disconnect USB** — with PC Link active, apps often cannot see files.
5. Launch **Tria** from the applications menu. The game first shows the Sableworks logo, then the Tria logo, and then the title screen. Tap or press a key to skip ahead.

Progress is stored in `/mnt/ext1/.tria_save`. High scores are in `/mnt/ext1/.tria_scores`.

## Modes

| Mode | Rules |
| --- | --- |
| **Classic** | Finish each level goal. The run ends when no moves remain (the board shuffles once for free, then Mix charges). |
| **Endless** | No game over. The board reshuffles automatically. Goals still advance the level. |
| **Timed** | 75 seconds. A cascade of 2+ adds 2 seconds; each level adds 8 seconds (cap 150). The clock keeps running during cascades and stops while the game is paused. |

## Level goals

Each level asks for one task: clear stones, collect a color, make specials, reach a cascade, score points, or unlock stones. Completing the goal raises the level and grants tools.

From level 4 some stones are **locked**. A locked stone cannot be swapped or painted, and the first match only unlocks it. Smash, Bolt, and special blasts still clear a locked stone. From level 5 **blank** cells block the board. One level goal is to unlock stones.

## Specials

| How you make it | Effect |
| --- | --- |
| **4 in a row** | **Orbis** — clears a 3×3 when matched or smashed |
| **L or T** | **Crux** — clears its row and column |
| **5 in a row** | **Omnis** — swap with any stone to wipe that color; two Omnis wipe the board |

Swap two specials to combine them:

| Pair | Effect |
| --- | --- |
| Orbis + Orbis | Wider blast |
| Orbis + Crux | Three rows and three columns |
| Crux + Crux | Both crosses |
| Omnis + Orbis / Crux | Every stone of that color fires that blast |

Specials chain: a blast that hits another special detonates it too.

## Tools

You start with a small stock and earn more as you level up. A cascade of 5+ grants one Smash; creating an Omnis in a cascade grants one Bolt (once per cascade, not per wave).

| Button | Action |
| --- | --- |
| **Hint** | Highlight a legal swap and its direction |
| **Smash** | Destroy one stone (specials explode) |
| **Bolt** | Destroy the tapped row |
| **Mix** | Shuffle the board |
| **Paint** | Recolor one stone |

## Controls

| Action | Gesture / key |
| --- | --- |
| Swap | **Swipe** a stone toward a neighbor, or tap two adjacent stones |
| Arm Smash / Bolt / Paint | Tap the tool, then a stone (tap the tool again to cancel) |
| Hint / Mix | Tap the button |
| Pause | **Menu** |
| High Scores / Help pages | Swipe left / right, or tap |
| Exit | **Quit** on the title screen (Home also works) |

Side keys still move a cursor if you want them; the whole game is playable with a finger.

Stones use **color plus a unique shape** (circle, diamond, triangle, square, hex, plus, ring) so the board stays readable on Kaleido 3, where color is muted.

Cascades play in three beats: highlight, empty cells, then refill. The clock uses a small partial refresh so the panel is not fully redrawn every second.

## Build from source (optional)

Only needed if you want to modify or rebuild the app. End users should use the [prebuilt release](https://github.com/Sableworks/pocketbook-verse-pro-tria/releases/latest).

The Docker image includes the PocketBook ARM toolchain for **Verse Pro Color (B300)**.

```bash
# One-time — build the image (Apple Silicon: force amd64)
docker build --platform linux/amd64 -t pb-tria-builder .

# Compile
docker run --rm --platform linux/amd64 -v "$(pwd):/project" pb-tria-builder \
  -c 'mkdir -p build && cd build && cmake -DCMAKE_TOOLCHAIN_FILE=/SDK/share/cmake/arm_conf.cmake .. && cmake --build .'
```

Or `./build.sh` if you already have `pb-rsvp-builder` or `pb-tria-builder`.

Output: `build/tria.app`.

## Host tests

Match-3 logic (no InkView SDK):

```bash
cc -O2 -Wall -I. -o tests/host_smoke board.c game.c tests/host_smoke.c && ./tests/host_smoke
```

## Credits

Made by Mateusz Blumensztajn ([Sableworks](https://github.com/Sableworks)).
