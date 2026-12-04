"""Capture the five stage-one field views from the release ROM."""
from build_rom import ROOT, ROM
from emulator import emulator, read, symbols, tap, tick_until

OUT = ROOT / "evidence" / "shots"


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    syms = symbols(ROM)
    frames = {}
    with emulator(ROM) as boy:
        boy.tick(90)
        run = syms["game_run"]
        stage = syms["field_anim_stage"]
        tap(boy, "down")
        tap(boy, "right")
        tap(boy, "a", rest=8)
        assert read(boy, run + 4 * 5, 4) == bytes((1, 2, 1, 0))

        tap(boy, "a", rest=36)
        tap(boy, "down")
        tap(boy, "right")
        tap(boy, "a", rest=0)
        tick_until(boy, lambda: boy.memory[stage] == 2, frames=45, render=True)
        boy.tick(1)
        assert boy.memory[stage] != 0
        frames["02-4x4-chain"] = boy.screen.image.copy()

        tick_until(boy, lambda: boy.memory[stage] == 0, frames=120, render=True)
        boy.tick(10)
        assert int.from_bytes(read(boy, run + 36 * 4, 4), "little") == 380
        frames["03-4x4-formula"] = boy.screen.image.copy()

        # Two further pours yield exactly two primed neighbors (cells 5 and 9).
        tap(boy, "up")
        tap(boy, "left")
        tap(boy, "a", rest=14)
        tap(boy, "right")
        tap(boy, "a", rest=32)
        tap(boy, "left")
        tap(boy, "b")
        crops = read(boy, run, 16 * 4)
        assert [i for i in range(16) if crops[4 * i + 1] - crops[4 * i + 2] == 1] == [5, 9]
        frames["01-4x4-primed"] = boy.screen.image.copy()

        tap(boy, "start", "select", rest=50)
        assert boy.memory[run + 36 * 4 + 20] == 5
        frames["04-5x5-field"] = boy.screen.image.copy()
        tap(boy, "start", "select", rest=50)
        assert boy.memory[run + 36 * 4 + 20] == 6
        frames["05-6x6-field"] = boy.screen.image.copy()

    for name, frame in sorted(frames.items()):
        path = OUT / (name + ".png")
        frame.save(path)
        width, height = frame.size
        print(f"WROTE {path.relative_to(ROOT).as_posix()} ({width}x{height})")


if __name__ == "__main__":
    main()
