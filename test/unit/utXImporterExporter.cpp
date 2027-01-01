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
#include <assimp/Importer.hpp>

#include <string>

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

TEST_F(utXImporterExporter, importShorterFileAfterLongerOne) {
    static const std::string head =
            "xof 0303txt 0032\n"
            "Material {\n 1;1;1;1;;\n 1;\n 1;1;1;;\n 1;1;1;;\n TextureFilename {";
    // The longer file has a comment right where the shorter one ends.
    const std::string longFile = head + "// comment\n  \"tex.png\";\n }\n}\nFrame root {\n}\n";
    // The shorter file ends with a single slash, so the texture name is missing.
    const std::string shortFile = head + "/";

    Assimp::Importer fresh;
    EXPECT_EQ(nullptr, fresh.ReadFileFromMemory(shortFile.data(), shortFile.size(), 0, "x"));
    const std::string expectedError = fresh.GetErrorString();
    ASSERT_FALSE(expectedError.empty());

    Assimp::Importer importer;
    ASSERT_NE(nullptr, importer.ReadFileFromMemory(longFile.data(), longFile.size(), 0, "x")) << importer.GetErrorString();
    EXPECT_EQ(nullptr, importer.ReadFileFromMemory(shortFile.data(), shortFile.size(), 0, "x"));
    EXPECT_EQ(expectedError, importer.GetErrorString());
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
