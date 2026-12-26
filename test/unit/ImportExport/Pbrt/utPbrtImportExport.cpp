/*
---------------------------------------------------------------------------
Open Asset Import Library (assimp)
---------------------------------------------------------------------------

Copyright (c) 2006-2020, assimp team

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
#include <assimp/scene.h>
#include <assimp/Importer.hpp>
#include <assimp/Exporter.hpp>
#include <memory>

using namespace Assimp;

class utPbrtImportExport : public AbstractImportExportBase {
public:
#ifndef ASSIMP_BUILD_NO_EXPORT
	bool exporterTest() override {
		Assimp::Importer importer;
		const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/OBJ/spider.obj", aiProcess_ValidateDataStructure);
		EXPECT_NE(scene, nullptr );

        ::Assimp::Exporter exporter;
		return AI_SUCCESS == exporter.Export(scene, "pbrt", ASSIMP_TEST_MODELS_DIR "/OBJ/spider_out.pbrt");
    }
#endif
};

#ifndef ASSIMP_BUILD_NO_EXPORT

TEST_F(utPbrtImportExport, exportTest_Success) {
    EXPECT_TRUE(exporterTest());
}

TEST_F(utPbrtImportExport, exportEmbeddedTextureToBlob) {
    Assimp::Importer importer;
    ASSERT_NE(nullptr, importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/OBJ/box.obj", 0)) << importer.GetErrorString();
    std::unique_ptr<aiScene> scene(importer.GetOrphanedScene());
    ASSERT_EQ(0u, scene->mNumTextures);
    auto texture = std::make_unique<aiTexture>();
    texture->mFilename.Set("albedo.png");
    texture->mWidth = sizeof(aiTexel);
    texture->pcData = new aiTexel[1]{};
    texture->pcData[0].b = 42;
    scene->mTextures = new aiTexture *[1]{ texture.release() };
    scene->mNumTextures = 1;

    Assimp::Exporter exporter;
    Assimp::ExportProperties properties;
    properties.SetPropertyString(AI_CONFIG_EXPORT_BLOB_NAME, "scene.pbrt");
    const aiExportDataBlob *blob = exporter.ExportToBlob(scene.get(), "pbrt", 0, &properties);
    ASSERT_NE(nullptr, blob) << exporter.GetErrorString();
    ASSERT_NE(nullptr, blob->next);
    EXPECT_STREQ("textures/albedo.png", blob->next->name.C_Str());
    ASSERT_EQ(sizeof(aiTexel), blob->next->size);
    EXPECT_EQ(42, static_cast<const aiTexel *>(blob->next->data)->b);
}

TEST_F(utPbrtImportExport, preserveOutputPath) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/OBJ/box.obj", 0);
    ASSERT_NE(nullptr, scene) << importer.GetErrorString();

    // The blob IO system returns the main file only if the exporter used the requested path.
    for (const char *path : { "test.pbrt", "/test.pbrt", "out/test.pbrt" }) {
        SCOPED_TRACE(path);
        Assimp::Exporter exporter;
        Assimp::ExportProperties properties;
        properties.SetPropertyString(AI_CONFIG_EXPORT_BLOB_NAME, path);
        const aiExportDataBlob *blob = exporter.ExportToBlob(scene, "pbrt", 0, &properties);
        ASSERT_NE(nullptr, blob) << exporter.GetErrorString();
        EXPECT_STREQ(path, blob->name.C_Str());
        EXPECT_GT(blob->size, 0u);
    }
}

#endif // ASSIMP_BUILD_NO_EXPORT
