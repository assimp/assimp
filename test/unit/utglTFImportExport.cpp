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
#include <assimp/Importer.hpp>

#include <assimp/commonMetaData.h>
#include <assimp/scene.h>

using namespace Assimp;

class utglTFImportExport : public AbstractImportExportBase {
public:
    bool importerTest() override {
        Assimp::Importer importer;
        const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/glTF/TwoBoxes/TwoBoxes.gltf", aiProcess_ValidateDataStructure);
        return nullptr != scene;
    }
};

TEST_F(utglTFImportExport, importglTFFromFileTest) {
    EXPECT_TRUE(importerTest());
}

TEST_F(utglTFImportExport, importEmissionColorAndTexture) {
    const char gltf[] = R"({
        "asset": {"version": "1.0"},
        "extensionsUsed": ["KHR_materials_common"],
        "scene": "s", "scenes": {"s": {"nodes": ["n"]}}, "nodes": {"n": {"meshes": ["m"]}},
        "meshes": {"m": {"primitives": [
            {"attributes": {"POSITION": "p"}, "mode": 0, "material": "color"},
            {"attributes": {"POSITION": "p"}, "mode": 0, "material": "texture"}
        ]}},
        "buffers": {"b": {"byteLength": 12, "uri": "data:application/octet-stream;base64,AAAAAAAAAAAAAAAA"}},
        "bufferViews": {"v": {"buffer": "b", "byteOffset": 0, "byteLength": 12}},
        "accessors": {"p": {"bufferView": "v", "byteOffset": 0, "componentType": 5126, "count": 1, "type": "VEC3"}},
        "images": {"image": {"uri": "glow.png"}},
        "textures": {"glow": {"source": "image"}},
        "materials": {
            "color": {"values": {"emission": [0.25, 0.5, 0.75, 1]}},
            "texture": {"extensions": {"KHR_materials_common": {
                "technique": "LAMBERT", "values": {"emission": "glow"}
            }}}
        }
    })";
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(gltf, sizeof(gltf) - 1, 0, "gltf");
    ASSERT_NE(nullptr, scene) << importer.GetErrorString();
    ASSERT_EQ(2u, scene->mNumMaterials);
    aiColor4D color;
    ASSERT_EQ(aiReturn_SUCCESS, scene->mMaterials[0]->Get(AI_MATKEY_COLOR_EMISSIVE, color));
    EXPECT_EQ(aiColor4D(0.25f, 0.5f, 0.75f, 1.0f), color);
    aiString path;
    ASSERT_EQ(aiReturn_SUCCESS, scene->mMaterials[1]->GetTexture(aiTextureType_EMISSIVE, 0, &path));
    EXPECT_STREQ("glow.png", path.C_Str());

    std::string embedded(gltf);
    embedded.replace(embedded.find("glow.png"), 8, "data:x;base64,AAAA");
    scene = importer.ReadFileFromMemory(embedded.data(), embedded.size(), 0, "gltf");
    ASSERT_NE(nullptr, scene) << importer.GetErrorString();
    ASSERT_EQ(1u, scene->mNumTextures);
    EXPECT_EQ('\0', scene->mTextures[0]->achFormatHint[0]);
}

TEST_F(utglTFImportExport, rejectImageBufferViewOutOfRange) {
    // The image asks for 8 bytes of a 4 byte buffer. Emission is what reaches it.
    const std::string head = R"({
        "asset": {"version": "1.0"},
        "extensionsUsed": ["KHR_binary_glTF"],
        "scene": "s", "scenes": {"s": {"nodes": ["n"]}}, "nodes": {"n": {"meshes": ["m"]}},
        "meshes": {"m": {"primitives": [{"attributes": {"POSITION": "p"}, "mode": 0, "material": "mat"}]}},
        "buffers": {
            "b": {"byteLength": 12, "uri": "data:application/octet-stream;base64,AAAAAAAAAAAAAAAA"},
            "i": {"byteLength": 4, "uri": "data:application/octet-stream;base64,AAAAAA=="}
        },
        "bufferViews": {
            "v": {"buffer": "b", "byteOffset": 0, "byteLength": 12},
            "iv": )";
    const std::string tail = R"(
        },
        "accessors": {"p": {"bufferView": "v", "byteOffset": 0, "componentType": 5126, "count": 1, "type": "VEC3"}},
        "images": {"image": {"extensions": {"KHR_binary_glTF": {"bufferView": "iv", "mimeType": "image/png"}}}},
        "textures": {"glow": {"source": "image"}},
        "materials": {"mat": {"values": {"emission": "glow"}}}
    })";

    Assimp::Importer importer;
    const std::string inside = head + R"({"buffer": "i", "byteOffset": 0, "byteLength": 4})" + tail;
    const aiScene *scene = importer.ReadFileFromMemory(inside.data(), inside.size(), 0, "gltf");
    ASSERT_NE(nullptr, scene) << importer.GetErrorString();
    ASSERT_EQ(1u, scene->mNumTextures);
    EXPECT_EQ(4u, scene->mTextures[0]->mWidth);

    for (const char *view : { R"({"buffer": "i", "byteOffset": 0, "byteLength": 8})",
                 R"({"buffer": "i", "byteOffset": 5, "byteLength": 1})",
                 R"({"byteOffset": 0, "byteLength": 4})" }) {
        const std::string outside = head + view + tail;
        EXPECT_EQ(nullptr, importer.ReadFileFromMemory(outside.data(), outside.size(), 0, "gltf")) << view;
    }
}

