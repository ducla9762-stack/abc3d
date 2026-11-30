#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "StraightSkeleton.h"
#include "shapes.h"

TEST(CgalOperations, InsetsCubeFace) {
    const std::vector<std::vector<uint>> selections = {{0}, {3}, {0, 1}};
    for (const auto& faces : selections) {
        SCOPED_TRACE(::testing::PrintToString(faces));
        HalfEdgeMesh mesh;
        mesh.load(CUBE_VERTICES, CUBE_FACES);

        InsetBuilder inset(mesh);
        inset.StartInset(faces);
        inset.EndInset(0.25f);

        std::string error;
        EXPECT_TRUE(mesh.Validate(error)) << error;
        EXPECT_EQ(mesh.VertexCount(), 8u + 4u * faces.size());
        EXPECT_EQ(mesh.FaceCount(), 6u + 4u * faces.size());
        EXPECT_EQ(mesh.EdgeCount(), 24u + 16u * faces.size());
    }
}

TEST(CgalOperations, RoofExtrudesCubeFace) {
    HalfEdgeMesh mesh;
    mesh.load(CUBE_VERTICES, CUBE_FACES);
    std::vector<uint> newVertices;
    Vec3f normal;
    mesh.RoofExtrude(0, newVertices, normal);

    std::string error;
    EXPECT_TRUE(mesh.Validate(error)) << error;
    EXPECT_EQ(newVertices.size(), 1u);
    EXPECT_EQ(mesh.VertexCount(), 9u);
    EXPECT_EQ(mesh.FaceCount(), 9u);
    EXPECT_EQ(mesh.EdgeCount(), 32u);
}
