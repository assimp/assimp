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
#include "AssetLib/HMP/HMPFileData.h"

#include <cstring>
#include <vector>

using namespace Assimp;

class utHMPImportExport : public AbstractImportExportBase {
public:
    virtual bool importerTest() {
        Assimp::Importer importer;
        const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/HMP/terrain.hmp", aiProcess_ValidateDataStructure);
        return nullptr != scene;
    }
};

TEST_F(utHMPImportExport, importHMPFromFileTest) {
    EXPECT_TRUE(importerTest());
}

TEST_F(utHMPImportExport, rejectsUnterminatedExternalTextureName) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(
            ASSIMP_TEST_MODELS_DIR "/HMP/invalid_external_texture_name.hmp",
            aiProcess_ValidateDataStructure);

    EXPECT_EQ(nullptr, scene);
    EXPECT_STREQ("Invalid MDL file. External texture path is not null-terminated.", importer.GetErrorString());
}

namespace {

std::vector<uint8_t> makeOversizedGridHMP(const char *magic) {
    constexpr int32_t numverts = 16777219;
    constexpr size_t vertexCountInFile = 16777220;
    std::vector<uint8_t> data(120 + sizeof(HMP::Vertex_HMP7) * vertexCountInFile, 0);
    auto *header = reinterpret_cast<HMP::Header_HMP5 *>(data.data());
    std::memcpy(header->ident, magic, sizeof(header->ident));
    header->ftrisize_x = 1.0f;
    header->ftrisize_y = 1.0f;
    header->fnumverts_x = 1.0f;
    header->numverts = numverts;
    header->numframes = 1;
    return data;
}

} // namespace

TEST_F(utHMPImportExport, rejectsOversizedHMP5Grid) {
    const std::vector<uint8_t> data = makeOversizedGridHMP("HMP5");
    Assimp::Importer importer;
    EXPECT_EQ(nullptr, importer.ReadFileFromMemory(data.data(), data.size(), 0, "hmp"));
    EXPECT_NE(nullptr, strstr(importer.GetErrorString(), "HMP grid dimensions exceed the number of vertices"));
}

TEST_F(utHMPImportExport, rejectsOversizedHMP7Grid) {
    const std::vector<uint8_t> data = makeOversizedGridHMP("HMP7");
    Assimp::Importer importer;
    EXPECT_EQ(nullptr, importer.ReadFileFromMemory(data.data(), data.size(), 0, "hmp"));
    EXPECT_NE(nullptr, strstr(importer.GetErrorString(), "HMP grid dimensions exceed the number of vertices"));
}

TEST_F(utHMPImportExport, rejectsTruncatedHMPWithHugeVertexCount) {
    // Header only: claims ~2^31 vertices but carries no vertex data.
    for (const char *magic : { "HMP5", "HMP7" }) {
        std::vector<uint8_t> data(120, 0);
        auto *header = reinterpret_cast<HMP::Header_HMP5 *>(data.data());
        std::memcpy(header->ident, magic, sizeof(header->ident));
        header->ftrisize_x = 1.0f;
        header->ftrisize_y = 1.0f;
        header->fnumverts_x = 1.0f;
        header->numverts = 2147483520;
        header->numframes = 1;

        Assimp::Importer importer;
        EXPECT_EQ(nullptr, importer.ReadFileFromMemory(data.data(), data.size(), 0, "hmp"));
        EXPECT_NE(nullptr, strstr(importer.GetErrorString(), "HMP file is too small to contain all vertices"));
    }
}
