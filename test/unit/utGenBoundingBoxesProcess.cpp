/*
---------------------------------------------------------------------------
Open Asset Import Library (assimp)
---------------------------------------------------------------------------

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
---------------------------------------------------------------------------
*/
#include "UnitTestPCH.h"

#include "PostProcessing/GenBoundingBoxesProcess.h"
#include <assimp/mesh.h>
#include <assimp/scene.h>

#include <cmath>
#include <limits>
#include <random>

using namespace Assimp;

class utGenBoundingBoxesProcess : public ::testing::Test {
public:
    utGenBoundingBoxesProcess() :
            Test(), mProcess(nullptr), mMesh(nullptr), mScene(nullptr) {
        // empty
    }

    void SetUp() override {
        mProcess = new GenBoundingBoxesProcess;
        mMesh = new aiMesh();
        mMesh->mNumVertices = 100;
        mMesh->mVertices = new aiVector3D[100];
        for (unsigned int i = 0; i < 100; ++i) {
            mMesh->mVertices[i] = aiVector3D((ai_real)i, (ai_real)i, (ai_real)i);
        }
        mScene = new aiScene();
        mScene->mNumMeshes = 1;
        mScene->mMeshes = new aiMesh *[1];
        mScene->mMeshes[0] = mMesh;
    }

    void TearDown() override {
        delete mProcess;
        delete mScene;
    }

protected:
    GenBoundingBoxesProcess *mProcess;
    aiMesh *mMesh;
    aiScene *mScene;
};

TEST_F(utGenBoundingBoxesProcess, executeTest) {
    mProcess->Execute(mScene);

    aiMesh *mesh = mScene->mMeshes[0];
    EXPECT_NE(nullptr, mesh);
    EXPECT_EQ(0, mesh->mAABB.mMin.x);
    EXPECT_EQ(0, mesh->mAABB.mMin.y);
    EXPECT_EQ(0, mesh->mAABB.mMin.z);

    EXPECT_EQ(99, mesh->mAABB.mMax.x);
    EXPECT_EQ(99, mesh->mAABB.mMax.y);
    EXPECT_EQ(99, mesh->mAABB.mMax.z);
}

TEST_F(utGenBoundingBoxesProcess, ExecuteFarFromOriginTest) {
    // Coordinates beyond the former +/-999999 sentinel values, e.g. from projected
    // geographic coordinate systems, must still yield a tight bounding box.
    const ai_real kOffset = (ai_real)2600000;
    for (unsigned int i = 0; i < mMesh->mNumVertices; ++i) {
        mMesh->mVertices[i] = aiVector3D(kOffset + (ai_real)i, -(kOffset + (ai_real)i), kOffset + (ai_real)i);
    }

    mProcess->Execute(mScene);

    aiMesh *mesh = mScene->mMeshes[0];
    EXPECT_NE(nullptr, mesh);
    EXPECT_EQ(kOffset, mesh->mAABB.mMin.x);
    EXPECT_EQ(-(kOffset + 99), mesh->mAABB.mMin.y);
    EXPECT_EQ(kOffset, mesh->mAABB.mMin.z);

    EXPECT_EQ(kOffset + 99, mesh->mAABB.mMax.x);
    EXPECT_EQ(-kOffset, mesh->mAABB.mMax.y);
    EXPECT_EQ(kOffset + 99, mesh->mAABB.mMax.z);
}

TEST_F(utGenBoundingBoxesProcess, ExecuteEmptyMeshTest) {
    delete[] mMesh->mVertices;
    mMesh->mVertices = nullptr;
    mMesh->mNumVertices = 0;

    mProcess->Execute(mScene);

    aiMesh *mesh = mScene->mMeshes[0];
    EXPECT_NE(nullptr, mesh);
    EXPECT_EQ(0, mesh->mAABB.mMin.x);
    EXPECT_EQ(0, mesh->mAABB.mMin.y);
    EXPECT_EQ(0, mesh->mAABB.mMin.z);

    EXPECT_EQ(0, mesh->mAABB.mMax.x);
    EXPECT_EQ(0, mesh->mAABB.mMax.y);
    EXPECT_EQ(0, mesh->mAABB.mMax.z);
}

