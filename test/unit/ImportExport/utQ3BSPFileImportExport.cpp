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

#include <climits>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

using namespace Assimp;

class utQ3BSPImportExport : public AbstractImportExportBase {
public:
    virtual bool importerTest() {
        Assimp::Importer importer;
        const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_NONBSD_DIR "/PK3/SGDTT3.pk3", 0);
        return nullptr != scene;
    }
};

TEST_F(utQ3BSPImportExport, importerTest) {
    EXPECT_TRUE(importerTest());
}

TEST_F(utQ3BSPImportExport, rejectMisalignedMeshVertsLump) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(
            ASSIMP_TEST_MODELS_NONBSD_DIR "/PK3/invalid_meshverts_size.pk3", 0);
    EXPECT_EQ(nullptr, scene);
}

TEST_F(utQ3BSPImportExport, importMalformedLumpOutOfBounds) {
    // A lump whose iOffset + iSize extends past the loaded file must be rejected
    // instead of reading off the end of the data buffer.
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/Q3BSP/malformed_lump_oob.pk3", 0);
    EXPECT_EQ(nullptr, scene);
}

TEST_F(utQ3BSPImportExport, importTruncatedLumpTable) {
    // The .bsp holds only the 8-byte header, so the lump directory that follows it
    // is missing entirely. The file must be rejected before the lump table is read.
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/Q3BSP/truncated_lump_table.pk3", 0);
    EXPECT_EQ(nullptr, scene);
}

#ifndef ASSIMP_BUILD_NO_Q3BSP_IMPORTER

namespace {

constexpr size_t kNumLumps = 17;
constexpr size_t kLumpTextures = 1;
constexpr size_t kLumpVertices = 10;
constexpr size_t kLumpMeshVerts = 11;
constexpr size_t kLumpFaces = 13;
constexpr size_t kLumpLightmaps = 14;
constexpr size_t kVertexSize = 44;
constexpr size_t kFaceSize = 104;
constexpr size_t kTextureSize = 72;
constexpr size_t kLightmapSize = 128 * 128 * 3;

void appendU16(std::vector<uint8_t> &buf, uint16_t v) {
    buf.push_back(static_cast<uint8_t>(v & 0xffu));
    buf.push_back(static_cast<uint8_t>((v >> 8) & 0xffu));
}

void appendU32(std::vector<uint8_t> &buf, uint32_t v) {
    buf.push_back(static_cast<uint8_t>(v & 0xffu));
    buf.push_back(static_cast<uint8_t>((v >> 8) & 0xffu));
    buf.push_back(static_cast<uint8_t>((v >> 16) & 0xffu));
    buf.push_back(static_cast<uint8_t>((v >> 24) & 0xffu));
}

void writeI32(std::vector<uint8_t> &buf, size_t offset, int32_t v) {
    const uint32_t u = static_cast<uint32_t>(v);
    buf[offset + 0] = static_cast<uint8_t>(u & 0xffu);
    buf[offset + 1] = static_cast<uint8_t>((u >> 8) & 0xffu);
    buf[offset + 2] = static_cast<uint8_t>((u >> 16) & 0xffu);
    buf[offset + 3] = static_cast<uint8_t>((u >> 24) & 0xffu);
}

void writeF32(std::vector<uint8_t> &buf, size_t offset, float v) {
    uint32_t u = 0;
    std::memcpy(&u, &v, sizeof(u));
    writeI32(buf, offset, static_cast<int32_t>(u));
}

uint32_t computeCrc32(const uint8_t *data, size_t size) {
    uint32_t crc = 0xffffffffu;
    for (size_t i = 0; i < size; ++i) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc & 1u) ? ((crc >> 1) ^ 0xedb88320u) : (crc >> 1);
        }
    }
    return ~crc;
}

