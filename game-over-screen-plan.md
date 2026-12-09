# Game Over Screen Plan

## Overview

Add a **game over screen** that mirrors the existing win screen in structure and flow, but
shows a user-visible **cause string** explaining why the player lost.  
Instead of jumping straight back to the main menu when any `ShouldCloseGame()` returns
true, the game now transitions to a new `gameOverScreenActive` state and displays the
cause until the player clicks "Menu Principal".

All cause strings are defined as `constexpr` constants at the top of `src/main.cpp` so
they are easy to edit in one place.

---

## Sub-Tasks

---

### Sub-Task 1 — Create `src/game_over_screen.cpp` and `include/game_over_screen.h`

**Intent:** Provide a self-contained screen module that is a close structural copy of
`WinScreen`, but with a red colour scheme and a dynamic cause subtitle.

**Expected Outcomes:**
- `GameOverScreen::Render(GLFWwindow*, const std::string& cause)` draws:
  - Solid dark-red background
  - Centered title "Game Over"
  - Centered cause string one line below the title
  - A "Menu Principal" button (same layout as WinScreen)
- `GameOverScreen::IsMenuButtonHovered(GLFWwindow*)` works identically to
  `WinScreen::IsMenuButtonHovered`.
- `include/game_over_screen.h` declares both functions.
- The `.cpp` file uses the same `ClearRectangle` helper pattern and the same
  `TextRendering_*` calls as `src/win_screen.cpp`.

**Todo List:**
1. Create `include/game_over_screen.h` with the two function declarations.
2. Create `src/game_over_screen.cpp`:
   - Copy structure from `src/win_screen.cpp`.
   - Change background to dark red (e.g. `0.28f, 0.03f, 0.03f`).
   - Change button border/fill to red-tinted greens → reds.
   - Replace the fixed title string with `"Game Over"`.
   - Add a second `TextRendering_PrintStringColored` call below the title that
     renders the `cause` parameter (smaller scale, e.g. 0.9f).
   - Keep `IsMenuButtonHovered` unchanged from `WinScreen`'s implementation.

**Relevant Context:**
- Mirror file: [`src/win_screen.cpp`](src/win_screen.cpp), [`include/win_screen.h`](include/win_screen.h)
- Text helpers: `TextRendering_PrintStringColored`, `TextRendering_StringWidth`, `TextRendering_LineHeight` — declared in `include/text_rendering.h`
- Color/layout constants live in an anonymous namespace at the top of the `.cpp`.

**Status:** `[ ] pending`

---

### Sub-Task 2 — Add `gameOverScreenActive` and `gameOverCause` to the Context struct

**Intent:** Give the game loop a flag and cause string it can set when a losing condition
is detected, so the main loop can enter the game over render path.

**Expected Outcomes:**
- `WindowCallbacks::Context` gains two new fields:
  - `bool gameOverScreenActive` (default `false`)
  - `std::string gameOverCause` (default `""`)
- The existing `playRequested` reset block (line ~1371 in `src/main.cpp`) clears both
  new fields so a new game starts clean.

**Todo List:**
1. Add `#include <string>` to `include/window_callbacks.h` if not already present.
2. Add `bool gameOverScreenActive;` and `std::string gameOverCause;` to the `Context`
   struct in `include/window_callbacks.h`.
3. In `src/window_callbacks.cpp` (or wherever `Context::Context` is defined), initialise
   both fields (false / empty string).
4. In `src/main.cpp`, inside the `playRequested` reset block, add:
   ```
   callbackContext.gameOverScreenActive = false;
   callbackContext.gameOverCause = "";
   ```

**Relevant Context:**
- Struct: [`include/window_callbacks.h`](include/window_callbacks.h) lines 26-45
- Reset block: [`src/main.cpp`](src/main.cpp) lines 1371-1396

**Status:** `[ ] pending`

---

### Sub-Task 3 — Define cause-string constants in `src/main.cpp`

**Intent:** Centralise every game-over message so the user can edit them without
hunting through multiple files.

