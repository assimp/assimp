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

class utOFFImportExport : public AbstractImportExportBase {
protected:
    virtual bool importerTest() {
        ::Assimp::Importer importer;
        const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/OFF/Cube.off", aiProcess_ValidateDataStructure);
        return nullptr != scene;
    }
};

TEST_F(utOFFImportExport, importOFFFromFileTest) {
    EXPECT_TRUE(importerTest());
}

TEST_F(utOFFImportExport, importFacesWithTenOrMoreVertices) {
    // a triangle, a decagon and a dodecagon
    const std::string file =
            "OFF\n12 3 0\n"
            "10 0 0\n9 5 0\n5 9 0\n0 10 0\n-5 9 0\n-9 5 0\n"
            "-10 0 0\n-9 -5 0\n-5 -9 0\n0 -10 0\n5 -9 0\n9 -5 0\n"
            "3 0 1 2\n"
            "10 0 1 2 3 4 5 6 7 8 9\n"
            "12 0 1 2 3 4 5 6 7 8 9 10 11\n";
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(file.data(), file.size(), 0, "off");
    ASSERT_NE(nullptr, scene);
    ASSERT_EQ(3u, scene->mMeshes[0]->mNumFaces);

    const unsigned int expected[] = { 3, 10, 12 };
    for (unsigned int i = 0; i < 3; ++i) {
        const aiFace &face = scene->mMeshes[0]->mFaces[i];
        ASSERT_EQ(expected[i], face.mNumIndices);
        for (unsigned int j = 0; j < face.mNumIndices; ++j) {
            EXPECT_EQ(j, face.mIndices[j]);
        }
    }
}

TEST_F(utOFFImportExport, skipFaceThatClaimsMoreIndicesThanItsLineHolds) {
    const std::string file = "OFF\n3 2 0\n0 0 0\n1 0 0\n0 1 0\n4000000000 0 1 2\n3 0 1 2\n";
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(file.data(), file.size(), 0, "off");
    ASSERT_NE(nullptr, scene);
    ASSERT_EQ(1u, scene->mMeshes[0]->mNumFaces);
    EXPECT_EQ(3u, scene->mMeshes[0]->mFaces[0].mNumIndices);
}

TEST_F(utOFFImportExport, skipFaceWithMissingIndices) {
    // the first face announces ten indices but has nine, two of them with two digits
    const std::string file =
            "OFF\n12 2 0\n"
            "10 0 0\n9 5 0\n5 9 0\n0 10 0\n-5 9 0\n-9 5 0\n"
            "-10 0 0\n-9 -5 0\n-5 -9 0\n0 -10 0\n5 -9 0\n9 -5 0\n"
            "10 0 1 2 3 4 5 6 10 11\n"
            "3 0 1 2\n";
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(file.data(), file.size(), 0, "off");
    ASSERT_NE(nullptr, scene);
    ASSERT_EQ(1u, scene->mMeshes[0]->mNumFaces);
    EXPECT_EQ(3u, scene->mMeshes[0]->mFaces[0].mNumIndices);
}
