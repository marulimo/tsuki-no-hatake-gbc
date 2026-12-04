"""Exercise day-end saving and the review's controller and display regressions."""
from binascii import crc_hqx
from io import BytesIO
import struct

from build_rom import ROM
from emulator import emulator, read, tick_until
from gen_text import ALPHABET
from play_through import (
    BANK, DAY, DAY_PHASE, FANS, FIELD, HELP, INVENTORY, OFFERS,
    OVER_PHASE, PHASE, RECORDS, RUN_SIZE, SCORE, SEED, SHOP, SHOP_PHASE, SIDE,
    TANK, TITLE, TOTAL, UPGRADES, WON_PHASE, Game, lose, plan,
)

RECAP = 2 * RUN_SIZE
NORMAL_BEST, HARD_BEST, HUNDRED_SCORE, WINS = range(RECAP + 28, RECAP + 44, 4)
HUNDRED_DAY, HAS_ACTIVE, HAS_COMPLETED, HUNDRED_WON = WINS + 4, WINS + 6, WINS + 7, WINS + 11


def put(run, at, value, size=1):
    run[at:at + size] = value.to_bytes(size, "little")


def fixture(day, *, score=0, total=0, bank=0, fans=0, tank=15, primed=False, hard=False):
    side = 6 if day >= 15 else 5 if day >= 8 else 4
    run = bytearray(RUN_SIZE)
    run[:4 * side**2] = bytes((2, 3, 2 if primed else 0, 0)) * side**2
    put(run, SCORE, score, 4)
    run[SIDE:SIDE + 3] = bytes((side, side**2, tank))
    put(run, SEED, 7919, 4)
    put(run, TOTAL, total, 4)
    put(run, BANK, bank, 8)
    run[DAY:DAY + 5] = bytes((day, DAY_PHASE, hard, 0, day >= 8))
    run[FANS] = fans
    run[UPGRADES + 22] = fans == 2  # Vane
    return run


def ram(run, *, best=(0, 0, False), legacy=False):
    state = bytearray(HUNDRED_WON + 1)
    state[:RUN_SIZE] = run
    state[HAS_ACTIVE:HAS_ACTIVE + 5] = bytes((1, 0, 1, 1, 0))
    state[HUNDRED_DAY], score, state[HUNDRED_WON] = best
    put(state, HUNDRED_SCORE, score, 4)
    if legacy:
        state.pop()
    else:
        state.extend(run if run[PHASE] == DAY_PHASE else bytes(RUN_SIZE))
    serial = struct.pack("<H", 1)
    crc = struct.pack("<H", crc_hqx(serial + state, 0xffff))
    slot = b"\xa7THK" + bytes((1 if legacy else 2,)) + serial + crc + state
    return BytesIO(slot.ljust(8192, b"\xff"))


def restore(boy, screen=FIELD):
    game = Game(boy)
    game.press("down")
    game.press("a", rest=35)
    game.wait(screen)
    return game


def saved_int(game, at, size=1):
    return int.from_bytes(read(game.boy, game.syms["storage"] + at, size), "little")


def generation(game):
    return int.from_bytes(read(game.boy, game.syms["save_generation"], 2), "little")


def tiles(boy, x, y, width):
    at = 0x9800 + 32 * y + x
    return "".join(ALPHABET[boy.memory[0, i]] for i in range(at, at + width)).strip()


def use_fan(game):
    game.press("select")
    assert tiles(game.boy, 1, 13, 18) == "そうふうきを まわす？"
    game.press("a")


def wait_result(game, phase):
    tick_until(game.boy, lambda: game.get(PHASE) == phase, frames=90, render=True)
    game.finish_animation()
    game.expect(FIELD)


def ordinary_shop():
    parked = BytesIO()
    with emulator(ROM, ram_out=parked) as boy:
        game = Game(boy)
        game.first_field()
        stamp = generation(game)
        for op, *_ in plan(game.get(SEED, 4), 8):
            game.field_key(op)
            game.finish_animation()
            if game.get(PHASE) == SHOP_PHASE:
                break
        game.expect(FIELD)
        assert game.get(PHASE) == SHOP_PHASE and generation(game) == stamp + 1
        expected = read(boy, game.run, RUN_SIZE)

        # Acknowledging the result and entering the shop must not write again.
        recorded = BytesIO()
        boy.save_state(recorded)
        game.press("a", rest=25)
        assert generation(game) == stamp + 1
        boy.load_state(BytesIO(recorded.getvalue()))
    with emulator(ROM, ram_in=BytesIO(parked.getvalue())) as boy:
        game = restore(boy, SHOP)
        assert read(boy, game.run, RUN_SIZE) == expected
    print("PASS B: day 1 result saved the shop before A; reboot restored all 256 bytes")


