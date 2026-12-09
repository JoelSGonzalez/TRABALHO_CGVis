# Win Condition Plan

## Overview

Add a win condition to the game: if the player survives for **2 minutes** without hitting any
lose condition, a green "Você Venceu" screen is shown. That screen has a single button that
returns the player to the main menu. No timer is visible during gameplay; the win triggers
silently at the 2-minute mark.

The implementation closely mirrors the existing main-menu pattern already present in the
codebase: a dedicated render module, a hover-detection helper, and a flag in
`WindowCallbacks::Context` that gates both input and rendering.

---

## Sub-Tasks

---

### Sub-Task 1 — Add `winScreenActive` state and gameplay elapsed-time timer

**Intent**  
Introduce the two pieces of data the win condition depends on:
1. A `winScreenActive` boolean in `WindowCallbacks::Context` that acts as the top-level gate
   for the win screen (identical role to `mainMenuActive`).
2. A `gameplayElapsedTime` float tracked inside the main loop that accumulates `deltaTime`
   every gameplay frame and is reset to `0` whenever `playRequested` fires.

**Expected Outcomes**  
- `WindowCallbacks::Context` has a `winScreenActive` member initialised to `false`.
- In `main.cpp`, `gameplayElapsedTime` is declared before the loop and reset to `0.0f` in the
  `playRequested` block.
- `gameplayElapsedTime += deltaTime` is added in the main loop, **after** the
  `playRequested` reset block and **only** when gameplay is active (i.e. not in
  `mainMenuActive` and not in the new `winScreenActive`).

**Todo List**  
- [ ] In `include/window_callbacks.h`, add `bool winScreenActive = false;` to `Context`.
- [ ] In `src/main.cpp`, declare `float gameplayElapsedTime = 0.0f;` before the loop.
- [ ] In the `playRequested` reset block, add `gameplayElapsedTime = 0.0f;` alongside the
      other resets.
- [ ] In the main loop body (after the `mainMenuActive` early-continue), add
      `gameplayElapsedTime += deltaTime;` guarded so it only runs during active gameplay.

**Relevant Context**  
- `include/window_callbacks.h` — `Context` struct (lines 26-44)
- `src/main.cpp` — `playRequested` block (lines 1368-1392); delta-time calculation (lines
  1409-1412); lose-condition block (lines 1419-1437)

**Status** — `[ ] pending`

---

### Sub-Task 2 — Create the Win Screen module

**Intent**  
Provide a self-contained rendering module for the win screen, mirroring `main_menu.cpp` /
`main_menu.h`. The screen is a full-window green background with the text "Você Venceu"
centred at the top and a clickable "Menu Principal" button in the middle.

**Expected Outcomes**  
- `include/win_screen.h` exists, declares:
  ```cpp
  namespace WinScreen {
      void Render(GLFWwindow* window);
      bool IsMenuButtonHovered(GLFWwindow* window);
  }
  ```
- `src/win_screen.cpp` implements both functions using the same primitives as `main_menu.cpp`:
  - `TextRendering_PrintRectangle` for the green background and button.
  - `TextRendering_PrintStringOutlined` (or `PrintStringColored`) for the title and button
    label.
  - `IsMenuButtonHovered` does the same NDC mouse-to-button-bounds check as
    `MainMenu::IsPlayButtonHovered`.
- Background colour: **green** (e.g. `0.05f, 0.40f, 0.10f`).
- Title text: `"Você Venceu"` — large scale (≥ 1.5), white, centred horizontally near
  `y = 0.28f`.
- Button: centred horizontally at `y ≈ -0.08f`, similar half-width/half-height to the play
  button in `MainMenu`.
- Button label: `"Menu Principal"`.
- Button colour changes on hover (lighter shade) — same two-state pattern as `MainMenu`.

**Todo List**  
- [ ] Create `include/win_screen.h` with the namespace declaration above.
- [ ] Create `src/win_screen.cpp` implementing `Render` and `IsMenuButtonHovered`.
  - Include `<GLFW/glfw3.h>`, `"win_screen.h"`, and `"text_rendering.h"`.
  - Define `constexpr` layout constants (button center, half-width, half-height) in an
    anonymous namespace.
  - `Render`: clear colour to green, draw background rectangle, draw title, draw button
    (hover-sensitive), draw button label.
  - `IsMenuButtonHovered`: read window size + cursor position, convert to NDC, return bounds
    check.

**Relevant Context**  
- `src/main_menu.cpp` — full implementation to mirror (141 lines)
- `include/main_menu.h` — interface pattern to follow
- `include/text_rendering.h` — available drawing primitives
- Build system: check `CMakeLists.txt` to confirm how `.cpp` source files are added

**Status** — `[ ] pending`

---

### Sub-Task 3 — Wire the win trigger into the main loop

