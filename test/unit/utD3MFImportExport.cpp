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
#include <assimp/scene.h>
#include <assimp/Exporter.hpp>
#include <assimp/Importer.hpp>

#include <cstdio>
#include <string>

#include "AssetLib/3MF/D3MFExporter.h"

class utD3MFImporterExporter : public AbstractImportExportBase {
public:
    bool importerTest() override {
        Assimp::Importer importer;
        const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/3MF/box.3mf", aiProcess_ValidateDataStructure);
        if (nullptr == scene) {
            return false;
        }

        EXPECT_EQ(1u, scene->mNumMeshes);
        aiMesh *mesh = scene->mMeshes[0];
        EXPECT_NE(nullptr, mesh);
        EXPECT_EQ(12u, mesh->mNumFaces);
        EXPECT_EQ(8u, mesh->mNumVertices);

        return (nullptr != scene);
    }

#ifndef ASSIMP_BUILD_NO_EXPORT

    bool exporterTest() override {
        Assimp::Importer importer;
        const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/3MF/box.3mf", 0);

        Assimp::Exporter exporter;
        return AI_SUCCESS == exporter.Export(scene, "3mf", "test.3mf");
    }
#endif // ASSIMP_BUILD_NO_EXPORT
};

TEST_F(utD3MFImporterExporter, import3MFFromFileTest) {
    EXPECT_TRUE(importerTest());
}

TEST_F(utD3MFImporterExporter, importModelMetadata) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/3MF/metadata.3mf", aiProcess_ValidateDataStructure);
    ASSERT_NE(nullptr, scene) << importer.GetErrorString();
    ASSERT_NE(nullptr, scene->mMetaData);

    aiString value;
    ASSERT_TRUE(scene->mMetaData->Get("Title", value));
    EXPECT_STREQ("A & B", value.C_Str());
    ASSERT_TRUE(scene->mMetaData->Get("Designer", value));
    EXPECT_STREQ("Lee & Chen", value.C_Str());
    ASSERT_TRUE(scene->mMetaData->Get("Description", value));
    EXPECT_STREQ("Legacy text", value.C_Str());
}

TEST_F(utD3MFImporterExporter, importMalformedPropertyIndexOob) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/3MF/malformed_property_index_oob.3mf", 0);
    EXPECT_NE(nullptr, scene);
}

// Production extension: build items reference objects in separate model parts via a path
// attribute. Every part here reuses objectid="1", so resources must be scoped per part:
// a flattened global id map would collapse all 17 references into a single mesh.
TEST_F(utD3MFImporterExporter, importProductionBuildItemPaths) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/3MF/cube_gears_prod_req.3mf", aiProcess_ValidateDataStructure);
    ASSERT_NE(nullptr, scene);
    EXPECT_EQ(17u, scene->mNumMeshes);
    ASSERT_NE(nullptr, scene->mRootNode);
    EXPECT_EQ(17u, scene->mRootNode->mNumChildren);
}

// Production extension: a root object's components reference objects in separate model parts.
// partA.model and partB.model both define objectid="1"; correct per-part scoping yields two
// distinct meshes attached under the single build item.
TEST_F(utD3MFImporterExporter, importProductionComponentPaths) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/3MF/production_components.3mf", aiProcess_ValidateDataStructure);
    ASSERT_NE(nullptr, scene);
    EXPECT_EQ(2u, scene->mNumMeshes);
    ASSERT_NE(nullptr, scene->mRootNode);
    EXPECT_EQ(1u, scene->mRootNode->mNumChildren);
}

#ifndef ASSIMP_BUILD_NO_EXPORT

TEST_F(utD3MFImporterExporter, export3MFtoMemTest) {
    //EXPECT_TRUE(exporterTest());
}

TEST_F(utD3MFImporterExporter, roundtrip3MFtoMemTest) {
    /*EXPECT_TRUE(exporterTest());

    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile("test.3mf", 0);
    EXPECT_NE(nullptr, scene));*/
}

TEST_F(utD3MFImporterExporter, exportSkipsNonTriangleFaces) {
    // A line face carries two indices, and the exporter used to read three from
    // every face.
    const std::string obj = "v 0 0 0\nv 1 0 0\nl 1 2\n";
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(obj.data(), obj.size(), 0, "obj");
    ASSERT_NE(nullptr, scene);
    ASSERT_EQ(1u, scene->mNumMeshes);
    ASSERT_EQ(2u, scene->mMeshes[0]->mFaces[0].mNumIndices);

    // The 3MF exporter writes its archive straight to disk, not through the IOSystem.
    Assimp::Exporter exporter;
    EXPECT_EQ(AI_SUCCESS, exporter.Export(scene, "3mf", "non_triangle_faces.3mf"));
    std::remove("non_triangle_faces.3mf");
}

#endif // ASSIMP_BUILD_NO_EXPORT
