"""Blender adapter. Run with Blender --background FILE --python blender_export.py -- --help; source files retain editable data."""

import argparse
import gzip
import hashlib
import json
import math
import re
from pathlib import Path
import sys

import bpy
import bmesh
from mathutils import Matrix, Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
import smd2


# Right-handed, +Y up; Blender (x, y, z) becomes (x, z, -y), in meters.
AXIS = Matrix.Rotation(-math.pi / 2, 4, "X")
AXIS_INVERSE = AXIS.inverted()


def flat_matrix(matrix):
    return [matrix[row][column] for column in range(4) for row in range(4)]


def trs(matrix):
    translation, rotation, scale = matrix.decompose()
    reconstructed = Matrix.LocRotScale(translation, rotation, scale)
    if max(abs(matrix[row][column] - reconstructed[row][column]) for row in range(4) for column in range(4)) > 0.0001:
        raise ValueError("Sheared transforms require baking before export")
    if min(scale) <= 0:
        raise ValueError("Negative/zero rig scale is unsupported in this profile")
    return {"translation": list(translation), "rotation": [rotation.x, rotation.y, rotation.z, rotation.w], "scale": list(scale)}


def export_material(material):
    if material is None or not material.use_nodes:
        raise ValueError("Every material needs a Principled BSDF node")
    outputs = [node for node in material.node_tree.nodes if node.type == "OUTPUT_MATERIAL" and node.is_active_output]
    if len(outputs) != 1 or not outputs[0].inputs["Surface"].is_linked:
        raise ValueError(f"Material {material.name}: missing active surface output")
    shader = outputs[0].inputs["Surface"].links[0].from_node
    if shader.type != "BSDF_PRINCIPLED":
        raise ValueError(f"Material {material.name}: bake unsupported shader {shader.type}")
    inputs = shader.inputs
    for feature in ["Subsurface Weight", "Transmission Weight", "Coat Weight", "Sheen Weight", "Anisotropic IOR Level"]:
        socket = inputs.get(feature)
        if socket and (socket.is_linked or abs(float(socket.default_value)) > 0.000001):
            raise ValueError(f"Material {material.name}: {feature} is outside the exported PBR subset")
    if outputs[0].inputs["Displacement"].is_linked or outputs[0].inputs["Volume"].is_linked:
        raise ValueError(f"Material {material.name}: displacement and volume require explicit baking")
    textures = ["", "", "", "", ""]
    supported_inputs = {"Base Color", "Metallic", "Roughness", "Alpha", "Emission Color", "Emission Strength", "Normal"}
    for socket in inputs:
        if socket.is_linked and socket.name not in supported_inputs:
            raise ValueError(f"Material {material.name}: linked {socket.name} is unsupported; bake it explicitly")
    for socket_name in ["Emission Color", "Emission Strength"]:
        if inputs[socket_name].is_linked:
            raise ValueError(f"Material {material.name}: this adapter currently requires a scalar/color {socket_name}")
    metallic = float(inputs["Metallic"].default_value)
    roughness = float(inputs["Roughness"].default_value)
    if inputs["Metallic"].is_linked or inputs["Roughness"].is_linked:
        if not inputs["Metallic"].is_linked or not inputs["Roughness"].is_linked:
            raise ValueError(f"Material {material.name}: pack metallic/roughness into the same linear RGB image")
        metal_link = inputs["Metallic"].links[0]
        rough_link = inputs["Roughness"].links[0]
        separate = metal_link.from_node
        if separate != rough_link.from_node or separate.type != "SEPARATE_COLOR" or separate.mode != "RGB":
            raise ValueError(f"Material {material.name}: metallic/roughness require one RGB Separate Color node")
        if metal_link.from_socket.name != "Blue" or rough_link.from_socket.name != "Green" or not separate.inputs[0].is_linked:
            raise ValueError(f"Material {material.name}: packed map requires G=roughness, B=metallic")
        packed_link = separate.inputs[0].links[0]
        packed = packed_link.from_node
        if packed.type != "TEX_IMAGE" or packed.image is None or packed_link.from_socket.name != "Color":
            raise ValueError(f"Material {material.name}: packed map requires a direct image")
        if packed.image.colorspace_settings.name != "Non-Color" or packed.inputs["Vector"].is_linked:
            raise ValueError(f"Material {material.name}: packed map must be linear data on the active UV")
        if packed.extension != "REPEAT" or packed.interpolation != "Linear":
            raise ValueError(f"Material {material.name}: packed map requires repeat wrapping and linear filtering")
        textures[2] = packed.image.get("asset_path", "")
        if not textures[2]:
            raise ValueError(f"Material {material.name}: packed image requires an explicit relative asset_path")
        metallic = 1.0
        roughness = 1.0
        if material.get("priston_occlusion_from_packed", False):
            textures[3] = textures[2]
    base = list(inputs["Base Color"].default_value)
    if inputs["Base Color"].is_linked:
        link = inputs["Base Color"].links[0]
        node = link.from_node
        if node.type != "TEX_IMAGE" or node.image is None or link.from_socket.name != "Color":
            raise ValueError("Base Color supports a direct image Color connection only")
        if node.inputs["Vector"].is_linked or node.extension != "REPEAT" or node.interpolation != "Linear":
            raise ValueError("Base color image must use the active UV, repeat wrapping and linear filtering")
        if node.image.colorspace_settings.name != "sRGB":
            raise ValueError("Base color texture must declare sRGB")
        textures[0] = node.image.get("asset_path", "")
        if not textures[0]:
            raise ValueError("Exported images require an explicit asset_path property relative to the output directory")
        base = [1, 1, 1, 1]
    alpha = float(inputs["Alpha"].default_value)
    alpha_mode = 2 if alpha < 1 else 0
    if inputs["Alpha"].is_linked:
        alpha_link = inputs["Alpha"].links[0]
        color_links = inputs["Base Color"].links
        if len(color_links) != 1 or alpha_link.from_node != color_links[0].from_node or alpha_link.from_socket.name != "Alpha":
            raise ValueError(f"Material {material.name}: alpha must come directly from the base-color image")
        if material.get("priston_alpha_mode") != "blend":
            raise ValueError(f"Material {material.name}: declare priston_alpha_mode='blend' for image alpha")
        alpha = 1.0
        alpha_mode = 2
    base[3] = alpha
    normal_scale = 1.0
    if inputs["Normal"].is_linked:
        normal_link = inputs["Normal"].links[0]
        normal_node = normal_link.from_node
        if normal_node.type != "NORMAL_MAP" or normal_node.space != "TANGENT" or normal_node.uv_map or normal_link.from_socket.name != "Normal":
            raise ValueError(f"Material {material.name}: normal requires a tangent-space Normal Map node using the active UV")
        if normal_node.inputs["Strength"].is_linked or not normal_node.inputs["Color"].is_linked:
            raise ValueError(f"Material {material.name}: normal requires a scalar strength and direct image")
        image_link = normal_node.inputs["Color"].links[0]
        image_node = image_link.from_node
        if image_node.type != "TEX_IMAGE" or image_node.image is None or image_link.from_socket.name != "Color":
            raise ValueError(f"Material {material.name}: normal supports a direct image Color connection only")
        if image_node.inputs["Vector"].is_linked or image_node.extension != "REPEAT" or image_node.interpolation != "Linear":
            raise ValueError(f"Material {material.name}: normal image must use the active UV, repeat wrapping and linear filtering")
        if image_node.image.colorspace_settings.name != "Non-Color":
            raise ValueError(f"Material {material.name}: normal texture must declare Non-Color")
        textures[1] = image_node.image.get("asset_path", "")
        if not textures[1]:
            raise ValueError(f"Material {material.name}: normal image requires an explicit relative asset_path")
        normal_scale = float(normal_node.inputs["Strength"].default_value)
    emission = list(inputs["Emission Color"].default_value)[:3]
    strength = float(inputs["Emission Strength"].default_value)
    return {
        "name": material.name, "base_color": base, "emissive": [value * strength for value in emission],
        "metallic": metallic, "roughness": roughness,
        "alpha_mode": alpha_mode, "double_sided": not material.use_backface_culling, "textures": textures,
        "normal_scale": normal_scale,
    }


