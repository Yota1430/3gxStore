import math
import re
import struct
from collections import Counter

BASE = 0x07000100
PATHS = {
    "pin": rb"luma[/\\]pin|(?<![a-z0-9_])pin\.bin",
    "luma-config": rb"luma[/\\]config\.bin",
    "luma-ini": rb"luma[/\\]config\.ini",
    "boot": rb"boot\.firm|boot9strap|arm9loaderhax|luma[/\\]payloads",
    "nand": rb"nand:/|ctrnand|twln:/",
}
HIDDEN = {b"luma/pin.bin": "pin", b"luma/config.bin": "luma-config", b"/boot.firm": "boot", b"boot9strap": "boot", b"nand:/": "nand", b"nintendo 3ds": "wipe", b"Nintendo 3DS": "wipe"}
FOLDERS = (b"nintendo 3ds", b"3ds", b"luma", b"cias", b"cheats", b"gm9", b"dcim", b"boot9strap", b"files9", b"ciangel", b"private")
COMMANDS = {
    0x1234567D: "nand", 0x1234567E: "nand", 0x567890AB: "nand", 0x567890AC: "nand", 0x567890AE: "nand", 0x567890AF: "nand",
    0x08420040: "nand", 0x08430000: "nand", 0x04020082: "nand", 0x08020082: "nand", 0x08060000: "nand",
    0x000400C0: "nand", 0x000410C0: "nand", 0x00210080: "nand", 0x040100C0: "nand", 0x08410000: "wipe",
}
MIN_FOLDERS = 4
MIN_CODE = 4096
MAX_ENTROPY = 7.2
MAX_PATH = 256


