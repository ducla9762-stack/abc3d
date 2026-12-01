#pragma once

#include "../CGAL.h"
#include <cmath>
#include <exception>
#include <iostream>

#ifdef CGAL_AVAILABLE
#include <CGAL/Polygon_2.h>
#endif

// Exercise the skeleton and offset operations with real arithmetic, so packaging
// detects both a build without CGAL and missing runtime dependencies.
inline int CheckCgalOperations()
{
#ifdef CGAL_AVAILABLE
    try {
        const std::vector<Vec2_CGAL> square = {{0, 0}, {2, 0}, {2, 2}, {0, 2}};
        const auto skeleton = CGAL::create_interior_straight_skeleton_2(square.begin(), square.end());
        if (!skeleton || !skeleton->is_valid()) return 1;
        const auto offsets = CGAL::create_offset_polygons_2<CGAL::Polygon_2<K>>(0.25, *skeleton);
        if (offsets.size() != 1 || offsets.front()->size() != 4 ||
            std::abs(CGAL::to_double(offsets.front()->area()) - 2.25) > 1e-8) return 1;
        std::cout << "CGAL skeleton and inset checks passed.\n";
        return 0;
    }
    catch (const std::exception& error) {
        std::cerr << "CGAL check failed: " << error.what() << '\n';
        return 1;
    }
#else
    std::cerr << "This ABC3D build does not include CGAL.\n";
    return 2;
#endif
}
