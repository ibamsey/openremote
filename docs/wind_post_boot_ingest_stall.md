# Wind post-boot ingest stall (documented problem)

**Status:** Root cause **identified on bench 2026-08-30** — SignalK/serialport opens `ttyAMA4` without reliable `4800 raw -echo` termios at boot. **`PRESERIALCOMMAND` fix: 8/8 healthy reboots.** Permanent fix deployed on Pi; see below.

**Related:** [Wind debug protocol](../nasa-wind-simulator/docs/debug-protocol.md), [Wind health monitoring](wind_health_monitoring.md). Stalled-boot journal: [openplotter/incidents/20260830-stalled-boot-journal.txt](../openplotter/incidents/20260830-stalled-boot-journal.txt).

---

## Summary

After an OpenPlotter **power cycle**, SignalK can be **running**, hold an **exclusive lock** on the wind serial port (`/dev/ttyAMA4`), and still **fail to ingest** `$WIMWV` into wind API paths. The user-visible result is the same as other wind failures: **no apparent wind** (API 404). Recovery observed: **`systemctl restart signalk.service`**.

This is **not** the same mechanism as OpenCPN serial contention (proven separately via bench inject only).

---

## Proven facts (2026-08-30 bench test)

| # | Observation | Evidence |
|---|-------------|----------|
| 1 | OpenPlotter was power-cycled; NASA emulator **kept running** | User confirmed; USB serial mirror on COM4 still showed `$WIMWV` |
| 2 | Pi reachable at **`10.0.2.107`** after reboot | SSH ~4 min uptime |
| 3 | **`signalk.service` active** | `systemctl is-active` |
| 4 | **Single owner** of `/dev/ttyAMA4` | `lsof` → one `node` PID (SignalK) — not contention |
| 5 | **OpenCPN not involved** | `opencpn.running=no`; `DataConnections` = SignalK only; no `ttyOP_*` in config |
| 6 | **Wind API missing** for ~10+ min after boot | `environment/wind/speedApparent` and `angleApparent` → **HTTP 404** |
| 7 | **MWV count in raw log not increasing** | `grep -c WIMWV` stuck at 4574; log file `Modify` time frozen ~12:07 |
| 8 | **Boot audit captured the failure** | Snapshots at uptime ~56s, ~102s, ~192s: `signalk.service=active`, port owned, wind API 404 |
| 9 | **Health monitor ran** but did not alert | Expected: GPS not fresh on bench (`idle gps_not_fresh`) |
| 10 | **`systemctl restart signalk.service` restored wind** | Within ~15s: API returned values, `$source: wind.WI`; ~100 MWV / 10s thereafter |

---

## What this proves

- The **intermittent “no wind after boot” symptom** can occur **without** OpenCPN, **without** port contention, and **without** the emulator stopping.
- The break is **inside or below SignalK’s wind provider path** after reboot: service up, port open, **ingest/parser not updating** (raw log stall + API 404).
- **Restarting SignalK** is a **workaround**, not a root-cause fix.

---

## Ruled out for this incident (2026-08-30)

| Hypothesis | Why ruled out |
|------------|----------------|
| OpenCPN serial on `ttyOP_4` | OpenCPN not running; config SignalK-only |
| Two processes on `ttyAMA4` | `lsof` showed exactly one `node` |
| Emulator stopped / TX off | User: emulator still operating; USB mirror active |
| Wrong baud on **wire** / instrument | Wire sniff during stall showed clean `$WIMWV`; emulator OK |
| “Garbled NMEA” from probing the port | No second reader; no manual `cat`/minicom during test |

---

## Not proven (do not treat as root cause)

| Earlier claim | Current status |
|---------------|------------------|
| Thu 20 Aug: zero MWV because OpenCPN blocked `ttyOP_4` | **Unproven** — no Aug 20 logs; no OpenCPN serial config saved |
| Aug 26: 3 MWV/day = contention | **Symptom match possible**; mechanism **not verified** for that day |
| Fri 21 wind return = releasing `ttyOP_4` | **Unproven** — user added `ttyOP_2` serial; different port |
| SignalK restart fixes all boat incidents | **Proven once** on bench; not generalised to every historical day |

---

## Failure mode diagram

