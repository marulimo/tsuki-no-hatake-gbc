"""Acceptance 4: drive the release cartridge through all seven days and a reboot."""
from io import BytesIO
import json
import subprocess

from build_rom import ROOT, ROM
from emulator import emulator, read, symbols, tap, tick_until

CROPS = 36 * 4
SCORE, DAY_TAPS, SIDE, TANK, BEST = CROPS, CROPS + 12, CROPS + 20, CROPS + 22, CROPS + 23
SEED, OPS, DAY, PHASE, HARD, HELP = 171, 203, 211, 212, 213, 216
TOTAL, BANK, FANS = 175, 179, 217
UPGRADES, OFFERS = 219, 255
RUN_SIZE = 256
TITLE, SCENE, FIELD, SHOP, PAUSE, INVENTORY, RECORDS, RECAP, LOSS = range(9)
DAY_PHASE, SHOP_PHASE, WON_PHASE, OVER_PHASE = range(4)
OPENING, INTRO, ROBOT, DAY2, DAY3, DAY4, DAY5, DAY6, DAY7, ENDING, SHIP, CREDITS, OVER, _, HOWTO = range(15)
RAIN, BUY, REROLL, LEAVE, RETRY, HUNDRED, TAP_HI = 16, 32, 40, 48, 56, 60, 64


def route(at, target, side):
    y, x = divmod(at, side)
    ty, tx = divmod(target, side)
    return (["down" if ty > y else "up"] * abs(ty - y) +
            ["right" if tx > x else "left"] * abs(tx - x))


def plan(seed, end_day):
    return json.loads(subprocess.check_output(
        ["node", "tools/play_plan.js", str(seed), str(end_day)], cwd=ROOT
    ))


