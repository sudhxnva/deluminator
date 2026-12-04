# Radio Log Pull Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** One wand serial command, `L`, pulls every lamp's recent event log over ESP-NOW and prints one timeline on the wand's clock, merged with the wand's own log.

**Architecture:** Every board records compact binary events into a ring buffer that survives a reset. Recording is RAM only. The wand broadcasts a roll call, then pulls each lamp's ring in chunks, stop-and-wait. Lamp times are mapped onto wand time using the lamp clock carried in each chunk. The wand merges and decodes everything with shared core code that is tested on the host.

**Tech Stack:** Arduino-ESP32 core 3.3.11 (ESP-IDF 5.5 ESP-NOW API), C++17 host tests (`make test-core`), Python 3 (`unittest`) for the capture script.

**Spec:** `docs/superpowers/specs/2026-12-02-radio-log-pull-design.md`

## Global Constraints

- The ring holds 128 events of 12 bytes: `uint32 t`, `uint8 code`, `uint8 a`, `uint16 b`, `uint32 c`.
- Recording an event never writes to Serial or flash.
- `RadioPacket::data` grows from 32 to 250 bytes (`ESP_NOW_MAX_DATA_LEN`).
- New message types are additive in `bench/Deluminator/src/core/protocol.h`. `kProtocolVersion` stays 2.
- Lamps answer the roll call after `lampId x 15 ms`. The roll-call window is 300 ms.
- A chunk carries up to 19 events. Chunk timeout is 100 ms, with 5 tries per chunk.
- `L` is refused unless the wand state is Closed (or Done) and no trial is running.
- Offset = wand `millis()` when the first chunk arrives minus that chunk's `lampMillis`.
- Events from before a lamp's latest boot are printed with the lamp's own times and marked `before reboot`.
- Captures are saved as `artifacts/bench/runs/<YYYY-MM-DD>-logpull-<HHMMSS>.log`.
- Run `make test`. Compile all three targets with `make deluminator-compile ARDUINO_CLI="/Applications/Arduino IDE.app/Contents/Resources/app/lib/backend/resources/arduino-cli"`.

## Review Focus

1. Ring wrap: after more than 128 events, a pull starting from the oldest sequence still in the ring returns exactly the last 128, in order, with no gaps or duplicates. Tested in Task 1.
2. A request for a sequence that has already been overwritten returns events from the oldest available one, rather than nothing or garbage. Tested in Task 1.
3. A lamp that answers the roll call but loses every chunk is reported as `L02: no log (chunk N lost after 5 tries)`, and the pull carries on with the other lamps. Tested in Task 3 with the pull-state helper.
4. A lamp that rebooted since its events were logged: the earlier events are not mapped onto wand time and are marked `before reboot`. Tested in Task 3.
5. Garbage left in RTC memory after a cold boot: a bad magic value or an out-of-range head resets the ring instead of returning junk. Tested in Task 1 through `EventLog::validate()`.

---

### Task 1: Event log ring and decoder (core, host-tested)

**Files:**
- Create: `bench/Deluminator/src/core/event_log.h`
- Create: `tests/deluminator/test_event_log.cpp`
- Modify: `tests/deluminator/main.cpp` (declare and call the new tests)

**Interfaces:**
- Produces:
  - `enum class Ev : uint8_t { Boot=1, State=2, Cap=3, HelloRx=4, HelloTx=5, StartTx=6, StartRx=7, AckTx=8, AckRx=9, AckIgnored=10, Resend=11, GaveUp=12, LateAck=13, Chase=14, PendingDrop=15, SaveMs=16, SendFail=17, IrSession=18 };`
  - `struct Event { uint32_t t; Ev code; uint8_t a; uint16_t b; uint32_t c; };` packed, `static_assert(sizeof(Event)==12)`.
  - `class EventLog { static constexpr uint16_t kCapacity = 128; void clear(uint32_t magic); bool validate(uint32_t magic) const; void add(uint32_t t, Ev code, uint8_t a=0, uint16_t b=0, uint32_t c=0); uint32_t nextSeq() const; uint32_t firstSeq() const; uint32_t bootSeq() const; void markBoot(uint32_t t); uint8_t copy(uint32_t fromSeq, Event *out, uint8_t max, uint32_t &actualFrom) const; };`. It is a POD with no constructor-initialised members, so it can live in `RTC_NOINIT_ATTR` memory. `markBoot` records the `Boot` event and sets `bootSeq` to its sequence number.
  - `size_t formatEvent(const Event &e, char *buf, size_t n);`, one human line without the time or source, for example `START_TX txn 56835 Capture L02` or `SAVE 412 ms`.
  - Field meanings per code. The builder fixes them in a comment table: for example, `StartTx a=lamp b=txn c=action`, `AckRx a=lamp b=txn c=result`, `SaveMs c=ms`, `SendFail a=dest MAC last byte`, `State a=from b=to`.

