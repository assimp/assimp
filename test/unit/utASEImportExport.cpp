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

#include <assimp/config.h>
#include <assimp/postprocess.h>
#include <assimp/Importer.hpp>
#include <assimp/scene.h>

using namespace Assimp;

class utASEImportExport : public AbstractImportExportBase {
public:
    bool importerTest() override {
        Assimp::Importer importer;
        const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/ASE/ThreeCubesGreen.ASE", aiProcess_ValidateDataStructure);
#ifndef ASSIMP_BUILD_NO_3DS_IMPORTER
        return nullptr != scene;
#else
        return nullptr == scene;
#endif // ASSIMP_BUILD_NO_3DS_IMPORTER
    }
};

TEST_F(utASEImportExport, importACFromFileTest) {
    EXPECT_TRUE(importerTest());
}


TEST_F(utASEImportExport, importAnim1) {
    ::Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/ASE/anim.ASE", aiProcess_ValidateDataStructure);

    ASSERT_NE(nullptr, scene);
}


TEST_F(utASEImportExport, importAnim2) {
    ::Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/ASE/anim2.ASE", aiProcess_ValidateDataStructure);

    ASSERT_NE(nullptr, scene);
}


TEST_F(utASEImportExport, importCameraRollAnim) {
    ::Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/ASE/CameraRollAnim.ase", aiProcess_ValidateDataStructure);

    ASSERT_NE(nullptr, scene);
}


TEST_F(utASEImportExport, importMotionCaptureROM) {
    ::Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/ASE/MotionCaptureROM.ase", aiProcess_ValidateDataStructure);

    ASSERT_NE(nullptr, scene);
}


TEST_F(utASEImportExport, importRotatingCube) {
    ::Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/ASE/RotatingCube.ASE", aiProcess_ValidateDataStructure);

    ASSERT_NE(nullptr, scene);
}


TEST_F(utASEImportExport, importTargetCameraAnim) {
    ::Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/ASE/TargetCameraAnim.ase", aiProcess_ValidateDataStructure);

    ASSERT_NE(nullptr, scene);
}


TEST_F(utASEImportExport, importTestFormatDetection) {
    ::Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/ASE/TestFormatDetection", aiProcess_ValidateDataStructure);

    ASSERT_NE(nullptr, scene);
}


TEST_F(utASEImportExport, importThreeCubesGreen) {
    ::Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/ASE/ThreeCubesGreen.ASE", aiProcess_ValidateDataStructure);

    ASSERT_NE(nullptr, scene);

    ::Assimp::Importer importerLE;
    const aiScene *sceneLE = importerLE.ReadFile(ASSIMP_TEST_MODELS_DIR "/ASE/ThreeCubesGreen_UTF16LE.ASE", aiProcess_ValidateDataStructure);

    ASSERT_NE(nullptr, sceneLE);

    ::Assimp::Importer importerBE;
    const aiScene *sceneBE = importerBE.ReadFile(ASSIMP_TEST_MODELS_DIR "/ASE/ThreeCubesGreen_UTF16BE.ASE", aiProcess_ValidateDataStructure);

    ASSERT_NE(nullptr, sceneBE);

    // TODO: these scenes should probably be identical
    // verify that is the case and then add tests to check it
}


TEST_F(utASEImportExport, importUVTransform_Normal) {
    ::Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/ASE/TestUVTransform/UVTransform_Normal.ASE", aiProcess_ValidateDataStructure);

    ASSERT_NE(nullptr, scene);
}


TEST_F(utASEImportExport, importUVTransform_ScaleUV1_2_OffsetUV0_0_9_Rotate_72_mirrorU) {
    ::Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/ASE/TestUVTransform/UVTransform_ScaleUV1-2_OffsetUV0-0.9_Rotate-72_mirrorU.ase", aiProcess_ValidateDataStructure);

    ASSERT_NE(nullptr, scene);
}


TEST_F(utASEImportExport, importUVTransform_ScaleUV2x) {
    ::Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/ASE/TestUVTransform/UVTransform_ScaleUV2x.ASE", aiProcess_ValidateDataStructure);

    ASSERT_NE(nullptr, scene);
}


TEST_F(utASEImportExport, importUVTransform_ScaleUV2x_Rotate45) {
    ::Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/ASE/TestUVTransform/UVTransform_ScaleUV2x_Rotate45.ASE", aiProcess_ValidateDataStructure);

    ASSERT_NE(nullptr, scene);
}


