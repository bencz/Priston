#include "core/CpuFeatures.h"
#include "platform/Platform.h"
#include <stdio.h>
#include <math.h>
#include <float.h>
#include "core/AngleTables.h"
#include "app/config/NetType.h"
#include "app/config/GameConfig.h"
#include "assets/models/ModelMetadata.h"
#include "render/bridge/GameRenderDevice.h"
#include "compat/render/GameFilterEffect.h"
#include "game/world/StageObjects.h"
#include "render/scene/RenderMath.h"
#include "core/GameMath.h"
#include "render/scene/ProjectedGeometry.h"
#include "LegacyModelFixtures.h"
#include "assets/models/ModelIndex.h"
#include <smLib3d/Library.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>

class smCHAR;
smCHAR* CheckOtherPlayPosi(int, int, int) { return nullptr; }
DWORD GetSpeedSum(char*) { return 0; }

namespace
{
void Require(bool ok, const char* message) { if (!ok) throw std::runtime_error(message); }
template<class T> void Write(std::ofstream& file, const T& value)
{
    file.write(reinterpret_cast<const char*>(&value), sizeof(value));
}
void Fixture(const std::filesystem::path& path, bool stage, bool newer)
{
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    smDFILE_HEADER header{};
    if (stage)
    {
        std::strcpy(header.szHeader, newer ? "SMD Stage data Ver 0.73" : "SMD Stage data Ver 0.72");
        header.MatCounter = 1;
        Write(file, header);
        auto record = std::make_unique<smSTAGE3D_FILE32>();
        record->nVertex = 3;
        record->nFace = 1;
        record->nTexLink = 1;
        record->TexLink = 0x1000;
        record->StageMapRect = {-4096, -8192, 16384, 32768};
        Write(file, *record);
        smMATERIAL_GROUP_FILE32 group{};
        group.MaterialCount = 1;
        Write(file, group);
        smMATERIAL_FILE32 material{};
        Write(file, material);
        for (int i = 0; i < 3; ++i)
        {
            smSTAGE_VERTEX_FILE32 vertex{};
            vertex.x = i == 1 ? 256 : 0;
            vertex.z = i == 2 ? 256 : 0;
            vertex.sDef_Color[0] = 127;
            Write(file, vertex);
        }
        smSTAGE_FACE_FILE32 face{};
        face.Vertex[1] = 1;
        face.Vertex[2] = 2;
        face.lpTexLink = 0x1000;
        // Authored plane coefficients deliberately differ from a regenerated
        // geometric normal. Collision and ice-foot angles must retain them.
        face.VectNormal[0] = 123;
        face.VectNormal[1] = -32000;
        face.VectNormal[2] = -456;
        Write(file, face);
        smTEXLINK_FILE32 uv{};
        uv.u[1] = 1.0f;
        uv.v[2] = 1.0f;
        Write(file, uv);
    }
    else
    {
        if (newer) std::memcpy(header.szHeader, Priston::LegacyFormat::ModelSignature, 24);
        else std::strcpy(header.szHeader, "SMD Model data Ver 0.62");
        header.ObjCounter = 1;
        Write(file, header);
        smDFILE_OBJINFO info{};
        std::strcpy(info.szNodeName, "fixture");
        info.ObjFilePoint = sizeof(header) + sizeof(info);
        info.Length = sizeof(smOBJ3D_FILE32) + sizeof(smVERTEX_FILE32);
        Write(file, info);
        smOBJ3D_FILE32 object{};
        std::strcpy(object.NodeName, "fixture");
        smIdentityMatrix(object.Tm);
        smIdentityMatrix(object.TmInvert);
        smIdentityMatrix(object.mLocal);
        object.nVertex = 1;
        object.maxX = 257;
        object.maxY = 10421;
        object.maxZ = 2296;
        Write(file, object);
        smVERTEX_FILE32 vertex{};
        vertex.x = 256;
        Write(file, vertex);
    }
}
bool Load(const std::string &path, bool stage)
{
    smLib3d::LoadOptions options;
    options.role = stage ? smLib3d::ImportRole::Stage : smLib3d::ImportRole::Model;
    options.migration = smLib3d::MigrationPolicy::ReadOnly;
    options.migrateTextures = false;
    try { return smLib3d::Load(path, options).asset.kind == (stage ? smLib3d::AssetKind::Stage : smLib3d::AssetKind::Model); }
    catch (const smLib3d::Error &) { return false; }
}

void MaterialNames()
{
    auto import = [](const std::string &names, unsigned count = 1)
    {
        smDFILE_HEADER header{};
        std::strcpy(header.szHeader, "SMD Model data Ver 0.62");
        header.MatCounter = 1;
        smMATERIAL_GROUP_FILE32 group{};
        group.MaterialCount = 1;
        smMATERIAL_FILE32 material{};
        material.InUse = 1;
        material.TextureCounter = count;
        const std::uint32_t size = static_cast<std::uint32_t>(names.size());
        std::vector<std::uint8_t> bytes;
        auto append = [&](const void *data, std::size_t length)
        {
            const auto first = static_cast<const std::uint8_t *>(data);
            bytes.insert(bytes.end(), first, first + length);
        };
        append(&header, sizeof(header)); append(&group, sizeof(group));
        append(&material, sizeof(material)); append(&size, sizeof(size));
        append(names.data(), names.size());
        return smLib3d::ImportVersion1(bytes);
    };
    const std::string base = "char\\monster\\body.tga";
    const std::string opacity = "char\\monster\\mask.bmp";
    const auto ordinary = import(base + '\0' + opacity + '\0');
    for (const auto &blob : {base + std::string(7, '\0') + opacity + std::string(5, '\0'),
                             base + std::string(9, '\0') + base.substr(0, base.size() - 1)})
    {
        const auto asset = smLib3d::Decode(smLib3d::Encode(import(blob)));
        Require(asset.materials[0].textures.size() == 1 && asset.textures.size() == 1 &&
            asset.textures[0].path == ordinary.textures[0].path && asset.textures[0].alphaCoverage,
            "Padded material names lost the base texture or alpha coverage");
        Require(asset.textures[0].opacityPath == (blob.back() == 0 ? ordinary.textures[0].opacityPath : ordinary.textures[0].path),
            "Padded/truncated opacity filename was not recovered");
    }
    const auto noOpacity = import(base + std::string(9, '\0'));
    Require(noOpacity.textures[0].opacityPath.empty(), "NUL padding created an opacity path");
    const auto two = import(base + std::string(2, '\0') + opacity + std::string(2, '\0'), 2);
    Require(two.materials[0].textures.size() == 2 && two.textures[0].opacityPath.empty() &&
        two.textures[1].path == ordinary.textures[0].opacityPath && two.textures[1].opacityPath.empty(),
        "Empty opacity name consumed the next texture pair");
    // The original reader took the pairs in sequence and ignored the rest of the
    // block: the DA397/DA497 dragon armor bodies keep a stale "_01.tga" there.
    const std::string armor = "char\\tmABCD\\DA397_TGA1.tga";
    const auto dragon = import(armor + '\0' + armor + '\0' + "_01.tga" + '\0');
    Require(dragon.textures.size() == 1 && dragon.textures[0].path == import(armor + '\0' + armor + '\0').textures[0].path &&
        dragon.textures[0].opacityPath == dragon.textures[0].path, "Stale bytes after the last texture name rejected the model");
    Require(import(std::string()).textures.empty(), "An empty name block did not leave the material untextured");
    for (const auto &blob : {base, base + '\0' + "unrelated", std::string(64, 'x') + std::string(2, '\0')})
    {
        bool rejected = false;
        try { import(blob); } catch (const smLib3d::Error &) { rejected = true; }
        Require(rejected, "Malformed material names were silently repaired");
    }
    bool rejected = false;
    try { import(base + std::string(5, '\0') + opacity + '\0', 2); }
    catch (const smLib3d::Error &) { rejected = true; }
    Require(rejected, "Ambiguous multi-texture padding was accepted");
}

// Captured from the original smOBJ3D evaluator for the explicit fixtures below,
// before removing that runtime. Rows are Y-up affine matrices, in world units.
// These values are independent of the native decoder and survive its refactors.
struct PoseSample { int frame; double rows[12]; };
void RequirePose(const smLib3d::Matrix &matrix, const double (&rows)[12], const char *message)
{
    for (unsigned row = 0; row < 4; ++row)
        for (unsigned column = 0; column < 4; ++column)
            Require(std::abs(matrix(row, column) - (row == 3 ? (column == 3 ? 1.0 : 0.0) : rows[row * 4 + column])) < 1e-6, message);
}

void TalkEvaluation(const std::filesystem::path& path)
{
    smDFILE_HEADER header{};
    std::strcpy(header.szHeader, "SMD Model data Ver 0.62");
    header.ObjCounter = 3;
    smDFILE_OBJINFO entries[3]{};
    smOBJ3D_FILE32 objects[3]{};
    const char* names[] = {"Bip ranged", "Bip unmerged", "Head"};
    unsigned offset = sizeof(header) + sizeof(entries);
    for (unsigned i = 0; i < 3; ++i)
    {
        std::strcpy(entries[i].szNodeName, names[i]);
        std::strcpy(objects[i].NodeName, names[i]);
        smIdentityMatrix(objects[i].Tm);
        smIdentityMatrix(objects[i].TmInvert);
        smIdentityMatrix(objects[i].TmRotate);
        objects[i].Tm._43 = (i == 2 ? 17 : 7) * fONE;
        objects[i].TmInvert._43 = -objects[i].Tm._43;
        objects[i].TmPosCnt = i == 2 ? 0 : 2;
        entries[i].ObjFilePoint = offset;
        entries[i].Length = sizeof(objects[i]) + objects[i].TmPosCnt * sizeof(smTM_POS_FILE32);
        offset += entries[i].Length;
    }
    objects[0].TmFrameCnt = 1;
    objects[0].TmPosFrame[0] = {4800, 9600, 0, 2};
    {
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        Write(output, header);
        for (const auto& entry : entries) Write(output, entry);
        for (unsigned i = 0; i < 3; ++i)
        {
            Write(output, objects[i]);
            if (i < 2)
            {
                const smTM_POS_FILE32 keys[] = {{i == 0 ? 4800 : 0, 0, 0, 2}, {9600, 0, 0, 4}};
                for (const auto& key : keys) Write(output, key);
            }
        }
    }
    smLib3d::LoadOptions options;
    options.role = smLib3d::ImportRole::Talk;
    options.migration = smLib3d::MigrationPolicy::ReadOnly;
    auto native = smLib3d::Load(path, options).asset;
    Require(native.animations.size() == 2 && native.animations[0].name == "source" &&
        native.animations[1].name == "talk", "Talk and portrait timelines were conflated");
    native = smLib3d::Decode(smLib3d::Encode(native));
    smLib3d::Pose pose(std::make_shared<const smLib3d::Model>(native));
    const PoseSample expected[] = {
        {0, {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0}},
        {2400, {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0}},
        {4800, {1, 0, 0, 0, 0, 1, 0, 2, 0, 0, 1, 0}},
        {7200, {1, 0, 0, 0, 0, 1, 0, 3, 0, 0, 1, 0}},
        {9600, {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0}},
    };
    const double identity[] = {1,0,0,0, 0,1,0,0, 0,0,1,0};
    for (const auto &sample : expected)
    {
        pose.Evaluate(1, sample.frame / 4800.0, false);
        RequirePose(pose.World()[0], sample.rows, "Speech replacement differs at an active-range boundary");
        RequirePose(pose.World()[1], identity, "Unmerged speech node lost identity fallback");
        RequirePose(pose.World()[2], identity, "Static speech anchor lost identity fallback");
    }
    pose.Evaluate(0, 0.5, false);
    Require(pose.World()[0](1, 3) == 7 && pose.World()[2](1, 3) == 17,
        "Portrait evaluation lost its ordinary bind transform");
    const auto merged = smLib3d::MergeSkeletons({native, native});
    Require(merged.animations.size() == 2 && merged.animations[0].duration == 4 &&
        merged.animations[1].duration == 4 && merged.sourceMotionRanges[1].x == 2,
        "Speech's alternative evaluation doubled the merged animation timeline");
    smLib3d::Pose mergedPose(std::make_shared<const smLib3d::Model>(merged));
    mergedPose.Evaluate(1, 3.5, false);
    Require(mergedPose.World()[0](1, 3) == 3 && mergedPose.World()[2](1, 3) == 0,
        "Merged speech lost active channels or its identity fallback");
}
void CollapsedHierarchy(const std::filesystem::path& path)
{
    smDFILE_HEADER header{};
    std::strcpy(header.szHeader, "SMD Model data Ver 0.62");
    header.ObjCounter = 3;
    smDFILE_OBJINFO entries[3]{};
    smOBJ3D_FILE32 objects[3]{};
    const char* names[] = {"Bip collapsed", "Bip child", "Bip independent"};
    for (unsigned i = 0; i < 3; ++i)
    {
        std::strcpy(entries[i].szNodeName, names[i]);
        std::strcpy(objects[i].NodeName, names[i]);
        entries[i].Length = sizeof(objects[i]);
        entries[i].ObjFilePoint = sizeof(header) + sizeof(entries) + i * sizeof(objects[i]);
        if (i == 2) smIdentityMatrix(objects[i].Tm);
        else objects[i].Tm._44 = fONE;
        objects[i].Tm._41 = (i == 0 ? 10 : i == 1 ? 3 : 7) * fONE;
        smMatrixInvert(objects[i].TmInvert, objects[i].Tm);
    }
    std::strcpy(objects[1].NodeParent, names[0]);
    {
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        Write(output, header);
        for (const auto& entry : entries) Write(output, entry);
        for (const auto& object : objects) Write(output, object);
    }
    const std::string ase = R"(*3DSMAX_ASCIIEXPORT 200
*GEOMOBJECT { *NODE_NAME "Bip collapsed"
 *NODE_TM { *TM_ROW0 0 0 0 *TM_ROW1 0 0 0 *TM_ROW2 0 0 0 *TM_ROW3 10 0 0 } }
*GEOMOBJECT { *NODE_NAME "Bip child" *NODE_PARENT "Bip collapsed"
 *NODE_TM { *TM_ROW0 0 0 0 *TM_ROW1 0 0 0 *TM_ROW2 0 0 0 *TM_ROW3 3 0 0 } }
*GEOMOBJECT { *NODE_NAME "Bip independent"
 *NODE_TM { *TM_ROW0 1 0 0 *TM_ROW1 0 1 0 *TM_ROW2 0 0 1 *TM_ROW3 7 0 0 } }
)";
    smLib3d::LoadOptions options;
    options.role = smLib3d::ImportRole::Skeleton;
    options.migration = smLib3d::MigrationPolicy::ReadOnly;
    for (auto asset : {smLib3d::Load(path, options).asset,
        smLib3d::ImportAse(ase, smLib3d::AssetKind::Model, nullptr, {}, smLib3d::ImportRole::Skeleton)})
    {
        auto model = std::make_shared<const smLib3d::Model>(smLib3d::Decode(smLib3d::Encode(asset)));
        smLib3d::Pose pose(model);
        Require(model->Data().nodes.size() == 3 && model->Data().nodes[1].parent == 0,
            "Collapsed helper chain was removed or detached");
        const double expected[][12] = {
            {0, 0, 0, 10, 0, 0, 0, 0, 0, 0, 0, 0},
            {0, 0, 0, 10, 0, 0, 0, 0, 0, 0, 0, 0},
            {1, 0, 0, 7, 0, 1, 0, 0, 0, 0, 1, 0},
        };
        for (int frame : {0, 160, 4800})
        {
            pose.Evaluate(asset.animations.empty() ? smLib3d::NoIndex : 0, frame / 4800.0, false);
            for (unsigned i = 0; i < 3; ++i)
                RequirePose(pose.World()[i], expected[i], "Collapsed or independent node differs from original affine evaluation");
        }
    }
}
void AseAnimationBoundaries(const std::filesystem::path& path)
{
    smDFILE_HEADER header{};
    std::strcpy(header.szHeader, "SMD Model data Ver 0.62");
    header.ObjCounter = 3;
    smDFILE_OBJINFO entries[3]{};
    smOBJ3D_FILE32 objects[3]{};
    const char* names[] = {"Bip root", "Bip static", "Bip animated"};
    unsigned offset = sizeof(header) + sizeof(entries);
    for (unsigned i = 0; i < 3; ++i)
    {
        std::strcpy(entries[i].szNodeName, names[i]);
        std::strcpy(objects[i].NodeName, names[i]);
        smIdentityMatrix(objects[i].Tm);
        smIdentityMatrix(objects[i].TmRotate);
        objects[i].Tm._41 = (i == 0 ? 10 : i == 1 ? 13 : 7) * fONE;
        objects[i].px = objects[i].Tm._41;
        smMatrixInvert(objects[i].TmInvert, objects[i].Tm);
        entries[i].ObjFilePoint = offset;
        entries[i].Length = sizeof(objects[i]);
        if (i == 2)
        {
            objects[i].px = 7 * 256 + 31;
            float x = 0, y = 0, z = 1, angle = 0.5f;
            smQuaternionFromAxis(x, y, z, angle);
            smMatrixFromQuaternion(objects[i].TmRotate, x, y, z, angle);
            objects[i].TmPosCnt = objects[i].TmScaleCnt = objects[i].TmRotCnt = 2;
            entries[i].Length += 2 * (sizeof(smTM_POS_FILE32) + sizeof(smTM_SCALE_FILE32) + sizeof(smTM_ROT_FILE32) + sizeof(smFMATRIX));
        }
        offset += entries[i].Length;
    }
    std::strcpy(objects[1].NodeParent, names[0]);
    {
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        Write(output, header);
        for (const auto& entry : entries) Write(output, entry);
        for (const auto& object : objects) Write(output, object);
        const smTM_ROT_FILE32 rotations[] = {{0, 0, 0, 0, 1}, {1440, 0, 0, 0, 1}};
        const smTM_POS_FILE32 positions[] = {{480, 1, 2, 3}, {960, 5, 6, 7}};
        const smTM_SCALE_FILE32 scales[] = {{0, 256, 256, 256}, {1920, 768, 512, 256}};
        for (const auto& key : rotations) Write(output, key);
        for (const auto& key : positions) Write(output, key);
        for (const auto& key : scales) Write(output, key);
        smFMATRIX rotation;
        smFIdentityMatrix(rotation);
        Write(output, rotation);
        Write(output, rotation);
    }
    const std::string source = R"(*3DSMAX_ASCIIEXPORT 200
*SCENE { *SCENE_LASTFRAME 6 }
*GEOMOBJECT { *NODE_NAME "Bip root"
 *NODE_TM { *TM_ROW0 1 0 0 *TM_ROW1 0 1 0 *TM_ROW2 0 0 1 *TM_ROW3 10 0 0 } }
*GEOMOBJECT { *NODE_NAME "Bip static" *NODE_PARENT "Bip root"
 *NODE_TM { *TM_ROW0 1 0 0 *TM_ROW1 0 1 0 *TM_ROW2 0 0 1 *TM_ROW3 13 0 0 *TM_POS 13 0 0 }
 *TM_ANIMATION { *NODE_NAME "Bip static" } }
*GEOMOBJECT { *NODE_NAME "Bip animated"
 *NODE_TM { *TM_ROW0 1 0 0 *TM_ROW1 0 1 0 *TM_ROW2 0 0 1 *TM_ROW3 7 0 0 *TM_POS 7.12345 0 0 *TM_ROTAXIS 0 0 1 *TM_ROTANGLE 0.5 }
 *TM_ANIMATION {
  *CONTROL_POS_TRACK { *CONTROL_POS_SAMPLE 480 1 2 3 *CONTROL_POS_SAMPLE 960 5 6 7 }
  *CONTROL_ROT_TRACK { *CONTROL_ROT_SAMPLE 0 0 0 0 0 *CONTROL_ROT_SAMPLE 1440 0 0 0 0 }
  *CONTROL_SCALE_TRACK { *CONTROL_SCALE_SAMPLE 0 1 1 1 *CONTROL_SCALE_SAMPLE 1920 3 2 1 }
 } }
)";
    const PoseSample expected[] = {
        {0, {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0}},
        {479, {1.4921875, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1.24609375, 0}},
        {480, {1.5, 0, 0, 1, 0, 1, 0, 3, 0, 0, 1.25, 2}},
        {720, {1.75, 0, 0, 3, 0, 1, 0, 5, 0, 0, 1.375, 4}},
        {959, {1.9921875, 0, 0, 4.9916667938232422, 0, 1, 0, 6.9916667938232422, 0, 0, 1.49609375, 5.9916667938232422}},
        {960, {2, 0, 0, 7.12109375, 0, 1, 0, 0, 0, 0, 1.5, 0}},
        {1439, {2.4921875, 0, 0, 7.12109375, 0, 1, 0, 0, 0, 0, 1.74609375, 0}},
        {1440, {2.20703125, 0, 1.19140625, 7.12109375, 0, 1, 0, 0, -0.833984375, 0, 1.544921875, 0}},
        {1919, {2.64154052734375, 0, 1.42596435546875, 7.12109375, 0, 1, 0, 0, -0.951263427734375, 0, 1.762176513671875, 0}},
        {1920, {0.8828125, 0, 0.4765625, 7.12109375, 0, 1, 0, 0, -0.4765625, 0, 0.8828125, 0}},
        {2048, {0.8828125, 0, 0.4765625, 7.12109375, 0, 1, 0, 0, -0.4765625, 0, 0.8828125, 0}},
    };
    const double root[] = {1,0,0,10, 0,1,0,0, 0,0,1,0};
    const double child[] = {1,0,0,13, 0,1,0,0, 0,0,1,0};
    smLib3d::LoadOptions options;
    options.role = smLib3d::ImportRole::Skeleton;
    options.migration = smLib3d::MigrationPolicy::ReadOnly;
    for (auto asset : {smLib3d::Load(path, options).asset,
        smLib3d::ImportAse(source, smLib3d::AssetKind::Model, nullptr, {}, smLib3d::ImportRole::Skeleton)})
    {
        smLib3d::Pose pose(std::make_shared<const smLib3d::Model>(smLib3d::Decode(smLib3d::Encode(asset))));
        for (const auto &sample : expected)
        {
            pose.Evaluate(0, sample.frame / 4800.0, false);
            RequirePose(pose.World()[0], root, "Static source root changed");
            RequirePose(pose.World()[1], child, "Static source child changed");
            RequirePose(pose.World()[2], sample.rows, "Source channel boundary or fixed-point fallback changed");
        }
    }
}
void AseBindScale()
{
    // Captured source ReformTM results for positive, negative and zero mean
    // parent scales. The child has a different, nonuniform authored scale.
    const double expected[][2][12] = {
        {
            {0.6640625, 0, 0.04296875, 10, 0, 1.33203125, 0, 0.35546875, -0.16796875, 0, 1, -0.26171875},
            {1.3305206298828125, 0, 0.0453948974609375, 13.005950927734375, 0, 1.321624755859375, 0, 0.35546875, 0.085968017578125, 0, 0.9954376220703125, -0.240203857421875},
        },
        {
            {-1, 0, -0.0625, 10, 0, -2, 0, 0.35546875, 0.25, 0, -1.5, -0.26171875},
            {-1.986572265625, 0, -0.05419921875, 12.98388671875, 0, -2, 0, 0.35546875, -0.125, 0, -1.490234375, -0.26171875},
        },
        {
            {2, 0, 0.12890625, 10, 0, 4, 0, 0.35546875, -0.50390625, 0, 3, -0.26171875},
            {3.7867431640625, 0, 0.121856689453125, 12.844223022460938, 0, 3.75, 0, 0.35546875, 0.277862548828125, 0, 2.8359375, -0.2320556640625},
        },
    };
    unsigned sample = 0;
    for (const auto scales : {POINT3D{512, 768, 1024}, POINT3D{-512, -512, -512}, POINT3D{256, -256, 0}})
    {
        std::ostringstream source;
        source.precision(17);
        source << "*3DSMAX_ASCIIEXPORT 200\n*SCENE { *SCENE_LASTFRAME 30 }\n";
        for (int i = 0; i < 2; ++i)
        {
            const int values[4][3] = {{i ? 1024 : 512, i ? 65 : -129, 0},
                {33, 768, 0}, {0, 0, 1024}, {(i ? 13 : 10) * 256, -67, 91}};
            source << "*GEOMOBJECT { *NODE_NAME \"" << (i ? "Bip child" : "Bip root") << "\"\n";
            if (i) source << "*NODE_PARENT \"Bip root\"\n";
            source << "*NODE_TM { ";
            for (int row = 0; row < 4; ++row)
                source << "*TM_ROW" << row << ' ' << values[row][0]/256.0 << ' '
                    << values[row][1]/256.0 << ' ' << values[row][2]/256.0 << ' ';
            source << "*TM_SCALE " << (i ? 1280 : scales.x)/256.0 << ' ' << (i ? 1536 : scales.y)/256.0
                << ' ' << (i ? 1792 : scales.z)/256.0 << " } }\n";
        }
        auto asset = smLib3d::ImportAse(source.str(), smLib3d::AssetKind::Model, nullptr, {}, smLib3d::ImportRole::Skeleton);
        smLib3d::Pose pose(std::make_shared<const smLib3d::Model>(smLib3d::Decode(smLib3d::Encode(asset))));
        pose.Evaluate(0, 0, false);
        for (unsigned i = 0; i < 2; ++i)
            RequirePose(pose.World()[i], expected[sample][i], "ASE bind scale differs from original ReformTM");
        ++sample;
    }
}

