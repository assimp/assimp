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
#include "UnitTestPCH.h"

#include "AbstractImportExportBase.h"
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <assimp/Importer.hpp>

using namespace ::Assimp;

class utMS3DImporter : public AbstractImportExportBase {
public:
    bool importerTest() override {
        Assimp::Importer importer;
        const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/MS3D/twospheres_withmats.ms3d", aiProcess_ValidateDataStructure);
        return nullptr != scene;
    }
};

TEST_F(utMS3DImporter, importTest) {
#ifndef ASSIMP_BUILD_NO_MS3D_IMPORTER
    EXPECT_TRUE(importerTest());
#else
    EXPECT_FALSE(importerTest());
#endif
}

TEST_F(utMS3DImporter, importInvalidMaterialIndex) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/MS3D/invalid/InvalidMaterialIndex.ms3d", 0);
#ifndef ASSIMP_BUILD_NO_MS3D_IMPORTER
    EXPECT_EQ(nullptr, scene);
#else
    EXPECT_NE(nullptr, scene);
#endif
}

#ifndef ASSIMP_BUILD_NO_MS3D_IMPORTER
// Joints sharing a name are claimed by the first matching node of the hierarchy. The node
// which counted them as well must not keep uninitialized child pointers.
TEST_F(utMS3DImporter, importDuplicateJointNames) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/MS3D/invalid/DuplicateJointNames.ms3d", 0);
    ASSERT_NE(nullptr, scene);
    ASSERT_NE(nullptr, scene->mRootNode);
    ASSERT_EQ(1u, scene->mRootNode->mNumChildren);

    // both joints match the joint root, but the second one is claimed by the first one
    const aiNode *jointRoot = scene->mRootNode->mChildren[0];
    ASSERT_EQ(1u, jointRoot->mNumChildren);
    const aiNode *first = jointRoot->mChildren[0];
    ASSERT_EQ(1u, first->mNumChildren);
    const aiNode *second = first->mChildren[0];
    EXPECT_EQ(0u, second->mNumChildren);
    EXPECT_EQ(nullptr, second->mChildren);
}
#endif
