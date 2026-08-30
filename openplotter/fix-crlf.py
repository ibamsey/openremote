#!/usr/bin/env python3
import pathlib
for name in ["preserial-rca.sh", "boot-timeline.sh", "trial-check.sh"]:
    p = pathlib.Path(f"/home/pi/{name}")
    p.write_bytes(p.read_bytes().replace(b"\r\n", b"\n").replace(b"\r", b"\n"))
    print("fixed", name)
