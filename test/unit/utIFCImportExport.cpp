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

using namespace Assimp;

class utIFCImportExport : public AbstractImportExportBase {
public:
    virtual bool importerTest() {
        Assimp::Importer importer;
        const aiScene *scene = importer.ReadFile(ASSIMP_TEST_MODELS_DIR "/IFC/AC14-FZK-Haus.ifc", aiProcess_ValidateDataStructure);
        return nullptr != scene;
    }
};

TEST_F(utIFCImportExport, importIFCFromFileTest) {
    EXPECT_TRUE(importerTest());
}

// A site holding an IfcSpace followed by a wall with an opening. IfcSpace geometry is
// skipped by default, which used to leave ConversionData::apply_openings pointing at a
// destroyed local vector that was then read while processing the opening (issue #7199).
// Without AddressSanitizer the stale read may go unnoticed.
TEST_F(utIFCImportExport, importOpeningAfterSkippedSpace) {
    const std::string asset =
            "ISO-10303-21;\n"
            "HEADER;\n"
            "FILE_DESCRIPTION( ( 'ViewDefinition [CoordinationView]' ), '2;1' );\n"
            "FILE_NAME( 'opening.ifc', '2026-12-22T00:00:00', ( '' ), ( '' ), '', '', '' );\n"
            "FILE_SCHEMA( ( 'IFC2X3' ) );\n"
            "ENDSEC;\n"
            "DATA;\n"
            "#1 = IFCOWNERHISTORY( $, $, $, .ADDED., $, $, $, 0 );\n"
            "#2 = IFCCARTESIANPOINT( ( 0., 0., 0. ) );\n"
            "#3 = IFCDIRECTION( ( 0., 0., 1. ) );\n"
            "#4 = IFCDIRECTION( ( 1., 0., 0. ) );\n"
            "#5 = IFCAXIS2PLACEMENT3D( #2, #3, #4 );\n"
            "#6 = IFCGEOMETRICREPRESENTATIONCONTEXT( $, 'Model', 3, 1.E-05, #5, $ );\n"
            "#7 = IFCSIUNIT( *, .LENGTHUNIT., $, .METRE. );\n"
            "#8 = IFCUNITASSIGNMENT( ( #7 ) );\n"
            "#9 = IFCPROJECT( '0000000000000000000001', #1, 'Project', $, $, $, $, ( #6 ), #8 );\n"
            "#10 = IFCLOCALPLACEMENT( $, #5 );\n"
            "#11 = IFCCARTESIANPOINT( ( 0., 0. ) );\n"
            "#12 = IFCDIRECTION( ( 1., 0. ) );\n"
            "#13 = IFCAXIS2PLACEMENT2D( #11, #12 );\n"
            "#20 = IFCSITE( '0000000000000000000002', #1, 'Site', $, $, #10, $, $, .ELEMENT., $, $, $, $, $ );\n"
            "#21 = IFCRELAGGREGATES( '0000000000000000000003', #1, $, $, #9, ( #20 ) );\n"
            "#22 = IFCRELAGGREGATES( '0000000000000000000004', #1, $, $, #20, ( #30, #40 ) );\n"
            "#30 = IFCSPACE( '0000000000000000000005', #1, 'Room', $, $, #10, $, $, .ELEMENT., .INTERNAL., $ );\n"
            "#40 = IFCWALL( '0000000000000000000006', #1, 'Wall', $, $, #10, #44, $ );\n"
            "#41 = IFCRECTANGLEPROFILEDEF( .AREA., $, #13, 10., 0.3 );\n"
            "#42 = IFCEXTRUDEDAREASOLID( #41, #5, #3, 3. );\n"
            "#43 = IFCSHAPEREPRESENTATION( #6, 'Body', 'SweptSolid', ( #42 ) );\n"
            "#44 = IFCPRODUCTDEFINITIONSHAPE( $, $, ( #43 ) );\n"
            "#50 = IFCOPENINGELEMENT( '0000000000000000000007', #1, 'Opening', $, $, #10, #56, $ );\n"
            "#51 = IFCRECTANGLEPROFILEDEF( .AREA., $, #13, 1., 0.3 );\n"
            "#52 = IFCCARTESIANPOINT( ( 0., 0., 1. ) );\n"
            "#53 = IFCAXIS2PLACEMENT3D( #52, #3, #4 );\n"
            "#54 = IFCEXTRUDEDAREASOLID( #51, #53, #3, 1. );\n"
            "#55 = IFCSHAPEREPRESENTATION( #6, 'Body', 'SweptSolid', ( #54 ) );\n"
            "#56 = IFCPRODUCTDEFINITIONSHAPE( $, $, ( #55 ) );\n"
            "#57 = IFCRELVOIDSELEMENT( '0000000000000000000008', #1, $, $, #40, #50 );\n"
            "ENDSEC;\n"
            "END-ISO-10303-21;\n";

    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(asset.data(), asset.size(), 0, "ifc");
    ASSERT_NE(nullptr, scene);
    ASSERT_EQ(1u, scene->mNumMeshes);
    // A solid box has 6 faces, so more than that means the opening was cut into the wall.
    EXPECT_GT(scene->mMeshes[0]->mNumFaces, 6u);
}

TEST_F(utIFCImportExport, importComplextypeAsColor) {
    std::string asset =
            "ISO-10303-21;\n"
            "HEADER;\n"
            "FILE_DESCRIPTION( ( 'ViewDefinition [CoordinationView, SpaceBoundary2ndLevelAddOnView]', 'Option [Filter: ]' ), '2;1' );\n"
            "FILE_NAME( 'S:\\[IFC]\\[COMPLETE-BUILDINGS]\\FZK-MODELS\\FZK-Haus\\ArchiCAD-14\\AC14-FZK-Haus.ifc', '2010-10-07T13:40:52', ( 'Architect' ), ( 'Building Designer Office' ), 'PreProc - EDM 5.0', 'ArchiCAD 14.00 Release 1. Windows Build Number of the Ifc 2x3 interface: 3427', 'The authorising person' );\n"
            "FILE_SCHEMA( ( 'IFC2X3' ) );\n"
            "ENDSEC;\n"
            "\n"
            "DATA;\n"
            "#1 = IFCORGANIZATION( 'GS', 'Graphisoft', 'Graphisoft', $, $ );\n"
            "#2 = IFCPROPERTYSINGLEVALUE( 'Red', $, IFCINTEGER( 255 ), $ );\n"
            "#3 = IFCPROPERTYSINGLEVALUE( 'Green', $, IFCINTEGER( 255 ), $ );\n"
            "#4 = IFCPROPERTYSINGLEVALUE( 'Blue', $, IFCINTEGER( 255 ), $ );\n"
            "#5 = IFCCOMPLEXPROPERTY( 'Color', $, 'Color', ( #19, #20, #21 ) );\n";
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(asset.c_str(), asset.size(), 0);
    EXPECT_EQ(nullptr, scene);
}

TEST_F(utIFCImportExport, rejectsInvalidStepCp1252EscapeInSchema) {
    std::string asset =
            "ISO-10303-21;\n"
            "HEADER;\n"
            "FILE_SCHEMA( ( 'IFC2X3\\S\\";
    asset.push_back(static_cast<char>(0x80));
    asset +=
            "' ) );\n"
            "ENDSEC;\n"
            "DATA;\n"
            "ENDSEC;\n"
            "END-ISO-10303-21;\n";

    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(asset.data(), asset.size(), 0, "ifc");
    EXPECT_EQ(nullptr, scene);
}
