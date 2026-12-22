"""Locate the cooked ISO payload of mkdcdisc's two-track Audio/Data CDI."""
import os
import struct

SESSION_BYTES = 7
TRACK_HEADER_BYTES = 88
TRACK_RECORD_BYTES = 188
CDI_TRAILER_BYTES = 178
FOOTER_BYTES = 1 + 2 * (SESSION_BYTES + TRACK_HEADER_BYTES + TRACK_RECORD_BYTES) + CDI_TRAILER_BYTES
TRACK_MARKER = bytes.fromhex("000001000000ffffffff")
MODE2_BYTES = 2336
AUDIO_BYTES = 2352
XA_SUBHEADER_BYTES = 8


def audio_data_geometry(stream):
    """Read the recorded geometry of the project's mkdcdisc Audio/Data layout."""
    length = os.fstat(stream.fileno()).st_size
    if length < FOOTER_BYTES:
        raise ValueError("incomplete mkdcdisc CDI")
    stream.seek(-4, os.SEEK_END)
    footer_size, = struct.unpack("<I", stream.read(4))
    if footer_size != FOOTER_BYTES:
        raise ValueError("expected the two-track mkdcdisc CDI footer")
    footer_at = length - footer_size
    stream.seek(footer_at)
    footer = stream.read(footer_size)
    if footer[:1] != b"\x02" or footer[-8:-4] != struct.pack("<I", 0x80000006):
        raise ValueError("unsupported mkdcdisc CDI version or session count")

    position = 1
    physical = 0
    audio_sectors = 0
    for session, (mode, read_mode, control, stride) in enumerate(
        ((0, 2, 0, AUDIO_BYTES), (2, 1, 4, MODE2_BYTES))
    ):
        count, = struct.unpack_from("<H", footer, position + 1)
        if count != 1:
            raise ValueError("expected one track per CDI session")
        position += SESSION_BYTES
        header = footer[position:position + TRACK_HEADER_BYTES]
        if header[:20] != TRACK_MARKER * 2 or header[23:25] != b"\x02\x20":
            raise ValueError("invalid mkdcdisc track descriptor")
        position += TRACK_HEADER_BYTES
        record = footer[position:position + TRACK_RECORD_BYTES]
        position += TRACK_RECORD_BYTES
        indexes, pregap, sectors = struct.unpack_from("<HII", record)
        track_mode, _, recorded_session, track_number, first_lba, total = struct.unpack_from(
            "<6I", record, 16)
        recorded_read, recorded_control = struct.unpack_from("<II", record, 56)
        repeated_total, = struct.unpack_from("<I", record, 65)
        if (indexes != 2 or recorded_session != session or track_number != 0 or
                track_mode != mode or recorded_read != read_mode or recorded_control != control or
                not pregap or not sectors or total != pregap + sectors or repeated_total != total):
            raise ValueError("invalid mkdcdisc track mode or sector geometry")
        if session == 0:
            if first_lba or sectors < 302:
                raise ValueError("invalid mkdcdisc audio track start")
            audio_sectors = total
        elif first_lba <= audio_sectors:
            raise ValueError("invalid mkdcdisc data-session LBA")
        user_data = physical + pregap * stride
        physical += total * stride
        if physical > footer_at:
            raise ValueError("CDI track exceeds its recorded payload")
    if physical != footer_at or footer[position:position + SESSION_BYTES] != bytes(SESSION_BYTES):
        raise ValueError("CDI track lengths do not meet the footer")

    return user_data + XA_SUBHEADER_BYTES, MODE2_BYTES, first_lba, sectors
