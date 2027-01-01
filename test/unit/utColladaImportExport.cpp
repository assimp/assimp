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

#include <assimp/ColladaMetaData.h>
#include <assimp/SceneCombiner.h>
#include <assimp/commonMetaData.h>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <assimp/Exporter.hpp>
#include <assimp/Importer.hpp>

using namespace Assimp;

class utColladaImportExport : public AbstractImportExportBase {
public:
    // Clones the scene in an exception-safe way
    struct SceneCloner {
        SceneCloner(const aiScene *scene) {
            sceneCopy = nullptr;
            SceneCombiner::CopyScene(&sceneCopy, scene);
        }

        ~SceneCloner() {
            delete sceneCopy;
            sceneCopy = nullptr;
        }
        aiScene *sceneCopy;
    };

    bool importerTest() final {
        Importer importer;
        {
          const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/Collada/duck.dae", aiProcess_ValidateDataStructure);
          if (scene == nullptr) {
              return false;
          }

          // Expected number of items
          EXPECT_EQ(scene->mNumMeshes, 1u);
          EXPECT_EQ(scene->mNumMaterials, 1u);
          EXPECT_EQ(scene->mNumAnimations, 0u);
          EXPECT_EQ(scene->mNumTextures, 0u);
          EXPECT_EQ(scene->mNumLights, 1u);
          EXPECT_EQ(scene->mNumCameras, 1u);

          // Expected common metadata
          aiString value;
          EXPECT_TRUE(scene->mMetaData->Get(AI_METADATA_SOURCE_FORMAT, value)) << "No importer format metadata";
          EXPECT_STREQ("Collada Importer", value.C_Str());

          EXPECT_TRUE(scene->mMetaData->Get(AI_METADATA_SOURCE_FORMAT_VERSION, value)) << "No format version metadata";
          EXPECT_STREQ("1.4.1", value.C_Str());

          EXPECT_TRUE(scene->mMetaData->Get(AI_METADATA_SOURCE_GENERATOR, value)) << "No generator metadata";
          EXPECT_EQ(strncmp(value.C_Str(), "Maya 8.0", 8), 0) << "AI_METADATA_SOURCE_GENERATOR was: " << value.C_Str();

          EXPECT_TRUE(scene->mMetaData->Get(AI_METADATA_SOURCE_COPYRIGHT, value)) << "No copyright metadata";
          EXPECT_EQ(strncmp(value.C_Str(), "Copyright 2006", 14), 0) << "AI_METADATA_SOURCE_COPYRIGHT was: " << value.C_Str();
        }

        {
          const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/Collada/box_nested_animation.dae", aiProcess_ValidateDataStructure);
          if (scene == nullptr) {
              return false;
          }

          // Expect only one animation with the correct name
          EXPECT_EQ(scene->mNumAnimations, 1u);
          EXPECT_EQ(std::string(scene->mAnimations[0]->mName.C_Str()), std::string("Armature"));

        }

        return true;
    }

    using IdNameString = std::pair<std::string, std::string>;
    using IdNameMap = std::map<std::string, std::string>;

    template <typename T>
    static IdNameString GetColladaIdName(const T *item, size_t index) {
        std::ostringstream stream;
        stream << typeid(T).name() << "@" << index;
        if (item->mMetaData) {
            if (aiString aiStr; item->mMetaData->Get(AI_METADATA_COLLADA_ID, aiStr)) {
                return std::make_pair(std::string(aiStr.C_Str()), stream.str());
            }
        }
        return std::make_pair(std::string(), stream.str());
    }

    template <typename T>
    static IdNameString GetItemIdName(const T *item, size_t index) {
        std::ostringstream stream;
        stream << typeid(T).name() << "@" << index;
        return std::make_pair(std::string(item->mName.C_Str()), stream.str());
    }

    // Specialisations
    static IdNameString GetItemIdName(aiMaterial *item, size_t index) {
        std::ostringstream stream;
        stream << typeid(aiMaterial).name() << "@" << index;
        return std::make_pair(std::string(item->GetName().C_Str()), stream.str());
    }

    static IdNameString GetItemIdName(const aiTexture *item, size_t index) {
        std::ostringstream stream;
        stream << typeid(aiTexture).name() << "@" << index;
        return std::make_pair(std::string(item->mFilename.C_Str()), stream.str());
    }

    static void ReportDuplicate(IdNameMap &itemIdMap, const IdNameString &namePair, const char *typeNameStr) {
        const auto result = itemIdMap.insert(namePair);
        EXPECT_TRUE(result.second) << "Duplicate '" << typeNameStr << "' name: '" << namePair.first << "'. " << namePair.second << " == " << result.first->second;
    }

    template <typename T>
    static void CheckUniqueIds(IdNameMap &itemIdMap, unsigned int itemCount, T **itemArray) {
        for (size_t idx = 0; idx < itemCount; ++idx) {
            IdNameString namePair = GetItemIdName(itemArray[idx], idx);
            ReportDuplicate(itemIdMap, namePair, typeid(T).name());
        }
    }