```mermaid
flowchart LR
  EMU[NASA emulator GPIO17 TX]
  UART[ttyAMA4 / ttyOP_4]
  SK[SignalK node process]
  RAW[skserver-raw log]
  API[wind speedApparent / angleApparent]

  EMU -->|4800 NMEA| UART
  SK -->|exclusive open| UART
  SK -.->|STALL after reboot| RAW
  SK -.->|404| API
  SK -->|after restart| RAW
  SK -->|after restart| API
```

**Open question (answered 2026-08-30):** The stall occurred because SignalK's serialport open path sometimes left `ttyAMA4` without `4800 raw -echo` termios → framing errors → NUL bytes → no parsed lines. `systemctl restart signalk` re-opened the port with correct settings. **`PRESERIALCOMMAND`** applies `stty` before each open — **8/8 healthy reboots** in verification trial.

---

## Correlation with historical log patterns

| Session | MWV in raw log | Similar to post-boot stall? |
|---------|----------------|------------------------------|
| Aug 21–22, 27 (healthy) | ~35k/hour | No |
| Aug 20 (boat) | 0 (no log file preserved) | **Possible** — symptom only |
| Aug 26 (boat) | **3** total | **Strong symptom match** |
| Aug 30 (bench, post-reboot) | 0 delta until restart | **Reproduced** |

Aug 26 may be the same mechanism as today’s test; that remains **hypothesis** until journal/provider evidence is captured on the next occurrence.

---

## Reboot test matrix (2026-08-30 bench)

Emulator left running for all tests. OpenCPN not involved.

| # | Time | Uptime @ check | MWV rate | Wind API | Notes |
|---|------|----------------|----------|----------|-------|
| 1 | 12:09 | ~56s | **0 / 10s** | **404** | **Stall** — after ~20h prior uptime power-cycle |
| — | 12:18 | — | ~100 / 10s | 200 | Manual `systemctl restart signalk` (recovery) |
| 2 | 12:31 | ~55s | ~100 / 10s | 200 | Healthy — first reboot after fix |
| 3 | 12:34 | ~60s | ~100 / 10s | 200 | Healthy |
| 4 | 12:37 | ~60s | ~100 / 10s | 200 | Healthy — second deliberate reboot |
| 5 | 12:52 | ~90s | **0 / 10s** | **404** | **Stall** — after host crash/reboot |
| — | 12:54 | — | — | — | **Wire sniff during stall:** clean `$WIMWV` on `ttyOP_4` |
| — | 12:55 | — | ~100 / 10s | 200 | Manual `systemctl start signalk` after capture |

**Conclusion:** The stall is **intermittent**, not deterministic on every cold boot. Reproduction rate on this bench day: **2 / 5** cold reboots.

### Boot-audit comparison (same +55s snapshot)

| Boot | `signalk.service` | Port owner | GPS API | Wind API |
|------|-------------------|------------|---------|----------|
| Stall (12:09) | active | single `node` on ttyAMA4 | value present | **404** (all 4 snapshots) |
| Healthy (12:31) | active | single `node` on ttyAMA4 | value present | **value present** |

Identical port-ownership picture; difference is entirely in wind ingest/API.

### Journal comparison (saved from `journalctl -b -2`)

On the **stalled** boot (PID 692):

- SignalK startup ~70s (node warning → “running”) — same order of magnitude as healthy boots.
- GPS API **404 → 200 within ~1s** of server ready; stays 200 thereafter.
- Wind API **404 continuously** from 12:09 through 12:18 (~9 min).
- **No serial/provider/ttyOP/error lines** in journal — only HTTP GET audit lines.
- Manual restart at 12:18:21 → wind API **200 within ~15s** (new PID 15508).

On **healthy** reboots (PIDs 698, 677): wind API **200 at first boot-audit check (~55s uptime)**.

See full stalled-boot journal: `openplotter/incidents/20260830-stalled-boot-journal.txt`.

### Raw log gap (strongest evidence)

File: `/home/pi/.signalk/skserver-raw_2026-08-30T12.log` (hourly rotation at 12:00).

At MWV line **4574**, logging **stops** for **~654 seconds (~11 min)**, with null-byte padding in the file, then resumes after SignalK restart:

```
1788088057567;N;$WIMWV,...   ← last line before stall
[null padding ~40 bytes]
1788088711824;N;$WIMWV,...   ← first line after restart
```

