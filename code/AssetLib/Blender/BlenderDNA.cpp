/*
Open Asset Import Library (assimp)
----------------------------------------------------------------------

Copyright (c) 2006-2026, assimp team

All rights reserved.

Redistribution and use of this software in source and binary forms,
with or without modification, are permitted provided that the
following conditions are met:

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

----------------------------------------------------------------------
*/

/** @file  BlenderDNA.cpp
 *  @brief Implementation of the Blender `DNA`, that is its own
 *    serialized set of data structures.
 */

#ifndef ASSIMP_BUILD_NO_BLEND_IMPORTER
#include "BlenderDNA.h"
#include <assimp/StreamReader.h>
#include <assimp/TinyFormatter.h>
#include <assimp/fast_atof.h>

using namespace Assimp;
using namespace Assimp::Blender;
using namespace Assimp::Formatter;

static bool IsDnaIdentStart(char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_';
}

static bool IsDnaIdentChar(char c) {
    return IsDnaIdentStart(c) || (c >= '0' && c <= '9');
}

/** Parse a DNA NAME-table declaration into identifier lookup plus pointer/array metadata. */
static void ParseDnaMember(const std::string &dnaName, Field &f, bool i64bit) {
    f.dna_name = dnaName;
    f.flags = 0u;
    f.pointer_depth = 0;
    for (char c : dnaName) {
        if (c == '*') {
            ++f.pointer_depth;
        }
    }

    // Pointers always specify the size of the pointee instead of their own.
    // Function pointers are named `(*foo)()` / `(*foo)(void)` - also pointer-sized
    // (otherwise offsets after callbacks drift, e.g. ParticleSystem.name/seed).
    if (const bool isFuncPtr = dnaName.size() >= 2 && dnaName[0] == '(' && dnaName[1] == '*';
            f.pointer_depth != 0 || isFuncPtr) {
        f.size = i64bit ? 8 : 4;
        f.flags |= FieldFlag_Pointer;
        if (isFuncPtr && f.pointer_depth == 0) {
            f.pointer_depth = 1;
        }
    }

    size_t i = 0;
    while (i < dnaName.size() && !IsDnaIdentStart(dnaName[i])) {
        ++i;
    }
    const size_t start = i;
    while (i < dnaName.size() && IsDnaIdentChar(dnaName[i])) {
        ++i;
    }
    // Older files store unnamed array members such as ClothSimSettings `float [3]`.
    // Keep the field for offsets/sizes; there is no identifier to index.
    if (start == i) {
        f.name.clear();
    } else {
        f.name = dnaName.substr(start, i - start);
    }

    // Arrays specify the size of a single element so we parse the (possibly
    // multi-dimensional) declaration to obtain the actual size of the array.
    // Lookup uses the identifier only; brackets stay in dna_name / array_sizes.
    if (!dnaName.empty() && dnaName.back() == ']') {
        if (dnaName.find('[') == std::string::npos) {
            throw DeadlyImportError("BlenderDNA: Encountered invalid array declaration ", dnaName);
        }
        f.flags |= FieldFlag_Array;
        DNA::ExtractArraySize(dnaName, f.array_sizes);
        f.size *= f.array_sizes[0] * f.array_sizes[1];
    }
}

static bool match4(StreamReaderAny &stream, const char *string) {
    ai_assert(nullptr != string);
    char tmp[4];
    tmp[0] = (stream).GetI1();
    tmp[1] = (stream).GetI1();
    tmp[2] = (stream).GetI1();
    tmp[3] = (stream).GetI1();
    return (tmp[0] == string[0] && tmp[1] == string[1] && tmp[2] == string[2] && tmp[3] == string[3]);
}

