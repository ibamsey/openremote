#!/usr/bin/env python3
"""Extract $WIMWV sentences from SignalK skserver-raw logs for emulator fixtures."""

import glob
import re
import sys
from pathlib import Path

LOG_DIR = Path("/home/pi/.signalk")
OUT = Path("/tmp/mwv-fixtures.txt")


def extract_from_log(path: Path, limit: int = 0):
    sentences = []
    garbled = []
    for line in path.read_bytes().splitlines():
        if b"WIMWV" not in line:
            continue
        if b";N;" in line:
            payload = line.split(b";N;", 1)[1]
        else:
            payload = line
        text = payload.decode("ascii", "replace").strip()
        if text.startswith("$WIMWV"):
            sentences.append(text)
        else:
            # Keep garbled lines as repr-safe ASCII for fixture files
            garbled.append(text.encode("ascii", "replace").decode("ascii"))
        if limit and len(sentences) >= limit:
            break
    return sentences, garbled


def main():
    patterns = sys.argv[1:] or ["skserver-raw_2026-08-21T16.log"]
    all_sentences = []
    all_garbled = []
    for pattern in patterns:
        for path_str in sorted(glob.glob(str(LOG_DIR / pattern))):
            path = Path(path_str)
            sents, garbled = extract_from_log(path, limit=50)
            print(f"# {path.name}: {len(sents)} clean, {len(garbled)} garbled")
            all_garbled.extend(garbled)
            for g in garbled[:3]:
                print(f"# GARBLED: {g[:80]}")
            all_sentences.extend(sents)

    if not all_sentences:
        print("No sentences found", file=sys.stderr)
        sys.exit(1)

    OUT.write_text("\n".join(all_sentences[:100]) + "\n", encoding="ascii")
    print(f"Wrote {min(len(all_sentences), 100)} sentences to {OUT}")

    garbled_out = Path("/tmp/mwv-garbled-samples.txt")
    if all_garbled:
        garbled_out.write_text("\n".join(all_garbled[:30]) + "\n", encoding="ascii")
        print(f"Wrote {min(len(all_garbled), 30)} garbled lines to {garbled_out}")

    print("--- samples ---")
    for s in all_sentences[:10]:
        print(s)
    if all_garbled:
        print("--- garbled ---")
        for s in all_garbled[:5]:
            print(s[:80])


if __name__ == "__main__":
    main()
