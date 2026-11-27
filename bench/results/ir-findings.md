# Deluminator bench test results

**Test dates:** November 24–25, 2026, Mountain Time. This report covers the XIAO ESP32-S3 breadboard setup. Distances and line-of-sight conditions come from the bench notes. The dashboard logs record shot outcomes and do not record distance or lighting per shot.

## Setup and firmware verification

| Device | Board | IR signal | Observed after flashing |
|---|---|---|---|
| Wand | Seeed Studio XIAO ESP32-S3 | D8 / GPIO7, transmitter | USB serial status reported ready and disarmed. Station MAC was `44:BD:8D:70:D8:34`. |
| Lamp 01 | ESP32-C3 SuperMini | GPIO4, receiver signal | Reported ID 01. Idle GPIO high, 0 edges in 5 s. |
| Lamp 02 | ESP32-C3 SuperMini | GPIO4, receiver signal | Reported ID 02. Idle GPIO high, 0 edges in 5 s. |
| Lamp 03 | ESP32-C3 SuperMini | GPIO4, receiver signal | Reported ID 03. Idle GPIO high, 0 edges in 5 s. |
| Lamp 04 | Elegoo ESP32 DevKit | GPIO15, receiver signal | Reported ID 04. Idle GPIO high, 0 edges in 5 s. |

- The reported transmitter circuit used a generic IR emitter, a 3.3 V supply, a 330 Ω series resistor, and a 2N2222A. Emitter current was not measured. The wand antenna was connected, as reported by the operator.
- Each discovery shot sent three complete 32-bit NEC-timed frames on a 38 kHz carrier at 30% duty. Frame starts were configured 120 ms apart. ESP-NOW used channel 1 with a 750 ms reply window. Lamp 02 firmware set `RADIO_TX_POWER=34` in ESP-IDF quarter-dBm units.
- The wand initially printed an all-zero station MAC on startup. After the firmware update and reflash, the startup MAC matched the address reported by the flasher. The wand later remained visible over USB and ready in the dashboard more than two minutes after boot when the red indicator was reported off.
- The four standalone Arduino sketches compiled, including the five board configurations for `IRBasic`. The C++ protocol tests passed. The last Python suite run passed 12 tests. The wand-only dashboard was also exercised with a simulated Lamp 04 shot.
- Physical haptic, white tip LED, strip, speaker, and Hall-effect results were not recorded in this bench series.

## Initial wand-only targeting trials

The first 25 dashboard shots were logged alongside operator observations that shots worked at approximately 2–3 ft, misses occurred farther away, and Lamps 02 and 03 were approximately 2 ft apart. Individual shot distances, angles, and lighting were not recorded. The counts below are based on ESP-NOW replies received by the wand.

| Aimed at | Shots | Intended lamp only | Other lamp only | Multiple lamps | No reply |
|---|---:|---:|---:|---:|---:|
| Lamp 01 | 9 | 3 | 3 | 0 | 3 |
| Lamp 02 | 9 | 1 | 0 | 2 | 6 |
| Lamp 03 | 2 | 2 | 0 | 0 | 0 |
| Lamp 04 | 5 | 2 | 0 | 0 | 3 |
| **Total** | **25** | **8** | **3** | **2** | **12** |

The three other-lamp replies while aimed at Lamp 01 were from Lamp 02 once and Lamp 03 twice. Lamps 02 and 03 both replied on the two multiple-lamp shots. Seven additional dashboard shots aimed at Lamp 02 outside the runs tabulated below had no distance recorded. Two selected Lamp 02 only and five returned `NO_TARGET`.

Sources: [initial dashboard log](evidence/ir-test-dashboard-20261124-233042-239783.jsonl) and [additional dashboard log](evidence/ir-test-dashboard-20261125-002327-530303.jsonl).

## Lamp 02 single shots with both USB consoles monitored

| Session | Distance | Valid IR frames at Lamp 02 | Lamp 02 reply status | Wand result |
|---|---|---:|---|---|
| 36967 | Unrecorded | 0, no frame logged | No discovery reply logged | `NO_TARGET` |
| 36968 | Unrecorded | 0, no frame logged | No discovery reply logged | `NO_TARGET` |
| 36969 | 2.5 ft | 3 of 3 | 3 acknowledged | `TARGET_ACQUIRED: Lamp 02` |
| 36970 | 4 ft | 3 of 3 | 0 acknowledged, 3 failed | `NO_TARGET` |
| 36971 | 4 ft | 3 of 3 | 3 acknowledged | `TARGET_ACQUIRED: Lamp 02` |

- The wand logged three frame transmissions for each shot. GPIO4 had 0 edges in the five-second sample containing session 36968. It had 204 edges in the five-second samples for sessions 36969–36971.
- With Lamp 02 visible on USB and the wand absent from USB, an initial radio-only probe reported no acknowledgment. Once both USB connections were present, the radio-only probe immediately before the first two rows was acknowledged. Three radio-only probes immediately after session 36970 were also acknowledged.
- The wand data is in the [dashboard log](evidence/ir-test-dashboard-20261124-233042-239783.jsonl). Lamp GPIO, frame, and reply-status observations for these single shots were recorded in the bench chat from the live serial console.

## Two 10-shot Lamp 02 runs at 4 ft

Shots were spaced two seconds apart. Lamp 02 and the wand were both monitored over USB.

