"""Save every named screenshot from test/level-shots.yaml. Usage: capture_all.py PORT_OR_ADDRESS OUTDIR [SECONDS]"""
import base64, pathlib, struct, sys, time, zlib
import socket
out = pathlib.Path(sys.argv[2]); out.mkdir(parents=True, exist_ok=True)
if "." in sys.argv[1]:
    c = socket.create_connection((sys.argv[1], 3333), 20); c.settimeout(280)  # over Wi-Fi: connecting starts the test
    s = c.makefile("rb")
else:
    import serial
    s = serial.Serial(); s.port, s.baudrate, s.timeout, s.dtr, s.rts = sys.argv[1], 921600, 1, False, False
    s.open(); s.rts = True; time.sleep(.1); s.rts = False
end, name, size, rows, seen = time.time() + float(sys.argv[3] if len(sys.argv) > 3 else 75), None, None, [], set()
chunk = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
while time.time() < end:
    l = s.readline().decode("utf8", "replace").strip()
    if l == "TEST DONE": break
    if l.startswith("SHOT_NAME"):
        name = l.split()[1]
        if name in seen: break
    elif l.startswith("SHOT_BEGIN"): size, rows = [int(v) for v in l.split()[1:3]], []
    elif l.startswith("SHOT:"): rows.append(l[5:])
    elif l.startswith("SHOT_END"):
        try:
            raw = b"".join(b"\0" + b"".join(bytes(((p >> 11) * 255 // 31, (p >> 5 & 63) * 255 // 63, (p & 31) * 255 // 31))
                           for (p,) in struct.iter_unpack("<H", base64.b64decode(r))) for r in rows)
            assert len(rows) == size[1] and len(raw) == size[1] * (size[0] * 3 + 1)
            (out / f"{name}.png").write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">2I5B", *size, 8, 2, 0, 0, 0))
                                              + chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b""))
            print("saved", name, size)
        except Exception as e: print("damaged", name, len(rows), e)
        seen.add(name)
    elif l.startswith("TEST") or "][lvgl" in l or "[E]" in l or "[W]" in l or "Guru" in l or "Backtrace" in l: print(l)