// Wrap a single file entry into an uncompressed (store-mode) PK3 / ZIP archive.
std::vector<uint8_t> buildPk3Archive(const std::string &entryName, const std::vector<uint8_t> &payload) {
    std::vector<uint8_t> zip;
    const uint32_t crc = computeCrc32(payload.data(), payload.size());
    const uint32_t sz = static_cast<uint32_t>(payload.size());
    const uint16_t nameLen = static_cast<uint16_t>(entryName.size());

    // Local file header
    appendU32(zip, 0x04034b50u);
    appendU16(zip, 20);
    appendU16(zip, 0);
    appendU16(zip, 0); // store
    appendU16(zip, 0);
    appendU16(zip, 0);
    appendU32(zip, crc);
    appendU32(zip, sz);
    appendU32(zip, sz);
    appendU16(zip, nameLen);
    appendU16(zip, 0);
    zip.insert(zip.end(), entryName.begin(), entryName.end());
    zip.insert(zip.end(), payload.begin(), payload.end());

    // Central directory header
    const uint32_t cdOffset = static_cast<uint32_t>(zip.size());
    appendU32(zip, 0x02014b50u);
    appendU16(zip, 20);
    appendU16(zip, 20);
    appendU16(zip, 0);
    appendU16(zip, 0);
    appendU16(zip, 0);
    appendU16(zip, 0);
    appendU32(zip, crc);
    appendU32(zip, sz);
    appendU32(zip, sz);
    appendU16(zip, nameLen);
    appendU16(zip, 0);
    appendU16(zip, 0);
    appendU16(zip, 0);
    appendU16(zip, 0);
    appendU32(zip, 0);
    appendU32(zip, 0); // local header offset
    zip.insert(zip.end(), entryName.begin(), entryName.end());
    const uint32_t cdSize = static_cast<uint32_t>(zip.size()) - cdOffset;

    // End of central directory record
    appendU32(zip, 0x06054b50u);
    appendU16(zip, 0);
    appendU16(zip, 0);
    appendU16(zip, 1);
    appendU16(zip, 1);
    appendU32(zip, cdSize);
    appendU32(zip, cdOffset);
    appendU16(zip, 0);
    return zip;
}

struct TestBspFace {
    int32_t textureId = -1;
    int32_t type = 1; // Polygon
    int32_t vertexIndex = 0;
    int32_t numVerts = 3;
    int32_t faceVertexIndex = 0;
    int32_t numFaceVerts = 3;
    int32_t lightmapId = -1;
};

