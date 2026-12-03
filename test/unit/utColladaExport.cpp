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

#include <assimp/cexport.h>
#include <assimp/commonMetaData.h>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <assimp/Exporter.hpp>
#include <assimp/Importer.hpp>

#include <array>
#include <cmath>

#ifndef ASSIMP_BUILD_NO_EXPORT

class utColladaExport : public ::testing::Test {
public:
    void SetUp() override {
        ex = new Assimp::Exporter();
        im = new Assimp::Importer();
    }

    void TearDown() override {
        delete ex;
        ex = nullptr;
        delete im;
        im = nullptr;
    }

protected:
    Assimp::Exporter *ex;
    Assimp::Importer *im;
};

TEST_F(utColladaExport, testExportCamera) {
    const char *file = "cameraExp.dae";

    const aiScene *pTest = im->ReadFile(ASSIMP_TEST_MODELS_DIR "/Collada/cameras.dae", aiProcess_ValidateDataStructure);
    ASSERT_NE(nullptr, pTest);
    ASSERT_TRUE(pTest->HasCameras());

    EXPECT_EQ(AI_SUCCESS, ex->Export(pTest, "collada", file));
    const unsigned int origNumCams(pTest->mNumCameras);

    std::unique_ptr<float[]> origFOV(new float[origNumCams]);
    std::unique_ptr<float[]> orifClipPlaneNear(new float[origNumCams]);
    std::unique_ptr<float[]> orifClipPlaneFar(new float[origNumCams]);
    std::unique_ptr<aiString[]> names(new aiString[origNumCams]);
    std::unique_ptr<aiVector3D[]> pos(new aiVector3D[origNumCams]);
    for (size_t i = 0; i < origNumCams; i++) {
        const aiCamera *orig = pTest->mCameras[i];
        ASSERT_NE(nullptr, orig);

        origFOV[i] = orig->mHorizontalFOV;
        orifClipPlaneNear[i] = orig->mClipPlaneNear;
        orifClipPlaneFar[i] = orig->mClipPlaneFar;
        names[i] = orig->mName;
        pos[i] = orig->mPosition;
    }
    const aiScene *imported = im->ReadFile(file, aiProcess_ValidateDataStructure);

    ASSERT_NE(nullptr, imported);

    EXPECT_TRUE(imported->HasCameras());
    EXPECT_EQ(origNumCams, imported->mNumCameras);

    for (size_t i = 0; i < imported->mNumCameras; i++) {
        const aiCamera *read = imported->mCameras[i];

        EXPECT_TRUE(names[i] == read->mName);
        EXPECT_NEAR(origFOV[i], read->mHorizontalFOV, 0.0001f);
        EXPECT_FLOAT_EQ(orifClipPlaneNear[i], read->mClipPlaneNear);
        EXPECT_FLOAT_EQ(orifClipPlaneFar[i], read->mClipPlaneFar);

        EXPECT_FLOAT_EQ(pos[i].x, read->mPosition.x);
        EXPECT_FLOAT_EQ(pos[i].y, read->mPosition.y);
        EXPECT_FLOAT_EQ(pos[i].z, read->mPosition.z);
    }

    // Cleanup, delete the exported file
    EXPECT_EQ(0, std::remove(file));
}

