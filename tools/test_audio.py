"""Check the release cartridge's APU writes, music data, and saved sound setting."""
from array import array
from collections import Counter
from io import BytesIO
from math import log2
import os
from pathlib import Path
import sys
import wave

from build_rom import ROOT, ROM
from emulator import emulator, symbols
from gen_audio import FRAME_RATE, SOURCE, load_score
from play_through import ENDING, FIELD, OVER, SCENE, SEED, SHOP, Game, lose, plan

NR11, NR12, NR22, NR32, NR42, NR52 = 0xff11, 0xff12, 0xff17, 0xff1c, 0xff21, 0xff26


def note_name(midi):
    return ("C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B")[midi % 12] + str(midi // 12 - 1)


def compare_score():
    if not os.environ.get("WEB_SRC"):
        print("SKIP score comparison: set WEB_SRC to access the original score")
        return
    score = load_score(Path(os.environ["WEB_SRC"]) / SOURCE)
    offset = symbols(ROM)["music_melody"]
    raw = ROM.read_bytes()
    time = 0
    notes = []
    while time < round(32 * 60 * FRAME_RATE / score["BPM"]):
        ticks, low, high = raw[offset:offset + 3]
        assert ticks
        offset += 3
        period = low | high << 8
        if period:
            midi = round(69 + 12 * log2((131072 / (2048 - period)) / 440))
            notes.append((time, note_name(midi)))
        time += ticks
    expected = [(round((i * 4 + at) * 60 * FRAME_RATE / score["BPM"]), note_name(midi))
                for i, (_, _, phrase) in enumerate(score["BARS"][:8]) for at, midi, _, _ in phrase]
    assert notes == expected, (notes, expected)
    print("PASS ROM score against bgm.py, right hand bars 1-8: " + " ".join(n for _, n in notes))


class Writes:
    def __init__(self, boy):
        self.boy = boy
        self.writes = [[], [], []]
        self.low = [0, 0, 0]
        rom = ROM.read_bytes()
        syms = symbols(ROM)
        for channel, register in enumerate((0x13, 0x18, 0x1d)):
            start = syms[f"audio_ch{channel + 1}_frequency"]
            # NR13/23/33 and their high bits are write-only. Catch the CPU's
            # actual LDH instructions and sample A just before each write.
            for high in (False, True):
                address = rom.index(bytes((0xe0, register + high)), start, start + 16)
                boy.hook_register(0, address, self.write, (channel, high))

    def write(self, info):
        channel, high = info
        value = self.boy.register_file.A
        if high:
            self.writes[channel].append((self.boy.frame_count, self.low[channel] | (value & 7) << 8))
        else:
            self.low[channel] = value


def levels(boy):
    return tuple(boy.memory[register] & mask for register, mask in
                 ((NR12, 0xf0), (NR22, 0xf0), (NR32, 0x60), (NR42, 0xf0)))


def sample(writes, name, frames=300, record=None):
    boy = writes.boy
    starts = [len(t) for t in writes.writes]
    states = Counter()
    for _ in range(frames):
        boy.tick(1, render=False, sound=True)
        states[levels(boy)] += 1
        if record is not None:
            record.extend(boy.sound.raw_buffer[:boy.sound.raw_buffer_head])
    varied = [len({v for v in group if v}) for group in zip(*states, strict=True)]
    changes = [len(set(period for _, period in t[start:] if period)) for t, start in zip(writes.writes, starts)]
    assert len(states) > 1 and all(varied[:3]), states
    assert all(n >= 2 for n in changes), changes
    assert varied[3] == 0, states
    print(f"PASS {name}: {frames} frames, NR12/NR22/NR32/NR42 states={len(states)}, "
          f"distinct nonzero frequency writes CH1/CH2/CH3={changes}, NR42=0")


def muted(boy, name):
    for _ in range(240):
        boy.tick(1, render=False, sound=True)
        assert not boy.memory[NR52] & 0x80 and not any(levels(boy))
    print(f"PASS sound off ({name}): NR52 disabled and all four levels remain zero for 240 frames")


def save_wave(boy, pcm):
    width = boy.sound.sample_rate * 20 * 2
    assert len(pcm) >= width
    path = ROOT / "evidence" / "audio" / "field.wav"
    path.parent.mkdir(parents=True, exist_ok=True)
    # PyBoy gives signed 8-bit samples. Convert to signed 16-bit PCM stereo.
    pcm = pcm[:width]
    assert max(pcm) > min(pcm), "Silent WAV"
    means = [sum(pcm[i::2]) / (width // 2) for i in (0, 1)]
    samples = array("h", (round((x - means[i % 2]) * 256) for i, x in enumerate(pcm)))
    if sys.byteorder != "little":
        samples.byteswap()
    with wave.open(str(path), "wb") as file:
        file.setparams((2, 2, boy.sound.sample_rate, 0, "NONE", "not compressed"))
        file.writeframes(samples.tobytes())
    print(f"WROTE {path.relative_to(ROOT).as_posix()} (20.00 s, {boy.sound.sample_rate} Hz, PCM stereo)")


def pour_effect(writes):
    boy = writes.boy
    saved = BytesIO()
    boy.save_state(saved)

    def trace(press):
        offsets = [len(track) for track in writes.writes]
        start = boy.frame_count
        if press:
            boy.button_press("a")
        boy.tick(2)
        if press:
            assert boy.memory[NR22] & 0xf0 == 0xa0 and boy.memory[NR52] & 2
            boy.button_release("a")
        boy.tick(12)
        if press:
            assert not boy.memory[NR22] & 0xf0
        boy.tick(146, render=False)
        return [[(frame - start, pitch) for frame, pitch in track[offset:]]
                for track, offset in zip(writes.writes, offsets, strict=True)]

    clean = trace(False)
    saved.seek(0)
    boy.load_state(saved)
    played = trace(True)
    assert played[0] == clean[0] and played[2] == clean[2], (played, clean)
    assert played[1][0][0] < 2, played[1]
    assert [event for event in played[1] if event[0] >= 7] == [
        event for event in clean[1] if event[0] >= 7
    ]
    print("PASS A effect: CH2 triggered immediately and rejoined at the next scheduled note; CH1/CH3 unchanged")


def main():
    compare_score()
    with emulator(ROM, sound=True) as boy:
        writes = Writes(boy)
        game = Game(boy)
        sample(writes, "title")
        # Start the field track, and record from its first hardware note write.
        game.press("a", rest=12)
        game.press("start", rest=12)
        boy.button_press("start")
        old = len(writes.writes[0])
        # Ensure a fresh Start edge after the previous press.
        boy.tick(1)
        boy.button_release("start")
        boy.tick(1)
        for _ in range(160):
            boy.tick(1, sound=True)
            if (game.value("screen") == FIELD and len(writes.writes[0]) > old
                    and boy.memory[NR11] & 0xc0 == 0x80):
                break
        else:
            raise AssertionError("Field music never started")
        pcm = array("b", boy.sound.raw_buffer[:boy.sound.raw_buffer_head])
        sample(writes, "field", 1210, pcm)
        save_wave(boy, pcm)
        pour_effect(writes)

    with emulator(ROM, sound=True) as boy:
        game = Game(boy)
        writes = Writes(boy)
        game.first_field()
        def capture(name, _):
            if name == "shop":
                game.expect(SHOP)
                sample(writes, "store")
            elif name == "ending":
                game.expect(SCENE, ENDING)
                starts = [len(track) for track in writes.writes]
                active = []
                for _ in range(300):
                    boy.tick(1, render=False, sound=True)
                    active.append(boy.memory[NR52] & 0xf)
                assert [len(track) for track in writes.writes] == starts
                assert set(active) <= {0, 4} and active.count(4) > 270, active
                print("PASS ending: PCM on CH3 for 300 frames; all three score voices stopped")
        game.replay(plan(game.get(SEED, 4), 7), capture)
        assert not boy.memory[0xff07] & 4, "PCM timer kept running after returning to the title"
        print("PASS returning to title early stops the PCM timer")

    ram = BytesIO()
    with emulator(ROM, sound=True, ram_out=ram) as boy:
        game = Game(boy)
        game.press("up")
        game.press("a")
        muted(boy, "title")
        game.press("down")
        game.first_field()
        game.press("a")
        muted(boy, "field after A")
    with emulator(ROM, sound=True, ram_in=BytesIO(ram.getvalue())) as boy:
        Game(boy)
        muted(boy, "power cycle")
    with emulator(ROM, sound=True) as boy:
        game = Game(boy)

        def loss_screen(name, _):
            if name == "over":
                game.expect(SCENE, OVER)
                muted(boy, "loss scene")
        lose(game, loss_screen)


if __name__ == "__main__":
    main()
