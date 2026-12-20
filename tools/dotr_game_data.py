#!/usr/bin/env python3
"""Read known Duelists of the Roses gameplay tables from SLUS_205.15."""

from __future__ import annotations

import argparse
import json
import mmap
import struct
from pathlib import Path


# The open-source DOTR Modding Tool documents absolute offsets in the NTSC-U
# ISO. The extracted SLUS begins at ISO offset 0xC9800, verified by decoding the
# card constants and deck tables in the local executable.
ISO_ELF_OFFSET = 0xC9800
SOURCE_URL = "https://github.com/Blayr/DOTR-Modding-Tool"

CARD_COUNT = 854
CARD_SIZE = 20
DECK_COUNT = 51
DECK_CARD_COUNT = 41

TABLES = {
    "fusion_list": (0x26E930 - ISO_ELF_OFFSET, 26540 * 4),
    "monster_equip_compatibility": (0x26D680 - ISO_ELF_OFFSET, 687 * 7),
    "enemy_ai": (0x28AFB0 - ISO_ELF_OFFSET, 32 * 4),
    "card_constants": (0x28F180 - ISO_ELF_OFFSET, CARD_COUNT * CARD_SIZE),
    "card_leader_abilities": (0x293438 - ISO_ELF_OFFSET, 683 * 20 * 2),
    "deck_leader_rank_thresholds": (0x2A0952 - ISO_ELF_OFFSET, 24),
    "treasure_cards": (0x2A09D0 - ISO_ELF_OFFSET, 22 * 4),
    "decks": (0x2A0A70 - ISO_ELF_OFFSET, DECK_COUNT * DECK_CARD_COUNT * 2),
}


def read_cards(data: mmap.mmap) -> list[dict]:
    offset, length = TABLES["card_constants"]
    if offset + length > len(data):
        raise ValueError("card constants table extends beyond the executable")

    cards = []
    for index in range(CARD_COUNT):
        record_offset = offset + index * CARD_SIZE
        record = data[record_offset : record_offset + CARD_SIZE]
        attack_raw = struct.unpack_from("<H", record, 8)[0]
        defense_raw = struct.unpack_from("<H", record, 10)[0]
        cards.append(
            {
                "index": index,
                "elf_offset": record_offset,
                "kind": record[0],
                "kind_offset": record[1],
                "level": record[2] >> 4,
                "attribute": record[2] & 0x0F,
                "deck_cost": record[3],
                "effect_id": struct.unpack_from("<H", record, 4)[0],
                "xax_id": struct.unpack_from("<H", record, 6)[0],
                "attack": attack_raw & 0x1FFF,
                "attack_flags": attack_raw >> 13,
                "defense": defense_raw & 0x1FFF,
                "defense_flags": defense_raw >> 13,
                "password_bytes": record[12:20].hex(),
            }
        )
    return cards


def read_decks(data: mmap.mmap) -> list[dict]:
    offset, length = TABLES["decks"]
    if offset + length > len(data):
        raise ValueError("deck table extends beyond the executable")

    decks = []
    for deck_index in range(DECK_COUNT):
        deck_offset = offset + deck_index * DECK_CARD_COUNT * 2
        raw_values = struct.unpack_from(f"<{DECK_CARD_COUNT}H", data, deck_offset)
        entries = [
            {
                "card_id": value & 0x03FF,
                "flags": value >> 10,
                "raw": value,
            }
            for value in raw_values
        ]
        decks.append(
            {
                "index": deck_index,
                "elf_offset": deck_offset,
                "entries": entries,
            }
        )
    return decks


def print_tables() -> None:
    print(f"ISO-to-ELF base: 0x{ISO_ELF_OFFSET:X}")
    print(f"research source: {SOURCE_URL}")
    for name, (offset, length) in TABLES.items():
        print(f"{name:32} offset=0x{offset:X} length=0x{length:X}")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument(
        "command", choices=("tables", "cards", "decks"), help="data to display"
    )
    parser.add_argument("--limit", type=int, default=12)
    parser.add_argument("--json", action="store_true")
    args = parser.parse_args()

    if args.command == "tables":
        print_tables()
        return

    with args.executable.open("rb") as stream:
        with mmap.mmap(stream.fileno(), 0, access=mmap.ACCESS_READ) as data:
            records = read_cards(data) if args.command == "cards" else read_decks(data)

    if args.json:
        print(json.dumps(records, indent=2))
        return

    if args.command == "cards":
        for card in records[: args.limit]:
            print(
                f"card {card['index']:03}: level={card['level']} "
                f"attribute={card['attribute']} kind={card['kind']} "
                f"cost={card['deck_cost']} effect={card['effect_id']} "
                f"ATK={card['attack']} DEF={card['defense']}"
            )
    else:
        for deck in records[: args.limit]:
            ids = " ".join(str(entry["card_id"]) for entry in deck["entries"])
            leader_flags = deck["entries"][0]["flags"]
            print(f"deck {deck['index']:02}: first_flags={leader_flags} cards={ids}")


if __name__ == "__main__":
    main()
