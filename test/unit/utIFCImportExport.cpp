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

static std::string makeStepWithHeaderInteger(const std::string &value) {
    return "ISO-10303-21;\n"
           "HEADER;\n"
           "FILE_SCHEMA( ( 'IFC2X3' ), " + value + " );\n"
           "ENDSEC;\n"
           "DATA;\n"
           "ENDSEC;\n"
           "END-ISO-10303-21;\n";
}

TEST_F(utIFCImportExport, parseStepIntegerLimits) {
    // The most negative 64-bit value must be read without overflowing (#7149).
    // The file has no IfcProject, so the import only gets past the header.
    std::string asset = makeStepWithHeaderInteger("-9223372036854775808");
    Assimp::Importer importer;
    EXPECT_EQ(nullptr, importer.ReadFileFromMemory(asset.data(), asset.size(), 0, "ifc"));
    EXPECT_NE(std::string::npos, std::string(importer.GetErrorString()).find("missing IfcProject"));

    // Leading zeros do not count towards the limit.
    asset = makeStepWithHeaderInteger("-0000000000000000000009223372036854775808");
    EXPECT_EQ(nullptr, importer.ReadFileFromMemory(asset.data(), asset.size(), 0, "ifc"));
    EXPECT_NE(std::string::npos, std::string(importer.GetErrorString()).find("missing IfcProject"));

    // Values which do not fit into a signed 64-bit integer are rejected. The last one
    // is 2^63 again after wrapping around in 64 bits.
    for (const char *value : { "9223372036854775808", "-9223372036854775809", "-27670116110564327424" }) {
        asset = makeStepWithHeaderInteger(value);
        EXPECT_EQ(nullptr, importer.ReadFileFromMemory(asset.data(), asset.size(), 0, "ifc"));
        EXPECT_NE(std::string::npos, std::string(importer.GetErrorString()).find("integer out of range")) << value;
    }
}