class Image:
    def __init__(self, data):
        u32 = lambda at: struct.unpack_from("<I", data, at)[0]
        parts = []
        if len(data) >= 0x94 and data[:8] == b"3GX$0001":
            parts = [(u32(0x10), u32(0x0C))]
            if u32(0x18) == u32(0x10) + u32(0x0C):
                parts += [(u32(0x18), u32(0x14)), (u32(0x20), u32(0x1C))]
        elif len(data) >= 0x94 and data[:8] in (b"3GX$0002", b"3GX$0003"):
            parts = [(u32(0x58 + 4 * i), u32(0x64 + 4 * i)) for i in range(3)]
        if any(at + size > len(data) for at, size in parts):
            parts = []
        self.parts = parts
        self.bytes = b"".join(data[at:at + size] for at, size in parts)
        self.code = parts[0][1] & ~3 if parts else 0
        self.words = struct.unpack(f"<{len(self.bytes) // 4}I", self.bytes[:len(self.bytes) & ~3])

    def address(self, offset):
        start = BASE
        for at, size in self.parts:
            if at <= offset < at + size:
                return start + offset - at
            start += size
        return None

    def text(self, address):
        start = address - BASE
        return self.bytes[start:start + 4].split(b"\0")[0] if 0 <= start < len(self.bytes) else b""

    def loads(self, literal):
        found = []
        for i in range(max(0, literal - 1025), min(literal, self.code // 4)):
            if literal_of(self.words[i], i) == literal:
                found.append(i)
        return found

    def function(self, i):
        while i >= 0:
            word = self.words[i]
            if word & 0xFFFF4000 == 0xE92D4000 or word & 0xFFFFFFF0 == 0xE52DE000:
                return i
            i -= 1
        return None

    def is_used(self, start):
        pointer = BASE + start * 4
        for i, word in enumerate(self.words):
            if word == pointer or i < self.code // 4 and word >> 28 != 15 and word & 0x0E000000 == 0x0A000000 and target(word, i) == start:
                return True
        return False


def target(word, i):
    return i + 2 + (word & 0xFFFFFF) - ((word & 0x800000) << 1)


def literal_of(word, i):
    if word & 0x0F7F0000 != 0x051F0000 or word & 3:
        return None
    return i + 2 + ((word & 0xFFF) >> 2 if word & 0x800000 else -((word & 0xFFF) >> 2))


def only_reads(image, load, addresses):
    start = image.function(load)
    if start is None:
        return False
    regs = [None] * 16
    path = None
    for i in range(start, min(load + 24, image.code // 4)):
        word = image.words[i]
        rd = word >> 12 & 15
        rotate = word >> 7 & 30
        value = ((word & 0xFF) >> rotate | (word & 0xFF) << (32 - rotate)) & 0xFFFFFFFF
        if word >> 28 == 15:
            return False
        if word & 0x0F000000 == 0x0B000000:
            if i > load:
                if path is None:
                    if regs[0] and regs[0][0] == "address" and regs[0][1] in addresses:
                        return bool(regs[1]) and regs[1][0] == "address" and image.text(regs[1][1]) in (b"r", b"rb")
                    if not (regs[1] and regs[1][0] == "address" and regs[1][1] in addresses) or not regs[0] or regs[0][0] != "stack":
                        return False
                    path = regs[0]
                elif regs[0] == path:
                    return False
                elif regs[1] == path:
                    return regs[2] == ("value", 1)
            for r in (0, 1, 2, 3, 12, 14):
                regs[r] = None
        elif word & 0x0E000000 == 0x0A000000:
            if i > load:
                return False
        elif literal_of(word, i) is not None:
            at = literal_of(word, i)
            regs[rd] = ("address", image.words[at]) if word >> 28 == 14 and 0 <= at < len(image.words) else None
        elif word & 0x0FFF0000 == 0x03A00000:
            regs[rd] = ("value", value) if word >> 28 == 14 else None
        elif word & 0x0FFF0FF0 == 0x01A00000:
            regs[rd] = regs[word & 15] if word >> 28 == 14 else None
        elif word & 0x0FFF0000 == 0x028D0000:
            regs[rd] = ("stack", value) if word >> 28 == 14 else None
        elif word & 0x0C000000 == 0x04000000:
            if word & 0x00100000:
                regs[rd] = None
            if word & 0x01200000 != 0x01000000:
                regs[word >> 16 & 15] = None
        elif word & 0x0C000000 == 0:
            regs[rd] = None
            if word & 0x0F0000F0 == 0x90 or word & 0x0F0000F0 == 0x01000090:
                regs[word >> 16 & 15] = None
            if word & 0x0E0000F0 == 0xD0:
                regs[rd ^ 1] = None
        elif word & 0x0E100000 == 0x08100000:
            for r in range(16):
                if word >> r & 1:
                    regs[r] = None
        elif word & 0x0E000000 != 0x08000000 and word & 0x0C000000 == 0x0C000000:
            regs[rd] = None
    return False


def entropy(data):
    return -sum(n / len(data) * math.log2(n / len(data)) for n in Counter(data).values())


def path_at(view, start, end, image):
    last = start
    while last < len(view) and last < end + MAX_PATH and (last < end or view[last] != 0):
        if not 0x21 <= view[last] <= 0x7E:
            return None
        last += 1
    first = start
    while first > 0 and start - first < MAX_PATH and 0x21 <= view[first - 1] <= 0x7E:
        first -= 1
    if first == 0 or start - first == MAX_PATH or view[first - 1] == 0:
        return first
    if image is None or image.address(first) is None or image.address(start) is None:
        return None
    addresses = range(image.address(first), image.address(start) + 1)
    return first if any(word in addresses for word in image.words) else None


def is_harmless(image, first, start):
    if image.address(first) is None or image.address(start) is None:
        return False
    addresses = range(image.address(first), image.address(start) + 1)
    literals = [i for i, word in enumerate(image.words) if word in addresses]
    loads = [image.loads(i) for i in literals]
    return bool(loads) and all(loads) and all(only_reads(image, load, addresses) for group in loads for load in group)


def is_named(image, start):
    address = image.address(start)
    return address is not None and any(word == address and image.loads(i) for i, word in enumerate(image.words))


def deltas(data):
    a, b = int.from_bytes(data[1:], "little"), int.from_bytes(data[:-1], "little")
    size = max(0, len(data) - 1)
    low, high = int.from_bytes(b"\x7f" * size, "little"), int.from_bytes(b"\x80" * size, "little")
    minus = ((a | high) - (b & low)) ^ ((a ^ b ^ high) & high)
    return (a ^ b).to_bytes(size, "little"), minus.to_bytes(size, "little")


def risks(data):
    found = set()
    image = Image(data)

    if b"PINF\x01\x00" in data:
        found.add("pin")
    folders = set()
    for step, view in ((1, data), (2, data[0::2]), (2, data[1::2])):
        text = view.lower()
        for name, pattern in PATHS.items():
            for m in re.finditer(pattern, text):
                first = path_at(view, m.start(), m.end(), image if step == 1 else None)
                if first is not None and not (step == 1 and is_harmless(image, first, m.start())):
                    found.add(name)
                    break
        for m in re.finditer(rb"(?<=\0)(?:sdmc:|0:)?/(" + b"|".join(FOLDERS) + rb")/?\0", text):
            if step == 1 and m.group(1) not in folders and is_named(image, m.start()):
                folders.add(m.group(1))
    if len(folders) >= MIN_FOLDERS:
        found.add("wipe")

    whole = deltas(data)
    for text, name in HIDDEN.items():
        for part, key in zip(whole, deltas(text)):
            at = part.find(key)
            while at >= 0:
                if data[at] | 0x20 != text[0] | 0x20:
                    found.add(name)
                    break
                at = part.find(key, at + 1)

    for i, word in enumerate(image.words[:image.code // 4]):
        if word in COMMANDS and COMMANDS[word] not in found:
            for load in image.loads(i):
                start = image.function(load)
                if start is None or image.is_used(start):
                    found.add(COMMANDS[word])
                    break

    if image.code >= MIN_CODE and entropy(image.bytes[:image.code]) > MAX_ENTROPY:
        found.add("hidden")
    return sorted(found)