During the stall window the file **Modify time was frozen** and `grep -c WIMWV` did not increase — confirming SignalK was **not parsing wind sentences into the pipeline**, not merely failing to expose API paths.

GPS paths (`navigation/position`, `speedOverGround`) updated throughout the stall (source `gps.GP` on **ttyAMA2**). Wind provider (`wind.WI` on **ttyAMA4**) did not — a **port-specific reader failure inside one SignalK process**, not a whole-service crash.

### Wire sniff (2026-08-30 — narrows root cause)

With SignalK **stopped** during an active stall, `cat /dev/ttyOP_4` @ 4800 shows **clean `$WIMWV` sentences** (~10 Hz, CRLF). Baseline (healthy) and stall captures both show bytes on the wire.

| Capture | SignalK state | Bytes on `ttyOP_4` | MWV in raw log | Wind API |
|---------|---------------|-------------------|----------------|----------|
| Baseline 12:51 | stopped for sniff | **Clean `$WIMWV`** | increasing | 200 |
| Stall 12:54 | running but stalled → stopped for sniff | **Clean `$WIMWV`** | **frozen** (21893 since 12:51) | **404** |

**This rules out:** emulator stop, wiring fault, wrong baud, instrument not transmitting.

**This confirms:** The break is **SignalK's wind serial reader/parser** on `ttyOP_4` — the port holds an open FD (`lsof` → `node`) but **does not read or parse** incoming `$WIMWV` on some boots. GPS on `ttyAMA2` in the same process continues to work.

Artifacts: `openplotter/incidents/20260830-125103-wire-sniff-baseline.txt`, `20260830-125410-wire-sniff-stall.txt`, `20260830-125420-journal-full.txt`.

Scripts: `openplotter/wire-sniff-wind.sh`, `openplotter/rca-post-reboot-check.sh`, `openplotter/enable-signalk-wind-debug.sh`.

### Debug logging comparison (2026-08-30, debug enabled)

Debug keys in `/home/pi/.signalk/debug`:

```
signalk:streams:serialport,signalk:streams:nmea0183-signalk,signalk:streams:logging
```

| Boot | MWV / 10s | Wind API | Debug journal lines | `logging` | `nmea0183-signalk` | `serialport` |
|------|-----------|----------|---------------------|-----------|-------------------|--------------|
| Healthy 13:21 | 100 | 200 | **353** | opens raw log | **~351 lines** (parse noise on `$WIMWV`) | none |
| **Stall 13:24** | **0** | **404** | **1** | opens raw log | **none** | **none** |

**Stalled boot:** wind logging pipeline initialises (`logging to …skserver-raw_…`) then **silence** — no bytes reach `nmea0183-signalk`. This is **not** parse rejection; the serial read path never delivers lines.

**Healthy boot:** parser receives sentences (some log `invalid` for `$WIMWV` — likely from a non-wind provider path — while wind ingest still succeeds at ~100 MWV/10s).

**Wire sniff during 13:24 stall:** clean `$WIMWV` on `ttyOP_4` with SignalK stopped — bytes queued on the wire/kernel side; SignalK's `SerialPort`+`ReadlineParser` was not forwarding them.

Artifacts: `openplotter/incidents/20260830-132511-debug-journal.txt` (stall), `20260830-132204-debug-journal.txt` (healthy), `20260830-132511-stall-bundle.txt`, `20260830-132511-wire-sniff.txt`.

### UART frame-error evidence (2026-08-30 afternoon) — probable mechanism

`TIOCGICOUNT` counters on `ttyAMA4`, read while healthy on the boot that had stalled 13:24–13:26:

| Counter | Value | Interpretation |
|---------|-------|----------------|
| `rx` | increasing (~250/s) | Healthy 4800-baud reception |
| `frame` | **13,706, static** | Framing errors accumulated earlier this boot — consistent with the ~2-minute stall window |
| `overrun`/`parity` | 0 | No buffer/parity issues |
| `brk` | 18 | Line breaks (boot glitches) |

While healthy, `frame` does not increment at all. ~13,700 framing errors over a ~150 s stall window (~91/s at a 480-char/s input rate) matches **the port receiving 4800-baud data while configured at the wrong baud rate**. Framing-error bytes are delivered as NUL bytes by default termios — which also explains the **NUL bytes at the raw-log gap boundary** in the first stall, and why `ReadlineParser` never yields a line (no `\n` survives).