class Game:
    def __init__(self, boy, rom=ROM):
        self.boy = boy
        self.syms = symbols(rom)
        self.run = self.syms["game_run"]
        boy.tick(90)
        self.wait(TITLE)

    def value(self, symbol):
        return self.boy.memory[self.syms[symbol]]

    def get(self, offset, size=1):
        return int.from_bytes(read(self.boy, self.run + offset, size), "little")

    def state(self):
        return self.get(DAY), self.get(PHASE), self.get(BEST), self.get(SCORE, 4)

    def expect(self, screen, scene=None):
        actual = self.value("screen")
        assert actual == screen, (actual, screen, self.state())
        if scene is not None:
            assert self.value("scene_id") == scene, (self.value("scene_id"), scene)

    def ready(self):
        tick_until(self.boy, lambda: bool(self.boy.memory[0xff40] & 0x80), frames=160, render=True)
        self.boy.tick(2)

    def wait(self, screen):
        tick_until(self.boy, lambda: self.value("screen") == screen, frames=170, render=True)
        self.ready()

    def press(self, button, rest=7):
        tap(self.boy, button, hold=2, rest=rest)

    def advance_scene(self, scene, *, skip=False):
        self.expect(SCENE, scene)
        if skip:
            self.press("start", rest=20)
        else:
            for _ in range(30):
                if self.value("screen") != SCENE or self.value("scene_id") != scene:
                    break
                self.press("a", rest=9)
            else:
                raise AssertionError(f"Scene {scene} did not finish")
        self.ready()

    def field_key(self, at, *, rest=7):
        if self.value("guide_page") == 1:
            self.press("a")
        for key in route(self.value("field_cursor"), at, self.get(SIDE)):
            self.press(key, rest=3)
        self.press("a", rest=rest)

    def finish_animation(self):
        tick_until(self.boy, lambda: self.value("field_anim_stage") == 0, frames=350, render=True)
        self.boy.tick(2)

    def shop_select(self, i):
        for _ in range(7):
            if self.value("shop_choice") == i:
                break
            self.press("down", rest=4)
        else:
            raise AssertionError(f"Shop cursor did not reach {i}")
        self.press("a", rest=20)
        self.ready()

    def capture(self, name, capture):
        if capture:
            self.ready()
            capture(name, self.boy.screen.image.copy())

    def first_field(self, capture=None):
        self.capture("title", capture)
        self.press("a", rest=14)
        self.expect(SCENE, OPENING)
        self.press("a")
        self.capture("op-fall", capture)
        for _ in range(3):
            self.press("a")
        self.capture("op-seed", capture)
        self.advance_scene(OPENING)
        self.expect(SCENE, INTRO)
        self.capture("intro", capture)
        self.advance_scene(INTRO)
        self.wait(FIELD)
        self.capture("day1-guide", capture)

    def ending(self, capture):
        self.press("a", rest=25)
        self.expect(SCENE, ENDING)
        self.press("a")
        self.capture("ending", capture)
        self.advance_scene(ENDING)
        self.expect(RECAP)
        self.capture("recap", capture)
        for _ in range(7):
            self.press("a", rest=11)
        self.expect(SCENE, SHIP)
        self.boy.tick(59)
        self.capture("ship", capture)
        self.advance_scene(SHIP)
        self.expect(SCENE, CREDITS)
        for _ in range(6):
            self.press("a")
        self.capture("credits", capture)
        self.advance_scene(CREDITS)
        self.wait(TITLE)
        self.capture("title-unlocked", capture)

    def replay(self, operations, capture=None, *, report=False, finish_ending=True):
        buys = pours = 0
        ripe_captured = big_captured = False
        for index, row in enumerate(operations):
            op, day, phase, best, score, next_day, next_phase, next_best, next_score, tank = row
            if phase == DAY_PHASE:
                self.expect(FIELD)
                ops = self.get(OPS, 4)
                if op == RAIN:
                    self.press("select")
                    self.press("a")
                else:
                    self.field_key(op - TAP_HI if op >= TAP_HI else op)
                    pours += 1
                tick_until(self.boy, lambda: self.get(OPS, 4) == ops + 1, frames=90, render=True)
                self.boy.tick(8)
                self.finish_animation()
                if capture and not big_captured and next_phase == DAY_PHASE and next_best >= 5 and next_best > best:
                    self.capture("large-chain", capture)
                    big_captured = True
                if capture and not ripe_captured and day == 7 and next_phase == DAY_PHASE:
                    crops = read(self.boy, self.run, 16 * 4)
                    ripe = {kind for kind, need, fill, gold in zip(
                        crops[::4], crops[1::4], crops[2::4], crops[3::4], strict=True
                    ) if need - fill == 1 and not gold}
                    if ripe == {1, 2, 3, 4}:
                        self.capture("day7-ripe", capture)
                        ripe_captured = True
                if index == 2:
                    assert next_best == 4
                    self.capture("day1-chain-result", capture)
                    if report:
                        print(f"PASS tutorial: cells 5, 5, 10; four crops; score={next_score}")
            elif phase == WON_PHASE:
                assert op == HUNDRED
                self.expect(TITLE)
                self.press("down")  # hard
                self.press("down")  # hundred days
                assert self.value("selected") == 2
                self.press("a", rest=25)
                self.wait(SHOP)
            elif phase == OVER_PHASE:
                assert op == RETRY
                self.expect(LOSS)
                self.press("a", rest=25)
                self.wait(FIELD)
            else:
                self.expect(SHOP)
                count = self.get(OFFERS)
                if op == LEAVE:
                    self.shop_select(count + 1)
                    if next_day <= 7:
                        self.expect(SCENE, DAY2 + next_day - 2)
                        self.capture(f"scene-day{next_day}", capture)
                        self.advance_scene(DAY2 + next_day - 2)
                    self.wait(FIELD)
                    if next_day in (8, 15):
                        side = self.get(SIDE)
                        assert side == (5 if next_day == 8 else 6)
                        self.capture(f"field-{side}x{side}", capture)
                        if report:
                            print(f"PASS hundred days: day={next_day}, field={side}x{side}, tank={tank}")
                    elif report:
                        print(f"PASS reached day {next_day}")
                else:
                    self.shop_select(count if op == REROLL else op - BUY)
                    if op != REROLL:
                        buys += 1
                        if buys == 1:
                            self.capture("shop-stock", capture)
            assert self.state() == (next_day, next_phase, next_best, next_score), (row, self.state())
            assert self.get(TANK) == tank, (row, self.get(TANK))
            if phase == DAY_PHASE and next_phase != DAY_PHASE:
                self.capture(f"day{day}-{'loss' if next_phase == OVER_PHASE else 'clear'}", capture)
                if next_phase == WON_PHASE:
                    if not finish_ending:
                        assert index + 1 == len(operations), "Replay must stop at the winning move"
                        return
                    self.ending(capture)
                else:
                    self.press("a", rest=25)
                    if next_phase == SHOP_PHASE:
                        if day == 1:
                            self.expect(SCENE, ROBOT)
                            self.press("a")
                            self.capture("robot", capture)
                            self.advance_scene(ROBOT)
                        self.wait(SHOP)
                        self.capture("shop" if day == 1 else f"shop-day{day}", capture)
                    else:
                        self.expect(SCENE, OVER)
                        self.advance_scene(OVER)
                        self.wait(LOSS)
        if report:
            assert buys > 0 and pours > 3
            print(f"PASS button replay: {len(operations)} Web operations, {pours} pours, {buys} purchases")


