"""Build the cartridge with GBDK. Generated sources also allow an offline build."""
import argparse
import os
import re
import subprocess
from pathlib import Path
from uuid import uuid4

ROOT = Path(__file__).resolve().parents[1]
ROM = ROOT / "build" / "tsuki-no-hatake.gbc"


def add_song(target, link_symbols):
    from gen_song import BANK_SIZE, ROM_BANKS, OUT

    header = (OUT / "song.h").read_text(encoding="ascii")
    first = int(re.search(r"^#define SONG_FIRST_BANK (\d+)$", header, re.M)[1])
    end_bank = int(re.search(r"^#define SONG_END_BANK (\d+)$", header, re.M)[1])
    end_addr = int(re.search(r"^#define SONG_END_ADDR (0x[0-9a-f]+)$", header, re.M)[1], 16)
    data = (OUT / "song.bin").read_bytes()
    rom = bytearray(target.read_bytes())
    symbols = link_symbols.read_text(encoding="ascii")
    banks = [int(bank) for bank in re.findall(r"^DEF l__CODE_(\d+) 0x[1-9a-fA-F][0-9a-fA-F]*$", symbols, re.M)]
    fixed_end = int(re.search(r"^DEF s__GSFINAL 0x([0-9a-fA-F]+)$", symbols, re.M)[1], 16)
    if fixed_end >= BANK_SIZE:
        raise SystemExit("Linked game exceeds fixed ROM bank 0")
    start = first * BANK_SIZE
    if (len(rom) != ROM_BANKS * BANK_SIZE or max(banks, default=0) >= first
            or any(byte != 0xff for byte in memoryview(rom)[start:])):
        raise SystemExit("Linked game overlaps the song ROM banks")
    if not data or start + len(data) != end_bank * BANK_SIZE + end_addr - 0x4000 or len(data) % 16:
        raise SystemExit("Song data and generated header disagree")
    if start + len(data) > len(rom):
        raise SystemExit("Song does not fit the ROM")
    rom[start:start + len(data)] = data
    rom[0x14e:0x150] = b"\0\0"
    rom[0x14e:0x150] = (sum(rom) & 0xffff).to_bytes(2, "big")
    target.write_bytes(rom)


def build(*, rules_test=False, field_day=None):
    if rules_test:
        output = ROOT / "build" / "rules-test" / "rules-test.gbc"
        sources = ["src/bank.c", "src/rules.c", "src/gen/rule_tables.c", "src/rules_test.c"]
    else:
        output = ROM if field_day is None else ROM.parent / f"field-test-{field_day}" / "field-test.gbc"
        sources = sorted(
            p.relative_to(ROOT).as_posix()
            for directory in ("src", "src/gen")
            for p in (ROOT / directory).glob("*.c")
            if p.name != "rules_test.c"
        )
    output.parent.mkdir(parents=True, exist_ok=True)
    home = Path(os.environ.get("GBDK_HOME", ROOT / "work" / "gbdk"))
    exe = "lcc.exe" if os.name == "nt" else "lcc"
    compiler = (home / "bin" / exe).resolve()
    if not compiler.is_file():
        raise SystemExit("GBDK compiler not found. Set GBDK_HOME or install GBDK under work/gbdk.")

    # Keep only the ROM and WRAM symbols. Intermediate link files can contain the
    # toolchain's local paths and have no role in a subsequent acceptance run.
    scratch = output.parent / f"lcc-{uuid4().hex}"
    scratch.mkdir()
    relative_scratch = scratch.relative_to(ROOT)
    try:
        objects = []
        flags = ["-DRULES_TEST"] if rules_test else []
        if field_day is not None:
            flags += ["-DFIELD_TEST", f"-DTEST_DAY={field_day}"]
        for source in sources:
            obj = (relative_scratch / Path(source).with_suffix(".o").name).as_posix()
            subprocess.run(
                [str(compiler), "-c", "-Isrc", *flags, "-o", obj, source], cwd=ROOT, check=True
            )
            objects.append(obj)
        target = (relative_scratch / output.name).as_posix()
        size = [] if rules_test else ["-Wm-yo128"]
        subprocess.run(
            [str(compiler), "-autobank", "-Wm-yC", "-Wm-yt0x1B", "-Wm-ya1",
             *size, "-Wm-ynTSUKIHATAKE", "-Wl-j", "-o", target, *objects],
            cwd=ROOT, check=True,
        )
        if not rules_test:
            add_song(scratch / output.name, scratch / output.with_suffix(".noi").name)
        (scratch / output.with_suffix(".noi").name).replace(output.with_suffix(".noi"))
        (scratch / output.name).replace(output)
    finally:
        for file in scratch.iterdir():
            file.unlink()
        scratch.rmdir()
    print(f"WROTE {output.relative_to(ROOT).as_posix()} ({output.stat().st_size} bytes)", flush=True)
    return output


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rules-test", action="store_true")
    args = parser.parse_args()
    if os.environ.get("WEB_SRC"):
        from gen_rules import generate as rules
        rules()
        if not args.rules_test:
            from gen_audio import generate as audio
            from gen_crops import generate as crops
            from gen_song import generate as song
            audio()
            crops(True)
            song()
            if os.environ.get("MISAKI_BDF"):
                from gen_scenes import generate as scenes
                from gen_text import generate as text
                text(False)
                scenes(True)
    try:
        build(rules_test=args.rules_test)
    except subprocess.CalledProcessError as error:
        raise SystemExit(error.returncode) from error


if __name__ == "__main__":
    main()
