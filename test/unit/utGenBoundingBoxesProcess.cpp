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

#include <array>
#include <cstdint>
#include <limits>
#include <vector>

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

namespace {

class ScopedMeshVertices {
public:
    ScopedMeshVertices(aiMesh &mesh, unsigned int count) :
            mMesh(mesh),
            mSavedVertices(mesh.mVertices),
            mSavedNumVertices(mesh.mNumVertices),
            mVertices(count) {
        mMesh.mVertices = mVertices.empty() ? nullptr : mVertices.data();
        mMesh.mNumVertices = count;
    }

    ~ScopedMeshVertices() {
        mMesh.mVertices = mSavedVertices;
        mMesh.mNumVertices = mSavedNumVertices;
    }

    ScopedMeshVertices(const ScopedMeshVertices &) = delete;
    ScopedMeshVertices &operator=(const ScopedMeshVertices &) = delete;
    ScopedMeshVertices(ScopedMeshVertices &&) = delete;
    ScopedMeshVertices &operator=(ScopedMeshVertices &&) = delete;

    std::vector<aiVector3D> &vertices() {
        return mVertices;
    }

private:
    aiMesh &mMesh;
    aiVector3D *mSavedVertices;
    unsigned int mSavedNumVertices;
    std::vector<aiVector3D> mVertices;
};

void setAxis(aiVector3D &v, unsigned int axis, ai_real val) {
    if (axis == 0) {
        v.x = val;
    } else if (axis == 1) {
        v.y = val;
    } else {
        v.z = val;
    }
}

void verifySingleExtremeVertex(GenBoundingBoxesProcess *process, aiScene *scene, aiMesh *mesh, unsigned int n, unsigned int axis, unsigned int pos) {
    if (n == 0u || pos >= n || axis >= 3u) {
        ADD_FAILURE() << "Invalid parameters n=" << n << " axis=" << axis << " pos=" << pos;
        return;
    }

    ScopedMeshVertices scoped(*mesh, n);
    std::vector<aiVector3D> &vertices = scoped.vertices();
    setAxis(vertices[pos], axis, static_cast<ai_real>(-7));
    process->Execute(scene);
    std::array<ai_real, 3> expectedMin = { static_cast<ai_real>(0), static_cast<ai_real>(0), static_cast<ai_real>(0) };
    std::array<ai_real, 3> expectedMax = { static_cast<ai_real>(0), static_cast<ai_real>(0), static_cast<ai_real>(0) };
    expectedMin[axis] = static_cast<ai_real>(-7);
    if (n == 1) {
        expectedMax[axis] = static_cast<ai_real>(-7);
    }
    EXPECT_EQ(expectedMin[0], mesh->mAABB.mMin.x) << "min n=" << n << " axis=" << axis << " pos=" << pos;
    EXPECT_EQ(expectedMin[1], mesh->mAABB.mMin.y) << "min n=" << n << " axis=" << axis << " pos=" << pos;
    EXPECT_EQ(expectedMin[2], mesh->mAABB.mMin.z) << "min n=" << n << " axis=" << axis << " pos=" << pos;
    EXPECT_EQ(expectedMax[0], mesh->mAABB.mMax.x) << "max n=" << n << " axis=" << axis << " pos=" << pos;
    EXPECT_EQ(expectedMax[1], mesh->mAABB.mMax.y) << "max n=" << n << " axis=" << axis << " pos=" << pos;
    EXPECT_EQ(expectedMax[2], mesh->mAABB.mMax.z) << "max n=" << n << " axis=" << axis << " pos=" << pos;

    setAxis(vertices[pos], axis, static_cast<ai_real>(13));
    process->Execute(scene);
    expectedMin[axis] = (n == 1) ? static_cast<ai_real>(13) : static_cast<ai_real>(0);
    expectedMax[axis] = static_cast<ai_real>(13);
    EXPECT_EQ(expectedMin[0], mesh->mAABB.mMin.x) << "min2 n=" << n << " axis=" << axis << " pos=" << pos;
    EXPECT_EQ(expectedMin[1], mesh->mAABB.mMin.y) << "min2 n=" << n << " axis=" << axis << " pos=" << pos;
    EXPECT_EQ(expectedMin[2], mesh->mAABB.mMin.z) << "min2 n=" << n << " axis=" << axis << " pos=" << pos;
    EXPECT_EQ(expectedMax[0], mesh->mAABB.mMax.x) << "max2 n=" << n << " axis=" << axis << " pos=" << pos;
    EXPECT_EQ(expectedMax[1], mesh->mAABB.mMax.y) << "max2 n=" << n << " axis=" << axis << " pos=" << pos;
    EXPECT_EQ(expectedMax[2], mesh->mAABB.mMax.z) << "max2 n=" << n << " axis=" << axis << " pos=" << pos;
}

void verifyNaNAndInfinity(GenBoundingBoxesProcess *process, aiScene *scene, aiMesh *mesh, unsigned int n) {
    if (n < 12u) {
        ADD_FAILURE() << "Expected at least 12 vertices, got " << n;
        return;
    }

    constexpr ai_real kMax = std::numeric_limits<ai_real>::max();
    constexpr ai_real kNan = std::numeric_limits<ai_real>::quiet_NaN();
    constexpr ai_real kInf = std::numeric_limits<ai_real>::infinity();

    ScopedMeshVertices scoped(*mesh, n);
    std::vector<aiVector3D> &vertices = scoped.vertices();
    for (unsigned int i = 0; i < n; ++i) {
        vertices[i] = aiVector3D(static_cast<ai_real>(i) - static_cast<ai_real>(5), static_cast<ai_real>(i) * static_cast<ai_real>(2), -static_cast<ai_real>(i));
    }
    // Inject NaNs across SIMD and tail positions; they must be ignored.
    vertices[0].x = kNan;
    vertices[3].y = kNan;
    vertices[7].z = kNan;
    vertices[n - 2].x = kNan;

    process->Execute(scene);
    EXPECT_EQ(static_cast<ai_real>(-4), mesh->mAABB.mMin.x) << "n=" << n;
    EXPECT_EQ(static_cast<ai_real>(0), mesh->mAABB.mMin.y) << "n=" << n;
    EXPECT_EQ(-static_cast<ai_real>(n - 1), mesh->mAABB.mMin.z) << "n=" << n;
    EXPECT_EQ(static_cast<ai_real>(n - 1) - static_cast<ai_real>(5), mesh->mAABB.mMax.x) << "n=" << n;
    EXPECT_EQ(static_cast<ai_real>(n - 1) * static_cast<ai_real>(2), mesh->mAABB.mMax.y) << "n=" << n;
    EXPECT_EQ(static_cast<ai_real>(0), mesh->mAABB.mMax.z) << "n=" << n;

    // All-NaN mesh leaves initial +/-max sentinel bounds unchanged.
    for (aiVector3D &v : vertices) {
        v = aiVector3D(kNan, kNan, kNan);
    }
    process->Execute(scene);
    EXPECT_EQ(kMax, mesh->mAABB.mMin.x) << "n=" << n;
    EXPECT_EQ(kMax, mesh->mAABB.mMin.y) << "n=" << n;
    EXPECT_EQ(kMax, mesh->mAABB.mMin.z) << "n=" << n;
    EXPECT_EQ(-kMax, mesh->mAABB.mMax.x) << "n=" << n;
    EXPECT_EQ(-kMax, mesh->mAABB.mMax.y) << "n=" << n;
    EXPECT_EQ(-kMax, mesh->mAABB.mMax.z) << "n=" << n;

    // Infinities expand bounds as expected.
    vertices[5] = aiVector3D(-kInf, kInf, static_cast<ai_real>(1));
    vertices[n - 3] = aiVector3D(kInf, -kInf, static_cast<ai_real>(-2));
    process->Execute(scene);
    EXPECT_EQ(-kInf, mesh->mAABB.mMin.x) << "n=" << n;
    EXPECT_EQ(-kInf, mesh->mAABB.mMin.y) << "n=" << n;
    EXPECT_EQ(static_cast<ai_real>(-2), mesh->mAABB.mMin.z) << "n=" << n;
    EXPECT_EQ(kInf, mesh->mAABB.mMax.x) << "n=" << n;
    EXPECT_EQ(kInf, mesh->mAABB.mMax.y) << "n=" << n;
    EXPECT_EQ(static_cast<ai_real>(1), mesh->mAABB.mMax.z) << "n=" << n;
}

ai_real nextDeterministicCoord(uint32_t &state) {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    const double unit = static_cast<double>(state) / static_cast<double>(UINT32_MAX);
    return static_cast<ai_real>(unit * 200000.0 - 100000.0);
}

} // namespace

