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
#include <assimp/importerdesc.h>
#include <assimp/postprocess.h>
#include <assimp/scene.h>

#include <string>

using namespace Assimp;

class AssimpAPITest : public ::testing::Test {
    // empty
};

TEST_F( AssimpAPITest, aiGetImporterDescTest ) {
    const aiImporterDesc *desc( nullptr );
    desc = aiGetImporterDesc(nullptr);
    EXPECT_EQ(nullptr, desc);

    desc = aiGetImporterDesc( "obj" );
    EXPECT_TRUE(nullptr != desc);
}

TEST_F( AssimpAPITest, aiGetLastErrorTest ) {
    const char *error = aiGetErrorString();
    EXPECT_NE(nullptr, error);
}

TEST_F(AssimpAPITest, aiImportFileFromMemoryTest) {
    const aiScene *scene_null_buffer = aiImportFileFromMemory(nullptr, 0u, 0u, nullptr);
    EXPECT_EQ(nullptr, scene_null_buffer);

    char buffer[1024] = {'\0'};
    const aiScene *scene_null_size = aiImportFileFromMemory(buffer, 0u, 0u, nullptr);
    EXPECT_EQ(nullptr, scene_null_size);
}

// A failing post-processing step deletes the scene (see BaseProcess::ExecuteOnScene),
// so aiApplyPostProcessing() must not use the scene pointer afterwards.
TEST_F(AssimpAPITest, aiApplyPostProcessingFailureReleasesSafely) {
    // The mesh ends up without faces: the import succeeds, but the validation step fails.
    const aiScene *scene = aiImportFile(ASSIMP_TEST_MODELS_DIR "/glTF2/DegeneratePrimitives/LineLoopOneIndex.gltf", 0u);
    ASSERT_NE(nullptr, scene);
    ASSERT_GT(scene->mNumMeshes, 0u);

    EXPECT_EQ(nullptr, aiApplyPostProcessing(scene, aiProcess_ValidateDataStructure));
}

// aiGetErrorString() must describe the post-processing failure, not an earlier error.
TEST_F(AssimpAPITest, aiApplyPostProcessingFailureReportsItsOwnError) {
    // Leave an unrelated error behind first.
    EXPECT_EQ(nullptr, aiImportFile(ASSIMP_TEST_MODELS_DIR "/does_not_exist.obj", 0u));
    const std::string staleError = aiGetErrorString();
    ASSERT_FALSE(staleError.empty());

    const aiScene *scene = aiImportFile(ASSIMP_TEST_MODELS_DIR "/glTF2/DegeneratePrimitives/LineLoopOneIndex.gltf", 0u);
    ASSERT_NE(nullptr, scene);
    EXPECT_EQ(nullptr, aiApplyPostProcessing(scene, aiProcess_ValidateDataStructure));

    const std::string error = aiGetErrorString();
    EXPECT_NE(staleError, error);
    EXPECT_NE(std::string::npos, error.find("no faces")) << error;
}