TEST_F(utglTFImportExport, incorrect_vertex_arrays) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/glTF/IncorrectVertexArrays/Cube_v1.gltf",
            aiProcess_ValidateDataStructure);
    EXPECT_NE(nullptr, scene);
    EXPECT_EQ(scene->mMeshes[0]->mNumVertices, 36u);
    EXPECT_EQ(scene->mMeshes[0]->mNumFaces, 12u);
    EXPECT_EQ(scene->mMeshes[1]->mNumVertices, 35u);
    EXPECT_EQ(scene->mMeshes[1]->mNumFaces, 11u);
    EXPECT_EQ(scene->mMeshes[2]->mNumVertices, 36u);
    EXPECT_EQ(scene->mMeshes[2]->mNumFaces, 18u);
    EXPECT_EQ(scene->mMeshes[3]->mNumVertices, 35u);
    EXPECT_EQ(scene->mMeshes[3]->mNumFaces, 17u);
    EXPECT_EQ(scene->mMeshes[4]->mNumVertices, 36u);
    EXPECT_EQ(scene->mMeshes[4]->mNumFaces, 12u);
    EXPECT_EQ(scene->mMeshes[5]->mNumVertices, 35u);
    EXPECT_EQ(scene->mMeshes[5]->mNumFaces, 11u);
    EXPECT_EQ(scene->mMeshes[6]->mNumVertices, 36u);
    EXPECT_EQ(scene->mMeshes[6]->mNumFaces, 18u);
    EXPECT_EQ(scene->mMeshes[7]->mNumVertices, 35u);
    EXPECT_EQ(scene->mMeshes[7]->mNumFaces, 17u);
}

TEST_F(utglTFImportExport, sceneMetadata) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/glTF/TwoBoxes/TwoBoxes.gltf", aiProcess_ValidateDataStructure);
    ASSERT_TRUE(scene);
    ASSERT_TRUE(scene->mMetaData);
    {
        ASSERT_TRUE(scene->mMetaData->HasKey(AI_METADATA_SOURCE_FORMAT));
        aiString format;
        ASSERT_TRUE(scene->mMetaData->Get(AI_METADATA_SOURCE_FORMAT, format));
        ASSERT_EQ(strcmp(format.C_Str(), "glTF Importer"), 0);
    }
    {
        ASSERT_TRUE(scene->mMetaData->HasKey(AI_METADATA_SOURCE_FORMAT_VERSION));
        aiString version;
        ASSERT_TRUE(scene->mMetaData->Get(AI_METADATA_SOURCE_FORMAT_VERSION, version));
        ASSERT_EQ(strcmp(version.C_Str(), "1.0"), 0);
    }
    {
        ASSERT_TRUE(scene->mMetaData->HasKey(AI_METADATA_SOURCE_GENERATOR));
        aiString generator;
        ASSERT_TRUE(scene->mMetaData->Get(AI_METADATA_SOURCE_GENERATOR, generator));
        ASSERT_EQ(strncmp(generator.C_Str(), "collada2gltf", 12), 0);
    }
}

TEST_F(utglTFImportExport, recursive_nodes) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/glTF/RecursiveNodes/RecursiveNodes.gltf", aiProcess_ValidateDataStructure);
    EXPECT_EQ(nullptr, scene);
}

TEST_F(utglTFImportExport, self_referencing_node) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/glTF/RecursiveNodes/SelfReference.gltf", aiProcess_ValidateDataStructure);
    EXPECT_EQ(nullptr, scene);
}
