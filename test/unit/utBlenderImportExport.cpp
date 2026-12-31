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
#include "AbstractImportExportBase.h"
#include "UnitTestPCH.h"

#include <assimp/SpatialSort.h>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <assimp/Importer.hpp>

#include <cstring>
#include <fstream>
#include <functional>
#include <set>
#include <string>

using namespace Assimp;

class utBlenderImporterExporter : public AbstractImportExportBase {
public:
    virtual bool importerTest() {
        Assimp::Importer importer;
        const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/BLEND/box.blend", aiProcess_ValidateDataStructure);
        return nullptr != scene;
    }
};

TEST_F(utBlenderImporterExporter, importBlenFromFileTest) {
    EXPECT_TRUE(importerTest());
}

TEST(utBlenderImporter, import4cubes) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/BLEND/4Cubes4Mats_248.blend", aiProcess_ValidateDataStructure);
    ASSERT_NE(nullptr, scene);
}

TEST(utBlenderImporter, import269_regress1) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/BLEND/blender_269_regress1.blend", aiProcess_ValidateDataStructure);
    ASSERT_NE(nullptr, scene);
}

TEST(utBlenderImporter, importBlenderDefault248) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/BLEND/BlenderDefault_248.blend", aiProcess_ValidateDataStructure);
    ASSERT_NE(nullptr, scene);
}

TEST(utBlenderImporter, importBlenderDefault250) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/BLEND/BlenderDefault_250.blend", aiProcess_ValidateDataStructure);
    ASSERT_NE(nullptr, scene);
}

TEST(utBlenderImporter, importBlenderDefault250ZstdCompressed) {
#ifndef ASSIMP_BLEND_SUPPORT_ZSTD
    GTEST_SKIP() << "Assimp built without ZSTD support";
#endif
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/BLEND/BlenderDefault_250_zstd.blend", aiProcess_ValidateDataStructure);
    EXPECT_NE(nullptr, scene);
}

TEST(utBlenderImporter, importBlenderFormatV1Header) {
#ifndef ASSIMP_BLEND_SUPPORT_ZSTD
    GTEST_SKIP() << "Assimp built without ZSTD support";
#endif
    // Blender 5.0 format-v1 container (ZSTD + BLENDER17-01v0500). Must not hit
    // "invalid size of file block". Mesh count depends on AttributeStorage hydrate.
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(
            ASSIMP_TEST_MODELS_DIR "/BLEND/BlenderFormatV1_Header.blend", 0);
    ASSERT_NE(nullptr, scene) << importer.GetErrorString();
    EXPECT_EQ(std::string::npos, std::string(importer.GetErrorString()).find("invalid size of file block"));
    EXPECT_GE(scene->mNumMeshes, 1u);
}

TEST(utBlenderImporter, importBlenderDefault250Compressed) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/BLEND/BlenderDefault_250_Compressed.blend", aiProcess_ValidateDataStructure);
    ASSERT_NE(nullptr, scene);
}

TEST(utBlenderImporter, importBlenderDefault262) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/BLEND/BlenderDefault_262.blend", aiProcess_ValidateDataStructure);
    // Previously aborted on dangling DNA pointers; now treated as null like Blender.
    ASSERT_NE(nullptr, scene) << importer.GetErrorString();
}

TEST(utBlenderImporter, importBlenderDefault269) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/BLEND/BlenderDefault_269.blend", aiProcess_ValidateDataStructure);
    ASSERT_NE(nullptr, scene);
}

TEST(utBlenderImporter, importBlenderDefault271) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/BLEND/BlenderDefault_271.blend", aiProcess_ValidateDataStructure);
    ASSERT_NE(nullptr, scene);
}

TEST(utBlenderImporter, importBlenderDefault293) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/BLEND/BlenderDefault_276.blend", aiProcess_ValidateDataStructure);
    ASSERT_NE(nullptr, scene);
}

TEST(utBlenderImporter, importCubeHierarchy_248) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/BLEND/CubeHierarchy_248.blend", aiProcess_ValidateDataStructure);
    ASSERT_NE(nullptr, scene);
}

TEST(utBlenderImporter, importHuman) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/BLEND/HUMAN.blend", aiProcess_ValidateDataStructure);
    ASSERT_NE(nullptr, scene);
}

TEST(utBlenderImporter, importMirroredCube_252) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/BLEND/MirroredCube_252.blend", aiProcess_ValidateDataStructure);
    ASSERT_NE(nullptr, scene);
}

TEST(utBlenderImporter, importNoisyTexturedCube_VoronoiGlob_248) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/BLEND/NoisyTexturedCube_VoronoiGlob_248.blend", aiProcess_ValidateDataStructure);
    ASSERT_NE(nullptr, scene);
}

