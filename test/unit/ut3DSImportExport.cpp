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

#include <assimp/postprocess.h>
#include <assimp/config.h>
#include <assimp/Importer.hpp>
#include <assimp/scene.h>

using namespace Assimp;

class ut3DSImportExport : public AbstractImportExportBase {
public:
    bool importerTest() override {
        Assimp::Importer importer;
        const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/3DS/fels.3ds", aiProcess_ValidateDataStructure);
#ifndef ASSIMP_BUILD_NO_3DS_IMPORTER
        return nullptr != scene;
#else
        return nullptr == scene;
#endif // ASSIMP_BUILD_NO_3DS_IMPORTER
    }
};

#ifndef ASSIMP_BUILD_NO_3DS_IMPORTER
TEST_F(ut3DSImportExport, smoothingUsesOriginalVertexIndices) {
    Importer importer;
    // Reuse the importer across its default, opt-in and explicitly disabled modes.
    for (const int mode : { -1, 1, 0 }) {
        SCOPED_TRACE(mode);
        if (mode >= 0) {
            importer.SetPropertyBool(AI_CONFIG_IMPORT_3DS_SMOOTHING_USE_SOURCE_VERTEX_INDICES, mode == 1);
        }
        const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/3DS/smoothing_topology.3ds", aiProcess_ValidateDataStructure);
        ASSERT_NE(nullptr, scene) << importer.GetErrorString();
        ASSERT_EQ(1u, scene->mNumMeshes);
        const aiMesh *mesh = scene->mMeshes[0];
        ASSERT_EQ(6u, mesh->mNumFaces);
        ASSERT_TRUE(mesh->HasNormals());

        // Three right-angle hinges: split indices, shared indices, and disjoint masks.
        const aiVector3D z(0, 0, 1), y(0, 1, 0);
        const aiVector3D smooth = aiVector3D(0, 1, 1).Normalize();
        for (unsigned int face = 0; face < mesh->mNumFaces; ++face) {
            const bool smoothHinge = face / 2 == 1 || (mode != 1 && face / 2 == 0);
            const aiFace &triangle = mesh->mFaces[face];
            ASSERT_EQ(3u, triangle.mNumIndices);
            for (unsigned int corner = 0; corner < 3; ++corner) {
                const auto &expected = smoothHinge && corner < 2 ? smooth : (face % 2 == 0 ? z : y);
                EXPECT_TRUE(mesh->mNormals[triangle.mIndices[corner]].Equal(expected, static_cast<ai_real>(1e-5)))
                        << "face " << face << ", corner " << corner;
            }
        }
    }
}

TEST_F(ut3DSImportExport, smoothingRespectsUvSeamsAndUngroupedFallback) {
    Importer importer;
    for (const int mode : { -1, 1, 0 }) {
        SCOPED_TRACE(mode);
        if (mode >= 0) {
            importer.SetPropertyBool(AI_CONFIG_IMPORT_3DS_SMOOTHING_USE_SOURCE_VERTEX_INDICES, mode == 1);
        }
        const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/3DS/smoothing_uv_seam.3ds", aiProcess_ValidateDataStructure);
        ASSERT_NE(nullptr, scene) << importer.GetErrorString();
        ASSERT_EQ(3u, scene->mNumMeshes);

        // Three identical eight-sided cylindrical strips: nonzero groups, no list,
        // and an explicit all-zero list, respectively. U=0 and U=1 are different
        // source vertices at the same position.
        // The outward normals of the octagon's eight equal-area side panels
        // are at 22.5, 67.5, ... degrees in the XY plane.
        constexpr ai_real c = static_cast<ai_real>(0.9238795);
        constexpr ai_real s = static_cast<ai_real>(0.3826834);
        const aiVector3D panelNormals[] = {
            { c, s, 0 }, { s, c, 0 }, { -s, c, 0 }, { -c, s, 0 },
            { -c, -s, 0 }, { -s, -c, 0 }, { s, -c, 0 }, { c, -s, 0 }
        };
        const aiVector3D &positive = panelNormals[0];
        const aiVector3D &negative = panelNormals[7];
        // The triangulation contributes two faces from one side and one from the other.
        const aiVector3D bottom = (positive + negative + negative).Normalize();
        const aiVector3D top = (positive + positive + negative).Normalize();
        constexpr ai_real tolerance = static_cast<ai_real>(1e-5);

        const aiMesh *grouped = scene->mMeshes[0];
        for (unsigned int m = 0; m < scene->mNumMeshes; ++m) {
            const aiMesh *mesh = scene->mMeshes[m];
            ASSERT_EQ(16u, mesh->mNumFaces);
            ASSERT_EQ(48u, mesh->mNumVertices);
            ASSERT_TRUE(mesh->HasNormals());
            ASSERT_TRUE(mesh->HasTextureCoords(0));
            unsigned int seamCorners = 0;
            for (unsigned int v = 0; v < mesh->mNumVertices; ++v) {
                const aiVector3D &uv = mesh->mTextureCoords[0][v];
                EXPECT_TRUE(uv.Equal(grouped->mTextureCoords[0][v], tolerance));
                EXPECT_TRUE(mesh->mVertices[v].Equal(grouped->mVertices[v], tolerance));

                if (uv.x == 0 || uv.x == 1) {
                    ++seamCorners;
                    const auto &expected = m == 0 && mode == 1 ? (uv.x == 0 ? positive : negative) : (uv.y == 0 ? bottom : top);
                    EXPECT_TRUE(mesh->mNormals[v].Equal(expected, tolerance)) << "mesh " << m << ", corner " << v;
                } else {
                    // At ring index i, the bottom corner belongs to two triangles
                    // in panel i-1 and one in panel i; the top corner is the reverse.
                    ASSERT_GT(uv.x, 0);
                    ASSERT_LT(uv.x, 1);
                    const unsigned int i = static_cast<unsigned int>(uv.x * 8);
                    ASSERT_GT(i, 0u);
                    ASSERT_LT(i, 8u);
                    ASSERT_EQ(uv.x, static_cast<ai_real>(i) / 8);
                    ASSERT_TRUE(uv.y == 0 || uv.y == 1);
                    const aiVector3D &previous = panelNormals[i - 1];
                    const aiVector3D &next = panelNormals[i];
                    const aiVector3D expected = (uv.y == 0 ? previous + previous + next : previous + next + next).Normalize();
                    EXPECT_TRUE(mesh->mNormals[v].Equal(expected, tolerance)) << "mesh " << m << ", corner " << v;
                    // The topology change is confined to duplicated seam vertices.
                    EXPECT_TRUE(mesh->mNormals[v].Equal(grouped->mNormals[v], tolerance));
                }
            }
            EXPECT_EQ(6u, seamCorners);
        }
    }
}

