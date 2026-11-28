# Deluminator interaction firmware — design

Date: November 27, 2026 (Friday). Demo: Wednesday, December 2, 2026.
Target hardware: the [bench setup](../../../bench/SETUP.md) (XIAO ESP32-S3 wand,
four lamps), with the tip LED change below. The perfboard build should reuse
this firmware with only pin/config changes.

## Intent

A wand in the user's hand "sucks" light out of a lamp and stores it, then
puts it back into another lamp, Harry-Potter style. It is a class
proof-of-concept: what matters is that the demo behaves **predictably and
stably**, then that it is built fast. Software should be feature-complete by
Sunday/Monday so Monday–Tuesday is for assembly, fixing and edge cases. Cheap
reliability beats efficiency or scale. All ESPs are under our control and can
be reflashed with hard-coded IDs and addresses.

## Goals

- Cap open → aim → exactly one transaction (capture, release or merge) with
  one lamp, with synchronized lamp fade, wand LED animation, sound and haptics.
- Correctly pick the aimed-at lamp when several lamps hear the IR, and never
  guess when it can't tell.
- Build in phases so a working MVP exists early and features layer on.

## Non-goals

- Dynamic lamp pairing, more than a handful of lamps, security, OTA, power
  optimization, persistence across reboots.
- Production-grade protocol. Simple, versioned, checked messages are enough.

## Anti-goals (would make it a failure even if it "works")

- A transfer that visibly happens on one side but not the other (light lost
  or duplicated) in normal operation.
- The wand acting on the wrong lamp because it guessed between two.
- Behavior that depends on timing luck (e.g. cap bounce triggering twice).

## Hardware changes from the bench setup

- **Tip pixel:** one WS2812 pixel is cut from the strip and wired to the top
  of the wand, still at the end of the same chain. The strip on **D4** becomes
  **5 pixels**: indices 0–3 are side stack slots (0 = bottom, nearest DIN),
  index 4 is the tip. The white tip LED on D9 is retired.
- **Give button (optional, phase 4):** a tactile switch from **D9** to GND,
  read with the internal pull-up. Firmware must behave correctly with no
  button wired (reads as not pressed).
- **IR beam narrowing:** a short black tube over the IR LED (heat-shrink or
  painted straw). No firmware impact.
- Lamps: 12-pixel WS2812 GRB ring each, IR receiver as in the bench setup.
  Ring data: **GPIO0** on the C3 SuperMinis (Lamps 01–03, as in `LampRing`);
  **GPIO4** (pin labeled D4) on the Elegoo classic ESP32 (Lamp 04), next to
  the IR receiver on D15. GPIO4 is preferred over GPIO5 because GPIO5 is a
  strapping pin. The Lamp sketch needs a classic-ESP32 pin block as well as
  the C3 one.
- The physical ring, 5-pixel chain and button wiring are not yet verified, so
  early phases must be checkable through serial commands and logs alone.

## User-facing behavior

### Stack model

Capacity **5**: four side slots plus the tip. It is LIFO.

- A capture lands on the **tip**.
- On cap close, a lit tip animates **down** the side strip into the lowest
  free side slot. If all four side slots are full, the tip stays lit (wand is
  full).
- So on cap open, the tip is unlit unless the wand is full.
- A give (release or merge) uses the tip color. If the tip is unlit, the top
  side color first animates **up** the strip to the tip, then is sent.

### Decision table (one cap opening)

Inputs: the selected lamp's reported state, the wand stack, and whether the
give button was held **at the moment the cap opened** (latched for that
opening).

| Lamp | Wand | Button | Result |
|---|---|---|---|
| Lit | Not full | Not held | **Capture**: lamp fades out, its color lands on the tip |
| Lit | Not full | Held | **Merge** (if wand has a color), else *empty* cue |
| Lit | Full | Any | **Merge** (fallback rule — works with no button) |
| Dark | Has a color | Any | **Release**: top color goes to the lamp |
| Dark | Empty | Any | *Empty* cue |