def sorted_bones(rig):
    result = []

    def visit(bone):
        result.append(bone)
        for child in sorted(bone.children, key=lambda item: item.name):
            visit(child)

    for bone in sorted((bone for bone in rig.data.bones if bone.parent is None), key=lambda item: item.name):
        visit(bone)
    return result


def export_skeleton(rig, clip_ranges):
    bones = sorted_bones(rig)
    indices = {bone.name: index for index, bone in enumerate(bones)}
    joints = []
    world_rest = {}
    for bone in bones:
        world = AXIS @ rig.matrix_world @ bone.matrix_local @ AXIS_INVERSE
        world_rest[bone.name] = world
        local = world
        parent = -1
        if bone.parent is not None:
            parent = indices[bone.parent.name]
            local = world_rest[bone.parent.name].inverted() @ world
        joints.append({"name": bone.name, "parent": parent, "rest": trs(local), "inverse_bind": flat_matrix(world.inverted())})
    clips = []
    rates = {entry["name"]: entry.get("sample_rate") for entry in json.loads(bpy.context.scene.get("priston_clips", "[]"))}
    for name, frames in clip_ranges:
        samples = []
        for frame in frames:
            bpy.context.scene.frame_set(frame)
            worlds = {}
            for bone in bones:
                world = AXIS @ rig.matrix_world @ rig.pose.bones[bone.name].matrix @ AXIS_INVERSE
                worlds[bone.name] = world
                local = world
                if bone.parent is not None:
                    local = worlds[bone.parent.name].inverted() @ world
                samples.append(trs(local))
        sample_rate = rates.get(name) or bpy.context.scene.render.fps / bpy.context.scene.render.fps_base
        clips.append({"name": name, "sample_rate": sample_rate,
                      "frame_count": len(frames), "samples": samples})
    return {"id": int(rig["asset_id"], 16), "name": rig.name, "joints": joints, "clips": clips}, indices


