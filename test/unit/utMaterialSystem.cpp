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

#include "Material/MaterialSystem.h"
#include <assimp/scene.h>
#include <cstdint>
#include <limits>
#include <string>

using namespace ::std;
using namespace ::Assimp;

class MaterialSystemTest : public ::testing::Test {
public:
    virtual void SetUp() { this->pcMat = new aiMaterial(); }
    virtual void TearDown() { delete this->pcMat; }

protected:
    aiMaterial *pcMat;
};

static aiMaterialProperty *CreateMaterialStringProperty(const char *key,
        uint32_t declaredLength,
        const std::vector<char> &payload) {
    auto prop = new aiMaterialProperty();

    prop->mKey.Set(std::string(key));

    prop->mType = aiPTI_String;
    prop->mSemantic = 0;
    prop->mIndex = 0;

    prop->mDataLength = static_cast<unsigned int>(4 + payload.size());
    prop->mData = new char[prop->mDataLength];
    memcpy(prop->mData, &declaredLength, sizeof(declaredLength));

    if (!payload.empty()) {
        memcpy(prop->mData + 4, payload.data(), payload.size());
    }
    return prop;
}

static bool IsValidMaterialStringProperty(const aiMaterialProperty *prop) {
    if (!prop || prop->mType != aiPTI_String || prop->mDataLength < 5u) {
        return false;
    }

    uint32_t length = 0;
    memcpy(&length, prop->mData, sizeof(length));
    if (length > AI_MAXLEN - 1u) {
        return false;
    }
    if (length + 5u != prop->mDataLength) {
        return false;
    }
    if (prop->mData[prop->mDataLength - 1] != '\0') {
        return false;
    }
    return true;
}

static void AddPropertyToMaterial(aiMaterial *material, aiMaterialProperty *prop) {
    if (material->mNumProperties == material->mNumAllocated) {
        const unsigned int oldAllocated = material->mNumAllocated;
        material->mNumAllocated *= 2;
        aiMaterialProperty **ppTemp = new aiMaterialProperty *[material->mNumAllocated];
        memcpy(ppTemp, material->mProperties, oldAllocated * sizeof(aiMaterialProperty *));
        delete[] material->mProperties;
        material->mProperties = ppTemp;
    }
    material->mProperties[material->mNumProperties++] = prop;
}

// Small, fully deterministic pseudo-random generator (SplitMix64). A hand-rolled
// generator is used here instead of <random> for two reasons:
//   * std::uniform_int_distribution is undefined for narrow integer types such
//     as uint8_t and is rejected at compile time by the MSVC standard library;
//   * the engine output is identical on every platform and standard library,
//     so this fuzz test is fully reproducible (std::uniform_int_distribution
//     maps engine output to a range differently across implementations).
class DeterministicFuzzRng {
public:
    explicit DeterministicFuzzRng(uint64_t seed) :
            mState(seed) {}

    // Returns a pseudo-random value in the inclusive range [0, maxInclusive].
    uint32_t Next(uint32_t maxInclusive) {
        mState += 0x9E3779B97F4A7C15ull;
        uint64_t z = mState;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        z ^= (z >> 31);
        return static_cast<uint32_t>(z % (static_cast<uint64_t>(maxInclusive) + 1ull));
    }

private:
    uint64_t mState;
};

// ------------------------------------------------------------------------------------------------
TEST_F(MaterialSystemTest, testFloatProperty) {
    float pf = 150392.63f;
    this->pcMat->AddProperty(&pf, 1, "testKey1");
    pf = 0.0f;

    EXPECT_EQ(AI_SUCCESS, pcMat->Get("testKey1", 0, 0, pf));
    EXPECT_EQ(150392.63f, pf);
}

// ------------------------------------------------------------------------------------------------
TEST_F(MaterialSystemTest, testFloatArrayProperty) {
    float pf[] = { 0.0f, 1.0f, 2.0f, 3.0f };
    unsigned int pMax = sizeof(pf) / sizeof(float);
    this->pcMat->AddProperty(pf, pMax, "testKey2");
    pf[0] = pf[1] = pf[2] = pf[3] = 12.0f;

    EXPECT_EQ(AI_SUCCESS, pcMat->Get("testKey2", 0, 0, pf, &pMax));
    EXPECT_EQ(sizeof(pf) / sizeof(float), static_cast<size_t>(pMax));
    EXPECT_TRUE(!pf[0] && 1.0f == pf[1] && 2.0f == pf[2] && 3.0f == pf[3]);
}

