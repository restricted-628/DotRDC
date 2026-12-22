"""Join audited ISO9660 extents to the SDK's fixed-slot overlay project."""
import sys


def verify_members(track, manifest, verified, project, sdk):
    tools = sdk / "utils" / "kos-overlay"
    if not (tools / "dco_pack.py").is_file():
        raise ValueError("expected the accepted SDK overlay tools")
    sys.path.insert(0, str(tools))
    try:
        from dco_pack import INT32_MAX, PROFILE_P1, PROFILE_VM, verify
    finally:
        sys.path.pop(0)

    if type(project["version"]) is not int or project["version"] != 1:
        raise ValueError("unsupported overlay project version")
    slots = {slot["name"]: slot for slot in project["slots"]}
    members = {member["name"]: member for member in project["members"]}
    if (len(slots) != len(project["slots"]) or len(members) != len(project["members"])
            or not slots or not members):
        raise ValueError("empty or duplicate overlay project entry")
    audited = {row["path"]: row for row in verified}
    chosen = {}
    for row in manifest["files"]:
        member = row.get("overlay_member")
        if row["path"].casefold().endswith(".dco") or member is not None:
            if not isinstance(member, str) or member in chosen:
                raise ValueError(f"expected a unique overlay member for {row['path']}")
            chosen[member] = row["path"]
    if chosen.keys() != members.keys():
        missing = sorted(members.keys() - chosen.keys())
        extra = sorted(chosen.keys() - members.keys())
        raise ValueError(f"overlay selection differs, missing={missing}, unexpected={extra}")

    checks = []
    for name, path in sorted(chosen.items()):
        member = members[name]
        ident = member["identity"]
        entry = audited[path]
        if (path.rsplit("/", 1)[-1] != member["package"] or not path.casefold().endswith(".dco")
                or entry["bytes"] > INT32_MAX or entry["bytes"] != ident["package_bytes"]
                or entry["sha256"] != ident["package_sha256"]):
            raise ValueError(f"staged overlay name/identity differs for {name} at {path}")
        slot = slots[member["slot"]]
        profile = {"p1": PROFILE_P1, "vm": PROFILE_VM}[slot["profile"]]
        if (ident["abi_profile"] != profile or ident["execution_base"] != slot["base"]
                or ident["slot_bytes"] != slot["bytes"]):
            raise ValueError(f"overlay slot/profile differs for {name} at {path}")
        # Use the accepted packer to verify one actual on-disc member at a
        # time, including its embedded ELF, admitted spans and entry offset.
        try:
            verify(b"".join(track.chunks(entry["lba"], entry["bytes"])), ident)
        except ValueError as error:
            raise ValueError(f"overlay package rejected at {path}: {error}") from error
        checks.append(dict(member=name, slot=member["slot"], path=path,
                           profile=profile, execution_base=slot["base"],
                           slot_bytes=slot["bytes"], entry_offset=ident["entry_offset"]))
    return checks