    static void CheckUniqueIds(IdNameMap &itemIdMap, const aiNode *parent, size_t index) {
        IdNameString namePair = GetItemIdName(parent, index);
        ReportDuplicate(itemIdMap, namePair, typeid(aiNode).name());

        for (size_t idx = 0; idx < parent->mNumChildren; ++idx) {
            CheckUniqueIds(itemIdMap, parent->mChildren[idx], idx);
        }
    }

    static void CheckNodeIdNames(IdNameMap &nodeIdMap, IdNameMap &nodeNameMap, const aiNode *parent, size_t index) {
        IdNameString namePair = GetItemIdName(parent, index);
        IdNameString idPair = GetColladaIdName(parent, index);
        ReportDuplicate(nodeIdMap, idPair, typeid(aiNode).name());

        for (size_t idx = 0; idx < parent->mNumChildren; ++idx) {
            CheckNodeIdNames(nodeIdMap, nodeNameMap, parent->mChildren[idx], idx);
        }
    }

    static void SetAllNodeNames(const aiString &newName, aiNode *node) {
        node->mName = newName;
        for (size_t idx = 0; idx < node->mNumChildren; ++idx) {
            SetAllNodeNames(newName, node->mChildren[idx]);
        }
    }

    void ImportAndCheckIds(const char *file, const aiScene *origScene) {
        // Import the Collada using the 'default' where aiNode and aiMesh names are the Collada ids
        Importer importer;
        const aiScene *scene = importer.ReadFile(file, aiProcess_ValidateDataStructure);
        ASSERT_TRUE(scene != nullptr) << "Fatal: could not re-import " << file;
        EXPECT_EQ(origScene->mNumMeshes, scene->mNumMeshes) << "in " << file;

        // Check the ids are unique
        IdNameMap itemIdMap;
        // Recurse the Nodes
        CheckUniqueIds(itemIdMap, scene->mRootNode, 0);
        // Check the lists
        CheckUniqueIds(itemIdMap, scene->mNumMeshes, scene->mMeshes);
        // The remaining will come in using the name, which may not be unique
        // Check we have the right number
        EXPECT_EQ(origScene->mNumAnimations, scene->mNumAnimations);
        EXPECT_EQ(origScene->mNumMaterials, scene->mNumMaterials);
        EXPECT_EQ(origScene->mNumTextures, scene->mNumTextures);
        EXPECT_EQ(origScene->mNumLights, scene->mNumLights);
        EXPECT_EQ(origScene->mNumCameras, scene->mNumCameras);
    }

    void ImportAsNames(const char *file, const aiScene *origScene) {
        // Import the Collada but using the user-visible names for aiNode and aiMesh
        // Note that this mode may not support bones or animations
        Importer importer;
        importer.SetPropertyInteger(AI_CONFIG_IMPORT_COLLADA_USE_COLLADA_NAMES, 1);

        const aiScene *scene = importer.ReadFile(file, aiProcess_ValidateDataStructure);
        ASSERT_TRUE(scene != nullptr) << "Fatal: could not re-import " << file;
        EXPECT_EQ(origScene->mNumMeshes, scene->mNumMeshes) << "in " << file;

        // Check the node ids are unique but the node names are not
        IdNameMap nodeIdMap;
        IdNameMap nodeNameMap;
        // Recurse the Nodes
        CheckNodeIdNames(nodeIdMap, nodeNameMap, scene->mRootNode, 0);

        // nodeNameMap should have fewer than nodeIdMap
        EXPECT_LT(nodeNameMap.size(), nodeIdMap.size()) << "Some nodes should have the same names";
        // Check the counts haven't changed
        EXPECT_EQ(origScene->mNumAnimations, scene->mNumAnimations);
        EXPECT_EQ(origScene->mNumMaterials, scene->mNumMaterials);
        EXPECT_EQ(origScene->mNumTextures, scene->mNumTextures);
        EXPECT_EQ(origScene->mNumLights, scene->mNumLights);
        EXPECT_EQ(origScene->mNumCameras, scene->mNumCameras);
    }
};

TEST_F(utColladaImportExport, importDaeFromFileTest) {
    EXPECT_TRUE(importerTest());
}


TEST_F(utColladaImportExport, importDaeAnims) {
    Importer importer;

    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/Collada/anims_with_full_rotations_between_keys.DAE", aiProcess_ValidateDataStructure);
    ASSERT_NE(scene, nullptr);
}


TEST_F(utColladaImportExport, importCameras) {
    Importer importer;

    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/Collada/cameras.dae", aiProcess_ValidateDataStructure);
    ASSERT_NE(scene, nullptr);
}


TEST_F(utColladaImportExport, importCinema4D) {
    Importer importer;

    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/Collada/Cinema4D.dae", aiProcess_ValidateDataStructure);
    ASSERT_NE(scene, nullptr);
}


TEST_F(utColladaImportExport, importCollada) {
    Importer importer;

    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/Collada/COLLADA.dae", aiProcess_ValidateDataStructure);
    ASSERT_NE(scene, nullptr);
}


