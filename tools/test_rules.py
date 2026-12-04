"""Compare every Web replay step with the C rules executing on the emulated CPU."""
import json
import os
import struct
import subprocess
import sys

from build_rom import ROOT, build
from emulator import emulator, read, symbols, tick_until

CELL_MAX = 36
OFFER_MAX = 5
FIELD = struct.Struct("<5I7B")
RUN = struct.Struct("<2I2Q4I8B")
ITEM_COUNT = 26


def named_fields():
    out = ["accepted", "reroll_price"]
    out += [f"crop[{i}].{name}" for i in range(CELL_MAX) for name in ("kind", "need", "fill", "gold")]
    out += "score drawn day_pops day_taps chains side n tank day_best pump2 bee spared".split()
    out += "seed total bank interest pops taps ops rerolls day phase hard first ura help rain best".split()
    out += [f"item_level[{i}]" for i in range(ITEM_COUNT)]
    out += [f"offer[{i}].{name}" for i in range(OFFER_MAX) for name in ("id", "sold", "price", "can_buy")]
    return out + ["offer_count"]


class Mailbox:
    def __init__(self, boy, syms):
        self.boy = boy
        self.address = syms
        tick_until(boy, lambda: self.get("test_ready") == 1)

    def get(self, name):
        return self.boy.memory[self.address[name]]

    def set(self, name, value):
        self.boy.memory[self.address[name]] = value

    def get_bytes(self, name, size):
        return read(self.boy, self.address[name], size)

    def command(self, value):
        self.set("test_command", value)
        tick_until(self.boy, lambda: self.get("test_command") == 0)

    def balance(self, initial, level):
        address = self.address["test_balance"]
        self.boy.memory[address:address + 8] = list(initial.to_bytes(8, "little"))
        self.set("test_flags", level)
        self.command(3)
        return tuple(int.from_bytes(self.get_bytes(key, 8), "little") for key in ("test_rounded", "test_jar"))

    def start(self, case):
        seed = self.address["test_seed"]
        self.boy.memory[seed:seed + 4] = list(case["seed"].to_bytes(4, "little"))
        self.set("test_flags", case["hard"] | case["first"] << 1)
        self.command(1)

    def step(self, op):
        self.set("test_op", op)
        self.command(2)

    def snapshot(self):
        crops = CELL_MAX * 4
        field_end = crops + FIELD.size
        run_end = field_end + RUN.size
        up_end = run_end + ITEM_COUNT
        end = up_end + 2 * OFFER_MAX
        state = self.get_bytes("test_run", end + 1)
        count = state[end]
        out = [self.get("test_result"), int.from_bytes(self.get_bytes("test_reroll_price", 4), "little")]
        out.extend(state[:crops])
        out.extend(FIELD.unpack_from(state, crops))
        out.extend(RUN.unpack_from(state, field_end))
        out.extend(state[run_end:up_end])
        prices = struct.unpack("<5H", self.get_bytes("test_prices", 2 * OFFER_MAX))
        available = self.get_bytes("test_available", OFFER_MAX)
        for i in range(OFFER_MAX):
            at = up_end + 2 * i
            out.extend([state[at], state[at + 1], prices[i], available[i]] if i < count else [255, 0, 0, 0])
        out.append(count)
        return out


def main():
    if not os.environ.get("WEB_SRC"):
        raise SystemExit("Set WEB_SRC to the Web source directory")
    generated = ROOT / "build" / "rules-test" / "cases.jsonl"
    balance_file = generated.with_name("balances.json")
    generated.parent.mkdir(parents=True, exist_ok=True)
    subprocess.run(
        ["node", "tools/rules_cases.js", generated.relative_to(ROOT).as_posix(),
         balance_file.relative_to(ROOT).as_posix()],
        cwd=ROOT, check=True,
    )
    rom = build(rules_test=True)
    fields = named_fields()
    matched = steps = count = 0
    with emulator(rom) as boy, generated.open(encoding="utf-8") as source:
        mailbox = Mailbox(boy, symbols(rom))
        for line in source:
            case = json.loads(line)
            count += 1
            mailbox.start(case)
            for i, expected in enumerate(case["rows"]):
                if i:
                    mailbox.step(case["ops"][i - 1])
                    steps += 1
                actual = mailbox.snapshot()
                if actual != expected:
                    diff = [
                        f"{key}: ROM={a}, Web={b}"
                        for key, a, b in zip(fields, actual, expected, strict=True) if a != b
                    ]
                    op = case["ops"][i - 1] if i else "new"
                    raise AssertionError(
                        f"Case {case['name']} seed={case['seed']} step={i} op={op}: " + ", ".join(diff)
                    )
                matched += bool(i)
        balance_rows = json.loads(balance_file.read_text(encoding="utf-8"))
        for raw, expected, one, two in balance_rows:
            initial, rounded = int(raw), int(expected)
            for level, interest in enumerate((one, two), 1):
                actual = mailbox.balance(initial, level)
                if actual != (rounded, int(interest)):
                    raise AssertionError(
                        f"Balance {initial} level={level}: ROM={actual}, Web={(rounded, int(interest))}"
                    )
    print(f"PASS jar: {2 * len(balance_rows)} ROM comparisons at small and binary64 boundary balances")
    print(f"PASS rules: {count} runs; {matched}/{steps} operations matched; all initial states matched")


if __name__ == "__main__":
    try:
        main()
    except (AssertionError, subprocess.CalledProcessError) as error:
        print(f"FAIL {error}", file=sys.stderr)
        raise SystemExit(1) from error