TEST_F(ut3DSImportExport, smoothingPreservesExistingMaskMatching) {
    Importer importer;
    // In each mesh, all faces share one source vertex and have orthogonal
    // unit face normals. The mask permutations vary which face bridges the
    // other two, using either overlapping bits or the historical zero wildcard.
    // The bridge indices follow the fixture's lexicographic permutations of
    // (1, 2, 3), then (0, 1, 2). These expected normals intentionally lock the
    // legacy positional importer's order-dependent write-back behavior in both
    // modes, rather than asserting general 3DS smoothing-group semantics.
    const unsigned int bridge[] = { 2, 1, 2, 1, 0, 0, 0, 0, 1, 2, 1, 2 };
    const aiVector3D axis[] = { aiVector3D(0, 0, 1), aiVector3D(0, 1, 0), aiVector3D(1, 0, 0) };
    constexpr ai_real tolerance = static_cast<ai_real>(1e-5);
    for (const bool useIndices : { false, true }) {
        SCOPED_TRACE(useIndices);
        importer.SetPropertyBool(AI_CONFIG_IMPORT_3DS_SMOOTHING_USE_SOURCE_VERTEX_INDICES, useIndices);
        const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/3DS/smoothing_group_masks.3ds", aiProcess_ValidateDataStructure);
        ASSERT_NE(nullptr, scene) << importer.GetErrorString();
        ASSERT_EQ(12u, scene->mNumMeshes);
        for (unsigned int m = 0; m < scene->mNumMeshes; ++m) {
            SCOPED_TRACE(m);
            const aiMesh *mesh = scene->mMeshes[m];
            ASSERT_TRUE(mesh->HasNormals());
            ASSERT_EQ(3u, mesh->mNumFaces);
            for (unsigned int f = 0; f < mesh->mNumFaces; ++f) {
                const aiFace &face = mesh->mFaces[f];
                ASSERT_EQ(3u, face.mNumIndices);
                for (unsigned int c = 0; c < face.mNumIndices; ++c) {
                    aiVector3D expected = axis[f];
                    if (c == 0) {
                        if (bridge[m] == 0) {
                            expected = (axis[0] + axis[1] + axis[2]).Normalize();
                        } else if (f == 0) {
                            expected = (axis[0] + axis[bridge[m]]).Normalize();
                        } else {
                            expected = (axis[1] + axis[2]).Normalize();
                        }
                    }
                    EXPECT_TRUE(mesh->mNormals[face.mIndices[c]].Equal(expected, tolerance))
                            << "face " << f << ", corner " << c;
                }
            }
        }
    }
}

