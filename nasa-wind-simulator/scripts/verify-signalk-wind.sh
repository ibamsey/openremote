#!/usr/bin/env bash
# Verify NASA wind path on OpenPlotter: port ownership, MWV rate, SignalK API.
set -euo pipefail

SK_LOG_DIR="${SK_LOG_DIR:-/home/pi/.signalk}"
API_BASE="${API_BASE:-http://localhost:3000/signalk/v1/api/vessels/self}"
MIN_MWV_PER_MIN="${MIN_MWV_PER_MIN:-300}"
WIND_DEV="${WIND_DEV:-/dev/ttyAMA4}"

fail=0

echo "=== SignalK service ==="
if systemctl is-active --quiet signalk.service; then
  echo "OK signalk.service active"
else
  echo "FAIL signalk.service not active"
  fail=1
fi

echo "=== Wind serial port owner (${WIND_DEV}) ==="
owners=$(lsof "$WIND_DEV" 2>/dev/null | tail -n +2 || true)
if [[ -z "$owners" ]]; then
  echo "WARN no process has ${WIND_DEV} open (instrument/emulator off or provider disabled?)"
else
  echo "$owners"
  count=$(echo "$owners" | wc -l)
  if [[ "$count" -gt 1 ]]; then
    echo "FAIL multiple owners — serial contention likely"
    fail=1
  else
    echo "OK single owner"
  fi
fi

echo "=== MWV rate (last 60s in today's raw log) ==="
today_prefix="${SK_LOG_DIR}/skserver-raw_$(date +%Y-%m-%d)"
today_logs=( "${today_prefix}"*.log )
if [[ ! -e "${today_logs[0]}" ]]; then
  echo "WARN no skserver-raw log for today under ${SK_LOG_DIR}"
else
  before=0
  for f in "${today_prefix}"*.log; do
    [[ -f "$f" ]] || continue
    before=$(( before + $(grep -c WIMWV "$f" 2>/dev/null || echo 0) ))
  done
  sleep 60
  after=0
  for f in "${today_prefix}"*.log; do
    [[ -f "$f" ]] || continue
    after=$(( after + $(grep -c WIMWV "$f" 2>/dev/null || echo 0) ))
  done
  delta=$((after - before))
  echo "logs=${today_prefix}*.log delta_60s=${delta} (min expected ${MIN_MWV_PER_MIN})"
  if [[ "$delta" -lt "$MIN_MWV_PER_MIN" ]]; then
    echo "FAIL MWV rate too low"
    fail=1
  else
    echo "OK MWV rate healthy"
  fi
fi

echo "=== SignalK API ==="
for path in environment/wind/speedApparent environment/wind/angleApparent; do
  json=$(curl -sf "${API_BASE}/${path}" || true)
  if [[ -z "$json" ]]; then
    echo "FAIL ${path} — no response"
    fail=1
    continue
  fi
  val=$(echo "$json" | python3 -c "import sys,json; d=json.load(sys.stdin); print(d.get('value','null'))" 2>/dev/null || echo "?")
  src=$(echo "$json" | python3 -c "import sys,json; d=json.load(sys.stdin); print(d.get('\$source','?'))" 2>/dev/null || echo "?")
  echo "${path}: value=${val} source=${src}"
  if [[ "$val" == "None" || "$val" == "null" ]]; then
    echo "FAIL ${path} null"
    fail=1
  fi
done

if [[ "$fail" -eq 0 ]]; then
  echo "PASS wind verification"
  exit 0
fi
echo "FAIL wind verification"
exit 1
