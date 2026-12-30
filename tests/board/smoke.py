"""Run a fresh process per simulated power cycle. No radio or physical GPIO."""
import io
import subprocess
import sys
import zlib
from PIL import Image

image = io.BytesIO()
Image.new("RGB", (32, 48), (206, 50, 30)).save(image, format="JPEG")
outcomes = {
    "dma": b"panel=ERROR stage=start cleanup=OK",
    "spi": b"panel=ERROR stage=start cleanup=OK",
    "busy-high": b"panel=ERROR stage=busy_assert cleanup=OK",
    "busy-low": b"panel=ERROR stage=refresh_ready cleanup=OK",
    "cleanup": b"panel=ERROR stage=cleanup cleanup=ERROR",
    "idle-cleanup": b"panel=ERROR stage=cleanup cleanup=ERROR",
    "write-cleanup": b"panel=ERROR stage=write_frame cleanup=ERROR",
    "ok": b"panel=ASLEEP",
}
for scenario in ["idle", "ram", "awdl", "drop", *outcomes]:
    result = subprocess.run([sys.argv[1], scenario], input=image.getvalue(),
                            stdout=subprocess.PIPE, check=True, timeout=12)
    assert b"mode=NO_PANEL" not in result.stdout and b"query_seen=" not in result.stdout
    if scenario in outcomes:
        assert b"AirPaper ready" in result.stdout, result.stdout
        assert result.stdout.count(b"panel=") == 1 and outcomes[scenario] in result.stdout, result.stdout
    else:
        assert b"panel=" not in result.stdout, result.stdout
print("sketch: boot, idle pins, startup failures, PSRAM, DMA, BUSY, cleanup and one full refresh passed")

for scenario in ["ram", "awdl", "drop"]:
    result = subprocess.run([sys.argv[2], scenario], check=True, capture_output=True, timeout=12)
    assert b"listener task started" not in result.stdout and b"query_seen=" not in result.stdout

# A 32:48 photo fills 384 x 576 pixels at (48, 24). Two pixels share a byte.
for color, pair in [("black", 0x00), ("white", 0x11)]:
    image = io.BytesIO()
    Image.new("RGB", (32, 48), color).save(image, format="JPEG")
    result = subprocess.run([sys.argv[2], "debug"], input=image.getvalue(),
                            stdout=subprocess.PIPE, check=True, timeout=12)
    line = b"\x11" * 24 + bytes([pair]) * 192 + b"\x11" * 24
    frame = b"\x11" * (24 * 240) + line * 576 + b"\x11" * (120 * 240)
    expected = f"panel=SKIPPED frame_bytes=172800 frame_crc32={zlib.crc32(frame):08x}"
    assert result.stdout.count(b"panel=") == 1 and expected.encode() in result.stdout, result.stdout
    log = result.stdout.decode()
    assert "AirPaper listener task started" in log and "AirPaper ready" not in log, log
    assert "do-not-log" not in log, log
    reports = [line for line in log.splitlines() if line.startswith(("mode=NO_PANEL boot_ms=", "drop "))]
    assert reports == [
        "mode=NO_PANEL boot_ms=5000 admission=open tls_alg=none largest_internal=23456",
        "drop query_seen=0 resp_tx=0 tcp_accept=0 tls_ok=0 discover_ok=0 ask_ok=0 upload_ok=0 file_err=0",
        "mode=NO_PANEL boot_ms=10000 admission=open tls_alg=EC largest_internal=23456",
        "drop query_seen=9 resp_tx=8 tcp_accept=7 tls_ok=6 discover_ok=5 ask_ok=4 upload_ok=0 file_err=3",
        "mode=NO_PANEL boot_ms=15000 admission=closed tls_alg=EC largest_internal=23456",
        "drop query_seen=9 resp_tx=8 tcp_accept=7 tls_ok=6 discover_ok=5 ask_ok=4 upload_ok=1 file_err=3",
    ], reports
print("sketch: both debug frames match, no display I/O, periodic AirDrop counters and heap diagnostics passed")