std::vector<uint8_t> buildBspFile(const std::vector<TestBspFace> &faces,
                                  const std::vector<int32_t> &meshVerts,
                                  size_t numVertices,
                                  const std::vector<std::vector<uint8_t>> &rawTextures = {},
                                  size_t numLightmaps = 0) {
    std::vector<uint8_t> bsp(8 + kNumLumps * 8, 0);
    bsp[0] = 'I';
    bsp[1] = 'B';
    bsp[2] = 'S';
    bsp[3] = 'P';
    writeI32(bsp, 4, 46);

    auto appendLump = [&](size_t lumpIdx, const std::vector<uint8_t> &data) {
        const int32_t offset = static_cast<int32_t>(bsp.size());
        const int32_t size = static_cast<int32_t>(data.size());
        writeI32(bsp, 8 + lumpIdx * 8, offset);
        writeI32(bsp, 8 + lumpIdx * 8 + 4, size);
        bsp.insert(bsp.end(), data.begin(), data.end());
    };

    if (!rawTextures.empty()) {
        std::vector<uint8_t> texLump;
        for (const auto &rawTex : rawTextures) {
            texLump.insert(texLump.end(), rawTex.begin(), rawTex.end());
        }
        appendLump(kLumpTextures, texLump);
    }

    std::vector<uint8_t> vertLump(numVertices * kVertexSize, 0);
    for (size_t i = 0; i < numVertices; ++i) {
        writeF32(vertLump, i * kVertexSize + 0, static_cast<float>(i));
        writeF32(vertLump, i * kVertexSize + 4, static_cast<float>(i % 2));
        writeF32(vertLump, i * kVertexSize + 8, 0.0f);
        writeF32(vertLump, i * kVertexSize + 36, 1.0f); // normal.z
    }
    appendLump(kLumpVertices, vertLump);

    std::vector<uint8_t> mvLump(meshVerts.size() * 4, 0);
    for (size_t i = 0; i < meshVerts.size(); ++i) {
        writeI32(mvLump, i * 4, meshVerts[i]);
    }
    appendLump(kLumpMeshVerts, mvLump);

    std::vector<uint8_t> faceLump(faces.size() * kFaceSize, 0);
    for (size_t i = 0; i < faces.size(); ++i) {
        const size_t base = i * kFaceSize;
        writeI32(faceLump, base + 0, faces[i].textureId);
        writeI32(faceLump, base + 4, -1);
        writeI32(faceLump, base + 8, faces[i].type);
        writeI32(faceLump, base + 12, faces[i].vertexIndex);
        writeI32(faceLump, base + 16, faces[i].numVerts);
        writeI32(faceLump, base + 20, faces[i].faceVertexIndex);
        writeI32(faceLump, base + 24, faces[i].numFaceVerts);
        writeI32(faceLump, base + 28, faces[i].lightmapId);
    }
    appendLump(kLumpFaces, faceLump);

    if (numLightmaps > 0) {
        std::vector<uint8_t> lmLump(numLightmaps * kLightmapSize, 0x80);
        appendLump(kLumpLightmaps, lmLump);
    }

    return bsp;
}

} // namespace

TEST_F(utQ3BSPImportExport, reuseImporterAcrossMultipleImports) {
    // Reusing one Assimp::Importer across two Q3BSP imports previously caused a
    // heap-use-after-free in m_MaterialLookupMap (clear() freed values without
    // clearing the map) and a double-free of aiTexture* pointers retained in mTextures.
    TestBspFace face;
    face.lightmapId = 0;
    const auto bsp = buildBspFile({ face }, { 0, 1, 2 }, 3, {}, 1);
    const auto pk3 = buildPk3Archive("maps/test.bsp", bsp);

    Assimp::Importer importer;
    const aiScene *first = importer.ReadFileFromMemory(pk3.data(), pk3.size(), 0, "pk3");
    ASSERT_NE(nullptr, first);
    EXPECT_EQ(1u, first->mNumMeshes);
    EXPECT_EQ(1u, first->mNumTextures);

    const aiScene *second = importer.ReadFileFromMemory(pk3.data(), pk3.size(), 0, "pk3");
    ASSERT_NE(nullptr, second);
    EXPECT_EQ(1u, second->mNumMeshes);
    EXPECT_EQ(1u, second->mNumTextures);
}

TEST_F(utQ3BSPImportExport, outOfRangeTextureIdDoesNotReadOutOfBounds) {
    // Faces with texture IDs outside m_Textures (both >= size and < -1) must be
    // ignored in createMaterials() instead of indexing m_Textures out of bounds.
    std::vector<uint8_t> validTex(kTextureSize, 0);
    std::memcpy(validTex.data(), "wall", 4);
    TestBspFace highTex;
    highTex.textureId = 5;
    TestBspFace negTex;
    negTex.textureId = -2;
    const auto bsp = buildBspFile({ highTex, negTex }, { 0, 1, 2 }, 3, { validTex });
    const auto pk3 = buildPk3Archive("maps/test.bsp", bsp);

    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(pk3.data(), pk3.size(), aiProcess_ValidateDataStructure, "pk3");
    ASSERT_NE(nullptr, scene);
    EXPECT_EQ(2u, scene->mNumMeshes);
}

