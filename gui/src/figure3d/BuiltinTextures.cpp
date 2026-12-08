#include "QtRocket/gui/figure3d/BuiltinTextures.h"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <QByteArray>
#include <QFile>
#include <QIODevice>
#include <QString>

#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/rocket/DefaultAppearance.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

bool BuiltinTextures::isBuiltIn(std::string_view name) noexcept
{
    // Apple's libc++ has no std::ranges::contains.
    const std::span<const std::string_view> names = DefaultAppearance::builtInTextureNames();
    return std::ranges::find(names, name) != names.end();
}

std::optional<QString> BuiltinTextures::resourcePath(std::string_view name)
{
    if (!isBuiltIn(name))
    {
        return std::nullopt;
    }
    return QtStrings::fromUtf8(kResourcePrefix) + QtStrings::fromUtf8(name);
}

Result<std::vector<std::byte>> BuiltinTextures::bytes(std::string_view name)
{
    const std::optional<QString> path = resourcePath(name);
    if (!path.has_value())
    {
        return fail(ErrorCode::NOT_FOUND,
                    "Texture resource not found: " + std::string(name) + " (no built-in texture)");
    }
    QFile file(*path);
    if (!file.open(QIODevice::ReadOnly))
    {
        return fail(ErrorCode::NOT_FOUND, "Texture resource not found: " + std::string(name));
    }
    const QByteArray       data = file.readAll();
    std::vector<std::byte> bytes(static_cast<std::size_t>(data.size()));
    if (!bytes.empty())
    {
        std::memcpy(bytes.data(), data.constData(), bytes.size());
    }
    return bytes;
}

}  // namespace QtRocket::Gui
