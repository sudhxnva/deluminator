# Deluminator Interaction Firmware Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Wand + four lamps firmware that captures, releases and merges lamp light with one IR-targeted, ESP-NOW-confirmed transaction per cap opening, with LED, haptic and audio choreography and state that survives power loss.

**Architecture:** One Arduino sketch, `bench/Deluminator/`, builds the wand on the XIAO ESP32-S3 and the lamp on ESP32-C3 / classic ESP32, chosen by board (the same pattern as `bench/IRBasic`). All decision logic — IR frame format, messages, stack, selection, decision table, lamp transaction handling, retries, debouncing, persistence records, color mixing — is plain C++ in `bench/Deluminator/src/core/`, host-tested by `make test`. Arduino-side modules (radio, strip, ring, haptics, audio, IR, storage) are thin and non-blocking; the wand's state machine glues them.

**Tech Stack:** Arduino ESP32 core 3.3.x, IRremote 4.7.1, Adafruit NeoPixel 1.15.5, ESP-NOW, `Preferences` (NVS), `ESP_I2S`; host tests in C++17 via `make test`.

**Spec:** `docs/superpowers/specs/2026-11-27-deluminator-interaction-design.md`

## Global Constraints

- Hardware target is the bench setup (`bench/SETUP.md`) plus the spec's changes. Confirm board, labeled pad, raw GPIO and wiring before uploading (AGENTS.md).
- Wand pins: strip `D4` (5 pixels: 0–3 side, 0 = bottom; 4 = tip), IR TX `D8`, Hall `D10`, give button `D9` to GND with internal pull-up, haptics `D7` (ENA) / `D6` (ENB), I²S BCLK `D2`, WS `D1`, DOUT `D0`.
- Lamp pins: C3 SuperMini (Lamps 01–03) IR RX GPIO4, ring GPIO0; Elegoo classic ESP32 (Lamp 04) IR RX GPIO15, ring GPIO4. Ring = 12 WS2812 GRB.
- Wand MAC `44:BD:8D:70:D8:34` (`ControllerMac`); ESP-NOW channel 1, unicast except `RESET`. Lamp 02 keeps `RADIO_TX_POWER 34`.
- IR: NEC timing, 38 kHz, 30% duty, 5 frames per burst. Frame bits 0–11 session (non-zero), 12–15 level, 16–23 tag `0xD7`, 24–31 CRC-8 over bits 0–15 (existing algorithm from `bench/IRBasic/src/protocol.h`).
- Stack capacity 5 (4 side + tip). Decision table, no-op cues, cue rate limit ≥ 2 s, debounce ~50 ms, START retry ~40 ms × 5 — exactly as in the spec.
- Defaults: Lamp 01 red, 02 green, 03 blue, 04 amber, all lit; wand empty. Serial `r` resets a board; wand `R` also broadcasts `RESET`.
- Firmware must work with no button wired, and before the Hall sensor, strip and rings are verified (serial simulation).
- Generated audio first; later clips are offline-converted raw 16-bit PCM in flash, no MP3 decoder.
- `bench/IRBasic`, the dashboard and their tests stay unchanged.
- Out of scope: strength ladder (B), split ring colors — stretch only.

## Review Focus

1. **Cap bounce or a fast close/reopen** must never start two transactions in one opening, and closing mid-transfer must let the transfer finish — Debouncer tests (Task 2) and the state-machine rules in Task 8.
2. **A duplicate START after the lamp reboots** (ACK lost, lamp power-cycled, wand retries) must return the stored reply, not reject or re-fade — the lamp's last txn and reply are persisted (Task 3 test `lamp_duplicate_after_restore`).
3. **A late HELLO from a previous discovery attempt** must not be counted in the current one — Selector test `selector_rejects_stale_session` (Task 4).
4. **A full wand aimed at a lit lamp** must merge, never overflow; capture on a full stack must fail — Task 2 tests `decide_full_lit_merges`, `stack_capture_rejected_when_full`.
5. **A corrupt, old or wrong-size saved record** must fall back to defaults, not render garbage — Task 3 tests `stack_record_bad_version`, `stack_record_bad_count`, `lamp_record_bad_version`; a wrong-size blob is rejected by `storeLoad` (Task 5).

---

## File Structure

```
bench/Deluminator/
  Deluminator.ino            # comment only; role chosen by board (like IRBasic.ino)
  Config.h                   # role selection, pins, lamp ID/colors, timings, MAC
  src/core/                  # pure C++, no Arduino includes, host-tested
    color.h                  # Rgb, mixColors, lerpColor, scaleColor
    protocol.h               # IR frame encode/decode, message structs, parse helpers
    stack.h                  # LightStack + StackRecord
    decision.h               # Outcome + decide()
    debounce.h               # Debouncer
    lamp_logic.h             # HelloCollector, LampController, LampRecord
    wand_logic.h             # Selector, StartRetry, CueLimiter
  src/radio.h / radio.cpp    # ESP-NOW init, peers, receive queue (both roles)
  src/store.h / store.cpp    # Preferences load/save of records (both roles)
  src/lamp/lamp_main.cpp     # #ifdef DELUMINATOR_LAMP: setup/loop
  src/lamp/ring.h / ring.cpp
  src/lamp/ir_rx.h / ir_rx.cpp
  src/wand/wand_main.cpp     # #ifdef DELUMINATOR_WAND: setup/loop/state machine
  src/wand/inputs.h / inputs.cpp      # cap + button (+ serial simulation)
  src/wand/strip.h / strip.cpp        # 5-pixel rendering + animations
  src/wand/ir_tx.h / ir_tx.cpp        # bursts + discovery attempt timing
  src/wand/haptics.h / haptics.cpp
  src/wand/audio.h / audio.cpp        # I²S task + cues
  src/wand/clips.h                    # generated by scripts/pcm_clip.py (Task 11)
tests/deluminator/
  check.h  main.cpp  test_protocol.cpp  test_stack.cpp  test_lamp.cpp  test_wand.cpp
scripts/pcm_clip.py          # MP3/WAV → C header of 16-bit PCM (Task 11)
tests/test_pcm_clip.py
```