TEST_F(utQ3BSPImportExport, unterminatedTextureNameDoesNotReadOutOfBounds) {
    // sQ3BSPTexture::strName is a fixed 64-byte field copied verbatim from the BSP.
    // Missing a NUL byte must not read past the end of sQ3BSPTexture.
    std::vector<uint8_t> rawTex(kTextureSize, static_cast<uint8_t>('A'));
    TestBspFace face;
    face.textureId = 0;
    const auto bsp = buildBspFile({ face }, { 0, 1, 2 }, 3, { rawTex });
    const auto pk3 = buildPk3Archive("maps/test.bsp", bsp);

    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(pk3.data(), pk3.size(), aiProcess_ValidateDataStructure, "pk3");
    ASSERT_NE(nullptr, scene);
    EXPECT_EQ(1u, scene->mNumMeshes);
}

TEST_F(utQ3BSPImportExport, negativeFaceVertexCountDoesNotOverflowMeshBuffers) {
    // A negative iNumOfFaceVerts previously subtracted from countData()/countTriangles(),
    // undersizing mesh vertex/face buffers while createTriangleTopology() still emitted
    // all vertices of the positive face.
    TestBspFace posFace;
    posFace.numFaceVerts = 6;
    TestBspFace negFace;
    negFace.numFaceVerts = -3;
    const auto bsp = buildBspFile({ posFace, negFace }, { 0, 1, 2, 0, 1, 2 }, 3);
    const auto pk3 = buildPk3Archive("maps/test.bsp", bsp);

    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(pk3.data(), pk3.size(), aiProcess_ValidateDataStructure, "pk3");
    ASSERT_NE(nullptr, scene);
    ASSERT_EQ(1u, scene->mNumMeshes);
    EXPECT_EQ(2u, scene->mMeshes[0]->mNumFaces);
    EXPECT_EQ(6u, scene->mMeshes[0]->mNumVertices);
}

TEST_F(utQ3BSPImportExport, nonMultipleOfThreeFaceVertsDoesNotNullDeref) {
    // A face with 5 face vertices previously allocated 1 aiFace (5 / 3) and then
    // dereferenced a null m_pCurrentFace pointer on the 5th vertex.
    TestBspFace fiveVerts;
    fiveVerts.numFaceVerts = 5;
    const auto bsp = buildBspFile({ fiveVerts }, { 0, 1, 2, 0, 1 }, 3);
    const auto pk3 = buildPk3Archive("maps/test.bsp", bsp);

    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(pk3.data(), pk3.size(), aiProcess_ValidateDataStructure, "pk3");
    ASSERT_NE(nullptr, scene);
    ASSERT_EQ(1u, scene->mNumMeshes);
    EXPECT_EQ(1u, scene->mMeshes[0]->mNumFaces);
    EXPECT_EQ(3u, scene->mMeshes[0]->mNumVertices);
}

TEST_F(utQ3BSPImportExport, overflowingVertexIndexDoesNotTriggerUB) {
    // Adding iVertexIndex + m_Indices[i] in 32-bit signed int previously triggered
    // signed integer overflow and left uninitialized face indices.
    TestBspFace validFace;
    validFace.numFaceVerts = 3;
    TestBspFace overflowFace;
    overflowFace.vertexIndex = INT_MAX;
    overflowFace.faceVertexIndex = 0;
    overflowFace.numFaceVerts = 3;
    const auto bsp = buildBspFile({ validFace, overflowFace }, { 1, 2, 0 }, 3);
    const auto pk3 = buildPk3Archive("maps/test.bsp", bsp);

    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(pk3.data(), pk3.size(), aiProcess_ValidateDataStructure, "pk3");
    ASSERT_NE(nullptr, scene);
    ASSERT_EQ(1u, scene->mNumMeshes);
    EXPECT_EQ(1u, scene->mMeshes[0]->mNumFaces);
    EXPECT_EQ(3u, scene->mMeshes[0]->mNumVertices);
}

#endif // !ASSIMP_BUILD_NO_Q3BSP_IMPORTER
