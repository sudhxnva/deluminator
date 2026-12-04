# Radio log pull: design

Date: 2026-12-02. Status: approved in conversation.

## Intent

Lost START ACKs happen when the wand is a few feet from a lamp, mostly with
Lamp 02 (green, C3, Wi-Fi TX power 8.5 dBm). Catching them needs every board's
log at once. Cabling all the boards at a distance is slow, so the wand pulls
each lamp's recent history over ESP-NOW and prints one merged timeline in wand
time.

## Goals

- One wand command collects the wand's and every reachable lamp's recent
  events, one lamp at a time.
- A single timeline on the wand's clock, accurate to a few ms, ordered by time,
  with transaction numbers linking the wand's lines to the lamp's.
- Record enough to tell "the ACK was lost over the air" from "the ACK arrived
  and was dropped": START/ACK traffic, resends, give-ups, late ACKs, chases,
  NVS save time and ESP-NOW MAC-layer delivery failures.

## Non-goals

- Live streaming of logs while transfers run.
- Persistence across power-off (an event buffer that survives a reset is enough).
- Pulling logs mid-transfer.

## Anti-goals

- Logging must not change timing on the hot path: no Serial or flash writes when
  an event is recorded.
- The pull must not run during a transfer or add radio traffic outside the
  command.

## Constraints

- `RadioPacket::data` is 32 bytes; raise it to 250 (`ESP_NOW_MAX_DATA_LEN`).
- The wand learns lamp MACs only from received packets, so a roll call is needed.
- Wire format changes stay in `bench/Deluminator/src/core/protocol.h`, which only
  the Deluminator sketch uses. New message types are additive; older lamps
  ignore unknown types.
- The pull uses the same flaky link it is debugging. Retry each chunk, and
  report lamps or chunks that never arrive.

## Approaches

1. **Pull over ESP-NOW from the wand (chosen).** No extra hardware or cables,
   and one command does the whole run.
2. Dump each board over USB afterwards. Needs no protocol change, but it still
   means cabling every board, and the classic ESP32 resets when its port opens.
3. A separate ESP32 sniffer on the laptop that every board broadcasts to. That
   adds traffic during transfers, which could mask or cause the very loss
   under test.

## Design

- **Event log (`core/event_log.h`, host-tested).** A ring of 128 events of
  12 bytes each: `uint32 t` (local `millis`), `uint8 code`, `uint8 a`,
  `uint16 b`, `uint32 c`. Each event gets a monotonically increasing sequence
  number, and the log records a boot id. On the device the ring lives in
  `RTC_NOINIT_ATTR` memory, guarded by a magic value, so it survives a reset.
  Recording only copies into RAM.
- **Event codes** are shared, with a decoder that turns each event into one
  text line. The wand prints with the same decoder.
- **Messages.** `LogPoll` (wand broadcast: roll call). `LogInfo` (lamp → wand:
  boot id, current `millis`, first and next sequence numbers; sent after a
  delay of `lampId x 15 ms`). `LogReq` (wand → lamp: starting sequence number).
  `LogChunk` (lamp → wand: current `millis`, starting sequence number, count,
  up to 19 events).
- **Wand command `L`, Closed only, blocking.** The wand prints its own log,
  then runs a roll call with a 300 ms window. It pulls each lamp in ID order,
  stop-and-wait, with a 100 ms timeout and 5 tries per chunk. It prints
  `[LOGPULL]` lines, then the merged timeline. Lamp time is mapped to wand time
  with `offset = wandMillisAtChunkArrival - chunk.lampMillis`; the mapping uses
  the first chunk's offset. Events from an earlier boot are not mapped; they are
  printed with the lamp's own times and marked "before reboot".
- **Delivery failures.** An ESP-NOW send callback records the
  `SendFail` event, with the last byte of the destination MAC and the message
  type.
- **Script.** `scripts/pull_logs.py` sends `L` to the wand's port and saves the
  output to `artifacts/bench/runs/<date>-logpull-<time>.log`.

## Left to the builder

The exact event list, how the timeline is formatted, and whether the wand
records HELLO receipt for every lamp or only for the selected one.