Every `.cpp` under `src/lamp` and `src/wand` is wrapped entirely in `#ifdef DELUMINATOR_LAMP` / `#ifdef DELUMINATOR_WAND`, because Arduino compiles everything under `src/` for every board. Core headers use `namespace dl` and only `<stdint.h>`, `<stddef.h>`, `<string.h>`.

Note for the user: the spec suggested two sketches (`bench/Wand`, `bench/Lamp`). Arduino can't include headers from outside a sketch folder without installing a library, so one sketch with role-by-board (the existing IRBasic pattern) is used instead. Upload flow is unchanged from IRBasic.

---

### Task 0: Host toolchain prerequisite (user)

The C++ host tests currently fail on this Mac before compiling: `xcode-select` points at Xcode whose license isn't accepted, and Command Line Tools lack C++ headers for this OS (`'cassert' file not found`). Python tests pass.

- [ ] **Step 1:** User runs `! sudo xcodebuild -license accept` (needs their password).
- [ ] **Step 2:** Run `make test`. Expected: existing protocol test and 15 Python tests pass. If it still fails, stop and report — every later task depends on `make test`.

---

### Task 1: Sketch skeleton, build targets, IR frame + messages

**Files:**
- Create: `bench/Deluminator/Deluminator.ino`, `bench/Deluminator/Config.h`, `bench/Deluminator/src/core/color.h` (only `Rgb` + `operator==` + `isOff` in this task), `bench/Deluminator/src/core/protocol.h`, `bench/Deluminator/src/lamp/lamp_main.cpp`, `bench/Deluminator/src/wand/wand_main.cpp`
- Create: `tests/deluminator/check.h`, `tests/deluminator/main.cpp`, `tests/deluminator/test_protocol.cpp`
- Modify: `Makefile` (add `test-core` to `test`; add `deluminator-compile`)

**Interfaces:**
- Produces (`color.h`): `struct Rgb { uint8_t r, g, b; };` `bool operator==(Rgb, Rgb)`, `bool isOff(Rgb)`.
- Produces (`protocol.h`):
  - `constexpr uint8_t kProtocolVersion = 2; constexpr uint8_t kIrTag = 0xD7; constexpr uint8_t kWandId = 0;`
  - `uint32_t encodeIrFrame(uint16_t session, uint8_t level)` — session masked to 12 bits, level to 4.
  - `bool decodeIrFrame(uint32_t raw, uint16_t &session, uint8_t &level)` — false on wrong tag, wrong CRC, or session 0.
  - `uint16_t nextSession(uint16_t s)` — increments within 1..0xFFF, skipping 0.
  - `enum class MsgType : uint8_t { Hello = 1, Start = 2, StartAck = 3, Reset = 4 };`
  - `enum class Action : uint8_t { None = 0, Capture = 1, Release = 2, Merge = 3 };`
  - `enum class AckResult : uint8_t { Ok = 1, Rejected = 2 };`
  - Packed structs (`#pragma pack(push, 1)`): `Header { uint8_t version; MsgType type; uint8_t lamp; }` (3 B); `HelloMsg { Header h; uint16_t session; uint8_t framesHeard; uint8_t weakestLevel; uint8_t lit; Rgb color; }` (11 B); `StartMsg { Header h; uint16_t txn; Action action; uint8_t expectLit; Rgb color; }` (10 B); `StartAckMsg { Header h; uint16_t txn; AckResult result; uint8_t lit; Rgb color; }` (10 B); `ResetMsg { Header h; }` (3 B). `static_assert` each size.
  - `template <class T> T makeMsg(uint8_t lamp)` — zeroed message with header filled from `T`'s type (use a `msgTypeOf<T>()` trait).
  - `bool peekType(const uint8_t *data, size_t len, MsgType &type)` — false if `len < 3` or version ≠ 2.
  - `template <class T> bool parseMsg(const uint8_t *data, size_t len, T &out)` — true only if `len == sizeof(T)`, version 2 and type matches `T`.
- Produces (`Config.h`): role macros `DELUMINATOR_WAND` (when `ARDUINO_XIAO_ESP32S3`) or `DELUMINATOR_LAMP` (ESP32-C3 or classic ESP32, else `#error`); `DELUMINATOR_LAMP_ID` default 1 on C3, 4 on classic, `static_assert` ranges as in `bench/IRBasic/BenchConfig.h`; all pins from Global Constraints; `ControllerMac`; `RadioChannel = 1`; Lamp 02 `RADIO_TX_POWER 34`; timing constants (values below, used by later tasks):

  ```
  FrameCount 5, FrameIntervalMs 85, ReplyWindowMs 250 (after last frame),
  HelloQuietMs 150, FrameMargin 2, AckTimeoutMs 40, MaxStartTries 5,
  DebounceMs 50, CueRepeatMs 2000, LampFadeMs 600, FlightGapMs 200,
  TipFadeMs 400, GiveDelayMs = TipFadeMs + FlightGapMs, MoveStepMs 120,
  StripBrightness 40, RingBrightness 60, CapOpenLevel HIGH (unverified),
  FrontMotorPin D7, BackMotorPin D6
  ```
  and default colors: red `{255,0,0}`, green `{0,255,0}`, blue `{0,0,255}`, amber `{255,120,0}` indexed by lamp ID.

