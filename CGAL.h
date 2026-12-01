#if defined(ABC3D_REQUIRE_CGAL) && !__has_include(<CGAL/Straight_skeleton_2.h>)
#error CGAL is required for this build. Configure the CMake project to install its dependencies.
#endif

#if __has_include(<CGAL/Straight_skeleton_2.h>)

#ifndef _ABC3D_CGAL_FEATURES_H_
#define _ABC3D_CGAL_FEATURES_H_

#define CGAL_AVAILABLE

#include <memory>
#include <string>

#include <CGAL/Exact_predicates_inexact_constructions_kernel.h>
#include <CGAL/Point_2.h>
#include <CGAL/Straight_skeleton_2.h>
#include <CGAL/create_straight_skeleton_2.h>
#include <CGAL/create_offset_polygons_2.h>
#include <CGAL/surface_mesh.h>
#include <CGAL/Polygon_mesh_processing/corefinement.h>

#include "helper.h"

typedef CGAL::Exact_predicates_inexact_constructions_kernel K;
typedef CGAL::Straight_skeleton_2<K> StraightSkeleton;
typedef CGAL::Point_2<K> Vec2_CGAL;
typedef CGAL::Point_3<K> Vec3_CGAL;

inline Vec2f ToCyVec(const Vec2_CGAL& v) {
	return Vec2f(float(v.x()), float(v.y()));
}

inline Vec3f ToCyVec(const Vec3_CGAL& v) {
	return Vec3f(float(v.x()), float(v.y()), float(v.z()));
}

inline Vec3_CGAL ToCGALVec(const Vec3f& v) {
	return Vec3_CGAL(double(v.x), double(v.y), double(v.z));
}

class LoadPolygonFunc {
	std::vector<Vec2_CGAL>& pgon;
	const Vec3f& u;
	const Vec3f& v;
	Vec3f& first;
public:
	LoadPolygonFunc(std::vector<Vec2_CGAL>& pgon, const Vec3f& u, const Vec3f& v, Vec3f& first) : pgon(pgon), u(u), v(v), first(first) {}
	void operator()(const Vec3f& vert) {
		Vec2f proj;
		if (pgon.empty()) { proj.Set(0.0f); first = vert; }
		else { proj = projectToUV(vert - first, u, v); }
		pgon.emplace_back(double(proj.x), double(proj.y));
	}
	const Vec3f& GetFirst() { return first; }
};

inline bool CheckValidity(const CGAL::Surface_mesh<Vec3_CGAL>& mesh, std::string& errMsg) {
	if (!CGAL::is_valid_polygon_mesh(mesh)) {
		errMsg = "Mesh is not valid";
		return false;
	}

	if (CGAL::Polygon_mesh_processing::does_self_intersect(mesh)) {
		errMsg = "Mesh has self intersections";
		return false;
	}

	if (!CGAL::is_closed(mesh)) {
		errMsg = "Mesh is not closed";
		return false;
	}

	if (!CGAL::Polygon_mesh_processing::does_bound_a_volume(mesh)) {
		errMsg = "Mesh does not bound a volume";
		return false;
	}

	return true;
}

#endif
#endif
