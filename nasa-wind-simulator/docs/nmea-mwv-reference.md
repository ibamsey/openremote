# NMEA MWV Reference (NASA Clipper / this boat)

Primary source: OpenPlotter SignalK raw logs (`/home/pi/.signalk/skserver-raw_*.log`). Secondary: [NASA Clipper Wireless Wind](https://www.nasamarine.com/product/clipper-wireless-wind/), [SVB manual](https://media1.svb-media.de/media/snr/504261/pdf/manual_en_2014-10-27.pdf).

## Physical layer

| Parameter | Value |
|-----------|-------|
| Baud rate | **4800** |
| Data bits | 8 |
| Parity | None |
| Stop bits | 1 |
| Electrical | 0–12 V NMEA on instrument port; **direct Pi GPIO = standard TTL (invert=false)** |
| ESP32 → Pi GPIO9 (RXD4) | 4800 8N1, **invert=false**, GPIO17 TX, GND common |
| ESP32 → OpenPlotter NMEA terminal | 4800 8N1, **invert=true** (NMEA idle-LOW) |

## Sentence format

Talker **`WI`** (wind instrument), type **`MWV`**:

```
$WIMWV,<angle>,R,<speed>,N,<status>*<checksum><CR>
```

| Field | This boat | Notes |
|-------|-----------|-------|
| angle | 0–359 integer | Apparent wind angle degrees |
| reference | `R` | Relative (apparent) — always `R` in captured logs |
| speed | e.g. `12.6` | Knots, one decimal typical |
| speed unit | `N` | Knots |
| status | `A` | `A` = valid, `V` = invalid |
| line ending | **CR only** (`\r`) | Not CRLF on this boat |

Example from Aug 21 2026 log:

```
$WIMWV,246,R,5.6,N,A*3E
```

## Checksum

XOR of all bytes between `$` (exclusive) and `*` (exclusive), formatted as two uppercase hex digits.

```text
Body: WIMWV,246,R,5.6,N,A
Checksum: *3E
```

Verify with emulator or:

```python
def cs(s):
    x = 0
    for c in s[1:].split('*')[0]:
        x ^= ord(c)
    return f"{x:02X}"
```

## Update rate

| Metric | Measured |
|--------|----------|
| Interval | ~100 ms average (10 Hz) |
| Sentences/hour | ~35,854–35,867 in healthy hourly log files |
| Healthy threshold | ≥ 30k/hour (see [openplotter/README.md](../../openplotter/README.md)) |

## SignalK log wrapper

Raw log lines prefix wire data:

```
1787324400050;N;$WIMWV,246,R,5.6,N,A*3E
```

Strip everything through `;N;` to recover the NMEA sentence for replay.

## Known quirks

| Quirk | This boat | Emulator support |
|-------|-----------|------------------|
| CR-only (no LF) | Yes | Default (`crlf off`) |
| CRLF | Some community reports | `crlf on` toggle |
| Garbled prefix | When serial port contended | See `fixtures/mwv-garbled-samples.txt` |
| Bad checksum | Rare | `fault N` CLI command |

## Extraction

```bash
python3 openplotter/extract-mwv-fixtures.py skserver-raw_2026-08-21T16.log
```

Fixtures: [../fixtures/](../fixtures/).