// Blender dna_genfile pad_up_4: align relative to the SDNA buffer base, NOT the
// absolute file offset. DNA1 bodies can start at file_off%4 != 0 while markers
// remain 4-aligned within the SDNA blob (see Blender dna_genfile.cc).
static void padDnaSection(StreamReaderAny &stream, size_t dnaBase) {
    const size_t rel = stream.GetCurrentPos() - dnaBase;
    const size_t pad = (4u - (rel & 3u)) & 3u;
    for (size_t i = 0; i < pad; ++i) {
        stream.GetI1();
    }
}

struct Type {
    size_t size;
    std::string name;
};

// ------------------------------------------------------------------------------------------------
void DNAParser::Parse() {
    StreamReaderAny &stream = *db.reader;
    DNA &dna = db.dna;

    const size_t dnaBase = stream.GetCurrentPos();
    if (!match4(stream, "SDNA")) {
        throw DeadlyImportError("BlenderDNA: Expected SDNA chunk");
    }

    // name dictionary
    if (!match4(stream, "NAME")) {
        throw DeadlyImportError("BlenderDNA: Expected NAME field");
    }

    const int32_t nameCount = stream.GetI4();
    if (nameCount < 0 || static_cast<size_t>(nameCount) > stream.GetRemainingSize()) {
        throw DeadlyImportError("BlenderDNA: NAME count exceeds remaining DNA bytes");
    }
    std::vector<std::string> names(static_cast<size_t>(nameCount));
    for (std::string &s : names) {
        while (char c = stream.GetI1()) {
            if (s.size() >= kBlendDnaCStringMax) {
                throw DeadlyImportError("BlenderDNA: NAME string exceeds C-string bound");
            }
            s += c;
        }
    }

    // type dictionary
    padDnaSection(stream, dnaBase);
    if (!match4(stream, "TYPE")) {
        throw DeadlyImportError("BlenderDNA: Expected TYPE field");
    }

    const int32_t typeCount = stream.GetI4();
    if (typeCount < 0 || static_cast<size_t>(typeCount) > stream.GetRemainingSize()) {
        throw DeadlyImportError("BlenderDNA: TYPE count exceeds remaining DNA bytes");
    }
    std::vector<Type> types(static_cast<size_t>(typeCount));
    for (Type &s : types) {
        while (char c = stream.GetI1()) {
            if (s.name.size() >= kBlendDnaCStringMax) {
                throw DeadlyImportError("BlenderDNA: TYPE string exceeds C-string bound");
            }
            s.name += c;
        }
    }

    // type length dictionary
    padDnaSection(stream, dnaBase);
    if (!match4(stream, "TLEN")) {
        throw DeadlyImportError("BlenderDNA: Expected TLEN field");
    }

    for (Type &s : types) {
        s.size = stream.GetI2();
    }

    // structures dictionary
    padDnaSection(stream, dnaBase);
    if (!match4(stream, "STRC")) {
        throw DeadlyImportError("BlenderDNA: Expected STRC field");
    }

    const int32_t endRaw = stream.GetI4();
    if (endRaw < 0 || static_cast<size_t>(endRaw) > stream.GetRemainingSize() / 4u) {
        throw DeadlyImportError("BlenderDNA: STRC count exceeds remaining DNA bytes");
    }
    size_t end = static_cast<size_t>(endRaw);
    size_t fields = 0;

    dna.structures.reserve(end);
    for (size_t i = 0; i != end; ++i) {

        uint16_t n = stream.GetI2();
        if (n >= types.size()) {
            throw DeadlyImportError("BlenderDNA: Invalid type index in structure name", n, " (there are only ", types.size(), " entries)");
        }
        if (dna.indices.find(types[n].name) != dna.indices.end()) {
            throw DeadlyImportError("BlenderDNA: duplicate structure name `", types[n].name, "`");
        }

        // maintain separate indexes
        dna.indices[types[n].name] = dna.structures.size();

        dna.structures.push_back(Structure());
        Structure &s = dna.structures.back();
        s.name = types[n].name;

        n = stream.GetI2();
        s.fields.reserve(n);

        size_t offset = 0;
        for (size_t m = 0; m < n; ++m, ++fields) {

            uint16_t j = stream.GetI2();
            if (j >= types.size()) {
                throw DeadlyImportError("BlenderDNA: Invalid type index in structure field ", j, " (there are only ", types.size(), " entries)");
            }
            s.fields.push_back(Field());
            Field &f = s.fields.back();
            f.offset = offset;

            f.type = types[j].name;
            f.size = types[j].size;

            j = stream.GetI2();
            if (j >= names.size()) {
                throw DeadlyImportError("BlenderDNA: Invalid name index in structure field ", j, " (there are only ", names.size(), " entries)");
            }

            ParseDnaMember(names[j], f, db.i64bit);

            // maintain separate indexes; unnamed members have no lookup key
            if (!f.name.empty()) {
                s.indices[f.name] = s.fields.size() - 1;
            }
            offset += f.size;
        }
        s.size = offset;
    }

    ASSIMP_LOG_DEBUG("BlenderDNA: Got ", dna.structures.size(), " structures with totally ", fields, " fields");

#if ASSIMP_BUILD_BLENDER_DEBUG_DNA
    dna.DumpToFile();
#endif

    dna.AddPrimitiveStructures();
    dna.RegisterConverters();
}