def wins():
    for day, goal, hard in ((7, 18000, True), (100, 29550000, True)):
        before = fixture(day, score=goal - 10, total=goal * 2, fans=2, primed=True, hard=hard)
        saved = BytesIO()
        with emulator(ROM, ram_in=ram(before, best=(100, 999999999, False), legacy=True), ram_out=saved) as boy:
            game = restore(boy)
            use_fan(game)
            wait_result(game, WON_PHASE)
            total = game.get(TOTAL, 4)
            assert generation(game) == 2
            displayed = BytesIO()
            boy.save_state(displayed)
            game.press("a", rest=35)
            assert generation(game) == 2
            boy.load_state(BytesIO(displayed.getvalue()))
        with emulator(ROM, ram_in=BytesIO(saved.getvalue())) as boy:
            game = Game(boy)
            assert not saved_int(game, HAS_ACTIVE)
            if day == 7:
                assert saved_int(game, WINS, 4) == 1 and saved_int(game, HAS_COMPLETED)
                assert saved_int(game, HARD_BEST, 4) == total
                game.press("down")
                game.press("down")
                game.press("a", rest=30)
                game.wait(SHOP)
                assert game.get(DAY) == 7 and game.get(FANS) == 1
            else:
                assert saved_int(game, HUNDRED_WON) and saved_int(game, HUNDRED_DAY) == 100
                assert saved_int(game, HUNDRED_SCORE, 4) == total
                game.press("down")
                game.press("a")
                game.wait(RECORDS)
                assert tiles(boy, 1, 9, 18) == "100にち やりきった！"
        print(f"PASS B/E: day {day} clear saved before A, generation 2, score {total}")


def retry_and_records():
    for action in ("retry", "back", "title"):
        with emulator(ROM) as boy:
            game = Game(boy)
            def check_menu(name, _):
                if name == "retry-menu":
                    assert tiles(boy, 2, 2, 17) == "くうきが なくなった"
            lose(game, check_menu, action=action)
            assert saved_int(game, NORMAL_BEST, 4) == 380
            assert generation(game) == 2
        print(f"PASS A/D/E: loss via {action}, continued with total 0, bank 0, tank 18, best 380")

    before = fixture(2, total=600, bank=21, fans=1, tank=1, hard=True)
    before[2] = 2
    morning = bytearray(before)
    saved = BytesIO()
    with emulator(ROM, ram_in=ram(before), ram_out=saved) as boy:
        game = restore(boy)
        use_fan(game)
        game.finish_animation()
        assert game.get(FANS) == 0 and game.get(TOTAL, 4) == 630
        # A mid-day pause save must retain the separate morning across reboot.
        game.press("start")
        game.press("up")
        game.press("a", rest=30)
        game.wait(TITLE)
    lost = BytesIO()
    with emulator(ROM, ram_in=BytesIO(saved.getvalue()), ram_out=lost) as boy:
        game = restore(boy)
        assert game.get(FANS) == 0 and game.get(TOTAL, 4) == 630
        game.field_key(15)
        wait_result(game, OVER_PHASE)
        assert generation(game) == 3
    with emulator(ROM, ram_in=BytesIO(lost.getvalue())) as boy:
        game = restore(boy)
        morning[TANK] += 3
        morning[HELP] = 3
        assert read(boy, game.run, RUN_SIZE) == morning
        assert saved_int(game, HARD_BEST, 4) == 630
    print("PASS A/B/E: consumed fan, pause/reboot, loss/reboot restored all morning bytes plus tank/help")

    for day, run_total, best, expected in (
        (100, 400, (100, 100, True), (100, 100, True)),
        (99, 400, (98, 600, False), (99, 400, False)),
        (99, 400, (99, 600, False), (99, 600, False)),
        (99, 800, (99, 600, False), (99, 800, False)),
        (99, 800, (100, 600, False), (100, 600, False)),
    ):
        with emulator(ROM, ram_in=ram(fixture(day, total=run_total, tank=1), best=best)) as boy:
            game = restore(boy)
            game.press("a")
            wait_result(game, OVER_PHASE)
            assert not saved_int(game, HAS_ACTIVE)
            assert (saved_int(game, HUNDRED_DAY), saved_int(game, HUNDRED_SCORE, 4),
                    bool(saved_int(game, HUNDRED_WON))) == expected
        print(f"PASS E: hundred-day loss ({day}, {run_total}) vs {best} -> {expected}")