TEST_F(utColladaImportExport, importTriangulate) {
    Importer importer;

    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/Collada/COLLADA_triangulate.dae", aiProcess_ValidateDataStructure);
    ASSERT_NE(scene, nullptr);
}


TEST_F(utColladaImportExport, importConcavePolygon) {
    Importer importer;

    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/Collada/ConcavePolygon.dae", aiProcess_ValidateDataStructure);
    ASSERT_NE(scene, nullptr);
}


TEST_F(utColladaImportExport, importCubeEmptyTags) {
    Importer importer;

    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/Collada/cube_emptyTags.dae", aiProcess_ValidateDataStructure);
    ASSERT_NE(scene, nullptr);
}


TEST_F(utColladaImportExport, importCubeTriangulate) {
    Importer importer;

    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/Collada/cube_triangulate.dae", aiProcess_ValidateDataStructure);
    ASSERT_NE(scene, nullptr);
}


TEST_F(utColladaImportExport, importCubeTristrips) {
    Importer importer;

    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/Collada/cube_tristrips.dae", aiProcess_ValidateDataStructure);
    ASSERT_NE(scene, nullptr);
}


TEST_F(utColladaImportExport, importCubeUTF16) {
    Importer importer;

    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/Collada/cube_UTF16LE.dae", aiProcess_ValidateDataStructure);
    ASSERT_NE(scene, nullptr);
}


TEST_F(utColladaImportExport, importCubeUTF8) {
    Importer importer;

    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/Collada/cube_UTF8BOM.dae", aiProcess_ValidateDataStructure);
    ASSERT_NE(scene, nullptr);
}


TEST_F(utColladaImportExport, importCube2UVs) {
    Importer importer;

    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/Collada/cube_with_2UVs.DAE", aiProcess_ValidateDataStructure);
    ASSERT_NE(scene, nullptr);
}


TEST_F(utColladaImportExport, importCubeSpecialChars) {
    Importer importer;

    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/Collada/cube_xmlspecialchars.dae", aiProcess_ValidateDataStructure);
    ASSERT_NE(scene, nullptr);
}


TEST_F(utColladaImportExport, importDuckTriangulate) {
    Importer importer;

    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/Collada/duck_triangulate.dae", aiProcess_ValidateDataStructure);
    ASSERT_NE(scene, nullptr);
}


TEST_F(utColladaImportExport, importEarthCylindrical) {
    Importer importer;

    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/Collada/earthCylindrical.DAE", aiProcess_ValidateDataStructure);
    ASSERT_NE(scene, nullptr);
}


TEST_F(utColladaImportExport, importKwxport) {
    Importer importer;

    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/Collada/kwxport_test_vcolors.dae", aiProcess_ValidateDataStructure);
    ASSERT_NE(scene, nullptr);
}


TEST_F(utColladaImportExport, importAnimationLibrary) {
    Importer importer;

    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/Collada/library_animation_clips.dae", aiProcess_ValidateDataStructure);
    ASSERT_NE(scene, nullptr);
}


TEST_F(utColladaImportExport, importLights) {
    Importer importer;

    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/Collada/lights.dae", aiProcess_ValidateDataStructure);
    ASSERT_NE(scene, nullptr);
}


TEST_F(utColladaImportExport, importRegr01) {
    Importer importer;

    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/Collada/regr01.dae", aiProcess_ValidateDataStructure);
    ASSERT_NE(scene, nullptr);
}


TEST_F(utColladaImportExport, importSphere) {
    Importer importer;

    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/Collada/sphere.dae", aiProcess_ValidateDataStructure);
    ASSERT_NE(scene, nullptr);
}


TEST_F(utColladaImportExport, importSphereTriangulate) {
    Importer importer;

    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/Collada/sphere_triangulate.dae", aiProcess_ValidateDataStructure);
    ASSERT_NE(scene, nullptr);
}


TEST_F(utColladaImportExport, importTeapot) {
    Importer importer;

    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/Collada/teapot_instancenodes.DAE", aiProcess_ValidateDataStructure);
    ASSERT_NE(scene, nullptr);
}


unsigned int GetMeshUseCount(const aiNode *rootNode) {
    unsigned int result = rootNode->mNumMeshes;
    for (unsigned int i = 0; i < rootNode->mNumChildren; ++i) {
        result += GetMeshUseCount(rootNode->mChildren[i]);
    }
    return result;
}

#ifndef ASSIMP_BUILD_NO_EXPORT