**Working mechanism (probable, not yet final):** on stalled boots the wind port operates at the wrong baud → framing errors → NULs → zero parsed lines. `systemctl restart signalk` re-opens the port and re-applies 4800 → recovery. This unifies all observations: open FD with exclusive lock, silent debug log, clean data on the wire, GPS unaffected, restart always fixes.

### Environment inventory

| Component | Version |
|-----------|---------|
| Raspberry Pi | 4 Model B Rev 1.5, kernel 6.12.20 (aarch64) |
| SignalK server | 2.24.0 (2.31.1 available) |
| node | v20.20.2 (recommended: 24) |
| serialport / @serialport/bindings-cpp | 11.0.1 / 11.0.3 |
| UARTs | PL011 via `dtoverlay=uart2,uart4,uart5`; wind = `ttyAMA4`/`ttyOP_4` @ 4800 |
| **ModemManager** | 1.20.4 — **disabled/inactive** since MM trial (2026-08-30); was active with `ID_MM_CANDIDATE=1` |

### ModemManager disable trial (2026-08-30)

`sudo systemctl disable --now ModemManager`, then 10 cold reboots with wind check ~130 s after boot:

| Trial | Result | Frame errors | Notes |
|-------|--------|--------------|-------|
| 1 | HEALTHY | 0 | |
| 2 | HEALTHY | 0 | |
| 3 | **STALL** | 20,851 | `stty` 4800; delta 0; API 404 |
| 4 | **STALL** | 0 | Borderline — delta 2/10s; parser ran briefly at boot |
| 5 | HEALTHY | 14 | |
| 6 | HEALTHY | 0 | |
| 7–10 | SSH_TIMEOUT | — | Pi DHCP moved `.106` → `.107`; script had stale IP |

**Completed trials: 4 healthy / 2 stalled (~33%).** Stalls persist with MM off → **ModemManager ruled out as sole cause.** Keep MM disabled on this marine box regardless.

### PRESERIALCOMMAND trial (2026-08-30) — root cause confirmed

Experiment B: `PRESERIALCOMMAND=/home/pi/preserial-rca.sh` in `signalk.service.d/preserial-rca.conf`. Script logs stty/icount then runs `stty -F <device> 4800 raw -echo` before each serial open (SignalK passes device path as arg).

8 cold reboots with Experiment A timeline logging:

| Trial | Result | Frame errors @ check | MWV delta |
|-------|--------|----------------------|-----------|
| 1–8 | **HEALTHY** | 0 or 12 (static) | 100 / 10s |

Compare: **~33% stall rate** without PRESERIAL (MM trial) → **0%** with PRESERIAL (8/8).

