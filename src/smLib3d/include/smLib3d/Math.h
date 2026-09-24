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

	double &operator()(std::size_t row, std::size_t column) noexcept;
	double operator()(std::size_t row, std::size_t column) const noexcept;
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

Vec3 operator+(Vec3 left, Vec3 right) noexcept;
Vec3 operator-(Vec3 left, Vec3 right) noexcept;
Vec3 operator*(Vec3 value, double scalar) noexcept;
double Dot(Vec3 left, Vec3 right) noexcept;
Vec3 Cross(Vec3 left, Vec3 right) noexcept;
Vec3 Normalize(Vec3 value) noexcept;
Quaternion Normalize(Quaternion value);
Quaternion Slerp(Quaternion left, Quaternion right, double amount);
Matrix Compose(const Transform &transform);
Matrix Multiply(const Matrix &left, const Matrix &right) noexcept;
std::optional<Matrix> Inverse(const Matrix &matrix) noexcept;
Vec3 TransformPoint(const Matrix &matrix, Vec3 point) noexcept;
Vec3 TransformVector(const Matrix &matrix, Vec3 vector) noexcept;
Vec3 TransformNormal(const Matrix &inverse, Vec3 normal) noexcept;
Matrix LookAt(Vec3 eye, Vec3 target, Vec3 up);
Matrix Perspective(double verticalFov, double aspect, double nearPlane, double farPlane);
double AngleRadians(std::uint32_t sourceAngle) noexcept;
}
