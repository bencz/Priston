"""Layout, validation and safe replacement of a character record file (DataServer/userdata/<n>/<name>.dat).

The on-disk layout is the one of src/serialization/LegacyRecordData.cpp: a 16-byte header, the 476-byte character
(life, mana and stamina as ints since version 170), the 512-byte sGAME_SAVE_INFO, then throw items, counts and item
data.
"""

from datetime import datetime
import os
from pathlib import Path
import shutil
import struct
import tempfile


HEADER_SIZE = 1788
CHARACTER_START = 16
CHARACTER_SIZE = 476
SAVE_INFO_START = CHARACTER_START + CHARACTER_SIZE
SAVE_INFO_SIZE = 512
THROW_ITEM_SIZE = 64 * 12
ITEM_COUNT_OFFSET = SAVE_INFO_START + SAVE_INFO_SIZE + THROW_ITEM_SIZE + 4
DATA_SIZE_OFFSET = ITEM_COUNT_OFFSET + 8
RECORD_CODE = 0x48470081
FORM_OFFSET = CHARACTER_START + 380
CHECKSUM_OFFSET = SAVE_INFO_START + 24

# Character fields (offsets within the character).
LEVEL_OFFSET = 184
ATTRIBUTE_OFFSETS = (188, 192, 196, 200, 204)
LIFE_OFFSET = 292
EXPERIENCE_OFFSET = 328
NEXT_EXPERIENCE_OFFSET = 332
POINTER_OFFSET = 340
STATE_POINT_OFFSET = 348
CHANGE_JOB_OFFSET = 384
EXPERIENCE_HIGH_OFFSET = 400
# The native 64-bit smCHAR_INFO the checksum walks: the pointer slot is 8 bytes after 4 bytes of padding, and the
# structure ends with 4 more (sizeof(smCHAR_INFO) == 488, asserted in LegacyRecordData.cpp).
NATIVE_POINTER_PADDING = 4
NATIVE_TAIL_PADDING = 4

# sGAME_SAVE_INFO version (Head) and fields; record.cpp dwRecordVersion.
RECORD_VERSION = 170
SKILL_INFO_OFFSET = 28
SKILL_SLOT_COUNT = 20
SKILL_INFO_SIZE = SKILL_SLOT_COUNT * 4 + 4
LEVEL_QUEST_LOG_OFFSET = 160

# These offsets are the character fields the form code covers (LegacyRecordData.cpp).
FORM_FIELDS = (
    (96, 64), (184, 4), (188, 4), (192, 4), (196, 4), (200, 4),
    (204, 4), (184, 4), (208, 4), (212, 4), (216, 8), (224, 4),
    (228, 4), (232, 4), (236, 4), (240, 4), (244, 4), (248, 4),
    (252, 4), (256, 4), (260, 16), (276, 16), (292, 8), (300, 8),
    (308, 8), (328, 4), (332, 4), (336, 4), (348, 4), (400, 4),
)


def read_i32(data, offset):
    return struct.unpack_from("<i", data, offset)[0]


def read_u32(data, offset):
    return struct.unpack_from("<I", data, offset)[0]


def write_i32(data, offset, value):
    struct.pack_into("<i", data, offset, value)


def write_u32(data, offset, value):
    struct.pack_into("<I", data, offset, value)


def character_file_stem(path):
    # Some historical Linux backups used literal Windows separators in names.
    return Path(path.name.replace("\\", "/").split("/")[-1]).stem


def form_code(data):
    code = 0
    index = 10
    for offset, size in FORM_FIELDS:
        for byte in data[CHARACTER_START + offset:CHARACTER_START + offset + size]:
            signed = byte if byte < 128 else byte - 256
            code = (code + signed * ((index & 0x1FFF) + 1)) & 0xFFFFFFFF
            index += 1
    return code


def character_checksum(data):
    character = data[CHARACTER_START:CHARACTER_START + CHARACTER_SIZE]
    # The original checksum traverses the native 64-bit smCHAR_INFO. Its
    # transient pointer and trailing alignment bytes are zero after decode.
    native = (character[:POINTER_OFFSET] + bytes(NATIVE_POINTER_PADDING + 8) + character[POINTER_OFFSET + 4:] +
              bytes(NATIVE_TAIL_PADDING))
    key = sum(native) & 0xFFFFFFFF
    return sum((key + index) * byte for index, byte in enumerate(native)) & 0xFFFFFFFF


def save_version(data):
    return read_u32(data, SAVE_INFO_START)


def read_record(path, version=RECORD_VERSION, character_codes=True):
    """Reads and validates a record; version None accepts any sGAME_SAVE_INFO version. character_codes False
    skips the form code and checksum, which only a change of the character itself needs."""
    data = bytearray(path.read_bytes())
    if len(data) < HEADER_SIZE or read_u32(data, 4) != RECORD_CODE:
        raise ValueError(f"{path}: invalid character record header")
    name = data[CHARACTER_START:CHARACTER_START + 32].split(b"\0", 1)[0]
    if not name or not name.isascii() or name.decode("ascii").lower() != character_file_stem(path).lower():
        raise ValueError(f"{path}: character name does not match the filename")
    item_count = read_i32(data, ITEM_COUNT_OFFSET)
    data_size = read_i32(data, DATA_SIZE_OFFSET)
    if not 0 <= item_count <= 200 or data_size < 0 or read_i32(data, 0) != HEADER_SIZE + data_size or len(data) < HEADER_SIZE + data_size:
        raise ValueError(f"{path}: invalid record size or item count")
    if character_codes and read_u32(data, FORM_OFFSET) != form_code(data):
        raise ValueError(f"{path}: invalid character form code")
    if character_codes and read_u32(data, CHECKSUM_OFFSET) != character_checksum(data):
        raise ValueError(f"{path}: invalid character checksum")
    if version is not None and save_version(data) != version:
        raise ValueError(f"{path}: record version {save_version(data)}, expected {version}")
    return data


def replace_record(path, data):
    """Writes data over path through a temporary file, keeping the old file as <name>.bak-<time>."""
    stamp = datetime.now().strftime("%Y%m%d-%H%M%S")
    backup = path.with_name(path.name + f".bak-{stamp}")
    if backup.exists():
        raise FileExistsError(backup)
    shutil.copy2(path, backup)
    descriptor, temporary = tempfile.mkstemp(prefix=path.name + ".", dir=path.parent)
    try:
        with os.fdopen(descriptor, "wb") as output:
            output.write(data)
            output.flush()
            os.fsync(output.fileno())
        os.chmod(temporary, path.stat().st_mode)
        os.replace(temporary, path)
        if hasattr(os, "O_DIRECTORY"):
            directory = os.open(path.parent, os.O_DIRECTORY)
            try:
                os.fsync(directory)
            finally:
                os.close(directory)
    finally:
        if os.path.exists(temporary):
            os.unlink(temporary)
    if path.read_bytes() != data:
        raise ValueError(f"{path}: written record differs from verified data")
    return backup
