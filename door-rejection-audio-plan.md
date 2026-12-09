# Door-Rejection Lose Condition + Jumpscare Audio Plan

## Overview

Two independent features:

1. **Door-rejection lose condition**: When a *non-monster* NPC reaches a closed door and turns
   back without being served, it counts as a "door rejection". If the total door rejections
   reach **10**, the player loses (returns to main menu, same as other lose paths).
   The counter is exposed through `CustomerCounters` so it appears in the debug display.

2. **Jumpscare audio**: When a doppelganger is accepted, `Jumpscare::Trigger()` already fires a
   visual white flash. This plan adds MP3 audio playback using the **miniaudio** library
   (header already present at `include/miniaudio.h`, audio file already at
   `data/jumpscare_sound.mp3`). A single `miniaudio.c` compilation stub is added so miniaudio
   compiles as its own translation unit.

---

## Key Design Facts (from code research)

- **Door-blocked NPC path** (`npc.cpp` lines 1076-1080): When `g_Sphere.turnedBackAtClosedDoor`
  is true and the 0.4-second wait expires, the sphere transitions directly to `Returning`
  **without calling `ResolveCustomer`**. This is where the new counter increment goes.
  Only non-Monster types (GoodNpc, Doppelganger) should count — Monster spheres can also hit
  the door, so the character type must be checked.
- **`ShouldCloseGame()`** in `npc.cpp` currently checks `g_MonsterCaughtPlayer`. The door-
  rejection lose condition should be a second condition (`||`) in that same return expression.
- **`CustomerCounters`** struct is in `include/npc.h` and returned by `NPC::GetCustomerCounters()`.
  Adding `doorRejectedCount` there exposes it to the existing debug overlay at no extra cost.
- **miniaudio** is a single-header / single-source library. The standard pattern is:
  - `src/miniaudio.c` — only contains `#define MA_IMPLEMENTATION` then `#include "miniaudio.h"`
  - Any file that needs audio calls only `#include "miniaudio.h"` (no `MA_IMPLEMENTATION`).
- `ProjectPaths::Resolve("data/jumpscare_sound.mp3")` gives the absolute path to the audio
  file, consistent with how other data files are loaded in the project.
- `ma_engine_play_sound()` is the simplest one-shot playback API in miniaudio — no manual
  `ma_sound` lifetime management required.

---

## Sub-Tasks

---

### Sub-Task A — Add doorRejectedCount to CustomerCounters and increment on door-block

**Intent**
Track how many times a non-Monster NPC turned back because the door was closed.
Expose the counter via the existing `CustomerCounters` struct so the debug display
picks it up without additional changes.

**Expected Outcomes**
- `CustomerCounters` has a new `unsigned int doorRejectedCount` member.
- When `g_Sphere.turnedBackAtClosedDoor` is true and the wait expires (the `else` branch,
  line ~1078-1080 of `npc.cpp`), and the sphere type is not `CharacterType::Monster`,
  `g_CustomerCounters.doorRejectedCount` is incremented **before** `state = Returning`.
- `ResetForNewGame()` resets `g_CustomerCounters` (already zeroed by `= {}`), so no extra
  reset code is needed.
- The existing `GetCustomerCounters()` returns the full struct including the new field.

**Todo List**
- [ ] In `include/npc.h`, add `unsigned int doorRejectedCount;` to `CustomerCounters`.
- [ ] In `src/npc.cpp`, in the `Waiting` state's `else` branch (door-blocked timeout), add:
  ```
  if (g_Sphere.type != CharacterType::Monster)
      ++g_CustomerCounters.doorRejectedCount;
  g_Sphere.state = SphereState::Returning;
  ```

**Relevant Context**
- `include/npc.h` lines 20-26 — `CustomerCounters` struct
- `src/npc.cpp` lines 1076-1081 — door-blocked `else` branch inside `Waiting` state

**Status** — `[ ] pending`

---

### Sub-Task B — Trigger lose condition when doorRejectedCount reaches 10

**Intent**
Extend `NPC::ShouldCloseGame()` to also return true when 10 door-rejections have
accumulated, using the same mechanism as the existing doppelganger condition.

**Expected Outcomes**
- `NPC::ShouldCloseGame()` returns `true` when
  `g_CustomerCounters.doorRejectedCount >= 10` **OR** `g_MonsterCaughtPlayer`.
- No new global flag is needed — the counter itself is the condition.
- No changes to `main.cpp` are needed: the existing lose-condition block already checks
  `NPC::ShouldCloseGame()`.