def clip_ranges(scene):
    if "priston_clips" not in scene:
        return [("demo", list(range(scene.frame_start, scene.frame_end + 1)))]
    definitions = json.loads(scene["priston_clips"])
    result = []
    names = set()
    for definition in definitions:
        name = definition["name"]
        first = definition["start"]
        last = definition["end"]
        if not isinstance(name, str) or not name or name in names or type(first) is not int or type(last) is not int:
            raise ValueError("Animation clips require unique names and integer frame ranges")
        if first < scene.frame_start or last > scene.frame_end or last < first:
            raise ValueError(f"Clip {name} is outside the source timeline")
        sample_rate = definition.get("sample_rate")
        if sample_rate is not None and (not isinstance(sample_rate, (int, float)) or not math.isfinite(sample_rate) or sample_rate <= 0):
            raise ValueError(f"Clip {name} requires a finite positive sample rate")
        names.add(name)
        result.append((name, list(range(first, last + 1))))
    if not result:
        raise ValueError("Animation clip list cannot be empty")
    return result


def asset_path(value, default, suffix):
    path = value if value is not None else default
    # Existing experimental .blend files may retain the old output suffix.
    if isinstance(path, str) and path.endswith(suffix + "2"):
        path = path[:-1]
    if not isinstance(path, str) or not path.endswith(suffix) or any(character in path for character in "\\:\0"):
        raise ValueError(f"Asset output must be a normalized relative {suffix} path")
    if any(component in ("", ".", "..") for component in path.split("/")):
        raise ValueError("Asset output path contains traversal or empty components")
    return path


