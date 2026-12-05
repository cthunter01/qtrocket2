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
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QByteArray>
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