#if ASSIMP_BUILD_BLENDER_DEBUG_DNA

#include <fstream>
// ------------------------------------------------------------------------------------------------
void DNA ::DumpToFile() {
    // we don't bother using the VFS here for this is only for debugging.
    // (and all your bases are belong to us).

    std::ofstream f("dna.txt");
    if (f.fail()) {
        ASSIMP_LOG_ERROR("Could not dump dna to dna.txt");
        return;
    }
    f << "Field format: type name offset size"
      << "\n";
    f << "Structure format: name size"
      << "\n";

    for (const Structure &s : structures) {
        f << s.name << " " << s.size << "\n\n";
        for (const Field &ff : s.fields) {
            f << "\t" << ff.type << " " << ff.name << " " << ff.offset << " " << ff.size << "\n";
        }
        f << "\n";
    }
    f << std::flush;

    ASSIMP_LOG_INFO("BlenderDNA: Dumped dna to dna.txt");
}
#endif // ASSIMP_BUILD_BLENDER_DEBUG_DNA

// ------------------------------------------------------------------------------------------------
/*static*/ void DNA ::ExtractArraySize(
        const std::string &out,
        size_t array_sizes[2]) {
    array_sizes[0] = array_sizes[1] = 1;
    std::string::size_type pos = out.find('[');
    if (pos++ == std::string::npos) {
        return;
    }
    array_sizes[0] = strtoul10(&out[pos]);

    pos = out.find('[', pos);
    if (pos++ == std::string::npos) {
        return;
    }
    array_sizes[1] = strtoul10(&out[pos]);
}

// ------------------------------------------------------------------------------------------------
std::shared_ptr<ElemBase> DNA ::ConvertBlobToStructure(
        const Structure &structure,
        const FileDatabase &db) const {
    std::map<std::string, FactoryPair>::const_iterator it = converters.find(structure.name);
    if (it == converters.end()) {
        return std::shared_ptr<ElemBase>();
    }

    std::shared_ptr<ElemBase> ret = (structure.*((*it).second.first))();
    (structure.*((*it).second.second))(ret, db);
    if (ret) {
        const auto genIt = converters.find("GenericModifierData");
        const bool usedGeneric = genIt != converters.end() &&
                                 structure.name != "GenericModifierData" &&
                                 (*it).second.first == genIt->second.first;
        BlendElemBindConvertedHull(*ret, structure.name.c_str(),
                usedGeneric ? "GenericModifierData" : structure.name.c_str());
        BlendConvertUnconvertedListNext(structure, *ret, db);
    }

    return ret;
}