// ------------------------------------------------------------------------------------------------
TEST_F(utColladaExport, testExportLight) {
    const char *file = "lightsExp.dae";

    const aiScene *pTest = im->ReadFile(ASSIMP_TEST_MODELS_DIR "/Collada/lights.dae", aiProcess_ValidateDataStructure);
    ASSERT_NE(pTest, nullptr);
    ASSERT_TRUE(pTest->HasLights());

    const unsigned int origNumLights = pTest->mNumLights;
    // There are FIVE!!! LIGHTS!!!
    EXPECT_EQ(5u, origNumLights) << "lights.dae should contain five lights";

    std::vector<aiLight> origLights(5);
    for (size_t i = 0; i < origNumLights; i++) {
        origLights[i] = *(pTest->mLights[i]);
    }

    // Check loaded first light properly
    EXPECT_STREQ("Lamp", origLights[0].mName.C_Str());
    EXPECT_EQ(aiLightSource_POINT, origLights[0].mType);
    EXPECT_FLOAT_EQ(1.0f, origLights[0].mAttenuationConstant);
    EXPECT_FLOAT_EQ(0.0f, origLights[0].mAttenuationLinear);
    EXPECT_FLOAT_EQ(0.00111109f, origLights[0].mAttenuationQuadratic);

    // Common metadata
    // Confirm was loaded by the Collada importer
    aiString origImporter;
    EXPECT_TRUE(pTest->mMetaData->Get(AI_METADATA_SOURCE_FORMAT, origImporter)) << "No importer format metadata";
    EXPECT_STREQ("Collada Importer", origImporter.C_Str());

    aiString origGenerator;
    EXPECT_TRUE(pTest->mMetaData->Get(AI_METADATA_SOURCE_GENERATOR, origGenerator)) << "No generator metadata";
    EXPECT_EQ(strncmp(origGenerator.C_Str(), "Blender", 7), 0) << "AI_METADATA_SOURCE_GENERATOR was: " << origGenerator.C_Str();

    aiString origCopyright;
    EXPECT_TRUE(pTest->mMetaData->Get(AI_METADATA_SOURCE_COPYRIGHT, origCopyright)) << "No copyright metadata";
    EXPECT_STREQ("BSD", origCopyright.C_Str());

    aiString origCreated;
    EXPECT_TRUE(pTest->mMetaData->Get("Created", origCreated)) << "No created metadata";
    EXPECT_STREQ("2015-05-17T21:55:44", origCreated.C_Str());

    aiString origModified;
    EXPECT_TRUE(pTest->mMetaData->Get("Modified", origModified)) << "No modified metadata";
    EXPECT_STREQ("2015-05-17T21:55:44", origModified.C_Str());

    EXPECT_EQ(AI_SUCCESS, ex->Export(pTest, "collada", file));

    // Drop the pointer as about to become invalid
    pTest = nullptr;

    const aiScene *imported = im->ReadFile(file, aiProcess_ValidateDataStructure);

    ASSERT_TRUE(imported != nullptr);

    // Check common metadata survived roundtrip
    aiString readImporter;
    EXPECT_TRUE(imported->mMetaData->Get(AI_METADATA_SOURCE_FORMAT, readImporter)) << "No importer format metadata after export";
    EXPECT_STREQ(origImporter.C_Str(), readImporter.C_Str()) << "Assimp Importer Format changed";

    aiString readGenerator;
    EXPECT_TRUE(imported->mMetaData->Get(AI_METADATA_SOURCE_GENERATOR, readGenerator)) << "No generator metadata";
    EXPECT_STREQ(origGenerator.C_Str(), readGenerator.C_Str()) << "Generator changed";

    aiString readCopyright;
    EXPECT_TRUE(imported->mMetaData->Get(AI_METADATA_SOURCE_COPYRIGHT, readCopyright)) << "No copyright metadata";
    EXPECT_STREQ(origCopyright.C_Str(), readCopyright.C_Str()) << "Copyright changed";

    aiString readCreated;
    EXPECT_TRUE(imported->mMetaData->Get("Created", readCreated)) << "No created metadata";
    EXPECT_STREQ(origCreated.C_Str(), readCreated.C_Str()) << "Created date changed";

    aiString readModified;
    EXPECT_TRUE(imported->mMetaData->Get("Modified", readModified)) << "No modified metadata";
    EXPECT_STRNE(origModified.C_Str(), readModified.C_Str()) << "Modified date did not change";
    EXPECT_GT(readModified.length, ai_uint32(18)) << "Modified date too short";

    // Lights
    EXPECT_TRUE(imported->HasLights());
    EXPECT_EQ(origNumLights, imported->mNumLights);
    for (size_t i = 0; i < origNumLights; i++) {
        const aiLight *orig = &origLights[i];
        const aiLight *read = imported->mLights[i];
        EXPECT_EQ(0, strcmp(orig->mName.C_Str(), read->mName.C_Str()));
        EXPECT_EQ(orig->mType, read->mType);
        EXPECT_FLOAT_EQ(orig->mAttenuationConstant, read->mAttenuationConstant);
        EXPECT_FLOAT_EQ(orig->mAttenuationLinear, read->mAttenuationLinear);
        EXPECT_NEAR(orig->mAttenuationQuadratic, read->mAttenuationQuadratic, 0.001f);

        EXPECT_FLOAT_EQ(orig->mColorAmbient.r, read->mColorAmbient.r);
        EXPECT_FLOAT_EQ(orig->mColorAmbient.g, read->mColorAmbient.g);
        EXPECT_FLOAT_EQ(orig->mColorAmbient.b, read->mColorAmbient.b);

        EXPECT_FLOAT_EQ(orig->mColorDiffuse.r, read->mColorDiffuse.r);
        EXPECT_FLOAT_EQ(orig->mColorDiffuse.g, read->mColorDiffuse.g);
        EXPECT_FLOAT_EQ(orig->mColorDiffuse.b, read->mColorDiffuse.b);

        EXPECT_FLOAT_EQ(orig->mColorSpecular.r, read->mColorSpecular.r);
        EXPECT_FLOAT_EQ(orig->mColorSpecular.g, read->mColorSpecular.g);
        EXPECT_FLOAT_EQ(orig->mColorSpecular.b, read->mColorSpecular.b);

        EXPECT_NEAR(orig->mAngleInnerCone, read->mAngleInnerCone, 0.001);
        EXPECT_NEAR(orig->mAngleOuterCone, read->mAngleOuterCone, 0.001);
    }

    // Cleanup, delete the exported file
    EXPECT_EQ(0, std::remove(file));
}

