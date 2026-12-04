"""Record and verify the ending PCM from a button-driven release ROM."""
from fractions import Fraction
import os
from pathlib import Path
import re
import subprocess
import wave

import numpy as np

from build_rom import ROOT, ROM
from emulator import emulator, read
from gen_song import CLOCK, OUT, SOURCE
from play_through import CREDITS, ENDING, FIELD, INTRO, RECAP, SCENE, SEED, SHIP, TITLE, Game, plan
from test_audio import Writes, sample

NR52 = 0xff26
WAVE = bytes.fromhex("89 bd ee fe ee dc b9 87 65 43 32 21 12 23 45 67")
OUT_WAV = ROOT / "evidence" / "audio" / "ending-song.wav"
SHOTS = ROOT / "evidence" / "shots"
ANALYSIS_RATE = 8192
FRAME_CLOCKS = 70224
SHOTS_AT = {60: ("ending", SCENE, ENDING), 260: ("recap", RECAP, None),
            460: ("ship", SCENE, SHIP), 675: ("credits", SCENE, CREDITS)}
BUTTONS_AT = {0: "a", 180: "start", 380: "start", 580: "start",
              620: "a", 645: "a"}


def downsample(path, rate):
    raw = subprocess.check_output([
        "ffmpeg", "-nostdin", "-v", "error", "-i", str(path),
        "-ac", "1", "-ar", str(rate), "-f", "f32le", "pipe:1",
    ])
    return np.frombuffer(raw, dtype="<f4")


def band(samples):
    bins = np.fft.rfftfreq(len(samples), 1 / ANALYSIS_RATE)
    spectrum = np.fft.rfft(samples)
    spectrum[(bins < 300) | (bins > 3000)] = 0
    return np.fft.irfft(spectrum, len(samples))


def compare_reference(source, timer_ticks, periods):
    reference = band(downsample(source, ANALYSIS_RATE))
    actual = band(downsample(OUT_WAV, ANALYSIS_RATE))
    # Search around the first CH3 trigger using a clip after the opening fade.
    clip = slice(ANALYSIS_RATE, 8 * ANALYSIS_RATE)
    search = ANALYSIS_RATE // 8
    start = clip.start - search
    length = clip.stop - clip.start
    area = actual[start:clip.stop + search]
    size = len(area) + length - 1
    xcorr = np.fft.irfft(
        np.fft.rfft(area, size) * np.fft.rfft(reference[clip][::-1], size), size
    )[length - 1:len(area)]
    index = int(np.argmax(np.abs(xcorr)))
    lag = index - search
    y0, y1, y2 = np.abs(xcorr[index - 1:index + 2])
    lag += 0.5 * (y0 - y2) / (y0 - 2 * y1 + y2)
    aligned = np.interp(np.arange(len(reference)) + lag, np.arange(len(actual)), actual)
    correlation = np.corrcoef(reference, aligned)[0, 1]
    print(f"Song correlation (300-3000 Hz): {correlation:.4f}; alignment {lag / ANALYSIS_RATE * 1000:.3f} ms")
    nominal = Fraction(CLOCK, 32 * timer_ticks)
    clocks = [nominal, *(Fraction(CLOCK, 32 * int(period)) for period in np.unique(periods))]
    peaks = switching_peaks(source, clocks)
    print(f"Switching prominence above source ({float(nominal):.3f} Hz and harmonics): "
          + ", ".join(f"{i}={db:.2f} dB" for i, db in enumerate(peaks[0], 1)))
    worst, clock, harmonic = max((db, clock, harmonic) for clock, group in zip(clocks, peaks, strict=True)
                                 for harmonic, db in enumerate(group, 1))
    print(f"Worst across nominal and all 16 block rates: {worst:.2f} dB "
          f"({float(clock):.3f} Hz × {harmonic})")
    assert correlation >= 0.80, correlation
    assert worst < 12, worst


