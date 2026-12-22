"""Cook immutable campaign pages and compile recipes for the live-name pages."""
import argparse
import json
from pathlib import Path
import sys
import tempfile

from cook_campaign_dialogue_pages import (
    ELF, PLAYER_NAME, PLAYER_NAME_WITH_INITIAL, image_reader, recipe, render, sha,
)
from prepare_campaign_dialogue import extent

sys.path.append(str(Path(__file__).resolve().parents[2] / "storage" / "tools"))
from pack_data_afs import align, pack

FIRST = 0x804
LAST = 0x866
LABELS = (0xA7, 0xFD, 0xFE, 0xFF, 0x100, 0x101)
PATH = "UI/POSTDIAL.AFS"
LIVE = (0x805, 0x80D, 0x81B, 0x820, 0x855, 0x85E)
DEPARTURE = (*range(0x867, 0x86C), *range(0x91E, 0x935))


def emit(rows, live, package_bytes, output):
    lines = [f"enum {{ POST_BYTES = {package_bytes} }};",
             "static const post_dialogue_plan_t post_plan[] = {"]
    for row in rows:
        lines.append(f"    {{ {row['message']}, "
                     f"{{ {extent(row)}, {row['width']}, {row['height']}, "
                     f"{row['text_width']}, {row['text_height']} }} }},")
    lines.append("};")
    for message, groups in sorted(live.items()):
        body = ", ".join(str(token) for line in groups for token in (*line, 0))
        lines.append(f"static const uint16_t recipe_{message:x}[] = {{ {body} }};")
    lines.append("static const live_dialogue_plan_t live_plan[] = {")
    for message, groups in sorted(live.items()):
        width = [sum(12 if token & 0x2000 else 22 for token in line if token < PLAYER_NAME)
                 for line in groups]
        width.extend([0] * (3 - len(width)))
        markers = [(row, token) for row, group in enumerate(groups)
                   for token in group if token >= PLAYER_NAME]
        if len(markers) != 1 or len(groups) > 3:
            raise ValueError(f"unsupported live-name layout in {message:#x}")
        row, marker = markers[0]
        first = 2 if marker == PLAYER_NAME else 0
        lines.append(f"    {{ {message}, {len(groups)}, {row}, {first}, "
                     f"{{ {', '.join(map(str, width))} }}, recipe_{message:x}, "
                     f"sizeof(recipe_{message:x}) / sizeof(*recipe_{message:x}) }},")
    lines.append("};")
    output.write_text("\n".join(lines) + "\n")


def encode_recipe(rows):
    plan = []
    for row in rows:
        group = []
        for code, width in row:
            if code in (PLAYER_NAME, PLAYER_NAME_WITH_INITIAL):
                group.append(code)
            else:
                group.append(code | (0x2000 if width == 12 else 0))
        if not all(group):
            raise ValueError("zero is reserved as a row separator")
        plan.append(group)
    return plan


def cook(executable, output, departure=False):
    raw = executable.read_bytes()
    if sha(raw) != ELF:
        raise ValueError("unexpected campaign executable")
    read = image_reader(raw)
    destination = output / PATH
    destination.parent.mkdir(parents=True, exist_ok=True)
    live = {}
    with tempfile.TemporaryDirectory(prefix="dotr-postdial-") as work:
        rows = []
        messages = (*LABELS, *range(FIRST, LAST + 1), *(DEPARTURE if departure else ()))
        for message in messages:
            parts = recipe(read, message, keep_player_name=True)
            if any(code in (PLAYER_NAME, PLAYER_NAME_WITH_INITIAL) for line in parts for code, _ in line):
                live[message] = encode_recipe(parts)
                continue
            data, meta = render(read, parts)
            if len(data) > 32768 or not 1 <= meta["line_count"] <= 3:
                raise ValueError(f"page {message:#x} exceeds the native window")
            entry = Path(work) / str(message)
            entry.write_bytes(data)
            rows.append((entry, dict(message=message, sha256=sha(data), bytes=len(data), **meta)))
        if tuple(sorted(live)) != LIVE:
            raise ValueError("unexpected live-name pages")
        receipt = pack(destination, rows)
    receipt.update(schema="dotrdc-postname-dialogue-v1", path="/cd/" + PATH,
                   reader_path=PATH, executable_sha256=ELF, live_messages=list(live),
                   palette_source="/cd/UI/CAMDIAL.AFS member 0",
                   format="twiddled-pal4")
    for row in receipt["members"]:
        row["sector_bytes"] = align(row["bytes"])
    (output / "ranges.json").write_text(json.dumps(receipt, indent=2) + "\n")
    emit(receipt["members"], live, receipt["bytes"], output / "campaign_postname.inc")
    return receipt


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--departure", action="store_true")
    args = parser.parse_args()
    receipt = cook(args.executable, args.output, args.departure)
    print(receipt["sha256"], receipt["bytes"], len(receipt["members"]), len(receipt["live_messages"]))