**Intent**  
In `main.cpp`, check whether `gameplayElapsedTime` has reached 120 seconds (2 minutes).
When it does, transition to the win screen exactly as the lose conditions transition to the
main menu: set state flags, release the cursor, render one frame, and `continue`.

**Expected Outcomes**  
- A `constexpr float WIN_TIME_SECONDS = 120.0f;` constant is defined near the top of the
  loop (or alongside the other game constants).
- Immediately after the existing lose-condition block, a parallel win-condition block checks
  `gameplayElapsedTime >= WIN_TIME_SECONDS`.
- When triggered:
  - `callbackContext.winScreenActive = true`
  - All camera/overlay state is reset (same as the lose path: `securityCameraActive`,
    `pcCameraActive`, `computerInterfaceButton`, `computerInterfaceShowingInfo`,
    `cameraExitKeyDown` → defaults).
  - `Movement::SetMouseLookEnabled(false)` and cursor set to `GLFW_CURSOR_NORMAL`.
  - `WinScreen::Render(window)` is called, then `glfwSwapBuffers` / `glfwPollEvents` /
    `previousFrameTime` reset, then `continue`.
- At the top of the loop (before the `mainMenuActive` check), a symmetric block handles
  `winScreenActive`: call `WinScreen::Render`, swap, poll, `continue`.

**Todo List**  
- [ ] Add `#include "win_screen.h"` near the top of `src/main.cpp`.
- [ ] Define `constexpr float WIN_TIME_SECONDS = 120.0f;` before or inside the loop.
- [ ] Add the win-trigger block after the lose-condition block.
- [ ] Add the `winScreenActive` early-continue block at the top of the main loop, right after
      the `mainMenuActive` block.

**Relevant Context**  
- `src/main.cpp` — lose-condition block (lines 1419-1437); `mainMenuActive` early-continue
  (lines 1368-1401)
- `include/win_screen.h` — created in Sub-Task 2

**Status** — `[ ] pending`

---

### Sub-Task 4 — Handle "Menu Principal" button click on the win screen

**Intent**  
In `window_callbacks.cpp`, intercept left-clicks while `winScreenActive` is true and route
them to `WinScreen::IsMenuButtonHovered`, setting `playRequested` (or `mainMenuActive`)
appropriately — mirroring how the play button is handled during `mainMenuActive`.

When the button is clicked the player should be taken back to the main menu (not auto-start
a new game), so set `mainMenuActive = true` and `winScreenActive = false`.

**Expected Outcomes**  
- In `MouseButtonCallback`, before the `mainMenuActive` block, a new block checks
  `context->winScreenActive`.
- If a left-click hits `WinScreen::IsMenuButtonHovered(window)`:
  - `context->winScreenActive = false`
  - `context->mainMenuActive = true`
- The `winScreenActive` block returns early (like `mainMenuActive` does) so no other input
  is processed while the win screen is showing.

**Todo List**  
- [ ] Add `#include "win_screen.h"` near the top of `src/window_callbacks.cpp`.
- [ ] In `MouseButtonCallback`, add the `winScreenActive` guard block before the
      `mainMenuActive` guard block.

**Relevant Context**  
- `src/window_callbacks.cpp` — `MouseButtonCallback` (lines 184-267)
- `include/win_screen.h` — `IsMenuButtonHovered` declared in Sub-Task 2
- `include/window_callbacks.h` — `Context` struct updated in Sub-Task 1

**Status** — `[ ] pending`

---

### Sub-Task 5 — Register win_screen.cpp in the build system

**Intent**  
Ensure the new `src/win_screen.cpp` file is compiled and linked. The build system must be
updated to include it.

**Expected Outcomes**  
- `CMakeLists.txt` (or equivalent) lists `src/win_screen.cpp` among the game's source files.
- The project builds without errors after all previous sub-tasks are complete.

**Todo List**  
- [ ] Open `CMakeLists.txt` and locate where other `.cpp` sources are listed.
- [ ] Add `src/win_screen.cpp` to the same source list.
- [ ] Confirm the build succeeds.

**Relevant Context**  
- `CMakeLists.txt` — root build file; find the `add_executable` or `target_sources` call

**Status** — `[ ] pending`

---

## Notes for Implementation

- All coordinates use NDC space (−1 to +1). The existing `MainMenu` constants are a reliable
  reference for button sizing.
- `TextRendering_PrintRectangle` takes `(left, bottom, right, top)` in NDC.
- `TextRendering_StringWidth` can be used to centre text: `x = -width * 0.5f`.
- `TextRendering_LineHeight` returns height in NDC units for a scale of 1.0.
- The win screen does **not** need to call `glClear` itself if the framebuffer is already
  bound to 0 — `MainMenu::Render` calls `glClearColor` + `glClear` as the first step; do the
  same here.
- `glfwGetTime()` is used for `previousFrameTime`; reset it after showing the win screen for
  the same reason it is reset in the lose path (to avoid a giant delta on return).
