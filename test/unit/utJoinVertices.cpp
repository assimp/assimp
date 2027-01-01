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

#include <assimp/scene.h>

#include "PostProcessing/JoinVerticesProcess.h"

#include <memory>

using namespace std;
using namespace Assimp;

class utJoinVertices : public ::testing::Test {
public:
    utJoinVertices() :
            Test(), piProcess(nullptr), pcMesh(nullptr) {
        // empty
    }

protected:
    virtual void SetUp();
    virtual void TearDown();

protected:
    JoinVerticesProcess *piProcess;
    aiMesh *pcMesh;
};

// ------------------------------------------------------------------------------------------------
void utJoinVertices::SetUp() {
    // construct the process
    piProcess = new JoinVerticesProcess();

    // create a quite small mesh for testing purposes -
    // the mesh itself is *something* but it has redundant vertices
    pcMesh = new aiMesh();

    pcMesh->mNumVertices = 900;
    aiVector3D *&pv = pcMesh->mVertices = new aiVector3D[900];
    for (unsigned int i = 0; i < 3; ++i) {
        const unsigned int base = i * 300;
        for (unsigned int a = 0; a < 300; ++a) {
            pv[base + a].x = pv[base + a].y = pv[base + a].z = (float)a;
        }
    }

    // generate faces - each vertex is referenced once
    pcMesh->mNumFaces = 300;
    pcMesh->mFaces = new aiFace[300];
    for (unsigned int i = 0, p = 0; i < 300; ++i) {
        aiFace &face = pcMesh->mFaces[i];
        face.mIndices = new unsigned int[face.mNumIndices = 3];
        for (unsigned int a = 0; a < 3; ++a) {
            face.mIndices[a] = p++;
        }
    }

    // generate extra members - set them to zero to make sure they're identical
    pcMesh->mTextureCoords[0] = new aiVector3D[900];
    pcMesh->mBitangents = new aiVector3D[900];
    pcMesh->mNormals = new aiVector3D[900];
    pcMesh->mTangents = new aiVector3D[900];
    for (unsigned int i = 0; i < 900; ++i) {
        pcMesh->mTextureCoords[0][i] = aiVector3D(0.f);
        pcMesh->mNormals[i] = aiVector3D(0.f);
        pcMesh->mTangents[i] = aiVector3D(0.f);
        pcMesh->mBitangents[i] = aiVector3D(0.f);
    }
}

// ------------------------------------------------------------------------------------------------
void utJoinVertices::TearDown() {
    delete this->pcMesh;
    pcMesh = nullptr;
    delete this->piProcess;
    piProcess = nullptr;
}

// ------------------------------------------------------------------------------------------------
TEST_F(utJoinVertices, testProcess) {
    // execute the step on the given data
    piProcess->ProcessMesh(pcMesh, 0);

    // the number of faces shouldn't change
    ASSERT_EQ(300U, pcMesh->mNumFaces);
    ASSERT_EQ(300U, pcMesh->mNumVertices);

    ASSERT_TRUE(nullptr != pcMesh->mNormals);
    ASSERT_TRUE(nullptr != pcMesh->mTangents);
    ASSERT_TRUE(nullptr != pcMesh->mBitangents);
    ASSERT_TRUE(nullptr != pcMesh->mTextureCoords[0]);

    // the order doesn't care
    float fSum = 0.f;
    for (unsigned int i = 0; i < 300; ++i) {
        aiVector3D &v = pcMesh->mVertices[i];
        fSum += v.x + v.y + v.z;

        EXPECT_FALSE(pcMesh->mNormals[i].x);
        EXPECT_FALSE(pcMesh->mTangents[i].x);
        EXPECT_FALSE(pcMesh->mBitangents[i].x);
        EXPECT_FALSE(pcMesh->mTextureCoords[0][i].x);
    }
    EXPECT_EQ(150.f * 299.f * 3.f, fSum); // gaussian sum equation
}

