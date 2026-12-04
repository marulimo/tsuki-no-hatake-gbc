"""Verify the cartridge's size, header, Nintendo logo, and both checksums."""
import argparse
from pathlib import Path

LOGO = bytes.fromhex(
    "CEED6666CC0D000B03730083000C000D0008111F8889000ED"
    "CCC6EE6DDDDD999BBBB67636E0EECCCDDDC999FBBB9333E"
)


def require(condition, error):
    if not condition:
        raise SystemExit(f"FAIL {error}")


def check(path):
    data = path.read_bytes()
    require(32768 <= len(data) <= 2 * 1024 * 1024, "ROM size outside 32 KiB–2 MiB")
    require(data[0x148] <= 6 and len(data) == 32768 << data[0x148], "ROM size code")
    print(f"PASS size: {len(data)} bytes; 0x148=0x{data[0x148]:02X}")
    require(data[0x143] == 0xC0 and data[0x147] == 0x1B, "CGB-only/MBC5+RAM+BATTERY flags")
    require(data[0x149] == 2, "8 KiB cartridge RAM")
    require(data[0x134:0x13F] == b"TSUKIHATAKE", "cartridge title")
    print("PASS header: 0x143=0xC0 0x147=0x1B 0x149=0x02 title=TSUKIHATAKE")
    require(data[0x104:0x134] == LOGO, "Nintendo logo mismatch")
    print("PASS Nintendo logo: 48 bytes")
    header = (-25 - sum(data[0x134:0x14D])) & 255
    require(header == data[0x14D], "header checksum")
    global_sum = (sum(data) - data[0x14E] - data[0x14F]) & 65535
    require(global_sum == int.from_bytes(data[0x14E:0x150], "big"), "global checksum")
    print(f"PASS checksums: header=0x{header:02X} global=0x{global_sum:04X}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path)
    check(parser.parse_args().rom)
