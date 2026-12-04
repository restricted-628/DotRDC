"""Bind old module import names only to a corroborated resident C function."""
from pathlib import Path
import re


def bindings(root: Path):
    def read(path):
        return (root / path).read_text()

    symbols = {(name, int(addr, 16)) for name, addr in re.findall(
        r"^(\w+) = 0x([0-9a-fA-F]+);\s*// type:func\b",
        read("config/symbol_addrs.txt"), re.M)}
    # Do not expose the EE-only legacy prototype block, nor give a static
    # function an external definition. Inconclusive spellings stay pending.
    header = read("include/functions.h").split("#ifndef __GNUC_MINOR__", 1)[0]
    declared = set(re.findall(r"^\w[\w *]*?\b(\w+)\([^;{}]*\);", header, re.M))
    definition = re.compile(r"^(?!static\b|extern\b)\w[\w *]*?\b(\w+)\([^;{}]*\)\s*\{", re.M)
    defined = set()
    for path in (root / "src").rglob("*.c"):
        if path.parent != root / "src/mod":
            source = path.read_text()
            defined.update(definition.findall(source))
            # A resident TU can own an entry via a quoted sibling fragment.
            # Ignore unattached files, overlay fragments and include paths.
            for name in re.findall(r'^#include "([A-Za-z0-9_]+\.inc)"$', source, re.M):
                fragment = path.with_name(name)
                if fragment.is_file():
                    defined.update(definition.findall(fragment.read_text()))
    eligible = defined & declared
    table = {}
    for address, name in re.findall(r"^func_([0-9A-Fa-f]{8}) = ([A-Za-z_]\w*);",
                                    read("config/old_names.txt"), re.M):
        old = "func_" + address
        if (name, int(address, 16)) in symbols and name in eligible and old != name:
            if old in table and table[old] != name:
                raise ValueError(f"ambiguous resident import {old}")
            table[old] = name
    return table


def emit(root, destination):
    table = bindings(root)
    destination.write_text("/* Generated names, never absolute runtime addresses. */\n" +
                           "".join(f"#define {old} {name}\n" for old, name in sorted(table.items())))
    return len(table)