- [ ] **Step 1: Write failing tests** in `tests/deluminator/test_protocol.cpp`, registered from `main.cpp` (`check.h` defines `CHECK(cond)` that prints `file:line` and calls `exit(1)`; `main` calls each `test_*` and prints `deluminator core: ok`):
  - `ir_round_trip`: for every session 1..0xFFF and level 0..15, `decodeIrFrame(encodeIrFrame(s, l))` returns true with the same `s`, `l`.
  - `ir_rejects_bit_flips`: for sessions {1, 0x123, 0xFFF} × levels {0, 7, 15}, flipping any one of the 32 bits makes `decodeIrFrame` return false (tag check covers bits 16–23, CRC covers the rest).
  - `ir_rejects_session_zero`: `decodeIrFrame(encodeIrFrame(0, 3), …)` is false.
  - `ir_matches_irbasic_layout`: `test_protocol.cpp` also includes `../../bench/IRBasic/src/protocol.h` (global namespace, no clash with `dl`); assert `dl::encodeIrFrame(0x234, 0x1) == discoveryFrame(0x1234)` and the same for a few other values — keeps the layout identical to IRBasic's frames.
  - `next_session_wraps`: `nextSession(0xFFF) == 1`, `nextSession(5) == 6`.
  - `parse_checks_size_version_type`: a `HelloMsg` from `makeMsg<HelloMsg>(2)` parses as `HelloMsg`; fails as `StartMsg`; fails with `len - 1`; fails after setting `version = 1`; `peekType` returns `Hello`.
- [ ] **Step 2: Add `test-core` to `Makefile`** compiling `tests/deluminator/*.cpp` with `$(CXX) -std=c++17 -Wall -Wextra -Werror -Ibench/Deluminator/src` into a temp dir and running it (mirror `test-protocol`); `test: test-protocol test-core test-python`.
- [ ] **Step 3: Run** `make test-core`. Expected: FAIL (compile error, `protocol.h` missing).
- [ ] **Step 4: Implement** `color.h` (subset), `protocol.h`, `Config.h`, `Deluminator.ino` (comment block: select board, set `DELUMINATOR_LAMP_ID` in `Config.h` per C3, set `ControllerMac`), and stub `lamp_main.cpp` / `wand_main.cpp` whose `setup()` prints `[LAMP NN] Deluminator lamp booting` / `[WAND] Deluminator wand booting` and `loop()` does `delay(1)`.
- [ ] **Step 5: Run** `make test-core`. Expected: `deluminator core: ok`.
- [ ] **Step 6: Add `deluminator-compile`** to `Makefile`: compiles `bench/Deluminator` for `esp32:esp32:XIAO_ESP32S3`, `esp32:esp32:esp32c3:CDCOnBoot=cdc`, and `esp32:esp32:esp32`. Add it to `make help`.
- [ ] **Step 7: Run** `make deluminator-compile ARDUINO_CLI="/Applications/Arduino IDE.app/Contents/Resources/app/lib/backend/resources/arduino-cli"`. Expected: three successful compiles.
- [ ] **Step 8: Commit** `feat: add Deluminator sketch skeleton and v2 protocol`.

---

### Task 2: Color mixing, light stack, decision table, debouncer

**Files:**
- Modify: `bench/Deluminator/src/core/color.h`
- Create: `bench/Deluminator/src/core/stack.h`, `decision.h`, `debounce.h`
- Create: `tests/deluminator/test_stack.cpp` (register in `main.cpp`)

**Interfaces:**
- Produces (`color.h`): `Rgb mixColors(Rgb a, Rgb b)`; `Rgb lerpColor(Rgb from, Rgb to, uint16_t t, uint16_t span)` (t clamped to span; t=0 → from, t=span → to); `Rgb scaleColor(Rgb c, uint8_t level)` (per channel `c * level / 255`).
  Mixing: per-channel `(a + b + 1) / 2`, then if the max channel `m` is 0 return off, else scale every channel by `255 / m` with rounding.
- Produces (`stack.h`):
  ```cpp
  class LightStack {
  public:
      static constexpr uint8_t kSideSlots = 4, kCapacity = 5;
      uint8_t count() const; bool empty() const; bool full() const;
      bool tipLit() const; Rgb tip() const;
      uint8_t sideCount() const; Rgb side(uint8_t slot) const;   // slot 0 = bottom
      bool capture(Rgb c);              // only when !tipLit() && !full(); puts c on tip
      bool settle(uint8_t &toSlot);     // tip → lowest free side slot; false if tip unlit or side full
      bool raiseTop(uint8_t &fromSlot); // top side → tip; false if tip lit or side empty
      bool takeTip(Rgb &out);           // removes tip color; false if tip unlit
      void clear();
      StackRecord toRecord() const; bool fromRecord(const StackRecord &r);
  };
  struct StackRecord { uint8_t version; uint8_t sideCount; uint8_t tipLit; Rgb side[4]; Rgb tip; };  // packed, 17 B
  constexpr uint8_t kStackRecordVersion = 1;
  ```
  Side slots are contiguous from the bottom (`sideCount` of them).
  `fromRecord` returns false (and leaves the stack unchanged) unless `version == 1`, `sideCount <= 4`, `tipLit <= 1`.
- Produces (`decision.h`): `enum class Outcome : uint8_t { Capture, Release, Merge, EmptyCue };` `Outcome decide(bool lampLit, const LightStack &stack, bool giveHeld);` — the spec's table: lit & !full & !held → Capture; lit & !full & held → Merge if `!stack.empty()` else EmptyCue; lit & full → Merge; dark & !empty → Release; dark & empty → EmptyCue.
- Produces (`debounce.h`): `class Debouncer { public: explicit Debouncer(uint32_t holdMs); void reset(bool level, uint32_t now); bool update(bool raw, uint32_t now); bool state() const; };` — `update` returns true exactly once when `raw` has differed from `state()` continuously for `holdMs`, and flips `state()`.

