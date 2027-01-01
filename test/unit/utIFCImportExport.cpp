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

std::string buildWallWithOpeningIfc(const std::string &openingEntities) {
    return "ISO-10303-21;\n"
           "HEADER;\n"
           "FILE_DESCRIPTION(('ViewDefinition [CoordinationView]'),'2;1');\n"
           "FILE_NAME('wall_opening.ifc','2026-01-01T00:00:00',(''),(''),'','','');\n"
           "FILE_SCHEMA(('IFC2X3'));\n"
           "ENDSEC;\n"
           "DATA;\n"
           "#1= IFCORGANIZATION('','Test','',$,$);\n"
           "#2= IFCAPPLICATION(#1,'1.0','Test','Test');\n"
           "#3= IFCPERSON('','','',$,$,$,$,$);\n"
           "#4= IFCPERSONANDORGANIZATION(#3,#1,$);\n"
           "#5= IFCOWNERHISTORY(#4,#2,$,.ADDED.,$,$,$,0);\n"
           "#6= IFCSIUNIT(*,.LENGTHUNIT.,$,.METRE.);\n"
           "#7= IFCSIUNIT(*,.PLANEANGLEUNIT.,$,.RADIAN.);\n"
           "#8= IFCUNITASSIGNMENT((#6,#7));\n"
           "#9= IFCDIRECTION((1.,0.,0.));\n"
           "#10= IFCDIRECTION((0.,0.,1.));\n"
           "#11= IFCCARTESIANPOINT((0.,0.,0.));\n"
           "#12= IFCAXIS2PLACEMENT3D(#11,#10,#9);\n"
           "#13= IFCGEOMETRICREPRESENTATIONCONTEXT('Plan','Model',3,1.E-5,#12,$);\n"
           "#14= IFCPROJECT('0000000000000000000001',#5,'Project',$,$,$,$,(#13),#8);\n"
           "#15= IFCLOCALPLACEMENT($,#12);\n"
           "#16= IFCSITE('0000000000000000000002',#5,'Site',$,$,#15,$,$,.ELEMENT.,$,$,$,$,$);\n"
           "#17= IFCRELAGGREGATES('0000000000000000000003',#5,$,$,#14,(#16));\n"
           "#20= IFCCARTESIANPOINT((0.,0.));\n"
           "#21= IFCDIRECTION((1.,0.));\n"
           "#22= IFCAXIS2PLACEMENT2D(#20,#21);\n"
           "#23= IFCRECTANGLEPROFILEDEF(.AREA.,'',#22,4.,0.2);\n"
           "#24= IFCEXTRUDEDAREASOLID(#23,#12,#10,3.);\n"
           "#25= IFCSHAPEREPRESENTATION(#13,'Body','SweptSolid',(#24));\n"
           "#26= IFCPRODUCTDEFINITIONSHAPE($,$,(#25));\n"
           "#27= IFCWALLSTANDARDCASE('0000000000000000000004',#5,'Wall',$,$,#15,#26,$);\n"
           "#28= IFCRELCONTAINEDINSPATIALSTRUCTURE('0000000000000000000005',#5,$,$,(#27),#16);\n" +
           openingEntities +
           "ENDSEC;\n"
           "END-ISO-10303-21;\n";
}

} // namespace

TEST_F(utIFCImportExport, extrudedAreaSingleFaceOpening) {
    const std::string asset = buildWallWithOpeningIfc(
            "#30= IFCCARTESIANPOINT((0.,0.,0.5));\n"
            "#31= IFCCARTESIANPOINT((1.,0.,0.5));\n"
            "#32= IFCCARTESIANPOINT((1.,0.,1.5));\n"
            "#33= IFCCARTESIANPOINT((0.,0.,1.5));\n"
            "#34= IFCPOLYLOOP((#30,#31,#32,#33));\n"
            "#35= IFCFACEOUTERBOUND(#34,.T.);\n"
            "#36= IFCFACE((#35));\n"
            "#37= IFCCLOSEDSHELL((#36));\n"
            "#38= IFCFACETEDBREP(#37);\n"
            "#39= IFCSHAPEREPRESENTATION(#13,'Body','Brep',(#38));\n"
            "#40= IFCPRODUCTDEFINITIONSHAPE($,$,(#39));\n"
            "#41= IFCOPENINGELEMENT('0000000000000000000006',#5,'Opening',$,$,#15,#40,$);\n"
            "#42= IFCRELVOIDSELEMENT('0000000000000000000007',#5,$,$,#27,#41);\n");

    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(asset.data(), asset.size(), aiProcess_ValidateDataStructure, "ifc");
    ASSERT_NE(nullptr, scene);
    EXPECT_GT(scene->mNumMeshes, 0u);
}

TEST_F(utIFCImportExport, extrudedAreaZeroDepthExtrudedOpening) {
    const std::string asset = buildWallWithOpeningIfc(
            "#30= IFCRECTANGLEPROFILEDEF(.AREA.,'',#22,1.,0.2);\n"
            "#31= IFCEXTRUDEDAREASOLID(#30,#12,#10,0.);\n"
            "#32= IFCSHAPEREPRESENTATION(#13,'Body','SweptSolid',(#31));\n"
            "#33= IFCPRODUCTDEFINITIONSHAPE($,$,(#32));\n"
            "#34= IFCOPENINGELEMENT('0000000000000000000006',#5,'Opening',$,$,#15,#33,$);\n"
            "#35= IFCRELVOIDSELEMENT('0000000000000000000007',#5,$,$,#27,#34);\n");

    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(asset.data(), asset.size(), aiProcess_ValidateDataStructure, "ifc");
    ASSERT_NE(nullptr, scene);
    EXPECT_GT(scene->mNumMeshes, 0u);
}

TEST_F(utIFCImportExport, extrudedAreaOpeningWithDegenerateSecondFace) {
    const std::string asset = buildWallWithOpeningIfc(
            "#30= IFCCARTESIANPOINT((0.,0.,0.5));\n"
            "#31= IFCCARTESIANPOINT((1.,0.,0.5));\n"
            "#32= IFCCARTESIANPOINT((1.,0.,1.5));\n"
            "#33= IFCCARTESIANPOINT((0.,0.,1.5));\n"
            "#34= IFCPOLYLOOP((#30,#31,#32,#33));\n"
            "#35= IFCFACEOUTERBOUND(#34,.T.);\n"
            "#36= IFCFACE((#35));\n"
            "#44= IFCPOLYLOOP((#30,#31));\n"
            "#45= IFCFACEOUTERBOUND(#44,.T.);\n"
            "#46= IFCFACE((#45));\n"
            "#37= IFCCLOSEDSHELL((#36,#46));\n"
            "#38= IFCFACETEDBREP(#37);\n"
            "#39= IFCSHAPEREPRESENTATION(#13,'Body','Brep',(#38));\n"
            "#40= IFCPRODUCTDEFINITIONSHAPE($,$,(#39));\n"
            "#41= IFCOPENINGELEMENT('0000000000000000000006',#5,'Opening',$,$,#15,#40,$);\n"
            "#42= IFCRELVOIDSELEMENT('0000000000000000000007',#5,$,$,#27,#41);\n");

    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFileFromMemory(asset.data(), asset.size(), aiProcess_ValidateDataStructure, "ifc");
    ASSERT_NE(nullptr, scene);
    EXPECT_GT(scene->mNumMeshes, 0u);
}