**Expected Outcomes:**
- Near the top of `src/main.cpp` (above the game loop, alongside `WIN_TIME_SECONDS`)
  there are `constexpr` string constants for each losing condition:
  - Monster caught player (NPC)
  - Door rejected too many customers
  - Window left closed too long
  - Window monster caught player

**Todo List:**
1. Add four `constexpr std::string_view` (or `const char*`) constants near
   `WIN_TIME_SECONDS` in `src/main.cpp`, one per lose condition. Example names:
   - `GAME_OVER_CAUSE_MONSTER`
   - `GAME_OVER_CAUSE_DOOR_REJECTED`
   - `GAME_OVER_CAUSE_WINDOW_CLOSED`
   - `GAME_OVER_CAUSE_WINDOW_MONSTER`

**Relevant Context:**
- `WIN_TIME_SECONDS` is at [`src/main.cpp`](src/main.cpp) line 1454.
- The four lose conditions come from:
  - `NPC::ShouldCloseGame()` — `g_MonsterCaughtPlayer` OR `doorRejectedCount >= 1`
  - `WindowBehaviour::ShouldCloseGame()` — window closed too long
  - `WindowThreat::ShouldCloseGame()` — window monster

**Status:** `[ ] pending`

---

### Sub-Task 4 — Replace the "go to menu" block with "go to game over" in `src/main.cpp`

**Intent:** When any `ShouldCloseGame()` returns true, determine the specific cause,
set `gameOverScreenActive = true` with the right cause string, and render the game over
screen instead of the main menu.

**Expected Outcomes:**
- The old `if (NPC::ShouldCloseGame() || ...)` block (lines 1435-1452) is replaced by
  logic that:
  1. Checks each `ShouldCloseGame()` individually (priority order) to pick the right
     cause constant.
  2. Sets `callbackContext.gameOverScreenActive = true` and
     `callbackContext.gameOverCause = <chosen constant>`.
  3. Clears the same camera/interface state as before.
  4. Calls `GameOverScreen::Render(window, callbackContext.gameOverCause)` and swaps
     buffers, then `continue`.
- The game loop poll block (lines ~1408-1415) gains an `else if (gameOverScreenActive)`
  branch that keeps rendering the game over screen each frame.

**Relevant Context:**
- Old block: [`src/main.cpp`](src/main.cpp) lines 1435-1452
- Win screen poll block: [`src/main.cpp`](src/main.cpp) lines 1408-1415 (pattern to copy for game over)
- Include `game_over_screen.h` at the top of `src/main.cpp`.

**Status:** `[ ] pending`

---

### Sub-Task 5 — Wire click-to-menu into `src/window_callbacks.cpp`

**Intent:** Clicking "Menu Principal" on the game over screen should behave exactly like
clicking it on the win screen: dismiss the game over screen and show the main menu.

**Expected Outcomes:**
- In `MouseButtonCallback`, before the existing `winScreenActive` check (or right after
  it), there is a new block:
  ```
  if (context->gameOverScreenActive) {
      if (left-click && GameOverScreen::IsMenuButtonHovered(window)) {
          context->gameOverScreenActive = false;
          context->mainMenuActive = true;
      }
      return;
  }
  ```

**Relevant Context:**
- Existing win screen handler: [`src/window_callbacks.cpp`](src/window_callbacks.cpp) lines 189-198
- Include `game_over_screen.h` at the top of `src/window_callbacks.cpp`.

**Status:** `[ ] pending`

---

### Sub-Task 6 — Register `src/game_over_screen.cpp` in the build system

**Intent:** The new source file must be compiled.

**Expected Outcomes:**
- `CMakeLists.txt` lists `src/game_over_screen.cpp` alongside `src/win_screen.cpp`.

**Relevant Context:**
- [`CMakeLists.txt`](CMakeLists.txt) — find the line that adds `src/win_screen.cpp` and add the new file next to it.

**Status:** `[ ] pending`
