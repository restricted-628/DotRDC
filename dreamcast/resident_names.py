"""Bind old module import names only to a corroborated resident C function."""
from pathlib import Path
import re

if __package__:
    from .core_sources import ps2_sources
else:
    from core_sources import ps2_sources


# Match the two retail inventories before substituting a native provider.
VECTOR_NAMES = {
    "sceVu0AddVector": "dotr_vec4_add",
    "sceVu0SubVector": "dotr_vec4_sub",
    "sceVu0MulVector": "dotr_vec4_mul",
    "sceVu0ScaleVector": "dotr_vec4_scale",
    "sceVu0TransMatrix": "dotr_mat4_translate_copy",
    "sceVu0ApplyMatrix": "dotr_mat4_apply",
    "sceVu0CopyVector": "dotr_vec4_copy",
    "sceVu0CopyMatrix": "dotr_mat4_copy",
    "sceVu0MulMatrix": "dotr_mat4_multiply",
}


def bindings(root: Path):
    def read(path):
        return (root / path).read_text()

    symbols = {(name, int(addr, 16)) for name, addr in re.findall(
        r"^(\w+) = 0x([0-9a-fA-F]+);\s*// type:func\b",
        read("config/symbol_addrs.txt"), re.M)}
    # Do not expose the EE-only legacy prototype block, nor give a static
    # function an external definition. Inconclusive spellings stay pending.
    header = read("include/functions.h").split("#ifndef __GNUC_MINOR__", 1)[0]
    header += "\n" + read("include/dreamcast/native_math.h")
    declared = set(re.findall(r"^\w[\w *]*?\b(\w+)\([^;{}]*\);", header, re.M))
    definition = re.compile(r"^(?!static\b|extern\b)\w[\w *]*?\b(\w+)\([^;{}]*\)\s*\{", re.M)
    defined = set()
    sources = {p.relative_to(root) for p in (root / "src").rglob("*.c")}
    for rel in sources - ps2_sources(sources):
        path = root / rel
        if path.parent != root / "src/mod":
            source = path.read_text()
            defined.update(definition.findall(source))
            # A resident TU can own an entry via a quoted sibling fragment.
            # Ignore unattached files, overlay fragments and include paths.
            for name in re.findall(r'^#include "([A-Za-z0-9_]+\.inc)"$', source, re.M):
                fragment = path.with_name(name)
                if fragment.is_file():
                    defined.update(definition.findall(fragment.read_text()))
    # These three overlay imports intentionally use the SH toolchain libc.
    # They used to be discovered accidentally through excluded EE newlib.
    eligible = (defined | {"abs", "memcpy", "memset"}) & declared
    table = {}
    for address, name in re.findall(r"^func_([0-9A-Fa-f]{8}) = ([A-Za-z_]\w*);",
                                    read("config/old_names.txt"), re.M):
        old = "func_" + address
        if (name, int(address, 16)) not in symbols:
            continue
        name = "dotr_depth_float" if name == "_f_ulltof" else VECTOR_NAMES.get(name, name)
        if name in eligible and old != name:
            if old in table and table[old] != name:
                raise ValueError(f"ambiguous resident import {old}")
            table[old] = name
    missing = set(VECTOR_NAMES.values()) - set(table.values())
    if missing:
        raise ValueError(f"unverified native vector bindings: {sorted(missing)}")
    return table


def emit(root, destination):
    table = bindings(root)
    destination.write_text("/* Generated names, never absolute runtime addresses. */\n" +
                           "".join(f"#define {old} {name}\n" for old, name in sorted(table.items())))
    return len(table)