**Merge:** the wand's top color leaves the wand (pop) and the lamp fades from
its color to the mixed color. Mixing = per-channel average, then scaled so the
largest channel returns to full brightness (red + blue → purple, red + green →
yellow, not dim olive). A red/blue split on the ring is a stretch goal only.

### Searching and no-op cases

While the cap is open and no transaction has completed, the wand repeats
discovery continuously.

| Situation | Feedback | Then |
|---|---|---|
| No lamp replied | Faint pulse on the tip pixel; no sound, no haptics | Keep searching |
| Several lamps, can't tell apart | *Ambiguous* sound + haptic pattern | Keep searching (cue rate-limited, ≥ 2 s apart) |
| Empty wand at dark lamp (or button held, empty wand, lit lamp) | *Empty* sound + haptic pattern | Keep searching (cue rate-limited, ≥ 2 s apart) |
| Transaction succeeded | Full animation | Opening is used up; nothing more until cap closes and reopens |
| Transaction failed (lamp never acknowledged) | *Fizzle* cue, wand stack unchanged | Keep searching |

### Transfer choreography

Capture (lamp → wand): lamp ring fades out (~600 ms) → short gap (~200 ms,
"light in flight") → tip pixel fades in to the lamp's color (~400 ms). Sound:
*capture whoosh*. Haptics: front motor strong at the start, ramping down while
the back motor ramps up — the feeling of something travelling front → back.

Release / merge (wand → lamp): reverse. (If needed, side → tip move first.)
Tip fades out → gap → lamp fades in to the new color. Sound: *release
whoosh*. Haptics: back → front.

Exact durations and haptic curves are tuning constants in one config header.

### Cap handling

- Hall input is debounced (state must hold ~50 ms) so bounce cannot start
  two openings.
- Cap closed during **searching**: stop IR immediately, no cue.
- Cap closed during a **transfer**: the transfer finishes (both sides already
  committed), then the close behavior (tip → stack) runs. Never abort a
  transfer halfway.
- The Hall polarity is a config constant (open level still to be verified on
  the hinged cap).

### Persistence, initial state and reset

State survives power loss using the ESP32's built-in flash (NVS, through the
Arduino `Preferences` library). No extra hardware.

- **Lamp** saves `lit` + color at the moment it commits a `START` (before
  its fade runs). On boot it restores and shows that state.
- **Wand** saves the stack (count + up to 5 colors) at the moment it commits
  on `START_ACK OK`, and on every settle. On boot it restores the stack and
  renders it as settled (tip → side slot if there is room), as if the cap had
  just closed.
- Writes happen once per transaction, so flash wear is negligible.
- A store is only written as a whole record with a version byte; a missing or
  unrecognized record falls back to defaults.
- Accepted gap: power lost in the few ms between the lamp's save and the
  wand's save can lose or duplicate one light, the same class of gap as a
  fully lost ACK.
- Defaults (first boot or after reset): Lamp 01 red, 02 green, 03 blue,
  04 amber, all lit. Wand empty.
- **Reset:** serial `r` on any board restores its own defaults and clears its
  saved state. Serial `R` on the wand also sends a `RESET` message to all four
  lamps, so the demo can be reset from one console. The wand may not know
  every lamp's MAC yet, so `RESET` goes to the ESP-NOW broadcast address and
  lamps accept it only from the wand's MAC.

## Approaches considered

### Lamp selection when several reply

- **A. Frame count** — wand sends 5 identical frames, lamps report how many
  they decoded, clear winner wins. Small change; ties at close range.
- **B. Strength ladder** — frames sent weak → strong, each carrying its
  level; lamps report the weakest level heard. Better separation, but needs a
  custom IR transmit path (ESP32 RMT with variable carrier duty) and bench
  tuning, ~half a day, some risk.
- **C. Hardware tube** on the IR LED. Nearly free, combines with either.

**Chosen:** protocol designed for B, ship A first, add C now. Every IR frame
carries a level field from day one; in phase 1 all frames are sent at the same
level, so the lamp's report reduces to a frame count. If the tube and wider
demo spacing are enough, stop there; otherwise B is a firmware-only upgrade
with no protocol change. A "can't tell" result is never resolved by guessing.

### Code structure