TEST_F(utColladaImportExport, exportRootNodeMeshTest) {
    Importer importer;
    Exporter exporter;
    const char *outFile = "exportRootNodeMeshTest_out.dae";

    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/Collada/duck.dae", aiProcess_ValidateDataStructure);
    ASSERT_TRUE(scene != nullptr) << "Fatal: could not import duck.dae!";

    ASSERT_EQ(0u, scene->mRootNode->mNumMeshes) << "Collada import should not give the root node a mesh";

    {
        SceneCloner clone(scene);
        ASSERT_TRUE(clone.sceneCopy != nullptr) << "Fatal: could not copy scene!";
        // Do this by moving the meshes from the first child that has some
        aiNode *rootNode = clone.sceneCopy->mRootNode;
        ASSERT_TRUE(rootNode->mNumChildren > 0) << "Fatal: root has no children";
        aiNode *meshNode = rootNode->mChildren[0];
        ASSERT_EQ(1u, meshNode->mNumMeshes) << "Fatal: First child node has no duck mesh";

        // Move the meshes to the parent
        rootNode->mNumMeshes = meshNode->mNumMeshes;
        rootNode->mMeshes = new unsigned int[rootNode->mNumMeshes];
        for (unsigned int i = 0; i < rootNode->mNumMeshes; ++i) {
            rootNode->mMeshes[i] = meshNode->mMeshes[i];
        }

        // Remove the meshes from the original node
        meshNode->mNumMeshes = 0;
        delete[] meshNode->mMeshes;
        meshNode->mMeshes = nullptr;

        ASSERT_EQ(AI_SUCCESS, exporter.Export(clone.sceneCopy, "collada", outFile)) << "Fatal: Could not export file";
    }

    // Reimport and look for meshes
    scene = importer.ReadFile(outFile, aiProcess_ValidateDataStructure);
    ASSERT_TRUE(scene != nullptr) << "Fatal: could not reimport!";

    // A Collada root node is not allowed to have a mesh
    ASSERT_EQ(0u, scene->mRootNode->mNumMeshes) << "Collada reimport should not give the root node a mesh";

    // Walk nodes and counts used meshes
    // Should be exactly one
    EXPECT_EQ(1u, GetMeshUseCount(scene->mRootNode)) << "Nodes had unexpected number of meshes in use";
}

TEST_F(utColladaImportExport, exporterUniqueIdsTest) {
    Importer importer;
    Exporter exporter;
    const char *outFileEmpty = "exportMeshIdTest_empty_out.dae";
    const char *outFileNamed = "exportMeshIdTest_named_out.dae";

    // Load a sample file containing multiple meshes
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/Collada/teapots.DAE", aiProcess_ValidateDataStructure);

    ASSERT_TRUE(scene != nullptr) << "Fatal: could not import teapots.DAE!";
    ASSERT_EQ(3u, scene->mNumMeshes) << "Fatal: teapots.DAE initial load failed";

    // Clear all the names
    for (size_t idx = 0; idx < scene->mNumMeshes; ++idx) {
        scene->mMeshes[idx]->mName.Clear();
    }
    for (size_t idx = 0; idx < scene->mNumMaterials; ++idx) {
        scene->mMaterials[idx]->RemoveProperty(AI_MATKEY_NAME);
    }
    for (size_t idx = 0; idx < scene->mNumAnimations; ++idx) {
        scene->mAnimations[idx]->mName.Clear();
    }
    // Can't clear texture names
    for (size_t idx = 0; idx < scene->mNumLights; ++idx) {
        scene->mLights[idx]->mName.Clear();
    }
    for (size_t idx = 0; idx < scene->mNumCameras; ++idx) {
        scene->mCameras[idx]->mName.Clear();
    }

    SetAllNodeNames(aiString(), scene->mRootNode);

    ASSERT_EQ(AI_SUCCESS, exporter.Export(scene, "collada", outFileEmpty)) << "Fatal: Could not export un-named meshes file";

    ImportAndCheckIds(outFileEmpty, scene);

    // Force everything to have the same non-empty name
    aiString testName("test_name");
    for (size_t idx = 0; idx < scene->mNumMeshes; ++idx) {
        scene->mMeshes[idx]->mName = testName;
    }
    for (size_t idx = 0; idx < scene->mNumMaterials; ++idx) {
        scene->mMaterials[idx]->AddProperty(&testName, AI_MATKEY_NAME);
    }
    for (size_t idx = 0; idx < scene->mNumAnimations; ++idx) {
        scene->mAnimations[idx]->mName = testName;
    }
    // Can't clear texture names
    for (size_t idx = 0; idx < scene->mNumLights; ++idx) {
        scene->mLights[idx]->mName = testName;
    }
    for (size_t idx = 0; idx < scene->mNumCameras; ++idx) {
        scene->mCameras[idx]->mName = testName;
    }

    SetAllNodeNames(testName, scene->mRootNode);

    ASSERT_EQ(AI_SUCCESS, exporter.Export(scene, "collada", outFileNamed)) << "Fatal: Could not export named meshes file";

    ImportAndCheckIds(outFileNamed, scene);
    ImportAsNames(outFileNamed, scene);
}

// This file is invalid, we just want to ensure that the importer is not crashing
// This was reported as GH#4286. The "count" parameter in "Cube-mesh-positions-array" is too small.
TEST_F(utColladaImportExport, parseInvalid4286) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/invalid/box_nested_animation_4286.dae", 0);
    EXPECT_EQ(nullptr, scene);
}

#endif

