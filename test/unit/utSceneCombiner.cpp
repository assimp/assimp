/*
---------------------------------------------------------------------------
Open Asset Import Library (assimp)
---------------------------------------------------------------------------

Copyright (c) 2006-2026, assimp team

All rights reserved.

Redistribution and use of this software in source and binary forms,
with or without modification, are permitted provided that the following
conditions are met:

* Redistributions of source code must retain the above
copyright notice, this list of conditions and the
following disclaimer.

* Redistributions in binary form must reproduce the above
copyright notice, this list of conditions and the
following disclaimer in the documentation and/or other
materials provided with the distribution.

* Neither the name of the assimp team, nor the names of its
contributors may be used to endorse or promote products
derived from this software without specific prior
written permission of the assimp team.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
"AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
---------------------------------------------------------------------------
*/
#include "UnitTestPCH.h"
#include <assimp/SceneCombiner.h>
#include <assimp/mesh.h>
#include <assimp/scene.h>
#include <assimp/Exporter.hpp>
#include <assimp/postprocess.h>
#include <array>
#include <memory>

using namespace ::Assimp;

class utSceneCombiner : public ::testing::Test {
    // empty
};

TEST_F(utSceneCombiner, MergeMeshes_ValidNames_Test) {
    std::vector<aiMesh *> merge_list;
    aiMesh *mesh1 = new aiMesh;
    mesh1->mName.Set("mesh_1");
    merge_list.push_back(mesh1);

    aiMesh *mesh2 = new aiMesh;
    mesh2->mName.Set("mesh_2");
    merge_list.push_back(mesh2);

    aiMesh *mesh3 = new aiMesh;
    mesh3->mName.Set("mesh_3");
    merge_list.push_back(mesh3);

    std::unique_ptr<aiMesh> out;
    aiMesh *ptr = nullptr;
    SceneCombiner::MergeMeshes(&ptr, 0, merge_list.begin(), merge_list.end());
    out.reset(ptr);
    std::string outName = out->mName.C_Str();
    EXPECT_EQ("mesh_1.mesh_2.mesh_3", outName);
}

TEST_F(utSceneCombiner, CopySceneWithNullptr_AI_NO_EXCEPTion) {
    EXPECT_NO_THROW(SceneCombiner::CopyScene(nullptr, nullptr));
    EXPECT_NO_THROW(SceneCombiner::CopySceneFlat(nullptr, nullptr));
}

#ifndef ASSIMP_BUILD_NO_ARMATUREPOPULATE_PROCESS
TEST_F(utSceneCombiner, CopySceneRemapsBoneNodes) {
    aiScene scene;
    scene.mRootNode = std::make_unique<aiNode>("root").release();
    std::array<aiNode *, 2> rigs = { std::make_unique<aiNode>("rig").release(), std::make_unique<aiNode>("rig").release() };
    scene.mRootNode->addChildren(2, rigs.data());
    aiNode *joint = std::make_unique<aiNode>("joint").release();
    rigs[1]->addChildren(1, &joint);

    scene.mNumMeshes = 1;
    scene.mMeshes = std::make_unique<aiMesh *[]>(1).release();
    scene.mMeshes[0] = std::make_unique<aiMesh>().release();
    aiMesh *mesh = scene.mMeshes[0];
    mesh->mNumBones = 2;
    mesh->mBones = std::make_unique<aiBone *[]>(2).release();
    mesh->mBones[0] = std::make_unique<aiBone>().release();
    mesh->mBones[0]->mName = joint->mName;
    mesh->mBones[0]->mArmature = rigs[1];
    mesh->mBones[0]->mNode = joint;
    mesh->mBones[1] = std::make_unique<aiBone>().release();

    aiScene *result = nullptr;
    SceneCombiner::CopyScene(&result, &scene);
    std::unique_ptr<aiScene> copy(result);
    ASSERT_NE(nullptr, copy);
    const aiNode *copiedRig = copy->mRootNode->mChildren[1];
    const aiMesh *copiedMesh = copy->mMeshes[0];
    EXPECT_NE(rigs[1], copiedRig);
    EXPECT_NE(joint, copiedRig->mChildren[0]);
    EXPECT_EQ(copiedRig, copiedMesh->mBones[0]->mArmature);
    EXPECT_EQ(copiedRig->mChildren[0], copiedMesh->mBones[0]->mNode);
    EXPECT_EQ(nullptr, copiedMesh->mBones[1]->mArmature);
    EXPECT_EQ(nullptr, copiedMesh->mBones[1]->mNode);
    EXPECT_EQ(rigs[1], mesh->mBones[0]->mArmature);
    EXPECT_EQ(joint, mesh->mBones[0]->mNode);
}
#endif

