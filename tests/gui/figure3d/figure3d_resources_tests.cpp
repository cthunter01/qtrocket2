// The resources of the 3D view (gui/resources/CMakeLists.txt, Milestone 6): OpenRocket's GLSL
// programs (gui/resources/shaders/README.md) and its built-in textures
// (gui/resources/textures/README.md) are in the program, each where the code looks for it. No
// OpenGL here: the shaders are read as text and the textures decoded as images (their format and
// size only); compiling and linking the programs is the gl suites' (gui.opengl).

#include <array>
#include <cstddef>
#include <format>
#include <memory>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QByteArray>
#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QIODevice>
#include <QImage>
#include <QImageReader>
#include <QString>
#include <QStringList>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/motor/Manufacturer.h"
#include "QtRocket/motor/Motor.h"
#include "QtRocket/motor/ThrustCurveMotor.h"
#include "QtRocket/rocket/ComponentFactory.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/DefaultAppearance.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

namespace
{

using Figure3DResources = Test::GuiTest;

/// The manufacturers whose motors have a default texture of their own, and one of the others.
constexpr std::array<std::string_view, 4> kMotorManufacturers{"Estes", "AeroTech", "Klima",
                                                              "Quest"};

/// @p list as standard strings, which GoogleTest prints readably.
[[nodiscard]] std::vector<std::string> standardStrings(const QStringList& list)
{
    std::vector<std::string> strings;
    strings.reserve(static_cast<std::size_t>(list.size()));
    for (const QString& text : list)
    {
        strings.push_back(text.toStdString());
    }
    return strings;
}

/// The shaders the design view's passes load, as OpenRocket names them under
/// swing/src/main/resources/shaders/ (gui/resources/shaders/README.md), sorted.
[[nodiscard]] std::vector<std::string> expectedShaders()
{
    return {
        "billboard_fragment.glsl",
        "billboard_vertex.glsl",
        "fragment.glsl",
        "post/ambient_occlusion_fragment.glsl",
        "post/fxaa_fragment.glsl",
        "post/fxaa_vertex.glsl",
        "post/outline_fragment.glsl",
        "post/outline_vertex.glsl",
        "post/screen_quad_fragment.glsl",
        "post/screen_quad_vertex.glsl",
        "post/transparency_composite_fragment.glsl",
        "shadow_fragment.glsl",
        "shadow_vertex.glsl",
        "vertex.glsl",
    };
}

/// Every file under the resource directory @p directory, as its path below it, sorted.
[[nodiscard]] QStringList resourceFilesUnder(const QString& directory)
{
    QStringList  files;
    QDirIterator iterator(directory, QDir::Files, QDirIterator::Subdirectories);
    while (iterator.hasNext())
    {
        files.append(iterator.next().mid(directory.size() + 1));
    }
    files.sort();
    return files;
}

/// The bytes of the resource @p path, or an empty array when it cannot be read.
[[nodiscard]] QByteArray resourceBytes(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
    {
        return {};
    }
    return file.readAll();
}

/// The first line of @p text that is neither empty nor a // comment, trimmed.
[[nodiscard]] QByteArray firstNonCommentLine(const QByteArray& text)
{
    for (const QByteArray& line : text.split('\n'))
    {
        const QByteArray trimmed = line.trimmed();
        if (!trimmed.isEmpty() && !trimmed.startsWith("//"))
        {
            return trimmed;
        }
    }
    return {};
}

/// What is wrong with the shader @p name (a path below :/shaders), or an empty string: it must be
/// there and not empty, start with its attribution line, and have '#version 140' as its first line
/// that is not a comment.
[[nodiscard]] std::string shaderProblem(const std::string& name)
{
    const QByteArray text =
        resourceBytes(QStringLiteral(":/shaders/") + QString::fromStdString(name));
    if (text.isEmpty())
    {
        return name + ": missing or empty";
    }
    const QByteArray attribution =
        QByteArray(
            "// From OpenRocket (https://github.com/openrocket/openrocket), "
            "swing/src/main/resources/shaders/") +
        QByteArray::fromStdString(name) + ", GPL-3.0-or-later.\n";
    if (!text.startsWith(attribution))
    {
        return name + ": no attribution line";
    }
    const QByteArray version = firstNonCommentLine(text);
    if (version != "#version 140")
    {
        return name + ": the first line after the comments is " + version.toStdString();
    }
    return {};
}

/// The problems of every shader expectedShaders() names.
[[nodiscard]] std::vector<std::string> shaderProblems()
{
    std::vector<std::string> problems;
    for (const std::string& name : expectedShaders())
    {
        std::string problem = shaderProblem(name);
        if (!problem.empty())
        {
            problems.push_back(std::move(problem));
        }
    }
    return problems;
}

/// A shipped file and the SHA-256 of OpenRocket's bytes (the READMEs' tables).
struct PinnedFile
{
    std::string_view name;
    std::string_view sha256;
};

/// OpenRocket's shaders (gui/resources/shaders/README.md): the SHA-256 of each file of
/// swing/src/main/resources/shaders/, which a shipped shader without its attribution line is.
constexpr std::array<PinnedFile, 14> kShaderHashes{{
    {.name   = "vertex.glsl",
     .sha256 = "c150fb5212f9cb21fdc1b038f0738b6ec5d692a3e0a488c02850a00ae44617fb"},
    {.name   = "fragment.glsl",
     .sha256 = "516a1547c86dfe982d6746536df602801a4a7ab1768969c6372de4ebed7807d8"},
    {.name   = "billboard_vertex.glsl",
     .sha256 = "eb6715eb69de183db908f7dc5d8c6d920c3ffdf2013c3994a986f64648d21b80"},
    {.name   = "billboard_fragment.glsl",
     .sha256 = "5b42cfd581388751c617c5c1edbc650d418300e9612a8186d4eec9ce17ab4841"},
    {.name   = "shadow_vertex.glsl",
     .sha256 = "ae99dcd441cbed555ad561c450fa57c83f6e20eb9c86da54a6845c40f513ad7d"},
    {.name   = "shadow_fragment.glsl",
     .sha256 = "6bf371f83ec2af441b001ff270c01f1be91acff1d3b37d4ce690a796585d3ace"},
    {.name   = "post/screen_quad_vertex.glsl",
     .sha256 = "81e3381478a5c7a25011662a79469cee9eb631a1cb0fad922458e8c041dbf385"},
    {.name   = "post/screen_quad_fragment.glsl",
     .sha256 = "abf1af14dc4d3108dbf5a79d8c4745879276e2bd570b7725fe7370304500808f"},
    {.name   = "post/outline_vertex.glsl",
     .sha256 = "87bd8a9f58a80b16f0830bc091c8962d4be9e86ed0533163cd9feb6608b271a2"},
    {.name   = "post/outline_fragment.glsl",
     .sha256 = "2ab5dbd0988616dfbbaf5c062366cacea852f7092282b3776e5bff53cf66eb27"},
    {.name   = "post/transparency_composite_fragment.glsl",
     .sha256 = "a9bf1336013f090c173d5fa8d4bcd004f3e687caf67485ec9b8c7893190fcacc"},
    {.name   = "post/fxaa_vertex.glsl",
     .sha256 = "81e3381478a5c7a25011662a79469cee9eb631a1cb0fad922458e8c041dbf385"},
    {.name   = "post/fxaa_fragment.glsl",
     .sha256 = "1363b75a17a01e6fd9708d3c7307178ac561a8d790631b116a79669d91520856"},
    {.name   = "post/ambient_occlusion_fragment.glsl",
     .sha256 = "e796119ff7c9255e0102a69be980e5c2b8480cdd5fcac61dd735e43f4f1d1b76"},
}};

/// OpenRocket's built-in textures (gui/resources/textures/README.md), by their path below
/// datafiles/textures/, each shipped byte for byte.
constexpr std::array<PinnedFile, 10> kTextureHashes{{
    {.name   = "balsa.jpg",
     .sha256 = "22fcd02a0dd8cf8703f12f520f76ba2c73d615f3ac14a4066fa7a83390e2f90d"},
    {.name   = "chute.jpg",
     .sha256 = "679e09ea0782660692eecad70770feadd00a0db68003c22b63c6caddb1d9db1b"},
    {.name   = "hardboard.jpg",
     .sha256 = "a1222fc268d8b257fb34fa65caee0e7fd734a68e1a808c91a985a525c94cb33f"},
    {.name   = "spiral-wound-alpha.png",
     .sha256 = "47764d585bbb3f04bcf28d372dd9d8a1f8a64641bf206afe7a72b9bb7b5fa0e2"},
    {.name   = "wadding.png",
     .sha256 = "60ea9baabe53113465c019a90ac98c1dc59942167bf8fb916359c98cf132a7de"},
    {.name   = "wood.jpg",
     .sha256 = "4c5fe863a4ce7a7d6b93604ac89bbfc6146cc47dc01c805d57d09fa7288f08d4"},
    {.name   = "motors/aerotech.png",
     .sha256 = "2206008d849fcd2df02aea927a9e39ab2f76b9aa616695b6051a26950618a871"},
    {.name   = "motors/estes.jpg",
     .sha256 = "bcb6214e87f3e5269f0dca14f0590c3cf6cd964f498548b95d9dbfccd50b0f70"},
    {.name   = "motors/klima.jpg",
     .sha256 = "92658bf0e4ce85cc353a7a3fcc9dfb66ce94999e806f3a2a70d0e8a7ac526bf6"},
    {.name   = "motors/reusable.png",
     .sha256 = "299ed8a7ba1c3b4286be9feb00de5295906347f7294de21109c24ffc231b9f99"},
}};

/// The SHA-256 of @p bytes, in lower-case hexadecimal.
[[nodiscard]] std::string sha256Of(const QByteArray& bytes)
{
    return QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex().toStdString();
}

/// @p text after its first line (empty when it has one line only).
[[nodiscard]] QByteArray withoutFirstLine(const QByteArray& text)
{
    const auto end = text.indexOf('\n');
    return end < 0 ? QByteArray() : text.mid(end + 1);
}

/// Each of @p files as "<name> <SHA-256>".
[[nodiscard]] std::vector<std::string> pinnedLines(std::span<const PinnedFile> files)
{
    std::vector<std::string> lines;
    for (const PinnedFile& file : files)
    {
        lines.push_back(std::format("{} {}", file.name, file.sha256));
    }
    return lines;
}

/// pinnedLines() of what is shipped under the resource directory @p directory for the names of
/// @p files, the hash taken without the first line when @p withoutAttribution (the shaders).
[[nodiscard]] std::vector<std::string> shippedLines(std::span<const PinnedFile> files,
                                                    const QString&              directory,
                                                    bool                        withoutAttribution)
{
    std::vector<std::string> lines;
    for (const PinnedFile& file : files)
    {
        const QByteArray bytes = resourceBytes(directory + QtStrings::fromUtf8(file.name));
        lines.push_back(std::format(
            "{} {}", file.name, sha256Of(withoutAttribution ? withoutFirstLine(bytes) : bytes)));
    }
    return lines;
}

/// A thrust curve motor of @p manufacturer: the default of a motor depends on it alone.
[[nodiscard]] ThrustCurveMotor motorOf(std::string_view manufacturer)
{
    ThrustCurveMotor::Builder builder;
    builder.setManufacturer(Manufacturer::getManufacturer(manufacturer))
        .setDesignation("X6")
        .setMotorType(Motor::Type::SINGLE)
        .setStandardDelays({0})
        .setDiameter(0.018)
        .setLength(0.07)
        .setTimePoints({0, 1})
        .setThrustPoints({1, 0})
        .setCGPoints({Coordinate(0.035, 0, 0, 0.01), Coordinate(0.035, 0, 0, 0.008)})
        .setDigest("digest");
    Result<ThrustCurveMotor> motor = builder.build();
    EXPECT_TRUE(motor.has_value()) << motor.error().toString();
    return std::move(motor).value();
}

/// Adds the name of the built-in texture of @p appearance, if it has one, to @p names.
void addTextureName(const DefaultAppearance& appearance, std::set<std::string>& names)
{
    const auto& texture = appearance.getTexture();
    if (texture.has_value())
    {
        names.emplace(texture->resourceName);
    }
}

/// The ResourceDecalImage names of every built-in texture the core's DefaultAppearance gives: the
/// defaults of every component kind (the Rocket's has none) and of the motors of Estes, AeroTech,
/// Klima and any other manufacturer.
[[nodiscard]] std::set<std::string> builtInTextureNames()
{
    std::set<std::string> names;
    for (const ComponentKind kind : kAllComponentKinds)
    {
        if (kind != ComponentKind::ROCKET)
        {
            const std::unique_ptr<RocketComponent> component =
                ComponentFactory::createWithBuiltinMaterials(kind);
            addTextureName(DefaultAppearance::of(*component), names);
        }
    }
    for (const std::string_view manufacturer : kMotorManufacturers)
    {
        addTextureName(DefaultAppearance::of(motorOf(manufacturer)), names);
    }
    return names;
}

/// The resources of every built-in texture, sorted: ':/textures' followed by the name
/// ("/datafiles/textures/balsa.jpg" is ":/textures/datafiles/textures/balsa.jpg").
[[nodiscard]] std::vector<std::string> builtInTextureResources()
{
    std::vector<std::string> resources;
    for (const std::string& name : builtInTextureNames())
    {
        resources.push_back(":/textures" + name);
    }
    return resources;
}

/// Every file under :/textures, as its resource path, sorted.
[[nodiscard]] std::vector<std::string> textureFiles()
{
    std::vector<std::string> files;
    for (const QString& file : resourceFilesUnder(QStringLiteral(":/textures")))
    {
        files.push_back(":/textures/" + file.toStdString());
    }
    return files;
}

/// Each built-in texture's resource, as "<resource> <format> <width>x<height>" (or "<resource>
/// unreadable: <the reader's error>"): QImageReader's format and the decoded image's size.
[[nodiscard]] std::vector<std::string> decodedTextures()
{
    std::vector<std::string> decoded;
    for (const std::string& resource : builtInTextureResources())
    {
        QImageReader reader(QString::fromStdString(resource));
        // The format before the reading, which leaves the reader without one.
        const std::string format = reader.format().toStdString();
        const QImage      image  = reader.read();
        if (image.isNull())
        {
            decoded.push_back(
                std::format("{} unreadable: {}", resource, reader.errorString().toStdString()));
            continue;
        }
        decoded.push_back(
            std::format("{} {} {}x{}", resource, format, image.width(), image.height()));
    }
    return decoded;
}

TEST_F(Figure3DResources, HoldTheShadersOfTheDesignViewsPassesAndNoOthers)
{
    EXPECT_EQ(standardStrings(resourceFilesUnder(QStringLiteral(":/shaders"))), expectedShaders());
}

TEST_F(Figure3DResources, EveryShaderIsOpenRocketsWithItsAttributionBeforeVersion140)
{
    EXPECT_EQ(shaderProblems(), std::vector<std::string>());
}

TEST_F(Figure3DResources, EveryShaderAfterItsAttributionIsOpenRocketsBytes)
{
    // The README's SHA-256 of OpenRocket's file: a shader edited (a deviation to document) or left
    // stale after an update of OpenRocket fails here.
    EXPECT_EQ(shippedLines(kShaderHashes, QStringLiteral(":/shaders/"), true),
              pinnedLines(kShaderHashes));
}

TEST_F(Figure3DResources, EveryBuiltInTextureIsOpenRocketsBytes)
{
    EXPECT_EQ(shippedLines(kTextureHashes, QStringLiteral(":/textures/datafiles/textures/"), false),
              pinnedLines(kTextureHashes));
}

TEST_F(Figure3DResources, TheDefaultAppearancesNameTenBuiltInTextures)
{
    const std::set<std::string> expected{
        "/datafiles/textures/balsa.jpg",           "/datafiles/textures/chute.jpg",
        "/datafiles/textures/hardboard.jpg",       "/datafiles/textures/motors/aerotech.png",
        "/datafiles/textures/motors/estes.jpg",    "/datafiles/textures/motors/klima.jpg",
        "/datafiles/textures/motors/reusable.png", "/datafiles/textures/spiral-wound-alpha.png",
        "/datafiles/textures/wadding.png",         "/datafiles/textures/wood.jpg",
    };
    EXPECT_EQ(builtInTextureNames(), expected);
}

TEST_F(Figure3DResources, EveryBuiltInTextureIsAtTexturesFollowedByItsNameAndNoOtherFileIs)
{
    EXPECT_EQ(textureFiles(), builtInTextureResources());
}

TEST_F(Figure3DResources, EveryBuiltInTextureDecodes)
{
    // The format and the size only: OpenRocket's images, gui/resources/textures/README.md.
    const std::vector<std::string> expected{
        ":/textures/datafiles/textures/balsa.jpg jpeg 512x512",
        ":/textures/datafiles/textures/chute.jpg jpeg 128x128",
        ":/textures/datafiles/textures/hardboard.jpg jpeg 256x256",
        ":/textures/datafiles/textures/motors/aerotech.png png 256x256",
        ":/textures/datafiles/textures/motors/estes.jpg jpeg 256x256",
        ":/textures/datafiles/textures/motors/klima.jpg jpeg 256x256",
        ":/textures/datafiles/textures/motors/reusable.png png 256x256",
        ":/textures/datafiles/textures/spiral-wound-alpha.png png 200x200",
        ":/textures/datafiles/textures/wadding.png png 128x128",
        ":/textures/datafiles/textures/wood.jpg jpeg 512x512",
    };
    EXPECT_EQ(decodedTextures(), expected);
}

}  // namespace

}  // namespace QtRocket::Gui