TEST(utBlenderImporter, importSmoothVsSolidCube_248) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/BLEND/SmoothVsSolidCube_248.blend", aiProcess_ValidateDataStructure);
    ASSERT_NE(nullptr, scene);
}

TEST(utBlenderImporter, importSuzanne_248) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/BLEND/Suzanne_248.blend", aiProcess_ValidateDataStructure);
    ASSERT_NE(nullptr, scene);
}

TEST(utBlenderImporter, importSuzanneSubdiv_252) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/BLEND/SuzanneSubdiv_252.blend", aiProcess_ValidateDataStructure);
    ASSERT_NE(nullptr, scene);

    // check approximate shape by averaging together all vertices
    ASSERT_EQ(scene->mNumMeshes, 1u);
    aiVector3D vertexAvg(0.0, 0.0, 0.0);
    for (unsigned int i = 0; i < scene->mNumMeshes; i++) {
        const aiMesh *mesh = scene->mMeshes[i];
        ASSERT_NE(mesh, nullptr);

        ai_real invVertexCount = 1.0 / mesh->mNumVertices;
        for (unsigned int j = 0; j < mesh->mNumVertices; j++) {
            vertexAvg += mesh->mVertices[j] * invVertexCount;
        }
    }

    // must not be inf or nan
    ASSERT_TRUE(std::isfinite(vertexAvg.x));
    ASSERT_TRUE(std::isfinite(vertexAvg.y));
    ASSERT_TRUE(std::isfinite(vertexAvg.z));
    EXPECT_NEAR(vertexAvg.x, 6.4022515289252624e-08, 0.0001);
    EXPECT_NEAR(vertexAvg.y, 0.060569953173398972, 0.0001);
    EXPECT_NEAR(vertexAvg.z, 0.31429031491279602, 0.0001);
}

TEST(utBlenderImporter, importTexturedCube_ImageGlob_248) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/BLEND/TexturedCube_ImageGlob_248.blend", aiProcess_ValidateDataStructure);
    ASSERT_NE(nullptr, scene);
}

TEST(utBlenderImporter, importTexturedPlane_ImageUv_248) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/BLEND/TexturedPlane_ImageUv_248.blend", aiProcess_ValidateDataStructure);
    ASSERT_NE(nullptr, scene);
}

TEST(utBlenderImporter, importTexturedPlane_ImageUvPacked_248) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/BLEND/TexturedPlane_ImageUvPacked_248.blend", aiProcess_ValidateDataStructure);
    ASSERT_NE(nullptr, scene);
}

TEST(utBlenderImporter, importTorusLightsCams_250_compressed) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/BLEND/TorusLightsCams_250_compressed.blend", aiProcess_ValidateDataStructure);
    ASSERT_NE(nullptr, scene);
}

TEST(utBlenderImporter, import_yxa_1) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/BLEND/yxa_1.blend", aiProcess_ValidateDataStructure);
    ASSERT_NE(nullptr, scene);
}

TEST(utBlenderImporter, importBob) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_NONBSD_DIR "/BLEND/Bob.blend", aiProcess_ValidateDataStructure);
    ASSERT_NE(nullptr, scene);
}

TEST(utBlenderImporter, importFleurOptonl) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_NONBSD_DIR "/BLEND/fleurOptonl.blend", aiProcess_ValidateDataStructure);
    ASSERT_NE(nullptr, scene);
}

static void CollectBlenderNodeNames(const aiNode *node, std::set<std::string> &names) {
    if (node == nullptr) {
        return;
    }
    names.insert(node->mName.C_Str());
    for (unsigned int i = 0; i < node->mNumChildren; ++i) {
        CollectBlenderNodeNames(node->mChildren[i], names);
    }
}

static unsigned int ExpectSkinnedBoneNamesMatchNodes(const aiScene *scene) {
    if (scene == nullptr || scene->mRootNode == nullptr) {
        ADD_FAILURE() << "scene/root missing";
        return 0;
    }
    std::set<std::string> nodes;
    CollectBlenderNodeNames(scene->mRootNode, nodes);
    unsigned int skinnedMeshes = 0;
    for (unsigned int mi = 0; mi < scene->mNumMeshes; ++mi) {
        const aiMesh *mesh = scene->mMeshes[mi];
        if (mesh == nullptr || mesh->mNumBones == 0) {
            continue;
        }
        ++skinnedMeshes;
        for (unsigned int bi = 0; bi < mesh->mNumBones; ++bi) {
            const char *boneName = mesh->mBones[bi]->mName.C_Str();
            EXPECT_NE(nullptr, std::strchr(boneName, '|')) << boneName;
            EXPECT_EQ(1u, nodes.count(boneName)) << mesh->mName.C_Str() << " bone " << boneName;
        }
    }
    return skinnedMeshes;
}

