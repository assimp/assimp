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

// Regression test for https://github.com/assimp/assimp/issues/6632:
// the second loop of AddBonesToNodeGraph_3DGS_MDL7() advanced the apcBones
// parameter itself and then handed the advanced pointer to its own recursive
// call, which iterated bones_num entries again and so read past the end of the
// bone list allocated in LoadBones_3DGS_MDL7().
TEST_F(utMDLImporter, MDL7BoneNodeGraphOutOfBounds) {
    // Minimal 3DGS MDL7 (ident="MDL7") with an empty group and three bones:
    // bone1 is the root, bone0 and bone2 are both children of bone1. Because
    // bone1 sits at index 1, the recursion for its children used to start two
    // entries into a three-entry array.
    static const unsigned char kMDL7WithBones[] = {
        // ident="MDL7", version=7
        0x4D, 0x44, 0x4C, 0x37, 0x07, 0x00, 0x00, 0x00,
        // bones_num=3, groups_num=1, data_size=0
        0x03, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        // entlump_size=0, medlump_size=0
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        // bone_stc_size=36, skin_stc_size=28, colorvalue_stc_size=16, material_stc_size=68
        0x24, 0x00, 0x1C, 0x00, 0x10, 0x00, 0x44, 0x00,
        // skinpoint_stc_size=8, triangle_stc_size=16, mainvertex_stc_size=16, framevertex_stc_size=16
        0x08, 0x00, 0x10, 0x00, 0x10, 0x00, 0x10, 0x00,
        // bonetrans_stc_size=68, frame_stc_size=24
        0x44, 0x00, 0x18, 0x00,
        // bone 0: parent_index=1, padding, x=y=z=0, name="bone0"
        0x01, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x62, 0x6F, 0x6E, 0x65, 0x30, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        // bone 1: parent_index=0xffff (root), padding, x=y=z=0, name="bone1"
        0xFF, 0xFF, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x62, 0x6F, 0x6E, 0x65, 0x31, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        // bone 2: parent_index=1, padding, x=y=z=0, name="bone2"
        0x01, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x62, 0x6F, 0x6E, 0x65, 0x32, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        // group: typ=1, deformers=0, max_weights=0, padding, groupdata_size=44
        0x01, 0x00, 0x00, 0x00, 0x2C, 0x00, 0x00, 0x00,
        // name="grp"
        0x67, 0x72, 0x70, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        // numskins=0, num_stpts=0, numtris=0, numverts=0, numframes=0
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
    };

    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(
            kMDL7WithBones, sizeof(kMDL7WithBones), 0, "mdl");
    ASSERT_NE(nullptr, scene);

    const aiNode *skeleton = nullptr;
    for (unsigned int i = 0; i < scene->mRootNode->mNumChildren; ++i) {
        if (0 == strcmp(scene->mRootNode->mChildren[i]->mName.C_Str(), "<skeleton_root>")) {
            skeleton = scene->mRootNode->mChildren[i];
        }
    }
    ASSERT_NE(nullptr, skeleton);

    // The skeleton holds bone1, which in turn holds bone0 and bone2.
    ASSERT_EQ(1u, skeleton->mNumChildren);
    const aiNode *rootBone = skeleton->mChildren[0];
    EXPECT_STREQ("bone1", rootBone->mName.C_Str());
    ASSERT_EQ(2u, rootBone->mNumChildren);
    EXPECT_STREQ("bone0", rootBone->mChildren[0]->mName.C_Str());
    EXPECT_STREQ("bone2", rootBone->mChildren[1]->mName.C_Str());
}
#endif // ASSIMP_BUILD_NO_MDL_IMPORTER