- [ ] **Step 1: Write failing tests** in `test_stack.cpp`:
  - `mix_red_blue_is_purple`: `mixColors({255,0,0},{0,0,255}) == {255,0,255}`.
  - `mix_red_green_is_yellow`: `== {255,255,0}`.
  - `mix_with_off_and_both_off`: `mixColors({0,0,200},{0,0,0}) == {0,0,255}`; `mixColors(off, off) == off`.
  - `lerp_endpoints_and_mid`: t=0 → from, t=span → to, t>span → to, `lerpColor({0,0,0},{200,100,0},1,2) == {100,50,0}`.
  - `stack_capture_settle_lifo`: capture A, settle → slot 0; capture B, settle → slot 1; `raiseTop` gives slot 1 and `tip() == B`; `takeTip` returns B; `count() == 1`.
  - `stack_fifth_capture_stays_on_tip`: four capture+settle cycles, fifth capture succeeds, `settle` returns false, `full()` and `tipLit()` true.
  - `stack_capture_rejected_when_full`: on the full stack, `capture` returns false and contents are unchanged.
  - `stack_capture_rejected_when_tip_lit`: after a capture without settle on a non-full stack, a second `capture` returns false.
  - `decide_table`: one assertion per table row, including `decide_full_lit_merges` (full + lit + not held → Merge) and held + empty + lit → EmptyCue.
  - `debounce_ignores_bounce`: reset(false, 0); raw true at 0, false at 20, true at 30 → no change before 80; `update(true, 80)` returns true; `state()` true; further `update(true, 200)` returns false.
- [ ] **Step 2: Run** `make test-core`. Expected: FAIL (missing headers).
- [ ] **Step 3: Implement** `color.h` additions, `stack.h` (including `toRecord`/`fromRecord`), `decision.h`, `debounce.h`.
- [ ] **Step 4: Run** `make test-core`. Expected: `deluminator core: ok`.
- [ ] **Step 5: Commit** `feat: add stack, decision table, color mixing and debouncer`.

---

### Task 3: Lamp-side logic and records

**Files:**
- Create: `bench/Deluminator/src/core/lamp_logic.h`
- Create: `tests/deluminator/test_lamp.cpp` (register in `main.cpp`)
- Modify: `tests/deluminator/test_stack.cpp` (record tests)

**Interfaces:**
- Consumes: `protocol.h`, `color.h`, `stack.h` (`StackRecord`).
- Produces:
  ```cpp
  struct LampState { bool lit; Rgb color; };
  class HelloCollector {
  public:
      explicit HelloCollector(uint32_t quietMs);
      void onFrame(uint16_t session, uint8_t level, uint32_t now);
      bool poll(uint32_t now, uint16_t &session, uint8_t &framesHeard, uint8_t &weakestLevel);
  };
  struct LampRecord { uint8_t version; uint8_t lit; Rgb color; uint8_t hasTxn; uint16_t lastTxn; StartAckMsg lastAck; };  // packed
  constexpr uint8_t kLampRecordVersion = 1;
  struct StartOutcome { StartAckMsg ack; bool startFade; Action action; LampState from; LampState to; };
  class LampController {
  public:
      LampController(uint8_t lampId, LampState defaults);
      const LampState &state() const;
      StartOutcome handleStart(const StartMsg &m);
      void reset();                       // defaults, forgets last txn
      LampRecord toRecord() const;
      bool fromRecord(const LampRecord &r);  // false → unchanged
      HelloMsg makeHello(uint16_t session, uint8_t frames, uint8_t weakest) const;
  };
  ```
  `HelloCollector`: frames for a new session start a fresh count (drop any unfinished one); `poll` returns true once, `quietMs` after the last frame of the session; frames for the most recently reported session are ignored. `weakestLevel` = minimum level seen.
  `handleStart`: if a last txn exists and `m.txn == lastTxn`, return the stored ack with `startFade = false`. Otherwise: Capture needs `state.lit && m.expectLit == 1` → `{lit=false, color=off}`; Release needs `!state.lit && m.expectLit == 0 && !isOff(m.color)` → `{true, m.color}`; Merge needs `state.lit && m.expectLit == 1` → `{true, mixColors(state.color, m.color)}`; anything else → `Rejected`, no change, `startFade = false`. Ack carries the resulting `lit`/`color`. Store txn + ack for every handled txn (including rejections).
  `fromRecord` validates `version == 1`, `lit <= 1`, `hasTxn <= 1`.

- [ ] **Step 1: Write failing tests** in `test_lamp.cpp`:
  - `collector_counts_and_weakest`: frames (s=7, levels 3,1,2) at t=0,85,170; `poll(300)` false; `poll(320)` true with frames 3, weakest 1; `poll(400)` false.
  - `collector_ignores_reported_session`: after the above, `onFrame(7, 0, 500)` then `poll(700)` false.
  - `collector_new_session_replaces`: frames for s=8 at 0, s=9 at 50 → `poll(200)` reports s=9 with 1 frame.
  - `lamp_capture_then_duplicate`: lamp lit red, START Capture txn 10 expectLit 1 → Ok, `startFade`, state dark; same message again → same ack bytes, `startFade == false`, state still dark.
  - `lamp_release_and_merge`: dark lamp Release blue → lit blue; then Merge red (txn 12) → `{255,0,255}`.
  - `lamp_rejects_mismatch`: lit lamp, Release txn 13 expectLit 0 → Rejected, unchanged; Capture with expectLit 0 → Rejected.
  - `lamp_duplicate_after_restore`: lamp handles Capture txn 20; `LampController b` with different defaults; `b.fromRecord(a.toRecord())`; `b.handleStart(sameMsg)` returns the stored Ok ack with `startFade == false` and `b.state().lit == false`.
  - `lamp_record_bad_version`: record with `version = 9` → `fromRecord` false and state unchanged.
  - In `test_stack.cpp`: `stack_record_round_trip` (3 side + tip) and `stack_record_bad_version` (version 0 → false, stack unchanged), `stack_record_bad_count` (sideCount 5 → false).
- [ ] **Step 2: Run** `make test-core`. Expected: FAIL.
- [ ] **Step 3: Implement** `lamp_logic.h`.
- [ ] **Step 4: Run** `make test-core`. Expected: ok.
- [ ] **Step 5: Commit** `feat: add lamp transaction logic and persistence records`.

---

### Task 4: Wand-side logic

**Files:**
- Create: `bench/Deluminator/src/core/wand_logic.h`
- Create: `tests/deluminator/test_wand.cpp` (register in `main.cpp`)