def switching_peaks(source, clocks):
    rate = 48000
    length = rate * 4
    window = np.hanning(length)
    frequencies = np.fft.rfftfreq(length, 1 / rate)

    def average_power(path):
        pcm = downsample(path, rate)
        chunks = (pcm[i:i + length] for i in range(rate * 12, rate * 156, length))
        return np.mean([np.abs(np.fft.rfft(chunk * window)) ** 2 for chunk in chunks], axis=0)

    actual, reference = average_power(OUT_WAV), average_power(source)
    peaks = []
    for clock in clocks:
        group = []
        for harmonic in range(1, int((rate / 2 - 22) / clock) + 1):
            center = abs(frequencies - float(clock * harmonic))
            line = center <= 0.5
            neighborhood = (center >= 3) & (center <= 22)

            def prominence(power):
                return 10 * np.log10(max(power[line]) / max(np.median(power[neighborhood]), 1e-30))

            group.append(prominence(actual) - max(0, prominence(reference)))
        peaks.append(group)
    return peaks


def save_wav(audio, rate):
    OUT_WAV.parent.mkdir(parents=True, exist_ok=True)
    with wave.open(str(OUT_WAV), "wb") as file:
        file.setparams((2, 2, rate, 0, "NONE", "not compressed"))
        file.writeframes((audio.astype("<i2") * 256).tobytes())
    print(f"WROTE {OUT_WAV.relative_to(ROOT).as_posix()} ({len(audio) / rate:.2f} s, {rate} Hz, PCM stereo)")


def reach_ending(game, muted):
    if muted:
        game.press("up", rest=25)
        game.press("a", rest=25)
        assert not game.boy.memory[NR52] & 0x80
        game.press("down", rest=25)
        game.wait(TITLE)
        assert game.value("selected") == 0
    game.first_field()
    game.replay(plan(game.get(SEED, 4), 7), finish_ending=False)