TEST_F(utASEImportExport, importInvalidUVIndex) {
    ::Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/ASE/invalid/InvalidUVIndex.ase", aiProcess_ValidateDataStructure);

    EXPECT_EQ(nullptr, scene);
}

TEST_F(utASEImportExport, importEmptyMeshWithNonZeroMaterialRef) {
    // An object without faces is dropped by the importer. Its material
    // index (here 1) must not be freed as if it were a color array.
    static const char data[] =
            "*3DSMAX_ASCIIEXPORT 200\n"
            "*MATERIAL_LIST {\n"
            "  *MATERIAL_COUNT 2\n"
            "  *MATERIAL 0 {\n"
            "    *MATERIAL_NAME \"a\"\n"
            "  }\n"
            "  *MATERIAL 1 {\n"
            "    *MATERIAL_NAME \"b\"\n"
            "  }\n"
            "}\n"
            "*GEOMOBJECT {\n"
            "  *NODE_NAME \"empty\"\n"
            "  *MESH {\n"
            "    *MESH_NUMVERTEX 0\n"
            "    *MESH_NUMFACES 0\n"
            "  }\n"
            "  *MATERIAL_REF 1\n"
            "}\n";

    ::Assimp::Importer importer;
    // Without this the importer adds a placeholder skeleton mesh.
    importer.SetPropertyBool(AI_CONFIG_IMPORT_NO_SKELETON_MESHES, true);
    const aiScene *scene = importer.ReadFileFromMemory(data, sizeof(data) - 1, 0, "ase");
    ASSERT_NE(nullptr, scene);
    EXPECT_EQ(0u, scene->mNumMeshes);
}

TEST_F(utASEImportExport, importFailureDoesNotLeakConvertedMeshes) {
    // The second object names a vertex that does not exist, so its conversion
    // throws after the first object was already converted. The aiMesh objects
    // built so far used to be owned only by a local vector and leaked.
    static const char data[] =
            "*3DSMAX_ASCIIEXPORT 200\n"
            "*GEOMOBJECT {\n"
            "  *NODE_NAME \"tri\"\n"
            "  *MESH {\n"
            "    *MESH_NUMVERTEX 3\n"
            "    *MESH_NUMFACES 1\n"
            "    *MESH_VERTEX_LIST {\n"
            "      *MESH_VERTEX 0 0 0 0\n"
            "      *MESH_VERTEX 1 1 0 0\n"
            "      *MESH_VERTEX 2 0 1 0\n"
            "    }\n"
            "    *MESH_FACE_LIST {\n"
            "      *MESH_FACE 0: A: 0 B: 1 C: 2\n"
            "    }\n"
            "  }\n"
            "}\n"
            "*GEOMOBJECT {\n"
            "  *NODE_NAME \"broken\"\n"
            "  *MESH {\n"
            "    *MESH_NUMVERTEX 3\n"
            "    *MESH_NUMFACES 1\n"
            "    *MESH_VERTEX_LIST {\n"
            "      *MESH_VERTEX 0 0 0 0\n"
            "      *MESH_VERTEX 1 1 0 0\n"
            "      *MESH_VERTEX 2 0 1 0\n"
            "    }\n"
            "    *MESH_FACE_LIST {\n"
            "      *MESH_FACE 0: A: 0 B: 1 C: 7\n"
            "    }\n"
            "  }\n"
            "}\n";

    ::Assimp::Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(data, sizeof(data) - 1, 0, "ase");
    EXPECT_EQ(nullptr, scene);
    EXPECT_NE(std::string::npos, std::string(importer.GetErrorString()).find("Invalid vertex index")) << importer.GetErrorString();
}

TEST_F(utASEImportExport, importSkeletonMeshReplacesDroppedMeshArray) {
    // Every object is dropped for having no faces, so the skeleton fallback
    // installs its own mesh array. The array allocated for the dropped meshes
    // used to be overwritten instead of freed.
    static const char data[] =
            "*3DSMAX_ASCIIEXPORT 200\n"
            "*GEOMOBJECT {\n"
            "  *NODE_NAME \"helper\"\n"
            "  *MESH {\n"
            "    *MESH_NUMVERTEX 0\n"
            "    *MESH_NUMFACES 0\n"
            "  }\n"
            "}\n";

    ::Assimp::Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(data, sizeof(data) - 1, 0, "ase");
    ASSERT_NE(nullptr, scene) << importer.GetErrorString();
    ASSERT_EQ(1u, scene->mNumMeshes);
    EXPECT_NE(nullptr, scene->mMeshes[0]);
}