class utColladaZaeImportExport : public AbstractImportExportBase {
public:
    virtual bool importerTest() final {
        {
            Assimp::Importer importer;
            const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/Collada/duck.zae", aiProcess_ValidateDataStructure);
            if (scene == nullptr)
                return false;

            // Expected number of items
            EXPECT_EQ(scene->mNumMeshes, 1u);
            EXPECT_EQ(scene->mNumMaterials, 1u);
            EXPECT_EQ(scene->mNumAnimations, 0u);
            //EXPECT_EQ(scene->mNumTextures, 1u);
            EXPECT_EQ(scene->mNumLights, 1u);
            EXPECT_EQ(scene->mNumCameras, 1u);
        }

        {
            Assimp::Importer importer;
            const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/Collada/duck_nomanifest.zae", aiProcess_ValidateDataStructure);
            if (scene == nullptr)
                return false;

            // Expected number of items
            EXPECT_EQ(scene->mNumMeshes, 1u);
            EXPECT_EQ(scene->mNumMaterials, 1u);
            EXPECT_EQ(scene->mNumAnimations, 0u);
            //EXPECT_EQ(scene->mNumTextures, 1u);
            EXPECT_EQ(scene->mNumLights, 1u);
            EXPECT_EQ(scene->mNumCameras, 1u);
        }

        return true;
    }
};

TEST_F(utColladaZaeImportExport, importBlenFromFileTest) {
    EXPECT_TRUE(importerTest());
}

TEST_F(utColladaZaeImportExport, importMakeHumanTest) {
    Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/Collada/human.zae", aiProcess_ValidateDataStructure);
    ASSERT_NE(nullptr, scene);

    // Expected number of items
    EXPECT_EQ(scene->mNumMeshes, 2u);
    EXPECT_EQ(scene->mNumMaterials, 2u);
    EXPECT_EQ(scene->mNumAnimations, 0u);
    EXPECT_EQ(scene->mNumTextures, 2u);
    EXPECT_EQ(scene->mNumLights, 0u);
    EXPECT_EQ(scene->mNumCameras, 0u);

    // Expected common metadata
    aiString value;
    EXPECT_TRUE(scene->mMetaData->Get(AI_METADATA_SOURCE_FORMAT, value)) << "No importer format metadata";
    EXPECT_STREQ("Collada Importer", value.C_Str());

    EXPECT_TRUE(scene->mMetaData->Get(AI_METADATA_SOURCE_FORMAT_VERSION, value)) << "No format version metadata";
    EXPECT_STREQ("1.4.1", value.C_Str());
}

static constexpr  char kData[] = " \
<?xml version=\"1.0\" encoding=\"utf-8\"?> \
<COLLADA version=\"1.4.1\"> \
  <library_geometries> \
    <geometry id=\"fuzz2772-geo\" name=\"fuzz2772\"> \
      <mesh> \
        <triangles count=\"1\"><input semantic=\"VERTEXERTEX\" source=\"#fuzz2772-verts\" offset=\"0\"/><p>0 1 2</p></triangles> \
      </mesh> \
    </geometry> \
  </library_geometries> \
</COLLADA> \
";

TEST_F(utColladaZaeImportExport, import_causes_heap_overflow_issue6373) {
    Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(kData, sizeof(kData), aiProcess_ValidateDataStructure);
    EXPECT_EQ(nullptr, scene);
}

// An accessor parameter may carry a sub-offset which is larger than the stride
// of the accessor, so the resolved-size validation has to account for it.
// Reading such an accessor used to run past the end of the source array.
static constexpr char kOutOfBoundsAccessorData[] = " \
<?xml version=\"1.0\" encoding=\"utf-8\"?> \
<COLLADA version=\"1.4.1\"> \
  <library_geometries> \
    <geometry id=\"issue7098-geo\" name=\"issue7098\"> \
      <mesh> \
        <source id=\"issue7098-pos-src\"> \
          <float_array id=\"issue7098-pos-array\" count=\"9\">0 0 0 1 0 0 0 1 0</float_array> \
          <technique_common> \
            <accessor source=\"#issue7098-pos-array\" count=\"3\" stride=\"3\"> \
              <param name=\"X\" type=\"float\"/> \
              <param name=\"Y\" type=\"float\"/> \
              <param name=\"Z\" type=\"float\"/> \
            </accessor> \
          </technique_common> \
        </source> \
        <source id=\"issue7098-uv-src\"> \
          <float_array id=\"issue7098-uv-array\" count=\"1\">0.5</float_array> \
          <technique_common> \
            <accessor source=\"#issue7098-uv-array\" count=\"1\" stride=\"1\"> \
              <param type=\"float\"/> \
              <param type=\"float\"/> \
              <param type=\"float\"/> \
              <param type=\"float\"/> \
              <param type=\"float\"/> \
              <param type=\"float\"/> \
              <param type=\"float\"/> \
              <param type=\"float\"/> \
              <param type=\"float\"/> \
              <param type=\"float\"/> \
              <param name=\"X\" type=\"float\"/> \
            </accessor> \
          </technique_common> \
        </source> \
        <vertices id=\"issue7098-verts\"> \
          <input semantic=\"POSITION\" source=\"#issue7098-pos-src\"/> \
        </vertices> \
        <triangles count=\"1\"> \
          <input semantic=\"VERTEX\" source=\"#issue7098-verts\" offset=\"0\"/> \
          <input semantic=\"TEXCOORD\" source=\"#issue7098-uv-src\" offset=\"1\"/> \
          <p>0 0 1 0 2 0</p> \
        </triangles> \
      </mesh> \
    </geometry> \
  </library_geometries> \
</COLLADA> \
";