def lose(game, capture=None, *, action="retry"):
    game.first_field()
    initial = game.get(TANK)
    for at in (5, 5, 10):
        game.field_key(at)
        game.finish_animation()
    assert (game.get(TOTAL, 4), game.get(BANK, 8)) == (380, 5)
    while game.get(PHASE) == DAY_PHASE:
        crops = read(game.boy, game.run, 16 * 4)
        target = next(i for i in range(16) if crops[i * 4 + 1] - crops[i * 4 + 2] > 1)
        game.field_key(target)
    assert game.get(TANK) == 0 and game.get(PHASE) == OVER_PHASE
    game.press("a", rest=23)
    game.expect(SCENE, OVER)
    game.capture("over", capture)
    game.advance_scene(OVER)
    game.wait(LOSS)
    game.capture("retry-menu", capture)
    if action != "retry":
        if action == "title":
            game.press("down")
            game.capture("loss-title", capture)
        game.press("a" if action == "title" else "b", rest=25)
        game.wait(TITLE)
        game.press("down")
    game.press("a", rest=25)
    game.wait(FIELD)
    retry = read(game.boy, game.run, RUN_SIZE)
    assert (game.get(TANK), game.get(HELP), game.get(TOTAL, 4), game.get(BANK, 8)) == (18, 3, 0, 0)
    game.capture("retry-field", capture)
    return retry, initial


def main():
    out = ROOT / "evidence" / "play"
    out.mkdir(parents=True, exist_ok=True)
    counter = 0

    def evidence(name, image):
        nonlocal counter
        counter += 1
        image.save(out / f"{counter:02}-{name}.png")

    won = BytesIO()
    with emulator(ROM, ram_out=won) as boy:
        game = Game(boy)
        game.first_field(evidence)
        game.replay(plan(game.get(SEED, 4), 8), evidence, report=True)
        assert game.get(DAY) == 8
    with emulator(ROM, ram_in=BytesIO(won.getvalue())) as boy:
        game = Game(boy)
        game.press("down")  # continue
        game.press("down")  # hard
        game.press("a")
        game.press("a", rest=15)  # confirm replacing the active run
        game.expect(SCENE, INTRO)
        game.advance_scene(INTRO)
        game.wait(FIELD)
        assert game.get(HARD) == 1 and game.get(DAY) == 1
        game.capture("hard-day1", evidence)
        print("PASS ending, recap, ship, credits, and persisted hard-mode unlock")
    saved = BytesIO()
    with emulator(ROM, ram_out=saved) as boy:
        retry, initial = lose(Game(boy), evidence)
        print(f"PASS over and retry: tank 0 -> {initial + 3}; start-of-day bonus +3")
    with emulator(ROM, ram_in=BytesIO(saved.getvalue())) as boy:
        game = Game(boy)
        game.press("down")
        game.press("a", rest=25)
        game.wait(FIELD)
        assert read(boy, game.run, RUN_SIZE) == retry
        game.capture("continue", evidence)
        print(f"PASS power cycle: continue restored {RUN_SIZE} run bytes exactly")
    previous = bytearray(saved.getvalue())
    assert len(previous) == 8192 and previous[0] == previous[4096] == 0xa7
    newest = max((0, 4096), key=lambda offset: int.from_bytes(previous[offset + 5:offset + 7], "little"))
    previous[newest + 15] ^= 0x80
    with emulator(ROM, ram_in=BytesIO(previous)) as boy:
        game = Game(boy)
        game.press("down")
        game.press("a", rest=25)
        game.wait(FIELD)
        assert game.get(HELP) == 0 and game.get(TANK) == initial
        print("PASS checksum fallback: corrupted newest slot, continued from older valid slot")
    garbage = bytes((i * 77 + 59) & 255 for i in range(8192))
    with emulator(ROM, ram_in=BytesIO(garbage)) as boy:
        game = Game(boy)
        game.press("down")
        game.press("a")
        game.expect(RECORDS)
        print("PASS invalid RAM: boot and records work with no continue entry")
    print(f"WROTE {counter} screenshots in evidence/play/")


if __name__ == "__main__":
    main()
