/*
---------------------------------------------------------------------------
Open Asset Import Library (assimp)
---------------------------------------------------------------------------

Copyright (c) 2006-2019, assimp team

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
#include "SceneDiffer.h"
#include "UnitTestPCH.h"

#include <assimp/material.h>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <assimp/Exporter.hpp>
#include <assimp/Importer.hpp>

#include <string>

using namespace Assimp;

class utAssxmlImportExport : public AbstractImportExportBase {
public:
	bool importerTest() override {
		return true;
    }

#ifndef ASSIMP_BUILD_NO_EXPORT
	bool exporterTest() override {
		Assimp::Importer importer;
		const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/OBJ/spider.obj", aiProcess_ValidateDataStructure);
		EXPECT_NE(scene, nullptr );

        ::Assimp::Exporter exporter;
		return AI_SUCCESS == exporter.Export(scene, "assxml", ASSIMP_TEST_MODELS_DIR "/OBJ/spider_out.assxml");
    }
#endif
};

#ifndef ASSIMP_BUILD_NO_EXPORT

TEST_F(utAssxmlImportExport, exportAssxmlTest) {
	EXPECT_TRUE(exporterTest());
}

static std::string exportToAssxml(const aiScene *scene) {
    ::Assimp::Exporter exporter;
    const aiExportDataBlob *blob = exporter.ExportToBlob(scene, "assxml");
    if (blob == nullptr) {
        return std::string();
    }
    return std::string(static_cast<const char *>(blob->data), blob->size);
}

static std::string repeat(const std::string &text, size_t count) {
    std::string result;
    for (size_t i = 0; i < count; ++i) {
        result += text;
    }
    return result;
}

// An escaped name can be longer than AI_MAXLEN, see https://github.com/assimp/assimp/issues/6286
TEST_F(utAssxmlImportExport, exportNodeNameLongerThanAiStringWhenEscaped) {
    aiScene scene;
    scene.mFlags = AI_SCENE_FLAGS_INCOMPLETE;
    scene.mRootNode = new aiNode(repeat("&", 200) + repeat("a", 800));

    const std::string xml = exportToAssxml(&scene);
    EXPECT_NE(std::string::npos, xml.find("<Node name=\"" + repeat("&amp;", 200) + repeat("a", 800) + "\">"));
}

// A text can be longer than the stack buffer which is used to format it
TEST_F(utAssxmlImportExport, exportMaterialPropertyLongerThanFormatBuffer) {
    aiScene scene;
    scene.mFlags = AI_SCENE_FLAGS_INCOMPLETE;
    scene.mRootNode = new aiNode("root");
    scene.mNumMaterials = 1;
    scene.mMaterials = new aiMaterial *[1];
    scene.mMaterials[0] = new aiMaterial;
    const aiString name(repeat("&", 1000));
    scene.mMaterials[0]->AddProperty(&name, AI_MATKEY_NAME);

    const std::string xml = exportToAssxml(&scene);
    EXPECT_NE(std::string::npos, xml.find("\"" + repeat("&amp;", 1000) + "\"\n\t\t\t</MatProperty>"));
}

// The indentation grows by two tabs per level
TEST_F(utAssxmlImportExport, exportDeepNodeHierarchy) {
    static const unsigned int Depth = 300;
    aiScene scene;
    scene.mFlags = AI_SCENE_FLAGS_INCOMPLETE;
    scene.mRootNode = new aiNode("root");
    aiNode *parent = scene.mRootNode;
    for (unsigned int i = 0; i < Depth; ++i) {
        aiNode *child = new aiNode("child");
        parent->addChildren(1, &child);
        parent = child;
    }

    const std::string xml = exportToAssxml(&scene);
    EXPECT_NE(std::string::npos, xml.find("\n" + repeat("\t", 2 * Depth) + "<Node name=\"child\">"));
}

#endif