// A node whose translation, rotation and scale tracks have different key counts (2, 3 and 4 here,
// as glTF writers produce routinely), and a second clip on the same node. The exported file has to
// carry every source its samplers name, and each clip its own, or it cannot be read back.
TEST_F(utColladaExport, testExportAnimationWithUnequalTrackLengths) {
    static const char gltf[] = R"({
  "asset": {"version": "2.0"},
  "scene": 0,
  "scenes": [{"nodes": [0]}],
  "nodes": [{"name": "Tri", "mesh": 0}],
  "meshes": [{"primitives": [{"attributes": {"POSITION": 0}}]}],
  "buffers": [{"byteLength": 192, "uri": "data:application/octet-stream;base64,AAAAAAAAAAAAAAAAAACAPwAAAAAAAAAAAAAAAAAAgD8AAAAAAAAAAAAAgD8AAAAAAAAAAAAAAAAAAIA/AAAAAAAAAAAAAAAAAAAAPwAAgD8AAAAAAAAAAAAAAAAAAIA/AAAAAAAAAAD0BDU/9AQ1PwAAAAAAAAAAAACAPwAAAAAAAAAAAACAPgAAQD8AAIA/AACAPwAAgD8AAIA/AAAAQAAAgD8AAIA/AAAAQAAAAEAAAIA/AACAPwAAgD8AAIA/"}],
  "bufferViews": [
    {"buffer": 0, "byteOffset": 0, "byteLength": 36},
    {"buffer": 0, "byteOffset": 36, "byteLength": 8},
    {"buffer": 0, "byteOffset": 44, "byteLength": 24},
    {"buffer": 0, "byteOffset": 68, "byteLength": 12},
    {"buffer": 0, "byteOffset": 80, "byteLength": 48},
    {"buffer": 0, "byteOffset": 128, "byteLength": 16},
    {"buffer": 0, "byteOffset": 144, "byteLength": 48}
  ],
  "accessors": [
    {"bufferView": 0, "componentType": 5126, "count": 3, "type": "VEC3", "min": [0, 0, 0], "max": [1, 1, 0]},
    {"bufferView": 1, "componentType": 5126, "count": 2, "type": "SCALAR", "min": [0], "max": [1]},
    {"bufferView": 2, "componentType": 5126, "count": 2, "type": "VEC3"},
    {"bufferView": 3, "componentType": 5126, "count": 3, "type": "SCALAR", "min": [0], "max": [1]},
    {"bufferView": 4, "componentType": 5126, "count": 3, "type": "VEC4"},
    {"bufferView": 5, "componentType": 5126, "count": 4, "type": "SCALAR", "min": [0], "max": [1]},
    {"bufferView": 6, "componentType": 5126, "count": 4, "type": "VEC3"}
  ],
  "animations": [
    {"name": "Move",
     "samplers": [{"input": 1, "output": 2}, {"input": 3, "output": 4}, {"input": 5, "output": 6}],
     "channels": [
       {"sampler": 0, "target": {"node": 0, "path": "translation"}},
       {"sampler": 1, "target": {"node": 0, "path": "rotation"}},
       {"sampler": 2, "target": {"node": 0, "path": "scale"}}]},
    {"name": "Slide",
     "samplers": [{"input": 1, "output": 2}],
     "channels": [{"sampler": 0, "target": {"node": 0, "path": "translation"}}]}
  ]
})";

    const aiScene *source = im->ReadFileFromMemory(gltf, sizeof(gltf) - 1, 0, "gltf");
    ASSERT_NE(nullptr, source) << im->GetErrorString();
    ASSERT_EQ(2u, source->mNumAnimations);

    const aiExportDataBlob *blob = ex->ExportToBlob(source, "collada");
    ASSERT_NE(nullptr, blob) << ex->GetErrorString();

    Assimp::Importer reader;
    const aiScene *read = reader.ReadFileFromMemory(blob->data, blob->size, 0, "dae");
    ASSERT_NE(nullptr, read) << reader.GetErrorString();
    ASSERT_EQ(2u, read->mNumAnimations);

    const aiNodeAnim *move = nullptr;
    for (unsigned int a = 0; a < read->mNumAnimations; ++a) {
        const aiAnimation *animation = read->mAnimations[a];
        ASSERT_EQ(1u, animation->mNumChannels);
        if (animation->mChannels[0]->mNumPositionKeys > 2) {
            move = animation->mChannels[0];
        }
    }
    ASSERT_NE(nullptr, move);

    // The union of the three tracks' key times: 0, 0.25, 0.5, 0.75 and 1 second.
    ASSERT_EQ(5u, move->mNumPositionKeys);
    ASSERT_EQ(5u, move->mNumScalingKeys);
    const double ticks = move->mPositionKeys[4].mTime;
    EXPECT_NEAR(0.5 * ticks, move->mPositionKeys[2].mTime, 1e-3 * ticks);

    // At 0.5 s the translation is halfway and the rotation at its middle key.
    EXPECT_NEAR(0.5f, move->mPositionKeys[2].mValue.x, 1e-4f);
    EXPECT_NEAR(0.7071068f, std::abs(move->mRotationKeys[2].mValue.z), 1e-4f);
    // At 0.75 s the scale is its third key.
    EXPECT_NEAR(2.0f, move->mScalingKeys[3].mValue.y, 1e-4f);
}

#endif // ASSIMP_BUILD_NO_EXPORT
