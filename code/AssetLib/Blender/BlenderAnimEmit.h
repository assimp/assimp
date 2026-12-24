/*
Open Asset Import Library (assimp)
----------------------------------------------------------------------
Typed BLEND animation emit helpers (Object TRS, pose, morph, mesh-cache).
----------------------------------------------------------------------
*/
#pragma once
#ifndef INCLUDED_AI_BLEND_ANIM_EMIT_H
#define INCLUDED_AI_BLEND_ANIM_EMIT_H

#ifndef ASSIMP_BUILD_NO_BLEND_IMPORTER

#include "BlenderIntermediate.h"
#include <assimp/anim.h>
#include <assimp/mesh.h>
#include <string>
#include <vector>

namespace Assimp {
namespace Blender {

/** Collect Object + NLA Action TRS into typed aiNodeAnim (all Object types). */
void BlendConvertObjectAnimations(std::vector<aiAnimation *> &anims, ConversionData &conv_data);

/** Armature pose.bones Actions -> aiNodeAnim (existing path; NLA strip window aware). */
void BlendConvertArmatureAnimations(std::vector<aiAnimation *> &anims, ConversionData &conv_data);

/** Shape-key weight curves -> aiMeshMorphAnim (targets already on aiMesh::mAnimMeshes). */
void BlendConvertShapeKeyAnimations(std::vector<aiAnimation *> &anims, ConversionData &conv_data);

/** Deterministic bone node name: ArmatureObject|BoneName. Independent of ConvertNode order. */
std::string BlendArmatureBoneNodeName(const std::string &armName, const std::string &boneName);

/** Skinning: MDeformVert + Armature VGroups -> aiBone on each submesh. */
void BlendAttachMeshBones(aiMesh *out, const Object &obj, const Mesh &mesh,
        ConversionData &conv_data, const std::vector<int> &outToSrcVert);

/** Shape key blocks -> aiAnimMesh targets (absolute positions from DNA). */
void BlendAttachShapeKeyTargets(aiMesh *out, const Object *obj, const Mesh &mesh,
        const std::vector<int> &outToSrcVert, ConversionData &conv_data);

/**
 * No-op today: Assimp does not decode MeshCache MDD/PC2 (Host:
 * BLEND_mesh_cache + mesh sidecar srcVert). A future typed decode is possible
 * only if it does not clash with that Host path (see .cpp comment).
 */
void BlendAttachMeshCacheAnim(aiMesh *out, const Object &obj, const Mesh &mesh,
        ConversionData &conv_data, const std::vector<int> &outToSrcVert,
        std::vector<aiAnimation *> &anims);

} // namespace Blender
} // namespace Assimp

#endif // ASSIMP_BUILD_NO_BLEND_IMPORTER
#endif
