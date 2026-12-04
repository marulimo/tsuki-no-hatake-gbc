"""Compare every Web replay step with the C rules executing on the emulated CPU."""
import json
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

    def write_run(self, offset, value, size=1):
        at = self.address["test_run"] + offset
        self.boy.memory[at:at + size] = list(value.to_bytes(size, "little"))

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


def numeric_bounds(mailbox):
    max_u32 = 2 ** 32 - 1
    limit = int.from_bytes(mailbox.get_bytes("test_reroll_max", 4), "little")
    # After n rerolls the spent balance is n*(n+2) and the next
    # price is 2*n+3. Even a bank that can pay more stops at this limit.
    assert limit == (max_u32 - 3) // 2
    assert 2 * limit + 3 == max_u32 < 2 * (limit + 1) + 3
    mailbox.start({"seed": 1, "hard": 0, "first": 0})
    mailbox.write_run(179, limit * (limit + 2) + max_u32, 8)
    mailbox.write_run(207, limit - 1, 4)
    mailbox.write_run(212, 1)  # Shop, with unshown stock.
    mailbox.step(40)
    assert mailbox.snapshot()[:2] == [1, max_u32]
    mailbox.step(40)
    assert mailbox.snapshot()[:2] == [0, max_u32]
    print(f"PASS reroll upper bound: {limit} per shop; final quote {max_u32}; further reroll refused")

    mailbox.start({"seed": 1, "hard": 1, "first": 1})
    mailbox.write_run(175, max_u32 - 1, 4)
    for op in (5, 5, 10):
        mailbox.step(op)
    assert int.from_bytes(mailbox.get_bytes("test_run", 179)[175:], "little") == max_u32
    print(f"PASS out-of-range total: saturated at {max_u32}")


def main():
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
        numeric_bounds(mailbox)
    print(f"PASS jar: {2 * len(balance_rows)} ROM comparisons at small and binary64 boundary balances")
    print(f"PASS rules: {count} runs; {matched}/{steps} operations matched; all initial states matched")


if __name__ == "__main__":
    try:
        main()
    except (AssertionError, subprocess.CalledProcessError) as error:
        print(f"FAIL {error}", file=sys.stderr)
        raise SystemExit(1) from error
