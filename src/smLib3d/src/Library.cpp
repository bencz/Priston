#include "FileIO.h"
#include "ImportSupport.h"
#include "Schema.h"

#include <iomanip>
#include <memory>
#include <mutex>
#include <optional>
#include <sstream>
#include <unordered_map>
#include <vector>

namespace smLib3d
{
namespace
{
std::mutex &PathLock(const std::filesystem::path &path)
{
	static std::array<std::mutex, 64> locks;
	const auto key = detail::Fold(std::filesystem::absolute(path).lexically_normal().generic_u8string());
	return locks[std::hash<std::string>{}(key) % locks.size()];
}

// The entries of a directory whose folded name is the given one. Each directory is listed once and listed again
// only when its modification time changes, so a missing sibling costs a lookup instead of a scan.
std::vector<std::filesystem::path> FoldedEntries(const std::filesystem::path &directory, const std::string &folded)
{
	using Names = std::unordered_multimap<std::string, std::filesystem::path>;
	struct Listing
	{
		std::filesystem::file_time_type stamp;
		std::shared_ptr<const Names> names;
	};
	static std::mutex lock;
	static std::unordered_map<std::string, Listing> listings;

	std::error_code error;
	const auto key = std::filesystem::absolute(directory, error).lexically_normal().generic_u8string();
	const auto stamp = std::filesystem::last_write_time(directory, error);

	std::shared_ptr<const Names> names;
	{
		std::lock_guard<std::mutex> guard(lock);
		const auto existing = listings.find(key);
		if (!error && existing != listings.end() && existing->second.stamp == stamp) names = existing->second.names;
	}
	if (!names)
	{
		auto listed = std::make_shared<Names>();
		for (const auto &entry : std::filesystem::directory_iterator(directory))
			listed->emplace(detail::Fold(entry.path().filename().u8string()), entry.path().filename());
		names = listed;
		std::lock_guard<std::mutex> guard(lock);
		if (error) listings.erase(key);
		else listings.insert_or_assign(key, Listing{stamp, names});
	}

	std::vector<std::filesystem::path> matches;
	const auto range = names->equal_range(folded);
	for (auto it = range.first; it != range.second; ++it) matches.push_back(directory / it->second);
	return matches;
}

std::filesystem::path ExistingSibling(const std::filesystem::path &path)
{
	if (std::filesystem::is_regular_file(path) || std::filesystem::is_directory(path))
	{
		return path;
	}
	auto directory = path.has_parent_path() ? path.parent_path() : std::filesystem::path(".");
	if (!std::filesystem::is_directory(directory))
	{
		if (directory == path)
		{
			return {};
		}
		// Resolve source directory components too. Windows asset references often
		// differ in directory casing from their installed POSIX names.
		directory = ExistingSibling(directory);
		if (directory.empty() || !std::filesystem::is_directory(directory))
		{
			return {};
		}
	}
	std::filesystem::path found;
	for (const auto &candidate : FoldedEntries(directory, detail::Fold(path.filename().u8string())))
	{
		// Only entries of the folded name are queried: an unrelated entry (for example a Windows
		// temporary-directory socket) may have a status that cannot be opened.
		std::error_code error;
		if (std::filesystem::is_regular_file(candidate, error) || std::filesystem::is_directory(candidate, error))
		{
			detail::Require(found.empty(), "Ambiguous asset filename: " + path.u8string());
			found = candidate;
		}
	}
	return found;
}


std::uint64_t Digest(const std::vector<std::uint8_t> &bytes)
{
	std::uint64_t hash = 14695981039346656037ull;
	for (const auto value : bytes)
	{
		hash = (hash ^ value) * 1099511628211ull;
	}
	return hash;
}

std::string ContentName(const std::vector<std::uint8_t> &bytes)
{
	std::ostringstream name;
	name << std::hex << std::setfill('0') << std::setw(16) << Digest(bytes) << ".png";
	return name.str();
}

bool IsPng(const std::vector<std::uint8_t> &bytes)
{
	static constexpr std::uint8_t signature[] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
	return bytes.size() >= sizeof(signature) && std::equal(std::begin(signature), std::end(signature), bytes.begin());
}

bool HasEmbeddedImages(const Asset &asset)
{
	for (const auto &texture : asset.textures)
		if (!texture.encodedImage.empty()) return true;
	return false;
}

bool DiscardEmbeddedImages(Asset &asset)
{
	bool discarded = false;
	for (auto &texture : asset.textures)
	{
		discarded |= !texture.encodedImage.empty();
		texture.encodedImage.clear();
		texture.encodedImage.shrink_to_fit();
	}
	return discarded;
}

void PublishUnique(const std::filesystem::path &path, const std::vector<std::uint8_t> &bytes, const Limits &limits)
{
	if (std::filesystem::exists(path))
	{
		if (detail::ReadFile(path, limits) != bytes)
		{
			throw Error("Refusing to overwrite different existing content: " + path.u8string());
		}
		return;
	}
	try
	{
		detail::AtomicWrite(path, bytes, false);
	}
	catch (const Error &)
	{
		// Different models can publish the same content-addressed texture at
		// once. Accept an identical winner without replacing its file.
		if (!std::filesystem::is_regular_file(path) || detail::ReadFile(path, limits) != bytes)
		{
			throw;
		}
	}
}

bool ConvertTextures(LoadResult &result, const std::filesystem::path &source, const LoadOptions &options)
{
	auto &asset = result.asset;
	const bool wasMigrated = asset.texturesMigrated;
	bool changed = false;
	asset.texturesMigrated = true;
	if (asset.textures.empty())
	{
		return !wasMigrated;
	}
	const auto directory = result.output.parent_path() / "smTextures";
	const auto missing = [&](const std::string &name)
	{
		const auto message = "Missing texture: " + name + " (model " + source.u8string() + ")";
		if (options.missingTextures == MissingTexturePolicy::Fail)
		{
			throw Error(message);
		}
		result.diagnostics.push_back(message + "; reference retained, continuing load");
		asset.texturesMigrated = false;
	};
	for (auto &texture : asset.textures)
	{
		const auto path = texture.encodedImage.empty() ? ResolveTexturePath(texture.path, source.parent_path(), options.contentRoot) : std::filesystem::path{};
		if (path.empty() && texture.encodedImage.empty())
		{
			missing(texture.path);
			continue;
		}
		// Retry unresolved references without decoding/re-encoding already published PNGs.
		if (texture.opacityPath.empty() && texture.path.compare(0, 11, "smTextures/") == 0 && path.extension() == ".png")
		{
			continue;
		}
		const auto file = texture.encodedImage.empty() ? detail::ReadFile(path, options.limits) : std::vector<std::uint8_t>{};
		const auto &bytes = texture.encodedImage.empty() ? file : texture.encodedImage;
		Image image = DecodeImage(bytes, options.limits);
		bool merged = false;
		// An authored alpha channel takes precedence, including an entirely
		// opaque TGA. Do not open an unused external mask during publication.
		if (!texture.opacityPath.empty() && !image.hasAlpha)
		{
			const auto opacityPath = ResolveTexturePath(texture.opacityPath, source.parent_path(), options.contentRoot);
			if (opacityPath.empty())
			{
				missing(texture.opacityPath);
				continue;
			}
			const auto opacity = DecodeImage(detail::ReadFile(opacityPath, options.limits), options.limits);
			MergeOpacity(image, opacity);
			merged = true;
		}
		// The decode above validates a PNG; publish it as authored. Re-encoding
		// every image dominated the first load of HD content.
		const auto encoded = merged || !IsPng(bytes) ? EncodePng(image) : std::vector<std::uint8_t>{};
		const auto &png = encoded.empty() ? bytes : encoded;
		const auto name = ContentName(png);
		std::filesystem::create_directories(directory);
		PublishUnique(directory / name, png, options.limits);
		if (texture.sourcePath.empty())
		{
			texture.sourcePath = texture.path;
			texture.sourceOpacityPath = texture.opacityPath;
		}
		changed |= texture.path != "smTextures/" + name || !texture.opacityPath.empty() || !texture.encodedImage.empty();
		texture.path = "smTextures/" + name;
		texture.opacityPath.clear();
		texture.encodedImage.clear();
	}
	return changed || wasMigrated != asset.texturesMigrated;
}

Asset DecodeWithSkeleton(const std::vector<std::uint8_t> &bytes, Asset &&source, const Limits &limits)
{
	// Publication consumes an unpublished asset. Keep only its shared SMB while
	// decoding the validated replacement, instead of retaining two full copies.
	const auto skeleton = std::move(source.skeleton);
	const auto skeletonPath = std::move(source.skeletonPath);
	source = {};
	return Decode(bytes, limits, [&](const std::string &path) {
		detail::Require(skeleton && path == skeletonPath, "Skeleton dependency changed during publication");
		return skeleton;
	});
}

void SetSkeletonPath(Asset &asset, const std::filesystem::path &dependency, const std::filesystem::path &output)
{
	if (!asset.skeleton || dependency.empty()) return;
	auto path = dependency;
	const auto extension = detail::Fold(path.extension().u8string());
	if (extension == ".ase" || extension == ".glb") path.replace_extension(".smb");
	const auto relative = std::filesystem::absolute(path).lexically_normal().lexically_relative(
		std::filesystem::absolute(output).parent_path().lexically_normal());
	detail::Require(!relative.empty(), "SMD and SMB must have a portable relative path");
	asset.skeletonPath = relative.generic_u8string();
}

void UpgradeVersion2Textures(LoadResult &result, const std::filesystem::path &sourcePath,
	const std::vector<std::uint8_t> &source, const LoadOptions &options)
{
	if (options.migration != MigrationPolicy::Upgrade || !options.migrateTextures || result.asset.texturesMigrated)
	{
		return;
	}
	if (!ConvertTextures(result, sourcePath, options))
	{
		return;
	}
	const auto bytes = Encode(result.asset, options.limits);
	if (bytes == source)
	{
		return;
	}
	result.asset = DecodeWithSkeleton(bytes, std::move(result.asset), options.limits);
	detail::Require(detail::ReadFile(sourcePath, options.limits) == source, "Source changed during texture migration: " + sourcePath.u8string());
	detail::AtomicWrite(sourcePath, bytes, true);
	result.converted = true;
}

// Rewrites an installed SMD without the embedded images its caller discards.
void DiscardVersion2Images(LoadResult &result, const std::filesystem::path &sourcePath,
	const std::vector<std::uint8_t> &source, const LoadOptions &options)
{
	if (options.migration != MigrationPolicy::Upgrade || options.keepEmbeddedImages || !DiscardEmbeddedImages(result.asset))
	{
		return;
	}
	const auto bytes = Encode(result.asset, options.limits);
	result.asset = DecodeWithSkeleton(bytes, std::move(result.asset), options.limits);
	detail::Require(detail::ReadFile(sourcePath, options.limits) == source, "Source changed while discarding embedded images: " + sourcePath.u8string());
	detail::AtomicWrite(sourcePath, bytes, true);
	result.converted = true;
}

// A GLB's dependency slot holds the importer revision so fidelity fixes
// invalidate generated caches even when source bytes match. A GLB mesh bound
// to an external SMB (armor, heads) records a distinct value: the binding is by
// joint names, resolved against the current SMB on every load.
constexpr std::uint64_t glbImporterRevision = 8;

std::uint64_t GlbDependency(bool bound)
{
	return bound ? Digest(std::vector<std::uint8_t>{5, static_cast<std::uint8_t>(glbImporterRevision)}) : glbImporterRevision;
}

// The same-stem GLB that authors a compiled asset; a same-stem ASE keeps precedence.
std::filesystem::path AuthoringGlb(std::filesystem::path compiled)
{
	compiled.replace_extension(".ase");
	if (!ExistingSibling(compiled).empty())
	{
		return {};
	}
	compiled.replace_extension(".glb");
	return ExistingSibling(compiled);
}

// A GLB conversion carries its source's write time. Authors re-export while
// the game runs from the conversion; any other time makes it revalidate.
bool SameWriteTime(const std::filesystem::path &compiled, const std::filesystem::path &source)
{
	std::error_code first, second;
	const auto a = std::filesystem::last_write_time(compiled, first);
	const auto b = std::filesystem::last_write_time(source, second);
	return !first && !second && a == b;
}

void CarryWriteTime(const std::filesystem::path &compiled, const std::optional<std::filesystem::file_time_type> &time)
{
	std::error_code ignored;
	if (time) std::filesystem::last_write_time(compiled, *time, ignored);
}
}

std::filesystem::path ResolveTexturePath(const std::string &name, const std::filesystem::path &directory, const std::filesystem::path &root)
{
	auto portable = name;
	std::replace(portable.begin(), portable.end(), '\\', '/');
	const auto findRelative = [](const std::filesystem::path &directory, const std::string &reference)
	{
		std::filesystem::path relative;
		try
		{
			relative = std::filesystem::u8path(reference);
		}
		catch (const std::system_error &)
		{
			// Some source authoring directories contain non-UTF-8 bytes. Continue
			// trying the filename and valid suffixes instead of rejecting the model.
			return std::filesystem::path{};
		}
		// An absolute authoring path names the artist's machine, never game
		// content; its filename and suffixes are tried below.
		if (relative.has_root_name() || relative.has_root_directory())
		{
			return std::filesystem::path{};
		}
		const auto candidate = ExistingSibling(directory / relative);
		if (!candidate.empty() && std::filesystem::is_regular_file(candidate))
		{
			return candidate;
		}
		return std::filesystem::path{};
	};
	const auto filename = portable.substr(portable.find_last_of('/') + 1);
	if (const auto candidate = findRelative(directory, portable); !candidate.empty()) return candidate;
	if (const auto candidate = findRelative(root, portable); !candidate.empty()) return candidate;
	if (const auto candidate = findRelative(directory, filename); !candidate.empty()) return candidate;
	if (!root.empty())
	{
		// ASE files often retain an unavailable authoring drive. Rebase the
		// longest existing path suffix under the explicitly supplied content root.
		for (auto separator = portable.find('/'); separator != std::string::npos; separator = portable.find('/', separator + 1))
		{
			const auto candidate = findRelative(root, portable.substr(separator + 1));
			if (!candidate.empty())
			{
				return candidate;
			}
		}
	}
	return {};
}

void Save(const std::filesystem::path &path, const Asset &asset, const Limits &limits)
{
	const auto bytes = Encode(asset, limits);
	std::lock_guard<std::mutex> lock(PathLock(path));
	detail::AtomicWrite(path, bytes, true);
}

LoadResult Load(const std::filesystem::path &path, const LoadOptions &options)
{
	const auto requestedExtension = detail::Fold(path.extension().u8string());
	auto role = options.role;
	if (role == ImportRole::Automatic)
	{
		role = requestedExtension == ".smb" ? ImportRole::Skeleton : ImportRole::Model;
	}
	if (options.aseKind == AssetKind::Stage)
	{
		role = ImportRole::Stage;
	}
	auto sourcePath = options.forceReimport && (requestedExtension == ".smd" || requestedExtension == ".smb")
		? std::filesystem::path{} : ExistingSibling(path);
	auto outputPath = path;
	if (requestedExtension == ".ase" || requestedExtension == ".glb")
	{
		outputPath.replace_extension(role == ImportRole::Skeleton || role == ImportRole::Talk ? ".smb" : ".smd");
		if (!options.forceReimport && (options.preferCompiled || sourcePath.empty()))
		{
			const auto compiled = ExistingSibling(outputPath);
			if (!compiled.empty()) sourcePath = compiled;
		}
		// Game tables name every stage, prop and skeleton as ASE; content
		// re-authored as a same-stem GLB replaces that ASE.
		if (sourcePath.empty() && requestedExtension == ".ase")
		{
			auto glbPath = path;
			glbPath.replace_extension(".glb");
			sourcePath = ExistingSibling(glbPath);
		}
	}
	else if (sourcePath.empty() && (requestedExtension == ".smd" || requestedExtension == ".smb"))
	{
		auto asePath = path;
		asePath.replace_extension(".ase");
		sourcePath = ExistingSibling(asePath);
		if (sourcePath.empty())
		{
			asePath.replace_extension(".glb");
			sourcePath = ExistingSibling(asePath);
		}
	}
	detail::Require(!sourcePath.empty(), "Cannot find asset or its ASE/GLB source: " + path.u8string());
	const auto sourceExtension = detail::Fold(sourcePath.extension().u8string());
	const bool glb = sourceExtension == ".glb";
	const bool authoringSource = sourceExtension == ".ase" || glb;
	detail::Require(!options.forceReimport || authoringSource, "Reimport requires an ASE/GLB source: " + path.u8string());
	if (!authoringSource)
	{
		outputPath = sourcePath;
	}
	else if (const auto existing = ExistingSibling(outputPath); !existing.empty())
	{
		outputPath = existing;
	}
	// Taken before the bytes: a conversion never carries a newer export's time.
	std::optional<std::filesystem::file_time_type> glbTime;
	if (glb)
	{
		std::error_code error;
		const auto time = std::filesystem::last_write_time(sourcePath, error);
		if (!error) glbTime = time;
	}
	const auto source = detail::ReadFile(sourcePath, options.limits);
	LoadResult result;
	result.output = outputPath;
	const auto loadSkeleton = [&](const std::filesystem::path &dependencyPath) {
		detail::Require(role == ImportRole::Model, "Skeleton dependencies are supported only for models");
		if (options.loadSkeleton)
		{
			auto model = options.loadSkeleton(dependencyPath);
			detail::Require(static_cast<bool>(model), "Skeleton cache returned no model");
			return model;
		}
		LoadOptions dependencyOptions = options;
		dependencyOptions.skeleton.clear();
		dependencyOptions.aseKind = AssetKind::Model;
		dependencyOptions.role = ImportRole::Skeleton;
		auto dependency = Load(dependencyPath, dependencyOptions);
		result.diagnostics.insert(result.diagnostics.end(), dependency.diagnostics.begin(), dependency.diagnostics.end());
		return std::make_shared<const Model>(std::move(dependency.asset), options.limits);
	};
	const SkeletonResolver resolveSkeleton = [&](const std::string &reference) {
		return loadSkeleton(options.skeleton.empty() ? sourcePath.parent_path() / std::filesystem::u8path(reference) : options.skeleton);
	};
	if (IsVersion2(source) && !detail::HasCurrentLayout(source))
	{
		// An earlier converter wrote this file. Rebuild it from its authoring
		// source; a migrated original has to be restored and converted again.
		auto authored = sourcePath;
		authored.replace_extension(".ase");
		authored = ExistingSibling(authored);
		if (authored.empty()) authored = AuthoringGlb(sourcePath);
		detail::Require(!authored.empty(), "SMD/SMB written by an earlier converter: restore its original file and load it again: " +
			sourcePath.u8string());
		auto rebuild = options;
		rebuild.preferCompiled = false;
		rebuild.role = role;
		return Load(authored, rebuild);
	}
	if (IsVersion2(source))
	{
		// Self-contained models keep their own rig. Bound SMDs resolve their SMB
		// before acquiring a publication lock; the game cache shares that Model.
		result.asset = Decode(source, options.limits, resolveSkeleton);
		std::optional<std::filesystem::file_time_type> authoredTime;
		if (!options.forceReimport && result.asset.sourceDigest != 0)
		{
			const auto authored = requestedExtension == ".glb" ? ExistingSibling(path) : AuthoringGlb(sourcePath);
			if (!authored.empty())
			{
				if (!SameWriteTime(sourcePath, authored) || result.asset.dependencyDigest != GlbDependency(!options.skeleton.empty())
					|| result.asset.sourceRole != static_cast<std::uint32_t>(role))
				{
					auto revalidate = options;
					revalidate.preferCompiled = false;
					revalidate.role = role;
					return Load(authored, revalidate);
				}
				std::error_code error;
				const auto time = std::filesystem::last_write_time(authored, error);
				if (!error) authoredTime = time;
			}
		}
		if (options.migration == MigrationPolicy::Upgrade && options.migrateTextures && !result.asset.texturesMigrated)
		{
			std::lock_guard<std::mutex> lock(PathLock(result.output));
			const auto current = detail::ReadFile(sourcePath, options.limits);
			if (current != source) result.asset = DecodeWithSkeleton(current, std::move(result.asset), options.limits);
			SetSkeletonPath(result.asset, options.skeleton, result.output);
			UpgradeVersion2Textures(result, sourcePath, current, options);
		}
		if (options.migration == MigrationPolicy::Upgrade && !options.keepEmbeddedImages && HasEmbeddedImages(result.asset))
		{
			std::lock_guard<std::mutex> lock(PathLock(result.output));
			const auto current = detail::ReadFile(sourcePath, options.limits);
			if (current != source) result.asset = DecodeWithSkeleton(current, std::move(result.asset), options.limits);
			SetSkeletonPath(result.asset, options.skeleton, result.output);
			DiscardVersion2Images(result, sourcePath, current, options);
		}
		if (result.converted) CarryWriteTime(sourcePath, authoredTime);
		SetSkeletonPath(result.asset, options.skeleton, result.output);
		return result;
	}
	// Resolve dependencies before taking the output lock; skeleton loads may
	// otherwise reenter the same striped mutex.
	std::shared_ptr<const Model> skeleton;
	if (!options.skeleton.empty())
	{
		detail::Require(!glb || role == ImportRole::Model, "Only GLB models bind to an external skeleton");
		const auto skeletonPath = ExistingSibling(options.skeleton);
		const bool sameSource = !skeletonPath.empty() && std::filesystem::equivalent(sourcePath, skeletonPath);
		// A single ASE may author both the mesh and its joints (pets and healing
		// effects do this). Import its hierarchy once; importing a second copy as
		// an external skeleton would duplicate nodes/tracks. Binary self-dependencies
		// and skeleton/talk self-dependencies remain invalid.
		detail::Require(!sameSource || (sourceExtension == ".ase" && role == ImportRole::Model),
			"An asset cannot be its own external skeleton");
		if (!sameSource)
		{
			skeleton = loadSkeleton(options.skeleton);
		}
	}
	const SkeletonResolver importedSkeleton = [&](const std::string &) {
		detail::Require(static_cast<bool>(skeleton), "Converted model introduced an unexpected skeleton dependency");
		return skeleton;
	};
	std::lock_guard<std::mutex> lock(PathLock(result.output));
	{
		// This reread guards concurrent publication; release its duplicate byte
		// buffer before importing or encoding the model.
		const auto currentSource = detail::ReadFile(sourcePath, options.limits);
		if (currentSource != source)
		{
			if (!authoringSource && IsVersion2(currentSource))
			{
				result.asset = Decode(currentSource, options.limits, importedSkeleton);
				SetSkeletonPath(result.asset, options.skeleton, result.output);
				UpgradeVersion2Textures(result, sourcePath, currentSource, options);
				return result;
			}
			throw Error("Source changed during conversion: " + sourcePath.u8string());
		}
	}
	if (authoringSource)
	{
		// Runtime compiled-first loads never compare authoring dependency hashes.
		// Avoid serializing the shared SMB again for each mesh being converted.
		auto dependency = glb ? GlbDependency(skeleton != nullptr) :
			(skeleton && !options.preferCompiled ? Digest(Encode(skeleton->Data(), options.limits)) : 0);
		if (!glb)
		{
			std::vector<std::uint8_t> recipe{4}; // Mesh-local data with an external SMB binding.
			for (unsigned shift = 0; shift < 64; shift += 8) recipe.push_back(static_cast<std::uint8_t>(dependency >> shift));
			dependency = Digest(recipe);
		}
		if (!glb && role == ImportRole::Stage)
		{
			std::vector<std::uint8_t> recipe{3}; // Stage base-UV material fallback and bake inputs.
			for (const auto value : {options.stageLighting.direction[0], options.stageLighting.direction[1],
				options.stageLighting.direction[2], options.stageLighting.brightness, options.stageLighting.contrast})
				for (unsigned shift = 0; shift < 32; shift += 8) recipe.push_back(static_cast<std::uint32_t>(value) >> shift);
			dependency = Digest(recipe);
		}
		if (!options.forceReimport && std::filesystem::is_regular_file(result.output))
		{
			const auto cache = detail::ReadFile(result.output, options.limits);
			if (detail::HasCurrentLayout(cache))
			{
				auto stored = detail::DecodeBinary(cache, options.limits);
				const auto &asset = stored.asset;
				if (asset.sourceDigest == Digest(source) && asset.dependencyDigest == dependency && asset.sourceRole == static_cast<std::uint32_t>(role)
					&& (glb || role != ImportRole::Model || (asset.hasAuthoredPivot &&
						std::all_of(asset.meshes.begin(), asset.meshes.end(), [](const Mesh &mesh) {
							return mesh.vertexLighting == VertexLighting::PristonEndpoint;
						}))))
				{
					result.asset = stored.Resolve(options.limits, importedSkeleton);
					SetSkeletonPath(result.asset, options.skeleton, result.output);
					UpgradeVersion2Textures(result, result.output, cache, options);
					if (!options.keepEmbeddedImages && HasEmbeddedImages(result.asset))
						DiscardVersion2Images(result, result.output, detail::ReadFile(result.output, options.limits), options);
					if (glb) CarryWriteTime(result.output, glbTime);
					return result;
				}
			}
		}
		if (glb)
		{
			result.asset = ImportGlb(source, options.limits, role);
			if (skeleton)
			{
				// A GLB mesh swaps in over the rig the model index names, as SMD bodies do.
				const auto dropped = BindSkeletonByName(result.asset, skeleton, options.limits);
				if (dropped)
					result.diagnostics.push_back(sourcePath.u8string() + ": " + std::to_string(dropped) +
						" animation tracks of skeleton joints ignored; the external skeleton animates them");
			}
		}
		else
		{
			const std::string text(source.begin(), source.end());
			result.asset = ImportAse(text, role == ImportRole::Stage ? AssetKind::Stage : AssetKind::Model, skeleton, options.limits, role, options.stageLighting);
		}
		result.asset.sourceDigest = Digest(source);
		result.asset.dependencyDigest = dependency;
	}
	else
	{
		result.asset = ImportVersion1(source, skeleton, options.limits, role);
	}
	result.asset.name = sourcePath.stem().u8string();
	SetSkeletonPath(result.asset, options.skeleton, result.output);
	result.converted = true;
	if (options.migration == MigrationPolicy::ReadOnly)
	{
		result.output.clear();
		return result;
	}
	if (options.migrateTextures)
	{
		ConvertTextures(result, sourcePath, options);
	}
	if (!options.keepEmbeddedImages)
	{
		DiscardEmbeddedImages(result.asset);
	}
	const auto bytes = Encode(result.asset, options.limits);
	// Validate the exact publication bytes and retain that decoded result.
	result.asset = DecodeWithSkeleton(bytes, std::move(result.asset), options.limits);
	if (detail::ReadFile(sourcePath, options.limits) != source)
	{
		throw Error("Source changed during conversion: " + sourcePath.u8string());
	}
	if (authoringSource)
	{
		if (std::filesystem::is_regular_file(result.output))
		{
			const auto previous = detail::ReadFile(result.output, options.limits);
			if (detail::HasCurrentLayout(previous))
			{
				const auto existing = detail::DecodeBinary(previous, options.limits);
				detail::Require(existing.asset.sourceDigest != 0, "Refusing to replace a version-2 asset that was not generated from an authoring source");
			}
			else if (!IsVersion2(previous) && options.keepSourceBackup)
			{
				const auto backup = std::filesystem::path(result.output.native() + std::filesystem::path(".v1.bak").native());
				PublishUnique(backup, previous, options.limits);
				result.backup = backup;
			}
			detail::AtomicWrite(result.output, bytes, true);
		}
		else
		{
			PublishUnique(result.output, bytes, options.limits);
		}
		if (glb) CarryWriteTime(result.output, glbTime);
	}
	else
	{
		if (options.keepSourceBackup)
		{
			result.backup = std::filesystem::path(sourcePath.native() + std::filesystem::path(".v1.bak").native());
			PublishUnique(result.backup, source, options.limits);
		}
		detail::AtomicWrite(sourcePath, bytes, true);
	}
	return result;
}
}