#if !defined(ASSIMP_BUILD_NO_EXPORT) && !defined(ASSIMP_BUILD_NO_ARMATUREPOPULATE_PROCESS) && !defined(ASSIMP_BUILD_NO_OPTIMIZEGRAPH_PROCESS)
namespace {

bool sArmatureInTree = false;

bool isInTree(const aiNode *node, const aiNode *wanted) {
    if (node == wanted) {
        return true;
    }
    for (unsigned int i = 0; i < node->mNumChildren; ++i) {
        if (isInTree(node->mChildren[i], wanted)) {
            return true;
        }
    }
    return false;
}

void checkArmature(const char *, IOSystem *, const aiScene *scene, const ExportProperties *) {
    // Compare addresses only: a stale link must not be dereferenced.
    sArmatureInTree = isInTree(scene->mRootNode, scene->mMeshes[0]->mBones[0]->mArmature);
}

} // namespace

// Exporting runs the steps on a copy. OptimizeGraph must not delete the armature the copied bones point at,
// which it would do here: "helper" is not locked, so it moves up and leaves "rig" without children.
TEST_F(utSceneCombiner, OptimizeGraphOnExportKeepsBoneArmature) {
    aiScene scene;
    scene.mRootNode = std::make_unique<aiNode>("root").release();
    std::array<aiNode *, 2> children = { std::make_unique<aiNode>("rig").release(), std::make_unique<aiNode>("body").release() };
    scene.mRootNode->addChildren(2, children.data());
    aiNode *helper = std::make_unique<aiNode>("helper").release();
    children[0]->addChildren(1, &helper);
    aiNode *joint = std::make_unique<aiNode>("joint").release();
    helper->addChildren(1, &joint);
    children[1]->mNumMeshes = 1;
    children[1]->mMeshes = std::make_unique<unsigned int[]>(1).release();

    scene.mNumMaterials = 1;
    scene.mMaterials = std::make_unique<aiMaterial *[]>(1).release();
    scene.mMaterials[0] = std::make_unique<aiMaterial>().release();

    scene.mNumMeshes = 1;
    scene.mMeshes = std::make_unique<aiMesh *[]>(1).release();
    aiMesh *mesh = std::make_unique<aiMesh>().release();
    scene.mMeshes[0] = mesh;
    mesh->mPrimitiveTypes = aiPrimitiveType_TRIANGLE;
    mesh->mNumVertices = 3;
    mesh->mVertices = new aiVector3D[3]{ { 0, 0, 0 }, { 1, 0, 0 }, { 0, 1, 0 } };
    mesh->mNumFaces = 1;
    mesh->mFaces = new aiFace[1];
    mesh->mFaces[0].mNumIndices = 3;
    mesh->mFaces[0].mIndices = new unsigned int[3]{ 0, 1, 2 };
    mesh->mNumBones = 1;
    mesh->mBones = std::make_unique<aiBone *[]>(1).release();
    mesh->mBones[0] = std::make_unique<aiBone>().release();
    mesh->mBones[0]->mName = joint->mName;
    mesh->mBones[0]->mArmature = children[0];
    mesh->mBones[0]->mNode = joint;

    Exporter exporter;
    const Exporter::ExportFormatEntry entry("armaturecheck", "checks bone links", "txt", &checkArmature);
    ASSERT_EQ(AI_SUCCESS, exporter.RegisterExporter(entry));
    sArmatureInTree = false;
    exporter.ExportToBlob(&scene, "armaturecheck", aiProcess_OptimizeGraph);
    EXPECT_TRUE(sArmatureInTree) << exporter.GetErrorString();
}
#endif