**Todo List**
- [ ] In `src/npc.cpp`, update `ShouldCloseGame()` to:
  ```cpp
  return g_MonsterCaughtPlayer ||
         g_CustomerCounters.doorRejectedCount >= 10;
  ```

**Relevant Context**
- `src/npc.cpp` — `ShouldCloseGame()` function
- `src/main.cpp` lines 1433-1451 — existing lose-condition block (no changes needed here)

**Status** — `[ ] pending`

---

### Sub-Task C — Add audio playback to Jumpscare::Trigger() via miniaudio

**Intent**
Play `data/jumpscare_sound.mp3` whenever `Jumpscare::Trigger()` is called (i.e. when a
doppelganger is accepted). Use miniaudio's `ma_engine` high-level API for simplest
integration: initialize once at startup (or lazily on first trigger), play one-shot on
each trigger.

**Expected Outcomes**
- `Jumpscare::Trigger()` plays `jumpscare_sound.mp3` in addition to starting the visual flash.
- If audio initialization fails (device not available), the game continues silently — no
  crash.
- `Jumpscare::Update()` and `Jumpscare::Render()` are unchanged.
- An `ma_engine` is initialized once (static/global inside `jumpscare.cpp`) and not
  uninitialized explicitly (process exit cleans it up, acceptable for a game binary).

**Implementation notes**
- Use a file-static `ma_engine g_Engine` and a `bool g_EngineInitialized`.
- In `Trigger()`: if not yet initialized, call `ma_engine_init(NULL, &g_Engine)` and set the
  flag. Then call
  `ma_engine_play_sound(&g_Engine, path.c_str(), NULL)` where `path` =
  `ProjectPaths::Resolve("data/jumpscare_sound.mp3")`.
- Guard all audio calls so a failed init just skips playback.

**Todo List**
- [ ] In `src/jumpscare.cpp`, add `#include "miniaudio.h"` and `#include "project_paths.h"`.
- [ ] Add file-static `ma_engine g_Engine = {};` and `bool g_EngineInitialized = false;`.
- [ ] In `Trigger()`, after setting `g_FlashRemaining`, add lazy-init and
  `ma_engine_play_sound` call.

**Relevant Context**
- `src/jumpscare.cpp` — full file (46 lines)
- `include/jumpscare.h` — interface (no changes needed)
- `include/miniaudio.h` — miniaudio header (already present)
- `include/project_paths.h` — `ProjectPaths::Resolve()`
- `data/jumpscare_sound.mp3` — audio asset

**Status** — `[ ] pending`

---

### Sub-Task D — Add miniaudio.c compilation stub and register in CMakeLists.txt

**Intent**
miniaudio requires exactly one translation unit to define `MA_IMPLEMENTATION` before
`#include "miniaudio.h"`. This stub is that unit. It is registered in CMakeLists.txt so it
compiles alongside the rest of the project.

**Expected Outcomes**
- `src/miniaudio.c` exists with exactly:
  ```c
  #define MA_IMPLEMENTATION
  #include "miniaudio.h"
  ```
- `CMakeLists.txt` lists `src/miniaudio.c` in the `SOURCES` list.
- Project builds without duplicate-symbol or undefined-symbol errors for miniaudio.

**Todo List**
- [ ] Create `src/miniaudio.c` with the two lines above.
- [ ] Add `src/miniaudio.c` to the `SOURCES` list in `CMakeLists.txt`.

**Relevant Context**
- `CMakeLists.txt` lines 13-34 — `SOURCES` list (already has `src/stb_image.cpp` as a
  similar single-header implementation pattern)
- `include/miniaudio.h` — the header being compiled

**Status** — `[ ] pending`

---

## Notes

- Sub-Tasks A and B are independent of C and D — they can be implemented in any order.
- Sub-Tasks C and D are co-dependent: D must be done before the project will link with C's
  audio calls.
- The door-rejection counter is **additive**: it counts every individual door-turned-back
  event, not unique customers. If the same customer somehow hits the door twice that would
  count twice — but in practice `turnedBackAtClosedDoor` is set once per NPC spawned, so
  each NPC contributes at most 1 to the counter.
- miniaudio's `ma_engine_play_sound()` is fire-and-forget; it handles its own internal
  sound object lifetime. Multiple overlapping calls are safe.
- On Windows, miniaudio uses DirectSound / WASAPI automatically — no extra libraries to link.
  On Linux it uses ALSA/PulseAudio (already available on most distros). No extra CMake
  `target_link_libraries` entries are needed.
