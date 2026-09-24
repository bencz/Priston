#include <smLib3d/Library.h>

#include <algorithm>
#include <cmath>

namespace smLib3d
{
double &Matrix::operator()(std::size_t row, std::size_t column) noexcept
{
	return values[column * 4 + row];
}

double Matrix::operator()(std::size_t row, std::size_t column) const noexcept
{
	return values[column * 4 + row];
}

Vec3 operator+(Vec3 left, Vec3 right) noexcept
{
	return {left.x + right.x, left.y + right.y, left.z + right.z};
}

Vec3 operator-(Vec3 left, Vec3 right) noexcept
{
	return {left.x - right.x, left.y - right.y, left.z - right.z};
}

Vec3 operator*(Vec3 value, double scalar) noexcept
{
	return {value.x * scalar, value.y * scalar, value.z * scalar};
}

double Dot(Vec3 left, Vec3 right) noexcept
{
	return left.x * right.x + left.y * right.y + left.z * right.z;
}

Vec3 Cross(Vec3 left, Vec3 right) noexcept
{
	return {left.y * right.z - left.z * right.y, left.z * right.x - left.x * right.z, left.x * right.y - left.y * right.x};
}

Vec3 Normalize(Vec3 value) noexcept
{
	const double length = std::hypot(value.x, value.y, value.z);
	if (length > 0 && std::isfinite(length))
	{
		return value * (1 / length);
	}
	return {};
}

Quaternion Normalize(Quaternion value)
{
	const double length = std::hypot(std::hypot(value.x, value.y), std::hypot(value.z, value.w));
	if (!std::isfinite(length) || length < 1e-30)
	{
		throw Error("Cannot normalize an invalid quaternion");
	}
	return {value.x / length, value.y / length, value.z / length, value.w / length};
}

Quaternion Slerp(Quaternion left, Quaternion right, double amount)
{
	left = Normalize(left);
	right = Normalize(right);
	double cosine = left.x * right.x + left.y * right.y + left.z * right.z + left.w * right.w;
	if (cosine < 0)
	{
		right = {-right.x, -right.y, -right.z, -right.w};
		cosine = -cosine;
	}
	double a = 1 - amount;
	double b = amount;
	if (cosine < 0.9995)
	{
		const double angle = std::acos(std::clamp(cosine, -1.0, 1.0));
		const double denominator = std::sin(angle);
		a = std::sin((1 - amount) * angle) / denominator;
		b = std::sin(amount * angle) / denominator;
	}
	return Normalize({a * left.x + b * right.x, a * left.y + b * right.y, a * left.z + b * right.z, a * left.w + b * right.w});
}

Matrix Compose(const Transform &transform)
{
	const auto q = Normalize(transform.rotation);
	Matrix result;
	result(0, 0) = (1 - 2 * (q.y * q.y + q.z * q.z)) * transform.scale.x;
	result(1, 0) = 2 * (q.x * q.y + q.z * q.w) * transform.scale.x;
	result(2, 0) = 2 * (q.x * q.z - q.y * q.w) * transform.scale.x;
	result(0, 1) = 2 * (q.x * q.y - q.z * q.w) * transform.scale.y;
	result(1, 1) = (1 - 2 * (q.x * q.x + q.z * q.z)) * transform.scale.y;
	result(2, 1) = 2 * (q.y * q.z + q.x * q.w) * transform.scale.y;
	result(0, 2) = 2 * (q.x * q.z + q.y * q.w) * transform.scale.z;
	result(1, 2) = 2 * (q.y * q.z - q.x * q.w) * transform.scale.z;
	result(2, 2) = (1 - 2 * (q.x * q.x + q.y * q.y)) * transform.scale.z;
	result(0, 3) = transform.translation.x;
	result(1, 3) = transform.translation.y;
	result(2, 3) = transform.translation.z;
	return result;
}

Matrix Multiply(const Matrix &left, const Matrix &right) noexcept
{
	Matrix result;
	for (std::size_t column = 0; column < 4; ++column)
	{
		for (std::size_t row = 0; row < 4; ++row)
		{
			double sum = 0;
			for (std::size_t k = 0; k < 4; ++k)
			{
				sum += left(row, k) * right(k, column);
			}
			result(row, column) = sum;
		}
	}
	return result;
}

std::optional<Matrix> Inverse(const Matrix &matrix) noexcept
{
	double rows[4][8] = {};
	for (std::size_t row = 0; row < 4; ++row)
	{
		for (std::size_t column = 0; column < 4; ++column)
		{
			rows[row][column] = matrix(row, column);
		}
		rows[row][row + 4] = 1;
	}
	for (std::size_t column = 0; column < 4; ++column)
	{
		std::size_t pivot = column;
		for (std::size_t row = column + 1; row < 4; ++row)
		{
			if (std::abs(rows[row][column]) > std::abs(rows[pivot][column]))
			{
				pivot = row;
			}
		}
		if (!std::isfinite(rows[pivot][column]) || std::abs(rows[pivot][column]) < 1e-30)
		{
			return std::nullopt;
		}
		for (std::size_t k = 0; k < 8; ++k)
		{
			std::swap(rows[pivot][k], rows[column][k]);
		}
		const double divisor = rows[column][column];
		for (double &value : rows[column])
		{
			value /= divisor;
		}
		for (std::size_t row = 0; row < 4; ++row)
		{
			if (row == column)
			{
				continue;
			}
			const double factor = rows[row][column];
			for (std::size_t k = 0; k < 8; ++k)
			{
				rows[row][k] -= factor * rows[column][k];
			}
		}
	}
	Matrix result;
	for (std::size_t row = 0; row < 4; ++row)
	{
		for (std::size_t column = 0; column < 4; ++column)
		{
			result(row, column) = rows[row][column + 4];
			if (!std::isfinite(result(row, column)))
			{
				return std::nullopt;
			}
		}
	}
	return result;
}

Vec3 TransformPoint(const Matrix &matrix, Vec3 point) noexcept
{
	return TransformVector(matrix, point) + Vec3{matrix(0, 3), matrix(1, 3), matrix(2, 3)};
}

Vec3 TransformVector(const Matrix &matrix, Vec3 vector) noexcept
{
	return {matrix(0, 0) * vector.x + matrix(0, 1) * vector.y + matrix(0, 2) * vector.z,
		matrix(1, 0) * vector.x + matrix(1, 1) * vector.y + matrix(1, 2) * vector.z,
		matrix(2, 0) * vector.x + matrix(2, 1) * vector.y + matrix(2, 2) * vector.z};
}

Vec3 TransformNormal(const Matrix &inverse, Vec3 normal) noexcept
{
	return Normalize(Vec3{inverse(0, 0) * normal.x + inverse(1, 0) * normal.y + inverse(2, 0) * normal.z,
		inverse(0, 1) * normal.x + inverse(1, 1) * normal.y + inverse(2, 1) * normal.z,
		inverse(0, 2) * normal.x + inverse(1, 2) * normal.y + inverse(2, 2) * normal.z});
}

void Bounds::Include(Vec3 point) noexcept
{
	if (empty)
	{
		minimum = point;
		maximum = point;
		empty = false;
		return;
	}
	minimum = {std::min(minimum.x, point.x), std::min(minimum.y, point.y), std::min(minimum.z, point.z)};
	maximum = {std::max(maximum.x, point.x), std::max(maximum.y, point.y), std::max(maximum.z, point.z)};
}

void Bounds::Include(const Bounds &other) noexcept
{
	if (!other.empty)
	{
		Include(other.minimum);
		Include(other.maximum);
	}
}

bool Bounds::Intersects(const Bounds &other) const noexcept
{
	return !empty && !other.empty && minimum.x <= other.maximum.x && maximum.x >= other.minimum.x
		&& minimum.y <= other.maximum.y && maximum.y >= other.minimum.y && minimum.z <= other.maximum.z && maximum.z >= other.minimum.z;
}

Matrix LookAt(Vec3 eye, Vec3 target, Vec3 up)
{
	const Vec3 backward = Normalize(eye - target);
	const Vec3 right = Normalize(Cross(up, backward));
	const Vec3 vertical = Cross(backward, right);
	if (Dot(right, right) < 0.5 || Dot(backward, backward) < 0.5)
	{
		throw Error("LookAt requires distinct eye/target and a nonparallel up vector");
	}
	Matrix result;
	const Vec3 axes[] = {right, vertical, backward};
	for (std::size_t row = 0; row < 3; ++row)
	{
		result(row, 0) = axes[row].x;
		result(row, 1) = axes[row].y;
		result(row, 2) = axes[row].z;
		result(row, 3) = -Dot(axes[row], eye);
	}
	return result;
}

Matrix Perspective(double verticalFov, double aspect, double nearPlane, double farPlane)
{
	if (!(verticalFov > 0 && verticalFov < Pi && aspect > 0 && nearPlane > 0 && farPlane > nearPlane)
		|| !std::isfinite(aspect) || !std::isfinite(farPlane))
	{
		throw Error("Invalid perspective camera parameters");
	}
	Matrix result;
	result.values.fill(0);
	const double cotangent = 1 / std::tan(verticalFov * 0.5);
	result(0, 0) = cotangent / aspect;
	result(1, 1) = cotangent;
	// Right-handed view, negative Z forward, normalized depth [0, 1].
	result(2, 2) = farPlane / (nearPlane - farPlane);
	result(2, 3) = farPlane * nearPlane / (nearPlane - farPlane);
	result(3, 2) = -1;
	return result;
}

double AngleRadians(std::uint32_t sourceAngle) noexcept
{
	return (sourceAngle & 4095u) * (2 * Pi / 4096);
}
}