void MergedChannelTail(const std::filesystem::path &path)
{
    smDFILE_HEADER header{};
    std::strcpy(header.szHeader, "SMD Model data Ver 0.62");
    header.ObjCounter = 1;
    header.TmFrameCounter = 2;
    header.TmFrame[0] = {0, 9600, 0, 0};
    header.TmFrame[1] = {9600, 14400, 0, 0};
    smDFILE_OBJINFO entry{};
    std::strcpy(entry.szNodeName, "Bip root");
    entry.ObjFilePoint = sizeof(header) + sizeof(entry);
    entry.Length = sizeof(smOBJ3D_FILE32) + 4 * (sizeof(smTM_ROT_FILE32) + sizeof(smTM_POS_FILE32) + sizeof(smFMATRIX));
    smOBJ3D_FILE32 object{};
    std::strcpy(object.NodeName, entry.szNodeName);
    smIdentityMatrix(object.Tm); smIdentityMatrix(object.TmInvert); smIdentityMatrix(object.TmRotate);
    object.TmRotCnt = object.TmPosCnt = 4;
    object.TmFrameCnt = 2;
    object.TmRotFrame[0] = object.TmPosFrame[0] = {0, 9600, 0, 2};
    object.TmRotFrame[1] = object.TmPosFrame[1] = {9600, 14400, 2, 2};
    smTM_ROT_FILE32 rotations[] = {{0, 0, 0, 1, 1}, {4800, 0, 0, 1, 0}, {9600, 0, 0, 1, .5f}, {14400, 0, 0, 1, 0}};
    smFMATRIX previous[4];
    for (auto &rotation : rotations) smQuaternionFromAxis(rotation.x, rotation.y, rotation.z, rotation.w);
    for (unsigned i = 0; i < 4; ++i)
    {
        const auto &rotation = rotations[i < 2 ? 0 : 2];
        smFMatrixFromQuaternion(previous[i], rotation.x, rotation.y, rotation.z, rotation.w);
    }
    const smTM_POS_FILE32 positions[] = {{0, 1, 0, 0}, {4800, 5, 0, 0}, {9600, 9, 0, 0}, {14400, 13, 0, 0}};
    {
        std::ofstream file(path, std::ios::binary | std::ios::trunc);
        Write(file, header); Write(file, entry); Write(file, object);
        for (const auto &key : rotations) Write(file, key);
        for (const auto &key : positions) Write(file, key);
        for (const auto &matrix : previous) Write(file, matrix);
    }
    smLib3d::LoadOptions options;
    options.role = smLib3d::ImportRole::Skeleton;
    options.migration = smLib3d::MigrationPolicy::ReadOnly;
    smLib3d::Pose pose(std::make_shared<const smLib3d::Model>(smLib3d::Decode(smLib3d::Encode(smLib3d::Load(path, options).asset))));
    const PoseSample expected[] = {
        {1200, {0.54030227661132812, 0, 0.84147101640701294, 2, 0, 1, 0, 0, -0.84147101640701294, 0, 0.54030227661132812, 0}},
        {3600, {0.54030227661132812, 0, 0.84147101640701294, 4, 0, 1, 0, 0, -0.84147101640701294, 0, 0.54030227661132812, 0}},
        {7200, {0.305519700050354, 0, 0.91948294639587402, 7, 0, 1, 0, 0, -0.91948294639587402, 0, 0.305519700050354, 0}},
        {9600, {0.87758255004882812, 0, 0.47942554950714111, 9, 0, 1, 0, 0, -0.47942554950714111, 0, 0.87758255004882812, 0}},
        {12000, {0.87758255004882812, 0, 0.47942554950714111, 11, 0, 1, 0, 0, -0.47942554950714111, 0, 0.87758255004882812, 0}},
        {14400, {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0}},
    };
    for (const auto &sample : expected)
    {
        pose.Evaluate(0, sample.frame / 4800.0, false);
        RequirePose(pose.World()[0], sample.rows, "Merged FILE32 channel stopped before its source range ended");
    }
}

