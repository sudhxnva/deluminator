# Wand choreography delayed ~15 s after the lamp changed (December 2, 2026)

**Symptom.** A lamp lit or went dark right away, but the wand's stack update, tip fade, whoosh
and haptics all played together about 10-15 s later.

**Hardware.** Wand: XIAO ESP32-S3 on the rev C perfboard (`DELUMINATOR_WAND_WIRING` 2), 8-pixel
stick + 12-pixel ring, connected to a Mac over USB. Lamp L01 (C3) aimed with the IR LED.

**Cause.** The XIAO S3 build uses the hardware USB CDC (`ARDUINO_USB_MODE=1`). In ESP32 core
3.3.11, `HWCDC::write` waits up to 20 x 100 ms per call when USB is alive but the host is not
reading the port (`max_consec_timeouts` in `HWCDC.cpp`). The lamp changes as soon as it sends
its ACK, but the wand prints several lines between START and the ACK handler, so its loop froze
for seconds. On a USB power bank there is no host, prints return at once, which is why it only
happened sometimes.

**Fix.** `Serial.setTxTimeoutMs(0)` right after `Serial.begin` on the wand and lamps (guarded by
`ARDUINO_USB_CDC_ON_BOOT`). Unread log lines are dropped instead of blocking. A loop-stall
counter (`[DIAG]`, shown by serial `s`) stays in the wand to catch any future blocking.

**Verification.** Before: worst stall 5965 ms in AwaitAck, 14 stalls over one closed-port cap
cycle. After: 0 stalls over 77 s including two closed-port transfers. Lamp firmware with the fix
compiles (C3 and classic) but was not re-flashed. [Evidence](evidence/2026-12-02-wand-serial-stall.txt)