// ------------------------------------------------------------------------------------------------
TEST_F(MaterialSystemTest, testIntProperty) {
    int pf = 15039263;
    this->pcMat->AddProperty(&pf, 1, "testKey3");
    pf = 12;

    EXPECT_EQ(AI_SUCCESS, pcMat->Get("testKey3", 0, 0, pf));
    EXPECT_EQ(15039263, pf);
}

// ------------------------------------------------------------------------------------------------
TEST_F(MaterialSystemTest, testIntArrayProperty) {
    int pf[] = { 0, 1, 2, 3 };
    unsigned int pMax = sizeof(pf) / sizeof(int);
    this->pcMat->AddProperty(pf, pMax, "testKey4");
    pf[0] = pf[1] = pf[2] = pf[3] = 12;

    EXPECT_EQ(AI_SUCCESS, pcMat->Get("testKey4", 0, 0, pf, &pMax));
    EXPECT_EQ(sizeof(pf) / sizeof(int), pMax);
    EXPECT_TRUE(!pf[0] && 1 == pf[1] && 2 == pf[2] && 3 == pf[3]);
}

// ------------------------------------------------------------------------------------------------
TEST_F(MaterialSystemTest, testColorProperty) {
    aiColor4D clr;
    clr.r = 2.0f;
    clr.g = 3.0f;
    clr.b = 4.0f;
    clr.a = 5.0f;
    this->pcMat->AddProperty(&clr, 1, "testKey5");
    clr.b = 1.0f;
    clr.a = clr.g = clr.r = 0.0f;

    EXPECT_EQ(AI_SUCCESS, pcMat->Get("testKey5", 0, 0, clr));
    EXPECT_TRUE(clr.r == 2.0f && clr.g == 3.0f && clr.b == 4.0f && clr.a == 5.0f);
}

// ------------------------------------------------------------------------------------------------
// aiGetMaterialInteger documents a single output value, but a material loaded from a
// file can store a multi-element value under that key (e.g. assbin preserves the raw
// property length). The single-value getter must write only one element; before the fix
// it wrote one int per stored int, running past pOut.
TEST_F(MaterialSystemTest, testSingleIntGetterStopsAtOneValue) {
    int many[16];
    for (int &v : many) {
        v = 3;
    }
    this->pcMat->AddProperty(many, 16, "multiInt");

    const int sentinel = 0x5A5A5A5A;
    int out[16];
    for (int &v : out) {
        v = sentinel;
    }
    EXPECT_EQ(AI_SUCCESS, aiGetMaterialInteger(this->pcMat, "multiInt", 0, 0, out));
    EXPECT_EQ(3, out[0]);
    EXPECT_EQ(sentinel, out[1]); // one past the single value must be untouched
}

// ------------------------------------------------------------------------------------------------
TEST_F(MaterialSystemTest, testSingleFloatGetterStopsAtOneValue) {
    float many[16];
    for (float &v : many) {
        v = 0.25f;
    }
    this->pcMat->AddProperty(many, 16, "multiFloat");

    const float sentinel = -123.0f;
    ai_real out[16];
    for (ai_real &v : out) {
        v = sentinel;
    }
    EXPECT_EQ(AI_SUCCESS, aiGetMaterialFloat(this->pcMat, "multiFloat", 0, 0, out));
    EXPECT_EQ(0.25f, out[0]);
    EXPECT_EQ(sentinel, out[1]); // one past the single value must be untouched
}

// ------------------------------------------------------------------------------------------------
// aiGetMaterialIntegerArray has no aiPTI_Double branch, so a double property used to fall
// into the string fallback. With the one-element cap that fallback no longer reaches its
// separator check, so it would report AI_SUCCESS with a value parsed out of the raw double
// bytes. The reader converts doubles like it converts floats instead.
TEST_F(MaterialSystemTest, testSingleIntGetterReadsDoubleProperty) {
    double many[16];
    for (double &v : many) {
        v = 7.0;
    }
    this->pcMat->AddProperty(many, 16, "multiDouble");

    const int sentinel = 0x5A5A5A5A;
    int out[16];
    for (int &v : out) {
        v = sentinel;
    }
    EXPECT_EQ(AI_SUCCESS, aiGetMaterialInteger(this->pcMat, "multiDouble", 0, 0, out));
    EXPECT_EQ(7, out[0]);
    EXPECT_EQ(sentinel, out[1]); // one past the single value must be untouched
}