def run_scenes(game, muted, song, block_periods):
    boy = game.boy
    audio, frames, photos, triggers, frame_starts = [], [], {}, [], []
    page_effect = False
    if not muted:
        def trigger(_):
            offset = len(triggers) * 16
            assert read(boy, 0xff30, 16) == song[offset:offset + 16], f"Wrong PCM block at byte {offset}"
            triggers.append(boy._cycles())

        boy.hook_register(0, game.syms["audio_song_trigger"], trigger, None)
    # PyBoy runs with a null window. The raw signed PCM is collected each frame.
    rate = boy.sound.sample_rate
    wanted = int(np.ceil(170 * CLOCK / FRAME_CLOCKS)) + 16
    for frame in range(wanted):
        if frame in BUTTONS_AT:
            boy.button_press(BUTTONS_AT[frame])
        if (button := BUTTONS_AT.get(frame - 2)):
            boy.button_release(button)
        render = any(at - 2 <= frame <= at for at in SHOTS_AT)
        if not muted:
            frame_starts.append(boy._cycles())
        boy.tick(1, render=render, sound=not muted)
        state = boy.memory[NR52]
        if muted:
            assert not state & 0x80, (frame, state)
        else:
            audio.append(np.array(boy.sound.raw_buffer[:boy.sound.raw_buffer_head], dtype=np.int8))
            frames.append(len(triggers))
            if frame >= 620 and state & 2:
                page_effect = True
            if frame >= 60:
                assert not state & 9, (frame, state)
        if frame in SHOTS_AT:
            name, screen, scene = SHOTS_AT[frame]
            game.expect(screen, scene)
            if scene == CREDITS:
                assert game.value("scene_page") == 2
            if not muted:
                assert frames[-1] > frames[-2], name
            photos[name] = boy.screen.image.copy()
    if muted:
        print(f"PASS sound off: NR52 powered off throughout ending and credits ({wanted} frames)")
        return photos

    blocks = len(block_periods)
    assert len(triggers) == blocks, (len(triggers), blocks)
    assert page_effect, "A on the credits did not play its CH2 effect"
    first = next(i for i, count in enumerate(frames) if count)
    last = frames.index(blocks)
    assert (len(frames) - last - 1) * FRAME_CLOCKS / CLOCK >= 5
    trim = round((triggers[0] - frame_starts[first]) * rate / (2 * CLOCK))
    samples = np.concatenate(audio[first:]).reshape(-1, 2)[trim:trim + 170 * rate]
    assert len(samples) == 170 * rate
    save_wav(samples, rate)
    # _cycles counts CPU cycles, while the wave channel is clocked in dots.
    intervals = np.diff(triggers)
    duration = (triggers[-1] - triggers[0] + 64 * block_periods[-1]) / (2 * CLOCK)
    jitter = np.max(abs(intervals - 64 * block_periods[:-1]))
    print(f"Song length: {duration:.3f} s; {len(triggers)} CH3 blocks, "
          f"max trigger timing error {jitter / 2:.0f} dots")
    assert jitter < min(block_periods), jitter
    assert abs(duration - 162) <= 1, duration
    last_sample = int(np.flatnonzero(np.any(samples, axis=1))[-1])
    audible_duration = (last_sample + 1) / rate
    assert abs(audible_duration - 162) <= 1, audible_duration
    assert len(samples) - last_sample - 1 >= 5 * rate
    print(f"PCM ends at {audible_duration:.3f} s; {len(samples) / rate - audible_duration:.3f} s of silence follows")
    for at in (180, 380, 580):
        offset = sum(len(part) for part in audio[first:at]) // 2 - trim
        window = samples[offset - rate // 10:offset + rate // 2]
        silent = np.max(np.abs(window.reshape(-1, 2)), axis=1) < 2
        silent_edges = np.flatnonzero(np.diff(np.r_[False, silent, False]))
        assert all(silent_edges[1::2] - silent_edges[::2] < rate * .020), at
    print("PASS ending -> recap -> ship -> credits: 0 gaps >=20 ms, 0 missed/replayed CH3 blocks; CH2 page effect")
    return photos


def check_title_and_field(game):
    boy = game.boy
    writes = Writes(boy)
    waves = []
    boy.hook_register(0, game.syms["audio_base_wave_ready"],
                      lambda _: waves.append(read(boy, 0xff30, len(WAVE))), None)
    game.press("start", rest=25)
    game.expect(TITLE)
    assert waves == [WAVE] and not boy.memory[0xff07] & 4, waves
    sample(writes, "title after credits")
    game.press("a", rest=20)
    game.advance_scene(INTRO, skip=True)
    game.wait(FIELD)
    assert waves == [WAVE, WAVE], waves
    sample(writes, "new field after credits")
    print("PASS title and new field: three score channels active and original CH3 wave restored")


def main():
    source = Path(os.environ["WEB_SRC"]) / SOURCE
    header = (OUT / "song.h").read_text(encoding="ascii")
    timer_ticks = int(re.search(r"SONG_TIMER_TICKS (\d+)", header)[1])
    min_ticks = int(re.search(r"SONG_MIN_TICKS (\d+)", header)[1])
    first_period = int(re.search(r"SONG_FIRST_PERIOD (\d+)", header)[1])
    song = (OUT / "song.bin").read_bytes()
    data = np.frombuffer(song, dtype=np.uint8)
    periods = np.r_[(256 - first_period) * 2, min_ticks + 4 * (data[:-16:16].astype(int) >> 4)]
    with emulator(ROM, sound=True) as boy:
        game = Game(boy)
        reach_ending(game, False)
        playing = run_scenes(game, False, song, periods)
        check_title_and_field(game)
    with emulator(ROM, sound=True) as boy:
        game = Game(boy)
        reach_ending(game, True)
        silent = run_scenes(game, True, song, periods)
    SHOTS.mkdir(parents=True, exist_ok=True)
    for name, image in playing.items():
        for suffix, shot in (("", image), ("-muted", silent[name])):
            shot.save(SHOTS / f"song-{name}{suffix}.png")
        assert image.tobytes() == silent[name].tobytes(), name
        print(f"PASS evidence/shots/song-{name}.png: exact pixels against muted scene")
    compare_reference(source, timer_ticks, periods)


if __name__ == "__main__":
    main()
