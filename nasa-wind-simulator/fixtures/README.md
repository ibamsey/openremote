# MWV fixture files

Real `$WIMWV` sentences extracted from OpenPlotter SignalK raw logs (`/home/pi/.signalk/skserver-raw_*.log`).

Extract with:

```bash
scp openplotter/extract-mwv-fixtures.py pi@10.0.2.106:/tmp/
ssh pi@10.0.2.106 "python3 /tmp/extract-mwv-fixtures.py skserver-raw_2026-08-21T16.log skserver-raw_2026-08-27T16.log skserver-raw_2026-08-21T13.log"
scp pi@10.0.2.106:/tmp/mwv-fixtures.txt nasa-wind-simulator/fixtures/mwv-healthy-aug21.txt
scp pi@10.0.2.106:/tmp/mwv-garbled-samples.txt nasa-wind-simulator/fixtures/
```

| File | Source | Purpose |
|------|--------|---------|
| `mwv-healthy-aug21.txt` | Aug 21 & 27 hourly logs | Replay scenario — 100 clean sentences @ boat format |
| `mwv-garbled-samples.txt` | Aug 21 13:00 session | Serial port contention artifact (prefix corruption) |

Wire format: `$WIMWV,<angle>,R,<speed>,N,A*<checksum>` with CR-only line ending when transmitted.