#if !defined(ASSIMP_BUILD_NO_EXPORT) && !defined(ASSIMP_BUILD_NO_ARMATUREPOPULATE_PROCESS) && !defined(ASSIMP_BUILD_NO_FINDINSTANCES_PROCESS)
TEST_F(utSceneCombiner, FindInstancesPreservesDistinctBoneLinks) {
    aiScene scene;
    scene.mRootNode = new aiNode("root");
    std::array<aiNode *, 2> rigs = { new aiNode("rig"), new aiNode("rig") };
    scene.mRootNode->addChildren(2, rigs.data());
    scene.mNumMeshes = 2;
    scene.mMeshes = new aiMesh *[2]{};
    for (unsigned int i = 0; i < 2; ++i) {
        rigs[i]->mNumMeshes = 1;
        rigs[i]->mMeshes = new unsigned int[1]{ i };
        aiMesh *mesh = scene.mMeshes[i] = new aiMesh();
        mesh->mPrimitiveTypes = aiPrimitiveType_TRIANGLE;
        mesh->mNumVertices = 3;
        mesh->mVertices = new aiVector3D[3]{ { 0, 0, 0 }, { 1, 0, 0 }, { 0, 1, 0 } };
        mesh->mNumFaces = 1;
        mesh->mFaces = new aiFace[1];
        mesh->mFaces[0].mNumIndices = 3;
        mesh->mFaces[0].mIndices = new unsigned int[3]{ 0, 1, 2 };
        mesh->mNumBones = 1;
        mesh->mBones = new aiBone *[1]{ new aiBone() };
        mesh->mBones[0]->mArmature = rigs[i];
    }

    Exporter exporter;
    static unsigned int exportedMeshes;
    static bool distinctRigs;
    distinctRigs = true;
    const auto check = [](const char *, IOSystem *, const aiScene *copy, const ExportProperties *) {
        exportedMeshes = copy->mNumMeshes;
        if (!distinctRigs || exportedMeshes != 2) {
            return;
        }
        for (unsigned int i = 0; i < 2; ++i) {
            const aiNode *rig = copy->mRootNode->mChildren[i];
            EXPECT_EQ(rig, copy->mMeshes[rig->mMeshes[0]]->mBones[0]->mArmature);
        }
    };
    ASSERT_EQ(AI_SUCCESS, exporter.RegisterExporter(Exporter::ExportFormatEntry("rigs", "check rigs", "txt", check)));
    const auto meshCount = [&]() {
        exportedMeshes = 0;
        exporter.ExportToBlob(&scene, "rigs", aiProcess_FindInstances);
        return exportedMeshes;
    };
    EXPECT_EQ(2u, meshCount());

    // On the same rig, identical weights allow sharing, different weights do not.
    for (aiMesh *mesh : { scene.mMeshes[0], scene.mMeshes[1] }) {
        aiBone *bone = mesh->mBones[0];
        bone->mArmature = rigs[0];
        bone->mNumWeights = 1;
        bone->mWeights = new aiVertexWeight[1]{ aiVertexWeight(0, 0.9f) };
    }
    distinctRigs = false;
    EXPECT_EQ(1u, meshCount());
    scene.mMeshes[1]->mBones[0]->mWeights[0].mWeight = 0.1f;
    EXPECT_EQ(2u, meshCount());

    // Even on a shared rig, the joint names must match.
    for (aiMesh *mesh : { scene.mMeshes[0], scene.mMeshes[1] }) {
        mesh->mBones[0]->mWeights[0].mWeight = 0.9f;
    }
    scene.mMeshes[0]->mBones[0]->mName.Set("left");
    scene.mMeshes[1]->mBones[0]->mName.Set("right");
    EXPECT_EQ(2u, meshCount());

    scene.mMeshes[1]->mBones[0]->mName.Set("left");
    EXPECT_EQ(1u, meshCount());
    // Before armature population, identical names and weights can belong to different rigs.
    scene.mMeshes[0]->mBones[0]->mArmature = nullptr;
    scene.mMeshes[1]->mBones[0]->mArmature = nullptr;
    EXPECT_EQ(2u, meshCount());
    scene.mMeshes[0]->mBones[0]->mArmature = rigs[0];
    scene.mMeshes[1]->mBones[0]->mArmature = rigs[0];

    // Identical skinning must not discard a morph target on the second mesh.
    aiMesh *animated = scene.mMeshes[1];
    animated->mNumAnimMeshes = 1;
    animated->mAnimMeshes = new aiAnimMesh *[1]{ new aiAnimMesh() };
    animated->mAnimMeshes[0]->mNumVertices = 3;
    animated->mAnimMeshes[0]->mVertices = new aiVector3D[3]{ { 0, 0, 0 }, { 2, 0, 0 }, { 0, 1, 0 } };
    EXPECT_EQ(2u, meshCount());
}
#endif

// Copying a mesh must give the copy its own UV and color buffers for every
// populated channel, even when the channel is not the first one or when the
// mesh reports zero vertices. Otherwise the copy aliases the source arrays and
// destroying both double-frees them (assimp/assimp#6620).
TEST_F(utSceneCombiner, CopyMeshDoesNotAliasSparseOrEmptyChannels) {
    auto makeMesh = []() {
        aiMesh *mesh = new aiMesh;
        // A populated UV channel that is not channel 0.
        mesh->mNumVertices = 2;
        mesh->mVertices = new aiVector3D[2];
        mesh->mTextureCoords[1] = new aiVector3D[2]{};
        mesh->mNumUVComponents[1] = 2;
        // A populated color channel that is not channel 0.
        mesh->mColors[1] = new aiColor4D[2]{};
        return mesh;
    };

    // Non-contiguous channels: HasTextureCoords(0) is false, so the old loop
    // stopped before copying channel 1.
    {
        aiMesh *src = makeMesh();
        aiMesh *dst = nullptr;
        SceneCombiner::Copy(&dst, src);
        ASSERT_NE(dst, nullptr);
        EXPECT_NE(dst->mTextureCoords[1], src->mTextureCoords[1]);
        EXPECT_NE(dst->mColors[1], src->mColors[1]);
        delete dst;
        delete src;
    }

    // A populated channel on a zero-vertex mesh: HasTextureCoords() requires
    // mNumVertices > 0, so the old loop skipped it.
    {
        aiMesh *src = makeMesh();
        src->mNumVertices = 0;
        delete[] src->mVertices;
        src->mVertices = nullptr;
        // Move the populated channels to index 0 to exercise the mNumVertices
        // guard specifically.
        std::swap(src->mTextureCoords[0], src->mTextureCoords[1]);
        std::swap(src->mColors[0], src->mColors[1]);
        aiMesh *dst = nullptr;
        SceneCombiner::Copy(&dst, src);
        ASSERT_NE(dst, nullptr);
        EXPECT_NE(dst->mTextureCoords[0], src->mTextureCoords[0]);
        EXPECT_NE(dst->mColors[0], src->mColors[0]);
        delete dst;
        delete src;
    }
}
