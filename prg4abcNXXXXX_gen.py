#!/usr/bin/env python3
import argparse
import random
import string
import struct
import sys

VARIANT = "2-5-17-2"


def print_version() -> None:
    print("FIO: Unknown")
    print("Group: Unknown")
    print(f"Variant: {VARIANT}")


def random_local() -> str:
    # Только символы, которые точно проходят валидацию в C-программе.
    chars = string.ascii_lowercase + string.digits + "_+-"
    length = random.randint(1, 16)
    return "".join(random.choice(chars) for _ in range(length))


def random_label() -> str:
    chars = string.ascii_lowercase + string.digits
    length = random.randint(1, 8)
    label = [random.choice(chars) for _ in range(length)]
    if length >= 3 and random.random() < 0.3:
        label[random.randint(1, length - 2)] = "-"
    return "".join(label)


def random_domain() -> str:
    parts = [random_label() for _ in range(random.randint(2, 3))]
    return ".".join(parts)


def random_email() -> str:
    return f"{random_local()}@{random_domain()}"


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("-v", action="store_true")
    parser.add_argument("-n", type=int)
    parser.add_argument("filename", nargs="?")
    args = parser.parse_args()

    if args.v:
        print_version()
        return 0

    if args.filename is None:
        print("error: filename is required", file=sys.stderr)
        return 1

    if args.n is None:
        count = random.randint(10, 1000)
    else:
        if args.n < 0 or args.n > 65535:
            print("error: -n must be in range 0..65535", file=sys.stderr)
            return 1
        count = args.n

    strings = [random_email() for _ in range(count)]
    indices = list(range(count))
    random.shuffle(indices)

    strings_area = bytearray()
    offsets = []
    for s in strings:
        offsets.append(4 + len(strings_area))
        strings_area.extend(s.encode("utf-8"))
        strings_area.append(0)

    offset = 4 + len(strings_area)

    with open(args.filename, "wb") as f:
        f.write(struct.pack("<I", offset))
        f.write(strings_area)
        for idx in indices:
            f.write(struct.pack("<H", idx))

    print(f"generated file: {args.filename}")
    print(f"strings count: {count}")
    print(f"offset: {offset}")
    for i, (value, off) in enumerate(zip(strings, offsets)):
        print(f"s{i}: off={off} value={value}")
    for i, idx in enumerate(indices):
        print(f"i{i}={idx}")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
