"""Acceptance 5. Check real input timing without a size switch in the cartridge."""
from build_rom import ROM, build
from emulator import emulator, read, symbols, tap, tick_until
from play_through import BEST, FIELD, INTRO, OPENING, PHASE, ROBOT, SCENE, SEED, SHOP, TITLE, Game, plan, route

CROPS = 36 * 4
SIDE = CROPS + 20
TANK = SIDE + 2
DAY_TAPS = CROPS + 12


def visible_press(game, key, label, area, changed, limit, *, render_limit=60):
    boy = game.boy
    before = boy.screen.image.crop(area).tobytes()
    boy.button_press(key)
    visible = None
    for frame in range(1, render_limit + 1):
        if frame == 3:
            boy.button_release(key)
        boy.tick(1)
        if (visible is None and changed() and boy.memory[0xff40] & 0x80
                and boy.screen.image.crop(area).tobytes() != before):
            visible = frame
        if visible and frame >= 3:
            break
    limit = limit() if callable(limit) else limit
    print(f"{label}: {key.upper()} -> {visible} frame(s)"
          + (f" (limit {limit})" if limit is not None else ""))
    assert visible and (limit is None or visible <= limit), (label, visible)
    game.ready()


def tutorial_timing(game):
    boy = game.boy
    game.expect(TITLE)
    visible_press(game, "a", "Title to opening", (0, 88, 160, 144),
                  lambda: game.value("screen") == SCENE, None)
    for scene in (OPENING, INTRO):
        game.expect(SCENE, scene)
        while game.value("screen") == SCENE and game.value("scene_id") == scene:
            page = game.value("scene_page")
            visible_press(game, "a", f"Scene {scene} page {page + 1}", (0, 88, 160, 144),
                          lambda: game.value("screen") != SCENE or game.value("scene_id") != scene
                          or game.value("scene_page") != page,
                          lambda: None if game.value("screen") == FIELD else 6)
    game.expect(FIELD)
    assert game.value("field_cursor") == 5
    tap(boy, "left")
    visible_press(game, "a", "Wrong tutorial cell", (0, 128, 160, 136),
                  lambda: game.get(DAY_TAPS, 4) == 0, None)
    assert game.get(DAY_TAPS, 4) == 0
    visible_press(game, "right", "Cursor to tutorial cell", (23, 23, 49, 49),
                  lambda: game.value("field_cursor") == 5, None)
    for i, at in enumerate((5, 5, 10), 1):
        assert game.value("field_cursor") == at
        if game.value("guide_page") == 1:
            game.press("a")
        y, x = divmod(at, 4)
        area = (24 * x + 4, 24 * y + 6, 24 * x + 20, 24 * y + 23)
        visible_press(game, "a", f"Pour {i} at cell {at}", area,
                      lambda: game.get(DAY_TAPS, 4) == i, 3)
        game.finish_animation()
    assert game.get(BEST) == 4
    print("PASS tutorial input: cells 5, 5, 10; four-crop chain")
    for op, *_ in plan(game.get(SEED, 4), 8)[3:]:
        game.field_key(op)
        game.finish_animation()
        if game.get(PHASE):
            break
    game.press("a", rest=20)
    game.advance_scene(ROBOT, skip=True)
    game.wait(SHOP)
    for button in ("down", "up"):
        previous = game.value("shop_choice")
        visible_press(game, button, "Shop cursor", (0, 16, 8, 112),
                      lambda: game.value("shop_choice") != previous, 4)


def rapid_taps(boy, run):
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
    assert boy.memory[run + SIDE] == 4
    tap(boy, "a")
    tap(boy, "a", rest=40)
    tap(boy, "a")  # Read the second tutorial window before pouring.
    tap(boy, "a", rest=0)
    tick_until(boy, lambda: boy.memory[stage] != 0, frames=20, render=True)
    tap(boy, "a", rest=40)
    assert int.from_bytes(read(boy, run + DAY_TAPS, 4), "little") == 4
    assert boy.memory[stage] == 0
    print("PASS A during four-crop animation: skipped the animation and applied the buffered pour")


def main():
    syms = symbols(ROM)
    with emulator(ROM) as boy:
        run = syms["game_run"]
        tutorial_timing(Game(boy))
    with emulator(ROM) as boy:
        Game(boy).first_field()
        buffered_during_harvest(boy, run, syms["field_anim_stage"])
    test_rom = build(field_day=15)
    with emulator(test_rom) as boy:
        test_syms = symbols(test_rom)
        tick_until(boy, lambda: boy.memory[test_syms["screen"]] == FIELD, frames=500)
        rapid_taps(boy, test_syms["game_run"])


if __name__ == "__main__":
    main()
