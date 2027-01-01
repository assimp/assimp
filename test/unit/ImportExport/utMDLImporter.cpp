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

// Regression test for issue #6632:
// AddBonesToNodeGraph_3DGS_MDL7() incremented apcBones in the loop and passed
// the shifted pointer to recursive calls, reading past the end of the bone array
// when recursing into children.
TEST_F(utMDLImporter, MDL7BoneHierarchyNoOOB) {
    constexpr size_t kHeaderSize = 48;
    constexpr size_t kBoneSize = 36; // AI_MDL7_BONE_STRUCT_SIZE__NAME_IS_20_CHARS
    constexpr size_t kGroupSize = 44;
    constexpr size_t kTotalSize = kHeaderSize + 2 * kBoneSize + kGroupSize;

    std::vector<uint8_t> buf(kTotalSize, 0);
    auto writeU16 = [&buf](size_t off, uint16_t v) {
        buf[off] = static_cast<uint8_t>(v & 0xFF);
        buf[off + 1] = static_cast<uint8_t>((v >> 8) & 0xFF);
    };
    auto writeU32 = [&buf](size_t off, uint32_t v) {
        buf[off] = static_cast<uint8_t>(v & 0xFF);
        buf[off + 1] = static_cast<uint8_t>((v >> 8) & 0xFF);
        buf[off + 2] = static_cast<uint8_t>((v >> 16) & 0xFF);
        buf[off + 3] = static_cast<uint8_t>((v >> 24) & 0xFF);
    };
    auto writeStr = [&buf](size_t off, const char *s, size_t n) {
        std::memcpy(buf.data() + off, s, n);
    };

    // Header_MDL7
    writeStr(0, "MDL7", 4);
    writeU32(4, 7);                                  // version
    writeU32(8, 2);                                  // bones_num
    writeU32(12, 1);                                 // groups_num
    writeU32(16, static_cast<uint32_t>(kTotalSize)); // data_size
    writeU16(28, static_cast<uint16_t>(kBoneSize));  // bone_stc_size
    writeU16(30, 28);                                // skin_stc_size
    writeU16(32, 16);                                // colorvalue_stc_size
    writeU16(36, 8);                                 // skinpoint_stc_size

    // Bone 0: root bone (0xffff)
    writeU16(kHeaderSize, 0xFFFF);
    writeStr(kHeaderSize + 16, "root", sizeof("root") - 1);

    // Bone 1: child of bone 0
    writeU16(kHeaderSize + kBoneSize, 0);
    writeStr(kHeaderSize + kBoneSize + 16, "child", sizeof("child") - 1);

    // Group 0: minimal empty group
    const size_t groupOff = kHeaderSize + 2 * kBoneSize;
    buf[groupOff] = 1; // typ = triangle mesh
    writeU32(groupOff + 4, static_cast<uint32_t>(kGroupSize));
    writeStr(groupOff + 8, "g0", sizeof("g0") - 1);

    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(buf.data(), buf.size(), 0, "mdl");
    ASSERT_NE(nullptr, scene);
    ASSERT_NE(nullptr, scene->mRootNode);
    const aiNode *skeleton = scene->mRootNode->FindNode("<skeleton_root>");
    ASSERT_NE(nullptr, skeleton);
    ASSERT_EQ(1u, skeleton->mNumChildren);
    EXPECT_STREQ("root", skeleton->mChildren[0]->mName.C_Str());
    ASSERT_EQ(1u, skeleton->mChildren[0]->mNumChildren);
    EXPECT_STREQ("child", skeleton->mChildren[0]->mChildren[0]->mName.C_Str());

    // every node has to point back to its parent
    EXPECT_EQ(scene->mRootNode, skeleton->mParent);
    EXPECT_EQ(skeleton, skeleton->mChildren[0]->mParent);
    EXPECT_EQ(skeleton->mChildren[0], skeleton->mChildren[0]->mChildren[0]->mParent);
}

// Bone indices are 16 bit and 0xffff means "no parent". With 65536 bones the last
// bone has index 0xffff, so it was attached to itself until the stack overflowed.
TEST_F(utMDLImporter, MDL7BoneCountCollidingWithRootMarkerRejected) {
    constexpr size_t kHeaderSize = 48;
    constexpr size_t kBoneSize = 16; // AI_MDL7_BONE_STRUCT_SIZE__NAME_IS_NOT_THERE
    constexpr size_t kGroupSize = 44;
    constexpr size_t kNumBones = 0x10000;

    // all bones but the last one are children of bone 0
    std::vector<uint8_t> buf(kHeaderSize + kNumBones * kBoneSize + kGroupSize, 0);
    std::memcpy(buf.data(), "MDL7", 4);
    buf[4] = 7;          // version
    buf[10] = 1;         // bones_num = 0x00010000
    buf[12] = 1;         // groups_num
    buf[28] = kBoneSize; // bone_stc_size
    buf[30] = 28;        // skin_stc_size
    buf[32] = 16;        // colorvalue_stc_size
    buf[36] = 8;         // skinpoint_stc_size
    const size_t lastBone = kHeaderSize + (kNumBones - 1) * kBoneSize;
    buf[lastBone] = buf[lastBone + 1] = 0xFF;
    buf[lastBone + kBoneSize] = 1;              // typ = triangle mesh
    buf[lastBone + kBoneSize + 4] = kGroupSize; // groupdata_size

    Assimp::Importer importer;
    EXPECT_EQ(nullptr, importer.ReadFileFromMemory(buf.data(), buf.size(), 0, "mdl"));
    EXPECT_STREQ("[3DGS MDL7] Invalid bone count", importer.GetErrorString());
}
#endif // ASSIMP_BUILD_NO_MDL_IMPORTER
