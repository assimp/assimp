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
#include "AbstractImportExportBase.h"
#include "AssetLib/MMD/MMDImporter.h"
#include "assimp/postprocess.h"
#include "assimp/material.h"
#include "assimp/scene.h"

#include <assimp/Importer.hpp>

using namespace ::Assimp;

class utPMXImporter : public AbstractImportExportBase {
public:
    virtual bool importerTest() {
        Assimp::Importer importer;
        const aiScene *scene = importer.ReadFile( ASSIMP_TEST_MODELS_DIR "/../models-nonbsd/MMD/Alicia_blade.pmx", aiProcess_ValidateDataStructure );
        return nullptr != scene;
    }
};

TEST_F( utPMXImporter, importTest ) {
    EXPECT_TRUE( importerTest() );
}

TEST_F( utPMXImporter, importInvalidSkinningType ) {
    const float version = 2.0f;
    const int32_t numVertices = 1;

    std::string data( "PMX " );
    data.append( reinterpret_cast<const char *>( &version ), sizeof( version ) );
    data.append( "\x08\x01\0\x01\x01\x01\x01\x01\x01", 9 ); // eight settings
    data.append( 4 * sizeof( int32_t ), '\0' ); // four empty names
    data.append( reinterpret_cast<const char *>( &numVertices ), sizeof( numVertices ) );
    data.append( 8 * sizeof( float ), '\0' ); // position, normal, uv
    data.append( "\x05" ); // skinning types are 0 to 4
    data.resize( sizeof( pmx::PmxModel ) ); // smaller files are rejected earlier

    Assimp::Importer importer;
    EXPECT_EQ( nullptr, importer.ReadFileFromMemory( data.data(), data.size(), 0, "pmx" ) );
    EXPECT_STREQ( "MMD: invalid skinning type", importer.GetErrorString() );
}

TEST_F( utPMXImporter, importInvalidUVCount ) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile( ASSIMP_TEST_MODELS_DIR "/MMD/invalid/InvalidUVCount.pmx", 0 );
    EXPECT_EQ( nullptr, scene );
}

// A material's diffuse texture index is read straight from the file and was only checked
// against the "no texture" sentinel, so an index past the texture table read a std::string
// object out of bounds and copied bytes from its garbage data pointer into the material.
// The import has to succeed with the texture reference dropped instead.
TEST_F( utPMXImporter, importPMXOutOfRangeDiffuseTextureIndex ) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile( ASSIMP_TEST_MODELS_DIR "/MMD/invalid/OobTextureIndex.pmx", aiProcess_ValidateDataStructure );

    ASSERT_NE( nullptr, scene );
    ASSERT_EQ( 1u, scene->mNumMaterials );

    aiString path;
    EXPECT_NE( AI_SUCCESS, scene->mMaterials[ 0 ]->GetTexture( aiTextureType_DIFFUSE, 0, &path ) );
}
