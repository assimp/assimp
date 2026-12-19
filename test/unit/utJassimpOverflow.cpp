#include <gtest/gtest.h>
#include <assimp/scene.h>
#include <cstring>
#include <limits>

#include "../../port/jassimp/jassimp-native/src/jassimp-overflow.h"

TEST(JassimpOverflowTest, RejectsTriangleFaceBufferSizeOverflow) {
    aiMesh mesh;
    mesh.mPrimitiveTypes = aiPrimitiveType_TRIANGLE;

    const size_t bytesPerFace = 3u * sizeof(unsigned int);
    mesh.mNumFaces = static_cast<unsigned int>(std::numeric_limits<int>::max() / bytesPerFace) + 1u;

    size_t faceBufferSize = 0;
    EXPECT_FALSE(jassimp::computeFaceBufferSize(&mesh, faceBufferSize));
}

TEST(JassimpOverflowTest, RejectsNonTriangleFaceIndexCountOverflow) {
    aiFace face;
    face.mNumIndices = std::numeric_limits<unsigned int>::max();

    aiMesh mesh;
    mesh.mPrimitiveTypes = aiPrimitiveType_POLYGON;
    mesh.mNumFaces = 1;
    mesh.mFaces = &face;

    size_t faceBufferSize = 0;
    EXPECT_FALSE(jassimp::computeFaceBufferSize(&mesh, faceBufferSize));

    // the mesh does not own the face, so do not let its destructor free it
    mesh.mFaces = nullptr;
    mesh.mNumFaces = 0;
}

TEST(JassimpOverflowTest, AcceptsTriangleFaceBufferSizeWithinLimits) {
    aiMesh mesh;
    mesh.mPrimitiveTypes = aiPrimitiveType_TRIANGLE;
    mesh.mNumFaces = 2;

    size_t faceBufferSize = 0;
    EXPECT_TRUE(jassimp::computeFaceBufferSize(&mesh, faceBufferSize));
    EXPECT_EQ(2u * 3u * sizeof(unsigned int), faceBufferSize);
}

TEST(JassimpOverflowTest, SafeMultiplyRejectsSizeOverflow) {
    size_t result = 0;
    EXPECT_FALSE(jassimp::safeMultiplySize(std::numeric_limits<size_t>::max(), 2u, result));
}

TEST(JassimpOverflowTest, SafeAddRejectsSizeOverflow) {
    size_t result = 0;
    EXPECT_FALSE(jassimp::safeAddSize(std::numeric_limits<size_t>::max(), 1u, result));
}

TEST(JassimpOverflowTest, FitsInJavaIntRejectsValuesAboveIntMax) {
    EXPECT_FALSE(jassimp::fitsInJavaInt(static_cast<size_t>(std::numeric_limits<int>::max()) + 1u));
    EXPECT_TRUE(jassimp::fitsInJavaInt(static_cast<size_t>(std::numeric_limits<int>::max())));
}
