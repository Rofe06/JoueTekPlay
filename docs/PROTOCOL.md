# Joué Play: MIDI protocol notes

Observations from captures of a Joué Play board (firmware tag `IFO23`), made on
Linux with `aseqdump` on 2026-11-30. Nothing here comes from an official
specification: everything is reverse-engineered and may change with firmware.

## USB

| Field | Value |
|---|---|
| Vendor / product id | `1f87:0011` (Stantum) |
| USB strings | Manufacturer `Joue`, product `Joue` |
| Interfaces | One USB MIDI Streaming interface (EP 1 IN / EP 1 OUT), no vendor or HID interface |

The board exposes two MIDI ports in each direction:

| Port | Carries |
|---|---|
| `Joue Play` | Performance data: notes, CC, pitch bend |
| `Joue Edit` | SysEx, including the pad notifications below |

The board alone plays nothing: notes are only sent while a pad is on it.

## Pad detection

### Notification when a pad is put on or removed

The board sends one SysEx on **`Joue Edit`**, unprompted, each time a pad is put
on or removed. It is a Universal SysEx **File Dump Header**:

```
F0 7E 01 07 01 01 42 49 4E 20 00 00 00 00 49 46 4F 32 33 5F <pad id> F7
      |  |  |  |  '--- "BIN " --' '- length 0 -' '- "IFO23_" -'
      |  |  |  '- source device
      |  |  '- 01: header
      |  '- 07: file dump
      '- device id
```

The "file name" is `IFO23_<pad id>`. The pad id is **empty when the pad is removed**.

| Pad | Pad id | Notification (name part) |
|---|---|---|
| Piano | `22031500` | `IFO23_22031500` |
| Keys | `23031300` | `IFO23_23031300` |
| Guitar | `24031400` | `IFO23_24031400` |
| Drum | `25031600` | `IFO23_25031600` |
| *(removed)* | *(empty)* | `IFO23_` |

The first two digits look like the pad model; the meaning of the remaining
digits is unknown. Only one pad of each type has been captured so far, so the
mapping uses the first two digits.

The board does **not** send this notification at startup or when the app
connects: if a pad is already on the board, nothing tells us which one.

The board does not answer a standard Identity Request (`F0 7E 7F 06 01 F7`) on
either port.

### Fallback: MIDI channel

Each pad plays on its own MIDI channel (default configuration):

| Pad | Channel (1-16) | Other messages seen |
|---|---|---|
| Drum | 1 | CC 12 |
| Guitar | 2 | Pitch bend, CC 12 / 13 |
| Keys | 10 | CC 74, occasional pitch bend |
| Piano | 12 | Pitch bend, CC 74 |

The app uses this to guess the pad until a notification is received. It is a
heuristic: the channels may be configurable in Joué's own software.

## Open questions

- Is there a request that makes the board report the current pad (e.g. a File
  Dump Request on `Joue Edit`)? That would remove the need for the channel fallback.
- Do the digits after the pad model change between two pads of the same type?
- Are the channels fixed, or configurable from the Joué editor?
