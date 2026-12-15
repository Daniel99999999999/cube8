"""Audit the non-looping Timer ISRs in the linked PlatformIO executables."""
from functools import lru_cache
from pathlib import Path
import re
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
BIN = Path.home() / ".platformio/packages/toolchain-atmelavr/bin/avr-objdump.exe"
OBJDUMP = str(BIN) if BIN.exists() else shutil.which("avr-objdump")
COST = {op: 1 for op in "in out eor ldi mov movw lsr and andi or ori add adc subi sbci inc dec".split()}
COST.update({op: 2 for op in "push pop sbi cbi lds sts ld ldd st std adiw sbiw".split()})
COST.update(lpm=3, reti=4)
ENTRY = 7  # hardware response and JMP, excluding sleep and other interrupts


def vector(assembly, number):
    body = assembly.split(f"<__vector_{number}>:\n", 1)[1].split("\n\n", 1)[0]
    rows = re.findall(r"^\s*([0-9a-f]+):\s+(\w+)(.*)$", body, re.M)
    return [(int(addr, 16), op, args.strip()) for addr, op, args in rows]


def longest(code):
    index = {addr: i for i, (addr, _, _) in enumerate(code)}

    @lru_cache(None)
    def walk(i):
        addr, op, args = code[i]
        if op == "reti":
            return COST[op]
        if op == "cpse":
            skip = 1 + (code[i + 2][0] - code[i + 1][0]) // 2
            return max(1 + walk(i + 1), skip + walk(i + 2))
        if op == "rjmp" or op.startswith("br"):
            dest = int(re.search(r"; 0x([0-9a-f]+)", args)[1], 16)
            assert dest > addr, "loop in ISR, review manually"
            taken = 2 + walk(index[dest])
            return taken if op == "rjmp" else max(taken, 1 + walk(i + 1))
        return COST[op] + walk(i + 1)

    return ENTRY + walk(0)


def edge(code, op, port):
    cycles = 0
    for _, instruction, args in code:
        cycles += COST[instruction]
        if instruction == op and int(args.split(",")[0], 16) == port:
            return cycles
    raise AssertionError("OE write missing")


def check(name):
    exe = ROOT / ".pio/build" / name / "firmware.elf"
    asm = subprocess.check_output([OBJDUMP, "-d", "--no-show-raw-insn", exe], text=True)
    classic = name.startswith("ATmega32")
    a, b, tick = (vector(asm, n) for n in ((7, 8, 4) if classic else (13, 14, 9)))
    pb = 0x18 if classic else 0x05
    offset = edge(a, "sbi", pb) - edge(b, "out", pb)
    assert offset == (17 if name.startswith("ATmega1284P") else 14), (name, offset)
    ca, cb, ct = map(longest, (a, b, tick))
    assert ca + ct + 4 < 256 + offset, (name, ca, ct)
    slots, period = (8, 8*7373) if name.endswith("-diag") else (32, 8*(4*256 + 15*423))
    load = (ca + cb) * slots / period + ct * 100 / 14745600
    print(f"{name}: A {ca}, B {cb}, tick {ct}, OE correction {offset} clocks, "
          f"timer ISR <= {100*load:.2f}% (no wake latency)")


if __name__ == "__main__":
    for profile in sys.argv[1:] or ["ATmega32A", "ATmega1284P", "ATmega644PA",
                                    "ATmega32", "ATmega32A-diag", "ATmega32A-uart"]:
        check(profile)
