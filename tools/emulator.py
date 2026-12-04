"""PyBoy helpers shared by the offline acceptance scripts."""
import re
import shutil
from uuid import uuid4
from contextlib import contextmanager

from pyboy import PyBoy


def symbols(rom):
    text = rom.with_suffix(".noi").read_text(encoding="ascii")
    return {name: int(value, 16) for name, value in re.findall(
        r"^DEF _([^ ]+) 0x([0-9A-Fa-f]+)", text, re.M
    )}


@contextmanager
def emulator(rom, *, ram_in=None, ram_out=None, sound=False):
    # The release ROM and its directory never receive emulator cartridge saves.
    copy = rom.with_name(f"{rom.stem}-{uuid4().hex}.gbc")
    shutil.copyfile(rom, copy)
    try:
        boy = PyBoy(str(copy), window="null", sound_emulated=sound, ram_file=ram_in)
        boy.set_emulation_speed(0)
        try:
            yield boy
        finally:
            boy.stop(save=ram_out is not None, ram_file=ram_out)
    finally:
        copy.unlink()


def tick_until(boy, predicate, frames=120, *, render=False):
    for _ in range(frames):
        if predicate():
            return
        boy.tick(1, render=render)
    if not predicate():
        raise AssertionError(f"Condition timed out after {frames} frames")


def read(boy, address, size):
    return bytes(boy.memory[address:address + size])


def tap(boy, *buttons, hold=2, rest=12):
    for key in buttons:
        boy.button_press(key)
    boy.tick(hold)
    for key in buttons:
        boy.button_release(key)
    boy.tick(rest)