TEST_F(utColladaZaeImportExport, import_rejects_out_of_bounds_accessor_suboffset_issue7098) {
    Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(kOutOfBoundsAccessorData, sizeof(kOutOfBoundsAccessorData), aiProcess_ValidateDataStructure);
    EXPECT_EQ(nullptr, scene);
    EXPECT_NE(std::string::npos, std::string(importer.GetErrorString()).find("Not enough data for accessor"));
}

// A crafted <accessor> whose param-derived size exceeds the 16-element key/transform
// buffers overflowed aiMatrix4x4-sized storage while sampling the animation.
static constexpr char kAnimValueAccessorOverflow[] = R"(<?xml version="1.0" encoding="utf-8"?>
<COLLADA version="1.4.1">
  <library_animations>
    <animation id="a">
      <source id="in">
        <float_array id="in-a" count="2">0 1</float_array>
        <technique_common><accessor source="#in-a" count="2" stride="1"><param name="TIME" type="float"/></accessor></technique_common>
      </source>
      <source id="out">
        <float_array id="out-a" count="64">0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0</float_array>
        <technique_common><accessor source="#out-a" count="2" stride="32"><param name="T" type="float4x4"/><param name="T2" type="float4x4"/></accessor></technique_common>
      </source>
      <sampler id="smp"><input semantic="INPUT" source="#in"/><input semantic="OUTPUT" source="#out"/></sampler>
      <channel source="#smp" target="n/transform"/>
    </animation>
  </library_animations>
  <library_visual_scenes>
    <visual_scene id="s"><node id="n" name="n"><matrix sid="transform">1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1</matrix></node></visual_scene>
  </library_visual_scenes>
  <scene><instance_visual_scene url="#s"/></scene>
</COLLADA>)";

TEST_F(utColladaImportExport, animValueAccessorSizeOutOfRange) {
    Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(kAnimValueAccessorOverflow, sizeof(kAnimValueAccessorOverflow), 0);
    EXPECT_EQ(nullptr, scene);
}

// A color <source> accessor that reports more than four components read past the
// fixed 4-element obj/sub-offset buffers while extracting per-index colors.
static constexpr char kColorAccessorOverread[] = R"(<?xml version="1.0" encoding="utf-8"?>
<COLLADA version="1.4.1">
  <library_geometries>
    <geometry id="g" name="g">
      <mesh>
        <source id="pos">
          <float_array id="pos-a" count="9">0 0 0 1 0 0 0 1 0</float_array>
          <technique_common><accessor source="#pos-a" count="3" stride="3"><param name="X" type="float"/><param name="Y" type="float"/><param name="Z" type="float"/></accessor></technique_common>
        </source>
        <source id="col">
          <float_array id="col-a" count="24">1 0 0 1 0 0 0 1 0 0 0 1 1 0 0 1 0 0 0 1 0 0 0 1</float_array>
          <technique_common><accessor source="#col-a" count="3" stride="8"><param name="R" type="float"/><param name="G" type="float"/><param name="B" type="float"/><param name="A" type="float"/><param name="E" type="float"/><param name="F" type="float"/><param name="H" type="float"/><param name="I" type="float"/></accessor></technique_common>
        </source>
        <vertices id="v"><input semantic="POSITION" source="#pos"/></vertices>
        <triangles count="1">
          <input semantic="VERTEX" source="#v" offset="0"/>
          <input semantic="COLOR" source="#col" offset="1" set="0"/>
          <p>0 0 1 1 2 2</p>
        </triangles>
      </mesh>
    </geometry>
  </library_geometries>
  <library_visual_scenes>
    <visual_scene id="s"><node id="n" name="n"><instance_geometry url="#g"/></node></visual_scene>
  </library_visual_scenes>
  <scene><instance_visual_scene url="#s"/></scene>
</COLLADA>)";

TEST_F(utColladaImportExport, colorAccessorSizeOutOfRange) {
    Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(kColorAccessorOverread, sizeof(kColorAccessorOverread), 0);
    EXPECT_NE(nullptr, scene);
}

