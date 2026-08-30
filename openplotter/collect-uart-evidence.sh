#!/bin/bash
# Collect UART/serialport evidence for wind ingest stall RCA.
echo "=== serialport package version ==="
grep -E '"(name|version)"' /usr/lib/node_modules/signalk-server/node_modules/serialport/package.json | head -2
grep -E '"(name|version)"' /usr/lib/node_modules/signalk-server/node_modules/@serialport/bindings-cpp/package.json 2>/dev/null | head -2
echo "=== dmesg uart ==="
sudo dmesg | grep -iE 'ttyAMA|uart|pl011' | head -25
echo "=== getty / ModemManager ==="
systemctl list-units --type=service --all 2>/dev/null | grep -iE 'getty|ModemManager' | head -6
echo "=== uart overlays in config.txt ==="
grep -E 'uart|dtoverlay' /boot/firmware/config.txt /boot/config.txt 2>/dev/null | grep -v '^#' | head -12
echo "=== udev rules for ttyOP ==="
grep -r ttyOP /etc/udev/rules.d/ 2>/dev/null | head -8
echo "=== stty state of ttyAMA4 (healthy) ==="
sudo stty -F /dev/ttyAMA4 -a 2>&1 | head -5
echo "=== RX interrupt counters ttyAMA4 (call twice to see delta) ==="
sudo python3 - <<'PYEOF'
import fcntl, struct, time
TIOCGICOUNT = 0x545D
def counts():
    with open('/dev/ttyAMA4', 'rb', buffering=0) as f:
        buf = bytearray(4 * 11)
        fcntl.ioctl(f, TIOCGICOUNT, buf)
        v = struct.unpack('11i', buf)
        return {'rx': v[4], 'frame': v[6], 'overrun': v[7], 'parity': v[8], 'brk': v[9], 'buf_overrun': v[10]}
a = counts()
time.sleep(3)
b = counts()
print('t0:', a)
print('t3:', b)
print('rx delta / 3s:', b['rx'] - a['rx'])
PYEOF
