"""Build and run the portable core with 16-bit AVR int arithmetic."""
from pathlib import Path
import re
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]
BIN = Path.home() / ".platformio/packages/toolchain-atmelavr/bin"
OUT = ROOT / ".pio/tests"


def tool(name):
    exe = BIN / ("avr-" + name + ".exe")
    return str(exe) if exe.exists() else shutil.which("avr-" + name)


def test(planes):
    stem = f"core{planes}"
    elf, image = stem + ".elf", stem + ".hex"
    src = ROOT / "src"
    modules = [src / (s + ".c") for s in ("effects", "diagnostic", "frame", "player", "scan")]
    subprocess.run([tool("gcc"), "-mmcu=atmega32a", "-std=gnu11", "-Os", "-g",
                    "-Wall", "-Wextra", "-Werror", f"-DCUBE_PLANES={planes}", "-I", src,
                    ROOT / "tests/core.c", *modules, "-o", elf], check=True, cwd=OUT)
    # gdb's AVR simulator loads ELF .data at its SRAM address. Load HEX at
    # the flash address instead, so CRT startup copies the initializers.
    subprocess.run([tool("objcopy"), "-O", "ihex", elf, image], check=True, cwd=OUT)
    result = subprocess.run([tool("gdb"), "-batch", elf, "-ex", "target sim",
                             "-ex", "load " + image, "-ex", "break abort", "-ex", "break exit",
                             "-ex", "run", "-ex", "print fault_line", "-ex", "info registers r24 r25"],
                            cwd=OUT, capture_output=True, text=True, timeout=90, check=True)
    if not (re.search(r"Breakpoint 2, .*exit \(", result.stdout)
            and "$1 = 0\n" in result.stdout
            and all(re.search(reg + r"\s+0x0\s", result.stdout) for reg in ("r24", "r25"))):
        raise SystemExit(result.stdout + result.stderr)
    print(f"PASS: ATmega32A simulation, {planes} plane(s)")


if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True)
    for count in (1, 4):
        test(count)
