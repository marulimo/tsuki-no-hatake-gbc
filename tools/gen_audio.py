"""Translate the Web score to three Game Boy channels without importing its renderer."""
import ast
from collections import defaultdict
import os
from pathlib import Path
from types import SimpleNamespace

ROOT = Path(__file__).resolve().parents[1]
FRAME_RATE = 4194304 / 70224
SOURCE = Path("music-story/bgm.py")


def load_score(path):
    tree = ast.parse(path.read_text(encoding="utf-8"))
    names = {"BPM", "VOICINGS", "BARS"}
    nodes = [n for n in tree.body if isinstance(n, ast.Assign)
             and isinstance(n.targets[0], ast.Name) and n.targets[0].id in names]
    nodes += [n for n in tree.body if isinstance(n, ast.FunctionDef) and n.name == "score"]
    scope = {"Note": lambda *args: SimpleNamespace(**dict(
        zip(("part", "at", "pitch", "length", "velocity"), args, strict=True)))}
    exec(compile(ast.Module(nodes, type_ignores=[]), str(path), "exec"), scope)
    return scope


def frequency(pitch, wave=False):
    hz = 440 * 2 ** ((pitch - 69) / 12)
    return round(2048 - (65536 if wave else 131072) / hz)


def tracks(score):
    notes = score["score"]()
    chords = defaultdict(list)
    for note in notes:
        if note.part == "LH":
            chords[note.at].append(note)
    pairs = [sorted(chord, key=lambda n: n.pitch) for chord in chords.values()]
    return (
        [(n.at, n.at + n.length, n.pitch) for n in notes if n.part == "RH"],
        [(hi.at, hi.at + hi.length, hi.pitch) for _, hi in pairs],
        wave_track(notes, pairs),
    )


def wave_track(notes, pairs):
    # The low left-hand note leads each stroke. The bass sounds in its gaps.
    low = [pair[0] for pair in pairs]
    bass = [note for note in notes if note.part == "Bass"]
    boundaries = sorted({t for n in low + bass for t in (n.at, n.at + n.length)})
    out = []
    for start, end in zip(boundaries, boundaries[1:]):
        note = next((n for n in low + bass if n.at <= start < n.at + n.length), None)
        if note:
            if out and out[-1][1:] == (start, note.pitch):
                out[-1] = out[-1][0], end, note.pitch
            else:
                out.append((start, end, note.pitch))
    return out


def events(track, score, wave):
    def frame(beat):
        return round(beat * 60 * FRAME_RATE / score["BPM"])
    def span(duration, pitch):
        while duration:
            step = min(duration, 255)
            yield step, pitch
            duration -= step
    cursor = 0
    for start, end, pitch in track:
        a, b = frame(start), frame(end)
        yield from span(a - cursor, 0)
        yield from span(b - a, frequency(pitch, wave))
        cursor = b
    yield from span(frame(4 * len(score["BARS"])) - cursor, 0)
    yield 0, 0


def generate():
    score = load_score(Path(os.environ["WEB_SRC"]) / SOURCE)
    names = ("music_melody", "music_chords", "music_bass")
    header = "#ifndef AUDIO_DATA_H\n#define AUDIO_DATA_H\n#include <stdint.h>\n"
    code = '#include "audio_data.h"\n\n/* Frame duration, frequency low byte, frequency high byte. */\n'
    for i, (name, track) in enumerate(zip(names, tracks(score), strict=True)):
        header += f"extern const uint8_t {name}[];\n"
        code += f"const uint8_t {name}[] = {{\n"
        for duration, pitch in events(track, score, i == 2):
            code += f"    {duration}, 0x{pitch & 255:02x}, 0x{pitch >> 8:02x},\n"
        code += "};\n"
    out = ROOT / "src" / "gen"
    (out / "audio_data.h").write_text(header + "#endif\n", encoding="utf-8", newline="\n")
    (out / "audio_data.c").write_text(code, encoding="utf-8", newline="\n")
    print(f"Generated music: {len(score['BARS'])} bars at {score['BPM']} BPM, 3 channels")


if __name__ == "__main__":
    generate()
