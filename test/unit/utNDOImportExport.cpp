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

#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <assimp/Importer.hpp>

using namespace Assimp;

TEST(utNDOImportExport, importMalformedEdgeIndex) {
    Assimp::Importer importer;
    // An edge whose linked next-edge index points past the edge table must not
    // be dereferenced while walking the face edge loop.
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/NDO/malformed_edge_index.ndo", 0);
    EXPECT_NE(nullptr, scene);
}

TEST(utNDOImportExport, importDanglingVertexIndex) {
    Assimp::Importer importer;
    // An edge whose next-vertex index points past the vertex table must not
    // leave a face index behind that has no vertex to refer to.
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/NDO/dangling_vertex_index.ndo", 0);
    ASSERT_NE(nullptr, scene);
    for (unsigned int m = 0; m < scene->mNumMeshes; ++m) {
        const aiMesh *mesh = scene->mMeshes[m];
        for (unsigned int f = 0; f < mesh->mNumFaces; ++f) {
            for (unsigned int i = 0; i < mesh->mFaces[f].mNumIndices; ++i) {
                EXPECT_LT(mesh->mFaces[f].mIndices[i], mesh->mNumVertices);
            }
        }
    }
}

TEST(utNDOImportExport, importCyclicFaceEdgeLoop) {
    std::vector<uint8_t> data;
    auto pushU1 = [&data](uint8_t v) { data.push_back(v); };
    auto pushU4 = [&data](uint32_t v) {
        data.push_back(static_cast<uint8_t>((v >> 24) & 0xff));
        data.push_back(static_cast<uint8_t>((v >> 16) & 0xff));
        data.push_back(static_cast<uint8_t>((v >> 8) & 0xff));
        data.push_back(static_cast<uint8_t>(v & 0xff));
    };
    auto pushEdge = [&](uint32_t faceKey, uint32_t nextEdge) {
        pushU4(0); // v0
        pushU4(0); // v1
        pushU4(faceKey);
        pushU4(faceKey);
        pushU4(nextEdge);
        pushU4(nextEdge);
        pushU4(0);
        pushU4(0);
        pushU1(0); // hard
        for (int i = 0; i < 8; ++i) {
            pushU1(0); // color
        }
    };

    const char header[] = "nendo 1.2";
    data.insert(data.end(), header, header + sizeof(header) - 1);
    pushU4(0); // flags + v1.2 extra flags
    pushU1(1); // 1 object

    pushU1(1); // non-empty object
    pushU4(4); // name length
    const char name[] = "test";
    data.insert(data.end(), name, name + sizeof(name) - 1);
    data.resize(data.size() + 76, 0); // skipped bytes

    pushU4(2); // 2 edges
    pushEdge(0, 1); // edge 0 -> edge 1
    pushEdge(1, 1); // edge 1 -> edge 1 (cycle not returning to edge 0)

    pushU4(0); // 0 faces
    pushU4(1); // 1 vertex
    pushU4(0); // vertex id
    pushU4(0); // x
    pushU4(0); // y
    pushU4(0); // z
    pushU4(0); // uv count
    pushU4(0); // uv count
    pushU1(0); // no texture

    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(data.data(), data.size(), 0, "ndo");
    ASSERT_NE(nullptr, scene);
    ASSERT_EQ(1u, scene->mNumMeshes);
    const aiMesh *mesh = scene->mMeshes[0];
    ASSERT_EQ(2u, mesh->mNumFaces);
    EXPECT_EQ(2u, mesh->mFaces[0].mNumIndices);
    EXPECT_EQ(1u, mesh->mFaces[1].mNumIndices);
    EXPECT_EQ(3u, mesh->mNumVertices);
}