**Interfaces:**
- Consumes: `protocol.h`.
- Produces:
  ```cpp
  enum class Pick : uint8_t { None, Selected, Ambiguous };
  struct PickResult { Pick kind; HelloMsg hello; uint8_t mac[6]; };
  class Selector {
  public:
      explicit Selector(uint8_t frameMargin);
      void begin(uint16_t session);
      bool add(const HelloMsg &m, const uint8_t mac[6]);  // false: wrong session, lamp 0, duplicate lamp, >8 replies
      PickResult result() const;
      uint8_t replyCount() const; const HelloMsg &reply(uint8_t i) const;
  };
  class StartRetry {
  public:
      enum class Step : uint8_t { Idle, Wait, Resend, GaveUp };
      StartRetry(uint32_t ackTimeoutMs, uint8_t maxTries);
      void begin(uint16_t txn, uint32_t now);   // the first send counts as try 1
      bool onAck(uint16_t txn);                 // true if it matches → becomes Idle
      Step poll(uint32_t now);                  // Resend once per elapsed timeout; GaveUp once after maxTries
  };
  class CueLimiter {
  public:
      explicit CueLimiter(uint32_t repeatMs);
      bool allow(uint8_t cueId, uint32_t now);  // true if this cue hasn't played in repeatMs
      void reset();
  };
  ```
  Ranking: lower `weakestLevel` is better, ties broken by higher `framesHeard`. `Selected` if exactly one reply, or the best's `weakestLevel` is strictly lower than the runner-up's, or levels are equal and `best.framesHeard >= runner.framesHeard + frameMargin`. Otherwise `Ambiguous`. No replies → `None`.

- [ ] **Step 1: Write failing tests** in `test_wand.cpp`:
  - `selector_single_reply_selected`.
  - `selector_clear_frame_margin`: 5 vs 3 frames, same level, margin 2 → Selected, lamp of the 5.
  - `selector_close_counts_ambiguous`: 5 vs 4 → Ambiguous.
  - `selector_weaker_level_wins`: level 1 with 2 frames vs level 3 with 5 frames → Selected (level 1).
  - `selector_rejects_stale_session`: `begin(42)`; HELLO with session 41 → `add` false, result None.
  - `selector_rejects_duplicate_lamp`.
  - `retry_resends_then_gives_up`: `StartRetry(40, 5)`, `begin(7, 0)`: poll(39) Wait; poll(40) Resend; poll(80) Resend; poll(120) Resend; poll(160) Resend; poll(200) GaveUp; poll(240) Idle.
  - `retry_ack_matching_only`: `onAck(8)` false; `onAck(7)` true; next poll Idle.
  - `cue_limiter_rate_limits`: `allow(1,0)` true, `allow(1,1999)` false, `allow(2,1999)` true, `allow(1,2000)` true.
- [ ] **Step 2: Run** `make test-core`. Expected: FAIL.
- [ ] **Step 3: Implement** `wand_logic.h`.
- [ ] **Step 4: Run** `make test-core`. Expected: ok.
- [ ] **Step 5: Commit** `feat: add wand selection, retry and cue limiting`.

---

### Task 5: Radio, storage, and lamp firmware

**Files:**
- Create: `bench/Deluminator/src/radio.h`, `radio.cpp`, `store.h`, `store.cpp`
- Create: `bench/Deluminator/src/lamp/ring.h`, `ring.cpp`, `ir_rx.h`, `ir_rx.cpp`
- Modify: `bench/Deluminator/src/lamp/lamp_main.cpp`
- Modify: `bench/SETUP.md` (Lamp 04 ring on GPIO4)

**Interfaces:**
- Produces (`radio.h`, both roles):
  ```cpp
  struct RadioPacket { uint8_t mac[6]; uint8_t len; uint8_t data[32]; };
  bool radioBegin();                                // STA, channel 1, esp_now_init, optional RADIO_TX_POWER, logs MAC, rx callback → FreeRTOS queue (depth 16)
  bool radioEnsurePeer(const uint8_t mac[6]);       // adds if not already a peer
  bool radioSend(const uint8_t mac[6], const void *data, size_t len);
  bool radioBroadcast(const void *data, size_t len);  // FF:FF:FF:FF:FF:FF peer
  bool radioReceive(RadioPacket &out);              // non-blocking pop
  ```
  Reuse `startRadio()` / `addRadioPeer()` logic from `bench/IRBasic/src/ir_test.cpp` (core 3 callback signature only).
- Produces (`store.h`): `template <class R> bool storeLoad(const char *key, R &out)` (false unless the stored blob length equals `sizeof(R)`); `template <class R> bool storeSave(const char *key, const R &rec)`; `void storeClear(const char *key)`. Namespace `"deluminator"`, keys `"lamp"` / `"stack"`.
- Produces (`ring.h`): `void ringBegin(); void ringShow(Rgb c); void ringFade(Rgb from, Rgb to, uint32_t delayMs, uint32_t durationMs, uint32_t now); void ringUpdate(uint32_t now); bool ringBusy();` — colors are full-scale; brightness `RingBrightness` applied at output via `scaleColor`.
- Produces (`ir_rx.h`): `void irRxBegin(); bool irRxPoll(uint16_t &session, uint8_t &level);` — the receive/strict-decode path from IRBasic's `receiveDiscovery()`, then `decodeIrFrame`.
- Lamp boot adds `ControllerMac` as a peer (`radioEnsurePeer`). Lamp loop: IR frames → `HelloCollector(HelloQuietMs)` → `radioSend(ControllerMac, hello)`; packets only from `ControllerMac`: `StartMsg` → `LampController::handleStart` → **save record before replying**, send ack, then `ringFade` (Capture: `delay 0`; Release/Merge: `delay GiveDelayMs`; duration `LampFadeMs`); `ResetMsg` → reset + `storeClear("lamp")` + show defaults. Boot: load record (fallback defaults) and show state. Serial: `?` help, `s` status, `r` reset, `d` toggle IR diagnostics. Log every HELLO, START, ack and state change with `[LAMP NN]` prefix.

