"""Acceptance 5. Deliver 20 two-frame A taps, at 12-frame intervals, to the release ROM."""
from build_rom import ROM
from emulator import emulator, read, symbols, tap, tick_until

CROPS = 36 * 4
SIDE = CROPS + 20
TANK = SIDE + 2
DAY_TAPS = CROPS + 12


def route(at, target, side):
    y, x = divmod(at, side)
    ty, tx = divmod(target, side)
    return (["down" if ty > y else "up"] * abs(ty - y) +
            ["right" if tx > x else "left"] * abs(tx - x))


def tap_visible(boy, run):
    tap(boy, "down")
    tap(boy, "right")
    # The initial lettuce at cell 5 has its two round indicators in these tiles.
    start = 0x9000 + (5 * 9 + 6) * 16
    before = bytes(boy.memory[0, start:start + 3 * 16])
    boy.button_press("a")
    visible = None
    for frame in range(1, 4):
        if frame == 3:
            boy.button_release("a")
        boy.tick(1)
        after = bytes(boy.memory[0, start:start + 3 * 16])
        if after != before and visible is None:
            visible = frame
    assert visible is not None, "Single pour did not update the indicator within 3 frames"
    tick_until(boy, lambda: boy.memory[run + 5 * 4 + 2] == 1, frames=4)
    print(f"PASS single-tap indicator: changed after {visible} frame(s)")


def rapid_taps(boy, run):
    tap(boy, "start", "select", rest=50)
    tap(boy, "start", "select", rest=50)
    side = boy.memory[run + SIDE]
    assert side == 6
    initial = boy.memory[run + TANK]
    assert initial >= 20
    position = 0
    tank = []

    def choose_target():
        crops = read(boy, run, side * side * 4)
        candidates = [i for i in range(side * side) if crops[4 * i + 1] - crops[4 * i + 2] >= 2]
        return min(candidates, key=lambda i: (len(route(position, i, side)), i))

    def advance(target):
        keys = route(position, target, side)
        for key in keys:
            tap(boy, key, hold=1, rest=1)
        return len(keys) * 2

    target = choose_target()
    advance(target)
    position = target
    start_frame = boy.frame_count
    for i in range(20):
        assert boy.frame_count == start_frame + 12 * i
        boy.button_press("a")
        boy.tick(2, render=False)
        boy.button_release("a")
        boy.tick(2, render=False)
        tank.append(boy.memory[run + TANK])
        assert tank[-1] == initial - i - 1, (i + 1, tank[-1])
        if i < 19:
            target = choose_target()
            spent = advance(target)
            assert spent <= 8, (position, target, spent)
            position = target
        else:
            spent = 0
        boy.tick(8 - spent, render=False)
    actual = int.from_bytes(read(boy, run + DAY_TAPS, 4), "little")
    assert actual == 20, actual
    print(f"PASS rapid A: 20/20 accepted; hold=2 frames, interval=12 frames; 6x6, tank {initial} -> {tank[-1]}")
    print("Tank after each press: " + " ".join(map(str, tank)))


def buffered_during_harvest(boy, run, stage):
    tap(boy, "start", "select", rest=50)
    assert boy.memory[run + SIDE] == 4
    tap(boy, "down")
    tap(boy, "right")
    tap(boy, "a")
    tap(boy, "a", rest=30)
    tap(boy, "down")
    tap(boy, "right")
    tap(boy, "a", rest=0)
    tick_until(boy, lambda: boy.memory[stage] != 0, frames=20, render=True)
    tap(boy, "a", rest=40)
    assert int.from_bytes(read(boy, run + DAY_TAPS, 4), "little") == 4
    assert boy.memory[stage] == 0
    print("PASS A during four-crop animation: skipped the animation and applied the buffered pour")


def main():
    syms = symbols(ROM)
    with emulator(ROM) as boy:
        boy.tick(90)
        run = syms["game_run"]
        tap_visible(boy, run)
        rapid_taps(boy, run)
        buffered_during_harvest(boy, run, syms["field_anim_stage"])


if __name__ == "__main__":
    main()