| Run | Shots | Lamp 02 only | Ambiguous | No reply | Valid IR frames at Lamp 02 | Lamp 02 radio replies acknowledged | Lamp 02 radio replies failed |
|---|---:|---:|---:|---:|---:|---:|---:|
| [Run 1](evidence/ir-test-4ft-10shots-20261125-002258-865864.jsonl) | 10 | 10 | 0 | 0 | 30 | 30 | 0 |
| [Run 2](evidence/ir-test-4ft-10shots-20261125-002511-193568.jsonl) | 10 | 6 | 3 | 1 | 30 | 24 | 6 |

In Run 2, Lamps 02 and 03 both replied on shots 3, 4, and 5. Lamp 02 reported two failed replies on shot 1, one on shot 9, and three on shot 10. The wand returned `NO_TARGET` on shot 10. The wand confirmed disarm after both runs.

## Radio-only comparison at 3 ft

Probes were sent 500 ms apart with the IR emitter idle.

| Lamp | Board | Sent | Acknowledged | Failed or timed out |
|---|---|---:|---:|---:|
| [02](evidence/radio-probe-3ft-lamp02-20261125-134631-545406.jsonl) | ESP32-C3 SuperMini | 30 | 30 | 0 |
| [03](evidence/radio-probe-3ft-lamp03-20261125-134802-581721.jsonl) | ESP32-C3 SuperMini | 30 | 30 | 0 |
| [04](evidence/radio-probe-3ft-lamp04-20261125-134947-511806.jsonl) | Elegoo ESP32 DevKit | 30 | 30 | 0 |
| **Total** | | **90** | **90** | **0** |

## Lamp 02 at 6 ft with 330 Ω and 100 Ω

The baseline run used the reported 330 Ω series resistor and a confirmed 6 ft
line-of-sight setup. The operator reported changing the resistor to 100 Ω. The
retest carried forward the 6 ft separation without a new distance measurement.
Each run used ten live shots spaced two seconds apart, with three radio-only
probes after each shot.

| Measurement | 330 Ω baseline | 100 Ω retest |
|---|---:|---:|
| Quiet GPIO4 sample (edges in 5 s) | 0 | 0 |
| GPIO4 sample during shots (edges in 5 s) | 564 | 612 |
| IR frames logged as sent by the wand | 30 | 30 |
| Valid receiver captures at Lamp 02 | 0 | 30 |
| Rejected receiver captures at Lamp 02 | 39 | 0 |
| Lamp 02 discovery replies acknowledged | 0 | 30 |
| Lamp 02 discovery replies failed | 0 | 0 |
| Shots that selected Lamp 02 only | 0 of 10 | 10 of 10 |
| Shots that returned `NO_TARGET` | 10 of 10 | 0 of 10 |
| Radio-only probes acknowledged | 30 of 30 | 30 of 30 |

Of the 39 rejected captures in the baseline, 38 reported zero decoded bits.
One reported 68 pulses and 32 bits. The raw value was `0x1757F0A0`. The
transmitted value for session 61600 was `0x17D7F0A0`, a one-bit difference.
The wand confirmed disarm after both runs.

[330 Ω baseline log](evidence/ir-radio-comparison-6ft-lamp02-20261125-135616-800915.jsonl) ·
[100 Ω retest log](evidence/ir-radio-comparison-6ft-100ohm-lamp02-20261125-141601-723749.jsonl)

## Optical intensity measurement status

The bench runs recorded transitions from the receiver module's digital
output, frame decoding results, and ESP-NOW reply status. No optical
irradiance or photodiode waveform was measured.

## Lamp 02 range sweep

The reported circuit used a 100 Ω LED series resistor and a 1 kΩ transistor
base resistor. Each run used ten shots spaced two seconds apart, with three
IR frames expected per shot. The operator reported the distance. Lamp 02
was monitored over USB at 7–9 ft. The 10 ft and 12 ft runs used the wand alone on USB.

| Distance | Lamp 02 only | Other lamp only | Multiple lamps | No reply | Valid IR frames | Rejected captures | Lamp 02 radio replies acknowledged |
|---|---:|---:|---:|---:|---:|---:|---:|
| [7 ft](evidence/ir-range-7ft-100ohm-lamp02-20261125-142418-399651.jsonl) | 10 | 0 | 0 | 0 | 30 of 30 | 0 | 30 of 30 |
| [8 ft](evidence/ir-range-8ft-100ohm-lamp02-20261125-142558-593882.jsonl) | 10 | 0 | 0 | 0 | 29 of 30 | 1 | 29 of 29 |
| [9 ft](evidence/ir-range-9ft-100ohm-lamp02-20261125-142753-125690.jsonl) | 10 | 0 | 0 | 0 | 30 of 30 | 0 | 30 of 30 |
| [10 ft](evidence/ir-range-10ft-100ohm-lamp02-20261125-143233-398519.jsonl) | 10 | 0 | 0 | 0 | Unmeasured | Unmeasured | Unmeasured per frame |
| [12 ft](evidence/ir-range-12ft-100ohm-lamp02-20261125-143333-577193.jsonl) | 10 | 0 | 0 | 0 | Unmeasured | Unmeasured | Unmeasured per frame |

## Operator context added November 26, 2026

The operator described the existing transmitter module as behaving like a
basic IR LED with only two pins connected. Early testing reportedly worked
reliably at about 3–4 ft. An external transistor driver improved the range
somewhat, and the receiver sometimes showed activity without decoding a
complete command at longer distances. The early module's exact part and
test conditions remain unconfirmed. The logged 6 ft comparison above
captures a similar failure under the 330 Ω condition. Lamp 02 saw edges
and decoded zero valid IR frames, while the wand acknowledged all 30 of
Lamp 02's radio-only probes. The 100 Ω retest and range sweep document
the later performance with the tested driver circuit.