TEST_F(ut3DSImportExport, smoothingPreservesAreaWeightedNormals) {
    Importer importer;
    // The two triangles share source indices 0 and 1 and have the same
    // smoothing mask. Their cross products are +Z and 3 * +Y, so averaging
    // unit normals instead would produce a different direction at the hinge.
    const aiVector3D shared = aiVector3D(0, 3, 1).Normalize();
    const aiVector3D axis[] = { aiVector3D(0, 0, 1), aiVector3D(0, 1, 0) };
    constexpr ai_real tolerance = static_cast<ai_real>(1e-5);
    for (const bool useIndices : { false, true }) {
        SCOPED_TRACE(useIndices);
        importer.SetPropertyBool(AI_CONFIG_IMPORT_3DS_SMOOTHING_USE_SOURCE_VERTEX_INDICES, useIndices);
        const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/3DS/smoothing_area_weights.3ds", aiProcess_ValidateDataStructure);
        ASSERT_NE(nullptr, scene) << importer.GetErrorString();
        ASSERT_EQ(1u, scene->mNumMeshes);
        const aiMesh *mesh = scene->mMeshes[0];
        ASSERT_EQ(2u, mesh->mNumFaces);
        ASSERT_EQ(6u, mesh->mNumVertices);
        ASSERT_TRUE(mesh->HasNormals());
        for (unsigned int f = 0; f < mesh->mNumFaces; ++f) {
            const aiFace &face = mesh->mFaces[f];
            ASSERT_EQ(3u, face.mNumIndices);
            for (unsigned int corner = 0; corner < face.mNumIndices; ++corner) {
                const aiVector3D &expected = corner < 2 ? shared : axis[f];
                EXPECT_TRUE(mesh->mNormals[face.mIndices[corner]].Equal(expected, tolerance))
                        << "face " << f << ", corner " << corner;
            }
        }
    }
}
#endif

TEST_F(ut3DSImportExport, import3DSFromFileTest) {
    EXPECT_TRUE(importerTest());
}

TEST_F(ut3DSImportExport, import3DSformatdetection) {
    ::Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/3DS/testFormatDetection", aiProcess_ValidateDataStructure);

    EXPECT_NE(nullptr, scene);
}


TEST_F(ut3DSImportExport, importCameraRollAnim) {
    ::Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/3DS/CameraRollAnim.3ds", aiProcess_ValidateDataStructure);

    EXPECT_NE(nullptr, scene);
}


TEST_F(ut3DSImportExport, importCameraRollAnimWithChildObject) {
    ::Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/3DS/CameraRollAnimWithChildObject.3ds", aiProcess_ValidateDataStructure);

    EXPECT_NE(nullptr, scene);
}


TEST_F(ut3DSImportExport, importCubesWithAlpha) {
    ::Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/3DS/cubes_with_alpha.3DS", aiProcess_ValidateDataStructure);

    EXPECT_NE(nullptr, scene);
}


TEST_F(ut3DSImportExport, importCubeWithDiffuseTexture) {
    ::Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/3DS/cube_with_diffuse_texture.3DS", aiProcess_ValidateDataStructure);

    EXPECT_NE(nullptr, scene);
}


TEST_F(ut3DSImportExport, importCubeWithSpecularTexture) {
    ::Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/3DS/cube_with_specular_texture.3DS", aiProcess_ValidateDataStructure);

    EXPECT_NE(nullptr, scene);
}


TEST_F(ut3DSImportExport, importRotatingCube) {
    ::Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/3DS/RotatingCube.3DS", aiProcess_ValidateDataStructure);

    EXPECT_NE(nullptr, scene);
}


TEST_F(ut3DSImportExport, importTargetCameraAnim) {
    ::Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/3DS/TargetCameraAnim.3ds", aiProcess_ValidateDataStructure);

    EXPECT_NE(nullptr, scene);
}


TEST_F(ut3DSImportExport, importTest1) {
    ::Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/3DS/test1.3ds", aiProcess_ValidateDataStructure);

    EXPECT_NE(nullptr, scene);
}


TEST_F(ut3DSImportExport, importCartWheel) {
    ::Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_NONBSD_DIR "/3DS/cart_wheel.3DS", aiProcess_ValidateDataStructure);

    EXPECT_NE(nullptr, scene);
}


TEST_F(ut3DSImportExport, importGranate) {
    ::Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_NONBSD_DIR "/3DS/Granate.3DS", aiProcess_ValidateDataStructure);

    EXPECT_NE(nullptr, scene);
}


TEST_F(ut3DSImportExport, importJeep1) {
    ::Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_NONBSD_DIR "/3DS/jeep1.3ds", aiProcess_ValidateDataStructure);

    EXPECT_NE(nullptr, scene);
}


TEST_F(ut3DSImportExport, importMarRifle) {
    ::Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_NONBSD_DIR "/3DS/mar_rifle.3ds", aiProcess_ValidateDataStructure);

    EXPECT_NE(nullptr, scene);
}


TEST_F(ut3DSImportExport, importMp5Sil) {
    ::Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_NONBSD_DIR "/3DS/mp5_sil.3ds", aiProcess_ValidateDataStructure);

    EXPECT_NE(nullptr, scene);
}


TEST_F(ut3DSImportExport, importPyramob) {
    ::Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_NONBSD_DIR "/3DS/pyramob.3DS", aiProcess_ValidateDataStructure);

    EXPECT_NE(nullptr, scene);
}
