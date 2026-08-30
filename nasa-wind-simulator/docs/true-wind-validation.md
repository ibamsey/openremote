# True and Apparent Wind Validation

How apparent wind (AWA/AWS) from the NASA emulator flows to true wind (TWD/TWS) on OpenPlotter and the OpenRemote ESP32 display.

## Data flow

```mermaid
flowchart LR
  EMU[NASA emulator MWV]
  SKW[SignalK wind provider]
  AWA[angleApparent / speedApparent]
  DD[Derived Data groundWind]
  TWD[directionTrue]
  TWS[speedOverGround wind namespace]
  ESP[ESP32 wind_widget]
  EMU --> SKW --> AWA
  AWA --> DD
  SOG[navigation.speedOverGround] --> DD
  HDG[navigation.headingTrue] --> DD
  DD --> TWD
  DD --> TWS
  AWA --> ESP
  TWD --> ESP
  TWS --> ESP
```

OpenRemote does **not** compute true wind on the ESP32. See [openplotter_true_wind_setup.md](../../docs/openplotter_true_wind_setup.md).

## SignalK paths (this boat)

| Display | Correct path | Source | Common mistake |
|---------|--------------|--------|----------------|
| AWA | `environment.wind.angleApparent` | `wind` (emulator/NASA) | — |
| AWS | `environment.wind.speedApparent` | `wind` | — |
| TWD | `environment.wind.directionTrue` | `derived-data` | `angleTrueWater`, magnetic variants |
| TWS | `environment.wind.speedOverGround` | `derived-data` | **`speedTrue`** (paddle wheel) or **`navigation.speedOverGround`** (boat SOG) |

Derived Data must have **`groundWind: true`**, not legacy `trueWind` (no-op in plugin v1.44.2).

## Firmware audit (OpenRemote)

Reviewed [src/user/signalk_bindings.cpp](../../src/user/signalk_bindings.cpp):

- AWA → `environment.wind.angleApparent` (manual update in `instrument_data.cpp` for wind widget)
- AWS → `environment.wind.speedApparent`
- TWD → `environment.wind.directionTrue`
- TWS → **both** `environment.wind.speedTrue` AND `environment.wind.speedOverGround` via `INIT_BINDING_WIRING_ELSEIF_OR2` — primary on this boat is **`speedOverGround`** from `groundWind`

Subscriptions in [src/signalk/signalk_client.cpp](../../src/signalk/signalk_client.cpp) include all five wind paths.

**No binding changes required** — paths match documented OpenPlotter config.

## Verification status (2026-08-29, bench)

| Check | Result |
|-------|--------|
| Apparent wind (emulator → SignalK) | **PASS** — `verify-signalk-wind.sh`, ~597 MWV/min, `$source: wind.WI` |
| Wind health monitor + boot audit | **PASS** — cron active, logs writing |
| Derived Data `groundWind` + heading | **PASS** — config on Pi |
| `signalk-speed-wind-averaging` `windSpeedPath` | **FIXED** — was `speedTrue`, now `environment.wind.speedOverGround` |
| `sourcePriorities` `navigation.headingTrue` | **FIXED** — removed GPS pin that blocked Derived Data |
| True wind API (TWD/TWS) on bench | **SKIP** — no GPS fix; sksim requires manual **Start** in Webapps |
| ESP32 firmware bindings | **PASS** — paths match (no code change) |

**On the boat**, true wind needs: MWV (wind provider) + GPS SOG/position + pypilot `headingMagnetic` → Derived Data → TWD + `environment.wind.speedOverGround`.

Run after GPS fix:

```bash
python3 /home/pi/verify-true-wind.py
```

Bench end-to-end (optional): SignalK Admin → Webapps → SKsim → **Start**, then:

```bash
python3 /home/pi/bench-true-wind-sksim.py
```

## Bench acceptance matrix

### Apparent wind (emulator only)

1. Flash emulator, wire to `ttyOP_4`, `scenario steady`, `set awa 90`, `set aws 12`
2. SignalK API:

   ```bash
   curl -s http://localhost:3000/signalk/v1/api/vessels/self/environment/wind/angleApparent
   curl -s http://localhost:3000/signalk/v1/api/vessels/self/environment/wind/speedApparent
   ```

3. Expect `$source: wind`, AWA ≈ 90°, AWS ≈ 12 kt

### True wind (emulator + sksim)

1. Enable sksim for SOG + heading; disable real `gps` / `gps-ais` providers (source-priority pitfall)
2. Confirm Derived Data: `heading`, `magneticVariation`, `groundWind`
3. API:

   ```bash
   curl -s http://localhost:3000/signalk/v1/api/vessels/self/environment/wind/directionTrue
   curl -s http://localhost:3000/signalk/v1/api/vessels/self/environment/wind/speedOverGround
   ```

4. Expect `$source: derived-data`, non-null values

### ESP32 display direction

| Emulator AWA | Expected dial |
|--------------|---------------|
| 0° | Inner pointer at bow (12 o'clock) |
| 90° | Starboard beam |
| 270° | Port beam |

Compare SignalK Data Browser to [wind_widget.c](../../src/user/wind_widget.c). Known coordinate issues: [wind_widget_coordinate_analysis.md](../../docs/wind_widget_coordinate_analysis.md). Fail if delta > 5°.

Toggle UP/DOWN button: AWS mode vs TWS mode (`environment.wind.speedOverGround`).

## Incorrect paths to avoid

| Wrong path / config | Why |
|---------------------|-----|
| `environment.wind.speedTrue` as primary TWS | Paddle-wheel calculator; this boat uses `groundWind` |
| `navigation.speedOverGround` for TWS display | That is boat SOG, not wind TWS |
| OpenCPN serial on `ttyOP_4` | Bypasses SignalK; causes contention |
| sksim as `$source` for TWD/TWS | sksim feeds inputs only; derived-data computes outputs |
| `trueWind` in derived-data.json | Legacy no-op |

## Example API response (working)

Apparent (from emulator):

```json
{
  "value": 2.06,
  "$source": "wind",
  "timestamp": "..."
}
```

(`angleApparent` in radians in API; ~90° = ~1.57 rad)

True speed (derived):

```json
{
  "value": 5.2,
  "$source": "derived-data",
  "timestamp": "..."
}
```

(`environment.wind.speedOverGround` in m/s)