// The sub-offsets are already applied while obj is filled, so re-applying them when
// reading the color read past obj: four unrecognized params ahead of R G B A push the
// sub-offsets to 4..7, well outside the four entries obj holds.
static constexpr char kColorAccessorLeadingParams[] = R"(<?xml version="1.0" encoding="utf-8"?>
<COLLADA version="1.4.1">
  <library_geometries>
    <geometry id="g" name="g">
      <mesh>
        <source id="pos">
          <float_array id="pos-a" count="9">0 0 0 1 0 0 0 1 0</float_array>
          <technique_common><accessor source="#pos-a" count="3" stride="3"><param name="X" type="float"/><param name="Y" type="float"/><param name="Z" type="float"/></accessor></technique_common>
        </source>
        <source id="col">
          <float_array id="col-a" count="24">9 9 9 9 1 0 0 1 9 9 9 9 0 1 0 1 9 9 9 9 0 0 1 1</float_array>
          <technique_common><accessor source="#col-a" count="3" stride="8"><param name="E" type="float"/><param name="F" type="float"/><param name="H" type="float"/><param name="I" type="float"/><param name="R" type="float"/><param name="G" type="float"/><param name="B" type="float"/><param name="A" type="float"/></accessor></technique_common>
        </source>
        <vertices id="v"><input semantic="POSITION" source="#pos"/></vertices>
        <triangles count="1">
          <input semantic="VERTEX" source="#v" offset="0"/>
          <input semantic="COLOR" source="#col" offset="1" set="0"/>
          <p>0 0 1 1 2 2</p>
        </triangles>
      </mesh>
    </geometry>
  </library_geometries>
  <library_visual_scenes>
    <visual_scene id="s"><node id="n" name="n"><instance_geometry url="#g"/></node></visual_scene>
  </library_visual_scenes>
  <scene><instance_visual_scene url="#s"/></scene>
</COLLADA>)";

TEST_F(utColladaImportExport, colorAccessorLeadingParams) {
    Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(kColorAccessorLeadingParams, sizeof(kColorAccessorLeadingParams), 0);
    ASSERT_NE(nullptr, scene);
    ASSERT_EQ(1u, scene->mNumMeshes);
    const aiMesh *mesh = scene->mMeshes[0];
    ASSERT_EQ(3u, mesh->mNumVertices);
    ASSERT_TRUE(mesh->HasVertexColors(0));
    EXPECT_EQ(aiColor4D(1, 0, 0, 1), mesh->mColors[0][0]);
    EXPECT_EQ(aiColor4D(0, 1, 0, 1), mesh->mColors[0][1]);
    EXPECT_EQ(aiColor4D(0, 0, 1, 1), mesh->mColors[0][2]);
}

// Components are named in B G R A order here, so the sub-offsets are a permutation.
// Applying them a second time swapped the channels around; obj is already in order.
static constexpr char kColorAccessorBgraOrder[] = R"(<?xml version="1.0" encoding="utf-8"?>
<COLLADA version="1.4.1">
  <library_geometries>
    <geometry id="g" name="g">
      <mesh>
        <source id="pos">
          <float_array id="pos-a" count="9">0 0 0 1 0 0 0 1 0</float_array>
          <technique_common><accessor source="#pos-a" count="3" stride="3"><param name="X" type="float"/><param name="Y" type="float"/><param name="Z" type="float"/></accessor></technique_common>
        </source>
        <source id="col">
          <float_array id="col-a" count="12">0 0 1 1 0 1 0 1 1 0 0 1</float_array>
          <technique_common><accessor source="#col-a" count="3" stride="4"><param name="B" type="float"/><param name="G" type="float"/><param name="R" type="float"/><param name="A" type="float"/></accessor></technique_common>
        </source>
        <vertices id="v"><input semantic="POSITION" source="#pos"/></vertices>
        <triangles count="1">
          <input semantic="VERTEX" source="#v" offset="0"/>
          <input semantic="COLOR" source="#col" offset="1" set="0"/>
          <p>0 0 1 1 2 2</p>
        </triangles>
      </mesh>
    </geometry>
  </library_geometries>
  <library_visual_scenes>
    <visual_scene id="s"><node id="n" name="n"><instance_geometry url="#g"/></node></visual_scene>
  </library_visual_scenes>
  <scene><instance_visual_scene url="#s"/></scene>
</COLLADA>)";

TEST_F(utColladaImportExport, colorAccessorBgraOrder) {
    Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(kColorAccessorBgraOrder, sizeof(kColorAccessorBgraOrder), 0);
    ASSERT_NE(nullptr, scene);
    ASSERT_EQ(1u, scene->mNumMeshes);
    const aiMesh *mesh = scene->mMeshes[0];
    ASSERT_EQ(3u, mesh->mNumVertices);
    ASSERT_TRUE(mesh->HasVertexColors(0));
    EXPECT_EQ(aiColor4D(1, 0, 0, 1), mesh->mColors[0][0]);
    EXPECT_EQ(aiColor4D(0, 1, 0, 1), mesh->mColors[0][1]);
    EXPECT_EQ(aiColor4D(0, 0, 1, 1), mesh->mColors[0][2]);
}