- [ ] **Step 1: Implement** `radio`, `store`, `ring`, `ir_rx`, `lamp_main.cpp`.
- [ ] **Step 2: Run** `make test` and `make deluminator-compile ARDUINO_CLI=…`. Expected: tests ok, three compiles succeed.
- [ ] **Step 3: Bench check (user, one C3 lamp with ring wired):** upload with `DELUMINATOR_LAMP_ID 1`; expected boot log `[LAMP 01]`, ring red. `s` shows `lit red`. Power-cycle → still red. `r` → red, log says reset. If the ring isn't wired, record that and check logs only.
- [ ] **Step 4: Update** `bench/SETUP.md` IR lamp table with the Lamp 04 ring on GPIO4 (D4) and the GPIO5 strapping note.
- [ ] **Step 5: Commit** `feat: add Deluminator lamp firmware with persistence`.

---

### Task 6: Wand inputs, stack storage, strip rendering and animations

**Files:**
- Create: `bench/Deluminator/src/wand/inputs.h`, `inputs.cpp`, `strip.h`, `strip.cpp`
- Modify: `bench/Deluminator/src/wand/wand_main.cpp`
- Modify: `bench/SETUP.md` (5-pixel chain with tip as pixel 4; give button on D9; white tip LED retired)

**Interfaces:**
- Consumes: `Debouncer`, `LightStack`, `store`.
- Produces (`inputs.h`):
  ```cpp
  enum class CapEvent : uint8_t { None, Opened, Closed };
  void inputsBegin();
  CapEvent inputsPollCap(uint32_t now);   // debounced Hall (CapOpenLevel), or simulated
  bool inputsCapOpen();
  bool inputsGiveHeld();                  // D9 low (pull-up), or simulated
  void inputsSimulateCap(bool open);      // switches cap source to simulation
  void inputsSimulateGive(bool held);
  void inputsUseHardware();               // back to Hall + button
  ```
- Produces (`strip.h`):
  ```cpp
  void stripBegin();
  void stripShowStack(const LightStack &s);                  // static render
  void stripSearchPulse(bool on);                            // faint tip pulse when tip unlit
  void stripTipFade(Rgb from, Rgb to, uint32_t delayMs, uint32_t durationMs, uint32_t now);
  void stripMoveDown(Rgb c, uint8_t toSlot, uint32_t now);   // pixel 4 → toSlot, MoveStepMs per pixel
  void stripMoveUp(Rgb c, uint8_t fromSlot, uint32_t now);   // fromSlot → pixel 4
  void stripUpdate(uint32_t now, const LightStack &s);       // draws stack + active animation overlay
  bool stripBusy();
  ```
  Animations draw over the stack's static pixels, and an active `stripTipFade` owns the tip pixel for its whole delay + duration (so a just-committed capture stays dark until its fade-in); the moving pixel's source and destination are shown as empty during the move (the caller updates `LightStack` before starting a move).
- Wand main (this task only): boot loads `"stack"` record (fallback empty), settles a lit tip if room (animated) and saves; renders. Serial: `?`, `s` (cap, give, stack contents), `o` / `c` simulate cap, `g` toggle simulated give, `h` hardware inputs, `r` reset (clear stack + `storeClear("stack")`), and temporary debug `+` (capture a random color) and `-` (raise + take tip) to exercise animations. On `Closed`: if tip lit and room, `settle` → `stripMoveDown` → save.

- [ ] **Step 1: Implement** `inputs`, `strip`, wand main additions.
- [ ] **Step 2: Run** `make test` and `make deluminator-compile ARDUINO_CLI=…`. Expected: pass.
- [ ] **Step 3: Bench check (user, wand, strip wired if available):** `+` → tip lights; `c` → color walks down to slot 0; repeat to fill 4, fifth `+` stays on tip after `c`; power-cycle → same stack; `-` → top color rises then tip clears; `r` → empty. Toggle the real cap with `h` and confirm open/close log lines (and record the observed Hall polarity — fix `CapOpenLevel` if reversed).
- [ ] **Step 4: Update** `bench/SETUP.md` wand table (strip 5 px with tip on pixel 4, button D9, white tip LED retired).
- [ ] **Step 5: Commit** `feat: add wand inputs, stack persistence and strip animations`.

---

### Task 7: Wand IR bursts, discovery attempts and the frame-count trial

**Files:**
- Create: `bench/Deluminator/src/wand/ir_tx.h`, `ir_tx.cpp`
- Modify: `bench/Deluminator/src/wand/wand_main.cpp`
- Create: `bench/results/2026-11-28-frame-count-trial.md` (after the bench run)

**Interfaces:**
- Consumes: `encodeIrFrame`, `nextSession`, `Selector`, `radio`.
- Produces (`ir_tx.h`):
  ```cpp
  void irTxBegin();
  void attemptStart(uint32_t now);           // new session, Selector.begin, frame 1 sent immediately
  bool attemptPoll(uint32_t now);            // sends frames 2..5 every FrameIntervalMs (level 0); true once ReplyWindowMs after the last frame
  void attemptCancel();
  uint16_t attemptSession();
  ```
  The `Selector` instance lives in `wand_main.cpp`; HELLO packets are fed to it while an attempt is open (`radioEnsurePeer(mac)` on each). Session starts from `esp_random() & 0xFFF` (non-zero).
- Wand serial: `t` starts trial mode (back-to-back attempts regardless of cap), `x` stops. Each attempt logs one line: `[TRIAL] session N: L01 f=5 w=0, L02 f=3 w=0 -> SELECTED L01` (or `AMBIGUOUS` / `NONE`).

- [ ] **Step 1: Implement** `ir_tx` and trial mode.
- [ ] **Step 2: Run** `make test` and `make deluminator-compile ARDUINO_CLI=…`. Expected: pass.
- [ ] **Step 3: Bench checkpoint (user, all four lamps flashed with this firmware, tube on IR LED if ready):** at the intended demo spacing, aim at each lamp for ~10 attempts with `t`. Save the serial log to `artifacts/bench/runs/`. Record per-lamp frame counts and pick outcomes in `bench/results/2026-11-28-frame-count-trial.md` (board, firmware commit, IR resistor, tube yes/no, distance, spacing), link the evidence copied to `bench/results/evidence/`. If wrong picks occur, raise it with the user before continuing (the margin or the stretch ladder may need revisiting).
- [ ] **Step 4: Commit** `feat: add wand discovery bursts and frame-count trial mode`.