TEST_F(utGenBoundingBoxesProcess, ExecuteTailSizesAndEveryLaneTest) {
    // Exercise every SSE2/AVX lane and scalar tail size with exact-size allocations.
    for (unsigned int n : { 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 11u, 12u, 15u, 16u, 17u, 23u, 24u, 25u, 31u, 32u, 33u,
                 128u, 129u, 130u, 131u, 132u, 133u, 134u, 135u }) {
        for (unsigned int axis = 0; axis < 3; ++axis) {
            for (unsigned int pos = 0; pos < n; ++pos) {
                verifySingleExtremeVertex(mProcess, mScene, mMesh, n, axis, pos);
            }
        }
    }
}

TEST_F(utGenBoundingBoxesProcess, ExecuteNaNAndInfinityTest) {
    verifyNaNAndInfinity(mProcess, mScene, mMesh, 12u);
    verifyNaNAndInfinity(mProcess, mScene, mMesh, 133u);
}

TEST_F(utGenBoundingBoxesProcess, ExecuteRandomMatchesScalarReferenceTest) {
    constexpr unsigned int kCount = 10003;
    constexpr ai_real kMax = std::numeric_limits<ai_real>::max();
    uint32_t state = 20261227u;

    ScopedMeshVertices scoped(*mMesh, kCount);
    std::vector<aiVector3D> &vertices = scoped.vertices();
    aiVector3D refMin(kMax, kMax, kMax);
    aiVector3D refMax(-kMax, -kMax, -kMax);
    for (unsigned int i = 0; i < kCount; ++i) {
        const aiVector3D v(nextDeterministicCoord(state), nextDeterministicCoord(state), nextDeterministicCoord(state));
        vertices[i] = v;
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