def vertex_skin(obj, vertex, bone_indices, rig):
    influences = []
    for group in vertex.groups:
        name = obj.vertex_groups[group.group].name
        if group.weight > 0.000001:
            if name not in bone_indices:
                raise ValueError(f"{obj.name}: vertex group {name} has no exported joint")
            if not rig.data.bones[name].use_deform:
                raise ValueError(f"{obj.name}: weighted joint {name} is not a deform bone")
            influences.append((bone_indices[name], group.weight))
    influences.sort(key=lambda item: (-item[1], item[0]))
    if not influences or len(influences) > 4:
        raise ValueError(f"{obj.name}: vertices require one to four nonzero influences; no silent truncation")
    total = sum(weight for _, weight in influences)
    joints = [joint for joint, _ in influences]
    weights = [weight / total for _, weight in influences]
    joints.extend([0] * (4 - len(joints)))
    weights.extend([0] * (4 - len(weights)))
    return joints, weights


def ordered_triangles(mesh):
    source_indices = mesh.attributes["priston_source_index"].data
    uv_data = mesh.uv_layers.active.data
    triangles = []
    for triangle in mesh.loop_triangles:
        loops = list(triangle.loops)
        corners = [(source_indices[mesh.loops[index].vertex_index].value, *uv_data[index].uv) for index in loops]
        first = min(range(3), key=lambda index: corners[index])
        loops = loops[first:] + loops[:first]
        corners = corners[first:] + corners[:first]
        triangles.append(((triangle.material_index, tuple(corners)), triangle.material_index, loops))
    return sorted(triangles, key=lambda triangle: triangle[0])


def export_collection(collection, rig, bone_indices):
    result = {"id": int(collection["asset_id"], 16), "skeleton_id": int(rig["asset_id"], 16) if rig else 0, "name": collection.name,
              "vertices": [], "indices": [], "primitives": [], "materials": [], "skin": [], "tangent_fallback_corners": 0}
    materials = {}
    vertex_lookup = {}
    reference_vertices = []
    by_material = {}
    for obj in sorted(collection.all_objects, key=lambda item: item.name):
        if obj.type != "MESH":
            continue
        for modifier in obj.modifiers:
            if modifier.type != "ARMATURE" or modifier.object != rig or modifier.use_deform_preserve_volume:
                raise ValueError(f"{obj.name}: apply non-armature modifiers and use linear skinning before export")
            if not modifier.use_vertex_groups or modifier.use_bone_envelopes or modifier.vertex_group or modifier.use_multi_modifier:
                raise ValueError(f"{obj.name}: envelopes, modifier masks and multi-modifier skinning require baking")
        if rig and (len(obj.modifiers) != 1 or obj.modifiers[0].type != "ARMATURE"):
            raise ValueError(f"{obj.name}: skinned collection requires one armature modifier per mesh")
        if not obj.data.uv_layers.active:
            raise ValueError(f"{obj.name}: a UV layer is required")
        # Triangulate an export copy. Preserve source vertex identity for the
        # independent Blender deformation reference, including n-gon inputs.
        mesh = obj.data.copy()
        topology = bmesh.new()
        topology.from_mesh(mesh)
        source_layer = topology.verts.layers.int.new("priston_source_index")
        for index, vertex in enumerate(topology.verts):
            vertex[source_layer] = index
        bmesh.ops.triangulate(topology, faces=list(topology.faces), quad_method="FIXED", ngon_method="EAR_CLIP")
        faces = sorted(topology.faces, key=lambda face: (face.material_index, tuple(sorted(vertex[source_layer] for vertex in face.verts))))
        face_rank = {face: index for index, face in enumerate(faces)}
        topology.faces.sort(key=lambda face: face_rank[face])
        topology.to_mesh(mesh)
        topology.free()
        mesh.update()
        mesh.calc_loop_triangles()
        mesh.calc_tangents(uvmap=mesh.uv_layers.active.name)
        world = AXIS @ obj.matrix_world
        if world.to_3x3().determinant() <= 0:
            raise ValueError(f"{obj.name}: apply mirrored transforms and fix winding before export")
        normal_matrix = world.to_3x3().inverted().transposed()
        for _, triangle_material, triangle_loops in ordered_triangles(mesh):
            material = mesh.materials[triangle_material]
            if material.name not in materials:
                materials[material.name] = len(result["materials"])
                result["materials"].append(export_material(material))
            material_index = materials[material.name]
            indices = by_material.setdefault(material_index, [])
            for loop_index in triangle_loops:
                loop = mesh.loops[loop_index]
                source_index = mesh.attributes["priston_source_index"].data[loop.vertex_index].value
                source_vertex = obj.data.vertices[source_index]
                position = world @ source_vertex.co
                normal = (normal_matrix @ loop.normal).normalized()
                tangent = world.to_3x3() @ loop.tangent
                tangent -= normal * tangent.dot(normal)
                if tangent.length_squared < 0.000000000001:
                    # A collapsed UV corner has no defined UV tangent. Retain
                    # geometry/UVs and record an explicit geometric fallback.
                    edges = [world.to_3x3() @ (mesh.vertices[mesh.loops[other].vertex_index].co - source_vertex.co) for other in triangle_loops]
                    projected = [edge - normal * edge.dot(normal) for edge in edges]
                    tangent = max(projected, key=lambda edge: edge.length_squared)
                    if tangent.length_squared < 0.000000000001:
                        axis = min((Vector((1, 0, 0)), Vector((0, 1, 0)), Vector((0, 0, 1))), key=lambda axis: abs(axis.dot(normal)))
                        tangent = axis - normal * axis.dot(normal)
                    result["tangent_fallback_corners"] += 1
                tangent.normalize()
                uv = mesh.uv_layers.active.data[loop_index].uv
                value = list(position) + list(normal) + list(tangent) + [loop.bitangent_sign] + list(uv)
                skin = vertex_skin(obj, source_vertex, bone_indices, rig) if rig else None
                key = (tuple(value), tuple(skin[0]) if skin else (), tuple(skin[1]) if skin else ())
                vertex_index = vertex_lookup.get(key)
                if vertex_index is None:
                    vertex_index = len(result["vertices"])
                    vertex_lookup[key] = vertex_index
                    result["vertices"].append(value)
                    reference_vertices.append((obj.name, source_index))
                    if skin:
                        result["skin"].append(skin)
                indices.append(vertex_index)
        mesh.free_tangents()
        bpy.data.meshes.remove(mesh)
    for material_index, indices in sorted(by_material.items()):
        result["primitives"].append([len(result["indices"]), len(indices), material_index])
        result["indices"].extend(indices)
    if not result["vertices"]:
        raise ValueError(f"Collection {collection.name} has no mesh vertices")
    return result, reference_vertices