// ------------------------------------------------------------------------------------------------
// AddProperty takes any double, so the double branch can be handed a value with no
// representable int conversion. Casting it is undefined behaviour, so the reader fails
// instead and leaves pOut alone.
TEST_F(MaterialSystemTest, testSingleIntGetterRejectsOutOfRangeDouble) {
    const double tooLarge = 1e100;
    this->pcMat->AddProperty(&tooLarge, 1, "hugeDouble");
    const double notANumber = std::numeric_limits<double>::quiet_NaN();
    this->pcMat->AddProperty(&notANumber, 1, "nanDouble");

    const int sentinel = 0x5A5A5A5A;
    int out = sentinel;
    EXPECT_EQ(AI_FAILURE, aiGetMaterialInteger(this->pcMat, "hugeDouble", 0, 0, &out));
    EXPECT_EQ(sentinel, out);
    EXPECT_EQ(AI_FAILURE, aiGetMaterialInteger(this->pcMat, "nanDouble", 0, 0, &out));
    EXPECT_EQ(sentinel, out);
}

// ------------------------------------------------------------------------------------------------
// The cast truncates towards zero, so a double just past an integer limit still has a
// representable conversion and has to come back as that limit.
TEST_F(MaterialSystemTest, testSingleIntGetterConvertsDoubleAtIntegerLimits) {
    const double justOverMax = static_cast<double>(std::numeric_limits<int>::max()) + 0.5;
    this->pcMat->AddProperty(&justOverMax, 1, "maxDouble");
    const double justUnderMin = static_cast<double>(std::numeric_limits<int>::min()) - 0.5;
    this->pcMat->AddProperty(&justUnderMin, 1, "minDouble");

    int out = 0;
    EXPECT_EQ(AI_SUCCESS, aiGetMaterialInteger(this->pcMat, "maxDouble", 0, 0, &out));
    EXPECT_EQ(std::numeric_limits<int>::max(), out);
    EXPECT_EQ(AI_SUCCESS, aiGetMaterialInteger(this->pcMat, "minDouble", 0, 0, &out));
    EXPECT_EQ(std::numeric_limits<int>::min(), out);
}

// ------------------------------------------------------------------------------------------------
TEST_F(MaterialSystemTest, testStringProperty) {
    aiString s;
    s.Set("Hello, this is a small test");
    this->pcMat->AddProperty(&s, "testKey6");
    s.Set("358358");
    EXPECT_EQ(AI_SUCCESS, pcMat->Get("testKey6", 0, 0, s));
    EXPECT_STREQ("Hello, this is a small test", s.data);
}

// ------------------------------------------------------------------------------------------------
TEST_F(MaterialSystemTest, testMalformedStringPropertyFails) {
    auto prop = CreateMaterialStringProperty("testKeyBad", 5u, {'A', '\0'});
    prop->mDataLength = 6u;
    delete[] prop->mData;
    prop->mData = new char[6u]{0, 0, 0, 0, 'A', '\0'};
    AddPropertyToMaterial(this->pcMat, prop);

    aiString s;
    EXPECT_EQ(AI_FAILURE, aiGetMaterialString(this->pcMat, "testKeyBad", 0, 0, &s));
}

// ------------------------------------------------------------------------------------------------
TEST_F(MaterialSystemTest, testTruncatedStringPropertyFails) {
    auto prop = CreateMaterialStringProperty("testTruncated", 0u, {});
    prop->mDataLength = 2u;
    delete[] prop->mData;
    prop->mData = new char[2u]{0, 0};
    AddPropertyToMaterial(this->pcMat, prop);

    aiString s;
    EXPECT_EQ(AI_FAILURE, aiGetMaterialString(this->pcMat, "testTruncated", 0, 0, &s));
}

// ------------------------------------------------------------------------------------------------
TEST_F(MaterialSystemTest, testDeclaredLengthTooLargeFails) {
    std::vector<char> payload = {'a', 'b', 'c', '\0'};
    auto prop = CreateMaterialStringProperty("testTooLarge", 10u, payload);
    AddPropertyToMaterial(this->pcMat, prop);

    aiString s;
    EXPECT_EQ(AI_FAILURE, aiGetMaterialString(this->pcMat, "testTooLarge", 0, 0, &s));
}

// ------------------------------------------------------------------------------------------------
TEST_F(MaterialSystemTest, testNonNullTerminatedStringPropertyFails) {
    std::vector<char> payload = {'a', 'b', 'c', 'd', 'e'};
    auto prop = CreateMaterialStringProperty("testNoNull", 5u, payload);
    AddPropertyToMaterial(this->pcMat, prop);

    aiString s;
    EXPECT_EQ(AI_FAILURE, aiGetMaterialString(this->pcMat, "testNoNull", 0, 0, &s));
}