- Extend `bench/IRBasic` (already a 460-line test harness) — rejected, mixes
  demo logic into test tooling.
- **Chosen (builder's call):** new sketches `bench/Wand/` and `bench/Lamp/`,
  sharing one protocol header covered by `make test`. `IRBasic` and the
  dashboard stay untouched as range/targeting test tools.

### Audio

Start with sounds generated in code (filtered noise sweeps, simple tones), so
there is no asset dependency. The user will supply MP3s later; those are
**converted offline to raw 16-bit PCM** and embedded as arrays in flash
(~96 KB per second at 48 kHz mono), avoiding an MP3 decoder on the ESP32. The
audio module exposes "play cue X"; swapping generated tones for clips changes
data, not callers.

## Architecture

### Roles

- **Wand** is the coordinator: owns the stack, runs discovery, decides the
  action, drives the transaction, plays all wand-side feedback.
- **Lamp** is the source of truth for its own on/off state and color. It
  only reacts: replies to IR, executes commands, animates its ring.

### Addressing

- Lamps know the wand's MAC (hard-coded, as today in `BenchConfig.h`).
- The wand needs **no ID→MAC table**: it learns each lamp's MAC from the
  source address of its reply and adds it as an ESP-NOW peer on first contact.
- Lamp IDs (1–4) stay compile-time per board, as today.
- ESP-NOW on a fixed channel (1), unicast in both directions so the MAC-layer
  acknowledgment and retries apply.

### IR discovery frame (32-bit, NEC timing, 38 kHz)

Keeps the current shape (tag + CRC so noise and partial decodes are rejected)
but splits the session field:

| Bits | Field |
|---|---|
| 0–11 | session (12 bits, non-zero, wraps) |
| 12–15 | strength level 0–15 (phase 1: always the same value) |
| 16–23 | tag `0xD7` |
| 24–31 | CRC-8 over bits 0–15 (existing algorithm) |

A burst is 5 frames. The lamp collects frames for one session until a short
quiet gap (or the burst duration elapses), then sends one HELLO.

### ESP-NOW messages

All messages start with a common header: `version` (u8), `type` (u8),
`lamp` (u8, lamp ID). Fixed-size packed structs, length-checked on receive,
unknown version/type dropped.

| Type | Direction | Payload | Purpose |
|---|---|---|---|
| `HELLO` | lamp → wand | session (u16), framesHeard (u8), weakestLevel (u8), lit (u8), color R,G,B | "I saw your IR, here's my state and how well I heard you" |
| `START` | wand → lamp | txn (u16), action (CAPTURE/RELEASE/MERGE), expectLit (u8), color R,G,B (for RELEASE/MERGE) | Begin the transfer |
| `START_ACK` | lamp → wand | txn (u16), result (OK/REJECTED), resulting lit + color | Lamp has committed and started its fade (or refused) |
| `RESET` | wand → broadcast | none | Lamps restore defaults and clear saved state (accepted only from the wand MAC) |

### Selection rule (wand)

Within the reply window of one discovery attempt, score each HELLO by
(weakestLevel ascending, then framesHeard descending). The best lamp wins only
if it beats the runner-up by a clear margin (phase 1: at least 2 more frames;
with the ladder: a weaker level). Otherwise the attempt is *ambiguous*. One
reply = selected. The margin values are config constants tuned on the bench.

### Transaction handshake

1. Wand sends `START` with a new `txn` and the lamp state it expects
   (from HELLO).
2. Lamp, on a new txn: if its actual state matches `expectLit`, commit the
   state change, start the fade, reply `START_ACK OK`; otherwise reply
   `REJECTED` and do nothing. The lamp remembers the last txn and its reply;
   a duplicate `START` with the same txn just re-sends the stored reply and
   never re-runs the fade.
3. Wand starts its own animation/sound/haptics **on receiving `START_ACK OK`**
   and commits its stack change at the same moment. ESP-NOW latency is a few
   ms, so no clock sync is needed.
4. No ACK within ~40 ms → resend the same `START`; give up after ~5 tries →
   *fizzle*, wand stack unchanged, resume searching. (Known, accepted gap: if
   the lamp committed but every ACK was lost, the light is lost/duplicated.
   Unicast ESP-NOW retries make this rare; it is not handled further.)

The lamp's fade timing is a constant on the lamp; the wand's "gap then tip"
timing is relative to the ACK, so both sides line up.

### Wand state machine

`CLOSED → SEARCHING → (TRANSFERRING) → DONE → CLOSED`

- CLOSED: idle; on cap close entry, run tip → stack settle animation.
- SEARCHING: loop discovery attempts (burst + reply window, target ≤ ~600 ms
  per attempt), evaluate, apply the decision table, play no-op cues.
- TRANSFERRING: handshake + choreography; ignores cap close until finished.
- DONE: opening used up; wait for cap close.

### Module boundaries

Wand: `cap` (Hall + debounce + polarity), `button`, `strip` (5 pixels, stack
rendering, animations), `haptics` (two motors, intensity curves on D7/D6),
`audio` (I²S on D0–D2, cues), `ir_tx` (bursts with levels), `radio`
(ESP-NOW, peers, message queue), `stack` + `decision` (pure logic,
host-testable), and the state machine. Lamp: `ir_rx`, `radio`, `ring`
(fades), `lamp_state`. Pins and tuning constants live in one config header
per sketch. All animations are non-blocking (millis-based) so radio and cap
handling stay responsive.

### Testability

- Pure logic — frame encode/decode, message structs, selection rule, decision
  table, stack push/pop/settle, color mixing — is plain C++ in the shared
  header(s) and covered by `make test`.
- Both sketches log every state transition and message to serial, and accept
  serial commands to simulate cap open/close and button so the flow can be
  exercised before the Hall sensor and button are physically verified.

## Phases

| Phase | Delivers | Done when |
|---|---|---|
| 0 | Shared protocol + logic header, host tests | `make test` passes |
| 1 | Lamp sketch: ring, state, IR burst → HELLO, START/ACK, fades | Lamp fades on a START sent from the wand serial console |
| 2 | Wand core: cap (with serial simulation), discovery + selection, decision table, handshake, strip animations. **Early checkpoint:** as soon as HELLO carries framesHeard, run a multi-lamp trial at demo spacing and log per-lamp frame counts, to learn whether frame-count selection separates lamps at all | End-to-end capture/release between wand and lamps with LEDs only; frame-count trial logged |
| 3 | Haptics and generated audio cues, all no-op cues | Full choreography on the bench |
| 4 | Give button + merge; tube on IR LED; bench tuning of selection margins | Merge works; multi-lamp trial at demo spacing gives no wrong picks |
| 5 | Polish: user's MP3s → PCM clips, timing tuning; stretch: strength ladder, split colors | Demo rehearsal |

Target: phases 0–3 by Saturday night, 4 by Sunday, 5 Monday.

**Selectivity priority (decided):** the strength ladder stays a stretch goal.
Lamp separation at the demo comes from spacing the lamps as far apart as the
room allows plus the heat-shrink tube on the IR LED. Selection margins are
tuned at that layout in phase 4. An occasional *ambiguous* cue in the demo is
acceptable. A wrong pick is not.

## Builder's calls (recorded)

- `MERGE` carries the wand's raw tip color; the **lamp** computes the mix,
  since the lamp owns its color. `START_ACK` returns the resulting color.
- On `REJECTED` (lamp state changed since HELLO), the wand plays nothing,
  leaves its stack unchanged and resumes searching; the next HELLO has the
  fresh state.
- Which motor is "front" (IR side) is a config constant.
- Transaction numbers start from a random value at boot, so a rebooted wand
  can't collide with a lamp's remembered last txn.
- When the wand is full, the tip stays solidly lit while searching (no pulse).

## Left to the builder

Exact timings, haptic curves, cue designs, burst spacing and reply window,
retry counts, selection margins, file split within each sketch, serial
command letters, whether PlatformIO gets environments for the new sketches.
Update `docs/PROJECT.md` with the durable decisions (tip pixel, protocol
change, stack model) once implemented, per `AGENTS.md`.
