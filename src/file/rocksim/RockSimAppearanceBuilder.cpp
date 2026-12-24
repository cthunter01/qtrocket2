#include "QtRocket/file/rocksim/RockSimAppearanceBuilder.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <format>
#include <memory>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#include "QtRocket/document/Attachment.h"
#include "QtRocket/document/DecalImage.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/attachments/FileSystemAttachment.h"
#include "QtRocket/file/DocumentLoadingContext.h"
#include "QtRocket/file/openrocket/AppearanceHandler.h"
#include "QtRocket/file/openrocket/DocumentConfig.h"
#include "QtRocket/file/openrocket/LoaderWarnings.h"
#include "QtRocket/file/rocksim/RockSimAttachmentFactory.h"
#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/rocket/Decal.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/JavaExceptionMessages.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket
{

namespace
{

/// A pair of numbers of a texture, "u,v,..." (Java: value.split(",") and the first two read).
struct Pair
{
    double u{0.0};
    double v{0.0};
};

/// @p text with every @p target taken out, from left to right (Java: String.replace(target,
/// "")).
[[nodiscard]] std::string withoutEvery(std::string_view text, std::string_view target)
{
    std::string result;
    std::size_t from = 0;
    for (std::size_t at = text.find(target); at != std::string_view::npos;
         at             = text.find(target, from))
    {
        result += text.substr(from, at - from);
        from = at + target.size();
    }
    result += text.substr(from);
    return result;
}

/// The length of @p text as a Java String counts it, as a Java int would hold it.
[[nodiscard]] std::int64_t javaLengthOf(std::string_view text) noexcept
{
    return static_cast<std::int64_t>(Strings::javaLength(text));
}

/// @p text without its last character (Java: substring(0, length() - 1), which takes the last
/// UTF-16 code unit; see the class comment). @p text is not empty and is UTF-8, as SimpleSax
/// hands it over.
[[nodiscard]] std::string_view withoutLastCharacter(std::string_view text) noexcept
{
    std::size_t end = text.size() - 1;
    // The bytes that continue a character are 10xxxxxx.
    while (end > 0 && (static_cast<unsigned char>(text[end]) & 0xC0U) == 0x80U)
    {
        --end;
    }
    return text.substr(0, end);
}

/// Element @p index of @p fields, read by Java's Double.parseDouble, or the failure of Java's
/// `Double.parseDouble(c[index])`: the array's bounds checked first, then the number.
[[nodiscard]] Result<double> numberOf(const std::vector<std::string>& fields, std::size_t index)
{
    if (index >= fields.size())
    {
        return fail(ErrorCode::INVALID_ARGUMENT, JavaExceptionMessages::indexOutOfBounds(
                                                     static_cast<std::int64_t>(index),
                                                     static_cast<std::int64_t>(fields.size())));
    }
    return DocumentConfig::parseDouble(fields[index]);
}

/// The first two numbers of @p value (Java: `String[] c = value.split(","); set(
/// Double.parseDouble(c[0]), Double.parseDouble(c[1]));`, evaluated from left to right).
[[nodiscard]] Result<Pair> pairOf(std::string_view value)
{
    const std::vector<std::string> fields = Strings::splitJava(value, ',');
    const Result<double>           u      = numberOf(fields, 0);
    if (!u)
    {
        return std::unexpected(u.error());
    }
    const Result<double> v = numberOf(fields, 1);
    if (!v)
    {
        return std::unexpected(v.error());
    }
    return Pair{.u = *u, .v = *v};
}

/// The largest value of a channel of a colour.
constexpr int kMaxChannel = 255;

/// java.awt.Color's message for the channels of @p channels (red, green, blue) outside 0 to 255,
/// or "" when there is none (Color.testColorValueRange(); the alpha, which comes first there, is
/// always 255 here).
[[nodiscard]] std::string channelsOutOfRange(const std::array<int, 3>& channels)
{
    static constexpr std::array<std::string_view, 3> kNames{" Red", " Green", " Blue"};
    std::string                                      bad;
    for (std::size_t i = 0; i < channels.size(); ++i)
    {
        if (channels.at(i) < 0 || channels.at(i) > kMaxChannel)
        {
            bad += kNames.at(i);
        }
    }
    return bad;
}

}  // namespace

RockSimAppearanceBuilder::RockSimAppearanceBuilder(const DocumentLoadingContext& context)
  : m_context(&context)
{
}

void RockSimAppearanceBuilder::processElement(std::string_view element, std::string_view content,
                                              WarningSet& warnings)
{
    Result<void> processed;
    if (element == RockSimCommonConstants::kTexture)
    {
        processed = parseTexture(content, warnings);
    }
    else if (element == RockSimCommonConstants::kOpacity)
    {
        const Result<double> opacity = DocumentConfig::parseDouble(content);
        if (opacity)
        {
            setOpacity(*opacity);
        }
        else
        {
            processed = std::unexpected(opacity.error());
        }
    }
    else if (element == RockSimCommonConstants::kDiffuseColor)
    {
        const Result<Color> paint = parseColor(content);
        if (paint)
        {
            setPaint(*paint);
        }
        else
        {
            processed = std::unexpected(paint.error());
        }
    }
    // Ambient, Diffuse, Specular, AbientColor, SpecularColor, UseSingleColor and
    // SimpleColorModel are ignored, as everything else.
    if (!processed)
    {
        warnings.add(std::format("Could not convert {} value of {}: {}", element, content,
                                 processed.error().message));
    }
}

Result<void> RockSimAppearanceBuilder::parseTexture(std::string_view s, WarningSet& warnings)
{
    const std::string_view trimmed = Strings::trim(s);
    if (trimmed.empty())
    {
        return {};
    }
    const std::vector<std::string> parts = Strings::splitJava(trimmed, '|');

    m_flipr = false;
    m_flips = false;
    for (const std::string& part : parts)
    {
        if (Result<void> read = parseTexturePart(part, warnings); !read)
        {
            return read;
        }
    }

    if (m_repeat)
    {
        setEdgeMode(Decal::EdgeMode::REPEAT);
    }
    if (m_preventSeam)
    {
        setEdgeMode(Decal::EdgeMode::MIRROR);
    }
    if (!m_flips)
    {
        setScaleUV(getScaleU(), getScaleV() * -1);
        setOffset(getOffsetU(), -1 - getOffsetV());
    }
    if (!m_flipr)
    {
        setScaleUV(getScaleU() * -1, getScaleV());
        setOffset(-1 - getOffsetU(), getOffsetV());
    }
    // interpolate and flipt are read and not used, as in Java.
    return {};
}

Result<void> RockSimAppearanceBuilder::parseTexturePart(std::string_view part, WarningSet& warnings)
{
    // Sometimes it is name=(value) and sometimes name(value)
    const std::int64_t length = javaLengthOf(part);
    const std::size_t  open   = part.find('(');
    if (open == std::string_view::npos)
    {
        // part.substring(0, part.indexOf("("))
        return fail(ErrorCode::INVALID_ARGUMENT,
                    JavaExceptionMessages::substringOutOfBounds(0, -1, length));
    }
    const std::string name = withoutEvery(part.substr(0, open), "=");

    // part.substring(part.indexOf("(") + 1, part.length() - 1)
    const std::int64_t begin = javaLengthOf(part.substr(0, open)) + 1;
    const std::int64_t end   = length - 1;
    if (begin > end)
    {
        return fail(ErrorCode::INVALID_ARGUMENT,
                    JavaExceptionMessages::substringOutOfBounds(begin, end, length));
    }
    const std::string_view value = withoutLastCharacter(part).substr(open + 1);

    if (name == "file")
    {
        if (!value.empty())
        {
            attachImage(value, warnings);
        }
    }
    else if (name == "repeat")
    {
        m_repeat = value == "1";
    }
    else if (name == "flipr")
    {
        m_flipr = value == "1";
    }
    else if (name == "flips")
    {
        m_flips = value == "1";
    }
    else if (name == "preventseam")
    {
        m_preventSeam = value == "1";
    }
    else if (name == "position" || name == "origin" || name == "scale")
    {
        const Result<Pair> pair = pairOf(value);
        if (!pair)
        {
            return std::unexpected(pair.error());
        }
        if (name == "position")
        {
            setOffset(pair->u, pair->v);
        }
        else if (name == "origin")
        {
            setCenter(pair->u, pair->v);
        }
        else
        {
            setScaleUV(pair->u, pair->v);
        }
    }
    // "interpolate" and "flipt" are read and not used; anything else is passed over.
    return {};
}

void RockSimAppearanceBuilder::attachImage(std::string_view value, WarningSet& warnings)
{
    OpenRocketDocument* const document = m_context->getOpenRocketDocument();
    if (document == nullptr)
    {
        bug("The loading context of a RockSim texture has no document");
    }
    // OpenRocket bug 178: Java asks for the attachment named "file", the name of the part,
    // where it means the file the part names, and looks whether that file exists in the
    // current directory. Here the image is the file named, by the rule of the .ork loader's
    // decals (see the class comment).
    const std::shared_ptr<const Attachment> attachment =
        AppearanceHandler::readableImage(value, *m_context, warnings);
    if (attachment == nullptr)
    {
        // Refused, with the warning.
        return;
    }
    if (!document->hasDecalImage(attachment) && !isGiven(*attachment))
    {
        // If we can't find the file on the filesystem, we just ignore the decal.
        return;
    }
    // Not OpenRocket's: the images of a document are bounded, as the .ork loader bounds them.
    if (document->getDecalImageCount() >= DocumentConfig::kMaxDecalImages &&
        !document->hasDecalImage(attachment))
    {
        warnings.add(LoaderWarnings::tooManyDecalImages());
        return;
    }
    setImage(document->getDecalImage(attachment)->getName());
}

bool RockSimAppearanceBuilder::isGiven(const Attachment& attachment) const
{
    if (const auto* const file = dynamic_cast<const FileSystemAttachment*>(&attachment))
    {
        // A regular file: a directory, which Java's File.exists() takes too, is no image (nor is
        // anything else the save could not read).
        std::error_code error;
        return std::filesystem::is_regular_file(file->getLocation(), error);
    }
    if (const auto* const archive =
            dynamic_cast<const RockSimAttachmentFactory*>(m_context->getAttachmentFactory()))
    {
        return archive->hasImage(attachment.getName());
    }
    // The attachments of a context that RockSimLoader::load() did not make: they are read.
    return attachment.getBytes().has_value();
}

Result<Color> RockSimAppearanceBuilder::parseColor(std::string_view s)
{
    // blue and white came from a real file.
    if (s == "blue")
    {
        return Color{0, 0, 255};
    }
    if (s == "white")
    {
        return Color{255, 255, 255};
    }
    // I guessed these are valid color names in Rksim.
    if (s == "red")
    {
        return Color{255, 0, 0};
    }
    if (s == "green")
    {
        return Color{0, 255, 0};
    }
    if (s == "black")
    {
        return Color{0, 0, 0};
    }
    const std::string              text = withoutEvery(withoutEvery(s, "rgb("), ")");
    const std::vector<std::string> ss   = Strings::splitJava(text, ',');
    std::array<int, 3>             channels{};
    for (std::size_t i = 0; i < channels.size(); ++i)
    {
        if (i >= ss.size())
        {
            return fail(ErrorCode::INVALID_ARGUMENT,
                        JavaExceptionMessages::indexOutOfBounds(
                            static_cast<std::int64_t>(i), static_cast<std::int64_t>(ss.size())));
        }
        const Result<int> channel = DocumentConfig::parseInt(ss[i]);
        if (!channel)
        {
            return std::unexpected(channel.error());
        }
        channels.at(i) = *channel;
    }
    // OpenRocket bug 176: Java's ORColor stores a channel outside 0 to 255 as it is, which
    // java.awt.Color refuses with this message when the colour is drawn.
    if (const std::string bad = channelsOutOfRange(channels); !bad.empty())
    {
        return fail(ErrorCode::INVALID_ARGUMENT,
                    "Color parameter outside of expected range:" + bad);
    }
    return Color{channels[0], channels[1], channels[2]};
}

Color RockSimAppearanceBuilder::weight(const Color& c, double w) noexcept
{
    return Color{MathUtil::javaIntCast(c.red() * w), MathUtil::javaIntCast(c.green() * w),
                 MathUtil::javaIntCast(c.blue() * w), c.alpha()};
}

}  // namespace QtRocket
