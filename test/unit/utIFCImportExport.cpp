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

#include <cstring>
#include <string>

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

namespace {

std::string makeNestedList(size_t depth) {
    return std::string(depth, '(') + "1" + std::string(depth, ')');
}

std::string makeStepFile(const std::string &fileSchema, const std::string &data) {
    return "ISO-10303-21;\nHEADER;\nFILE_SCHEMA(" + fileSchema + ");\nENDSEC;\nDATA;\n" + data + "ENDSEC;\nEND-ISO-10303-21;\n";
}

std::string makeProjectWithNestedList(size_t depth) {
    return makeStepFile("('IFC2X3')", "#1=IFCPROJECT('0YvctVUKr0kugbFTf53O9L',$,'Project',$,$,$,$," + makeNestedList(depth) + ",$);\n");
}

} // namespace

TEST_F(utIFCImportExport, rejectsDeeplyNestedListInSchema) {
    const std::string asset = makeStepFile(makeNestedList(100000), "");

    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(asset.data(), asset.size(), 0, "ifc");
    EXPECT_EQ(nullptr, scene);
    EXPECT_NE(nullptr, std::strstr(importer.GetErrorString(), "lists nested too deeply"));
}

TEST_F(utIFCImportExport, rejectsDeeplyNestedListInEntity) {
    const std::string asset = makeProjectWithNestedList(100000);

    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(asset.data(), asset.size(), 0, "ifc");
    EXPECT_EQ(nullptr, scene);
    EXPECT_NE(nullptr, std::strstr(importer.GetErrorString(), "lists nested too deeply"));
}

TEST_F(utIFCImportExport, acceptsModeratelyNestedList) {
    const std::string asset = makeProjectWithNestedList(200);

    // The IFC converter still rejects this file, but only after the whole argument
    // list, including the nested list, has been parsed.
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(asset.data(), asset.size(), 0, "ifc");
    EXPECT_EQ(nullptr, scene);
    EXPECT_EQ(nullptr, std::strstr(importer.GetErrorString(), "lists nested too deeply"));
}