- [ ] **Step 1: Write the failing tests** `test_event_log_add_and_copy` (5 adds, then `copy(firstSeq…)` returns 5 in order), `test_event_log_wrap_keeps_last_128` (200 adds; `firstSeq()==72`, `nextSeq()==200`, copying in 19-event chunks from 72 gives seq 72..199 contiguous), `test_event_log_overwritten_request_starts_at_oldest` (`copy(10,…)` after 200 adds sets `actualFrom==72`), `test_event_log_validate_rejects_garbage` (memset 0xA5 → `!validate(kMagic)`; after `clear(kMagic)` → `validate`), `test_event_log_boot_seq`, and `test_format_event_lines` (exact strings for StartTx, AckRx, SaveMs and SendFail).
- [ ] **Step 2: Run `make test-core`.** Expected: compile FAIL, `core/event_log.h` not found.
- [ ] **Step 3: Implement `event_log.h`.** Head index plus a `uint32_t` sequence counter. The slot is `seq % kCapacity`. `validate` checks the magic and that `nextSeq - firstSeq <= kCapacity`.
- [ ] **Step 4: Run `make test-core`.** Expected: `deluminator core: ok`.
- [ ] **Step 5: Commit** `feat: add event log ring and decoder for Deluminator`.

### Task 2: Log messages and larger radio packets

**Files:**
- Modify: `bench/Deluminator/src/core/protocol.h`, `bench/Deluminator/src/radio.h`
- Test: `tests/deluminator/test_protocol.cpp`, `tests/deluminator/main.cpp`

**Interfaces:**
- Consumes: `dl::Event` (Task 1).
- Produces, all packed and taking `makeMsg`/`parseMsg` like the existing messages:
  - `MsgType::LogPoll=5`: `struct LogPollMsg { Header h; uint16_t nonce; }`
  - `MsgType::LogInfo=6`: `struct LogInfoMsg { Header h; uint16_t nonce; uint32_t lampMillis; uint32_t firstSeq; uint32_t nextSeq; uint32_t bootSeq; }`
  - `MsgType::LogReq=7`: `struct LogReqMsg { Header h; uint16_t nonce; uint32_t fromSeq; }`
  - `MsgType::LogChunk=8`: `struct LogChunkMsg { Header h; uint16_t nonce; uint32_t lampMillis; uint32_t fromSeq; uint8_t count; Event events[kLogChunkEvents]; }`, with `constexpr uint8_t kLogChunkEvents = 19;`
  - `static_assert(sizeof(LogChunkMsg) <= 250)`. `RadioPacket::data[250]`.
  - `parseMsg<LogChunkMsg>` accepts the full struct size only. Lamps always send the full struct and leave unused events zeroed, which keeps `parseMsg`'s exact-size rule.

- [ ] **Step 1: Write the failing tests** `test_log_msgs_round_trip` (make → bytes → parse for each of the four types) and `test_log_chunk_fits_espnow` (`sizeof(LogChunkMsg) <= 250`, `kLogChunkEvents == 19`).
- [ ] **Step 2: Run `make test-core`.** Expected: compile FAIL.
- [ ] **Step 3: Add the messages and enlarge `RadioPacket::data` to 250.**
- [ ] **Step 4: Run `make test` and compile all three targets.** Expected: pass, three `Sketch uses` lines.
- [ ] **Step 5: Commit** `feat: add log pull messages and 250-byte radio packets`.

### Task 3: Timeline merge and pull bookkeeping (core, host-tested)

**Files:**
- Create: `bench/Deluminator/src/core/log_merge.h`
- Create: `tests/deluminator/test_log_merge.cpp`

**Interfaces:**
- Consumes: `Event`, `formatEvent` (Task 1). `LogInfoMsg` and `LogChunkMsg` (Task 2).
- Produces:
  - `struct SourcedEvent { uint8_t source; /*0 = wand, else lamp id*/ uint32_t seq; Event e; bool mapped; int64_t wandTime; };`
  - `int64_t lampToWand(uint32_t lampT, int64_t offset);`
  - `bool beforeBoot(uint32_t seq, uint32_t bootSeq);`
  - `void sortTimeline(SourcedEvent *items, size_t n);`, with mapped events ordered by `wandTime` (ties go to the wand, then lamp id, then seq) and unmapped events after them, grouped by source and seq.
  - `class ChunkPuller { ChunkPuller(uint32_t firstSeq, uint32_t nextSeq, uint8_t maxTries); bool done() const; bool failed() const; uint32_t wantSeq() const; uint8_t tries() const; void sent(); bool onChunk(const LogChunkMsg &m); void onTimeout(); };`. It tracks stop-and-wait progress. `onChunk` accepts only `m.fromSeq` at or after `wantSeq()` (an overwritten start moves forward) and advances by `count`. The pull fails after `maxTries` timeouts on the same sequence.
  - `size_t formatTimelineLine(const SourcedEvent &s, char *buf, size_t n);`, giving for example `+   12352 ms  L02   START_RX txn 56835 Capture` or `(L02 t=  9012 before reboot)  BOOT`.