---

### Task 8: Wand state machine, decision and transaction (LEDs only)

**Files:**
- Modify: `bench/Deluminator/src/wand/wand_main.cpp`
- Create: `bench/Deluminator/src/wand/cues.h`

**Interfaces:**
- Consumes: everything above. Removes the temporary `+`/`-` commands.
- Produces (`cues.h`): `enum class Cue : uint8_t { CaptureWhoosh, ReleaseWhoosh, Ambiguous, Empty, Fizzle };` and `void playCue(Cue c);` (defined in `wand_main.cpp`; Tasks 9–10 add outputs inside it).
- State machine (`enum class WandState { Closed, Searching, Raising, AwaitAck, Choreo, Done }`):
  - **Closed** → on `Opened`: latch `giveHeld = inputsGiveHeld()`, `CueLimiter.reset()`, `stripSearchPulse(!tipLit)`, `attemptStart` → **Searching**.
  - **Searching**: when `attemptPoll` completes: `None` → new attempt; `Ambiguous` → cue `Ambiguous` if limiter allows, new attempt; `Selected` → `decide(hello.lit, stack, giveHeld)`: `EmptyCue` → cue if allowed, new attempt; `Capture` → send START(Capture, expectLit 1) → **AwaitAck**; `Release`/`Merge` → if `!tipLit()`: `raiseTop` + `stripMoveUp` → **Raising**, else send START(action, expectLit = hello.lit, color = tip) → **AwaitAck**.
  - **Raising**: when `!stripBusy()` send START → **AwaitAck**.
  - **AwaitAck**: `StartRetry` drives resends; matching `StartAckMsg` from the selected MAC: `Ok` → commit (`capture(hello.color)` or `takeTip`), `storeSave("stack")`, start choreography → **Choreo**; `Rejected` → **Searching** (silent); `GaveUp` → cue `Fizzle` → **Searching**.
  - **Choreo**: capture = `stripTipFade(off, color, LampFadeMs + FlightGapMs, TipFadeMs)`; release/merge = `stripTipFade(color, off, 0, TipFadeMs)`. When done → **Done**, or **Closed** handling if a close arrived meanwhile.
  - **Done**: wait for `Closed`.
  - `Closed` event in **Searching/Raising** → `attemptCancel`, stop pulse, go **Closed** (settle a lit tip). In **AwaitAck/Choreo** → set `closePending`; finish first. Closing always ends with settle-if-room + save.
  - txn: random non-zero start at boot, `++` per START (skip 0).
  - Cues/haptics in this task are log lines only: `[CUE] Ambiguous`, `[CUE] Empty`, `[CUE] Fizzle`, `[CUE] CaptureWhoosh`, `[CUE] ReleaseWhoosh` — Tasks 9–10 attach outputs at these call sites through one `playCue(Cue)` function.
  - `R` command: `ResetMsg` via `radioBroadcast`, then local reset.
  - Log each transition as `[STATE] A -> B (reason)`.

- [ ] **Step 1: Implement** the state machine and `playCue` stub.
- [ ] **Step 2: Run** `make test` and `make deluminator-compile ARDUINO_CLI=…`. Expected: pass.
- [ ] **Step 3: Bench check (user, wand + at least two lamps):** using `o`/`c` if the cap isn't ready:
  1. Aim at lit Lamp 01, open → lamp fades out, tip turns red; staying open does nothing more; close → red walks to slot 0.
  2. Aim at dark Lamp 01, open → red rises to tip, tip fades, lamp fades in red.
  3. Hold give (`g`) and open at lit Lamp 02 with a color in the wand → lamp blends.
  4. Fill the wand (5) and open at a lit lamp → merge.
  5. Empty wand at a dark lamp → `[CUE] Empty` at most every 2 s while open.
  6. Close mid-choreography → transfer completes, then settles.
  7. `R` → all lamps back to defaults, wand empty.
  Save the logs to `artifacts/bench/runs/`.
- [ ] **Step 4: Commit** `feat: add wand transaction state machine`.

---

### Task 9: Haptics

**Files:**
- Create: `bench/Deluminator/src/wand/haptics.h`, `haptics.cpp`
- Modify: `bench/Deluminator/src/wand/wand_main.cpp` (`playCue` → haptics)

**Interfaces:**
- Produces:
  ```cpp
  enum class HapticPattern : uint8_t { CaptureSweep, ReleaseSweep, Ambiguous, Empty, Fizzle };
  bool hapticsBegin();                                   // ledcAttach FrontMotorPin/BackMotorPin, 2 kHz, 8-bit, both off
  void hapticsPlay(HapticPattern p, uint32_t durationMs, uint32_t now);
  void hapticsUpdate(uint32_t now);
  void hapticsStop();
  ```
  Sweeps: over `durationMs` (= `LampFadeMs + FlightGapMs + TipFadeMs`), the source motor's strength goes 1 → 0 and the destination's 0 → 1 (CaptureSweep: front → back; ReleaseSweep: back → front). Strength s maps to duty `MinDuty + s × (MaxDuty − MinDuty)` when `s > 0.1`, else off. Config: `MinDutyPercent 45`, `MaxDutyPercent 90` (50% is the only verified-working duty). Ambiguous: both motors 2 × 120 ms on / 100 ms off. Empty: back motor 300 ms at `MinDuty`. Fizzle: front motor 3 × 60 ms on / 60 ms off.
  Keep motor power disconnected during uploads (D6 is UART TX at boot) — note it in the boot log line.

