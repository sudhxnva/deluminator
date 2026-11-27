# Multi-lamp targeting at approximately 6 ft

**Date** November 25, 2026, 14:53:23–14:57:44 Mountain Time.

**Setup** All four lamps were active. From left to right they were **04 → 02 → 01 → 03**, approximately **2 ft** apart. The wand was roughly **6 ft** away. The dashboard recorded the wand’s ESP-NOW replies.

**Run status** This export covers **24 of the planned 40 shots**, with six scored shots per lamp. Four shots per lamp remained at export time.

## Dashboard results

| Aimed at | Scored | Correct | Incorrect | Ambiguous | Missing | Inconclusive |
|---|---:|---:|---:|---:|---:|---:|
| 01 | 6 | 0 | 0 | 6 | 0 | 0 |
| 02 | 6 | 0 | 0 | 6 | 0 | 0 |
| 03 | 6 | 5 | 0 | 1 | 0 | 0 |
| 04 | 6 | 0 | 0 | 6 | 0 | 0 |
| **Total** | **24** | **5** | **0** | **19** | **0** | **0** |

Correct means only the intended lamp replied. Incorrect means only a different lamp replied. Ambiguous means multiple lamps replied. Missing means the wand recorded no replies.

## Receiver indicators and dashboard replies

The receiver lights were observed by eye and reported by the operator. The reply combinations come from the wand’s log. The number in parentheses is the shot count for that combination.

| Aimed at | Receiver lights reported | Lamps that replied together (shots) |
|---|---|---|
| 04 | 02, 04 | 02, 04 (6) |
| 02 | 01, 02, 03, 04 | 01, 02 (4)<br>01, 02, 04 (2) |
| 01 | Unrecorded | 01, 02, 03 (5)<br>01, 03 (1) |
| 03 | 01, 03 | 03 (5)<br>01, 03 (1) |

## Source files

- [Exported dashboard results with all 24 individual shots](targeting-6ft-2026-11-25.json)
- [Original dashboard serial and event log](evidence/ir-test-dashboard-20261125-145035-690725.jsonl)