Boot timelines show `frame_d=0` throughout — no runaway framing errors. Matches [OpenMarine garbled NMEA thread](https://forum.openmarine.net/showthread.php?tid=6916): SignalK opens port with wrong/missing `raw -echo` termios; forcing stty before open fixes ingest.

**Root cause:** On some cold boots, SignalK's serialport open path on PL011 (`ttyAMA4`) does not leave the port in `4800 raw -echo`. Kernel receives at wrong effective settings → framing errors → NUL bytes → ReadlineParser silent. Re-open or PRESERIALCOMMAND re-applies termios → recovery.

**Permanent fix (deployed on Pi):**

```ini
# /etc/systemd/system/signalk.service.d/preserial-rca.conf
[Service]
Environment=PRESERIALCOMMAND=/home/pi/preserial-rca.sh
```

Script: `openplotter/preserial-rca.sh`. Install: `openplotter/install-rca-experiments.sh`.

### Suspects (final)

1. **SignalK serialport termios at open (confirmed).** See PRESERIALCOMMAND trial above.
2. ~~ModemManager termios clobber~~ — ruled out by disable trial.
3. ~~OpenCPN contention~~, ~~wiring/emulator~~, ~~checksum garbage~~ — ruled out earlier.

---

## Fix (deploy on every OpenPlotter with NASA wind on `ttyOP_4`)

SignalK **`PRESERIALCOMMAND`**: run `stty -F <device> 4800 raw -echo` before each serial open.

```bash
# From dev machine (repo root)
scp openplotter/preserial-rca.sh openplotter/install-rca-experiments.sh pi@openplotter.local:/home/pi/
ssh pi@openplotter.local "sed -i 's/\\r$//' /home/pi/preserial-rca.sh /home/pi/install-rca-experiments.sh && bash /home/pi/install-rca-experiments.sh"
```

Creates:

- `/etc/systemd/system/signalk.service.d/preserial-rca.conf` — `Environment=PRESERIALCOMMAND=/home/pi/preserial-rca.sh`
- `/home/pi/preserial-rca.sh` — logs stty/icount, applies `4800 raw -echo`
- `wind-boot-timeline.service` (optional boot diagnostics)

Also recommended: `sudo systemctl disable --now ModemManager` (marine box; was active with `ID_MM_CANDIDATE=1` on `ttyAMA4` but **ruled out as sole cause** — stalls persisted with MM off).

Verify after deploy: 2–3 cold reboots; `bash /home/pi/trial-check.sh` or `verify-signalk-wind.sh` should show ~100 MWV / 10 s.

---

## Root cause investigation (completed 2026-08-30)

RCA closed via MM disable trial, wire sniff, debug journal, and PRESERIALCOMMAND A/B experiments. Playbook below retained for regression capture if the fix is ever removed.

### A. At time of failure (before any restart)

Run on the Pi and **save output** to a timestamped file under `/home/pi/wind-health/incidents/`:

```bash
/home/pi/capture-wind-incident.sh
```

Script source: `openplotter/capture-wind-incident.sh` (deploy to `/home/pi/`).

Enable persistent debug logging (survives reboot):

```bash
/home/pi/enable-signalk-wind-debug.sh   # or: openplotter/enable-signalk-wind-debug.sh
sudo systemctl restart signalk.service
```

**Do not restart SignalK yet** if the goal is root-cause capture — unless you need the boat operational and accept losing some transient state.

### B. Optional: confirm bytes on the wire (brief SignalK stop)

Only if emulator/instrument is known to be transmitting. Stops SignalK briefly — acceptable on bench, use judgment on boat:

```bash
sudo systemctl stop signalk.service signalk.socket
timeout 5 cat /dev/ttyOP_4 | head -20 | od -c | head -5
# Do NOT start signalk yet if still capturing — see capture-wind-incident.sh
sudo systemctl start signalk.service
```

Or use `/home/pi/wire-sniff-wind.sh` (stops **both** `signalk.service` and `signalk.socket` — socket activation can otherwise restart the service).

| Result | Implication |
|--------|-------------|
| Clean `$WIMWV` lines visible | Hardware + emulator OK; fault is SignalK reader/parser |
| No bytes | Upstream: wiring, emulator GPIO TX, or instrument |
| Garbled bytes | Contention or electrical issue (unlikely if `lsof` showed single owner) |

### C. Compare boot vs manual restart

After a stall, before fixing:

```bash
journalctl -u signalk -b 0 --no-pager -o short-monotonic | grep -iE 'wind|ttyOP|serial|provider|error|lock' > /home/pi/wind-health/incidents/$TS-journal-boot.txt
```

Then after **`systemctl restart signalk`** (when you choose to recover):

```bash
journalctl -u signalk -b 0 --no-pager -o short-monotonic | grep -iE 'wind|ttyOP|serial|provider|error|lock' | tail -50 > /home/pi/wind-health/incidents/$TS-journal-after-restart.txt
diff /home/pi/wind-health/incidents/$TS-journal-boot.txt /home/pi/wind-health/incidents/$TS-journal-after-restart.txt || true
```

Look for: provider start order, `Cannot lock port`, silent provider init failure, exceptions in `signalk-server` stderr.

### D. SignalK / provider config snapshot

```bash
grep -A20 '"id": "wind"' /home/pi/.signalk/settings.json
ls -la /dev/ttyAMA4 /dev/ttyOP_4
```

### E. Questions to answer before calling root cause “found”

1. Does raw logging resume without restart if you wait 5–10 min? (stall vs slow start)
2. Is the serial FD open but not read (strace/lsof activity — advanced)?
3. Does the stall happen on **every** cold boot or intermittently?
4. Does stall correlate with **unclean power-off** vs `shutdown -h now`?
5. Are there **stale `node` processes** from a prior boot (different PID holding state)? Today PID was fresh `692` — single owner.
6. SignalK version / plugin load order changed?
7. **Does stall correlate with hourly raw-log rotation (top of hour) + reboot?** First stall occurred in `T12.log` after rotation at 12:00, gap at line 4574 — timing hypothesis only.
8. **Enable NMEA0183-serial debug logging** — done; see debug comparison above. Stalled boot: logging opens, serial read silent.
9. **Wire sniff during stall** (section B) — **done twice**: bytes present; fault is SignalK `SerialPort` read path, not upstream.
10. **Investigate `@serialport/stream` + `ReadlineParser` init race** on `ttyOP_4` — open FD but no `data` events on some boots; check serialport package version and provider start order vs `ttyAMA4` device node ready time.
11. **On next stall, before restart:** `sudo stty -F /dev/ttyAMA4 -a` (if speed ≠ 4800 → termios clobber confirmed) and run the icount snippet in `openplotter/collect-uart-evidence.sh` twice (if `frame` incrementing → wrong-baud reception confirmed live).
12. ~~**ModemManager disable trial**~~ — **done 2026-08-30:** 2/6 completed trials stalled with MM inactive; MM ruled out. Keep disabled.
13. **udev `RUN+` stty 4800** on `ttyAMA4` at device appear — test whether forcing termios before SignalK open eliminates stalls.
14. **Delay wind provider startup** — test open-order race vs GPS provider.
15. **RCA experiments A+B (2026-08-30):** `wind-boot-timeline.service` polls `icount`/lsof/MWV 1 Hz for 180 s at boot; `PRESERIALCOMMAND=/home/pi/preserial-rca.sh` logs stty before/after forced `4800 raw -echo` on each serial open. Scripts: `openplotter/boot-timeline.sh`, `openplotter/preserial-rca.sh`, `openplotter/install-rca-experiments.sh`.

## Monitoring policy

- **Boot audit** and **health monitor** stay **read-only** — log incidents; do not auto-restart SignalK.
- **Fix in place:** `PRESERIALCOMMAND` via `preserial-rca.sh` (see Fix section above). Re-deploy after OpenPlotter reinstall.
- **`AUTO_HEAL=0`** on wind-health monitor — restart destroys evidence; fix addresses root cause.

---

## Reproduction procedure (bench)

1. Emulator running on GPIO17 → `ttyOP_4`, CRLF, 10 Hz (current bench defaults).
2. Power-cycle OpenPlotter only; leave emulator powered.
3. Wait ~3 min; run `verify-signalk-wind.sh` or MWV delta check.
4. If FAIL: capture incident bundle (section A) **before** restart.
5. Optionally confirm with restart that recovery path still works (already proven once).

---

## Change log

| Date | Event |
|------|--------|
| 2026-08-30 | Problem reproduced on bench after power cycle; documented; OpenCPN/contention ruled out for this incident |
| 2026-08-30 | Recovery via `systemctl restart signalk.service` confirmed |
| 2026-08-30 | Reboot matrix: 1/3 cold reboots stalled; 2/2 subsequent reboots healthy; raw-log 654s gap at line 4574; journal saved |
| 2026-08-30 | Wire sniff during stall: clean `$WIMWV` on wire while SignalK not ingesting — fault confirmed inside SignalK wind reader |
| 2026-08-30 | Debug logging: stalled boot shows logging stream open but zero serial→parser activity; healthy boot shows 350+ parser lines |
| 2026-08-30 | UART icount: 13,706 framing errors accumulated during stall window, zero while healthy → wrong-baud mechanism (probable); ModemManager identified as prime suspect (active, `ID_MM_CANDIDATE=1`) |
| 2026-08-30 | Separate bench artifact found: emulator `replay_data.cpp` had bad checksum `*3C` on all `247°/5.9kn` sentences (correct `*30`, per fixture); fixed in source, re-flash needed. Explains `is invalid` parser errors on healthy boots; **not** the stall cause |
| 2026-08-30 | ModemManager disable trial: 4/6 completed reboots healthy, 2 stalled (MM inactive) — MM ruled out as sole cause |
| 2026-08-30 | Live stall capture: wire sniff clean `$WIMWV`; 378k frame errors; restart → 100 MWV/10s, parser active — confirms re-open fixes wrong-baud FD |
| 2026-08-30 | PRESERIALCOMMAND trial: 8/8 reboots healthy (0% stall vs ~33% without) — **root cause confirmed**; fix deployed via `preserial-rca.conf` |
