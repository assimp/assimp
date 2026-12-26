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

#include "AbstractImportExportBase.h"
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <assimp/Importer.hpp>

#include "MDL/MDLHL1TestFiles.h"

using namespace Assimp;

class utMDLImporter : public AbstractImportExportBase {
public:
    virtual bool importerTest() {

        Assimp::Importer importer;
        importerTest_HL1(&importer);

        // Add further MDL tests...

        return true;
    }

private:
    void importerTest_HL1(Assimp::Importer *const importer) {
        const aiScene *scene = importer->ReadFile(MDL_HL1_FILE_MAN, 0);
        EXPECT_NE(nullptr, scene);

        // Test that the importer can directly load an HL1 MDL external texture file.
        scene = importer->ReadFile(ASSIMP_TEST_MDL_HL1_MODELS_DIR "manT.mdl", aiProcess_ValidateDataStructure);
        EXPECT_NE(nullptr, scene);
        EXPECT_NE(0u, scene->mNumTextures);
        EXPECT_NE(0u, scene->mNumMaterials);
    }
};

TEST_F(utMDLImporter, importMDLFromFileTest) {
    EXPECT_TRUE(importerTest());
}

#ifndef ASSIMP_BUILD_NO_MDL_IMPORTER
// Regression test for OSS-Fuzz issue #6793:
// CreateTextureARGB8_3DGS_MDL3() computed skinwidth * skinheight as signed int32,
// triggering UBSan integer-overflow when the product exceeds INT32_MAX.
// After the fix the importer rejects the file before reaching the multiply.
TEST_F(utMDLImporter, Quake1MDL3SkinDimensionOverflow) {
    // Minimal Quake 1 MDL (ident="IDPO", version=6) with a group-skin whose
    // skinwidth * skinheight = 50000 * 43000 = 2,150,000,000 > INT32_MAX.
    // The importer must reject the file (return nullptr) rather than causing a
    // signed-integer overflow UBSan crash.
    static const unsigned char kMalformedMDL3[] = {
        // Header: ident="IDPO"
        0x49, 0x44, 0x50, 0x4F,
        // version=6
        0x06, 0x00, 0x00, 0x00,
        // scale[3]=1.0,1.0,1.0
        0x00, 0x00, 0x80, 0x3F, 0x00, 0x00, 0x80, 0x3F, 0x00, 0x00, 0x80, 0x3F,
        // translate[3]=0.0,0.0,0.0
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        // boundingradius=1.0
        0x00, 0x00, 0x80, 0x3F,
        // vEyePos[3]=0.0,0.0,0.0
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        // num_skins=1, skinwidth=50000 (0xC350), skinheight=43000 (0xA7F8)
        0x01, 0x00, 0x00, 0x00, 0x50, 0xC3, 0x00, 0x00, 0xF8, 0xA7, 0x00, 0x00,
        // num_verts=3, num_tris=1, num_frames=1, synctype=0, flags=0
        0x03, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        // Skin data: group=1 (group skin), nb=1 (one image)
        0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00,
        // 1 float of group skin timing, then pixel stub (all zeros)
        0xCD, 0xCC, 0xCC, 0x3D, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00
    };
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(
        kMalformedMDL3, sizeof(kMalformedMDL3), 0, "mdl");
    EXPECT_EQ(nullptr, scene);
}