// ------------------------------------------------------------------------------------------------
DNA::FactoryPair DNA ::GetBlobToStructureConverter(
        const Structure &structure,
        const FileDatabase & /*db*/
) const {
    std::map<std::string, FactoryPair>::const_iterator it = converters.find(structure.name);
    if (it != converters.end()) {
        return (*it).second;
    }
    // Unknown XXXModifierData: still decode ModifierData header so Object.modifiers
    // ListBase does not collapse when the first entry is e.g. NodesModifierData.
    static const char kSuffix[] = "ModifierData";
    const size_t n = structure.name.size();
    if (const size_t sl = sizeof(kSuffix) - 1; n > sl && structure.name.compare(n - sl, sl, kSuffix) == 0) {
        it = converters.find("GenericModifierData");
        if (it != converters.end()) {
            return (*it).second;
        }
    }
    return FactoryPair();
}

// basing on http://www.blender.org/development/architecture/notes-on-sdna/
// ------------------------------------------------------------------------------------------------
void DNA ::AddPrimitiveStructures() {
    // NOTE: these are just dummies. Their presence enforces
    // Structure::Convert<target_type> to be called on these
    // empty structures. These converters are special
    // overloads which scan the name of the structure and
    // perform the required data type conversion if one
    // of these special names is found in the structure
    // in question.

    indices["int"] = structures.size();
    structures.push_back(Structure());
    structures.back().name = "int";
    structures.back().size = 4;

    indices["short"] = structures.size();
    structures.push_back(Structure());
    structures.back().name = "short";
    structures.back().size = 2;

    indices["char"] = structures.size();
    structures.push_back(Structure());
    structures.back().name = "char";
    structures.back().size = 1;

    indices["float"] = structures.size();
    structures.push_back(Structure());
    structures.back().name = "float";
    structures.back().size = 4;

    indices["double"] = structures.size();
    structures.push_back(Structure());
    structures.back().name = "double";
    structures.back().size = 8;

    // no long, seemingly.
}

// ------------------------------------------------------------------------------------------------
void SectionParser::Next() {
    stream.SetCurrentPos(current.start + current.size);

    const char tmp[] = {
        (char)stream.GetI1(),
        (char)stream.GetI1(),
        (char)stream.GetI1(),
        (char)stream.GetI1()
    };
    size_t idLen = 1;
    if (tmp[3] != '\0') {
        idLen = 4;
    } else if (tmp[2] != '\0') {
        idLen = 3;
    } else if (tmp[1] != '\0') {
        idLen = 2;
    }
    current.id = std::string(tmp, idLen);

    if (largeBHead) {
        // Blender LargeBHead8 (format v1): code, SDNAnr, old, len, nr
        current.dna_index = static_cast<unsigned int>(stream.GetI4());
        current.address.val = stream.GetU8();
        const int64_t len64 = stream.GetI8();
        const int64_t num64 = stream.GetI8();
        if (len64 < 0 || num64 < 0) {
            throw DeadlyImportError("BLEND: negative LargeBHead8 len/nr");
        }
        current.size = static_cast<size_t>(len64);
        current.num = static_cast<size_t>(num64);
    } else {
        // BHead4 / SmallBHead8 (format v0): code, len, old, SDNAnr, nr
        current.size = stream.GetI4();
        current.address.val = ptr64 ? stream.GetU8() : stream.GetU4();
        current.dna_index = stream.GetI4();
        current.num = stream.GetI4();
    }

    current.start = stream.GetCurrentPos();
    if (stream.GetRemainingSizeToLimit() < current.size) {
        throw DeadlyImportError("BLEND: invalid size of file block");
    }
    if (current.size == 0 && current.id != "ENDB") {
        throw DeadlyImportError("BLEND: zero-size file block");
    }

#ifdef ASSIMP_BUILD_BLENDER_DEBUG
    ASSIMP_LOG_VERBOSE_DEBUG(current.id);
#endif
}

#endif