- [ ] **Step 1: Write the failing tests:**
  - `test_merge_maps_and_orders`: wand events at t=100 and t=110; lamp event lampT=5 with offset 102 → wandTime 107; the sorted order is wand100, L107, wand110.
  - `test_merge_before_boot_unmapped`: seq < bootSeq → `mapped=false` and sorted after the mapped events.
  - `test_chunk_puller_happy_path`: first=72, next=200, max=5; feeding chunks of 19 reaches `done()` after 7 chunks.
  - `test_chunk_puller_gives_up`: five `onTimeout()` calls without a chunk → `failed()`.
  - `test_chunk_puller_skips_overwritten`: a chunk with `fromSeq` greater than `wantSeq()` is accepted, and progress continues from it.
  - `test_timeline_line_format`: exact strings.
- [ ] **Step 2: Run `make test-core`.** Expected: compile FAIL.
- [ ] **Step 3: Implement `log_merge.h`.** `sortTimeline` can use `std::sort` with the comparator described above.
- [ ] **Step 4: Run `make test-core`.** Expected: `deluminator core: ok`.
- [ ] **Step 5: Commit** `feat: add log timeline merge and chunk puller`.

### Task 4: Device log storage, delivery-failure hook and instrumentation

**Files:**
- Create: `bench/Deluminator/src/devlog.h`, `bench/Deluminator/src/devlog.cpp`
- Modify: `bench/Deluminator/src/radio.cpp` (send callback), `bench/Deluminator/src/wand/flow.cpp`, `bench/Deluminator/src/wand/ir_tx.cpp`, `bench/Deluminator/src/lamp/lamp_main.cpp`, `bench/Deluminator/src/wand/wand_main.cpp`

**Interfaces:**
- Consumes: `EventLog`, `Ev` (Task 1).
- Produces: `void devlogBegin();` (validates the RTC ring with magic `0xDE100001u`, clears it if invalid, then `markBoot(millis())`), `void devlogAdd(dl::Ev code, uint8_t a=0, uint16_t b=0, uint32_t c=0);` (time-stamps with `millis()`), and `const dl::EventLog &devlog();`.

- [ ] **Step 1: Implement `devlog.cpp`** with `RTC_NOINIT_ATTR dl::EventLog gLog;`. `devlogAdd` may be called from the Wi-Fi task (the send callback), so wrap `add` in a `portMUX_TYPE` critical section.
- [ ] **Step 2: Register `esp_now_register_send_cb` in `radioBegin()`.** The callback has the signature `void(const esp_now_send_info_t *info, esp_now_send_status_t status)` (core 3.3.11). On `ESP_NOW_SEND_FAIL` it calls `devlogAdd(Ev::SendFail, info->des_addr[5])`.
- [ ] **Step 3: Instrument the boards.**
  - In the wand flow: `setState` → `State`; cap events → `Cap`; `transmitStart` → `StartTx`; the resend in AwaitAck → `Resend`; accepted ACK → `AckRx`; the "Ignored ACK" path → `AckIgnored`; GaveUp → `GaveUp`; both late-ACK paths → `LateAck`; `chasePending` send → `Chase`; dropping or expiring pending → `PendingDrop`; a HELLO added to the selector → `HelloRx` with a=lamp, b=frames, c=level.
  - In `ir_tx.cpp`: `attemptStart` → `IrSession` with b=session.
  - On the lamp: `HelloTx`, `StartRx`, `SaveMs` (always, not only over 50 ms) and `AckTx` (c = sent ok).
  - Call `devlogBegin()` first in both `setup()`s.
- [ ] **Step 4: Run `make test` and compile all three targets.** Expected: pass.
- [ ] **Step 5: Commit** `feat: record wand and lamp events in a reset-surviving log`.

### Task 5: Lamp answers the roll call and chunk requests

**Files:**
- Modify: `bench/Deluminator/src/lamp/lamp_main.cpp`

**Interfaces:**
- Consumes: `LogPollMsg`, `LogInfoMsg`, `LogReqMsg`, `LogChunkMsg` (Task 2), `devlog()` (Task 4), `EventLog::copy` (Task 1).

