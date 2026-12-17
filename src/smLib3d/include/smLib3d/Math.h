#pragma once

#include <array>
#include <cstdint>
#include <optional>

namespace smLib3d
{
constexpr double Pi = 3.14159265358979323846;
constexpr double SourcePositionScale = 256.0;

struct Vec2
{
	double x = 0;
	double y = 0;
};

struct Vec3
{
	double x = 0;
	double y = 0;
	double z = 0;
};

struct Vec4
{
	double x = 0;
	double y = 0;
	double z = 0;
	double w = 0;
};

// Single-precision vectors for per-vertex mesh streams, the precision the
// renderer consumes. They convert to and from the double vectors used for math.
struct Vec2f
{
	float x = 0;
	float y = 0;
	Vec2f() = default;
	Vec2f(double x, double y) : x(static_cast<float>(x)), y(static_cast<float>(y)) {}
	Vec2f(const Vec2 &v) : Vec2f(v.x, v.y) {}
	operator Vec2() const noexcept { return {x, y}; }
};

struct Vec3f
{
	float x = 0;
	float y = 0;
	float z = 0;
	Vec3f() = default;
	Vec3f(double x, double y, double z) : x(static_cast<float>(x)), y(static_cast<float>(y)), z(static_cast<float>(z)) {}
	Vec3f(const Vec3 &v) : Vec3f(v.x, v.y, v.z) {}
	operator Vec3() const noexcept { return {x, y, z}; }
};

struct Vec4f
{
	float x = 0;
	float y = 0;
	float z = 0;
	float w = 0;
	Vec4f() = default;
	Vec4f(double x, double y, double z, double w)
		: x(static_cast<float>(x)), y(static_cast<float>(y)), z(static_cast<float>(z)), w(static_cast<float>(w)) {}
	Vec4f(const Vec4 &v) : Vec4f(v.x, v.y, v.z, v.w) {}
	operator Vec4() const noexcept { return {x, y, z, w}; }
};

struct Quaternion
{
	double x = 0;
	double y = 0;
	double z = 0;
	double w = 1;
};

// Column-major matrices acting on column vectors. World coordinates are Y-up,
// in source units: Priston map units or glTF meters. Importers explicitly
// convert axes; clients choose instance scaling when mixing unit systems.
struct Matrix
{
	std::array<double, 16> values = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

	double &operator()(std::size_t row, std::size_t column) noexcept { return values[column * 4 + row]; }
	double operator()(std::size_t row, std::size_t column) const noexcept { return values[column * 4 + row]; }
};

struct Transform
{
	Vec3 translation;
	Quaternion rotation;
	Vec3 scale = {1, 1, 1};
};

struct Bounds
{
	Vec3 minimum;
	Vec3 maximum;
	bool empty = true;

	void Include(Vec3 point) noexcept;
	void Include(const Bounds &other) noexcept;
	bool Intersects(const Bounds &other) const noexcept;
};

inline Vec3 operator+(Vec3 left, Vec3 right) noexcept
{
	return {left.x + right.x, left.y + right.y, left.z + right.z};
}
inline Vec3 operator-(Vec3 left, Vec3 right) noexcept
{
	return {left.x - right.x, left.y - right.y, left.z - right.z};
}
inline Vec3 operator*(Vec3 value, double scalar) noexcept
{
	return {value.x * scalar, value.y * scalar, value.z * scalar};
}
inline double Dot(Vec3 left, Vec3 right) noexcept
{
	return left.x * right.x + left.y * right.y + left.z * right.z;
}
inline Vec3 Cross(Vec3 left, Vec3 right) noexcept
{
	return {left.y * right.z - left.z * right.y, left.z * right.x - left.x * right.z, left.x * right.y - left.y * right.x};
}
Vec3 Normalize(Vec3 value) noexcept;
Quaternion Normalize(Quaternion value);
Quaternion Slerp(Quaternion left, Quaternion right, double amount);
// Slerp of quaternions already normalized: Slerp(l, r, a) is SlerpNormalized(Normalize(l), Normalize(r), a).
Quaternion SlerpNormalized(Quaternion left, Quaternion right, double amount);
Matrix Compose(const Transform &transform);
Matrix Multiply(const Matrix &left, const Matrix &right) noexcept;
std::optional<Matrix> Inverse(const Matrix &matrix) noexcept;
inline Vec3 TransformVector(const Matrix &matrix, Vec3 vector) noexcept
{
	return {matrix(0, 0) * vector.x + matrix(0, 1) * vector.y + matrix(0, 2) * vector.z,
		matrix(1, 0) * vector.x + matrix(1, 1) * vector.y + matrix(1, 2) * vector.z,
		matrix(2, 0) * vector.x + matrix(2, 1) * vector.y + matrix(2, 2) * vector.z};
}
inline Vec3 TransformPoint(const Matrix &matrix, Vec3 point) noexcept
{
	return TransformVector(matrix, point) + Vec3{matrix(0, 3), matrix(1, 3), matrix(2, 3)};
}
inline Vec3 TransformNormal(const Matrix &inverse, Vec3 normal) noexcept
{
	return Normalize(Vec3{inverse(0, 0) * normal.x + inverse(1, 0) * normal.y + inverse(2, 0) * normal.z,
		inverse(0, 1) * normal.x + inverse(1, 1) * normal.y + inverse(2, 1) * normal.z,
		inverse(0, 2) * normal.x + inverse(1, 2) * normal.y + inverse(2, 2) * normal.z});
}
Matrix LookAt(Vec3 eye, Vec3 target, Vec3 up);
Matrix Perspective(double verticalFov, double aspect, double nearPlane, double farPlane);
double AngleRadians(std::uint32_t sourceAngle) noexcept;
}
