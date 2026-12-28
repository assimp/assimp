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

#ifndef ASSIMP_BUILD_NO_GENBOUNDINGBOXES_PROCESS

#include "PostProcessing/GenBoundingBoxesProcess.h"

#include <assimp/postprocess.h>
#include <assimp/scene.h>

#include <array>
#include <limits>

#if defined(__SSE2__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
#define ASSIMP_GENBB_HAS_SSE2 1
#include <emmintrin.h>
#if !defined(ASSIMP_DOUBLE_PRECISION) && defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__)) && !defined(__EMSCRIPTEN__)
#define ASSIMP_GENBB_HAS_AVX_DISPATCH 1
#include <immintrin.h>
#endif
#endif

namespace Assimp {

namespace {

inline ai_real minVal(ai_real value, ai_real current) {
    return value < current ? value : current;
}

inline ai_real maxVal(ai_real value, ai_real current) {
    return value > current ? value : current;
}

inline void checkMeshScalarTail(const aiMesh &mesh, unsigned int start, aiVector3D &min, aiVector3D &max) {
    const aiVector3D *vertices = mesh.mVertices;
    const unsigned int count = mesh.mNumVertices;
    ai_real minX = min.x;
    ai_real minY = min.y;
    ai_real minZ = min.z;
    ai_real maxX = max.x;
    ai_real maxY = max.y;
    ai_real maxZ = max.z;
    for (unsigned int i = start; i < count; ++i) {
        const aiVector3D &v = vertices[i];
        minX = minVal(v.x, minX);
        minY = minVal(v.y, minY);
        minZ = minVal(v.z, minZ);
        maxX = maxVal(v.x, maxX);
        maxY = maxVal(v.y, maxY);
        maxZ = maxVal(v.z, maxZ);
    }
    min.x = minX;
    min.y = minY;
    min.z = minZ;
    max.x = maxX;
    max.y = maxY;
    max.z = maxZ;
}

#if defined(ASSIMP_GENBB_HAS_AVX_DISPATCH)
__attribute__((target("avx"))) unsigned int checkMeshAvxFloat(const aiMesh &mesh, aiVector3D &min, aiVector3D &max) {
    // Process 8 vertices (24 floats) per iteration using 3 unaligned 256-bit loads with zero shuffles.
    // v0: [x0 y0 z0 x1 y1 z1 x2 y2]
    // v1: [z2 x3 y3 z3 x4 y4 z4 x5]
    // v2: [y5 z5 x6 y6 z6 x7 y7 z7]
    // Operand order keeps the loaded value first so _mm256_min_ps/_mm256_max_ps preserve NaN accumulators.
    const unsigned int n = mesh.mNumVertices;
    const aiVector3D *cur = mesh.mVertices;
    const float minX = min.x;
    const float minY = min.y;
    const float minZ = min.z;
    const float maxX = max.x;
    const float maxY = max.y;
    const float maxZ = max.z;
    __m256 min0 = _mm256_set_ps(minY, minX, minZ, minY, minX, minZ, minY, minX);
    __m256 min1 = _mm256_set_ps(minX, minZ, minY, minX, minZ, minY, minX, minZ);
    __m256 min2 = _mm256_set_ps(minZ, minY, minX, minZ, minY, minX, minZ, minY);
    __m256 max0 = _mm256_set_ps(maxY, maxX, maxZ, maxY, maxX, maxZ, maxY, maxX);
    __m256 max1 = _mm256_set_ps(maxX, maxZ, maxY, maxX, maxZ, maxY, maxX, maxZ);
    __m256 max2 = _mm256_set_ps(maxZ, maxY, maxX, maxZ, maxY, maxX, maxZ, maxY);

    unsigned int i = 0;
    for (; n - i >= 8; i += 8, cur += 8) {
        const __m256 v0 = _mm256_setr_ps(cur[0].x, cur[0].y, cur[0].z, cur[1].x, cur[1].y, cur[1].z, cur[2].x, cur[2].y);
        const __m256 v1 = _mm256_setr_ps(cur[2].z, cur[3].x, cur[3].y, cur[3].z, cur[4].x, cur[4].y, cur[4].z, cur[5].x);
        const __m256 v2 = _mm256_setr_ps(cur[5].y, cur[5].z, cur[6].x, cur[6].y, cur[6].z, cur[7].x, cur[7].y, cur[7].z);
        min0 = _mm256_min_ps(v0, min0);
        max0 = _mm256_max_ps(v0, max0);
        min1 = _mm256_min_ps(v1, min1);
        max1 = _mm256_max_ps(v1, max1);
        min2 = _mm256_min_ps(v2, min2);
        max2 = _mm256_max_ps(v2, max2);
    }

    alignas(32) std::array<float, 8> mn0;
    alignas(32) std::array<float, 8> mn1;
    alignas(32) std::array<float, 8> mn2;
    alignas(32) std::array<float, 8> mx0;
    alignas(32) std::array<float, 8> mx1;
    alignas(32) std::array<float, 8> mx2;
    _mm256_store_ps(mn0.data(), min0);
    _mm256_store_ps(mn1.data(), min1);
    _mm256_store_ps(mn2.data(), min2);
    _mm256_store_ps(mx0.data(), max0);
    _mm256_store_ps(mx1.data(), max1);
    _mm256_store_ps(mx2.data(), max2);

    min.x = minVal(mn2[5], minVal(mn2[2], minVal(mn1[7], minVal(mn1[4], minVal(mn1[1], minVal(mn0[6], minVal(mn0[3], mn0[0])))))));
    min.y = minVal(mn2[6], minVal(mn2[3], minVal(mn2[0], minVal(mn1[5], minVal(mn1[2], minVal(mn0[7], minVal(mn0[4], mn0[1])))))));
    min.z = minVal(mn2[7], minVal(mn2[4], minVal(mn2[1], minVal(mn1[6], minVal(mn1[3], minVal(mn1[0], minVal(mn0[5], mn0[2])))))));
    max.x = maxVal(mx2[5], maxVal(mx2[2], maxVal(mx1[7], maxVal(mx1[4], maxVal(mx1[1], maxVal(mx0[6], maxVal(mx0[3], mx0[0])))))));
    max.y = maxVal(mx2[6], maxVal(mx2[3], maxVal(mx2[0], maxVal(mx1[5], maxVal(mx1[2], maxVal(mx0[7], maxVal(mx0[4], mx0[1])))))));
    max.z = maxVal(mx2[7], maxVal(mx2[4], maxVal(mx2[1], maxVal(mx1[6], maxVal(mx1[3], maxVal(mx1[0], maxVal(mx0[5], mx0[2])))))));

    return i;
}
#endif // ASSIMP_GENBB_HAS_AVX_DISPATCH

#if defined(ASSIMP_GENBB_HAS_SSE2) && !defined(ASSIMP_DOUBLE_PRECISION)
unsigned int checkMeshSse2Float(const aiMesh &mesh, aiVector3D &min, aiVector3D &max) {
    // Process 4 vertices (12 floats) per 3 loads with zero shuffles (unrolled 2x for ILP).
    // v0: [x0 y0 z0 x1]   v1: [y1 z1 x2 y2]   v2: [z2 x3 y3 z3]
    const unsigned int n = mesh.mNumVertices;
    const aiVector3D *cur = mesh.mVertices;
    const float minX = min.x;
    const float minY = min.y;
    const float minZ = min.z;
    const float maxX = max.x;
    const float maxY = max.y;
    const float maxZ = max.z;
    __m128 min0 = _mm_set_ps(minX, minZ, minY, minX);
    __m128 min1 = _mm_set_ps(minY, minX, minZ, minY);
    __m128 min2 = _mm_set_ps(minZ, minY, minX, minZ);
    __m128 max0 = _mm_set_ps(maxX, maxZ, maxY, maxX);
    __m128 max1 = _mm_set_ps(maxY, maxX, maxZ, maxY);
    __m128 max2 = _mm_set_ps(maxZ, maxY, maxX, maxZ);

    unsigned int i = 0;
    for (; n - i >= 8; i += 8, cur += 8) {
        const __m128 v0 = _mm_setr_ps(cur[0].x, cur[0].y, cur[0].z, cur[1].x);
        const __m128 v1 = _mm_setr_ps(cur[1].y, cur[1].z, cur[2].x, cur[2].y);
        const __m128 v2 = _mm_setr_ps(cur[2].z, cur[3].x, cur[3].y, cur[3].z);
        const __m128 v3 = _mm_setr_ps(cur[4].x, cur[4].y, cur[4].z, cur[5].x);
        const __m128 v4 = _mm_setr_ps(cur[5].y, cur[5].z, cur[6].x, cur[6].y);
        const __m128 v5 = _mm_setr_ps(cur[6].z, cur[7].x, cur[7].y, cur[7].z);
        min0 = _mm_min_ps(v0, min0);
        max0 = _mm_max_ps(v0, max0);
        min1 = _mm_min_ps(v1, min1);
        max1 = _mm_max_ps(v1, max1);
        min2 = _mm_min_ps(v2, min2);
        max2 = _mm_max_ps(v2, max2);
        min0 = _mm_min_ps(v3, min0);
        max0 = _mm_max_ps(v3, max0);
        min1 = _mm_min_ps(v4, min1);
        max1 = _mm_max_ps(v4, max1);
        min2 = _mm_min_ps(v5, min2);
        max2 = _mm_max_ps(v5, max2);
    }
    for (; n - i >= 4; i += 4, cur += 4) {
        const __m128 v0 = _mm_setr_ps(cur[0].x, cur[0].y, cur[0].z, cur[1].x);
        const __m128 v1 = _mm_setr_ps(cur[1].y, cur[1].z, cur[2].x, cur[2].y);
        const __m128 v2 = _mm_setr_ps(cur[2].z, cur[3].x, cur[3].y, cur[3].z);
        min0 = _mm_min_ps(v0, min0);
        max0 = _mm_max_ps(v0, max0);
        min1 = _mm_min_ps(v1, min1);
        max1 = _mm_max_ps(v1, max1);
        min2 = _mm_min_ps(v2, min2);
        max2 = _mm_max_ps(v2, max2);
    }

    alignas(16) std::array<float, 4> mn0;
    alignas(16) std::array<float, 4> mn1;
    alignas(16) std::array<float, 4> mn2;
    alignas(16) std::array<float, 4> mx0;
    alignas(16) std::array<float, 4> mx1;
    alignas(16) std::array<float, 4> mx2;
    _mm_store_ps(mn0.data(), min0);
    _mm_store_ps(mn1.data(), min1);
    _mm_store_ps(mn2.data(), min2);
    _mm_store_ps(mx0.data(), max0);
    _mm_store_ps(mx1.data(), max1);
    _mm_store_ps(mx2.data(), max2);

    min.x = minVal(mn2[1], minVal(mn1[2], minVal(mn0[3], mn0[0])));
    min.y = minVal(mn2[2], minVal(mn1[3], minVal(mn1[0], mn0[1])));
    min.z = minVal(mn2[3], minVal(mn2[0], minVal(mn1[1], mn0[2])));
    max.x = maxVal(mx2[1], maxVal(mx1[2], maxVal(mx0[3], mx0[0])));
    max.y = maxVal(mx2[2], maxVal(mx1[3], maxVal(mx1[0], mx0[1])));
    max.z = maxVal(mx2[3], maxVal(mx2[0], maxVal(mx1[1], mx0[2])));

    return i;
}
#endif // ASSIMP_GENBB_HAS_SSE2 && !ASSIMP_DOUBLE_PRECISION

#if defined(ASSIMP_GENBB_HAS_SSE2) && defined(ASSIMP_DOUBLE_PRECISION)
unsigned int checkMeshSse2Double(const aiMesh &mesh, aiVector3D &min, aiVector3D &max) {
    // Process 2 vertices (6 doubles) per 3 loads with zero shuffles (unrolled 2x for ILP).
    // v0: [x0 y0]   v1: [z0 x1]   v2: [y1 z1]
    const unsigned int n = mesh.mNumVertices;
    const aiVector3D *cur = mesh.mVertices;
    const double minX = min.x;
    const double minY = min.y;
    const double minZ = min.z;
    const double maxX = max.x;
    const double maxY = max.y;
    const double maxZ = max.z;
    __m128d min0 = _mm_set_pd(minY, minX);
    __m128d min1 = _mm_set_pd(minX, minZ);
    __m128d min2 = _mm_set_pd(minZ, minY);
    __m128d max0 = _mm_set_pd(maxY, maxX);
    __m128d max1 = _mm_set_pd(maxX, maxZ);
    __m128d max2 = _mm_set_pd(maxZ, maxY);

    unsigned int i = 0;
    for (; n - i >= 4; i += 4, cur += 4) {
        const __m128d v0 = _mm_setr_pd(cur[0].x, cur[0].y);
        const __m128d v1 = _mm_setr_pd(cur[0].z, cur[1].x);
        const __m128d v2 = _mm_setr_pd(cur[1].y, cur[1].z);
        const __m128d v3 = _mm_setr_pd(cur[2].x, cur[2].y);
        const __m128d v4 = _mm_setr_pd(cur[2].z, cur[3].x);
        const __m128d v5 = _mm_setr_pd(cur[3].y, cur[3].z);
        min0 = _mm_min_pd(v0, min0);
        max0 = _mm_max_pd(v0, max0);
        min1 = _mm_min_pd(v1, min1);
        max1 = _mm_max_pd(v1, max1);
        min2 = _mm_min_pd(v2, min2);
        max2 = _mm_max_pd(v2, max2);
        min0 = _mm_min_pd(v3, min0);
        max0 = _mm_max_pd(v3, max0);
        min1 = _mm_min_pd(v4, min1);
        max1 = _mm_max_pd(v4, max1);
        min2 = _mm_min_pd(v5, min2);
        max2 = _mm_max_pd(v5, max2);
    }
    for (; n - i >= 2; i += 2, cur += 2) {
        const __m128d v0 = _mm_setr_pd(cur[0].x, cur[0].y);
        const __m128d v1 = _mm_setr_pd(cur[0].z, cur[1].x);
        const __m128d v2 = _mm_setr_pd(cur[1].y, cur[1].z);
        min0 = _mm_min_pd(v0, min0);
        max0 = _mm_max_pd(v0, max0);
        min1 = _mm_min_pd(v1, min1);
        max1 = _mm_max_pd(v1, max1);
        min2 = _mm_min_pd(v2, min2);
        max2 = _mm_max_pd(v2, max2);
    }

    alignas(16) std::array<double, 2> mn0;
    alignas(16) std::array<double, 2> mn1;
    alignas(16) std::array<double, 2> mn2;
    alignas(16) std::array<double, 2> mx0;
    alignas(16) std::array<double, 2> mx1;
    alignas(16) std::array<double, 2> mx2;
    _mm_store_pd(mn0.data(), min0);
    _mm_store_pd(mn1.data(), min1);
    _mm_store_pd(mn2.data(), min2);
    _mm_store_pd(mx0.data(), max0);
    _mm_store_pd(mx1.data(), max1);
    _mm_store_pd(mx2.data(), max2);

    min.x = minVal(mn1[1], mn0[0]);
    min.y = minVal(mn2[0], mn0[1]);
    min.z = minVal(mn2[1], mn1[0]);
    max.x = maxVal(mx1[1], mx0[0]);
    max.y = maxVal(mx2[0], mx0[1]);
    max.z = maxVal(mx2[1], mx1[0]);

    return i;
}
#endif // ASSIMP_GENBB_HAS_SSE2 && ASSIMP_DOUBLE_PRECISION

} // namespace

bool GenBoundingBoxesProcess::IsActive(unsigned int pFlags) const {
    return 0 != (pFlags & aiProcess_GenBoundingBoxes);
}

void checkMesh(aiMesh *mesh, aiVector3D &min, aiVector3D &max) {
    ai_assert(nullptr != mesh);

    const unsigned int numVertices = mesh->mNumVertices;
    if (0 == numVertices || nullptr == mesh->mVertices) {
        return;
    }

    static_assert(sizeof(aiVector3D) == 3 * sizeof(ai_real), "aiVector3D must be tightly packed");
    unsigned int done = 0;

#if defined(ASSIMP_GENBB_HAS_SSE2) && !defined(ASSIMP_DOUBLE_PRECISION)
#if defined(ASSIMP_GENBB_HAS_AVX_DISPATCH)
    if (static const bool hasAvx = __builtin_cpu_supports("avx"); hasAvx && numVertices >= 128) {
        done = checkMeshAvxFloat(*mesh, min, max);
    } else
#endif
            if (numVertices >= 4) {
        done = checkMeshSse2Float(*mesh, min, max);
    }
#elif defined(ASSIMP_GENBB_HAS_SSE2) && defined(ASSIMP_DOUBLE_PRECISION)
    if (numVertices >= 2) {
        done = checkMeshSse2Double(*mesh, min, max);
    }
#endif

    checkMeshScalarTail(*mesh, done, min, max);
}

void GenBoundingBoxesProcess::Execute(aiScene *pScene) {
    if (nullptr == pScene) {
        return;
    }

    for (unsigned int i = 0; i < pScene->mNumMeshes; ++i) {
        aiMesh *mesh = pScene->mMeshes[i];
        if (nullptr == mesh || 0 == mesh->mNumVertices) {
            continue;
        }

        constexpr ai_real kMaxVal = std::numeric_limits<ai_real>::max();
        aiVector3D min(kMaxVal, kMaxVal, kMaxVal), max(-kMaxVal, -kMaxVal, -kMaxVal);
        checkMesh(mesh, min, max);
        mesh->mAABB.mMin = min;
        mesh->mAABB.mMax = max;
    }
}

} // Namespace Assimp

#endif // ASSIMP_BUILD_NO_GENBOUNDINGBOXES_PROCESS
