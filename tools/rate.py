"""Linux evdev pointer cadence test. No key data is recorded."""
import glob
import math
import select
import struct
import sys
import time

def stats(us):
    if len(us) < 2:
        raise ValueError("Move the ball continuously on the mouse event device.")
    dt = sorted((b-a)/1000 for a,b in zip(us,us[1:]))
    if dt[0] < 0 or sum(dt) <= 0:
        raise ValueError("Invalid timestamps, retry.")
    p = lambda q: dt[math.ceil(q * len(dt))-1]
    return (f"{len(us)} reports, {(us[-1]-us[0])/1e6:.3f} s active span, "
            f"{1000*len(dt)/sum(dt):.1f} Hz, p50/p95/p99 "
            f"{p(.5):.2f}/{p(.95):.2f}/{p(.99):.2f} ms, "
            f"gaps >8 ms: {sum(x>8 for x in dt)}")

def sample(path):
    event = struct.Struct('@llHHi')
    stamps = []
    moved = False
    with open(path,'rb',buffering=0) as dev:
        deadline = time.monotonic()+10
        while select.select([dev],[],[],max(0,deadline-time.monotonic()))[0]:
            data = dev.read(event.size*64)
            if not data:
                raise SystemExit("Device disconnected")
            for s,u,t,c,v in event.iter_unpack(data):
                if t == 0 and c == 3:
                    raise SystemExit("SYN_DROPPED: repeat the test")
                if t == 2 and c in (0,1) and v:
                    moved = True
                if t == 0 and c == 0 and moved:
                    stamps.append(s*1000000+u)
                    moved = False
            if time.monotonic() >= deadline:
                break
    return stamps

if __name__ == '__main__':
    if len(sys.argv) != 2:
        print('Usage: python3 tools/rate.py /dev/input/by-id/...-event-mouse')
        print(*glob.glob('/dev/input/by-id/*event-mouse'),sep='\n')
    else:
        print("Keep moving the ball in fast circles for 10 seconds.")
        print(stats(sample(sys.argv[1])))
