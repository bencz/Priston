"""Independent Python encoder for the documented experimental SMD2/SMB2 profile."""

import struct
from pathlib import Path


def text(value):
    encoded = value.encode("utf-8")
    if len(encoded) > 4096 or b"\0" in encoded:
        raise ValueError("Asset strings must be UTF-8 without NUL and at most 4096 bytes")
    return struct.pack("<I", len(encoded)) + encoded


def floats(values):
    return struct.pack(f"<{len(values)}f", *values)


def transform(value):
    return floats(value["translation"] + value["rotation"] + value["scale"])


def container(magic, chunks):
    offset = 32 + len(chunks) * 40
    directory = bytearray()
    payload = bytearray()
    for tag, count, stride, data in chunks:
        aligned = (offset + 7) & ~7
        payload.extend(b"\0" * (aligned - offset))
        directory.extend(struct.pack("<4sHHQQQII", tag, 1, 1, aligned, len(data), count, stride, 0))
        payload.extend(data)
        offset = aligned + len(data)
    return struct.pack("<8sHHIQII", magic, 2, 0, 32, offset, len(chunks), 40) + directory + payload


def material(value):
    result = bytearray(text(value["name"]))
    result.extend(floats(value["base_color"] + value["emissive"]))
    result.extend(floats([value["metallic"], value["roughness"], value.get("normal_scale", 1), value.get("occlusion_strength", 1), value.get("alpha_cutoff", 0.5)]))
    result.extend(struct.pack("<II", value.get("alpha_mode", 0), int(value.get("double_sided", False))))
    for path in value["textures"]:
        result.extend(text(path))
    return result


def mesh_bytes(mesh):
    info = struct.pack("<QQ", mesh["id"], mesh.get("skeleton_id", 0)) + text(mesh["name"])
    vertices = b"".join(floats(vertex) for vertex in mesh["vertices"])
    indices = struct.pack(f'<{len(mesh["indices"])}I', *mesh["indices"])
    primitives = b"".join(struct.pack("<III", *primitive) for primitive in mesh["primitives"])
    materials = b"".join(material(value) for value in mesh["materials"])
    chunks = [(b"INFO", 1, 0, info), (b"VERT", len(mesh["vertices"]), 48, vertices), (b"INDX", len(mesh["indices"]), 4, indices)]
    chunks.extend([(b"PRIM", len(mesh["primitives"]), 12, primitives), (b"MATL", len(mesh["materials"]), 0, materials)])
    if mesh.get("skin"):
        skin = b"".join(struct.pack("<4H4f", *joints, *weights) for joints, weights in mesh["skin"])
        chunks.append((b"SKIN", len(mesh["skin"]), 24, skin))
    return container(b"PTSMD2\r\n", chunks)


def skeleton_bytes(rig):
    info = struct.pack("<Q", rig["id"]) + text(rig["name"])
    joints = bytearray()
    for joint in rig["joints"]:
        joints.extend(text(joint["name"]))
        joints.extend(struct.pack("<i", joint["parent"]))
        joints.extend(transform(joint["rest"]))
        joints.extend(floats(joint["inverse_bind"]))
    clips = bytearray()
    for clip in rig["clips"]:
        clips.extend(text(clip["name"]))
        clips.extend(struct.pack("<fI", clip["sample_rate"], clip["frame_count"]))
        for sample in clip["samples"]:
            clips.extend(transform(sample))
    return container(b"PTSMB2\r\n", [(b"INFO", 1, 0, info), (b"JNTS", len(rig["joints"]), 0, joints), (b"CLIP", len(rig["clips"]), 0, clips)])


def write(path, data):
    destination = Path(path)
    destination.parent.mkdir(parents=True, exist_ok=True)
    temporary = destination.with_suffix(destination.suffix + ".tmp")
    temporary.write_bytes(data)
    temporary.replace(destination)
