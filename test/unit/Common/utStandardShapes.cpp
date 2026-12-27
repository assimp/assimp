/*
Open Asset Import Library (assimp)
----------------------------------------------------------------------
Copyright (c) 2006-2026, assimp team
All rights reserved.
Redistribution and use of this software in source and binary forms,
with or without modification, are permitted provided that the
following conditions are met:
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
----------------------------------------------------------------------
*/
#include "UnitTestPCH.h"
#include <assimp/mesh.h>
#include <assimp/StandardShapes.h>

using namespace Assimp;

class utStandardShapes : public ::testing::Test {
    // empty
};

TEST_F( utStandardShapes, testMakeMesh ) {
    // Make sphere positions
    std::vector<aiVector3D> positions;
    Assimp::StandardShapes::MakeSphere(1, positions);

    // Make mesh
    const auto numIndicesPerPrimitive = 3u;
    aiMesh *aiMeshPtr = Assimp::StandardShapes::MakeMesh(positions, numIndicesPerPrimitive);

    // The mNumIndices member of the second face is now incorrect
    const auto& face = aiMeshPtr->mFaces[0];
    EXPECT_EQ(face.mNumIndices, numIndicesPerPrimitive);
    delete aiMeshPtr;
}

TEST_F( utStandardShapes, closedConeFacesPointOutwards ) {
    const ai_real radii[][2] = { { 1, 1 }, { 2, 1 }, { 1, 2 } };
    for (const auto &r : radii) {
        std::vector<aiVector3D> positions;
        Assimp::StandardShapes::MakeCone(2, r[0], r[1], 16, positions);
        ASSERT_FALSE(positions.empty());
        for (size_t i = 0; i + 2 < positions.size(); i += 3) {
            // The shape is convex and has the origin inside.
            const aiVector3D normal = (positions[i + 1] - positions[i]) ^ (positions[i + 2] - positions[i]);
            EXPECT_GT(normal * positions[i], 0) << "radii " << r[0] << ", " << r[1] << ", triangle " << i / 3;
        }
    }
}