TEST(utBlenderImporter, skinnedMeshBoneNamesMatchArmatureNodes) {
    // classroom.blend converts the jalousie meshes before their sibling store armatures.
    const char *classroom =
            "/usr/src/TestAdnroidNDKSDK/3D-Objekte/formats/blend/2.x/classroom/classroom.blend";
    std::ifstream in(classroom, std::ios::binary);
    if (!in) {
        GTEST_SKIP() << "classroom.blend not present";
    }
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(classroom, 0);
    ASSERT_NE(nullptr, scene) << importer.GetErrorString();
    EXPECT_GT(ExpectSkinnedBoneNamesMatchNodes(scene), 0u);
}

/// This test contains a default cube with subdivision surface modifier and a default cube with subdivision surface applied.
/// Vertices should be identical.
TEST_F(utBlenderImporterExporter, importBlendWithSubdivisionSurface) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/BLEND/subdivision_test_277.blend", aiProcess_ValidateDataStructure);
    EXPECT_NE(nullptr, scene);
    EXPECT_EQ(scene->mNumMeshes, 2u);
    EXPECT_EQ(scene->mMeshes[0]->mNumVertices, scene->mMeshes[1]->mNumVertices);

    SpatialSort spatialSortVertices0;
    spatialSortVertices0.Fill(scene->mMeshes[0]->mVertices, scene->mMeshes[0]->mNumVertices, sizeof(aiVector3D), true);

    for (unsigned int i = 0; i < scene->mMeshes[1]->mNumVertices; ++i) {
        auto positionMesh1 = scene->mMeshes[1]->mVertices[i];
        std::vector<unsigned int> spatialSortResult;
        spatialSortVertices0.FindPositions(positionMesh1, 1.0e-6f, spatialSortResult);

        EXPECT_TRUE(scene->mMeshes[0]->mVertices[spatialSortResult[0]].Equal(positionMesh1));
    }
}

TEST(utBlenderImporter, uv1AuthoredAllZeroUvMapIsEmitted) {
    const char *path = "/usr/src/TestAdnroidNDKSDK/3D-Objekte/formats/blend/5.x/raycast-line.blend";
    if (!std::ifstream(path, std::ios::binary)) {
        GTEST_SKIP() << "raycast-line.blend not present";
    }
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(path, 0);
    ASSERT_NE(nullptr, scene) << importer.GetErrorString();

    bool sawCyl = false;
    std::function<void(const aiNode *)> walk = [&](const aiNode *node) {
        if (node == nullptr) {
            return;
        }
        const bool hit = std::strcmp(node->mName.C_Str(), "Cylinder.020") == 0 ||
                         std::strcmp(node->mName.C_Str(), "GEO-Chest_Connector") == 0;
        for (unsigned int i = 0; i < node->mNumMeshes; ++i) {
            const aiMesh *mesh = scene->mMeshes[node->mMeshes[i]];
            if (mesh == nullptr) {
                continue;
            }
            if (hit || std::strcmp(mesh->mName.C_Str(), "Cylinder.020") == 0) {
                sawCyl = true;
                EXPECT_GE(mesh->GetNumUVChannels(), 1u);
                EXPECT_NE(nullptr, mesh->mTextureCoords[0]);
            }
        }
        for (unsigned int c = 0; c < node->mNumChildren; ++c) {
            walk(node->mChildren[c]);
        }
    };
    walk(scene->mRootNode);
    EXPECT_TRUE(sawCyl);
}

TEST(utBlenderImporter, skeletonArmXrayOmitsTypedBonesForBlenderDeform) {
    const char *path = "/usr/src/TestAdnroidNDKSDK/3D-Objekte/formats/blend/5.x/skeleton-arm-xray.blend";
    if (!std::ifstream(path, std::ios::binary)) {
        GTEST_SKIP() << "skeleton-arm-xray.blend not present";
    }
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(path, 0);
    ASSERT_NE(nullptr, scene) << importer.GetErrorString();
    bool sawArmMesh = false;
    for (unsigned int i = 0; i < scene->mNumMeshes; ++i) {
        const aiMesh *mesh = scene->mMeshes[i];
        if (mesh == nullptr) {
            continue;
        }
        const char *name = mesh->mName.C_Str();
        if (std::strstr(name, "Plane.002") == nullptr && std::strstr(name, "Plane.003") == nullptr) {
            continue;
        }
        sawArmMesh = true;
        EXPECT_EQ(0u, mesh->mNumBones);
    }
    EXPECT_TRUE(sawArmMesh);
}