int Audit(const std::filesystem::path& root)
{
    unsigned passed = 0, failed = 0;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(root))
    {
        if (!entry.is_regular_file()) continue;
        auto extension = entry.path().extension().string();
        std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char c) { return std::tolower(c); });
        if (extension != ".smd" && extension != ".smb" && extension != ".inx") continue;
        const auto path = entry.path().string();
        bool ok = false;
        if (extension == ".inx")
            ok = Priston::ModelIndex::Read(path.c_str(), entry.file_size(), *std::make_unique<smMODELINFO>());
        else
        {
            char signature[24]{};
            std::ifstream file(entry.path(), std::ios::binary);
            file.read(signature, sizeof(signature));
            if (file && (Priston::LegacyFormat::IsModel(signature) || Priston::LegacyFormat::IsStage(signature)))
                ok = Load(path, Priston::LegacyFormat::IsStage(signature));
        }
        if (ok) ++passed;
        else { ++failed; std::cout << "FAIL " << path << std::endl; }
    }
    std::cout << "Asset bodies loaded: " << passed << ", failed: " << failed << std::endl;
    return failed ? 1 : 0;
}
}
int main(int argc, char** argv)
{
    try
    {
        Priston::InitializeCpuFeatures();
        initSinCos();
        if (argc == 3 && std::string(argv[1]) == "--audit") return Audit(argv[2]);
        const auto path = std::filesystem::temp_directory_path() /
            ("priston-asset-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".smd");
        struct Cleanup { std::filesystem::path path; ~Cleanup() { std::error_code e; std::filesystem::remove(path, e); } } cleanup{path};
        for (bool stage : {false, true}) for (bool newer : {false, true})
        {
            Fixture(path, stage, newer);
            auto name = path.string();
            smLib3d::LoadOptions options;
            options.role = stage ? smLib3d::ImportRole::Stage : smLib3d::ImportRole::Model;
            options.migration = smLib3d::MigrationPolicy::ReadOnly;
            const auto originalSize = std::filesystem::file_size(path);
            auto imported = smLib3d::Load(path, options);
            Require(imported.converted && imported.output.empty(), "Read-only import unexpectedly published an asset");
            Require(std::filesystem::file_size(path) == originalSize && Load(name, stage), "Read-only import changed old asset");
            if (stage)
            {
                Require(imported.asset.kind == smLib3d::AssetKind::Stage && imported.asset.meshes.size() == 1 &&
                    imported.asset.meshes[0].indices.size() == 3, "Stage topology lost in new importer");
                const auto persisted = smLib3d::Decode(smLib3d::Encode(imported.asset));
                const auto &mesh = persisted.meshes[0];
                Require(mesh.positions.size() == 3 && mesh.positions[1].x == 1 &&
                    mesh.uvSets.size() == 1 && mesh.uvSets[0][2].y == 1,
                    "Stage geometry/UV relocation changed");
                Require(!persisted.authoredBounds.empty && persisted.authoredBounds.minimum.x == -16 &&
                    persisted.authoredBounds.minimum.z == -32 && persisted.authoredBounds.maximum.x == 64 &&
                    persisted.authoredBounds.maximum.z == 128,
                    "Native stage publication recomputed the minimap rectangle from drawable faces");
                Require(mesh.collisionNormals.size() == 1 &&
                    mesh.collisionNormals[0].x * 32768 == 123 &&
                    mesh.collisionNormals[0].y * 32768 == -32000 &&
                    mesh.collisionNormals[0].z * 32768 == -456,
                    "Native stage publication discarded authored collision plane coefficients");
                Require(mesh.normals.size() == 3 && mesh.normals[0].y > 0 &&
                    std::abs(smLib3d::Dot(mesh.normals[0], mesh.normals[0]) - 1) < 1e-6,
                    "Stage rendering normal is inward or changed collision-plane magnitude");
            }
            else
            {
                Require(imported.asset.nodes.size() == 1 && imported.asset.nodes[0].name == "fixture",
                    "Model node lost in new importer");
                const auto reloaded = smLib3d::Decode(smLib3d::Encode(imported.asset));
                const auto &bounds = reloaded.authoredBounds;
                Require(!bounds.empty && bounds.minimum.x == -257 / 256.0 &&
                    bounds.maximum.x == 257 / 256.0 && bounds.maximum.y == 10421 / 256.0 &&
                    bounds.maximum.z == 2296 / 256.0,
                    "Model conversion recomputed authored collision dimensions from geometry");
            }
            options.migration = smLib3d::MigrationPolicy::Upgrade;
            options.keepSourceBackup = false;
            const auto upgraded = smLib3d::Load(path, options);
            Require(upgraded.converted && upgraded.backup.empty() &&
                !std::filesystem::exists(path.string() + ".v1.bak"), "Unexpected migration backup");
            Require(!smLib3d::Load(path, options).converted, "V2 reload reimported source");
            Fixture(path, stage, newer);
            std::filesystem::resize_file(path, std::filesystem::file_size(path) - 1);
            Require(!Load(name, stage), "Truncated asset accepted");
            Fixture(path, stage, newer);
            { std::fstream file(path, std::ios::in | std::ios::out | std::ios::binary); file.put('!'); }
            Require(!Load(name, stage), "Unknown signature accepted");
        }
        MaterialNames();
        TalkEvaluation(path);
        CollapsedHierarchy(path);
        AseAnimationBoundaries(path);
        AseBindScale();
        MergedChannelTail(path);
        std::cout << "Legacy and fPT signatures, geometry, talk evaluation and truncation checks passed.\n";
        return 0;
    }
    catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