def reference_samples(vertex_sources, frames):
    result = []
    for frame in frames:
        bpy.context.scene.frame_set(frame)
        depsgraph = bpy.context.evaluated_depsgraph_get()
        evaluated = {}
        positions = []
        try:
            for object_name, vertex_index in vertex_sources:
                if object_name not in evaluated:
                    obj = bpy.data.objects[object_name].evaluated_get(depsgraph)
                    evaluated[object_name] = (obj, obj.to_mesh())
                obj, mesh = evaluated[object_name]
                positions.append(list(AXIS @ obj.matrix_world @ mesh.vertices[vertex_index].co))
        finally:
            for obj, _ in evaluated.values():
                obj.to_mesh_clear()
        result.append({"frame": frame, "positions": positions})
    return result


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", required=True)
    arguments = parser.parse_args(sys.argv[sys.argv.index("--") + 1:])
    output = Path(arguments.output).resolve()
    output.mkdir(parents=True, exist_ok=True)
    scene = bpy.context.scene
    if abs(scene.unit_settings.scale_length - 1) > 0.000001:
        raise ValueError("Set scene unit scale to 1 meter and apply source scale before export")
    original_frame = scene.frame_current
    ranges = clip_ranges(scene)
    source_path = Path(bpy.data.filepath)
    manifest = {"profile": "smd2-experimental-2.0", "blender": bpy.app.version_string,
                "source_sha256": hashlib.sha256(source_path.read_bytes()).hexdigest(),
                "exporter_sha256": hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
                "encoder_sha256": hashlib.sha256(Path(smd2.__file__).read_bytes()).hexdigest(), "assets": []}
    exported_names = set()
    exported_ids = set()
    exported_rigs = {}
    rig_cache = {}
    exported_paths = set()
    try:
        for collection in sorted(bpy.data.collections, key=lambda item: item.name):
            if "asset_id" not in collection:
                continue
            scene.frame_set(scene.frame_start)
            rig = bpy.data.objects.get(collection.get("rig", ""))
            if collection.get("rig") and (rig is None or rig.type != "ARMATURE"):
                raise ValueError(f"{collection.name}: rig must name an existing armature")
            if rig and rig.data.pose_position != "POSE":
                raise ValueError(f"{rig.name}: enable pose evaluation before exporting animation")
            rig_data, bone_indices = (None, {})
            if rig:
                if rig.name not in rig_cache:
                    rig_cache[rig.name] = export_skeleton(rig, ranges)
                rig_data, bone_indices = rig_cache[rig.name]
            scene.frame_set(scene.frame_start)
            mesh, sources = export_collection(collection, rig, bone_indices)
            stem = re.sub(r"[^a-z0-9_-]+", "_", collection.name.lower()).strip("_")
            if not stem or stem in exported_names or mesh["id"] in exported_ids:
                raise ValueError("Exported collections require unique asset IDs and filename stems")
            exported_names.add(stem)
            exported_ids.add(mesh["id"])
            relative_mesh = asset_path(collection.get("asset_path"), f"{stem}.smd", ".smd")
            if relative_mesh in exported_paths:
                raise ValueError("Multiple assets target the same mesh path")
            exported_paths.add(relative_mesh)
            mesh_path = output / relative_mesh
            smd2.write(mesh_path, smd2.mesh_bytes(mesh))
            entry = {"mesh": relative_mesh, "vertices": len(mesh["vertices"]), "triangles": len(mesh["indices"]) // 3,
                     "sha256": hashlib.sha256(mesh_path.read_bytes()).hexdigest(), "tangent_fallback_corners": mesh["tangent_fallback_corners"]}
            if rig_data:
                relative_rig = asset_path(rig.get("asset_path"), f"{stem}.smb", ".smb")
                rig_path = output / relative_rig
                rig_bytes = smd2.skeleton_bytes(rig_data)
                existing = exported_rigs.get(rig_data["id"])
                if existing is not None and existing != (relative_rig, rig_bytes):
                    raise ValueError("A shared rig ID must use the same output path and identical data")
                if existing is None:
                    if relative_rig in exported_paths:
                        raise ValueError("Multiple assets target the same rig path")
                    smd2.write(rig_path, rig_bytes)
                    exported_rigs[rig_data["id"]] = (relative_rig, rig_bytes)
                    exported_paths.add(relative_rig)
                entry.update({"rig": relative_rig, "joints": len(rig_data["joints"]), "rig_sha256": hashlib.sha256(rig_bytes).hexdigest()})
                # Stream long libraries to bounded storage: retaining every
                # vertex of every reference pose as Python objects scales into
                # gigabytes for a full character motion library.
                reference_path = mesh_path.with_suffix(".reference.jsonl.gz")
                with gzip.open(reference_path, "wt", encoding="utf-8", compresslevel=1) as reference_file:
                    for clip_index, (name, frames) in enumerate(ranges):
                        samples = reference_samples(sources, [frames[0], frames[len(frames) // 2], frames[-1]])
                        reference = {"clip": clip_index, "name": name, "start_frame": frames[0],
                                     "sample_rate": rig_data["clips"][clip_index]["sample_rate"], "samples": samples}
                        json.dump(reference, reference_file, separators=(",", ":"))
                        reference_file.write("\n")
                entry["reference"] = reference_path.relative_to(output).as_posix()
            manifest["assets"].append(entry)
        (output / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    finally:
        scene.frame_set(original_frame)


if __name__ == "__main__":
    main()