// ------------------------------------------------------------------------------------------------
TEST_F(MaterialSystemTest, testRandomMalformedStringProperties) {
    DeterministicFuzzRng rng(0xDEADBEEFull);

    for (unsigned int i = 0; i < 100; ++i) {
        const uint32_t declaredLen = rng.Next(AI_MAXLEN + 10u);
        const uint32_t payloadSize = rng.Next(64u);
        std::vector<char> payload(payloadSize);
        for (uint32_t j = 0; j < payloadSize; ++j) {
            payload[j] = static_cast<char>(rng.Next(255u));
        }
        // Each property needs a distinct key: aiGetMaterialProperty returns the
        // first property matching a key, so reusing one key would only ever test
        // the first property while the oracle is computed for the i-th one.
        const std::string key = "testFuzz" + std::to_string(i);
        auto prop = CreateMaterialStringProperty(key.c_str(), declaredLen, payload);
        AddPropertyToMaterial(this->pcMat, prop);

        const bool shouldBeValid = IsValidMaterialStringProperty(prop);
        aiString s;
        EXPECT_EQ(shouldBeValid ? AI_SUCCESS : AI_FAILURE,
                aiGetMaterialString(this->pcMat, key.c_str(), 0, 0, &s));
    }
}

// ------------------------------------------------------------------------------------------------
TEST_F(MaterialSystemTest, testDefaultMaterialName) {
    aiString name = pcMat->GetName();
    const int retValue(strncmp(name.C_Str(), AI_DEFAULT_MATERIAL_NAME, name.length));
    EXPECT_EQ(0, retValue);
}

// ------------------------------------------------------------------------------------------------
TEST_F(MaterialSystemTest, testBoolProperty) {
    const bool valTrue = true;
    const bool valFalse = false;
    EXPECT_EQ(AI_SUCCESS, pcMat->AddProperty(&valTrue, 1, "bool_true"));
    EXPECT_EQ(AI_SUCCESS, pcMat->AddProperty(&valFalse, 1, "bool_false"));

    bool read = false;
    EXPECT_EQ(AI_SUCCESS, pcMat->Get("bool_true", 0, 0, read));
    EXPECT_TRUE(read) << "read true bool";
    EXPECT_EQ(AI_SUCCESS, pcMat->Get("bool_false", 0, 0, read));
    EXPECT_FALSE(read) << "read false bool";
}

// ------------------------------------------------------------------------------------------------
TEST_F(MaterialSystemTest, testCastIntProperty) {
    int value = 10;
    EXPECT_EQ(AI_SUCCESS, pcMat->AddProperty(&value, 1, "integer"));
    value = 0;
    EXPECT_EQ(AI_SUCCESS, pcMat->AddProperty(&value, 1, "zero"));
    value = -1;
    EXPECT_EQ(AI_SUCCESS, pcMat->AddProperty(&value, 1, "negative"));

    // To float
    float valFloat = 0.0f;
    EXPECT_EQ(AI_SUCCESS, pcMat->Get("integer", 0, 0, valFloat));
    EXPECT_EQ(10.0f, valFloat);
    EXPECT_EQ(AI_SUCCESS, pcMat->Get("zero", 0, 0, valFloat));
    EXPECT_EQ(0.0f, valFloat);
    EXPECT_EQ(AI_SUCCESS, pcMat->Get("negative", 0, 0, valFloat));
    EXPECT_EQ(-1.0f, valFloat);

    // To bool
    bool valBool = false;
    EXPECT_EQ(AI_SUCCESS, pcMat->Get("integer", 0, 0, valBool));
    EXPECT_EQ(true, valBool);
    EXPECT_EQ(AI_SUCCESS, pcMat->Get("zero", 0, 0, valBool));
    EXPECT_EQ(false, valBool);
    EXPECT_EQ(AI_SUCCESS, pcMat->Get("negative", 0, 0, valBool));
    EXPECT_EQ(true, valBool);
}

// ------------------------------------------------------------------------------------------------
TEST_F(MaterialSystemTest, testCastFloatProperty) {
    float value = 150392.63f;
    EXPECT_EQ(AI_SUCCESS, pcMat->AddProperty(&value, 1, "float"));
    value = 0;
    EXPECT_EQ(AI_SUCCESS, pcMat->AddProperty(&value, 1, "zero"));

    // To int
    int valInt = 0.0f;
    EXPECT_EQ(AI_SUCCESS, pcMat->Get("float", 0, 0, valInt));
    EXPECT_EQ(150392, valInt);
    EXPECT_EQ(AI_SUCCESS, pcMat->Get("zero", 0, 0, valInt));
    EXPECT_EQ(0, valInt);

    // To bool
    bool valBool = false;
    EXPECT_EQ(AI_SUCCESS, pcMat->Get("float", 0, 0, valBool));
    EXPECT_EQ(true, valBool);
    EXPECT_EQ(AI_SUCCESS, pcMat->Get("zero", 0, 0, valBool));
    EXPECT_EQ(false, valBool);
}

