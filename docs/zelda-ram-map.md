# Zelda RAM map

The NES has 2 KB of RAM, at addresses `0x000`–`0x7FF`. These are the addresses `ZeldaGame` reads. In code they're `RamField` constants in the `ZeldaRam` namespace (`include/ZeldaRam.hpp`).

**How sure we are matters**: rewards and "done" signals built on a wrong address train an agent on wrong information. Each entry is marked:

- ✅ **checked:** confirmed by watching the value change in the real game
- ⚠️ **observed:** the value behaves plausibly, but its exact meaning isn't confirmed
- ❓ **unverified:** taken from outside sources or memory, not yet checked

## Addresses

| Address | Name in code | Meaning | Status |
|---|---|---|---|
| `0x0010` | `LEVEL` | 0 = overworld, 1–9 = dungeon number | ❓ |
| `0x0012` | `GAME_MODE` | what the game is doing (see below) | ✅ for `0x05` and `0x11` |
| `0x0070` | `X` | Link's X position | ⚠️ changes when walking left/right |
| `0x0084` | `Y` | Link's Y position | ⚠️ |
| `0x0098` | `DIR` | Link's facing direction (`1` right, `2` left, `4` down, `8` up) | ❓ |
| `0x00EB` | `SCREEN` | current screen / map location | ⚠️ changes on screen scroll (start screen is `0x77`) |
| `0x0350`–`0x0359` | `OBJ_TYPE` (`0x034F` + slot) | object type in slots 1–10 (enemies, projectiles) | ⚠️ |
| `0x0071`+, `0x0085`+, `0x0099`+ | `OBJ_X`, `OBJ_Y`, `OBJ_DIR` (+ slot) | X, Y, direction of object slots 1–10 | ⚠️ |
| `0x0657` | `SWORD` | sword | ❓ |
| `0x0658` | `BOMBS` | bombs | ❓ |
| `0x066D` | `RUPEES` | rupees | ❓ |
| `0x066E` | `KEYS` | keys | ❓ |
| `0x066F` | `HEARTS` | heart containers and full hearts (see below) | ✅ |
| `0x0670` | `PARTIAL` | how full the "current" heart is (see below) | ✅ |

## Game mode (`0x0012`)

| Value | Meaning | Status |
|---|---|---|
| `0x05` | normal play (`ZeldaMode::NORMAL`) | ✅ |
| `0x11` | Link is dying (`ZeldaMode::DYING`); used for `is_done()` | ✅ seen at every death in random play |
| `0x04`, `0x06`, `0x07` | seen around screen scrolling | ⚠️ |
| `0x0A`, `0x0B`, `0x10` | seen when entering and leaving caves | ⚠️ |

## Health encoding

Health takes two bytes:

- **`0x066F`:**
  - high 4 bits = heart containers − 1
  - low 4 bits = full hearts, **not counting** the heart that `0x0670` describes
- **`0x0670`:** the state of that one extra heart: `0x00` empty, `0x01`–`0x7F` half, `0x80`–`0xFF` full

This was confirmed by recording both bytes while Link took hits until he died, starting with 3 hearts:

| `0x066F` | `0x0670` | Hearts | Half-hearts |
|---|---|---|---|
| `22` | `FF` | 3 | 6 |
| `22` | `7F` | 2½ | 5 |
| `21` | `FE` | 2 | 4 |
| `21` | `7E` | 1½ | 3 |
| `20` | `FD` | 1 | 2 |
| `20` | `7D` | ½ | 1 |
| `20` | `00` | 0, and mode changes to `0x11` | 0 |

So, in code:

```
max half-hearts     = ((hearts >> 4) + 1) * 2
current half-hearts = (hearts & 0x0F) * 2 + (partial == 0 ? 0 : partial < 0x80 ? 1 : 2)
```

`decode_health()` does this, and `encode_health()` does the reverse:

```
0 half-hearts → low nibble 0, partial 0x00
n half-hearts → low nibble (n - 1) / 2, partial 0x7F if n is odd, else 0xFF
```

When writing health, keep the high 4 bits of `0x066F` unchanged, or the heart-container count changes: `(old & 0xF0) | new_low_nibble`.

## Enemy and projectile IDs

The names in `ZeldaObjects::enemy_name()` and `ZeldaObjects::projectile_name()` are **unverified** (❓). IDs `0x01`–`0x0C` (Lynel through Darknut) look correct. From `0x0D` on, the table probably doesn't match the game. Check it against a Zelda disassembly, or by standing next to known enemies and watching the HUD, before using the names for rewards.

## How to verify an address

1. Write a short program, or a test, that runs the game and prints the byte every time it changes.
2. Do the thing in-game that should change it: take damage, pick up a rupee, walk onto a new screen.
3. Record the values in a table like the one above, and update the status here.
