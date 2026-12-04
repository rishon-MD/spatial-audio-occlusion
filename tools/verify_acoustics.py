#!/usr/bin/env python3
"""
Reference verification for Sabine RT60 and acoustic material curves.
Made by Rishon — free to use with credit.
"""

import math
import sys


def sabine_rt60(radius_m: float, avg_absorption: float, enclosure: float) -> float:
    volume = (4.0 / 3.0) * math.pi * (radius_m ** 3)
    area = 4.0 * math.pi * (radius_m ** 2)
    rt60 = (0.161 * volume) / max(0.1, area * avg_absorption)
    return max(0.08, min(4.5, rt60 * enclosure))


def main() -> int:
    small_wood_room = sabine_rt60(3.0, 0.18, 1.0)
    concrete_hall = sabine_rt60(12.0, 0.04, 1.0)
    outdoor = sabine_rt60(25.0, 0.90, 0.1)

    assert small_wood_room < concrete_hall, "Concrete hall must ring longer than small wood room"
    assert outdoor < 0.6, f"Outdoor tail too long: {outdoor}"

    print(f"Small wood room RT60 : {small_wood_room:.2f} s")
    print(f"Concrete hall RT60   : {concrete_hall:.2f} s")
    print(f"Outdoor sparse RT60  : {outdoor:.2f} s")
    print("All acoustic reference checks passed.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
