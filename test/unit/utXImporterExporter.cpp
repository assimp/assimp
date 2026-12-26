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
#include <array>
#include <assimp/Exporter.hpp>
#include <assimp/Importer.hpp>

using namespace Assimp;

class utXImporterExporter : public AbstractImportExportBase {
public:
    virtual bool importerTest() {
        Assimp::Importer importer;
        const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/X/test.x", aiProcess_ValidateDataStructure);
        return nullptr != scene;
    }
};

TEST_F(utXImporterExporter, importXFromFileTest) {
    EXPECT_TRUE(importerTest());
}

#if !defined(ASSIMP_BUILD_NO_EXPORT) && !defined(ASSIMP_BUILD_NO_X_EXPORTER)
TEST_F(utXImporterExporter, exportMeshMaterial) {
    const std::string triangle =
            "xof 0303txt 0032\n"
            "Mesh Triangle { 3; 0;0;0;, 1;0;0;, 0;1;0;; 1; 3;0,1,2;;\n"
            "MeshMaterialList { 1; 1; 0; Material {\n"
            "0.25;0.5;0.75;0.5;; 16; 1;0;0;; 0;0;1;;\n";
    const char *texture = "TextureFilename { \"color.png\"; }\n";
    const char *uv = "MeshTextureCoords { 3; 0;0;, 1;0;, 0;1;; }\n";

    struct TestCase {
        const char *texture;
        const char *uv;
        bool textured;
        ai_real shininess;
    };
    const std::array<TestCase, 4> cases = { { { texture, "", false, 16.0f }, { "", uv, false, 0.0f },
            { texture, uv, true, 0.5f }, { texture, uv, true, 4000000000.0f } } };
    for (const auto &test : cases) {
        const std::string input = triangle + test.texture + "} }" + test.uv + "}";
        SCOPED_TRACE(input);
        Assimp::Importer importer;
        const aiScene *scene = importer.ReadFileFromMemory(input.data(), input.size(), 0, "x");
        ASSERT_NE(nullptr, scene) << importer.GetErrorString();
        ASSERT_EQ(1u, scene->mNumMaterials);
        ASSERT_EQ(AI_SUCCESS, scene->mMaterials[0]->AddProperty(&test.shininess, 1, AI_MATKEY_SHININESS));
        if (test.textured) {
            const ai_real opacity = 0.25f;
            ASSERT_EQ(AI_SUCCESS, scene->mMaterials[0]->AddProperty(&opacity, 1, AI_MATKEY_OPACITY));
        }

        Assimp::Exporter exporter;
        const aiExportDataBlob *blob = exporter.ExportToBlob(scene, "x");
        ASSERT_NE(nullptr, blob) << exporter.GetErrorString();
        const std::string output(static_cast<const char *>(blob->data), blob->size);
        EXPECT_EQ(test.textured, output.find("TextureFilename") != std::string::npos);

        const aiScene *result = importer.ReadFileFromMemory(blob->data, blob->size, 0, "x");
        ASSERT_NE(nullptr, result) << importer.GetErrorString();
        ASSERT_EQ(1u, result->mNumMaterials);
        const aiMaterial *material = result->mMaterials[0];
        aiColor4D diffuse;
        aiColor3D specular;
        aiColor3D emissive;
        ai_real power = 0;
        ASSERT_EQ(AI_SUCCESS, material->Get(AI_MATKEY_COLOR_DIFFUSE, diffuse));
        EXPECT_EQ(aiColor4D(0.25f, 0.5f, 0.75f, test.textured ? 0.25f : 0.5f), diffuse);
        ASSERT_EQ(AI_SUCCESS, material->Get(AI_MATKEY_SHININESS, power));
        EXPECT_FLOAT_EQ(test.shininess, power);
        int shading = 0;
        ASSERT_EQ(AI_SUCCESS, material->Get(AI_MATKEY_SHADING_MODEL, shading));
        EXPECT_EQ(test.shininess == 0.0f ? aiShadingMode_Gouraud : aiShadingMode_Phong, shading);
        ASSERT_EQ(AI_SUCCESS, material->Get(AI_MATKEY_COLOR_SPECULAR, specular));
        EXPECT_EQ(aiColor3D(1, 0, 0), specular);
        ASSERT_EQ(AI_SUCCESS, material->Get(AI_MATKEY_COLOR_EMISSIVE, emissive));
        EXPECT_EQ(aiColor3D(0, 0, 1), emissive);
        if (test.textured) {
            aiString path;
            ASSERT_EQ(AI_SUCCESS, material->GetTexture(aiTextureType_DIFFUSE, 0, &path));
            EXPECT_STREQ("color.png", path.C_Str());
        }
    }
}
#endif

TEST_F(utXImporterExporter, heap_overflow_in_tokenizer) {
    Assimp::Importer importer;
    EXPECT_NO_THROW(importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/X/OV_GetNextToken", 0));
}

TEST_F(utXImporterExporter, skinweights_vertex_index_out_of_range) {
    Assimp::Importer importer;
    EXPECT_NO_THROW(importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/X/malformed_skinweights_oob.x", 0));
}

TEST_F(utXImporterExporter, fvf_texcoord_index_out_of_range) {
    Assimp::Importer importer;
    EXPECT_NO_THROW(importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/X/malformed_fvf_texcoord_oob.x", 0));
}

TEST_F(utXImporterExporter, frame_name_longer_than_aistring) {
    const std::string longName(2 * AI_MAXLEN, 'a');
    const std::string text = "xof 0303txt 0032\nFrame " + longName + " {\n}\n";

    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(text.data(), text.size(), 0, "x");
    ASSERT_NE(nullptr, scene);
    ASSERT_NE(nullptr, scene->mRootNode);
    EXPECT_EQ(static_cast<ai_uint32>(AI_MAXLEN - 1), scene->mRootNode->mName.length);
}

TEST(utXImporter, importAnimTest) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/X/anim_test.x", aiProcess_ValidateDataStructure);
    ASSERT_NE(nullptr, scene);
}

TEST(utXImporter, importBCNEpileptic) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/X/BCN_Epileptic.X", aiProcess_ValidateDataStructure);
    ASSERT_NE(nullptr, scene);
}

TEST(utXImporter, importFromTrueSpaceBin32) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/X/fromtruespace_bin32.x", aiProcess_ValidateDataStructure);
    ASSERT_NE(nullptr, scene);
}

TEST(utXImporter, import_kwxport_test_cubewithvcolors) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/X/kwxport_test_cubewithvcolors.x", aiProcess_ValidateDataStructure);
    ASSERT_NE(nullptr, scene);
}

TEST(utXImporter, importTestCubeBinary) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/X/test_cube_binary.x", aiProcess_ValidateDataStructure);
    ASSERT_NE(nullptr, scene);
}

TEST(utXImporter, importTestCubeCompressed) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/X/test_cube_compressed.x", aiProcess_ValidateDataStructure);
    ASSERT_NE(nullptr, scene);
}

TEST(utXImporter, importTestCubeText) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/X/test_cube_text.x", aiProcess_ValidateDataStructure);
    ASSERT_NE(nullptr, scene);
}

TEST(utXImporter, importTestWuson) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/X/Testwuson.X", aiProcess_ValidateDataStructure);
    ASSERT_NE(nullptr, scene);
}

TEST(utXImporter, TestFormatDetection) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/X/TestFormatDetection", aiProcess_ValidateDataStructure);
    ASSERT_NE(nullptr, scene);
}

TEST(utXImporter, importDwarf) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_NONBSD_DIR "/X/dwarf.x", aiProcess_ValidateDataStructure);
    ASSERT_NE(nullptr, scene);
}
