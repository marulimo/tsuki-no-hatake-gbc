"""Capture the acceptance 6 screens from the release cartridge."""
from build_rom import ROOT, ROM
from emulator import emulator, read, tick_until
from play_through import Game, HOWTO, RECORDS, SCENE, SEED, lose, plan

OUT = ROOT / "evidence" / "shots"

NAMES = {
    "title": "06-title",
    "op-fall": "07-opening-fall",
    "op-seed": "08-opening-seed",
    "intro": "09-intro",
    "robot": "10-robot",
    "scene-day6": "11-day6",
    "shop": "12-shop",
    "over": "13-over",
    "ending": "14-ending",
    "credits": "15-credits",
    "help": "16-how-to",
    "records": "17-records",
    "ship": "18-ship",
    "recap": "19-recap",
    "title-unlocked": "20-title-unlocked",
    "day1-guide": "21-day1-guide",
    "shop-stock": "22-shop-stock",
    "day7-ripe": "24-4x4-ripe",
    "large-chain": "25-large-chain",
    "day1-clear": "26-goal",
    "field-5x5": "04-5x5-field",
    "field-6x6": "05-6x6-field",
}


def field_views(game, frames):
    game.first_field()
    boy = game.boy
    game.field_key(5)
    game.field_key(5, rest=25)
    game.finish_animation()
    game.field_key(10, rest=0)
    tick_until(boy, lambda: game.value("field_anim_stage") == 2, frames=45, render=True)
    tick_until(boy, lambda: game.value("field_anim_stage") == 1, frames=45, render=True)
    boy.tick(1)
    frames["02-4x4-chain"] = boy.screen.image.copy()
    tick_until(boy, lambda: game.value("field_anim_stage") == 2, frames=45, render=True)
    tick_until(boy, lambda: game.value("field_anim_stage") == 1, frames=45, render=True)
    boy.tick(2)
    frames["23-4x4-chain-four"] = boy.screen.image.copy()
    game.finish_animation()
    assert game.get(144, 4) == 380
    frames["03-4x4-formula"] = boy.screen.image.copy()

    # Two more pours leave precisely the two adjacent, primed cells 5 and 9.
    game.field_key(5, rest=14)
    game.field_key(6, rest=32)
    game.finish_animation()
    game.press("left")
    game.press("b")
    crops = read(boy, game.run, 16 * 4)
    assert [i for i in range(16) if crops[4 * i + 1] - crops[4 * i + 2] == 1] == [5, 9]
    frames["01-4x4-primed"] = boy.screen.image.copy()


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    frames = {}

    def capture(name, frame):
        if name in NAMES:
            frames[NAMES[name]] = frame

    with emulator(ROM) as boy:
        game = Game(boy)
        game.first_field(capture)
        game.replay(plan(game.get(SEED, 4), 15), capture)
        game.press("start")
        game.press("up")  # title, at the bottom of the pause menu
        game.press("a", rest=25)
        for _ in range(4):
            game.press("down")
        game.press("a")
        game.expect(RECORDS)
        game.capture("records", capture)

    with emulator(ROM) as boy:
        field_views(Game(boy), frames)

    with emulator(ROM) as boy:
        game = Game(boy)
        lose(game, capture)
        game.press("start")
        game.press("down")
        game.press("down")
        game.press("a")
        game.expect(SCENE, HOWTO)
        game.capture("help", capture)
        game.advance_scene(HOWTO, skip=True)

    assert len(frames) == len(NAMES) + 4, sorted(frames)
    for name, frame in sorted(frames.items()):
        path = OUT / (name + ".png")
        frame.save(path)
        width, height = frame.size
        print(f"WROTE {path.relative_to(ROOT).as_posix()} ({width}x{height})")


if __name__ == "__main__":
    main()