- [ ] **Step 1: In `handleRadio()`, handle `LogPoll`.** Schedule a `LogInfo` reply at `millis() + DELUMINATOR_LAMP_ID * 15` from `loop()`. Don't `delay`: the lamp must keep servicing IR and the ring. The reply echoes the nonce, carries `lampMillis` taken at send time, and includes `firstSeq`, `nextSeq` and `bootSeq`.
- [ ] **Step 2: Handle `LogReq`** by replying straight away with `LogChunk`: `copy(fromSeq, events, 19, actualFrom)`, `fromSeq = actualFrom`, and `lampMillis` taken just before the send. The pull's own traffic is not logged.
- [ ] **Step 3: Compile all three targets.** Expected: pass.
- [ ] **Step 4: Commit** `feat: lamps serve their event log over ESP-NOW`.

### Task 6: Wand `L` command: roll call, pull, merged timeline

**Files:**
- Create: `bench/Deluminator/src/wand/logpull.h`, `bench/Deluminator/src/wand/logpull.cpp`
- Modify: `bench/Deluminator/src/wand/wand_main.cpp` (the `L` key and the help text), `bench/Deluminator/src/wand/flow.h` / `flow.cpp` (`bool flowIdle();`, true when the state is Closed or Done and no trial is running)

**Interfaces:**
- Consumes: Tasks 1–3, `devlog()` (Task 4), `radioBroadcast`, `radioSend`, `radioEnsurePeer` and `radioReceive`.
- Produces: `void logPullRun();`. It blocks and prints the timeline.

- [ ] **Step 1: Implement `logPullRun()`.**
  - Refuse with `[LOGPULL] Refused while <state>` unless `flowIdle()`.
  - Choose a random nonce and broadcast `LogPoll`. For 300 ms, collect `LogInfo` replies with a matching nonce, keyed by MAC, and add each sender as a peer. Any packet that isn't a log message is dropped while the pull runs.
  - For each lamp in ID order, run a `ChunkPuller(first, next, 5)` loop: send `LogReq` and wait up to 100 ms for a `LogChunk` with a matching nonce from that MAC. The offset comes from the first chunk: `int64_t(millis()) - lampMillis`.
  - Hold every event in a static array of `SourcedEvent`, sized 128 for the wand plus 128 for each of 4 lamps.
  - Print a header with `[LOGPULL] wand now <millis>`, one line per lamp (`L02: 128 events, offset +3412 ms` or `L03: no log (chunk 3 lost after 5 tries)`), and lamps that didn't answer the roll call as `no reply to roll call` when their ID is in 1..4.
  - Print `[LOG] ` plus `formatTimelineLine` for each sorted event, then `[LOGPULL] done`.
- [ ] **Step 2: Wire the `L` key and update the `?` help text.**
- [ ] **Step 3: Compile all three targets.** Expected: pass.
- [ ] **Step 4: Bench check.** Flash the wand and at least one lamp, cause a transfer, and press `L`. Expected: the timeline shows the wand's `START_TX txn N` and the lamp's `START_RX txn N` a few ms apart, then `AckTx` and `AckRx`. Record the board, firmware and wiring per AGENTS.md.
- [ ] **Step 5: Commit** `feat: wand pulls and merges lamp event logs with L`.

### Task 7: Capture script and docs

**Files:**
- Create: `scripts/pull_logs.py`, `tests/test_pull_logs.py`
- Modify: `README.md` (command table), `bench/results/README.md` (procedure pointer), and a new procedure file `bench/results/2026-12-02-radio-log-pull.md` (how to run a distance test: wand at a measured distance, transfers, then `L`)

**Interfaces:**
- Produces: `pull_logs.py --port <dev> [--out PATH] [--timeout 15]`. It opens the port with DTR and RTS deasserted, sends `L`, reads until `[LOGPULL] done` or the timeout, writes to `event_log_path`-style naming `artifacts/bench/runs/<YYYY-MM-DD>-logpull-<HHMMSS>.log`, and exits non-zero on a timeout.
  - Testable helpers: `default_out_path(now: datetime) -> Path` and `is_done(line: str) -> bool`.

- [ ] **Step 1: Write the failing tests** `test_default_out_path_format` (2026-12-02 14:03:05 → `…/artifacts/bench/runs/2026-12-02-logpull-140305.log`) and `test_is_done`.
- [ ] **Step 2: Run `make test-python`.** Expected: FAIL (import error).
- [ ] **Step 3: Implement `pull_logs.py`** with pyserial, following the port-opening style of `scripts/ir_observer.py`.
- [ ] **Step 4: Run `make test`.** Expected: all pass.
- [ ] **Step 5: Commit** `feat: add log pull capture script and bench procedure`.
