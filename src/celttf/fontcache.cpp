#include "fontcache.h"

#include <string_view>
#include <utility>
#include <system_error>
#include <type_traits>
#include <utility>

#include <boost/container_hash/hash.hpp>
#ifdef _WIN32
#include <fmt/format.h>
#endif

#include <celcompat/charconv.h>
#include <celutil/logger.h>
#ifdef _WIN32
#include <celutil/winutil.h>
#endif

using celestia::util::GetLogger;

namespace celestia::ttf
{

namespace
{
using PathView = std::basic_string_view<std::filesystem::path::value_type>;

template<typename T>
    requires std::is_arithmetic_v<T>
bool
parseFromPathView(PathView source, T& value)
{
#ifdef _WIN32
    fmt::basic_memory_buffer<char> buffer;
    util::WideToUTF8(source, buffer);
    const auto start = buffer.data();
    const auto end = start + buffer.size();
#else
    const auto start = source.data();
    const auto end = start + source.size();
#endif

    compat::from_chars_result result;
    T temp;
    if constexpr (std::is_floating_point_v<T>)
        result = compat::from_chars(start, end, temp, compat::chars_format::fixed);
    else
        result = compat::from_chars(start, end, temp);

    if (result.ec == std::errc{} && result.ptr == end)
    {
        value = temp;
        return true;
    }

    return false;
}

}

std::size_t
FontCache::CacheKeyHash::operator()(const CacheKey& key) const
{
    std::size_t seed = 0;
    boost::hash_combine(seed, std::filesystem::hash_value(key.path));
    boost::hash_combine(seed, key.index);
    boost::hash_combine(seed, key.baseSize);
    return seed;
}

FontCache::FontCache(CreateToken,
                     const Renderer* renderer,
                     UniqueFTLibrary&& ftLibrary) :
    m_renderer(renderer),
    m_ftLibrary(std::move(ftLibrary))
{
}

std::shared_ptr<FontCache>
FontCache::create(const Renderer* renderer)
{
    UniqueFTLibrary library;
    if (FT_Library lib; FT_Init_FreeType(&lib) == 0)
        library = UniqueFTLibrary(lib);
    else
        GetLogger()->error("Could not init freetype library\n");

    return std::make_shared<FontCache>(CreateToken{}, renderer, std::move(library));
}

std::shared_ptr<TextureFont>
FontCache::loadFont(const std::filesystem::path& path,
                    unsigned int index,
                    float baseSize)
{
    if (path.empty() || !m_ftLibrary)
        return nullptr;

    CacheKey key{ path, index, baseSize };
    auto [it, inserted] = m_cache.try_emplace(key);
    if (!inserted)
    {
        if (auto font = it->second.lock(); font)
            return font;
    }

    auto font = TextureFont::load(shared_from_this(), path, index, baseSize);
    it->second = font;
    std::erase_if(m_cache, [](const auto& p) { return p.second.expired(); });
    return font;
}

std::shared_ptr<TextureFont>
FontCache::loadFont(const std::filesystem::path& path)
{
    float size = TextureFont::kDefaultSize;
    unsigned int index = 0;

    constexpr auto sep = static_cast<std::filesystem::path::value_type>(',');
    PathView pathView(path.native());
    auto pos = pathView.rfind(sep);
    if (pos == PathView::npos || !parseFromPathView(pathView.substr(pos + 1), size))
        return loadFont(path, index, size);

    pathView = pathView.substr(0, pos);
    if (pathView.empty())
        return nullptr;

    pos = pathView.rfind(sep);
    if (pos != PathView::npos && parseFromPathView(pathView.substr(pos + 1), index))
    {
        pathView = pathView.substr(0, pos);
        if (pathView.empty())
            return nullptr;
    }

    return loadFont(pathView, index, size);
}

}