TEST_F(utGenBoundingBoxesProcess, ExecuteTailSizesAndEveryLaneTest) {
    // Exercise every SIMD lane and scalar tail size with exact-size allocations.
    for (unsigned int n : { 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 11u, 12u, 15u, 16u, 17u, 23u, 24u, 25u, 31u, 32u, 33u }) {
        for (unsigned int axis = 0; axis < 3; ++axis) {
            for (unsigned int pos = 0; pos < n; ++pos) {
                delete[] mMesh->mVertices;
                mMesh->mNumVertices = n;
                mMesh->mVertices = new aiVector3D[n];
                for (unsigned int i = 0; i < n; ++i) {
                    mMesh->mVertices[i] = aiVector3D((ai_real)0, (ai_real)0, (ai_real)0);
                }
                (&mMesh->mVertices[pos].x)[axis] = (ai_real)-7;
                mProcess->Execute(mScene);
                ai_real expectedMin[3] = { (ai_real)0, (ai_real)0, (ai_real)0 };
                ai_real expectedMax[3] = { (ai_real)0, (ai_real)0, (ai_real)0 };
                expectedMin[axis] = (ai_real)-7;
                if (n == 1) {
                    expectedMax[axis] = (ai_real)-7;
                }
                EXPECT_EQ(expectedMin[0], mMesh->mAABB.mMin.x) << "min n=" << n << " axis=" << axis << " pos=" << pos;
                EXPECT_EQ(expectedMin[1], mMesh->mAABB.mMin.y) << "min n=" << n << " axis=" << axis << " pos=" << pos;
                EXPECT_EQ(expectedMin[2], mMesh->mAABB.mMin.z) << "min n=" << n << " axis=" << axis << " pos=" << pos;
                EXPECT_EQ(expectedMax[0], mMesh->mAABB.mMax.x) << "max n=" << n << " axis=" << axis << " pos=" << pos;
                EXPECT_EQ(expectedMax[1], mMesh->mAABB.mMax.y) << "max n=" << n << " axis=" << axis << " pos=" << pos;
                EXPECT_EQ(expectedMax[2], mMesh->mAABB.mMax.z) << "max n=" << n << " axis=" << axis << " pos=" << pos;

                (&mMesh->mVertices[pos].x)[axis] = (ai_real)13;
                mProcess->Execute(mScene);
                expectedMin[axis] = (n == 1) ? (ai_real)13 : (ai_real)0;
                expectedMax[axis] = (ai_real)13;
                EXPECT_EQ(expectedMin[0], mMesh->mAABB.mMin.x) << "min2 n=" << n << " axis=" << axis << " pos=" << pos;
                EXPECT_EQ(expectedMin[1], mMesh->mAABB.mMin.y) << "min2 n=" << n << " axis=" << axis << " pos=" << pos;
                EXPECT_EQ(expectedMin[2], mMesh->mAABB.mMin.z) << "min2 n=" << n << " axis=" << axis << " pos=" << pos;
                EXPECT_EQ(expectedMax[0], mMesh->mAABB.mMax.x) << "max2 n=" << n << " axis=" << axis << " pos=" << pos;
                EXPECT_EQ(expectedMax[1], mMesh->mAABB.mMax.y) << "max2 n=" << n << " axis=" << axis << " pos=" << pos;
                EXPECT_EQ(expectedMax[2], mMesh->mAABB.mMax.z) << "max2 n=" << n << " axis=" << axis << " pos=" << pos;
            }
        }
    }
}