// ------------------------------------------------------------------------------------------------
TEST_F(utJoinVertices, testBoneWeightsOnJoinedVertices) {
    std::unique_ptr<aiMesh> mesh(new aiMesh());

    // vertex 3 is a duplicate of vertex 0 and is the last one in the buffer
    mesh->mNumVertices = 4;
    mesh->mVertices = new aiVector3D[4];
    mesh->mVertices[0] = aiVector3D(0.f, 0.f, 0.f);
    mesh->mVertices[1] = aiVector3D(1.f, 0.f, 0.f);
    mesh->mVertices[2] = aiVector3D(0.f, 1.f, 0.f);
    mesh->mVertices[3] = aiVector3D(0.f, 0.f, 0.f);

    mesh->mNumFaces = 2;
    mesh->mFaces = new aiFace[2];
    static const unsigned int indices[2][3] = { { 0, 1, 2 }, { 1, 2, 3 } };
    for (unsigned int i = 0; i < 2; ++i) {
        aiFace &face = mesh->mFaces[i];
        face.mIndices = new unsigned int[face.mNumIndices = 3];
        for (unsigned int a = 0; a < 3; ++a) {
            face.mIndices[a] = indices[i][a];
        }
    }

    // the only bone of the mesh is weighted on the duplicate alone
    mesh->mNumBones = 1;
    mesh->mBones = new aiBone *[1];
    aiBone *bone = mesh->mBones[0] = new aiBone();
    bone->mName.Set("joined");
    bone->mWeights = new aiVertexWeight[bone->mNumWeights = 1];
    bone->mWeights[0] = aiVertexWeight(3, 1.f);

    piProcess->ProcessMesh(mesh.get(), 0);

    ASSERT_EQ(3U, mesh->mNumVertices);
    ASSERT_EQ(1U, mesh->mNumBones);
    EXPECT_EQ(0U, mesh->mBones[0]->mNumWeights);
    for (unsigned int i = 0; i < mesh->mBones[0]->mNumWeights; ++i) {
        EXPECT_LT(mesh->mBones[0]->mWeights[i].mVertexId, mesh->mNumVertices);
    }
}

// ------------------------------------------------------------------------------------------------
TEST_F(utJoinVertices, testBoneWeightOutsideTheMesh) {
    std::unique_ptr<aiMesh> mesh(new aiMesh());

    mesh->mNumVertices = 3;
    mesh->mVertices = new aiVector3D[3];
    mesh->mVertices[0] = aiVector3D(0.f, 0.f, 0.f);
    mesh->mVertices[1] = aiVector3D(1.f, 0.f, 0.f);
    mesh->mVertices[2] = aiVector3D(0.f, 1.f, 0.f);

    mesh->mNumFaces = 1;
    mesh->mFaces = new aiFace[1];
    aiFace &face = mesh->mFaces[0];
    face.mIndices = new unsigned int[face.mNumIndices = 3];
    for (unsigned int a = 0; a < 3; ++a) {
        face.mIndices[a] = a;
    }

    // the second weight names a vertex the mesh does not have
    mesh->mNumBones = 1;
    mesh->mBones = new aiBone *[1];
    aiBone *bone = mesh->mBones[0] = new aiBone();
    bone->mName.Set("out-of-range");
    bone->mWeights = new aiVertexWeight[bone->mNumWeights = 2];
    bone->mWeights[0] = aiVertexWeight(0, 1.f);
    bone->mWeights[1] = aiVertexWeight(0x7fffffff, 1.f);

    piProcess->ProcessMesh(mesh.get(), 0);

    ASSERT_EQ(3U, mesh->mNumVertices);
    ASSERT_EQ(1U, mesh->mNumBones);
    ASSERT_EQ(1U, mesh->mBones[0]->mNumWeights);
    EXPECT_EQ(0U, mesh->mBones[0]->mWeights[0].mVertexId);
}