// ------------------------------------------------------------------------------------------------
TEST_F(MaterialSystemTest, testCastSmallFloatProperty) {
    float value = 0.0078125f;
    EXPECT_EQ(AI_SUCCESS, pcMat->AddProperty(&value, 1, "float"));
    value = 0;
    EXPECT_EQ(AI_SUCCESS, pcMat->AddProperty(&value, 1, "zero"));

    // To int
    int valInt = 0.0f;
    EXPECT_EQ(AI_SUCCESS, pcMat->Get("float", 0, 0, valInt));
    EXPECT_EQ(0, valInt);
    EXPECT_EQ(AI_SUCCESS, pcMat->Get("zero", 0, 0, valInt));
    EXPECT_EQ(0, valInt);

    // To bool
    bool valBool = false;
    EXPECT_EQ(AI_SUCCESS, pcMat->Get("float", 0, 0, valBool));
    EXPECT_EQ(true, valBool);
    EXPECT_EQ(AI_SUCCESS, pcMat->Get("zero", 0, 0, valBool));
    EXPECT_EQ(false, valBool);
}

// ------------------------------------------------------------------------------------------------
#if defined(_MSC_VER)
// Refuse to compile on Windows if any enum values are not explicitly handled in the switch
// TODO: Move this into assimp/Compiler as a macro and add clang/gcc versions so other code can use it
__pragma(warning(push));
__pragma(warning(error : 4061)); // enumerator 'identifier' in switch of enum 'enumeration' is not explicitly handled by a case label
__pragma(warning(error : 4062)); // enumerator 'identifier' in switch of enum 'enumeration' is not handled
#endif

TEST_F(MaterialSystemTest, testMaterialTextureTypeEnum) {
    // Verify that AI_TEXTURE_TYPE_MAX equals the largest 'real' value in the enum

    int32_t maxTextureType = 0;
    static constexpr int32_t bigNumber = 255;
    EXPECT_GT(bigNumber, AI_TEXTURE_TYPE_MAX) << "AI_TEXTURE_TYPE_MAX too large for valid enum test, increase bigNumber";

    // Loop until a value larger than any enum
    for (int32_t i = 0; i < bigNumber; ++i) {
        aiTextureType texType = static_cast<aiTextureType>(i);
        switch (texType) {
        default: break;
#ifndef SWIG
        case _aiTextureType_Force32Bit: break;
#endif
            // All the real values
        case aiTextureType_NONE:
        case aiTextureType_DIFFUSE:
        case aiTextureType_SPECULAR:
        case aiTextureType_AMBIENT:
        case aiTextureType_EMISSIVE:
        case aiTextureType_HEIGHT:
        case aiTextureType_NORMALS:
        case aiTextureType_SHININESS:
        case aiTextureType_OPACITY:
        case aiTextureType_DISPLACEMENT:
        case aiTextureType_LIGHTMAP:
        case aiTextureType_REFLECTION:
        case aiTextureType_BASE_COLOR:
        case aiTextureType_NORMAL_CAMERA:
        case aiTextureType_EMISSION_COLOR:
        case aiTextureType_METALNESS:
        case aiTextureType_DIFFUSE_ROUGHNESS:
        case aiTextureType_AMBIENT_OCCLUSION:
        case aiTextureType_SHEEN:
        case aiTextureType_CLEARCOAT:
        case aiTextureType_TRANSMISSION:
        case aiTextureType_MAYA_BASE:
        case aiTextureType_MAYA_SPECULAR:
        case aiTextureType_MAYA_SPECULAR_COLOR:
        case aiTextureType_MAYA_SPECULAR_ROUGHNESS:
        case aiTextureType_ANISOTROPY:
        case aiTextureType_GLTF_METALLIC_ROUGHNESS:
        case aiTextureType_UNKNOWN:
            if (i > maxTextureType)
                maxTextureType = i;
            break;
        }
    }

    EXPECT_EQ(maxTextureType, AI_TEXTURE_TYPE_MAX) << "AI_TEXTURE_TYPE_MAX macro must be equal to the largest valid aiTextureType_XXX";
}

#if defined(_MSC_VER)
__pragma (warning(pop))
#endif