TEST_F(utGenBoundingBoxesProcess, ExecuteNaNAndInfinityTest) {
    constexpr ai_real kMax = std::numeric_limits<ai_real>::max();
    constexpr ai_real kNan = std::numeric_limits<ai_real>::quiet_NaN();
    constexpr ai_real kInf = std::numeric_limits<ai_real>::infinity();

    delete[] mMesh->mVertices;
    mMesh->mNumVertices = 12;
    mMesh->mVertices = new aiVector3D[12];
    for (unsigned int i = 0; i < 12; ++i) {
        mMesh->mVertices[i] = aiVector3D((ai_real)i - (ai_real)5, (ai_real)i * (ai_real)2, -(ai_real)i);
    }
    // Inject NaNs across SIMD and tail positions; they must be ignored.
    mMesh->mVertices[0].x = kNan;
    mMesh->mVertices[3].y = kNan;
    mMesh->mVertices[7].z = kNan;
    mMesh->mVertices[10].x = kNan;
    mProcess->Execute(mScene);
    EXPECT_EQ((ai_real)-4, mMesh->mAABB.mMin.x);
    EXPECT_EQ((ai_real)0, mMesh->mAABB.mMin.y);
    EXPECT_EQ((ai_real)-11, mMesh->mAABB.mMin.z);
    EXPECT_EQ((ai_real)6, mMesh->mAABB.mMax.x);
    EXPECT_EQ((ai_real)22, mMesh->mAABB.mMax.y);
    EXPECT_EQ((ai_real)0, mMesh->mAABB.mMax.z);

    // All-NaN mesh leaves initial +/-max sentinel bounds unchanged.
    for (unsigned int i = 0; i < 12; ++i) {
        mMesh->mVertices[i] = aiVector3D(kNan, kNan, kNan);
    }
    mProcess->Execute(mScene);
    EXPECT_EQ(kMax, mMesh->mAABB.mMin.x);
    EXPECT_EQ(kMax, mMesh->mAABB.mMin.y);
    EXPECT_EQ(kMax, mMesh->mAABB.mMin.z);
    EXPECT_EQ(-kMax, mMesh->mAABB.mMax.x);
    EXPECT_EQ(-kMax, mMesh->mAABB.mMax.y);
    EXPECT_EQ(-kMax, mMesh->mAABB.mMax.z);

    // Infinities expand bounds as expected.
    mMesh->mVertices[5] = aiVector3D(-kInf, kInf, (ai_real)1);
    mMesh->mVertices[9] = aiVector3D(kInf, -kInf, (ai_real)-2);
    mProcess->Execute(mScene);
    EXPECT_EQ(-kInf, mMesh->mAABB.mMin.x);
    EXPECT_EQ(-kInf, mMesh->mAABB.mMin.y);
    EXPECT_EQ((ai_real)-2, mMesh->mAABB.mMin.z);
    EXPECT_EQ(kInf, mMesh->mAABB.mMax.x);
    EXPECT_EQ(kInf, mMesh->mAABB.mMax.y);
    EXPECT_EQ((ai_real)1, mMesh->mAABB.mMax.z);
}

TEST_F(utGenBoundingBoxesProcess, ExecuteRandomMatchesScalarReferenceTest) {
    constexpr unsigned int kCount = 10003;
    constexpr ai_real kMax = std::numeric_limits<ai_real>::max();
    std::mt19937 rng(20261227);
    std::uniform_real_distribution<ai_real> dist((ai_real)-100000, (ai_real)100000);

    delete[] mMesh->mVertices;
    mMesh->mNumVertices = kCount;
    mMesh->mVertices = new aiVector3D[kCount];

    aiVector3D refMin(kMax, kMax, kMax);
    aiVector3D refMax(-kMax, -kMax, -kMax);
    for (unsigned int i = 0; i < kCount; ++i) {
        const aiVector3D v(dist(rng), dist(rng), dist(rng));
        mMesh->mVertices[i] = v;
        if (v.x < refMin.x) refMin.x = v.x;
        if (v.y < refMin.y) refMin.y = v.y;
        if (v.z < refMin.z) refMin.z = v.z;
        if (v.x > refMax.x) refMax.x = v.x;
        if (v.y > refMax.y) refMax.y = v.y;
        if (v.z > refMax.z) refMax.z = v.z;
    }

    mProcess->Execute(mScene);
    EXPECT_EQ(refMin.x, mMesh->mAABB.mMin.x);
    EXPECT_EQ(refMin.y, mMesh->mAABB.mMin.y);
    EXPECT_EQ(refMin.z, mMesh->mAABB.mMin.z);
    EXPECT_EQ(refMax.x, mMesh->mAABB.mMax.x);
    EXPECT_EQ(refMax.y, mMesh->mAABB.mMax.y);
    EXPECT_EQ(refMax.z, mMesh->mAABB.mMax.z);
}