def fan_timing():
    with emulator(ROM, ram_in=ram(fixture(35, fans=2, primed=True))) as boy:
        game = Game(boy)
        for y in range(18):
            boy.memory[1, 0x9800 + y * 32 + 20] = 0xff
        game.press("down")
        game.press("a", rest=35)
        game.wait(FIELD)
        assert all((boy.memory[0, 0x9800 + y * 32 + 20], boy.memory[1, 0x9800 + y * 32 + 20])
                   == (144, 0) for y in range(18))
        game.press("select")
        area = (3, 3, 14, 14)
        old = boy.screen.image.crop(area).tobytes()
        start = boy.frame_count
        boy.button_press("a")
        boy.tick(2)
        boy.button_release("a")
        tick_until(boy, lambda: boy.screen.image.crop(area).tobytes() != old, frames=10, render=True)
        latency = boy.frame_count - start
        tick_until(boy, lambda: game.get(FANS) == 1 and game.value("field_anim_stage") == 1,
                   frames=60, render=True)
        game.press("select", rest=0)
        assert game.value("field_anim_stage")
        game.press("a", rest=0)
        game.finish_animation()
        tick_until(boy, lambda: tiles(boy, 1, 13, 18) == "そうふうきを まわす？", render=True)
        boy.tick(10)
        assert game.get(FANS) == 1 and game.get(PHASE) == DAY_PHASE
        assert boy.frame_count - start < 360
        game.press("a", rest=15)
        assert game.get(FANS) == 0
        print(f"PASS C/H: 36 crops, first changed field pixels after {latency} frames; "
              "buffered SELECT/A kept fan 2 until a fresh A")
        print("PASS G: dirty VRAM column 21 reset to soil tiles and palette 0")


def balance_views(capture=None):
    balance = 104442434
    for bank, short in (
        (99999999, "99999999"), (100000000, "1.00おく"), (balance, "1.04おく"),
        (1234567890123, "1.23ちょう"), (18446744073709551615, "1844.6けい"),
    ):
        with emulator(ROM, ram_in=ram(fixture(49, bank=bank))) as boy:
            game = restore(boy)
            assert tiles(boy, 12, 9, 8) == short
            if capture and bank == balance:
                capture("bank-field", boy.screen.image.copy())
            game.press("start")
            game.press("down")
            game.press("a", rest=25)
            game.wait(INVENTORY)
            assert tiles(boy, 0, 1, 20) == str(bank)
            if capture and bank == balance:
                capture("bank-inventory", boy.screen.image.copy())

    store = fixture(48, bank=104442448)
    store[PHASE] = SHOP_PHASE
    store[OFFERS] = 5
    store[OFFERS - 10:OFFERS] = bytes((0, 0, 1, 0, 2, 0, 6, 0, 3, 0))
    for bank in (104442448, 0, 18446744073709551615):
        put(store, BANK, bank, 8)
        with emulator(ROM, ram_in=ram(store)) as boy:
            restore(boy, SHOP)
            assert tiles(boy, 20 - len(str(bank)), 0, len(str(bank))) == str(bank)
            if not bank:
                assert tiles(boy, 1, 17, 18) == "ボンベが たりない"
            if capture and bank < 2**63:
                capture("bank-shop" if bank else "shop-short", boy.screen.image.copy())
    if not capture:
        print("PASS F: HUD units at 100 million, trillion and max uint64; full digits in shop/inventory")
        print("PASS shop shortage: explanation shown immediately on the unaffordable selection")


def shop_description_limits():
    store = fixture(48, bank=0)
    store[PHASE] = SHOP_PHASE
    store[OFFERS] = 2
    store[OFFERS - 10:OFFERS - 6] = bytes((4, 0, 8, 0))
    for extra in (0, 1):
        store[UPGRADES + 23:UPGRADES + 25] = bytes((extra, extra))
        with emulator(ROM, ram_in=ram(store)) as boy:
            game = restore(boy, SHOP)
            assert tiles(boy, 1, 16, 18) == f"ひりょうは {2 + extra}しゅるいまで"
            game.press("down")
            assert tiles(boy, 1, 16, 18) == f"ながい ねは {1 + extra}しゅるいまで"
    print("PASS shop descriptions: fertilizer 2 -> 3 types, roots 1 -> 2 types with upgrades")


if __name__ == "__main__":
    ordinary_shop()
    wins()
    retry_and_records()
    fan_timing()
    balance_views()
    shop_description_limits()
