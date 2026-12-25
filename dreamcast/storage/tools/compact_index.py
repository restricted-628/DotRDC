"""Strip only host digest columns from fixed, generated resident tables."""
import re

# Restrict to the named tables. Neither wire recipes nor nested scene data
# may silently change layout if the cooker adds a new field.
NUMBER = r"(?:0x[\da-fA-F]+|\d+)u?"
ROW = re.compile(r"(\{\s*" + NUMBER + r"\s*,\s*" + NUMBER + r"\s*,\s*" +
                 NUMBER + r")\s*,\s*\{([^{}]+)\}\s*\}")


def emit(dest):
    public = dest / "afs-recipes"
    output = dest / "compact-index"
    output.mkdir(exist_ok=True)
    for src, names in (
        (dest / "board_vq.inc", ["board_images"]),
        (public / "practice_actor_plan.inc", ["dotr_actor_extents", "field_pages"]),
        (public / "battle_fields.inc", ["ranges"]),
        (public / "viewer_room.inc", ["ranges"]),
    ):
        if not src.exists():
            continue
        text = src.read_text()
        for name in names:
            kind = "dotr_actor_page_ref_t" if name == "field_pages" else "dotr_model_extent_t"
            decl = f"static const {kind} {name}[] = {{"
            if name == "field_pages" and decl not in text:
                continue
            before, tail = text.split(decl)
            body, after = tail.split("\n};", 1)
            if "#include <battle_palette.inc>" in body:
                body = body.replace("#include <battle_palette.inc>", (dest / "battle_palette.inc").read_text())
            identities = {}

            def compact(m):
                digest = bytes(int(v.strip(), 0) for v in m[2].strip().rstrip(",").split(","))
                key = tuple(int(v.strip().rstrip("u"), 0) for v in m[1][1:].split(","))
                if len(digest) != 32 or identities.setdefault(key, digest) != digest:
                    raise ValueError(f"{src}:{name}: ambiguous asset identity {key}")
                return m[1] + "}"

            packed, count = ROW.subn(compact, body)
            if not count or count != sum(bool(line.strip()) for line in body.splitlines()):
                raise ValueError(f"{src}:{name}: unexpected extent layout")
            decl = decl.replace("dotr_model_extent_t", "dotr_locator_t")
            text = before + decl + packed + "\n};" + after
        result = output / src.name
        result.write_text(text)
        yield result