- [ ] **Step 1: Implement** haptics and map cues.
- [ ] **Step 2: Run** `make test` and `make deluminator-compile ARDUINO_CLI=…`. Expected: pass.
- [ ] **Step 3: Bench check (user):** capture feels front → back, release back → front; the three no-op patterns are distinguishable. Adjust `MinDutyPercent` if a motor doesn't start and record the value.
- [ ] **Step 4: Commit** `feat: add haptic sweeps and cue patterns`.

---

### Task 10: Generated audio cues

**Files:**
- Create: `bench/Deluminator/src/wand/audio.h`, `audio.cpp`
- Modify: `bench/Deluminator/src/wand/wand_main.cpp` (`playCue` → audio)

**Interfaces:**
- Produces:
  ```cpp
  // Cue comes from cues.h (Task 8)
  bool audioBegin();          // ESP_I2S on D2/D1/D0, 48 kHz, 16-bit stereo, Philips; starts a FreeRTOS task (core 0) that writes 5 ms blocks
  void audioPlay(Cue c);      // thread-safe; replaces the current cue
  ```
  Samples are mono duplicated into both slots (as in `bench/Speaker`). The task writes silence when idle. Peak amplitude `AudioPeak 3000` in config.
  Generators: CaptureWhoosh = white noise through a one-pole low-pass whose cutoff sweeps 4 kHz → 300 Hz with a rise/fall envelope over the choreography duration; ReleaseWhoosh = the same sweep reversed; Ambiguous = 2 × 100 ms 600 Hz tones; Empty = 250 ms 180 Hz tone; Fizzle = 400 ms tone sliding 800 → 200 Hz. 10 ms fade in/out on every cue.
  The task loop checks for a clip (`clips.h`, Task 11) before generating — leave a single `const int16_t *clipFor(Cue, size_t &frames)` hook returning `nullptr` for now.

- [ ] **Step 1: Implement** audio and map cues.
- [ ] **Step 2: Run** `make test` and `make deluminator-compile ARDUINO_CLI=…`. Expected: pass.
- [ ] **Step 3: Bench check (user):** full capture/release with sound, LEDs, haptics together; strip animations stay smooth while audio plays; no USB resets (D2 strapping-pin note). Save logs.
- [ ] **Step 4: Commit** `feat: add generated audio cues`.

---

### Task 11: PCM clip conversion for user sounds

**Files:**
- Create: `scripts/pcm_clip.py`, `tests/test_pcm_clip.py`
- Create: `bench/Deluminator/src/wand/clips.h` (generated, initially no clips)
- Modify: `bench/Deluminator/src/wand/audio.cpp` (`clipFor` reads `clips.h`)

**Interfaces:**
- Produces: `python3 scripts/pcm_clip.py --out bench/Deluminator/src/wand/clips.h [--capture a.mp3] [--release b.mp3] [--ambiguous …] [--empty …] [--fizzle …]` — uses `ffmpeg` (`-ac 1 -ar 48000 -f s16le`) to decode, writes a header defining `kClipCapture[]`… as `const int16_t` arrays plus `kClipCaptureFrames`, and `#define DELUMINATOR_HAS_CLIP_CAPTURE` for each provided clip. Pure function `render_header(clips: dict[str, list[int]]) -> str` holds the formatting. Rejects clips longer than 3 s.
- `clipFor` returns the array when its `DELUMINATOR_HAS_CLIP_*` is defined; the audio task plays it scaled by `AudioPeak / 32767` instead of the generator.

- [ ] **Step 1: Write failing tests** in `tests/test_pcm_clip.py`: `render_header({"capture": [0, 1, -1]})` contains `kClipCaptureFrames = 3`, `DELUMINATOR_HAS_CLIP_CAPTURE`, and the three values; `render_header({})` defines no `DELUMINATOR_HAS_CLIP_` macro; a 3.1 s clip raises `ValueError`.
- [ ] **Step 2: Run** `python3 -m unittest tests.test_pcm_clip -v`. Expected: FAIL.
- [ ] **Step 3: Implement** `scripts/pcm_clip.py`, generate an empty `clips.h`, wire `clipFor`.
- [ ] **Step 4: Run** `make test` and `make deluminator-compile ARDUINO_CLI=…`. Expected: pass.
- [ ] **Step 5: Verify lamp builds don't carry clips:** note the C3 lamp sketch size from the compile output, generate `clips.h` with a 1 s test tone (e.g. `ffmpeg -f lavfi -i sine=f=440:d=1` to a temp WAV), recompile; the C3 and classic lamp sizes must be unchanged and the wand size must grow by ~96 KB. Restore the empty `clips.h`. User MP3 sources go in `assets/sounds/` (not inside the sketch).
- [ ] **Step 6: Commit** `feat: add PCM clip conversion for custom sounds`.

---

### Task 12: Documentation and demo checklist

**Files:**
- Modify: `docs/PROJECT.md`, `bench/README.md`, `README.md`

- [ ] **Step 1: Update `docs/PROJECT.md`:** firmware boundaries (new `bench/Deluminator` sketch, core headers, IRBasic remains the test tool), decision entries with date, reason, hardware and verification links for: tip pixel on the strip chain, protocol v2 frame layout + messages, stack model, persistence, and the frame-count trial result (link Task 7's report).
- [ ] **Step 2: Update `bench/README.md`:** a Deluminator section — boards/FQBNs, setting `DELUMINATOR_LAMP_ID` and `ControllerMac`, serial commands for wand and lamp, the demo reset (`R`), and how to regenerate clips.
- [ ] **Step 3: Update `README.md`:** quick-start rows for `make deluminator-compile` and the Deluminator sketch.
- [ ] **Step 4: Run** `make test`. Expected: pass.
- [ ] **Step 5: Commit** `docs: document Deluminator firmware and decisions`.

---

## Phase mapping

| Spec phase | Tasks |
|---|---|
| 0 | 0–4 |
| 1 | 5 |
| 2 | 6–8 (Task 7 holds the early frame-count checkpoint) |
| 3 | 9–10 |
| 4 | Button + merge are in 6 and 8; selection margin tuning uses Task 7's trial mode at demo spacing |
| 5 | 11, 12; stretch work (ladder, split colors) not planned |
