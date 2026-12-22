"""Generate the verified Compact range and binding table for New Game stones."""
import argparse
from hashlib import sha256
import json
from pathlib import Path

PLAN_HASH = "cc4b303b49a36fb71c81fffb2615cec8e08db1492ce0f36910b2f863f2ff4733"
ROLES = ("vertex", "polygon", "skin", "material", "skeleton")
MODELS = (400, 401, 402, 404, 405, 407, 408, 409)


def emit(plan_path, output):
    raw = plan_path.read_bytes()
    if sha256(raw).hexdigest() != PLAN_HASH:
        raise ValueError("unexpected opening stone source plan")
    plan = json.loads(raw)
    assets, ranges = [], {}
    for i, model in enumerate(plan["models"]):
        if (model["slot"], model["model"], model["kind"]) != (34 + i, MODELS[i], 7):
            raise ValueError("changed opening model selection")
        streams = [model["streams"][role] for role in ROLES]
        clips = model["motions"]
        if clips:
            if len(clips) != 1 or clips[0]["index"] != 0:
                raise ValueError("unexpected opening motion layout")
            streams.append(clips[0]["payload"])
        for row in streams:
            ranges.setdefault(row["ordinal"], row)
        assets.append((model, streams, clips))

    ids = {ordinal: i for i, ordinal in enumerate(ranges)}
    lines = [f"static const uint32_t package_bytes = {plan['archive']['bytes']}u;",
             "static const dotr_model_extent_t body_ranges[] = {"]
    for row in ranges.values():
        digest = ", ".join(f"0x{b:02x}" for b in bytes.fromhex(row["sha256"]))
        lines.append(f"    {{ {row['offset']}, {row['bytes']}, {row['sector_bytes']}, {{ {digest} }} }},")
    lines += ["};", "static const stone_body_plan_t body_plans[] = {"]
    for model, streams, clips in assets:
        shapes = ", ".join(str(ids[s["ordinal"]]) for s in streams)
        if not clips:
            shapes += ", UINT8_MAX"
        channels, frames = (clips[0]["channels"], clips[0]["frames"]) if clips else (0, 0)
        factor = float(model["translation_factor"]).hex()
        lines.append(f"    {{ {{ {shapes} }}, {model['node_count']}, {len(model['surfaces'])}, "
                     f"{channels}, {frames}, {len(model['draws'])}, {factor}f }},")
    lines += ["};", ""]
    output.write_text("\n".join(lines))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("plan", type=Path)
    parser.add_argument("output", type=Path)
    opts = parser.parse_args()
    emit(opts.plan, opts.output)
