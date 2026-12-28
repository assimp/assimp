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

#include <cstdint>
#include <cstring>
#include <vector>

using namespace Assimp;

class utB3DImportExport : public AbstractImportExportBase {
public:
    virtual bool importerTest() {
        Assimp::Importer importer;
        const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/B3D/WusonBlitz.b3d", aiProcess_ValidateDataStructure);
        return nullptr != scene;
    }
};

TEST_F(utB3DImportExport, importB3DFromFileTest) {
    EXPECT_TRUE(importerTest());
}

#ifndef ASSIMP_BUILD_NO_B3D_IMPORTER
namespace {

void appendU32(std::vector<uint8_t> &buf, uint32_t v) {
    buf.push_back(static_cast<uint8_t>(v & 0xffu));
    buf.push_back(static_cast<uint8_t>((v >> 8) & 0xffu));
    buf.push_back(static_cast<uint8_t>((v >> 16) & 0xffu));
    buf.push_back(static_cast<uint8_t>((v >> 24) & 0xffu));
}

void appendF32(std::vector<uint8_t> &buf, float v) {
    uint32_t bits = 0;
    std::memcpy(&bits, &v, sizeof(bits));
    appendU32(buf, bits);
}

std::vector<uint8_t> makeChunk(const char tag[4], const std::vector<uint8_t> &payload) {
    std::vector<uint8_t> out;
    out.reserve(8 + payload.size());
    out.insert(out.end(), tag, tag + 4);
    appendU32(out, static_cast<uint32_t>(payload.size()));
    out.insert(out.end(), payload.begin(), payload.end());
    return out;
}

std::vector<uint8_t> makeNodePayload(const char *name, const std::vector<uint8_t> &children = {}) {
    std::vector<uint8_t> payload;
    payload.insert(payload.end(), name, name + std::strlen(name) + 1);
    // translation (0, 0, 0)
    appendF32(payload, 0.0f);
    appendF32(payload, 0.0f);
    appendF32(payload, 0.0f);
    // scale (1, 1, 1)
    appendF32(payload, 1.0f);
    appendF32(payload, 1.0f);
    appendF32(payload, 1.0f);
    // rotation quaternion (w=1, x=0, y=0, z=0)
    appendF32(payload, 1.0f);
    appendF32(payload, 0.0f);
    appendF32(payload, 0.0f);
    appendF32(payload, 0.0f);
    payload.insert(payload.end(), children.begin(), children.end());
    return payload;
}

std::vector<uint8_t> makeTriangleMeshChunk() {
    std::vector<uint8_t> vrts;
    appendU32(vrts, 0); // flags
    appendU32(vrts, 0); // tcsets
    appendU32(vrts, 0); // tcsize
    const float coords[9] = { 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 1.f, 0.f };
    for (float c : coords) {
        appendF32(vrts, c);
    }

    std::vector<uint8_t> tris;
    appendU32(tris, 0xffffffffu); // brush id (-1)
    appendU32(tris, 0);
    appendU32(tris, 1);
    appendU32(tris, 2);

    std::vector<uint8_t> meshPayload;
    appendU32(meshPayload, 0xffffffffu); // brush id (-1)
    auto vrtsChunk = makeChunk("VRTS", vrts);
    auto trisChunk = makeChunk("TRIS", tris);
    meshPayload.insert(meshPayload.end(), vrtsChunk.begin(), vrtsChunk.end());
    meshPayload.insert(meshPayload.end(), trisChunk.begin(), trisChunk.end());
    return makeChunk("MESH", meshPayload);
}

} // namespace

TEST_F(utB3DImportExport, failedImportWithChildNodeDoesNotLeakOrDoubleFree) {
    // Parent NODE containing a child NODE, with no meshes so ReadBB3D fails
    // after both nodes are allocated and linked into a parent/child tree.
    auto childNode = makeChunk("NODE", makeNodePayload("child"));
    auto rootNode = makeChunk("NODE", makeNodePayload("root", childNode));
    std::vector<uint8_t> bb3dPayload;
    appendU32(bb3dPayload, 1); // version
    bb3dPayload.insert(bb3dPayload.end(), rootNode.begin(), rootNode.end());
    auto badB3d = makeChunk("BB3D", bb3dPayload);

    // Valid minimal B3D to verify the same Importer remains usable afterwards.
    auto validNode = makeChunk("NODE", makeNodePayload("root", makeTriangleMeshChunk()));
    std::vector<uint8_t> validPayload;
    appendU32(validPayload, 1); // version
    validPayload.insert(validPayload.end(), validNode.begin(), validNode.end());
    auto validB3d = makeChunk("BB3D", validPayload);

    Assimp::Importer importer;
    EXPECT_EQ(nullptr, importer.ReadFileFromMemory(badB3d.data(), badB3d.size(), 0, "b3d"));
    // Reusing the same importer used to double-free the child node via
    // DeleteAllBarePointers(mNodes) after deleting its parent.
    EXPECT_EQ(nullptr, importer.ReadFileFromMemory(badB3d.data(), badB3d.size(), 0, "b3d"));

    const aiScene *scene = importer.ReadFileFromMemory(validB3d.data(), validB3d.size(), aiProcess_ValidateDataStructure, "b3d");
    ASSERT_NE(nullptr, scene);
    EXPECT_EQ(1u, scene->mNumMeshes);
}

TEST_F(utB3DImportExport, multipleTopLevelNodeChunksRejected) {
    // Two sibling top-level NODE chunks inside BB3D: previously only the first
    // became mRootNode while the second subtree was leaked.
    auto node1 = makeChunk("NODE", makeNodePayload("root1", makeTriangleMeshChunk()));
    auto node2 = makeChunk("NODE", makeNodePayload("root2"));
    std::vector<uint8_t> bb3dPayload;
    appendU32(bb3dPayload, 1); // version
    bb3dPayload.insert(bb3dPayload.end(), node1.begin(), node1.end());
    bb3dPayload.insert(bb3dPayload.end(), node2.begin(), node2.end());
    auto b3d = makeChunk("BB3D", bb3dPayload);

    Assimp::Importer importer;
    EXPECT_EQ(nullptr, importer.ReadFileFromMemory(b3d.data(), b3d.size(), 0, "b3d"));
}
#endif // !ASSIMP_BUILD_NO_B3D_IMPORTER