// Regression test for issue #7209:
// ValidateHeader_3DGS_MDL7() did not validate mainvertex_stc_size, so a value
// of 0 passed the vertex table bounds check and let ReadFaces_3DGS_MDL7 read
// past the end of the file buffer.
TEST_F(utMDLImporter, MDL7InvalidMainVertexSizeRejected) {
    // Minimal MDL7 header with valid fixed struct sizes and
    // mainvertex_stc_size = 0 (only 16 and 26 are supported layouts).
    // Padded past the minimum file size check in MDLImporter::InternReadFile.
    static const unsigned char kMalformedMDL7Header[] = {
        // ident = "MDL7"
        0x4D, 0x44, 0x4C, 0x37,
        // version = 0, bones_num = 0, groups_num = 1
        0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00,
        0x01, 0x00, 0x00, 0x00,
        // data_size = 48, entlump_size = 0, medlump_size = 0
        0x30, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00,
        // bone_stc_size = 0, skin_stc_size = 28, colorvalue_stc_size = 16
        0x00, 0x00,
        0x1C, 0x00,
        0x10, 0x00,
        // material_stc_size = 0, skinpoint_stc_size = 8, triangle_stc_size = 0
        0x00, 0x00,
        0x08, 0x00,
        0x00, 0x00,
        // mainvertex_stc_size = 0 (invalid), framevertex_stc_size = 16
        0x00, 0x00,
        0x10, 0x00,
        // bonetrans_stc_size = 0, frame_stc_size = 0
        0x00, 0x00,
        0x00, 0x00
    };
    std::vector<unsigned char> buffer(256, 0);
    std::copy(std::begin(kMalformedMDL7Header), std::end(kMalformedMDL7Header), buffer.begin());
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(
            buffer.data(), buffer.size(), 0, "mdl");
    EXPECT_EQ(nullptr, scene);
    EXPECT_NE(std::string(importer.GetErrorString()).find("Unsupported mainvertex_stc_size"),
            std::string::npos);

    // Existing valid MDL7 test assets must continue to load.
    EXPECT_NE(nullptr, importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/MDL/MDL7 (3DGS A7)/PhosphoricAcid_MDl7.mdl", 0));
    EXPECT_NE(nullptr, importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/MDL/MDL7 (3DGS A7)/Sphere_DiffPinkBlueSpec_Alpha90.mdl", 0));
}

TEST_F(utMDLImporter, MDL7InvalidFrameVertexSizeRejected) {
    static const unsigned char kMalformedMDL7Header[] = {
        // ident = "MDL7"
        0x4D, 0x44, 0x4C, 0x37,
        // version = 0, bones_num = 0, groups_num = 1
        0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00,
        0x01, 0x00, 0x00, 0x00,
        // data_size = 48, entlump_size = 0, medlump_size = 0
        0x30, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00,
        // bone_stc_size = 0, skin_stc_size = 28, colorvalue_stc_size = 16
        0x00, 0x00,
        0x1C, 0x00,
        0x10, 0x00,
        // material_stc_size = 0, skinpoint_stc_size = 8, triangle_stc_size = 0
        0x00, 0x00,
        0x08, 0x00,
        0x00, 0x00,
        // mainvertex_stc_size = 26, framevertex_stc_size = 0 (invalid)
        0x1A, 0x00,
        0x00, 0x00,
        // bonetrans_stc_size = 0, frame_stc_size = 0
        0x00, 0x00,
        0x00, 0x00
    };
    std::vector<unsigned char> buffer(256, 0);
    std::copy(std::begin(kMalformedMDL7Header), std::end(kMalformedMDL7Header), buffer.begin());
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(
            buffer.data(), buffer.size(), 0, "mdl");
    EXPECT_EQ(nullptr, scene);
    EXPECT_NE(std::string(importer.GetErrorString()).find("Unsupported framevertex_stc_size"),
            std::string::npos);
}

TEST_F(utMDLImporter, MDL7MixedVertexAndFrameStrideUsesFrameLayout) {
    // Build a minimal MDL7 file whose end is exactly the end of one 16-byte
    // frame vertex while mainvertex_stc_size is 26. ProcessFrames_3DGS_MDL7
    // must decode normals using framevertex_stc_size (MD2 table) rather than
    // reading 10 bytes past the end of the buffer as float normals.
    auto appendU16 = [](std::vector<unsigned char> &out, uint16_t v) {
        out.push_back(static_cast<unsigned char>(v & 0xFF));
        out.push_back(static_cast<unsigned char>((v >> 8) & 0xFF));
    };
    auto appendU32 = [](std::vector<unsigned char> &out, uint32_t v) {
        out.push_back(static_cast<unsigned char>(v & 0xFF));
        out.push_back(static_cast<unsigned char>((v >> 8) & 0xFF));
        out.push_back(static_cast<unsigned char>((v >> 16) & 0xFF));
        out.push_back(static_cast<unsigned char>((v >> 24) & 0xFF));
    };
    auto appendF32 = [&appendU32](std::vector<unsigned char> &out, float f) {
        uint32_t u = 0;
        std::memcpy(&u, &f, sizeof(u));
        appendU32(out, u);
    };

    constexpr uint32_t kHeaderSize = 48;
    constexpr uint32_t kGroupSize = 44;
    constexpr uint16_t kTriSize = 16; // AI_MDL7_TRIANGLE_STD_SIZE_ONE_UV_WITH_MATINDEX
    constexpr uint16_t kMainVertSize = 26;
    constexpr uint16_t kFrameVertSize = 16;
    constexpr uint16_t kFrameSize = 24;
    constexpr uint32_t kTotalSize = kHeaderSize + kGroupSize + kTriSize + 3 * kMainVertSize + kFrameSize + kFrameVertSize;

    std::vector<unsigned char> buf;
    buf.reserve(kTotalSize);

    // Header_MDL7 (48 bytes)
    buf.push_back('M');
    buf.push_back('D');
    buf.push_back('L');
    buf.push_back('7');
    appendU32(buf, 0);          // version
    appendU32(buf, 0);          // bones_num
    appendU32(buf, 1);          // groups_num
    appendU32(buf, kTotalSize); // data_size
    appendU32(buf, 0);          // entlump_size
    appendU32(buf, 0);          // medlump_size
    appendU16(buf, 0);          // bone_stc_size
    appendU16(buf, 28);         // skin_stc_size
    appendU16(buf, 16);         // colorvalue_stc_size
    appendU16(buf, 0);          // material_stc_size
    appendU16(buf, 8);          // skinpoint_stc_size
    appendU16(buf, kTriSize);   // triangle_stc_size
    appendU16(buf, kMainVertSize);
    appendU16(buf, kFrameVertSize);
    appendU16(buf, 0);          // bonetrans_stc_size
    appendU16(buf, kFrameSize); // frame_stc_size

    // Group_MDL7 (44 bytes)
    buf.push_back(1);           // typ = triangle mesh
    buf.push_back(0);           // deformers
    buf.push_back(0);           // max_weights
    buf.push_back(0);           // _unused_
    appendU32(buf, kTotalSize - kHeaderSize); // groupdata_size
    buf.resize(buf.size() + 16, 0);           // name
    appendU32(buf, 0);          // numskins
    appendU32(buf, 0);          // num_stpts
    appendU32(buf, 1);          // numtris
    appendU32(buf, 3);          // numverts
    appendU32(buf, 1);          // numframes

    // Triangle_MDL7 (16 bytes): vertex indices 0, 1, 2
    appendU16(buf, 0);
    appendU16(buf, 1);
    appendU16(buf, 2);
    buf.resize(buf.size() + 10, 0);

    // 3 main vertices (26 bytes each, zeroed)
    buf.resize(buf.size() + 3 * kMainVertSize, 0);

    // Frame_MDL7 (24 bytes)
    buf.resize(buf.size() + 16, 0); // frame_name
    appendU32(buf, 1);              // vertices_count
    appendU32(buf, 0);              // transmatrix_count

    // 1 frame vertex (16 bytes): replace vertex 0 with position (5, 0, 0), norm162index = 0
    appendF32(buf, 5.0f);
    appendF32(buf, 0.0f);
    appendF32(buf, 0.0f);
    appendU16(buf, 0);              // vertindex = 0
    buf.push_back(0);               // norm162index = 0
    buf.push_back(0);               // padding to 16 bytes

    ASSERT_EQ(kTotalSize, buf.size());

    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(buf.data(), buf.size(), 0, "mdl");
    ASSERT_NE(nullptr, scene);
    ASSERT_EQ(1u, scene->mNumMeshes);
    const aiMesh *mesh = scene->mMeshes[0];
    ASSERT_NE(nullptr, mesh->mNormals);
    bool foundReplacedVertex = false;
    for (unsigned int i = 0; i < mesh->mNumVertices; ++i) {
        if (std::fabs(mesh->mVertices[i].x - 5.0f) < 1e-4f) {
            foundReplacedVertex = true;
            // MD2 normal table entry 0 is (-0.525731, 0.0, 0.850651).
            EXPECT_NEAR(mesh->mNormals[i].x, -0.525731f, 1e-4f);
            EXPECT_NEAR(mesh->mNormals[i].y, 0.0f, 1e-4f);
            EXPECT_NEAR(mesh->mNormals[i].z, 0.850651f, 1e-4f);
        }
    }
    EXPECT_TRUE(foundReplacedVertex);
}
#endif // ASSIMP_BUILD_NO_MDL_IMPORTER
