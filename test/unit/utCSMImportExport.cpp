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

using namespace Assimp;

class utCSMImportExport : public AbstractImportExportBase {
public:
    virtual bool importerTest() {
        Assimp::Importer importer;
        const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/CSM/ThomasFechten.csm", aiProcess_ValidateDataStructure);
        return nullptr != scene;
    }
};

TEST_F(utCSMImportExport, importBlenFromFileTest) {
    EXPECT_TRUE(importerTest());
}

TEST_F(utCSMImportExport, importMalformedZeroFrameRange) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/CSM/malformed_zero_framerange.csm", 0);
    EXPECT_NE(nullptr, scene);
}

TEST_F(utCSMImportExport, importDropoutBufferOverflow) {
    // A DROPOUT marker makes one channel skip a sample, so its key count lags
    // behind the others. The $points growth logic used to reallocate every
    // channel off a shared counter and wrote past the lagging channel's buffer.
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/CSM/invalid/DropoutBufferOverflow.csm", 0);
    EXPECT_NE(nullptr, scene);
}

TEST_F(utCSMImportExport, importSecondPointsSectionDefaultSize) {
    // The first $points section allocates two keys, because the frame range is
    // known. The second one uses the default size of 100 keys. It must not keep
    // the small buffer of the first section.
    const std::string model =
            "$firstframe 0\n$lastframe 2\n$order\nA\n"
            "$points\n0 1 2 3\n"
            "$lastframe 0\n"
            "$points\n0 1 2 3\n1 4 5 6\n2 7 8 9\n3 10 11 12\n";
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(model.data(), model.size(), 0, "csm");
    ASSERT_NE(nullptr, scene);
    ASSERT_EQ(1u, scene->mNumAnimations);
    ASSERT_EQ(1u, scene->mAnimations[0]->mNumChannels);
    const aiNodeAnim *channel = scene->mAnimations[0]->mChannels[0];
    ASSERT_EQ(4u, channel->mNumPositionKeys);
    EXPECT_FLOAT_EQ(12.0f, channel->mPositionKeys[3].mValue.z);
}