// Without an A param the alpha sub-offset stays at zero, so copying four components
// unconditionally pulled an unrelated value into alpha and made the mesh transparent.
static constexpr char kColorAccessorNoAlphaParam[] = R"(<?xml version="1.0" encoding="utf-8"?>
<COLLADA version="1.4.1">
  <library_geometries>
    <geometry id="g" name="g">
      <mesh>
        <source id="pos">
          <float_array id="pos-a" count="9">0 0 0 1 0 0 0 1 0</float_array>
          <technique_common><accessor source="#pos-a" count="3" stride="3"><param name="X" type="float"/><param name="Y" type="float"/><param name="Z" type="float"/></accessor></technique_common>
        </source>
        <source id="col">
          <float_array id="col-a" count="15">0 0 1 0 0 0 0 0 1 0 0 0 0 0 1</float_array>
          <technique_common><accessor source="#col-a" count="3" stride="5"><param name="E" type="float"/><param name="F" type="float"/><param name="R" type="float"/><param name="G" type="float"/><param name="B" type="float"/></accessor></technique_common>
        </source>
        <vertices id="v"><input semantic="POSITION" source="#pos"/></vertices>
        <triangles count="1">
          <input semantic="VERTEX" source="#v" offset="0"/>
          <input semantic="COLOR" source="#col" offset="1" set="0"/>
          <p>0 0 1 1 2 2</p>
        </triangles>
      </mesh>
    </geometry>
  </library_geometries>
  <library_visual_scenes>
    <visual_scene id="s"><node id="n" name="n"><instance_geometry url="#g"/></node></visual_scene>
  </library_visual_scenes>
  <scene><instance_visual_scene url="#s"/></scene>
</COLLADA>)";

TEST_F(utColladaImportExport, colorAccessorWithoutAlphaParam) {
    Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(kColorAccessorNoAlphaParam, sizeof(kColorAccessorNoAlphaParam), 0);
    ASSERT_NE(nullptr, scene);
    ASSERT_EQ(1u, scene->mNumMeshes);
    const aiMesh *mesh = scene->mMeshes[0];
    ASSERT_EQ(3u, mesh->mNumVertices);
    ASSERT_TRUE(mesh->HasVertexColors(0));
    EXPECT_EQ(aiColor4D(1, 0, 0, 1), mesh->mColors[0][0]);
    EXPECT_EQ(aiColor4D(0, 1, 0, 1), mesh->mColors[0][1]);
    EXPECT_EQ(aiColor4D(0, 0, 1, 1), mesh->mColors[0][2]);
}

// A valid clip followed by one with an oversized output accessor: the first clip's
// aiAnimation is already in the loader's pending list when the second one is rejected,
// and nothing owns it until the animations are copied into the scene. The
// <library_animation_clips> entries keep the two animations apart, otherwise the single
// channels are combined into one animation and the second target throws before the first
// one ever reaches mAnims.
static constexpr char kAnimRejectedAfterValidClip[] = R"(<?xml version="1.0" encoding="utf-8"?>
<COLLADA version="1.4.1">
  <library_animations>
    <animation id="good">
      <source id="gin">
        <float_array id="gin-a" count="2">0 1</float_array>
        <technique_common><accessor source="#gin-a" count="2" stride="1"><param name="TIME" type="float"/></accessor></technique_common>
      </source>
      <source id="gout">
        <float_array id="gout-a" count="32">1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1</float_array>
        <technique_common><accessor source="#gout-a" count="2" stride="16"><param name="T" type="float4x4"/></accessor></technique_common>
      </source>
      <sampler id="gsmp"><input semantic="INPUT" source="#gin"/><input semantic="OUTPUT" source="#gout"/></sampler>
      <channel source="#gsmp" target="n1/transform"/>
    </animation>
    <animation id="bad">
      <source id="bin">
        <float_array id="bin-a" count="2">0 1</float_array>
        <technique_common><accessor source="#bin-a" count="2" stride="1"><param name="TIME" type="float"/></accessor></technique_common>
      </source>
      <source id="bout">
        <float_array id="bout-a" count="64">0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0</float_array>
        <technique_common><accessor source="#bout-a" count="2" stride="32"><param name="T" type="float4x4"/><param name="T2" type="float4x4"/></accessor></technique_common>
      </source>
      <sampler id="bsmp"><input semantic="INPUT" source="#bin"/><input semantic="OUTPUT" source="#bout"/></sampler>
      <channel source="#bsmp" target="n2/transform"/>
    </animation>
  </library_animations>
  <library_animation_clips>
    <animation_clip id="clip-good"><instance_animation url="#good"/></animation_clip>
    <animation_clip id="clip-bad"><instance_animation url="#bad"/></animation_clip>
  </library_animation_clips>
  <library_visual_scenes>
    <visual_scene id="s">
      <node id="n1" name="n1"><matrix sid="transform">1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1</matrix></node>
      <node id="n2" name="n2"><matrix sid="transform">1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1</matrix></node>
    </visual_scene>
  </library_visual_scenes>
  <scene><instance_visual_scene url="#s"/></scene>
</COLLADA>)";

TEST_F(utColladaImportExport, animValueAccessorRejectedAfterValidClip) {
    Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(kAnimRejectedAfterValidClip, sizeof(kAnimRejectedAfterValidClip), 0);
    EXPECT_EQ(nullptr, scene);
}
