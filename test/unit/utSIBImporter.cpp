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

#include "AssetLib/SIB/SIBImporter.h"

#include <assimp/postprocess.h>
#include <assimp/Importer.hpp>

#include "AbstractImportExportBase.h"

using namespace ::Assimp;

class utSIBImporter : public AbstractImportExportBase {
public:
    virtual bool importerTest() {
        Importer importer;
        const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/SIB/heffalump.sib", aiProcess_ValidateDataStructure);
        return nullptr != scene;
    }
};

TEST_F(utSIBImporter, importTest) {
#ifdef ASSIMP_BUILD_NO_SIB_IMPORTER
    EXPECT_FALSE(importerTest());
#else
    EXPECT_TRUE(importerTest());
#endif
}

#ifndef ASSIMP_BUILD_NO_SIB_IMPORTER
TEST_F(utSIBImporter, importInvalidUVFace) {
    // The UV chunk supplies its own point count per face; a value larger than
    // the face's actual point count used to walk the index buffer out of bounds.
    Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/SIB/invalid/InvalidUVFace.sib", aiProcess_ValidateDataStructure);
    EXPECT_EQ(nullptr, scene);
}
#endif

TEST_F(utSIBImporter, UvPointCountExceedingFace) {
    // The face is built with a single point, but the UV ('FTVS') chunk claims the
    // face has two. ReadUVs() would then walk its index cursor past the end of the
    // per-face index data and off the end of mesh->idx, an out-of-bounds read. Such
    // a UV chunk must be rejected.
    static const unsigned char kSibData[] = {
        // 'SHAP' chunk, 0x44 bytes of payload
        0x53, 0x48, 0x41, 0x50, 0x44, 0x00, 0x00, 0x00,
        // 'VRTS' chunk: a single vertex at the origin
        0x56, 0x52, 0x54, 0x53, 0x0c, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        // 'FACS' chunk: one face with a single point, index 0
        0x46, 0x41, 0x43, 0x53, 0x08, 0x00, 0x00, 0x00,
        0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        // 'FTVS' chunk: UVs for face 0 claiming two points
        0x46, 0x54, 0x56, 0x53, 0x18, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x80, 0x3f, 0x00, 0x00, 0x80, 0x3f,
        0x00, 0x00, 0x80, 0x3f, 0x00, 0x00, 0x80, 0x3f
    };

    Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(kSibData, sizeof(kSibData), 0, "sib");
    EXPECT_EQ(nullptr, scene);
}

TEST_F(utSIBImporter, faceWithOverflowingPointCount) {
    // The point count of a face is multiplied by the number of index channels to size
    // the index array. 0x55555556 * 3 wraps around to 2 in 32-bit arithmetic, so the
    // array is sized for two entries while the face loop writes many more. Such a face
    // must be rejected instead.
    static const unsigned char kSibData[] = {
        // 'SHAP' chunk, 0x28 bytes of payload
        0x53, 0x48, 0x41, 0x50, 0x28, 0x00, 0x00, 0x00,
        // 'VRTS' chunk: a single vertex at the origin
        0x56, 0x52, 0x54, 0x53, 0x0c, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        // 'FACS' chunk: one face claiming 0x55555556 points
        0x46, 0x41, 0x43, 0x53, 0x0c, 0x00, 0x00, 0x00,
        0x56, 0x55, 0x55, 0x55, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
    };

    Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(kSibData, sizeof(kSibData), 0, "sib");
    EXPECT_EQ(nullptr, scene);
}

TEST_F(utSIBImporter, faceWithZeroPointCount) {
    static const unsigned char kSibData[] = {
        // 'SHAP' chunk, 0x20 bytes of payload
        0x53, 0x48, 0x41, 0x50, 0x20, 0x00, 0x00, 0x00,
        // 'VRTS' chunk: a single vertex at the origin
        0x56, 0x52, 0x54, 0x53, 0x0c, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        // 'FACS' chunk: one face claiming zero points
        0x46, 0x41, 0x43, 0x53, 0x04, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00
    };

    Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(kSibData, sizeof(kSibData), 0, "sib");
    EXPECT_EQ(nullptr, scene);
}

#endif // !ASSIMP_BUILD_NO_SIB_IMPORTER
